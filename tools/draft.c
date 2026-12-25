// draft.c -- writes a first C draft of the game's functions from the retail code and its debug records
//
//   draft NAME...            the drafts of these functions, on standard output
//   draft game/game_mnu.c    a whole source file
//   draft all -o DIR         every source file, under DIR
//     -skip FILE             leave out the functions listed in FILE, one per line
//     -exe FILE              the retail executable (default: the one that config/game.json names)
// HH_GAME=NAME works in games/NAME instead of the current folder.
//     -library FILE          prototypes of the library functions (default include/library.h)
//     -done DIR              leave out what the source files in DIR have already, and files with nothing left
//     -built DIR             objects of an earlier run: marks where the stack shows a test that left no code
//   draft -report DIR        the score by size, from DIR/compare.txt and the summary of the last measurement
//
// What it could not express is marked "??" in the output and counted in the summary.
// It is made for code that was compiled without optimisation; docs/idioms.md has the idioms.

#include <unistd.h>
#include "draft_data.h"
#include "draft_lines.h"

#include <sys/stat.h>

static FILE *dest;
static int out_line;              // lines written to the current file
static int last_line;             // original source line of the last thing printed

enum { WIDTH = 120 };

// Where to break a line so that at most `room` characters stay on it: outside as many parentheses as possible, there
// before && or || first, then after a comma, then before ? or :, then before + - * /.  -> 0 when there is no place
static int break_at(const char *s, int room, int *depth)
{
    int best = 0, best_depth = 99, best_kind = 9, d = *depth, at_best = d;

    for (int i = 0; s[i] && i <= room; i++) {
        int kind = 9;
        if (s[i] == '"' || s[i] == '\'') {
            char q = s[i];
            for (i++; s[i] && s[i] != q; i++) {
                i += s[i] == '\\' && s[i + 1];
            }
            continue;
        }
        if (s[i] == '/' && s[i + 1] == '*') {
            while (s[i] && !(s[i] == '*' && s[i + 1] == '/')) {
                i++;
            }
            continue;
        }
        if (s[i] == '(' || s[i] == '[' || s[i] == '{') {
            d++;
        } else if (s[i] == ')' || s[i] == ']' || s[i] == '}') {
            d--;
        }
        if (s[i] != ' ' || i < 8) {
            continue;
        }
        const char *n = s + i + 1;
        if (!strncmp(n, "&& ", 3) || !strncmp(n, "|| ", 3)) {
            kind = 1;
        } else if (s[i - 1] == ';') {
            kind = 0;
        } else if (s[i - 1] == ',') {
            kind = 2;
        } else if (!strncmp(n, "? ", 2) || !strncmp(n, ": ", 2)) {
            kind = 3;
        } else if (strchr("+-*/|&", n[0]) && n[1] == ' ') {
            kind = 4;
        } else if (s[i - 1] == '=' && s[i - 2] == ' ') {
            kind = 5;
        }
        if (kind == 9) {
            continue;
        }
        int cost = d + (kind != 5 && i < room / 4 ? 3 : 0), was = best_depth;
        if (cost < was || (cost == was && kind <= best_kind)) {
            best = i;
            best_depth = cost;
            best_kind = kind;
            at_best = d;
        }
    }
    *depth = at_best;
    return best;
}

// { a, b, c }, in a table that is too wide: the braces get lines of their own
static const char *wrapped_row(const char *line, int n)
{
    int pad = 0, level = 0;
    bool comma = n && line[n - 1] == ',';

    while (pad < n && line[pad] == ' ') {
        pad++;
    }
    int end = n - comma;
    if (n <= WIDTH || line[pad] == '"' || (line[pad] == '{' && line[end - 1] != '}') || strstr(fmt("%.*s", n, line), "// ")) {
        return fmt("%.*s", n, line);
    }
    bool braces = line[pad] == '{';
    char *in = braces ? fmt("%.*s", end - pad - 4, line + pad + 2) : fmt("%.*s", n - pad, line + pad), *r = "";
    int left = pad + (braces ? 4 : 0);
    while ((int) strlen(in) > WIDTH - left) {
        int at = break_at(in, WIDTH - left, &level);
        if (!at) {
            break;
        }
        r = fmt("%s%*s%.*s\n", r, left, "", at, in);
        in += at + 1;
    }
    r = fmt("%s%*s%s", r, left, "", in);
    return braces ? fmt("%*s{\n%s\n%*s}%s", pad, "", r, pad, "", comma ? "," : "") : r;
}

static const char *wrapped(const char *text, int depth)
{
    size_t n = strlen(text);
    int room = WIDTH - depth * 4, level = 0;
    char *r = "";
    const char *note = strstr(text, ": the debug info lists it and the stack frame has room for it");

    if (strchr(text, '\n') && !depth && strstr(text, " = {\n")) {
        for (const char *p = text, *e; *p; p = *e ? e + 1 : e) {
            e = p + strcspn(p, "\n");
            r = fmt("%s%s%s", r, wrapped_row(p, e - p), *e ? "\n" : "");
        }
        return r;
    }
    if ((int) n <= room || strchr(text, '\n') || text[0] == '#') {
        return text;
    }
    if (note) {
        return fmt("%.*s: the debug info and the stack frame have it", (int) (note - text), text);
    }
    if (strstr(text, "// ")) {
        return text;
    }
    while ((int) strlen(text) > room) {
        int at = break_at(text, room, &level);
        if (!at) {
            break;
        }
        r = fmt("%s%.*s\n%*s", r, at, text, depth * 4 + 8, "");
        text += at + 1;
        room = WIDTH - depth * 4 - 8;
    }
    return fmt("%s%s", r, text);
}

static void put(int depth, const char *text)
{
    for (int i = 0; game_phrase[i][0]; i++) {
        for (const char *at; (at = strstr(text, game_phrase[i][0]));) {
            text = fmt("%.*s%s%s", (int) (at - text), text, game_phrase[i][1], at + strlen(game_phrase[i][0]));
        }
    }
    text = wrapped(text, depth);
    fprintf(dest, "%*s%s\n", text[0] ? depth * 4 : 0, "", text);
    for (; *text; text++) {
        out_line += *text == '\n';
    }
    out_line++;
}

static const char *once_macro(St *body);

static const char *label_name(u32 addr)
{
    for (int i = 0; i < n_labels; i++) {
        if (labels[i] == addr) {
            return fmt("label%d", i + 1);
        }
    }
    return "label";
}

static void print_chain(St *s, int depth, bool first, int scope);
static int switch_scope(const St *s, int scope);
static int statement_scope(const St *s, int scope);
static void print_variables(int scope, int depth);
static int scope_now;             // the lexical block being printed
static bool after_label;          // a declaration can't follow a case label

static const char *simple_text(St *s)
{
    switch (s->kind) {
    case S_STORE:
        plain_step = old_compiler && !s->stepped && holds_load(s->to);
        const char *t = assign_text(s->to, s->size, s->flt, s->e, false).s;
        plain_step = false;
        return t;
    case S_COPY: return copy_text(s).s;
    case S_CALL: return call_text(s->e).s;
    }
    return NULL;
}

static bool leaves(const St *s)                            // does this list of statements end in a jump?
{
    if (!s) {
        return false;
    }
    while (s->next) {
        s = s->next;
    }
    return s->kind == S_BREAK || s->kind == S_CONTINUE || s->kind == S_RETURN || s->kind == S_GOTO;
}

// "} else if (x) {" is one line, noted at the jump over it.  A test with a line of its own stood in braces: "} else {", "if (x) {"
static bool own_line(const St *s)
{
    return (!s->text || s->body) && !s->chained && note_at(fn->file, s->addr) >= 0;
}

static const char nothing_under[] = "// nothing under this test in the release";      // the words that the rule checker looks for

static void print_if(St *s, int depth, const char *lead)
{
    Node *c = s->e;
    St *yes = s->body, *no = s->other;

    if (!yes && !no && old_compiler && !(s->text && eq(s->text, "test"))) {
        // 2.9 leaves the branches: one for if (x) { }, a jump around a jump when it ends in an || or has an empty else too
        const Node *last = c;
        while (last->op == N_LAND) {
            last = last->b;
        }
        put(depth, fmt("%sif (%s) {", lead, condition(c).s));
        put(depth + 1, nothing_under);
        if (s->text && last->op != N_LOR) {
            put(depth, "} else {");
            put(depth + 1, nothing_under);
        }
        problem("a test with nothing under it");
        put(depth, "}");
        last_line = s->line;
        return;
    }
    if (!yes && s->text && (no || eq(s->text, "test"))) {  // the code jumps around a jump: this branch was there
        put(depth, fmt("%sif (%s) {", lead, condition(c).s));
        put(depth + 1, nothing_under);
        problem("an empty branch");
        if (!no) {
            last_line = s->line;
            put(depth, "}");
            return;
        }
        last_line += 2;
    } else if (!yes && no) {
        c = negate(c);
        yes = no;
        no = NULL;
    }
    if (yes || !s->text) {
        put(depth, fmt("%sif (%s) {", lead, condition(c).s));
        if (!yes && !no) {                                 // the test alone would have left no branch
            put(depth + 1, "// ?? nothing is left of this branch, nor of the \"else if\" that must have followed");
            problem("a test with nothing under it");
        }
        print_chain(yes, depth + 1, true, scope_now);
        last_line++;
    }
    if (no) {
        if (no->kind == S_LOADED && !no->next && !(no->e->op >= N_FEQ && no->e->op <= N_FGE) && no->e->op != N_LNOT) {
            put(depth, fmt("} else if (%s) {", condition(no->e).s));
            put(depth + 1, nothing_under);
            put(depth, "} else {");
            put(depth + 1, nothing_under);
            put(depth, "}");
            problem("a test with nothing under it");
            return;
        }
        if (no->kind == S_IF && !no->next && !statement_scope(no, scope_now) && !own_line(no)) {
            print_if(no, depth, "} else ");
            return;
        }
        put(depth, "} else {");
        print_chain(no, depth + 1, true, scope_now);
        last_line++;
    } else if (yes && s->empty_else) {
        put(depth, "} else {");
        put(depth + 1, nothing_under);
    }
    put(depth, "}");
}

static void print_switch(St *s, int depth)
{
    CE e = rv(s->e, NULL);
    int outer = scope_now;

    if (is_ptr(e.t) && s->body && !s->body->next && s->body->nlabels == 1 && !s->body->labels[0].value) {
        put(depth, fmt("if (%s) {", e.s));                 // no pointer is switched on: the first branch must be empty
        put(depth + 1, nothing_under);
        problem("a test with nothing under it");
        put(depth, "} else {");
        print_chain(s->body->body, depth + 1, true, scope_now);
        put(depth, "}");
        last_line++;
        return;
    }
    put(depth, fmt("switch (%s) {", e.s));
    for (int inner; (inner = switch_scope(s, scope_now)) != 0;) {          // variables that several cases share
        fn->b[inner].open = true;
        print_variables(inner, depth + 1);
        put(0, "");
        scope_now = inner;
    }
    bool text = false;                                     // a switch over characters
    for (St *c = s->body; c; c = c->next) {
        for (int i = 0; i < c->nlabels; i++) {
            text |= number(c->labels[i].value, e.t).s[0] == '\'';
        }
    }
    for (St *c = s->body; c; c = c->next) {
        if (c->is_default && !c->nlabels) {
            put(depth, "default:");
        } else {
            for (int i = 0; i < c->nlabels; i++) {
                put(depth, fmt("case %s:", text && !c->labels[i].value ? "'\\0'" : number(c->labels[i].value, e.t).s));
            }
            if (c->is_default) {
                put(depth, "default:");
            }
        }
        last_line = c->body && c->body->line ? c->body->line : last_line;
        after_label = true;
        print_chain(c->body, depth + 1, true, scope_now);
        after_label = false;
        if (!leaves(c->body)) {
            if (c->next || !c->body || !old_compiler) {    // 2.9 has a jump for the last break; too
                put(depth + 1, c->next ? "// fall through" : "break;");
            }
        }
        last_line++;
    }
    put(depth, "}");
    last_line++;
    scope_now = outer;
}

static void print_statement(St *s, int depth)
{
    const char *t;

    switch (s->kind) {
    case S_STORE: case S_COPY: case S_CALL:
        put(depth, fmt("%s;", simple_text(s)));
        break;
    case S_LOADED: {                                       // a value nobody uses
        CE v;
        Node *n = s->e;
        if (!is_compare(n)) {
            put(depth, fmt("if (%s) {", condition(n).s));
            put(depth + 1, nothing_under);
            put(depth, "} else {");
            put(depth + 1, nothing_under);
            put(depth, "}");
            problem("a test with nothing under it");
        } else {
            v = condition(n);
            char *c = fmt("%s", v.s);
            for (char *p = c; *p; p++) {                   // comments don't nest
                if ((p[0] == '/' && p[1] == '*') || (p[0] == '*' && p[1] == '/')) {
                    p[0] = p[1] = ' ';
                }
            }
            put(depth, fmt("// ?? computed and not used: %s", c));
            problem("a value nobody uses");
        }
        break;
    }
    case S_EXPR:
        put(depth, s->text[0] == '/' ? s->text : fmt("%s;", s->text));
        break;
    case S_IF:
        print_if(s, depth, "");
        break;
    case S_WHILE:
        put(depth, fmt("while (%s) {", s->e ? condition(s->e).s : "1"));
        print_chain(s->body, depth + 1, true, scope_now);
        put(depth, "}");
        last_line++;
        break;
    case S_FOR: {
        char *step = "", *init = "";
        for (St *q = s->step; q; q = q->next) {
            t = simple_text(q);
            if (!t) {
                problem("a statement in the step of a for loop");
                t = "0 /* ?? */";
            }
            step = fmt("%s%s%s", step, step[0] ? ", " : "", t);
        }
        for (St *q = s->init; q; q = q->next) {
            init = fmt("%s%s%s", init, init[0] ? ", " : "", simple_text(q));
        }
        in_loop_test = true;
        const char *test = s->e ? condition(s->e).s : "";
        in_loop_test = false;
        put(depth, fmt("for (%s;%s%s;%s%s) {", init, s->e ? " " : "", test, step[0] ? " " : "", step));
        print_chain(s->body, depth + 1, true, scope_now);
        put(depth, "}");
        last_line++;
        break;
    }
    case S_DO:
        if (!s->e && (t = once_macro(s->body))) {
            put(depth, fmt("%s;", t));
            break;
        }
        put(depth, "do {");
        print_chain(s->body, depth + 1, true, scope_now);
        put(depth, fmt("} while (%s);", s->e ? condition(s->e).s : "0"));
        last_line++;
        break;
    case S_SWITCH:
        print_switch(s, depth);
        break;
    case S_BREAK:
        put(depth, "break;");
        break;
    case S_CONTINUE:
        put(depth, "continue;");
        break;
    case S_RETURN:
        if (s->e && is_struct(fn->ret) && size_of(fn->ret) > 8) {
            put(depth, fmt("return %s;", struct_value(s->e, s->size, fn->ret).s));
            break;
        }
        if (s->e && s->e->op == N_LOAD && !s->e->flt && s->e->size == 4 && !is_float(fn->ret)) {
            CE v = rv(s->e, fn->ret);
            if (v.t && is_float(v.t)) {                    // the bits of a float, for a script's parameter
                put(depth, fmt("return *(%s) &%s;", declare(pointer_to(fn->ret), ""), v.s));
                break;
            }
        }
        put(depth, s->e ? fmt("return %s;", convert(rv(s->e, fn->ret), fn->ret).s) : "return;");
        break;
    case S_GOTO:
        problem("a goto");
        put(depth, fmt("goto %s;    // ??", label_name(s->label)));
        break;
    case S_LABEL:
        put(depth > 0 ? depth - 1 : 0, fmt("%s:", label_name(s->label)));
        break;
    }
}

// Three assignments on one line, to x, y and z, came from a macro.  RenderWare's own are known by name; for the one that
// sets three constants library.h has a name of ours.
static bool like(const char *a, const char *b, char member)
{
    for (; *a && *b; a++, b++) {
        if (*a == *b) {
            continue;
        }
        if (*a != 'x' || *b != member || isalnum((u8) a[1]) || a[1] == '_' || (a[-1] != '.' && a[-1] != '>')) {
            return false;
        }
    }
    return !*a && !*b;
}

// "&p->pos" for "(&p->pos)->x", "&v" for "v.x"; NULL when s isn't the member of anything
static const char *object_of(const char *s, size_t n)
{
    int depth = 0;

    for (size_t i = 0; i < n; i++) {
        depth += (s[i] == '(' || s[i] == '[') - (s[i] == ')' || s[i] == ']');
        if (s[i] == ' ' && !depth) {
            return NULL;
        }
    }
    if (n > 3 && !strncmp(s + n - 3, "->x", 3)) {
        n -= 3;
        return s[0] == '(' && s[n - 1] == ')' ? dupn(s + 1, n - 2) : dupn(s, n);
    }
    if (n > 2 && !strncmp(s + n - 2, ".x", 2)) {
        return fmt("&%s", plain(dupn(s, n - 2)));
    }
    return NULL;
}

static const char *vector_macro(St *s)
{
    St *q = s->next, *u = q ? q->next : NULL;
    const char *t[3], *eq1, *to, *e, *op = NULL, *a, *b;
    int p = problems, depth = 0;

    if (s->kind != S_STORE || !q || !u || q->kind != S_STORE || u->kind != S_STORE || s->line != q->line || s->line != u->line || !s->line) {
        return NULL;
    }
    if (s->to->a == NULL && s->to->op != N_FRAME) {
        return NULL;
    }
    t[0] = simple_text(s);
    t[1] = simple_text(q);
    t[2] = simple_text(u);
    if (problems != p) {
        problems = p;
        return NULL;
    }
    eq1 = strstr(t[0], " = ");
    e = strstr(t[0], "= ");
    if (!e) {
        return NULL;
    }
    to = object_of(t[0], (eq1 ? eq1 : e - 2) - t[0]);
    if (!to) {
        return NULL;
    }
    if (like(t[0], t[1], 'y') && like(t[0], t[2], 'z')) {
        char sign = eq1 ? 0 : e[-1];
        e += 2;
        for (const char *c = e; *c; c++) {
            depth += (*c == '(' || *c == '[') - (*c == ')' || *c == ']');
            if (*c == ' ' && !depth && c[2] == ' ' && !op) {
                op = c + 1;
            }
        }
        if (sign) {                                        // v.x -= w.x
            b = object_of(e, strlen(e));
            if (b && (sign == '-' || sign == '+')) {
                return fmt("%s(%s, %s, %s)", sign == '-' ? "RwV3dSub" : "RwV3dAdd", to, to, b);
            }
            return sign == '*' && !b ? fmt("RwV3dScale(%s, %s, %s)", to, to, e) : NULL;
        }
        if (!op) {
            return eq1 ? fmt("SET_VECTOR(%s, %s, %s, %s)", to, e, strstr(t[1], " = ") + 3, strstr(t[2], " = ") + 3) : NULL;
        }
        a = object_of(e, op - 1 - e);
        b = object_of(op + 2, strlen(op + 2));
        if (a && b && (*op == '-' || *op == '+')) {
            return fmt("%s(%s, %s, %s)", *op == '-' ? "RwV3dSub" : "RwV3dAdd", to, a, b);
        }
        if (a && !b && *op == '*') {
            const char *k = op + 2;
            int d = 0;
            bool one = true;                               // a single factor
            for (const char *c = k; *c; c++) {
                d += (*c == '(' || *c == '[') - (*c == ')' || *c == ']');
                one &= d || *c != ' ';
            }
            if (one) {
                return fmt("RwV3dScale(%s, %s, %s)", to, a, k[0] == '(' && k[strlen(k) - 1] == ')' ? dupn(k + 1, strlen(k) - 2) : k);
            }
        }
        return NULL;
    }
    if (eq1) {                                             // three values
        const char *v[3];
        int n = eq1 - t[0];
        for (int i = 0; i < 3; i++) {
            const char *x = strstr(t[i], " = ");
            if (!x || x - t[i] != n || !like(dupn(t[0], n), dupn(t[i], n), "xyz"[i]) || strstr(x + 3, " = ")) {
                return NULL;
            }
            v[i] = x + 3;
        }
        return fmt("SET_VECTOR(%s, %s, %s, %s)", to, v[0], v[1], v[2]);
    }
    return NULL;
}

// The same for the four parts of a colour
static const char *color_macro(St *s)
{
    static const char *const part[] = { "red = ", "green = ", "blue = ", "alpha = " };
    const char *v[4], *to = NULL;
    int p = problems, f = folded;
    St *q = s;

    for (int i = 0; i < 4; i++, q = q->next) {
        if (!q || q->kind != S_STORE || q->line != s->line || !s->line) {
            return NULL;
        }
        const char *t = simple_text(q), *at = strstr(t, part[i]);
        folded = f;
        if (problems != p) {
            problems = p;
            return NULL;
        }
        if (!at || at < t + 3 || strstr(at + strlen(part[i]), " = ")) {
            return NULL;
        }
        v[i] = at + strlen(part[i]);
        const char *head = dupn(t, at - t);
        if (to && !eq(to, head)) {
            return NULL;
        }
        to = head;
    }
    size_t n = strlen(to);
    const char *name = "SET_COLOR";
    if (n > 15 && !strcmp(to + n - 15, ")->u.els.color.") && !strncmp(to, "(&", 2)) {            // RenderWare's
        name = "RwIm2DVertexSetIntRGBA";
        to = dupn(to + 1, n - 16);
    } else if (n > 13 && !strcmp(to + n - 13, ".u.els.color.")) {
        name = "RwIm2DVertexSetIntRGBA";
        to = fmt("&%s", dupn(to, n - 13));
    } else if (n > 3 && !strcmp(to + n - 3, ")->") && !strncmp(to, "(&", 2)) {
        to = dupn(to + 1, n - 4);
    } else {
        return NULL;
    }
    return fmt("%s(%s, %s, %s, %s, %s)", name, to, v[0], v[1], v[2], v[3]);
}

// RenderWare's macros that are a do { } while (0): this is the body of one
static const char *once_macro(St *body)
{
    static const char *const unit[] = {
        "->right.x = %s->up.y = %s->at.z = 1.0f", "->right.y = %s->right.z = %s->up.x = 0.0f", "->up.z = %s->at.x = %s->at.y = 0.0f",
        "->pos.x = %s->pos.y = %s->pos.z = 0.0f", "->flags |= 0x20003" };
    int count = folded, p = problems, n = 0;
    const char *m = body ? vector_macro(body) : NULL, *t;

    if (m && !body->next->next->next && !strncmp(m, "RwV3d", 5)) {
        const char *open = strchr(m, '(');
        return fmt("%.*sMacro%s", (int) (open - m), m, open);
    }
    folded = count;
    m = body && !m ? color_macro(body) : NULL;
    if (m && !body->next->next->next->next && !strncmp(m, "RwIm2D", 6)) {
        return m;
    }
    folded = count;
    t = body ? simple_text(body) : NULL;
    if (t && !body->next && (m = strstr(t, "->object.flags = "))) {
        return fmt("RpGeometrySetFlags(%.*s, %s)", (int) (m - t), t, m + 17);
    }
    const char *to = t && (m = strstr(t, "->right.x = ")) ? dupn(t, m - t) : NULL;
    for (St *q = body; to && q; q = q->next, n++) {
        const char *x = n < 5 ? simple_text(q) : NULL;
        if (!x || !eq(x, fmt("%s%s", to, fmt(unit[n], to, to)))) {
            to = NULL;
        }
    }
    problems = p;
    folded = count;
    return to && n == 5 ? fmt("RwMatrixSetIdentity(%s)", to) : NULL;
}

static bool in_scope(const St *s, int i)
{
    return s->addr >= fn->b[i].lo && s->addr < fn->b[i].hi;
}

static bool any_in_scope(const St *s, int i)               // of a list, or below it
{
    for (; s; s = s->next) {
        if ((in_scope(s, i) && s->kind != S_CASE) || any_in_scope(s->init, i) || any_in_scope(s->body, i) || any_in_scope(s->other, i) || any_in_scope(s->step, i)) {
            return true;
        }
    }
    return false;
}

static int cases_in_scope(const St *s, int i)
{
    int n = 0;

    for (const St *c = s->body; c; c = c->next) {
        n += any_in_scope(c->body, i);
    }
    return n;
}

static bool is_child(int i, int scope)                     // a block with variables just inside this one, not printed yet
{
    bool any = false;
    int up = fn->b[i].parent;

    for (int k = 0; k < fn->nl && !any; k++) {
        any = fn->l[k].block == i && !fn->l[k].hidden;
    }
    for (int k = 0; k < fn->ns && !any; k++) {
        any = fn->s[k]->block == i;
    }
    while (up && up != scope) {
        up = fn->b[up].parent;
    }
    return any && up == scope && !fn->b[i].open && !fn->b[i].lost;
}

// The block that has to be opened before this statement, because the statement or two parts of it are inside; or 0
static int statement_scope(const St *s, int scope)
{
    for (int i = 1; i < fn->nb; i++) {
        if (!is_child(i, scope)) {
            continue;
        }
        if (in_scope(s, i)) {
            return i;
        }
        if (s->kind == S_SWITCH ? false : any_in_scope(s->body, i) + any_in_scope(s->other, i) + (any_in_scope(s->init, i) || any_in_scope(s->step, i)) > 1) {
            return i;
        }
    }
    return 0;
}

static int switch_scope(const St *s, int scope)
{
    for (int i = 1; i < fn->nb; i++) {
        if (is_child(i, scope) && cases_in_scope(s, i) > 1) {
            return i;
        }
    }
    return 0;
}

// int a[] = { 1, 2 }; -- 2.9 works out the address twice when the value gives the array its size
static bool sized_by_value(const Local *l)
{
    int off = l->slot + fn_frame, seen = 0;

    for (u32 a = fn->addr; old_compiler && l->init && is_array(l->type) && a < fn->addr + fn->size; a += 4) {
        u32 w = insn(a);
        bool address = off ? OP(w) == 9 && RS(w) == 30 && IMM(w) == off : OP(w) == 0 && FN(w) == 45 && RS(w) == 30 && RT(w) == 0 && RD(w) != 29;
        seen = address ? seen + 1 : 0;
        if (seen == 2) {
            return true;
        }
    }
    return false;
}

static void print_variables(int scope, int depth)
{
    int unused = 0;

    for (int order = 0; order < fn->n_order; order++) {
        for (int i = 0; i < fn->ns; i++) {
            if (fn->s[i]->block == scope && fn->s[i]->order == order) {
                put(depth, variable_text(fn->s[i], depth));
            }
        }
        for (int i = 0; i < fn->nl; i++) {
            Local *l = &fn->l[i];
            if (l->block != scope || l->order != order || l->hidden) {
                continue;
            }
            const char *name = declare(l->type, l->name), *size = sized_by_value(l) ? strstr(name, fmt("%s[", l->name)) : NULL;
            if (size) {
                size += strlen(l->name) + 1;
                name = fmt("%.*s%s", (int) (size - name), name, strchr(size, ']'));
            }
            char *d = fmt("%s%s%s%s;", l->reg >= 0 ? "register " : "", name, l->init ? " = " : "", l->init ? l->init : "");
            if (!l->used && !l->touched) {
                d = fmt("%s    // %s", d, l->reg >= 0 ? "unused in the original as well: the debug info lists it" : unused++ ? "unused as well" : "unused in the original as well: the debug info lists it and the stack frame has room for it");
            }
            put(depth, d);
        }
    }
}

static bool only_leaves(const St *s)
{
    return s->kind == S_BREAK || s->kind == S_CONTINUE || s->kind == S_GOTO || s->kind == S_LABEL || (s->kind == S_RETURN && !s->e);
}

static void print_chain(St *s, int depth, bool first, int scope)
{
    int outer = scope_now;
    bool labelled = after_label;

    scope_now = scope;
    for (; s; s = s->next) {
        int inner = statement_scope(s, scope);
        after_label = labelled;
        labelled = false;
        if (inner) {
            bool all = first && !after_label;
            St *q = s, *end = s;
            for (; q; q = q->next) {                       // up to the last statement with a part inside
                St *rest = q->next;
                q->next = NULL;
                if (any_in_scope(q, inner)) {
                    end = q;
                }
                q->next = rest;
            }
            q = end->next;
            for (St *k = q; k; k = k->next) {
                all &= only_leaves(k);
            }
            fn->b[inner].open = true;
            after_label = false;
            if (all) {                                     // the whole body is the block
                print_variables(inner, depth);
                put(0, "");
                scope = scope_now = inner;
            } else {
                end->next = NULL;
                put(depth, "{");
                print_variables(inner, depth + 1);
                put(0, "");
                print_chain(s, depth + 1, true, inner);
                put(depth, "}");
                last_line++;
                end->next = q;
                s = end;
                first = false;
                continue;
            }
        }
        if (s->kind == S_LABEL && !s->next) {
            put(depth - 1, fmt("%s:", label_name(s->label)));
            put(depth, ";");
            continue;
        }
        if (!first && s->line > last_line + 1 && last_line) {
            put(0, "");                                    // the original had a blank line or a comment here
        }
        if (s->line) {
            last_line = s->line;
        }
        after_label = false;
        int count = folded;
        const char *macro = vector_macro(s), *color = macro ? NULL : color_macro(s);
        if (macro || color) {
            put(depth, fmt("%s;", macro ? macro : color));
            s = color ? s->next->next->next : s->next->next;
            first = false;
            continue;
        }
        folded = count;
        print_statement(s, depth);
        first = false;
    }
    scope_now = outer;
}

// ---------------------------------------------------------------- one function

static char *prototype(Func *f)
{
    char *s = "";

    for (int i = 0; i < f->np; i++) {
        s = fmt("%s%s%s%s", s, i ? ", " : "", f->p[i].reg >= 0 && !f->is_inline ? "register " : "", declare(f->p[i].type, f->p[i].name));
    }
    if (f->varargs) {
        s = fmt("%s, ...", s);
    }
    return fmt("%s%s%s(%s)", f->is_static ? "static " : "", f->is_inline ? "inline " : "", declare(f->ret, f->name), s[0] ? s : "void");
}

typedef struct {
    int any;                                               // instructions that use its variables
    u32 lo, hi;
} Group;


typedef struct {
    u32 pc;
    int off;
    bool store, first;                                     // a statement starts between the one before and this one
} Access;

// The parameters of an inline function start out in registers even at -O0.  One that ends up on the stack comes after the
// locals, isn't stored when nothing uses it, and is fetched into a register of its own.
static bool looks_inline(Func *f, bool file_has_some)
{
    int own = 0, shared = 0, first_local = fn_frame;

    if (!f->np) {
        return false;
    }
    for (int i = 0; i < f->nl; i++) {
        first_local = !f->l[i].hidden && f->l[i].reg < 0 && f->l[i].slot + fn_frame < first_local ? f->l[i].slot + fn_frame : first_local;
    }
    for (int i = 0; i < f->np; i++) {
        int slot = f->p[i].slot + fn_frame;
        bool stored = false;
        if (f->p[i].reg >= 0 || f->p[i].arg > 11 || is_struct(f->p[i].type) || size_of(f->p[i].type) != 4) {
            return false;
        }
        for (u32 a = f->addr; a < f->addr + 80 && a < f->addr + f->size; a += 4) {
            stored |= OP(insn(a)) == 43 && RS(insn(a)) == 30 && RT(insn(a)) == (u32) f->p[i].arg && IMM(insn(a)) == slot;
        }
        if (!stored || slot > first_local) {
            return true;
        }
        for (u32 a = f->addr; a + 8 < f->addr + f->size; a += 4) {
            u32 w = insn(a), x = insn(a + 4);
            if (OP(w) == 35 && RS(w) == 30 && IMM(w) == slot && OP(x) == 35 && RS(x) == RT(w)) {
                own += RT(x) < RT(w);              // v1 for the address although v0 is free
                shared += RT(x) == RT(w);
            }
        }
    }
    return file_has_some && own > 0 && !shared;
}

// f(char *s, ...) saves all the argument registers after its own parameters
static void find_varargs(void)
{
    for (int i = 0; i < n_funcs; i++) {
        Func *f = funcs[i];
        u32 saved = 0, all = 0;
        for (u32 a = f->addr; a < f->addr + 120 && a < f->addr + f->size; a += 4) {
            u32 w = insn(a);
            saved |= OP(w) == 63 && RS(w) == 30 ? 1u << RT(w) : 0;
        }
        for (int r = 4 + f->np; r < 12; r++) {
            all |= 1u << r;
        }
        f->varargs = f->np && all && (saved & all) == all;
    }
}

static bool has_inline(File *f)
{
    if (!f->inlines) {
        f->inlines = 1;
        for (int i = 0; i < f->nf; i++) {
            for (int k = 0; k < f->f[i]->np; k++) {
                f->inlines = f->f[i]->p[k].reg >= 0 ? 2 : f->inlines;
            }
        }
    }
    return f->inlines == 2;
}

// SN's compiler marks every nested block that has variables, and records them in front of the mark: nothing has to be guessed. The function's own
// block is marked, too, if it has variables. It starts behind the prologue and ends at the epilogue
static void exact_blocks(Func *f)
{
    int top = 0;

    for (int i = 0; i < f->nmark; i++) {
        top += f->mark[i].parent < 0;
    }
    File *in = &files[f->file];
    u32 start = f->addr;
    for (int i = 0; i < in->nl; i++) {                     // the second line of the function: the first is its opening
        if (in->line[i].addr > f->addr && in->line[i].addr < f->addr + f->size) {
            start = in->line[i].addr;
            break;
        }
    }
    bool own = top == 1 && f->mark[0].lo <= start && f->mark[0].hi + 16 >= fn_ret;
    f->nb = 1;
    f->b[0].open = false;
    for (int i = own; i < f->nmark; i++) {
        GROW(f->b, f->nb, f->cb);
        f->b[f->nb++] = (Scope) { f->mark[i].lo, f->mark[i].hi, f->mark[i].parent + 1 - own, false, f->mark[i].lo >= f->mark[i].hi };
    }
    for (int i = 0; i < f->nl + f->ns; i++) {
        bool stat = i >= f->nl;
        int k = stat ? i - f->nl : i, mark = stat ? k < f->marked_ns ? f->marked_s[k] : 0 : k < f->marked_nl ? f->marked_l[k] : 0;
        mark = mark ? mark - own : 0;
        if (stat) {
            f->s[k]->block = mark;
        } else {
            f->l[k].block = mark;
            f->l[k].used = false;
            f->l[k].lo = f->b[mark].lo;
            f->l[k].hi = f->b[mark].hi;
        }
    }
    f->split = 0;
}

static void prepare(Func *f)
{
    fn = f;
    fn_frame = 0;
    fn_ret = f->addr + f->size - 4;
    problems = 0;
    problem_text = NULL;
    n_labels = c_labels = 0;
    labels = NULL;
    n_all = c_all = 0;
    all_nodes = NULL;
    narrow = 0;
    for (int i = 0; i < f->np; i++) {
        f->p[i].used = false;
    }
    for (u32 a = f->addr; a < f->addr + f->size; a += 4) {
        u32 w = insn(a);
        if ((w & 0xFFFF0000) == 0x27BD0000 && IMM(w) < 0 && !fn_frame) {
            fn_frame = -IMM(w);
        }
        if (w == 0x03C0E82D) {                             // move sp, fp
            fn_ret = a;
        }
    }
    if (is_struct(f->ret) && size_of(f->ret) > 8 && (insn(fn_ret - 4) & 0xFFFF0000) == 0x8FC20000) {
        fn_ret -= 4;                                       // returns the address of the result
    }
    // the registers parameters arrive in
    int nr = 4 + (is_struct(f->ret) && size_of(f->ret) > 8), nf = 44;
    f->is_inline = f->np > 0;
    for (int i = 0; i < f->np; i++) {
        bool flt = is_float(f->p[i].type) && size_of(f->p[i].type) == 4;
        f->p[i].arg = flt ? nf++ : nr++;
        f->is_inline &= f->p[i].reg >= 0;                  // only an inline function keeps them all in registers
    }
    for (int i = 0; i < f->nl; i++) {                      // T p by value: the caller passes an address, kept in "T *p"
        f->l[i].hidden = false;
        for (int k = 0; k < f->np; k++) {
            f->l[i].hidden |= eq(f->l[i].name, f->p[k].name) && is_struct(f->p[k].type) && is_ptr(f->l[i].type);
        }
    }
    f->is_inline |= f->header || looks_inline(f, has_inline(&files[f->file]));
    exact_blocks(f);
    for (int i = 0; i < f->nl; i++) {
        f->l[i].touched = false;
    }
    for (u32 a = f->addr; a < f->addr + f->size; a += 4) {
        u32 w = insn(a);
        Local *l = RS(w) == 30 && OP(w) >= 8 && OP(w) != 15 ? slot_owner(IMM(w), a) : NULL;
        if (l) {
            l->touched = true;
        }
    }
}

// The parts of a braced initialiser that is computed
static const char *braced(Type *t, const Node *n, int off)
{
    Type *s = strip(t);
    const char *r = "";
    int last = -1;

    if (!is_array(t) && !is_struct(t)) {
        const char *r = NULL;
        for (int i = 0; i < n->nargs; i++) {
            Node *v = n->arg[i];
            int in = off - n->at[i];
            if (v->op == N_LOAD && v->a->op == N_ADDR && !var_at(v->a->k, fn->file) && at(v->a->k) && in >= 0 && in < v->size) {
                r = value_text(t, at(v->a->k + in), 1);    // copied from a constant without a name
            } else if (in == 0 && v->op != N_INIT) {
                r = convert(rv(v, t), t).s;
            }
        }
        return r;
    }
    if (is_array(t)) {
        int one = size_of(s->sub), count = one ? size_of(t) / one : 0;
        const char **v = mem(sizeof(*v) * (count + 1));
        for (int i = 0; i < count; i++) {
            v[i] = braced(s->sub, n, off + i * one);
            last = v[i] ? i : last;
        }
        for (int i = 0; i <= last; i++) {
            r = fmt("%s%s%s", r, i ? ", " : "", v[i] ? v[i] : is_array(s->sub) || is_struct(s->sub) ? "{ 0 }" : "0");
        }
    } else {
        const char **v = mem(sizeof(*v) * (s->nm + 1));
        for (int i = 0; i < s->nm; i++) {
            v[i] = braced(s->m[i].type, n, off + s->m[i].off / 8);
            last = v[i] ? i : last;
        }
        for (int i = 0; i <= last; i++) {
            r = fmt("%s%s%s", r, i ? ", " : "", v[i] ? v[i] : is_array(s->m[i].type) || is_struct(s->m[i].type) ? "{ 0 }" : "0");
        }
    }
    if (last < 0 && off) {                                 // cleared on its own: it was written out as { 0 }
        for (int i = 0; i < n->nargs; i++) {
            if (n->at[i] == off && n->arg[i]->op == N_INIT) {
                return "{ 0 }";
            }
        }
        return NULL;
    }
    return last < 0 ? "{ 0 }" : fmt("{ %s }", r);
}

// Is this statement the initialiser of a variable's declaration?  2: it can't be anything else, 1: it could be
static int is_initialiser(const St *s, Local **which)
{
    Local *l;

    if ((s->kind != S_COPY && s->kind != S_STORE) || s->to->op != N_FRAME) {
        return 0;
    }
    l = slot_owner(s->to->k, s->addr);
    if (!l || l < fn->l || l >= fn->l + fn->nl) {
        return 0;
    }
    *which = l;
    if (s->to->k != l->slot + fn_frame) {                  // the rest of char s[8] = "abc" is cleared
        return s->e->op == N_INIT && s->to->k + s->size == l->slot + fn_frame + size_of(l->type) ? 2 : 0;
    }
    if (s->e->op == N_INIT) {
        return 2;
    }
    if (s->kind == S_COPY && s->e->op == N_ADDR && !var_at(s->e->k, fn->file) && at(s->e->k)) {
        return 2;                                          // a constant without a name
    }
    if (s->kind == S_STORE && s->size < size_of(l->type)) {// the start of a short string
        return s->next && s->next->kind == S_COPY && s->next->e->op == N_INIT && s->next->to->op == N_FRAME && slot_owner(s->next->to->k, s->next->addr) == l ? 2 : 0;
    }
    return s->size == size_of(l->type) && !l->init;
}

static St *without_else(St *s)
{
    for (St *q = s; q && !old_compiler; q = q->next) {
        q->body = without_else(q->body);
        q->other = without_else(q->other);
        q->init = without_else(q->init);
        if (q->kind == S_IF && q->body && q->other && leaves(q->body) && !(q->other->kind == S_IF && !q->other->next)) {
            St *end = q->other;
            while (end->next) {
                end = end->next;
            }
            end->next = q->next;
            q->next = q->other;
            q->other = NULL;
        }
    }
    return s;
}

static St *initialisers(St *s)
{
    St *last = NULL, *first, **tail = &first;
    Local *l = NULL;
    int order = -1, n = 0, bad = 0, line = 0;
    static int depth;
    bool inside = depth, head = true;                      // still among the declarations

    depth++;
    for (St *q = s; q; q = q->next) {
        q->body = initialisers(q->body);
        q->other = initialisers(q->other);
        int kind = is_initialiser(q, &l);
        if (kind == 2) {
            last = q;
            line = q->line;
        } else if (head && kind && (inside ? declared_with_value_inside(q, l, &line) : declared_with_value(q, l, &line))) {
            last = q;
        } else {
            head = false;
        }
    }
    depth--;
    for (St *q = s; q && last; q = q->next) {              // whatever comes before one must be one as well
        n++;
        if (!is_initialiser(q, &l)) {
            bad++;
        } else {
            bad += l->order < order;
            order = l->order;
        }
        if (q == last) {
            break;
        }
    }
    first = s;
    for (; s && last; s = s->next) {
        int kind = is_initialiser(s, &l);
        if (kind == 2 || (kind && !bad)) {
            int have = s->to->k - (l->slot + fn_frame);
            if (kind == 2 && bad) {
                problem("an initialiser after a statement");
            }
            if (have) {                                    // the zeros after a short string
                if (!l->init) {
                    problem("an initialiser in pieces");
                }
            } else if (s->e->op == N_INIT) {
                l->init = braced(l->type, s->e, 0);
            } else if (kind == 2 && (s->kind == S_COPY || s->size < size_of(l->type))) {
                u32 from = s->kind == S_COPY ? s->e->k : s->e->op == N_LOAD && s->e->a->op == N_ADDR ? s->e->a->k : 0;
                u8 *copy = mem(size_of(l->type) + 1);
                if (!from || !at(from)) {
                    problem("an initialiser in pieces");
                } else {
                    memcpy(copy, at(from), s->size);
                    l->init = value_text(l->type, copy, 1);
                }
            } else if (s->kind == S_COPY) {
                l->init = struct_value(s->e, s->size, l->type).s;
            } else {
                l->init = convert(rv(s->e, l->type), l->type).s;
            }
            l->used = true;
        } else {
            *tail = s;
            tail = &s->next;
        }
        if (s == last) {
            *tail = s->next;
            break;
        }
    }
    return first;
}

// An assert's text is the source of its condition. A constant's name in it can't come from anywhere else: define it.
static char *macros;              // of the file so far
static const char *new_macros;
static char **words;              // every word of include/, in order
static int n_words, c_words;

static int by_text(const void *a, const void *b)
{
    return strcmp(*(char *const *) a, *(char *const *) b);
}

static void read_words(void)
{
    static const char *const header[] = { "types.h", "functions.h", "globals.h", "library.h", "names.h" };

    for (size_t i = 0; i < sizeof(header) / sizeof(*header); i++) {
        char *t = (char *) read_file(fmt("include/%s", header[i]), NULL);
        for (char *p = t; p && *p;) {
            if (!isalpha((u8) *p) && *p != '_') {
                p++;
                continue;
            }
            char *from = p;
            while (isalnum((u8) *p) || *p == '_') {
                p++;
            }
            GROW(words, n_words, c_words);
            words[n_words++] = dupn(from, p - from);
        }
    }
    qsort(words, n_words, sizeof(*words), by_text);
}

static bool is_word(const char *w)                         // can this function use the name?
{
    File *f = &files[fn->file];

    if (bsearch(&w, words, n_words, sizeof(*words), by_text) || (macros && strstr(macros, fmt("#define %s ", w)))) {
        return true;
    }
    for (int i = 0; i < fn->np + fn->nl; i++) {
        if (eq(w, i < fn->np ? fn->p[i].name : fn->l[i - fn->np].name)) {
            return true;
        }
    }
    for (int i = 0; i < fn->ns; i++) {
        if (eq(w, fn->s[i]->name)) {
            return true;
        }
    }
    for (int i = 0; i < f->nv; i++) {
        if (eq(w, f->v[i]->name)) {
            return true;
        }
    }
    for (int i = 0; i < f->nf; i++) {
        if (eq(w, f->f[i]->name)) {
            return true;
        }
    }
    return false;
}

// The value of the last word of an assert's text, from the condition that the code has: the text's negated
static bool value_of_name(const char *text, const char *name, Node *e, i64 *value)
{
    while (e && (e->op == N_LOR || e->op == N_LAND)) {
        e = e->b;
    }
    e = e ? oriented(e) : NULL;
    if (!e || !e->b || !is_const(e->b) || name <= text) {
        return false;
    }
    const char *p = name;
    while (p > text && p[-1] == ' ') {
        p--;
    }
    if (p > text && p[-1] == '&' && e->a->op == N_AND && is_const(e->a->b)) {
        *value = e->a->b->k;
        return true;
    }
    bool or_equal = p > text + 1 && p[-1] == '=';
    char sign = p > text + 1 ? p[or_equal ? -2 : -1] : 0;
    if (sign == '<') {
        *value = e->b->k - (or_equal && (e->op == N_GE || e->op == N_GEU));
    } else if (sign == '>') {
        *value = e->b->k - (!or_equal && (e->op == N_LT || e->op == N_LTU));
    } else if (or_equal && (sign == '=' || sign == '!')) {
        *value = e->b->k;
    } else {
        return false;
    }
    return true;
}

static bool names_known(const char *text, Node *e)
{
    char quote = 0;

    for (const char *p = text; *p;) {
        if (quote || *p == '"' || *p == '\'') {
            if (*p == '\\' && p[1]) {
                p++;
            } else if (!quote) {
                quote = *p;
            } else if (*p == quote) {
                quote = 0;
            }
            p++;
            continue;
        }
        if (isdigit((u8) *p)) {
            while (isalnum((u8) *p) || *p == '.') {
                p++;
            }
            continue;
        }
        if (!isalpha((u8) *p) && *p != '_') {
            p++;
            continue;
        }
        const char *from = p;
        while (isalnum((u8) *p) || *p == '_') {
            p++;
        }
        char *w = dupn(from, p - from);
        i64 k;
        if (is_word(w) || eq(w, "sizeof")) {
            continue;
        }
        if (p[strspn(p, " )")] || !value_of_name(text, from, e, &k)) {
            return false;
        }
        char *line = fmt("#define %s %lld    // the name is in an assert's text\n", w, (long long) k);
        macros = fmt("%s%s", macros ? macros : "", line);
        new_macros = fmt("%s%s", new_macros, line);
    }
    return true;
}

static bool ends_in_break(const St *s)
{
    return s && s->kind == S_IF && s->e && !s->other && s->body && !s->body->next && s->body->kind == S_EXPR && s->body->text && eq(s->body->text, ASSERT_BREAK);
}

static St *whole_body;

static int jumps_to(const St *s, u32 label)
{
    int n = 0;

    for (; s; s = s->next) {
        n += (s->kind == S_GOTO && s->label == label) + jumps_to(s->body, label) + jumps_to(s->other, label);
    }
    return n;
}

// if (!(x) && UAssert("x", __FILE__, line) == 1) { __asm__("break 1"); } is an assert
static void asserts(St *s)
{
    for (; s; s = s->next) {
        St *stop = s->kind == S_GOTO ? s->next : NULL;
        if (stop && stop->kind == S_EXPR && stop->text && eq(stop->text, ASSERT_BREAK) && stop->next && stop->next->kind == S_LABEL && stop->next->label == s->label) {
            // The compiler worked the test out: the call is gone, and a jump over the break is left
            s->text = fmt("UASSERT(%d, 1 /* ?? a test that is always true: its text is not in the executable */)", line_at(fn->file, stop->addr));
            s->kind = S_EXPR;
            s->e = NULL;
            s->next = jumps_to(whole_body, stop->next->label) ? stop->next : stop->next->next;       // a label behind an if makes a nop
            continue;
        }
        St *inner = s->kind == S_IF && s->e && !s->other && s->body && !s->body->next ? s->body : NULL;
        Node *call = ends_in_break(inner) && inner->e->op == N_EQ ? inner->e->a : NULL;
        const char *words_of = call && call->op == N_CALL && call->nargs && call->arg[0]->op == N_ADDR ? (const char *) at(call->arg[0]->k) : NULL;
        if (words_of && !eq(words_of, "FALSE") && strpbrk(words_of, "abcdefghijklmnopqrstuvwxyz")) {  // !(a && b) and the call came as two tests
            s->e = node(N_LAND, s->e, inner->e);
            s->body = inner->body;
        }
        asserts(s->body);
        asserts(s->other);
        if (!ends_in_break(s)) {
            continue;
        }
        Node *all = s->e->op == N_LNOT ? de_morgan(s->e->a) : s->e, *e = all->op == N_LAND ? all->b : all, *test = all->op == N_LAND ? all->a : NULL;
        call = e->a;
        bool with_text = call && call->op == N_CALL && call->f && eq(call->f->name, GAME_ASSERT "Text");
        if (e->op != N_EQ || !is_k(e->b, 1) || call->op != N_CALL || !call->f || (!with_text && !eq(call->f->name, GAME_ASSERT)) || call->nargs != 3 + with_text) {
            problem("a break 1 that isn't an assert's");
            continue;
        }
        Node *said = call->arg[0], *line = call->arg[2 + with_text];
        const char *text = said->op == N_ADDR ? (const char *) at(said->k) : NULL;
        if (!text || !is_const(line) || !names_known(text, test)) {
            problem("an assert with a name that isn't known");
            continue;
        }
        s->text = with_text ? fmt("UASSERTTEXT(%d, %s, %s)", (int) line->k, text, rv(call->arg[1], NULL).s) : fmt("UASSERT(%d, %s)", (int) line->k, text);
        s->kind = S_EXPR;
        s->body = NULL;
        s->e = NULL;
    }
}

// ---------------------------------------------------------------- what an earlier build of the drafts shows

static const char *built;         // the folder with its objects

typedef struct {
    int file;
    u8 *data;
    size_t size;
} Object;

static Object *objects;
static int n_objects, c_objects;

// The instructions of a function in the object of its file, or NULL
static const u8 *built_code(Func *f, u32 *size)
{
    Object *o = NULL;
    const char *name = files[f->file].name;

    for (int i = 0; i < n_objects; i++) {
        o = objects[i].file == f->file ? &objects[i] : o;
    }
    if (!o) {
        Object q = { f->file, NULL, 0 };
        q.data = read_file(fmt("%s/%.*s.o", built, (int) strlen(name) - 2, name), &q.size);
        GROW(objects, n_objects, c_objects);
        objects[n_objects] = q;
        o = &objects[n_objects++];
    }
    if (!o->data || o->size < 52) {
        return NULL;
    }
    const u8 *d = o->data, *sh = d + rd32(d + 32);
    int n = d[48] | d[49] << 8;
    for (int i = 0; i < n; i++) {
        const u8 *s = sh + 40 * i;
        if (rd32(s + 4) != 2) {
            continue;
        }
        const u8 *str = d + rd32(sh + 40 * rd32(s + 24) + 16);
        for (u32 k = 0; k < rd32(s + 20) / 16; k++) {
            const u8 *y = d + rd32(s + 16) + 16 * k;
            int in = y[14] | y[15] << 8;
            if ((y[12] & 15) == 2 && in && in < n && eq((const char *) str + rd32(y), f->name)) {
                *size = rd32(y + 8);
                return d + rd32(sh + 40 * in + 16) + rd32(y + 4);
            }
        }
    }
    return NULL;
}

// The compiler gives every value that lives across a branch a place on the stack, in the order of the source, even when
// the code that used it is deleted later.  So a draft whose code is right but whose places are further down lacks a test
// that left nothing else behind.
static void unseen_slots(Func *f)
{
    u32 size = 0, from = f->addr;
    const u8 *p = built ? built_code(f, &size) : NULL;
    int delta = 0, frame = 0, seen = 0;
    int *to = mem(sizeof(int) * (fn_frame + 1));
    u32 *first = mem(sizeof(u32) * (fn_frame + 1));

    if (!p || size < f->size) {
        return;
    }
    for (u32 a = f->addr; a < f->addr + f->size; a += 4) {
        u32 w = insn(a), x = rd32(p + a - f->addr);
        if (w >> 16 != x >> 16 && !(OP(w) == 2 || OP(w) == 3)) {
            return;                                        // different code
        }
        if ((RS(w) == 29 || RS(w) == 30) && OP(w) >= 8 && IMM(w) != IMM(x)) {
            if (RS(w) == 29) {
                frame = IMM(w) == -fn_frame ? IMM(x) - IMM(w) : frame;
            }
            seen = 1;
        }
        if (RS(w) == 30 && OP(w) >= 8 && IMM(w) >= 0 && IMM(w) < fn_frame && !first[IMM(w)]) {
            first[IMM(w)] = a;
            to[IMM(w)] = IMM(x);
        }
    }
    for (int off = 0, d = 0, was = 0; off < fn_frame && seen; off++) {
        if (first[off]) {
            d = off - to[off] - was;
            was += d;
        }
        if (d < 0) {
            put(1, fmt("// ?? the original gives out its stack in another order: see the statement at line %d", line_at(f->file, first[off])));
            problem("stack space in another order");
            return;
        }
    }
    for (int off = 0; off < fn_frame && seen; off++) {
        if (!first[off]) {
            continue;
        }
        int d = off - to[off] - delta;
        if (d) {
            put(1, fmt("// ?? the original gives out %d more bytes of its stack between lines %d and %d: a test whose body left no code,", d, line_at(f->file, from), line_at(f->file, first[off])));
            put(1, "// ?? such as if (x) { } around a debug print");
            problem("stack space for a test that left no code");
        }
        delta += d;
        from = first[off];
    }
    if (seen && frame > 0 && !delta) {
        put(1, fmt("// ?? the original's stack frame has %d more bytes, given out after line %d: a test whose body left no code,", frame, line_at(f->file, from)));
        put(1, "// ?? such as if (x) { } around a debug print");
        problem("stack space for a test that left no code");
    }
}

static void write_function(Func *f)
{
    St *flow, *body;
    char *text = NULL;
    size_t size = 0;
    FILE *real = dest;
    int line0 = out_line;

    prepare(f);
    digit_of = NULL;
    const char *banner = fmt("/*\n================\n%s\n================\n*/", f->name);
    if (!f->size) {
        put(0, banner);
        problem("no code");
        return;
    }
    flow = build_flow(f->addr);
    body = run_function(flow);
    recount(body);
    body = shape(body, NULL);
    new_macros = "";
    whole_body = body;
    asserts(body);
    body = loops(body);
    for (int i = 0; i < f->nl; i++) {
        f->l[i].init = NULL;
    }
    body = by_room(without_else(idle_compares(body)), &(Ends) { is_void(f->ret) ? S_RETURN : 0, line_at(f->file, f->addr + f->size - 4), 0, true });
    body = initialisers(body);
    // the body first: it says which locals are used
    dest = open_memstream(&text, &size);
    line0 = out_line;
    last_line = 0;
    scope_now = 0;
    print_chain(body, 1, true, 0);
    fclose(dest);
    dest = real;
    out_line = line0;
    if (new_macros[0]) {
        put(0, new_macros);
    }
    put(0, banner);
    put(0, prototype(f));
    put(0, "{");
    for (int i = 1; i < f->nb; i++) {                      // a block that no statement showed: declare its variables here
        if (!f->b[i].open && !f->b[i].lost) {
            for (int k = 0; k < f->nl; k++) {
                f->l[k].block = f->l[k].block == i ? 0 : f->l[k].block;
            }
            for (int k = 0; k < f->ns; k++) {
                f->s[k]->block = f->s[k]->block == i ? 0 : f->s[k]->block;
            }
        }
    }
    line0 = out_line;
    print_variables(0, 1);
    if (f->reordered) {
        put(1, "// the debug info lists these variables in another order; this is the order of their stack space");
    }
    unseen_slots(f);
    for (int i = 1; i < f->nb; i++) {
        if (f->b[i].lost) {                                // a block whose code is gone: its variables share stack space with others
            f->b[i].open = true;
            put(1, "{");
            print_variables(i, 2);
            put(1, "}");
        }
    }
    if (out_line > line0 && text && text[0]) {
        put(0, "");
    }
    for (char *p = text; p && *p; p++) {
        out_line += *p == '\n';
    }
    fputs(text ? text : "", dest);
    free(text);
    put(0, "}");
}

// ---------------------------------------------------------------- whole files

static const char **skipped;
static int n_skipped, c_skipped;

static bool is_skipped(const char *name)
{
    for (int i = 0; i < n_skipped; i++) {
        if (eq(skipped[i], name)) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- what the shared headers don't have

static char *headers;             // functions.h and globals.h

static bool in_header(const char *name)
{
    size_t n = strlen(name);

    for (char *p = headers; p && (p = strstr(p, name)); p += n) {
        if ((p[-1] == ' ' || p[-1] == '*') && p[n] == '(') {
            char *line = p;
            while (line > headers && line[-1] != '\n') {
                line--;
            }
            if (line[0] != '/') {
                return true;
            }
        }
    }
    return false;
}

static bool same_struct(Type *a, Type *b)
{
    a = strip(a);
    b = strip(b);
    if (a->kind != b->kind || a->size != b->size || a->nm != b->nm) {
        return false;
    }
    for (int i = 0; i < a->nm; i++) {
        if (!eq(a->m[i].name, b->m[i].name) || a->m[i].off != b->m[i].off) {
            return false;
        }
    }
    return true;
}

// The structures files give each typedef name. Nearly always one; when two files disagree, types.h has the one most
// files use, or none when each has only one file.
typedef struct {
    const char *name;
    Type *type;
    int users;
    bool rival;                   // another structure has the same name
} Variant;

static Variant *variants;
static int n_variants, c_variants;

static void find_variants(void)
{
    static int first[65536];                               // variant number + 1, by hash of the name

    for (int i = 0; i < n_files; i++) {
        for (int k = 0; k < files[i].nn; k++) {
            Type *t = files[i].named[k];
            u32 h = 5381;
            bool old = false, rival = false;
            if (t->is_tag || !is_struct(t)) {
                continue;
            }
            for (const char *p = t->name; *p; p++) {
                h = h * 33 + (u8) *p;
            }
            for (h &= 65535; first[h] && !old; h = (h + 1) & 65535) {
                Variant *v = &variants[first[h] - 1];
                if (eq(v->name, t->name) && same_struct(v->type, t)) {
                    v->users++;
                    old = true;
                } else if (eq(v->name, t->name)) {
                    v->rival = rival = true;
                }
            }
            if (!old) {
                GROW(variants, n_variants, c_variants);
                variants[n_variants++] = (Variant) { t->name, t, 1, rival };
                first[h] = n_variants;
            }
        }
    }
}

static Type *find_shared(const char *name)                 // the definition types.h has, when there are several
{
    Variant *best = NULL;

    for (int i = 0; i < n_variants; i++) {
        if (eq(variants[i].name, name) && variants[i].users > 1 && (!best || variants[i].users > best->users)) {
            best = &variants[i];
        }
    }
    return best ? best->type : NULL;
}

static Type **own_types(File *f, int *n)
{
    Type **own = NULL;
    int cap = 0;

    *n = 0;
    for (int i = 0; i < n_variants; i++) {
        for (int k = 0; k < f->nn && variants[i].rival; k++) {
            Type *t = f->named[k], *shared;
            if (t->is_tag || !eq(t->name, variants[i].name) || !same_struct(t, variants[i].type)) {
                continue;
            }
            shared = find_shared(t->name);
            if (!shared || !same_struct(shared, t)) {
                GROW(own, *n, cap);
                own[(*n)++] = t;
            }
            break;
        }
    }
    return own;
}

static char *struct_text(Type *t)
{
    Type *s = strip(t);
    char *r = fmt("typedef %s {\n", s->kind == T_UNION ? "union" : "struct");

    for (int i = 0; i < s->nm; i++) {
        Member *b = &s->m[i];
        bool field = b->bits != size_of(b->type) * 8 && !is_array(b->type) && !is_struct(b->type);
        char *d = fmt("    %s%s;", declare(b->type, b->name), field ? fmt(" : %d", b->bits) : alignment(s, i));
        r = fmt("%s%-52s// 0x%X\n", r, d, b->off / 8);
    }
    return fmt("%s} %s;    // 0x%X bytes", r, t->name, s->size);
}

static int total, clean, total_problems;
static FILE *map, *notes_out;

static bool type_has_name(Type *t)
{
    while (t && !t->name && (t->kind == T_ALIAS || t->kind == T_ARRAY || t->kind == T_PTR || t->kind == T_CONST)) {
        t = t->sub;
    }
    return !t || t->name || (t->kind != T_STRUCT && t->kind != T_UNION && t->kind != T_ENUM);
}

// A call without a prototype passes a float as a double, in an integer register.  A prototype for all files would change
// that, so the file has to hide it.
static const char *reason[8192];  // by number of the function

static void without_prototype(Func *g, const Func *caller, const char *why)
{
    int i = 0;

    while (i < n_funcs - 1 && funcs[i] != g) {
        i++;
    }
    if (!g->undeclared && i < 8192) {
        reason[i] = fmt("%s in %s", why, caller->name);
    }
    g->undeclared = true;
}

// How a file names a header in its #include. The records have the name with the folder of the -I that found it: "../maths/inc/vecmat.h" was
// "maths/inc/vecmat.h", and "inc/x.h" was "x.h" (config/toolchain.json, "projects")
static const char *include_text(const char *spelled)
{
    const char *p = strrchr(spelled, '/');
    int parts = 0;

    if (!strncmp(spelled, "inc/", 4) || !strncmp(spelled, "./inc/", 6)) {
        return p + 1;
    }
    while (p && p > spelled && parts < 3) {                // the last three parts
        p--;
        parts += *p == '/';
        if (parts == 2) {
            return p + 1;
        }
    }
    return spelled;
}

static void find_undeclared(File *f)
{
    for (int i = 0; i < n_funcs; i++) {
        funcs[i]->undeclared = false;
    }
    for (int i = 0; i < f->nf; i++) {
        u32 lo = f->f[i]->addr, hi = lo + f->f[i]->size;
        for (u32 a = lo; a < hi; a += 4) {
            u32 w = insn(a);
            Func *g = OP(w) == 3 ? func_at(w << 2 & 0xFFFFFFC) : NULL;
            bool any = false, loaded = false;
            if (g && g->file != f - files && is_float(g->ret) && size_of(g->ret) == 4 && (insn(a + 8) & 0xFFFF07FF) == 0x44820000) {
                without_prototype(g, f->f[i], "its result is taken for an int");
            }
            for (int k = 0; g && k < g->np; k++) {
                any |= is_float(g->p[k].type) && size_of(g->p[k].type) == 4;
            }
            if (!any || g->file == f - files) {
                continue;
            }
            for (u32 b = a + 4; b >= lo && !loaded; b -= 4) {
                u32 x = insn(b);
                if (b < a && OP(x) == 3) {
                    break;
                }
                loaded |= (OP(x) == 49 && RT(x) == 12) || (OP(x) == 17 && RS(x) == 4 && RD(x) == 12) || (OP(x) == 17 && RS(x) >= 16 && SA(x) == 12 && FN(x) < 48);
            }
            if (!loaded) {
                without_prototype(g, f->f[i], "a float goes to it as a double");
            }
        }
    }
}

// The debug info lists a variable that the compiler left out: another file's data starts at its address
static bool has_no_data(const Var *v)
{
    for (int i = 0; i < n_vars; i++) {
        if (var_table[i]->addr == v->addr && v->addr && var_table[i]->file > v->file && var_table[i]->is_static && v->is_static) {
            return true;
        }
    }
    return false;
}

// Does anything above a function in its file call it or take its address?  Only then it needs a prototype there
static bool used_before(const File *f, int number)
{
    u32 to = f->f[number]->addr;

    for (int i = 0; i < f->nv; i++) {
        const u8 *p = at(f->v[i]->addr);
        for (int k = 0; p && k + 4 <= (int) f->v[i]->size; k += 4) {
            if (rd32(p + k) == to) {
                return true;
            }
        }
    }
    for (int i = 0; i < number; i++) {
        u32 high[32] = { 0 };
        for (u32 a = f->f[i]->addr; a < f->f[i]->addr + f->f[i]->size; a += 4) {
            u32 w = insn(a);
            if (OP(w) == 3 && (w << 2 & 0xFFFFFFC) == (to & 0xFFFFFFC)) {
                return true;
            }
            if (OP(w) == 15) {
                high[RT(w)] = w << 16;
            } else if (OP(w) == 9 && high[RS(w)] && high[RS(w)] + IMM(w) == to) {
                return true;
            }
        }
    }
    return false;
}

// The record of a variable with an initial value stands before the first function that follows its definition; that of one
// without stands behind the last function.
static bool between(const File *f, const Var *v)
{
    return v->valued && v->after > 0 && v->after < f->nf && !v->first;
}

static bool uses(const Func *f, const Var *v)              // does the function's code have the address?
{
    u32 high[32] = { 0 };

    for (u32 a = f->addr; a < f->addr + f->size; a += 4) {
        u32 w = insn(a), to;
        int op = OP(w);
        if (op == 15) {
            high[RT(w)] = w << 16;
        } else if (op >= 8) {
            to = RS(w) == 28 ? gp_value + IMM(w) : high[RS(w)] ? high[RS(w)] + IMM(w) : 0;
            if (to && to >= v->addr && to < v->addr + (v->size ? v->size : 4)) {
                return true;
            }
        }
    }
    return false;
}

static bool has_function(const char *name);
static const char *done;          // the folder with the finished source
static const char *finished;      // the finished part of the file being written, or NULL

// Reads the finished source of a file.  -> false when nothing is left of it to draft
static bool read_finished(const File *f)
{
    char *path = fmt("%s/%s", done ? done : "", f->name);
    struct stat st;

    finished = NULL;
    if (!done || stat(path, &st)) {
        return true;
    }
    finished = (const char *) read_file(path, NULL);
    for (int i = 0; i < f->nf; i++) {
        if (!has_function(f->f[i]->name) && !f->f[i]->header) {
            return true;
        }
    }
    return false;
}

static bool has_function(const char *name)                 // the banner of every function has its name
{
    return finished && strstr(finished, fmt("\n================\n%s\n", name));
}

static bool has_variable(const char *name)                 // a line at the left edge that declares it
{
    size_t n = strlen(name);

    for (const char *p = finished; p && (p = strstr(p, name)) != NULL; p += n) {
        const char *line = p;
        while (line > finished && line[-1] != '\n') {
            line--;
        }
        if (line != p && isalpha((u8) line[0]) && (p[-1] == ' ' || p[-1] == '*') && strchr("[;= ", p[n]) && !memchr(line, '=', p - line) && !memchr(line, '(', p - line)) {
            return true;
        }
    }
    return false;
}

static void write_file(File *f)
{
    Var **v = mem(sizeof(*v) * (f->nv + 1));
    bool any = false;
    static Func nowhere;
    Type **own;
    int n_own;

    out_line = 0;
    macros = NULL;
    put(0, fmt("// %s -- draft%s", strrchr(f->name, '/') ? strrchr(f->name, '/') + 1 : f->name, finished ? " of what isn't in the finished file yet" : ""));
    put(0, "");
    own = own_types(f, &n_own);
    const char *header = "common.h";
    for (int i = 0, n = n_own; i < n; i++) {               // the types that a header of its own has
        const char *other = game_header(f->name, own[i]->name);
        if (other) {
            header = other;
            n_own--;
        } else {
            own[i - (n - n_own)] = own[i];
        }
    }
    for (int i = 0; i < n_own; i++) {
        if (find_shared(own[i]->name)) {
            put(0, fmt("#define %s Shared%s    // types.h has the other files' %s", own[i]->name, own[i]->name, own[i]->name));
        }
    }
    find_undeclared(f);
    char *names = "";
    int hiding = 0;
    for (int i = 0; i < n_funcs; i++) {
        hiding += funcs[i]->undeclared;
    }
    for (int i = 0, k = 0; i < n_funcs; i++) {
        if (funcs[i]->undeclared) {
            names = fmt("%s%s%s (%s)", names, !k ? "" : k == hiding - 1 ? " and " : ", ", funcs[i]->name, i < 8192 ? reason[i] : "");
            k++;
        }
    }
    if (hiding) {
        char *t = fmt("// RULE-EXCEPTION: R25, the original called %s without a prototype. functions.h has %s, so the function%s another name while the headers are read", names, hiding > 1 ? "them" : "one", hiding > 1 ? "s get" : " gets");
        while (strlen(t) > 120) {                          // words up to the edge
            int at = 120;
            while (t[at] != ' ') {
                at--;
            }
            put(0, fmt("%.*s", at, t));
            t = fmt("// %s", t + at + 1);
        }
        put(0, t);
    }
    for (int i = 0; i < n_funcs; i++) {
        if (funcs[i]->undeclared) {
            put(0, fmt("#define %s %s_with_prototype", funcs[i]->name, funcs[i]->name));
        }
    }
    put(0, fmt("#include \"%s\"", header));
    for (int i = 0; i < n_funcs; i++) {
        if (funcs[i]->undeclared) {
            put(0, fmt("#undef %s", funcs[i]->name));
        }
    }
    for (int i = 0; i < n_own; i++) {
        if (find_shared(own[i]->name)) {
            put(0, fmt("#undef %s", own[i]->name));
        }
    }
    for (int pass = 0; pass < 2; pass++) {                 // "Maths.h" first: vecmat.h includes maths.h by its other name
        for (int i = 0; i < f->ni; i++) {
            const char *text = include_text(f->inc[i].spelled);
            if (eq(strrchr(fmt("/%s", text), '/') + 1, strrchr(f->inc[i].name, '/') + 1) == pass) {
                put(0, fmt("#include \"%s\"", text));
            }
        }
    }
    put(0, "");
    for (int i = 0; i < n_own; i++) {
        put(0, struct_text(own[i]));
        put(0, "");
    }
    for (int i = 0; i < f->nf; i++) {
        prepare(f->f[i]);
        if (!f->f[i]->header && !has_function(f->f[i]->name) && (f->f[i]->is_static || !in_header(f->f[i]->name)) && used_before(f, i)) {
            put(0, fmt("%s;", prototype(f->f[i])));
            any = true;
        }
    }
    if (any) {
        put(0, "");
    }
    nowhere = (Func) { .name = "", .ret = &type_void, .file = f - files };
    fn = &nowhere;
    memcpy(v, f->v, sizeof(*v) * f->nv);
    for (int i = 0; i < f->nv; i++) {
        v[i]->early = v[i]->first = false;
        for (int k = 0; k < v[i]->after && between(f, v[i]) && v[i]->is_static && !v[i]->early; k++) {
            v[i]->early = uses(f->f[k], v[i]);
        }
    }
    problems = 0;
    problem_text = NULL;
    char **text = mem(sizeof(*text) * (f->nv + 1));
    for (int i = 0; i < f->nv; i++) {
        defining = v[i];
        text[i] = has_no_data(v[i]) ? fmt("// ?? %s%s;    not used, and the original has no data for it", v[i]->is_static ? "static " : "", declare(v[i]->type, v[i]->name)) : variable_text(v[i], 0);
        if (has_no_data(v[i])) {
            problem("a variable without data");
        }
    }
    defining = NULL;
    for (int i = 0; i < f->nv; i++) {                      // a type without a name can't be declared twice: define it first
        if (v[i]->early && !type_has_name(v[i]->type)) {
            Var *w = v[i];
            char *t = text[i];
            for (int k = i; k > 0; k--) {
                v[k] = v[k - 1];
                text[k] = text[k - 1];
            }
            v[0] = w;
            text[0] = t;
            w->early = false;
            w->first = true;
        }
    }
    for (int i = 0; i < f->nv; i++) {
        if (v[i]->early) {                                 // an initialiser above its definition names it
            put(0, fmt("%s;", fmt("%s%s", v[i]->is_static ? "static " : "extern ", declare(v[i]->type, v[i]->name))));
        }
    }
    for (int i = 0; i < f->nv; i++) {
        if (!between(f, v[i]) && !has_variable(v[i]->name)) {
            put(0, text[i]);
        }
    }
    if (problems && notes_out) {
        fprintf(notes_out, "%s\t(variables)\t%d\t%s\n", f->name, problems, problem_text);
    }
    total_problems += problems;
    for (int i = 0; i < f->nf; i++) {
        int from;
        for (int k = 0; k < f->nv; k++) {                  // the globals whose record stands here
            if (between(f, v[k]) && v[k]->after == i && !has_variable(v[k]->name)) {
                put(0, "");
                put(0, text[k]);
            }
        }
        if (is_skipped(f->f[i]->name) || has_function(f->f[i]->name)) {
            continue;
        }
        if (f->f[i]->header) {
            continue;
        }
        put(0, "");
        from = out_line + 1;
        write_function(f->f[i]);
        total++;
        clean += !problems;
        total_problems += problems;
        if (map) {
            fprintf(map, "%s\t%d\t%d\t%s\n", f->name, from, out_line, f->f[i]->name);
        }
        if (notes_out && problems) {
            fprintf(notes_out, "%s\t%s\t%d\t%s\n", f->name, f->f[i]->name, problems, problem_text);
        }
    }
}

// The headers with inline functions. Every file that uses one has a copy of its own; the header is written from the first.
static int by_header_line(const void *a, const void *b)
{
    const Func *x = *(Func *const *) a, *y = *(Func *const *) b;

    return x->header_line != y->header_line ? x->header_line - y->header_line : x->addr < y->addr ? -1 : 1;
}

static void write_header(const char *name)
{
    Func **g = mem(sizeof(*g) * (n_funcs + 1));
    int n = 0;
    char *guard = fmt("%s", strrchr(name, '/') + 1), *included = "";

    for (int i = 0; i < n_funcs; i++) {
        bool known = !funcs[i]->header || !eq(funcs[i]->header, name);
        for (int k = 0; k < n; k++) {
            known |= eq(g[k]->name, funcs[i]->name);
        }
        if (!known) {
            funcs[i]->header_line = line_at(funcs[i]->file, funcs[i]->addr);
            g[n++] = funcs[i];
        }
    }
    qsort(g, n, sizeof(*g), by_header_line);
    for (char *p = guard; *p; p++) {
        *p = isalnum((u8) *p) ? toupper((u8) *p) : '_';
    }
    out_line = 0;
    macros = NULL;
    put(0, fmt("// %s -- draft%s", strrchr(name, '/') + 1, finished ? " of what isn't in the finished file yet" : ""));
    put(0, "");
    put(0, fmt("#ifndef %s\n#define %s", guard, guard));
    put(0, "");
    for (int i = 0; i < n; i++) {                          // the headers of what it calls
        for (u32 a = g[i]->addr; a < g[i]->addr + g[i]->size; a += 4) {
            u32 w = insn(a);
            Func *to = OP(w) == 3 ? func_at(w << 2 & 0xFFFFFFC) : NULL;
            if (!to || !to->header || eq(to->header, name)) {
                continue;
            }
            const char *own = strrchr(name, '/'), *text = strrchr(to->header, '/') + 1;
            if (strncmp(name, to->header, own - name + 1)) {
                for (int k = 0; k < files[to->file].ni; k++) {
                    text = eq(files[to->file].inc[k].name, to->header) ? include_text(files[to->file].inc[k].spelled) : text;
                }
            }
            if (!strstr(included, fmt("\"%s\"", text))) {
                included = fmt("%s#include \"%s\"\n", included, text);
            }
        }
    }
    if (included[0]) {
        put(0, included);
    }
    for (int i = 0; i < n; i++) {                          // an earlier one may call a later one
        bool before = false;
        for (int k = 0; k < i; k++) {
            for (u32 a = g[k]->addr; a < g[k]->addr + g[k]->size; a += 4) {
                Func *to = OP(insn(a)) == 3 ? func_at(insn(a) << 2 & 0xFFFFFFC) : NULL;
                before |= to && eq(to->name, g[i]->name);
            }
        }
        if (before && !has_function(g[i]->name)) {
            prepare(g[i]);
            put(0, fmt("%s;", prototype(g[i])));
        }
    }
    for (int i = 0; i < n; i++) {
        if (is_skipped(g[i]->name) || has_function(g[i]->name)) {
            continue;
        }
        put(0, "");
        int from = out_line + 1;
        write_function(g[i]);
        total++;
        clean += !problems;
        total_problems += problems;
        if (map) {
            fprintf(map, "%s\t%d\t%d\t%s\n", name, from, out_line, g[i]->name);
        }
        if (notes_out && problems) {
            fprintf(notes_out, "%s\t%s\t%d\t%s\n", name, g[i]->name, problems, problem_text);
        }
    }
    put(0, "");
    put(0, "#endif");
}

// ---------------------------------------------------------------- the score

static void report(const char *dir)
{
    static const int band[] = { 64, 128, 256, 512, 1024, 2048, 4096, 1 << 30 };
    int count_[8] = { 0 }, good[8] = { 0 }, same_size[8] = { 0 }, bytes = 0, all_bytes = 0, n = 0, m_ = 0, declare_lines = 0;
    char *t = (char *) read_file(fmt("%s/compare.txt", dir), NULL);
    char *skip = (char *) read_file(fmt("%s/skip.txt", dir), NULL);
    int n_skip = 0;

    if (!t) {
        die("no %s/compare.txt", dir);
    }
    for (char *p = skip; p && *p; p++) {
        n_skip += *p == '\n';
    }
    for (char *line = strtok(t, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char state[16], file[128], name[128];
        int bad = 0, of = 0;
        if (strncmp(line, "  DECLARE", 9) == 0) {
            declare_lines++;
        }
        if (sscanf(line, " %15s %127s %127s (%d of %d", state, file, name, &bad, &of) < 3 || (!eq(state, "MATCH") && !eq(state, "DIFFERS"))) {
            continue;
        }
        for (int i = 0; i < n_funcs; i++) {
            if (eq(funcs[i]->name, name) && eq(files[funcs[i]->file].name, file)) {
                int b = 0;
                while ((int) funcs[i]->size >= band[b]) {
                    b++;
                }
                if (eq(state, "MATCH")) {
                    good[b]++;
                    bytes += funcs[i]->size;
                } else if (of == (int) funcs[i]->size / 4) {
                    same_size[b]++;
                }
            }
        }
    }
    for (int i = 0; i < n_funcs; i++) {
        int b = 0;
        while ((int) funcs[i]->size >= band[b]) {
            b++;
        }
        count_[b]++;
        all_bytes += funcs[i]->size;
    }
    printf("size          functions  match          same length only\n");
    for (int b = 0; b < 8; b++) {
        printf("%5d-%-6s %9d %6d  %3d%% %10d\n", b ? band[b - 1] : 0, b < 7 ? fmt("%d", band[b] - 1) : "", count_[b], good[b], count_[b] ? 100 * good[b] / count_[b] : 0, same_size[b]);
        n += count_[b];
        m_ += good[b];
    }
    printf("%d of %d functions match untouched (%d of %d bytes, %.1f%%); %d left out because they don't compile; %d DECLARE lines\n", m_, n, bytes, all_bytes, 100.0 * bytes / all_bytes, n_skip, declare_lines);
}

static void make_folders(char *path)
{
    for (char *p = path + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(path, 0777);
            *p = '/';
        }
    }
}

int main(int argc, char **argv)
{
    const char *path = NULL, *dir = NULL, *library = "include/library.h";
    const char *want[256];
    int n = 0;

    if (getenv("HH_GAME") && *getenv("HH_GAME")) {
        char *top = realpath("/proc/self/exe", NULL), *cut = top ? strstr(top, "/build/bin/") : NULL;
        if (cut) {
            *cut = 0;
        }
        const char *folder = fmt("%s/games/%s", cut ? top : ".", getenv("HH_GAME"));
        if (chdir(folder)) {
            die("there is no %s", folder);
        }
    }
    {
        char *t = (char *) read_file("config/game.json", NULL), *p = t ? strstr(t, "\"exe\"") : NULL, *end = NULL;
        if (p && (p = strchr(p + 5, '"')) && (end = strchr(p + 1, '"'))) {
            *end = 0;
            path = fmt("orig/%s", p + 1);
        }
    }
    {
        char *t = (char *) read_file("config/toolchain.json", NULL), *cc = t ? strstr(t, "\"cc\"") : NULL, *old = cc ? strstr(cc, "gcc2.9") : NULL;
        old_compiler = old && old[6] != '6' && old < cc + strcspn(cc, "\n");     // 2.9 and SN's 2.95, not 2.96. "cc" alone: the assembler is of gcc2.9
        cut_floats = t && strstr(t, "2.96") && !strstr(t, "\"nearest\"");
    }
    for (int i = 1; i < argc; i++) {
        if (eq(argv[i], "-o") && i + 1 < argc) {
            dir = argv[++i];
        } else if (eq(argv[i], "-exe") && i + 1 < argc) {
            path = argv[++i];
        } else if (eq(argv[i], "-library") && i + 1 < argc) {
            library = argv[++i];
        } else if (eq(argv[i], "-report") && i + 1 < argc) {
            load_exe(path);
            read_debug();
            report(argv[++i]);
            return 0;
        } else if (eq(argv[i], "-skip") && i + 1 < argc) {
            char *t = (char *) read_file(argv[++i], NULL);
            for (char *w = t ? strtok(t, "\r\n") : NULL; w; w = strtok(NULL, "\r\n")) {
                GROW(skipped, n_skipped, c_skipped);
                skipped[n_skipped++] = w;
            }
        } else if (eq(argv[i], "-done") && i + 1 < argc) {
            done = argv[++i];
        } else if (eq(argv[i], "-built") && i + 1 < argc) {
            built = argv[++i];
        } else if (n < 256) {
            want[n++] = argv[i];
        }
    }
    if (!path) {
        die("config/game.json names no executable");
    }
    if (!n) {
        die("usage: draft NAME... | FILE.c... | all -o DIR [-skip FILE] [-exe FILE] [-built DIR]");
    }
    load_exe(path);
    read_debug();
    index_debug();
    find_varargs();
    find_variants();
    read_library(library);
    index_debug();
    {
        char *a = (char *) read_file("include/functions.h", NULL);
        headers = fmt(" %s", a ? a : "");
    }
    if (dir) {
        char *p = fmt("%s/", dir);
        make_folders(p);
        map = fopen(fmt("%s/../map.txt", dir), "w");
        notes_out = fopen(fmt("%s/../problems.txt", dir), "w");
        tight_out = fopen(fmt("%s/../tight.txt", dir), "w");
    }
    read_words();
    for (int i = 0; i < n; i++) {
        bool found = false;
        for (int k = 0; k < n_files; k++) {                // the headers: with "all", or by name
            for (int q = 0; q < files[k].ni; q++) {
                const char *name = files[k].inc[q].name;
                bool earlier = false;
                for (int u = 0; u < k; u++) {
                    for (int v = 0; v < files[u].ni; v++) {
                        earlier |= eq(files[u].inc[v].name, name);
                    }
                }
                if (earlier || (!eq(want[i], "all") && !eq(want[i], name))) {
                    continue;
                }
                found = true;
                dest = stdout;
                File header = { .name = name };
                read_finished(&header);
                if (dir) {
                    char *p = fmt("%s/%s", dir, name);
                    make_folders(p);
                    dest = fopen(p, "w");
                    if (!dest) {
                        die("cannot write %s", p);
                    }
                }
                write_header(name);
                if (dir) {
                    fclose(dest);
                }
            }
        }
        for (int k = 0; k < n_files; k++) {
            if (!eq(want[i], "all") && !eq(want[i], files[k].name)) {
                continue;
            }
            found = true;
            dest = stdout;
            if (!read_finished(&files[k])) {
                continue;
            }
            if (dir) {
                char *p = fmt("%s/%s", dir, files[k].name);
                make_folders(p);
                dest = fopen(p, "w");
                if (!dest) {
                    die("cannot write %s", p);
                }
            }
            write_file(&files[k]);
            if (dir) {
                fclose(dest);
            }
        }
        for (int k = 0; k < n_funcs && !found; k++) {
            if (eq(funcs[k]->name, want[i])) {
                found = true;
                dest = stdout;
                find_undeclared(&files[funcs[k]->file]);
                write_function(funcs[k]);
                total++;
                clean += !problems;
                total_problems += problems;
                if (problems) {
                    fprintf(stderr, "%s: %d not expressed: %s\n", funcs[k]->name, problems, problem_text);
                }
            }
        }
        if (!found) {
            fprintf(stderr, "%s: not one of the game's functions or files\n", want[i]);
        }
    }
    fprintf(stderr, "%d functions, %d with nothing left out, %d things not expressed", total, clean, total_problems);
    fprintf(stderr, "; %d constants that the compiler folded from others\n", folded);
    return 0;
}
