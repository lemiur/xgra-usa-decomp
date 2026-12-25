// draft_lines.h -- what the free lines between the statements say: early returns, else-if chains, initial values
//
// Every closing brace takes a line, and the original has braces around single statements too, unless they stand on the
// line of the if: of 1,060 such ifs with the statement on the next line, 8 have no room for a brace.  Where the original has fewer lines between two statements than the draft needs for
// its braces, a block wasn't closed there: the code before it returned early, or an "else" went on with it.  A statement
// is noted at its last line, a condition at its first, so there can only be less room than it looks.

#ifndef DRAFT_LINES_H
#define DRAFT_LINES_H

#include "draft_shape.h"

static bool leaves(const St *s);
static bool own_line(const St *s);

static St *last_of(St *s)
{
    while (s && s->next) {
        s = s->next;
    }
    return s;
}

// The line of the last code in a statement, and how many lines its closing braces need after that
static int tail_line(St *s, int *braces)
{
    St *in = s->other ? s->other : s->body;

    *braces = 0;
    if (s->kind == S_DO) {
        return 0;                                          // the condition's own line isn't kept
    }
    if (s->kind == S_SWITCH) {
        St *c = last_of(s->body);
        in = c ? c->body : NULL;
    }
    if (s->kind != S_IF && s->kind != S_WHILE && s->kind != S_FOR && s->kind != S_SWITCH) {
        return s->line;
    }
    if (!in) {
        *braces = s->kind != S_WHILE || s->e;              // while (1) { } has the line of its brace
        return s->line;
    }
    int line = tail_line(last_of(in), braces);
    if (s->kind == S_IF && in == s->body && !in->next && in->line == s->line) {
        return line;                                       // if (x) y;
    }
    if (in == s->other && in->kind == S_IF && !in->next && !own_line(in)) {
        return line;                                       // } else if (x) {: one brace for the whole chain
    }
    ++*braces;
    return line;
}

static int first_line(St *s)
{
    return s->kind == S_FOR && s->init && s->init->line ? s->init->line : s->line;
}

typedef struct {
    int leave;                    // what running off the end of the list does: S_RETURN, S_CONTINUE, or 0
    int line;                     // of what comes after it,
    int braces;                   // after so many closing braces
    bool exact;                   // that is the function's own closing brace: nobody leaves a blank line before it
} Ends;

static int tight;                 // places where the braces still don't fit
static FILE *tight_out;

static int missing(St *s, const Ends *e)                   // lines that the braces after s lack; negative: lines left over
{
    int braces, line = tail_line(s, &braces);

    return line && e->line > line ? braces + e->braces - (e->line - line - 1) : -99;
}

static St *jump_to(int kind, St *from)
{
    St *s = NEW(St);

    s->kind = kind;
    s->line = 0;
    s->addr = from->addr;
    s->block = from->block;
    return s;
}

static bool turned_float(const Node *n)                    // !(x < y): the source had x < y
{
    return n->op == N_LNOT && n->a->op >= N_FLT && n->a->op <= N_FGE;
}

static bool open_if(const St *s)
{
    return s->kind == S_IF && !s->other && s->body && !s->text && s->body->line;
}

// if (c) { ... } at the end of a function or a loop, or if (!c) { return; } ... ?  For integers the code tells (a jump
// around a jump), for a float test it doesn't.  Three lines from the test to the first statement have room for the second,
// and where the braces don't fit at the end, one of the ifs that end there is that.  In the same way if (c) { a; } else { b; }
// is if (c) { a; return; } b; where the else has no room for its brace.
static St *guards(St *list, const Ends *e)
{
    while (e->leave && list) {
        St *last = last_of(list), *best = NULL;
        int short_of = missing(last, e), gap = 1;

        if (last->kind == S_IF && last->other && last->body && short_of > 0 && !old_compiler) {
            St *s = last;
            while (s->other && s->other->kind == S_IF && !s->other->next && !own_line(s->other) && s->other->body) {
                s = s->other;
            }
            if (!s->other) {
                break;
            }
            for (St *k = last;; k = k->other) {            // every branch before the last else leaves
                if (!leaves(k->body)) {
                    last_of(k->body)->next = jump_to(e->leave, k);
                }
                if (k == s) {
                    break;
                }
            }
            last->next = s->other;
            s->other = NULL;
            continue;
        }
        for (St *s = last; s && open_if(s); s = last_of(s->body)) {
            int g = first_line(s->body) - s->line;
            if (turned_float(s->e) && g >= 3) {
                best = s;
                break;
            }
            if (short_of > 0 && g > gap && turned_float(s->e)) {
                best = s;
                gap = g;
            }
        }
        if (!best) {
            break;
        }
        if (best != last) {                                // further in
            Ends in = *e;
            in.braces++;
            St *was = last->body;
            last->body = guards(last->body, &in);
            if (last->body == was && last_of(was) == best && best->body && best->body->kind != e->leave) {
                break;
            }
            if (missing(last, e) == short_of) {
                break;
            }
            continue;
        }
        best->e = negate(best->e);
        best->next = best->body;
        best->body = jump_to(e->leave, best);
    }
    return list;
}

static bool chooses(const Node *n, int depth)              // is there a ?: in it?
{
    if (!n || depth > 60) {
        return false;
    }
    for (int i = 0; i < n->nargs; i++) {
        if (chooses(n->arg[i], depth + 1)) {
            return true;
        }
    }
    return n->op == N_COND || chooses(n->a, depth + 1) || chooses(n->b, depth + 1) || chooses(n->c, depth + 1);
}

static bool is_compare(const Node *n)
{
    return n->op == N_LNOT || (n->op >= N_FEQ && n->op <= N_FGE);
}

// Is if (x) { } else { a; } the same code as if (!x) { a; }?  Found by compiling: when x is a || b, or when its last part is
// one, or a < or > of floats.  It isn't for a single test of a number, for a && b and for f == 1.0f.
static bool same_without_else(const Node *c)
{
    while (c->op == N_LNOT) {
        c = c->a;
        if (c->op == N_LAND) {
            return false;
        }
    }
    while (c->op == N_LAND) {
        c = c->b;
        c = c->op == N_LNOT ? c->a : c;
    }
    return c->op == N_LOR || (c->op >= N_FLT && c->op <= N_FGE);
}

// A float compare without a branch.  In x * (c ? 1.0f : -1.0f) < y the compiler first does the compare for each arm, and
// then does the whole again; that needs no words.  Otherwise it is an if with nothing under it.
static St *idle_compares(St *s)
{
    St *first = NULL, **tail = &first;

    for (; s; s = s->next) {
        s->body = idle_compares(s->body);
        s->other = idle_compares(s->other);
        if (s->kind == S_IF && s->body && s->text && !eq(s->text, "case")) {
            s->text = NULL;                                // it only says what the branch would be without its code
        }
        // if (a) { if (b) { ... } } with one record for both is if (a && b) { ... }
        for (St *in = s->body; s->kind == S_IF && !s->text && !s->other && in && in->kind == S_IF && !in->next && !in->other && in->body && !in->text && in->line == s->line && note_at(fn->file, in->addr) < 0; in = s->body) {
            s->e = node(N_LAND, s->e, in->e);
            s->body = in->body;
        }
        if (s->kind == S_LOADED && is_compare(s->e)) {
            St *t = s->next;
            while (t && t->kind == S_LOADED) {
                t = t->next;
            }
            if (t && t->line == s->line && (t->kind == S_STORE || t->kind == S_IF || t->kind == S_RETURN || t->kind == S_CALL) && (chooses(t->e, 0) || chooses(t->to, 0))) {
                continue;
            }
            const Node *c = s->e->op == N_LNOT ? s->e->a : s->e;
            const Node *limit = c->op >= N_FEQ && c->op <= N_FGE ? c->b->op == N_FCONST ? c->b : c->a : c;
            if (limit->op == N_FCONST && (limit->k == 0x4F000000 || limit->k == 0x41E0000000000000)) {
                continue;                                  // x >= 2147483648.0f, a part of (unsigned int) x
            }
            s->kind = S_IF;
            s->text = "test";
        }
        if (s->kind == S_IF && s->text && !s->body && s->other && same_without_else(s->e)) {
            s->e = negate(s->e);
            s->body = s->other;
            s->other = NULL;
            s->text = NULL;
        }
        if (s->kind == S_IF && s->text && !s->body && s->other && s->other->kind == S_IF && !s->other->next && !s->other->text) {
            s->other->chained = true;                      // the jump over an empty branch has no line of its own
        }
        *tail = s;
        tail = &s->next;
    }
    *tail = NULL;
    return first;
}

// if (a != 1 && a != 2) { continue; } b; at the end of a loop is the same code as if (a == 1 || a == 2) { b; }.  Two lines
// from the test to b have no room for the jump and its brace.
static void nest(St *list, const Ends *e)
{
    for (St *s = list; s && e->leave && s->next; s = s->next) {
        St *jump = s->body;
        if (s->kind != S_IF || s->other || s->text || !jump || jump->next || jump->kind != e->leave || jump->e || (jump->line && jump->line != s->line)) {
            continue;
        }
        Node *c = s->e->op == N_LNOT ? s->e->a : s->e;
        int gap = first_line(s->next) - s->line, line, braces;
        if ((c->op != N_LAND && c->op != N_LOR) || gap < 1 || gap > 2) {
            continue;
        }
        line = tail_line(last_of(s->next), &braces);
        if (!line || !e->line || braces + 1 + e->braces > e->line - line - 1) {
            continue;
        }
        s->e = negate(s->e);
        s->body = s->next;
        s->next = NULL;
        return;
    }
}

// if (x) { } else { a; } where a is the last thing: if (x) { return; } a;
static void jump_from_empty(St *list, const Ends *e)
{
    for (St *s = list; s; s = s->next) {
        St *n = s->next;
        int leave = !n ? e->leave : n->next || (n->kind == S_RETURN && n->e) || (n->kind != S_BREAK && n->kind != S_CONTINUE && n->kind != S_RETURN) ? 0 : n->kind;
        if (s->kind == S_IF && s->text && !s->body && s->other && leave && !eq(s->text, "test")) {
            s->text = NULL;
            s->body = jump_to(leave, s);
            s->next = s->other;
            s->other = NULL;
            last_of(s->next)->next = n;
        }
    }
}

static St *by_room(St *list, const Ends *e)
{
    jump_from_empty(list, e);
    nest(list, e);
    // else-if chains, from the end: the if after a block that left stands on the line of its closing brace
    for (int n = !old_compiler; n;) {
        n = 0;
        for (St *s = list; s && s->next; s = s->next) {
            St *t = s->next;
            Ends to = { 0, t->line, 0, false };
            bool deeper = t->next && t->kind == S_IF && !t->other && t->body && leaves(t->body) && t->next->kind == S_IF && missing(t, &(Ends) { 0, t->next->line, 0, false }) > 0;
            if (s->kind == S_IF && !s->other && s->body && leaves(s->body) && t->kind == S_IF && !t->text && !deeper && missing(s, &to) == 1) {
                s->other = t;
                t->chained = true;
                s->next = t->next;
                t->next = NULL;
                n = 1;
                break;
            }
        }
    }
    // the last return of a function: one line left over before the brace is that of an "else"
    if (e->exact && list && list->next && !old_compiler) {
        St *s = list;
        while (s->next->next) {
            s = s->next;
        }
        St *t = s->next, *in = s;
        while (in->kind == S_IF && in->other && !in->other->next && in->other->kind == S_IF && in->body && leaves(in->body)) {
            in = in->other;
        }
        if (t->kind == S_RETURN && t->e && in->kind == S_IF && !in->other && in->body && leaves(in->body) && last_of(in->body)->kind == S_RETURN && !in->text && missing(t, e) == -1) {
            in->other = t;
            s->next = NULL;
        }
    }
    list = guards(list, e);
    for (St *s = list; s; s = s->next) {
        Ends in = { 0, s->next ? s->next->line : e->line, s->next ? 1 : e->braces + 1, !s->next && e->exact };
        if (s->next && s->next->kind == S_FOR && s->next->init) {
            in.line = first_line(s->next);
        }
        switch (s->kind) {
        case S_IF:
            in.leave = s->next ? 0 : e->leave;
            if (s->other) {
                Ends to = in;
                St *o = s->other;
                int braces, last = tail_line(last_of(s->body ? s->body : s), &braces);
                if (o->kind == S_IF && !o->next && own_line(o) && s->body && last && o->line - last - 1 == braces) {
                    o->chained = true;                     // no line for the brace of "} else {"
                }
                to.line = o->line;
                to.exact = false;
                to.braces = o->kind == S_IF && !o->next && !own_line(o) ? 0 : 1;
                s->body = by_room(s->body, &to);
                in.braces -= o->kind == S_IF && !o->next && !own_line(o);
                s->other = by_room(s->other, &in);
            } else {
                s->body = by_room(s->body, &in);
            }
            break;
        case S_WHILE: case S_FOR:
            in.leave = S_CONTINUE;
            in.exact = false;
            s->body = by_room(s->body, &in);
            break;
        case S_DO:
            s->body = by_room(s->body, &(Ends) { 0, 0, 0, false });
            break;
        case S_SWITCH:
            for (St *c = s->body; c; c = c->next) {
                Ends to = { 0, c->next && c->next->body ? c->next->body->line : c->next ? 0 : in.line, c->next ? c->next->nlabels : in.braces, false };
                c->body = by_room(c->body, &to);
            }
            break;
        }
        if (s->kind == S_IF || s->kind == S_WHILE || s->kind == S_FOR) {
            int m = s->next ? missing(s, &(Ends) { 0, first_line(s->next), 0, false }) : e->exact ? missing(s, e) : 0;
            if (m > 0) {
                int braces, line = tail_line(s, &braces);
                tight++;
                if (tight_out) {
                    fprintf(tight_out, "%s %s: original %d-%d, %d short\n", files[fn->file].name, fn->name, line, s->next ? first_line(s->next) : e->line, m);
                }
            }
        }
    }
    return list;
}

// ---------------------------------------------------------------- initial values

// The records after the prologue: normally the line of the first declaration, without code, then the first statement.
// When the first one has code, that declaration has an initial value, and so do those on the lines right after it.
static bool declared_with_value(const St *s, const Local *l, int *last)
{
    File *f = &files[fn->file];
    int i = note_at(fn->file, fn->addr);

    while (i >= 0 && i < f->nl && f->line[i].addr == fn->addr) {
        i++;
    }
    while (i >= 0 && i < f->nl && f->line[i].line == line_at(fn->file, fn->addr)) {        // 2.95.3 repeats the function's line where it stores the parameters
        i++;
    }
    if (i < 0 || i >= f->nl || f->line[i].addr >= fn->addr + fn->size || !s->line) {
        return false;
    }
    int first = f->line[i].line;
    bool code = i + 1 >= f->nl || f->line[i + 1].addr != f->line[i].addr;
    if (code && s->line == first) {
        *last = s->line;
        return true;
    }
    if (*last && s->line == *last + 1) {
        *last = s->line;
        return true;
    }
    if (!code && !*last) {                                 // int i; int k = 0; with one declaration on each line
        int before = 0;
        for (int k = 0; k < fn->nl; k++) {
            before += !fn->l[k].hidden && fn->l[k].order < l->order;
        }
        for (int k = 0; k < fn->ns; k++) {
            before += fn->s[k]->order < l->order;
        }
        if (before && s->line == first + before && f->line[i + 1].line == s->line) {
            *last = s->line;
            return true;
        }
    }
    return false;
}

// The same in a nested block: it begins with a line record without code for its first declaration, unless that one has a value.
static bool declared_with_value_inside(const St *s, const Local *l, int *last)
{
    File *f = &files[fn->file];
    int i = note_at(fn->file, l->lo);

    if (!l->block || !s->line) {
        return false;
    }
    if (*last) {
        if (s->line != *last + 1) {
            return false;
        }
    } else if (i < 0 || f->line[i].line != s->line || (i > 0 && f->line[i - 1].addr == l->lo) || (i + 1 < f->nl && f->line[i + 1].addr == l->lo)) {
        return false;
    }
    *last = s->line;
    return true;
}

#endif
