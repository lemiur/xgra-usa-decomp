// match_lines.h -- what the line records say about the form of the source, where the code can't
//
// Two functions with the same instructions can still be written differently: `for (;;)` or `while (1)`, an early return or
// an else, a value given in the declaration or below it. The original's debug info has a record for each place where a
// statement starts, with its line, and so has ours. The lines themselves can't be compared, because the original's layout
// is unknown, but their order, which places share a line, and how much room is between two of them can.
//
// How GCC 2.96 leaves records was found with small probes; docs/idioms.md, "What the recorded lines settle", has the list.
// The rules used here:
//   - The step of a `for` and its jump back have the line of the head. A `while` jumps back from the line of its closing
//     brace. When the compiler removed the jump, because the loop ends in a condition or another loop, the head of a `for`
//     is recorded after the loop, without code; a `while` leaves nothing.
//   - A removed jump takes its record along. So the same line twice in a row had something between: a `continue`, or an `if`
//     with nothing in it.
//   - The jump over an `else` has the line of the closing brace before it, and no record when there is no brace.
//   - The first declaration of a function with parameters leaves a record without code, unless it has a value.
//   - A nested block with a declaration leaves such a record for its first line (unless that has a value) and for its brace.
//   - A block without variables is marked with N_LBRAC when something was declared in it all the same: a call without a
//     prototype does that, and so does `extern`. A block with variables isn't marked.
//
// Everything here is advice. Nothing changes a verdict.

#ifndef MATCH_LINES_H
#define MATCH_LINES_H

#include "match_source.h"

typedef struct {
    int at, line;                                            // instruction number
} Rec;

typedef struct {
    int kind, line, theirs;
    char text[420];
} Finding;

enum { STRUCTURE, PROTOTYPE };                               // PROTOTYPE: the original called something without one. Nothing to do

enum { ORIG, OURS };

typedef struct {
    const Pair *p;
    int n;                                                   // instructions
    const Source_tree *tree;
    Rec *rec[2];
    int nrec[2];
    int *first[2], *count[2];                                // the records at each instruction
    int *line[2];                                            // the line each instruction belongs to
    const Event *event[2];
    int nevent[2];
    uint8_t *done;                                           // instructions whose records are explained: 1, by a loop 2, by a marked block 4
    Finding *found;
    int nfound[2];                                           // of each kind; STRUCTURE comes first
    int layout, layout_line[4], nlayout;                     // statements that share a line in the original, and on how many lines
} Lines;

// Does the original mark a block in this function?
static int has_marks(uint32_t func)
{
    int n;
    const Event *e = function_events(&game.debug, func, &n);
    while (n && e[n - 1].kind != '{') {
        n--;
    }
    return n;
}

static int records_at(const Lines *l, int side, int i)
{
    return i < l->n ? l->count[side][i] : 0;
}

// The records at i that have no code, by k; the last one there has.
static int codeless(const Lines *l, int side, int i, int k)
{
    return l->rec[side][l->first[side][i] + k].line;
}

static void __attribute__((format(printf, 4, 5))) finding(Lines *l, int line, int theirs, const char *format, ...)
{
    va_list args;
    l->found = grow(l->found, l->nfound[0] + l->nfound[1], sizeof *l->found);
    Finding *f = &l->found[l->nfound[0] + l->nfound[1]];
    f->kind = strncmp(format, "a call without a prototype", 26) ? STRUCTURE : PROTOTYPE;
    l->nfound[f->kind]++;
    f->line = line;
    f->theirs = theirs;
    va_start(args, format);
    vsnprintf(f->text, sizeof f->text, format, args);
    va_end(args);
}

static void same_line(Lines *l, int line)
{
    l->layout++;
    if (!l->nlayout || l->layout_line[(l->nlayout < 4 ? l->nlayout : 4) - 1] != line) {
        if (l->nlayout < 4) {
            l->layout_line[l->nlayout] = line;
        }
        l->nlayout++;
    }
}

static int by_place(const void *a, const void *b)
{
    const Finding *x = a, *y = b;
    return x->kind != y->kind ? x->kind - y->kind : x->line != y->line ? x->line - y->line : x->theirs - y->theirs;
}

static const Source_tree *find_source(const char *name, int line, const char *const *text, int ntext)
{
    for (int i = 0; i < ntext; i++) {
        const Source_tree *t = source_tree(text[i], name, line);
        if (t) {
            return t;
        }
    }
    return NULL;
}

static Lines *read_lines(const Pair *p, const char *const *text, int ntext)
{
    Lines *l = xalloc(sizeof *l);
    const Debug *d[2] = {&game.debug, &p->unit->debug};
    const uint32_t start[2] = {p->retail->addr, p->start};
    l->p = p;
    l->n = p->nwant;
    l->done = xalloc((size_t) l->n + 1);
    for (int side = 0; side < 2; side++) {
        size_t bytes = ((size_t) l->n + 1) * sizeof(int);
        l->first[side] = xalloc(bytes);
        l->count[side] = xalloc(bytes);
        l->line[side] = xalloc(bytes);
        for (int i = first_line(d[side], start[side]); i < d[side]->nlines && d[side]->lines[i].addr < start[side] + 4 * (uint32_t) l->n; i++) {
            int at = (int) (d[side]->lines[i].addr - start[side]) / 4;
            l->rec[side] = grow(l->rec[side], l->nrec[side], sizeof(Rec));
            if (!l->count[side][at]++) {
                l->first[side][at] = l->nrec[side];
            }
            l->rec[side][l->nrec[side]++] = (Rec) {at, d[side]->lines[i].line};
        }
        for (int i = 0, line = 0; i < l->n; i++) {
            int c = l->count[side][i];
            l->line[side][i] = line = c ? codeless(l, side, i, c - 1) : line;
        }
        l->event[side] = function_events(d[side], start[side], &l->nevent[side]);
    }
    if (l->nrec[OURS]) {
        l->tree = find_source(p->name, l->line[OURS][0], text, ntext);
    }
    return l;
}

// The first instruction after the prologue that has a record.
static int first_statement(const Lines *l, int side)
{
    int i = 1;
    while (i < l->n && !l->count[side][i]) {
        i++;
    }
    return i;
}

// The last one that has: where the function's closing brace is.
static int last_statement(const Lines *l, int side)
{
    return l->nrec[side] ? l->rec[side][l->nrec[side] - 1].at : l->n;
}

static int node_of(const Lines *l, int i)
{
    return i >= 0 && i < l->n ? node_at(l->tree, l->line[OURS][i]) : -1;
}

// The innermost loop of our source around two lines, or -1.
static int loop_around(const Source_tree *s, int a, int b)
{
    int best = -1;
    for (int i = 0; i < s->nnode; i++) {
        const Node *n = &s->node[i];
        if (n->kind != S_FOR && n->kind != S_WHILE && n->kind != S_DO) {
            continue;
        }
        int from = n->line, to = n->end;
        for (int k = i + 1; k < s->nnode; k++) {
            if (is_inside(s, k, i)) {
                from = s->node[k].line < from ? s->node[k].line : from;
                to = s->node[k].end > to ? s->node[k].end : to;
            }
        }
        if (from <= a && a <= to && from <= b && b <= to) {
            best = i;
        }
    }
    return best;
}

// ---------------------------------------------------------------- loops

enum { UNKNOWN_FORM, HEAD, BRACE };

static void check_loops(Lines *l)
{
    const Source_tree *s = l->tree;
    for (int i = 0; i < l->n; i++) {
        uint32_t w = l->p->want[i];
        int t = i + 1 + sext16(w), form[2];
        if (w >> 16 != 0x1000 || t > i || t < 0) {
            continue;
        }
        for (int side = 0; side < 2; side++) {
            int jump = l->line[side][i], one = 1;
            for (int k = t; k <= i; k++) {
                one &= l->line[side][k] == jump;
            }
            form[side] = one ? UNKNOWN_FORM : jump <= l->line[side][t] ? HEAD : BRACE;
        }
        int loop = loop_around(s, l->line[OURS][t], l->line[OURS][i]);
        const Node *n = loop >= 0 ? &s->node[loop] : NULL;
        int head = !n ? l->line[OURS][t] : n->line, top = l->line[ORIG][t];
        if (form[ORIG] == UNKNOWN_FORM || form[OURS] == UNKNOWN_FORM) {
            continue;
        }
        // is what comes before the condition in the head?
        int has_test = form[ORIG] == HEAD ? l->line[ORIG][i] == top : !!records_at(l, ORIG, t);
        int init = has_test && records_at(l, OURS, t) && !records_at(l, ORIG, t) ? 1 : has_test && records_at(l, ORIG, t) && !records_at(l, OURS, t) ? -1 : 0;
        const char *before = init > 0 && node_of(l, t - 1) >= 0 ? node_text(s, node_of(l, t - 1)) : "";
        if (form[ORIG] == HEAD && form[OURS] == BRACE) {
            int from = i;
            while (from > t && !records_at(l, ORIG, from)) {
                from--;
            }
            int step = from < i ? node_of(l, from) : -1;
            char part[160] = "", with[160] = "";
            if (step >= 0) {
                snprintf(part, sizeof part, " with `%s` as its step", node_text(s, step));
            }
            if (init > 0) {
                snprintf(with, sizeof with, " and `%s` in its head", before);
            }
            finding(l, head, l->line[ORIG][i], "%s%s%s: the jump back has the line of the loop's head", step < 0 && n && n->endless ? "`for (;;)`" : "a `for`", part, with);
            memset(l->done + from, 2, (size_t) (i - from + 1));
            l->done[t] |= init > 0;
        } else if (form[ORIG] == BRACE && form[OURS] == HEAD) {
            finding(l, head, top, "%s%s: the jump back has the line of the closing brace (%d), not of the head", n && n->endless && !n->step ? "`while (1)`" :
                    n && !n->step ? "a `while`" : "a `while`, with what the `for` has in its third part as its last statement", init < 0 ? ", and the first part as a statement before it" : "",
                    l->line[ORIG][i]);
            for (int k = i; k > t; k--) {
                l->done[k] = 2;
                if (records_at(l, OURS, k)) {
                    break;
                }
            }
            l->done[t] |= init < 0;
        } else if (init && form[ORIG] == HEAD) {
            if (init > 0) {
                finding(l, head, top, "`%s` is in the head of the `for`: it has the same line", before);
            } else {
                finding(l, head, top, "the first part of the `for` is a statement of its own before it (original line %d)", t ? l->line[ORIG][t - 1] : 0);
            }
            l->done[t] = 1;
        }
    }
}

// ---------------------------------------------------------------- declarations

static int has_event(const Lines *l, int side, char kind)
{
    for (int i = 0; i < l->nevent[side]; i++) {
        if (l->event[side][i].kind == kind) {
            return 1;
        }
    }
    return 0;
}

// Is the function's own block marked? It is when no variable is declared in it, but something below it.
static int whole_marked(const Lines *l, int side)
{
    uint32_t start = side ? l->p->start : l->p->retail->addr;
    int open = 0, depth = 0;
    for (int i = 0; i < l->nevent[side]; i++) {
        const Event *e = &l->event[side][i];
        if (e->kind == '{') {
            open |= !depth++ && (int) (e->addr - start) / 4 <= first_statement(l, side);
        } else if (e->kind == '}' && !--depth) {
            return open && (int) (e->addr - start) / 4 >= last_statement(l, side);
        }
    }
    return 0;
}

static int first_declaration(const Source_tree *s)
{
    for (int i = 0; i < s->nnode; i++) {
        if (s->node[i].parent == 0 && s->node[i].kind == S_DECL) {
            return i;
        }
    }
    return -1;
}

// A declaration whose value is set by code, so not `static int x = 1;`.
static int sets_value(const Source_tree *s, int n)
{
    return n >= 0 && s->node[n].kind == S_DECL && s->node[n].init && !is_token(s, s->node[n].from, "static");
}

static int is_local(const Source_tree *s, int token)
{
    for (int k = 0; token >= 0 && k < s->nnode; k++) {
        if (s->node[k].kind == S_DECL) {
            for (int i = s->node[k].from, v; (v = declared(s, k, &i)) >= 0;) {
                if (s->tok[v].len == s->tok[token].len && !memcmp(s->tok[v].p, s->tok[token].p, (size_t) s->tok[v].len)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

static void check_first(Lines *l)
{
    const Source_tree *s = l->tree;
    int i = first_statement(l, OURS), j = first_statement(l, ORIG), decl = first_declaration(s), node = node_of(l, i);
    if (i != j || i >= l->n) {
        return;
    }
    int theirs = records_at(l, ORIG, i) - 1, mine = records_at(l, OURS, i) - 1, q = l->line[ORIG][i], brace = l->line[ORIG][0];
    int whole = whole_marked(l, ORIG), vars = has_event(l, ORIG, 'v') && !whole;
    int no_param = !has_event(l, ORIG, 'p') && !theirs && !mine && q == brace + 1 && !sets_value(s, node);
    if (vars && decl >= 0 && !sets_value(s, decl) && ((!theirs && mine) || no_param)) {
        // which variables get their value there: all that share the line, then those on the lines right after it
        char same[200] = "", next[200] = "";
        int k = i, line = q;
        size_t a = 0, b = 0;
        int already = sets_value(s, node);                   // then the declarations only share a line: `int i, j = 0;`
        for (int v; k < l->n && l->line[ORIG][k] == q; k++) {
            int here = node_of(l, k);
            if (!records_at(l, OURS, k)) {
                continue;
            }
            if ((v = assigned(s, here)) < 0 || !is_local(s, v) || a >= sizeof same - 40) {
                break;
            }
            if (sets_value(s, here)) {
                if (k > i) {
                    same_line(l, q);
                }
            } else {
                a += (size_t) snprintf(same + a, sizeof same - a, "%s%.*s", a ? ", " : "", s->tok[v].len, s->tok[v].p);
            }
            l->done[k] = 1;
        }
        for (; k < l->n; k++) {
            int v = assigned(s, node_of(l, k));
            if (!records_at(l, OURS, k) && !records_at(l, ORIG, k)) {
                continue;
            }
            if (l->line[ORIG][k] != ++line || !records_at(l, ORIG, k) || !records_at(l, OURS, k) || v < 0 || !is_local(s, v) || b >= sizeof next - 40) {
                break;
            }
            b += (size_t) snprintf(next + b, sizeof next - b, "%s%.*s", b ? ", " : "", s->tok[v].len, s->tok[v].p);
        }
        if (a) {
            finding(l, l->line[OURS][i], q, "%s get%s a value in the declaration: %s%s%s%s", same, strchr(same, ',') ? "" : "s",
                    no_param ? "the first statement is on the line after the function's brace" : "there is no record of a declaration before the first statement",
                    b ? ". Then probably " : "", next, b ? " too: the next lines" : "");
        } else if (!already) {
            finding(l, l->line[OURS][i], q, "the first declaration has a value (or no variable is declared at the top): there is no record of it before the first statement");
        }
        l->done[i] = 1;
    } else if (vars && decl >= 0 && !theirs && !mine && !has_event(l, ORIG, 'p') && sets_value(s, node) && node == decl && q > brace + 1) {
        finding(l, l->line[OURS][i], q, "the first declaration probably has no value: there %s %d line%s between the function's brace and `%s`", q - brace > 2 ? "are" : "is", q - brace - 1,
                q - brace > 2 ? "s" : "", node_text(s, node));
    } else if (theirs && !mine) {
        if (decl >= 0 && sets_value(s, decl)) {
            finding(l, s->node[decl].line, codeless(l, ORIG, i, 0), "the first declaration has no value: `%s` is a statement or a later declaration", node_text(s, decl));
            l->done[i] = theirs == 1;
        } else if (decl < 0 && whole_marked(l, OURS)) {
            finding(l, l->line[OURS][i], codeless(l, ORIG, i, 0), "the variables are declared at the top of the function, not in a nested block");
            l->done[i] = theirs == 1;
        } else if (decl < 0) {
            finding(l, l->line[OURS][i], codeless(l, ORIG, i, 0), "a declaration at the top of the function that yours doesn't have: `extern`, a prototype, or an unused variable");
            l->done[i] = theirs == 1;
        }
    }
}

// ---------------------------------------------------------------- blocks that are marked

typedef struct {
    int from, to;                                            // instructions; to is the one after it
    int whole, extra, resolved;
    const char *call[24];                                    // functions called in it, but not in a marked block inside it
    int ncall, line;
} Block;

static int read_blocks(const Lines *l, int side, Block *b, int max)
{
    uint32_t start = side ? l->p->start : l->p->retail->addr;
    int n = 0, stack[64], depth = 0, whole = whole_marked(l, side);
    for (int i = 0; i < l->nevent[side]; i++) {
        const Event *e = &l->event[side][i];
        int at = (int) (e->addr - start) / 4;
        if (e->kind == '{' && n < max && depth < 64) {
            b[n] = (Block) {.from = at, .to = l->n, .whole = whole && !n};
            stack[depth++] = n++;
        } else if (e->kind == '}' && depth) {
            b[stack[--depth]].to = at;
        }
    }
    return n;
}

static const char *called(const Lines *l, int i)
{
    uint32_t w = l->p->want[i];
    return OP(w) == OP_JAL ? game_name(((l->p->retail->addr + 4 * (uint32_t) i) & 0xF0000000) | (w & 0x3FFFFFF) << 2) : NULL;
}

// Does the code show that the function called at i had a prototype? Without one a float travels as a double in the integer
// registers and an int comes back; and a function defined further up in the file has one.
static int has_prototype(const Lines *l, int i, const char *name)
{
    const uint32_t *w = l->p->want;
    const HhRow *f = game_function(l->p->unit->unit, name);
    if (f && f->addr <= l->p->retail->addr) {
        return 1;
    }
    for (int k = i + 1; k > 0 && k > i - 24 && !(k < i && (OP(w[k]) == OP_JAL || is_branch(w[k]))); k--) {
        if ((OP(w[k]) == 49 && RT(w[k]) == 12) || (w[k] & 0xFFFF07FF) == 0x46000306 || (OP(w[k]) == 17 && (w[k] >> 6 & 31) == 12)) {
            return 1;                                        // $f12 is set
        }
    }
    return i + 2 < l->n && ((OP(w[i + 2]) == 57 && RT(w[i + 2]) == 0) || (OP(w[i + 2]) == 17 && RS(w[i + 2]) == 16 && !(w[i + 2] >> 11 & 31)));
}

static int has_call(const Block *b, const char *name)
{
    for (int k = 0; k < b->ncall; k++) {
        if (!strcmp(b->call[k], name)) {
            return k + 1;
        }
    }
    return 0;
}

// What the functions of one file have shown about calls to other files. A header is read once, so it holds for all of them.
static struct {
    const Unit *unit;
    const char *with[256], *without[256];                    // functions with and without a prototype
    int nwith, nwithout;
} facts;

static int in_list(const char *const *list, int n, const char *name)
{
    for (int i = 0; i < n; i++) {
        if (!strcmp(list[i], name)) {
            return 1;
        }
    }
    return 0;
}

static void learn(const char **list, int *n, const Lines *l, const char *name)
{
    if (*n < 256 && !game_function(l->p->unit->unit, name) && !in_list(list, *n, name)) {
        list[(*n)++] = name;
    }
}

// The innermost block of the source around an instruction of ours.
static int block_of(const Lines *l, int i)
{
    int n = node_of(l, i);
    while (n >= 0 && l->tree->node[n].kind != S_BLOCK) {
        n = l->tree->node[n].parent;
    }
    return n;
}

static void check_blocks(Lines *l)
{
    static Block b[2][256];
    int n[2], nested = 0;
    const Source_tree *s = l->tree;
    for (int side = 0; side < 2; side++) {
        n[side] = read_blocks(l, side, b[side], 256);
    }
    for (int side = 0; side < 2; side++) {
        for (int k = 0; k < n[side]; k++) {
            Block *x = &b[side][k];
            x->extra = 1;
            for (int q = 0; q < n[!side]; q++) {
                const Block *y = &b[!side][q];
                x->extra &= !(x->from == y->from && x->to == y->to && x->whole == y->whole);
            }
            nested += x->extra && !x->whole;
        }
    }
    // a function called in a block that has no variables and no mark had a prototype
    const char *known[64];
    int nknown = 0;
    for (int i = 0; i < l->n; i++) {
        const char *name = called(l, i);
        int inside = 0, block = name ? block_of(l, i) : -1;
        for (int k = 0; name && k < n[ORIG]; k++) {
            Block *x = &b[ORIG][k];
            int deeper = 0;
            for (int q = k + 1; q < n[ORIG]; q++) {
                deeper |= b[ORIG][q].from <= i && i < b[ORIG][q].to;
            }
            if (x->from <= i && i < x->to && !deeper) {
                inside |= !x->whole;
                if (!has_call(x, name) && x->ncall < 24) {
                    x->call[x->ncall++] = name;
                }
            }
        }
        if (name && ((!inside && block > 0 && !s->node[block].ndecl) || has_prototype(l, i, name)) && nknown < 64) {
            known[nknown++] = name;
            learn(facts.with, &facts.nwith, l, name);
        }
    }
    for (int k = 0; k < n[ORIG]; k++) {
        Block *x = &b[ORIG][k];
        for (int q = 0; q < nknown; q++) {
            int at = has_call(x, known[q]);
            if (at && x->ncall > 1) {
                x->call[at - 1] = x->call[--x->ncall];
            }
        }
        for (int q = 0; q < x->ncall && x->ncall > 1; q++) {
            if (in_list(facts.without, facts.nwithout, x->call[q])) {
                x->call[0] = x->call[q];
                x->ncall = 1;
            } else if (in_list(facts.with, facts.nwith, x->call[q])) {
                x->call[q--] = x->call[--x->ncall];
            }
        }
    }
    for (int again = 1; again;) {                            // what one block settles can settle another
        again = 0;
        for (int k = 0; k < n[ORIG]; k++) {
            for (int q = 0; b[ORIG][k].ncall == 1 && q < n[ORIG]; q++) {
                if (b[ORIG][q].ncall > 1 && has_call(&b[ORIG][q], b[ORIG][k].call[0])) {
                    b[ORIG][q].call[0] = b[ORIG][k].call[0];
                    b[ORIG][q].ncall = 1;
                    again = 1;
                }
            }
        }
    }
    for (int k = 0; k < n[ORIG]; k++) {
        if (b[ORIG][k].ncall == 1 && !(b[ORIG][k].whole && (nested || n[ORIG] > 1))) {
            learn(facts.without, &facts.nwithout, l, b[ORIG][k].call[0]);
        }
    }
    for (int k = 0; k < n[ORIG]; k++) {
        Block *x = &b[ORIG][k];
        if (!x->extra || x->resolved) {
            continue;
        }
        l->done[x->from] |= 4;
        if (x->to < l->n) {
            l->done[x->to] |= 4;
        }
        int line = l->line[OURS][x->from], theirs = l->line[ORIG][x->from], labels = records_at(l, ORIG, x->from) > 1;
        int node = node_of(l, x->from), outer = node >= 0 ? s->node[node].parent : -1;
        int in_switch = outer >= 0 && s->node[outer].kind == S_BLOCK && s->node[outer].parent >= 0 && s->node[s->node[outer].parent].kind == S_SWITCH;
        char names[300] = "", places[120] = "";
        size_t a = 0, p = 0;
        if (x->whole) {
            if (has_event(l, ORIG, 'v')) {
                finding(l, line, theirs, "no variable is declared at the top of the function: all are in nested blocks");
                continue;
            } else if (nested) {
                continue;                                    // it follows from the others
            }
        }
        if (labels && !in_switch) {
            finding(l, line, codeless(l, ORIG, x->from, 0), "%s begins with a declaration that leaves no variable: `extern` or a prototype", x->whole ? "the function" : "this block");
            continue;
        }
        for (int q = 0; q < x->ncall && a < sizeof names - 60; q++) {
            a += (size_t) snprintf(names + a, sizeof names - a, "%s%s", q ? ", " : "", x->call[q]);
        }
        for (int q = k + 1; x->ncall == 1 && q < n[ORIG]; q++) {          // the same call in other blocks
            Block *y = &b[ORIG][q];
            if (y->extra && !y->whole && y->ncall == 1 && !strcmp(y->call[0], x->call[0])) {
                y->resolved = 1;
                l->done[y->from] |= 4;
                if (y->to < l->n) {
                    l->done[y->to] |= 4;
                }
                if (p < sizeof places - 20) {
                    p += (size_t) snprintf(places + p, sizeof places - p, "%s%d", p ? ", " : "", l->line[OURS][y->from]);
                }
            }
        }
        finding(l, line, theirs, "a call without a prototype%s: %s%s%s%s", x->whole ? " (in the function's own block)" : " in this block",
                x->ncall > 1 ? "one of " : "", a ? names : "to a function not found here", p ? "; also in the blocks from line " : "", places);
    }
    for (int k = 0; k < n[OURS]; k++) {
        const Block *x = &b[OURS][k];
        if (x->extra && !x->whole) {
            finding(l, l->line[OURS][x->from], l->line[ORIG][x->from], "every call in this block had a prototype: yours has one without, or an `extern`");
            l->done[x->from] |= 4;
            if (x->to < l->n) {
                l->done[x->to] |= 4;
            }
        }
    }
}

// ---------------------------------------------------------------- records without code

// The variables declared at the top that are only used in some lines.
static const char *only_used_in(const Source_tree *s, int from, int to)
{
    static char text[200];
    size_t at = 0;
    text[0] = 0;
    for (int k = 0; k < s->nnode; k++) {
        if (s->node[k].kind != S_DECL || s->node[k].parent != 0 || is_token(s, s->node[k].from, "static")) {
            continue;
        }
        for (int i = s->node[k].from, v; (v = declared(s, k, &i)) >= 0;) {
            int inside = 0, outside = s->node[k].init;
            for (int t = s->node[k].to + 1; t < s->ntok; t++) {
                const char *before = s->tok[t - 1].p;
                if (s->tok[t].len == s->tok[v].len && !memcmp(s->tok[t].p, s->tok[v].p, (size_t) s->tok[v].len) && *before != '.' && strncmp(before, "->", 2)) {
                    *(s->tok[t].line >= from && s->tok[t].line <= to ? &inside : &outside) = 1;
                }
            }
            if (inside && !outside && at < sizeof text - 60) {
                at += (size_t) snprintf(text + at, sizeof text - at, "%s%.*s", at ? ", " : ". Only used in it: ", s->tok[v].len, s->tok[v].p);
            }
        }
    }
    return text;
}

// The outermost block, or loop, that ends between two instructions of ours. -1: none.
static int ends_before(const Lines *l, int i, int loop)
{
    int found = -1, next = node_of(l, i);
    for (int x = node_of(l, i - 1); x > 0; x = l->tree->node[x].parent) {
        int kind = l->tree->node[x].kind;
        if ((loop ? kind == S_FOR || kind == S_WHILE || kind == S_DO : kind == S_BLOCK) && (next < 0 || !is_inside(l->tree, next, x))) {
            found = x;
        }
    }
    return found;
}

enum { C_OPEN, C_CLOSE, C_HEAD, C_JUMP, C_KINDS };          // what a record without code is: the first line of a block, its brace, ...

static int codeless_kind(const Lines *l, int side, int i, int line)
{
    const Source_tree *s = l->tree;
    int node = node_of(l, i), block = node >= 0 ? s->node[node].parent : -1;
    int into = i == first_statement(l, OURS) || (block > 0 && s->node[node].first && !is_inside(s, node_of(l, i - 1), block));
    if (side == OURS) {
        int n = node_at(s, line);
        return n < 0 ? (into && ends_before(l, i, 0) < 0 ? C_OPEN : C_CLOSE) : s->node[n].kind == S_DECL ? C_OPEN : s->node[n].kind == S_FOR ? C_HEAD :
            s->node[n].kind >= S_RETURN && s->node[n].kind <= S_GOTO ? C_JUMP : C_CLOSE;
    }
    return i > first_statement(l, OURS) && line < l->line[ORIG][i - 1] ? C_HEAD : into ? C_OPEN : C_CLOSE;
}

static void check_codeless(Lines *l)
{
    const Source_tree *s = l->tree;
    typedef struct {
        int at, line, used;
    } Extra;
    Extra extra[2][2][64];
    int n[2][2] = {{0}};
    for (int i = first_statement(l, OURS); i < l->n; i++) {
        int lines[2][C_KINDS][16], count[2][C_KINDS] = {{0}};
        if (l->done[i] || !records_at(l, ORIG, i) || !records_at(l, OURS, i)) {
            continue;
        }
        for (int side = 0; side < 2; side++) {
            for (int k = 0; k + 1 < records_at(l, side, i); k++) {
                int kind = codeless_kind(l, side, i, codeless(l, side, i, k));
                if (count[side][kind] < 16) {
                    lines[side][kind][count[side][kind]++] = codeless(l, side, i, k);
                }
            }
        }
        for (int k = 0; k < count[OURS][C_JUMP]; k++) {
            same_line(l, l->line[ORIG][i - 1]);
        }
        if (count[ORIG][C_HEAD] != count[OURS][C_HEAD]) {
            int side = count[OURS][C_HEAD] > count[ORIG][C_HEAD], loop = ends_before(l, i, 1), line = lines[side][C_HEAD][0];
            const Node *of = loop >= 0 ? &s->node[loop] : NULL;
            if (side == ORIG) {
                finding(l, of ? of->line : l->line[OURS][i], line, "%s: the line of the loop's head is recorded once more, after the loop",
                        !of ? "a `for` ends here" : of->endless ? "`for (;;)`" : of->kind == S_DO ? "`for (;;)`, with an `if` that leaves it" : "a `for`");
            } else {
                finding(l, of ? of->line : line, l->line[ORIG][i], "%s: a `for` would leave its line once more after the loop, and the original has nothing there",
                        of && of->endless ? "`while (1)`" : "a `while`");
            }
        }
        int all[2] = {count[ORIG][C_OPEN] + count[ORIG][C_CLOSE], count[OURS][C_OPEN] + count[OURS][C_CLOSE]};
        if (i == last_statement(l, OURS) && i == first_statement(l, OURS) && all[ORIG] > all[OURS]) {
            finding(l, l->line[OURS][i], codeless(l, ORIG, i, 0), "%d line%s with a declaration or a statement that left no code: something was removed here", all[ORIG] - all[OURS],
                    all[ORIG] - all[OURS] > 1 ? "s" : "");
            continue;
        }
        for (int kind = C_OPEN; kind <= C_CLOSE && all[ORIG] != all[OURS]; kind++) {       // the two kinds can be mistaken for each other
            for (int side = 0; side < 2; side++) {
                int more = count[side][kind] - count[!side][kind];
                for (int k = 0; k < more && n[side][kind] < 64; k++) {
                    int q = kind == C_OPEN ? count[side][kind] - more + k : k;        // the function's own first declaration comes before others
                    extra[side][kind][n[side][kind]++] = (Extra) {i, lines[side][kind][q], 0};
                }
            }
        }
    }
    for (int side = 0; side < 2; side++) {
        Extra *open = extra[side][C_OPEN], *close = extra[side][C_CLOSE];
        for (int k = 0; k < n[side][C_OPEN]; k++) {
            int node = node_of(l, open[k].at), block = node >= 0 ? s->node[node].parent : -1, from = l->line[OURS][open[k].at], to = 0;
            char range[80] = "";
            for (int q = 0; q < n[side][C_CLOSE] && !range[0]; q++) {        // the same block's end
                int last = node_of(l, close[q].at - 1);
                if (!close[q].used && close[q].at > open[k].at && (block <= 0 || is_inside(s, last, block) || last == s->node[block].parent)) {
                    close[q].used = open[k].used = 1;
                    to = l->line[OURS][close[q].at - 1];
                    snprintf(range, sizeof range, ", in the block that ends at original line %d", close[q].line);
                }
            }
            to = block > 0 ? s->node[block].end : to;
            if (side == ORIG) {
                finding(l, from, open[k].line, "a declaration in %s%s%s", block > 0 ? "this nested block" : "a block of its own around these statements", range,
                        to ? only_used_in(s, from, to) : "");
            } else {
                finding(l, open[k].line, l->line[ORIG][open[k].at], "no declaration in this nested block: yours has one");
            }
        }
        for (int k = 0; k < n[side][C_CLOSE]; k++) {         // an end that code moved by the compiler has separated from its block
            for (int q = 0; q < n[side][C_OPEN] && !close[k].used && ends_before(l, close[k].at, 0) < 0; q++) {
                if (!open[q].used && open[q].line < close[k].line) {
                    open[q].used = close[k].used = 1;
                }
            }
        }
        for (int k = 0; k < n[side][C_CLOSE]; k++) {
            int i = close[k].at, block = ends_before(l, i, 0);
            if (close[k].used) {
                continue;
            }
            if (side == OURS) {
                finding(l, close[k].line, l->line[ORIG][i], "no block with declarations ends here in the original, but one of yours does");
            } else if (block < 0 && k + 1 < n[side][C_CLOSE] && ends_before(l, close[k + 1].at, 0) < 0) {
                close[k + 1].used = 1;                       // a block that yours doesn't have: its first line and its end
                finding(l, l->line[OURS][i], close[k].line, "a declaration in a block of its own around the statements up to your line %d (original %d)%s",
                        l->line[OURS][close[k + 1].at - 1], close[k + 1].line, only_used_in(s, l->line[OURS][i], l->line[OURS][close[k + 1].at - 1]));
            } else if (block < 0) {
                finding(l, l->line[OURS][i], close[k].line, "something without code before this: a declaration, or a statement that was removed");
            } else {
                const char *names = only_used_in(s, s->node[block].line, s->node[block].end);
                int first = block + 1 < s->nnode && s->node[block + 1].parent == block ? block + 1 : -1, v = assigned(s, first);
                if (v >= 0 && s->node[first].kind == S_EXPR && is_local(s, v)) {
                    finding(l, s->node[first].line, close[k].line, "a declaration with a value, `%s`: the nested block around it leaves a record at its end%s", node_text(s, first), names);
                } else {
                    finding(l, s->node[block].line, close[k].line, "a block with a declaration or a call without a prototype ends at the original's line %d%s", close[k].line, names);
                }
            }
        }
    }
}

// ---------------------------------------------------------------- statements

// The lines between the last statement below a node and the next one, in the original, less the closing braces that ours
// has there. Negative when there is no next one.
static int room_after(const Lines *l, int node)
{
    const Source_tree *s = l->tree;
    int last = 0, theirs = 0, next = 0, theirs_next = 0, braces = 0;
    for (int i = 0; i < l->n; i++) {
        int n = records_at(l, ORIG, i) && records_at(l, OURS, i) ? node_of(l, i) : -1, m = l->line[OURS][i];
        if (n >= 0 && is_inside(s, n, node) && m > last) {
            last = m;
            theirs = l->line[ORIG][i];
        }
    }
    for (int i = 0; i < l->n; i++) {
        int m = l->line[OURS][i];
        if (records_at(l, ORIG, i) && records_at(l, OURS, i) && m > last && (!next || m < next)) {
            next = m;
            theirs_next = l->line[ORIG][i];
        }
    }
    for (int k = 1; k < s->nnode; k++) {
        const Node *b = &s->node[k];
        braces += b->kind == S_BLOCK && b->end > last && b->end < next && (b->nstmt + b->ndecl > 1 || b->ndecl);
    }
    return next ? theirs_next - theirs - 1 - braces : -1;
}

static void check_starts(Lines *l)
{
    const Source_tree *s = l->tree;
    for (int i = 1; i < l->n; i++) {
        int theirs = records_at(l, ORIG, i), mine = records_at(l, OURS, i);
        if (l->done[i] & 3 || !theirs == !mine) {
            continue;
        }
        int m = l->line[OURS][i], q = l->line[ORIG][i], node = node_at(s, m), before = node_of(l, i - 1);
        const Node *n = node >= 0 ? &s->node[node] : NULL;
        int parent = n ? n->parent : -1, outer = parent > 0 ? s->node[parent].parent : -1;       // of the block it is in
        if (mine) {
            int arm = parent > 0 ? s->node[parent].arm : 0, alone = parent > 0 && s->node[parent].nstmt == 1 && !s->node[parent].ndecl;
            int branch = else_at(s, m), then = branch >= 0 ? branch + 1 : -1;
            if (m == l->line[OURS][i - 1]) {
                finding(l, m, q, "nothing without code here: yours has something, such as a `continue` or an empty `if`");
            } else if (n && n->kind == S_IF && n->first && outer >= 0 && s->node[outer].kind == S_IF && arm == 1 && before == outer && alone && !s->node[outer].else_line && !n->else_line) {
                finding(l, m, q, "`&&` with the `if` around it: both conditions have one line");
            } else if (n && n->kind == S_IF && n->first && outer >= 0 && arm == 2 && alone && s->node[outer].else_line == l->line[OURS][i - 1]) {
                finding(l, m, q, "`} else if (...)`: the `else` and this `if` have one line");
            } else if (n && n->kind == S_FOR && before >= 0 && s->node[before].kind == S_EXPR && !is_inside(s, before, node)) {
                finding(l, m, q, "`%s` is in the head of the `for`: it has the same line", node_text(s, before));
            } else if (then >= 0 && s->node[then].nstmt > 1) {
                finding(l, m, q, "no closing brace before the `else`: the jump there has the line of the statement before, so that one shares it with a `return`, `break` or `continue`");
            } else {
                same_line(l, q);
            }
        } else if (q == l->line[ORIG][i - 1]) {
            finding(l, m, q, "something without code before this%s: a `continue`, or an `if` with nothing left in it", n && n->kind == S_FOR ? ", at the end of the loop's body" : "");
        } else if (n && n->kind == S_IF && n->arm == 2 && s->node[n->parent].else_line == m) {
            if (room_after(l, node) > 0) {
                finding(l, m, q, "`else { if (...) ... }`, or a line break before `else if`: the `if` has a line of its own, and there is room for another brace");
            } else {
                same_line(l, q);
            }
        } else if (n && n->kind == S_IF && n->else_line && s->node[node + 1].kind == S_BLOCK && !s->node[node + 1].nstmt) {
            finding(l, m, q, "an `if` with the opposite condition around what follows your `else`, without an empty arm");
            for (int k = i + 1; k < l->n && node_of(l, k) == node; k++) {
                l->done[k + 1 < l->n ? k + 1 : k] |= 1;      // yours has the line of the else in there
            }
        } else if (n && (n->kind == S_IF || n->kind == S_WHILE || n->kind == S_DO)) {
            finding(l, m, q, "a statement of its own inside this condition: nested `if`s for an `&&`, or a value that is set before it");
        } else if (n && n->kind == S_FOR) {
            finding(l, m, q, "a part of this `for` has a line of its own, so it isn't in the head");
        } else if (n) {
            finding(l, m, q, "two statements (original lines %d and %d) where yours has one: `%s`", l->line[ORIG][i - 1], q, node_text(s, node));
        } else {
            finding(l, m, q, "a statement starts here in the original, and none in yours");
        }
    }
}

// ---------------------------------------------------------------- order and room

typedef struct {
    int mine, theirs, at;
} Match;

static int by_mine(const void *a, const void *b)
{
    const Match *x = a, *y = b;
    return x->mine != y->mine ? x->mine - y->mine : x->theirs - y->theirs;
}

// The original's line for one of ours, or 0.
static int line_of(const Match *m, int n, int mine)
{
    for (int i = 0; i < n; i++) {
        if (m[i].mine == mine) {
            return m[i].theirs;
        }
    }
    return 0;
}

// Is all of a block on the line of its head, `if (x) return;`, so that it needs no line for a brace? In the original nearly
// every other block below an `if` has braces, also around one statement: 1,147 of 1,149 have room for the closing one. The
// exception is a `return` or the like with another `if` after it, 65 of 247: those are `} else if`. (Loops aren't counted
// on: rnd2.c, which is published code, has one without braces.)
static int on_one_line(const Source_tree *s, const Match *m, int n, int block)
{
    const Node *b = &s->node[block], *of = &s->node[b->parent];
    int low = 0, high = 0, before = 0;
    for (int i = 0; i < n; i++) {
        if (m[i].mine > b->line && m[i].mine < b->end) {
            low = !low || m[i].theirs < low ? m[i].theirs : low;
            high = m[i].theirs > high ? m[i].theirs : high;
        } else if (m[i].mine < b->line) {
            before = m[i].theirs;                            // the last line of the arm before an else
        }
    }
    if (!low) {
        return 1;                                            // nothing in it has a record
    }
    return b->arm == 2 ? low == high && low - before <= 1 : line_of(m, n, of->line) == high;
}

// Are the arms of an `if ... else` without braces in the original? The jump over the else has the line of the first arm's
// closing brace, and no record when there is none.
static int without_braces(const Lines *l, const Node *n)
{
    for (int i = 0; n->else_line && i < l->n; i++) {
        if (records_at(l, OURS, i) && l->line[OURS][i] == n->else_line) {
            return !records_at(l, ORIG, i);
        }
    }
    return 0;
}

static const char *const kind_word[] = {"block", "if", "for", "while", "do", "switch"};

static void check_room(Lines *l)
{
    const Source_tree *s = l->tree;
    Match *m = xalloc((size_t) (l->nrec[OURS] + 1) * sizeof *m);
    int n = 0, count = 0, order = 0;
    for (int i = 0; i < l->n; i++) {
        int a = l->done[i] & 2 ? 0 : records_at(l, ORIG, i), b = records_at(l, OURS, i);
        for (int k = a == b ? 0 : b - 1; a && b && k < b; k++) {
            m[n++] = (Match) {codeless(l, OURS, i, k), codeless(l, ORIG, i, a == b ? k : a - 1), i};
        }
    }
    if (n) {
        qsort(m, (size_t) n, sizeof *m, by_mine);
    }
    for (int i = 0; i < n; i++) {                            // one line of ours with two of theirs says nothing about order
        int many = (i && m[i - 1].mine == m[i].mine && m[i - 1].theirs != m[i].theirs) || (i + 1 < n && m[i + 1].mine == m[i].mine && m[i + 1].theirs != m[i].theirs);
        if (!many && !(count && m[count - 1].mine == m[i].mine)) {
            Match keep = m[i];
            m[count++] = keep;
        }
    }
    for (int i = 0; i + 1 < count; i++) {
        int from = m[i].mine, to = m[i + 1].mine, room = m[i + 1].theirs - m[i].theirs - 1, need = 0, which = -1, outermost = -1, other = -1;
        int chain = -1, chains = 0;
        if (room < -1) {
            if (!order++) {
                finding(l, to, m[i + 1].theirs, "this comes before your line %d in the original (its line %d), not after it: arms, cases or a jump in another order", from, m[i].theirs);
            }
            continue;
        }
        if (room < 0) {
            continue;                                        // one line, so layout
        }
        int chained = else_at(s, to), inner = chained >= 0 ? node_at(s, to) : -1, ends = 0;
        for (int k = 1; k < s->nnode; k++) {
            ends += s->node[k].kind == S_BLOCK && s->node[k].end > from && s->node[k].end < to;
        }
        if (inner > chained && s->node[inner].kind == S_IF && s->node[inner].line == to && room > ends && is_inside(s, node_at(s, from), chained + 1)
            && l->p->want[m[i + 1].at] >> 16 != 0x1000) {    // the arm before has returned, or its jump would be recorded here
            finding(l, to, m[i + 1].theirs, "%s, not `} else if`: the last statement before it is on line %d, so there is a brace on a line in between",
                    room_after(l, chained) > 0 ? "an `if` of its own after the block, or `else { if (...) ... }`" : "an `if` of its own after the block", m[i].theirs);
            continue;
        }
        int arm = -1;                                        // an else block with nothing but an if in it
        for (int k = 1; k < s->nnode; k++) {
            const Node *b = &s->node[k];
            if (b->kind == S_BLOCK && b->arm == 2 && b->nstmt == 1 && !b->ndecl && s->node[k + 1].kind == S_IF && s->node[k + 1].line == to && b->line > from) {
                arm = k;
            }
        }
        if (arm >= 0 && !room && is_inside(s, node_at(s, from), s->node[arm].parent)) {
            finding(l, to, m[i + 1].theirs, "`} else if (...)`, or without an `else` at all after a one-line arm: it is on the line after the statement before it");
            continue;
        }
        for (int k = 1; k < s->nnode; k++) {                 // blocks that close between the two and need a brace
            const Node *b = &s->node[k];
            if (b->kind != S_BLOCK || b->end <= from || b->end >= to || b->parent < 0) {
                continue;
            }
            const Node *of = &s->node[b->parent];
            int second = 0, inner = k + 1 < s->nnode && s->node[k + 1].parent == k ? s->node[k + 1].kind : -1;
            int bare = of->kind != S_IF || (b->nstmt == 1 && without_braces(l, of));
            int needs = b->nstmt + b->ndecl > (bare && !b->ndecl) && !on_one_line(s, m, count, k);
            if (b->arm == 2 && b->nstmt == 1 && !b->ndecl && inner == S_IF) {
                chain = k + 1;                               // `else { if (...) ... }`: without room for its brace it is an `else if`
                chains++;
                needs = 0;
            }
            if (of->kind == S_IF && b->arm == 1 && of->else_line == b->end) {          // "} else {" needs a line for either block
                for (int q = k + 1; q < s->nnode; q++) {
                    second |= s->node[q].kind == S_BLOCK && s->node[q].parent == b->parent && s->node[q].arm == 2 && s->node[q].nstmt + s->node[q].ndecl > 1;
                }
                needs |= second;
                other = needs ? k : other;
            }
            if (needs) {
                need++;
                which = k;
                outermost = outermost < 0 ? k : outermost;
            }
        }
        if (need <= room && need + chains > room) {
            finding(l, s->node[chain].line, line_of(m, count, s->node[chain].line), "`} else if (...)`: the original has no line for the closing brace of an `else { ... }` around this `if`");
            continue;
        }
        if (need <= room) {
            continue;
        }
        int before = node_at(s, from), jumps = before >= 0 && s->node[before].kind >= S_RETURN && s->node[before].kind <= S_GOTO;
        const Node *of = &s->node[s->node[outermost].parent];
        const char *advice = other >= 0 && jumps ? "the `else` is probably only the code after the block" :
            other >= 0 ? "the first arm probably returns early" :
            jumps && node_at(s, to) >= 0 && s->node[node_at(s, to)].kind == S_IF && s->node[node_at(s, to)].line == to ? "the `if` after it is probably an `} else if (...)`" :
            jumps ? "what follows is probably its `else`" :
            s->node[outermost].arm == 2 ? "no `else` around it: the arm before returns early, or it is an `else if`" :
            of->kind == S_IF ? "probably an early `return` or `continue` for the opposite condition, or an `else if`" : "probably another form of the loop or a jump out of it";
        char lines[120] = "";
        snprintf(lines, sizeof lines, "`%s` of line %d", of->kind <= S_SWITCH ? kind_word[of->kind] : "block", of->line);
        if (need > 1) {
            size_t a = strlen(lines);
            snprintf(lines + a, sizeof lines - a, " to the `%s` of line %d", kind_word[s->node[s->node[which].parent].kind], s->node[s->node[which].parent].line);
        }
        finding(l, from, m[i].theirs, "room for %d closing brace%s before the next statement (original line %d), yours has %d, from the %s: %s", room, room == 1 ? "" : "s", m[i + 1].theirs,
                need, lines, advice);
    }
    free(m);
}

// Everything the records say about one function whose code matches. NULL when our source couldn't be read.
static Lines *check_lines(const Pair *p, const char *const *text, int ntext)
{
    Lines *l = read_lines(p, text, ntext);
    if (!l->tree || !l->nrec[ORIG]) {
        return NULL;
    }
    check_loops(l);
    check_first(l);
    check_blocks(l);
    check_codeless(l);
    check_starts(l);
    check_room(l);
    if (l->nfound[0] + l->nfound[1]) {
        qsort(l->found, (size_t) (l->nfound[0] + l->nfound[1]), sizeof *l->found, by_place);
    }
    return l;
}

#endif
