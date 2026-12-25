// rules.c -- check the C in src/ against the project's source rules
//
//   rules                   check every file in src (or in the folder HH_SRC names)
//   rules FILE.c ...        check these files; the others are still read, for what must agree between files
//   rules --test            run the checker on the examples in tools/tests/rules, which aren't in this repository
//
// One line per finding: FILE:LINE: FUNCTION: RULE [match] or advisory, and what is wrong. The exit code is 1 when
// there is a [match] finding: that function does not count as matched. AGENTS.md has the rules that
// matter here, with their numbers. The debug info settles what a guess can't: which locals, statics and types are real.
//
// For an if with nothing in it build/bin/match compiles the file, to compare what the test leaves with the original.
//
// config/older-tests.csv, if there is one, lists the places where only the older release shows a test. Nothing else
// is accepted without proof from the original's instructions. `older check` compares the list with that release.
//
// config/accepted.csv lists the single places where a form that a rule forbids is allowed. An entry is no excuse by itself: see "accepted places".
//
// The three oldest releases are compiled by 2.9 without optimizing. It leaves the jump over every else, every test and all
// code behind a return or break in the function, so there the comparison itself judges them: see keeps_all.

#include "near_stabs.h"
#include "rules_built.h"
#include <dirent.h>
#include <stdarg.h>

// ---------------------------------------------------------------- tokens

enum { T_END, T_WORD, T_NUMBER, T_STRING, T_PUNCT };

typedef struct {
    int kind;
    const char *s;                                           // each distinct spelling is stored once, so == compares
    int line;
    uint8_t macro;                                           // came out of a macro
    uint8_t after_empty;                                     // follows a macro that expanded to nothing
    uint8_t conditional;                                     // how many #if it is in
    const char *at;                                          // in the file's text; NULL when a macro gave it
} Tok;

typedef struct {
    Tok *t;
    int n;
} Toks;

typedef struct {
    int first, last;                                         // lines
    const char *text;
    const char *at;                                          // in the file's text
} Comment;

typedef struct {
    const char *name;
    int nparam;                                              // -1: not function-like
    const char *param[16];
    Toks body;
} Macro;

typedef struct {
    const char *name;
    int line, at;                                            // at: its token
    const char *type;                                        // in a normal form; "" when unknown
    int is_static, is_extern, is_typedef, is_function, has_value;
    int no_params;                                           // a function declared as f(), which is no prototype
    int volatile_object, volatile_target;
    int value, value_end;                                    // the initialiser's tokens
    int bits;                                                // members: the width of a bit-field, or 0
    int scope_end;                                           // locals: the token that closes the block
    int reads, writes;
} Decl;

typedef struct {
    const char *name, *kind;                                 // kind: struct, union, enum or typedef
    int line, has_body;
    Decl *field;
    int nfield;
    const char *body;                                        // its text
} TypeDef;

typedef struct {
    const char *name;
    int line, first_line, is_static, is_inline;              // first_line: where the definition starts
    const char *prototype;
    Decl *param;
    int nparam;
    Toks body;                                               // macros expanded, from { to }
    int last_line;
    int order;
} Function;

typedef struct {
    const char *name;                                        // relative to its folder, src or include
    int is_header, asked;
    int is_local;                                            // from the source folder: a header there is for the files that include it
    int is_parsed;
    uint8_t *seen;                                           // which of header[] it reaches
    int missing;                                             // the line of an include that isn't in the project, or 0
    char *text;
    Toks t;
    Comment *comment;
    int ncomment;
    Macro *macro;
    int nmacro;
    TypeDef *type;
    int ntype;
    Decl *var;
    int nvar;
    Function *func;
    int nfunc;
    Tok *elsewhere;                                          // the words in #else branches, which are not parsed
    int nelsewhere;
    const char **hidden;                                     // names of the headers that `#define X SharedX` takes away
    int nhidden;
    int *zero_if;                                            // lines of #if 0
    int nzero_if;
    const char **include;                                    // the headers it names
    int *include_line;
    int *include_quoted;                                     // "x.h", not <x.h>
    int ninclude;
    int *asm_include;                                        // lines that include assembly
    int nasm_include;
} File;

typedef struct {
    const char *file;
    int line, match;
    const char *function, *rule, *text;
} Finding;

static File *file, *header;
static int nfile, nheader;
static Finding *finding;
static int nfinding;
static Elf game;
static Debug debug;
static HhRow *recorded, *variable;
static int nrecorded, nvariable;

static const char *intern(const char *s, size_t n)
{
    static const char **slot;
    static size_t size, used;
    if (2 * used >= size) {
        size_t old = size;
        const char **was = slot;
        size = size ? 2 * size : 1 << 15;
        slot = xalloc(size * sizeof *slot);
        for (size_t i = 0; i < old; i++) {
            if (was[i]) {
                size_t h = 5381;
                for (const char *p = was[i]; *p; p++) {
                    h = h * 33 + (unsigned char) *p;
                }
                while (slot[h & (size - 1)]) {
                    h++;
                }
                slot[h & (size - 1)] = was[i];
            }
        }
        free(was);
    }
    size_t h = 5381;
    for (size_t i = 0; i < n; i++) {
        h = h * 33 + (unsigned char) s[i];
    }
    for (;; h++) {
        const char *have = slot[h & (size - 1)];
        if (!have) {
            char *copy = xalloc(n + 1);
            memcpy(copy, s, n);
            used++;
            return slot[h & (size - 1)] = copy;
        }
        if (!strncmp(have, s, n) && !have[n]) {
            return have;
        }
    }
}

static __attribute__((format(printf, 1, 2))) const char *keepf(const char *fmt, ...)
{
    char s[3000];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    return intern(s, strlen(s));
}

static __attribute__((format(printf, 6, 7))) void report(const File *f, int line, const char *function, const char *rule, int match, const char *fmt, ...)
{
    char s[2000];
    va_list ap;
    if (!f->asked) {
        return;
    }
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    for (int i = nfinding - 1; i >= 0 && i > nfinding - 20; i--) {
        if (finding[i].file == f->name && finding[i].line == line && !strcmp(finding[i].rule, rule) && !strcmp(finding[i].text, s)) {
            return;
        }
    }
    GROW(finding, nfinding);
    finding[nfinding++] = (Finding) {f->name, line, match, function ? function : "-", rule, strdup(s)};
}

static int is(const Tok *t, const char *s)
{
    return t->kind != T_STRING && !strcmp(t->s, s);
}

static int one_of(const char *s, const char *list)           // list: "|a|b|c|"
{
    char w[80];
    snprintf(w, sizeof w, "|%.70s|", s);
    return strstr(list, w) != NULL;
}

static void push(Toks *l, Tok t)
{
    GROW(l->t, l->n);
    l->t[l->n++] = t;
}

static void close_list(Toks *l)                              // end tokens: they can be looked at but aren't counted
{
    int n = l->n, line = n ? l->t[n - 1].line : 0;
    for (int i = 0; i < 4; i++) {
        push(l, (Tok) {.kind = T_END, .s = "", .line = line});
    }
    l->n = n;
}

// Read one token at p. Returns its end; comments and blanks are the caller's.
static const char *read_token(const char *p, Tok *t)
{
    static const char *const LONG_PUNCT[] = {"<<=", ">>=", "...", "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=",
                                             "&=", "|=", "^=", "##"};
    const char *q = p;
    if (isalpha((unsigned char) *p) || *p == '_' || *p == '$') {
        while (isalnum((unsigned char) *q) || *q == '_' || *q == '$') {
            q++;
        }
        t->kind = T_WORD;
    } else if (isdigit((unsigned char) *p) || (*p == '.' && isdigit((unsigned char) p[1]))) {
        while (isalnum((unsigned char) *q) || *q == '.' || *q == '_' || ((*q == '+' || *q == '-') && strchr("eE", q[-1]) && !strchr("xX", p[1]))) {
            q++;
        }
        t->kind = T_NUMBER;
    } else if (*p == '"' || *p == '\'') {
        for (q++; *q && *q != *p && *q != '\n'; q++) {
            q += *q == '\\' && q[1];
        }
        q += *q == *p;
        t->kind = *p == '"' ? T_STRING : T_NUMBER;
    } else {
        t->kind = T_PUNCT;
        q++;
        for (size_t i = 0; i < sizeof LONG_PUNCT / sizeof *LONG_PUNCT; i++) {
            size_t n = strlen(LONG_PUNCT[i]);
            if (!strncmp(p, LONG_PUNCT[i], n)) {
                q = p + n;
                break;
            }
        }
    }
    t->s = intern(p, (size_t) (q - p));
    return q;
}

static void read_define(File *f, const char *p, const char *end, int line)
{
    Macro m = {.nparam = -1};
    Tok t = {0};
    p += strspn(p, " \t");
    p = read_token(p, &t);
    m.name = t.s;
    if (*p == '(') {
        m.nparam = 0;
        for (p++; p < end && *p != ')';) {
            p += strspn(p, " \t,\\\n");
            if (p < end && *p != ')') {
                p = read_token(p, &t);
                if (m.nparam < 16) {
                    m.param[m.nparam++] = t.s;
                }
            }
        }
        p++;
    }
    while (p < end) {
        if (isspace((unsigned char) *p) || *p == '\\') {
            p++;
        } else if (p[0] == '/' && p[1] == '/') {
            break;
        } else if (p[0] == '/' && p[1] == '*') {
            const char *q = strstr(p + 2, "*/");
            p = q ? q + 2 : end;
        } else {
            t = (Tok) {.line = line, .macro = 1};
            p = read_token(p, &t);
            push(&m.body, t);
        }
    }
    GROW(f->macro, f->nmacro);
    f->macro[f->nmacro++] = m;
}

// Split a file into tokens, comments and macros. `#if 0` is left out. Of other conditionals the first branch is parsed;
// from the others only the words are kept, so that a local used there counts as used.
static void tokenize(File *f)
{
    const char *p = f->text;
    int line = 1, fresh = 1, depth = 0, dead = 0;            // dead: the #if depth at which the skipped part began
    uint8_t taken[64] = {0};                                 // has this conditional had its branch?
    while (*p) {
        if (*p == '\n') {
            line++;
            fresh = 1;
            p++;
        } else if (isspace((unsigned char) *p) || *p == '\\') {
            p++;
        } else if (p[0] == '/' && (p[1] == '/' || p[1] == '*')) {
            const char *q = p[1] == '/' ? p + strcspn(p, "\n") : strstr(p + 2, "*/");
            q = !q ? p + strlen(p) : p[1] == '*' ? q + 2 : q;
            Comment c = {line, line, intern(p, (size_t) (q - p)), p};
            for (; p < q; p++) {
                line += *p == '\n';
            }
            c.last = line;
            GROW(f->comment, f->ncomment);
            f->comment[f->ncomment++] = c;
        } else if (*p == '#' && fresh) {
            const char *end = p;
            int here = line;
            while (*end && *end != '\n') {
                if (*end == '\\' && (end[1] == '\n' || (end[1] == '\r' && end[2] == '\n'))) {
                    end += end[1] == '\r';
                    end++;
                    line++;
                } else if (end[0] == '/' && (end[1] == '*' || end[1] == '/') && !dead) {
                    break;                                   // the comment is read as one
                }
                end++;
            }
            const char *w = p + 1 + strspn(p + 1, " \t");
            const char *arg = w + strcspn(w, " \t\n(\"</");
            const char *value = arg + strspn(arg, " \t");
            if (!strncmp(w, "if", 2)) {
                depth++;
                taken[depth & 63] = 1;
                if (!dead && !strncmp(w, "if ", 3) && *value == '0' && !isalnum((unsigned char) value[1])) {
                    dead = depth;
                    taken[depth & 63] = 0;
                    GROW(f->zero_if, f->nzero_if);
                    f->zero_if[f->nzero_if++] = here;
                }
            } else if (!strncmp(w, "el", 2) && (!dead || dead == depth)) {
                dead = taken[depth & 63] ? depth : 0;
                taken[depth & 63] = 1;
            } else if (!strncmp(w, "endif", 5)) {
                if (dead == depth) {
                    dead = 0;
                }
                depth--;
            } else if (!dead && !strncmp(w, "include", 7) && (*value == '"' || *value == '<') && !memmem(value, (size_t) (end - value), ".s\"", 3)
                       && !memmem(value, (size_t) (end - value), ".inc\"", 5)) {
                int n = f->ninclude;
                GROW(f->include, n);
                GROW(f->include_line, n);
                GROW(f->include_quoted, n);
                f->include[n] = intern(value + 1, strcspn(value + 1, "\">\n"));
                f->include_line[n] = here;
                f->include_quoted[n] = *value == '"';
                f->ninclude++;
            } else if (!dead && !strncmp(w, "define", 6)) {
                const char *whole = p;                       // a macro keeps going over a comment on its line
                while (*whole && *whole != '\n') {
                    whole += *whole == '\\' && whole[1] == '\n' ? 2 : 1;
                }
                read_define(f, arg, whole, here);
            } else if (!dead && !strncmp(w, "undef", 5)) {   // #define X SharedX, the includes, #undef X
                const char *name = intern(value, strspn(value, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"));
                for (int k = 0; k < f->nmacro; k++) {
                    if (f->macro[k].name == name) {
                        if (f->macro[k].nparam < 0 && f->macro[k].body.n == 1 && f->macro[k].body.t[0].kind == T_WORD) {
                            GROW(f->hidden, f->nhidden);
                            f->hidden[f->nhidden++] = name;
                        }
                        f->macro[k--] = f->macro[--f->nmacro];
                    }
                }
            } else if (!dead && ((!strncmp(w, "include", 7) && *value == '"' && (memmem(value, (size_t) (end - value), ".s\"", 3) || memmem(value, (size_t) (end - value), ".inc\"", 5)))
                                 || (!strncmp(w, "pragma", 6) && memmem(value, (size_t) (end - value), "_ASM", 4)))) {
                GROW(f->asm_include, f->nasm_include);
                f->asm_include[f->nasm_include++] = here;
            }
            p = end;
        } else if (dead) {
            Tok t = {.line = line};
            p = read_token(p, &t);
            if (t.kind == T_WORD && taken[dead & 63]) {
                GROW(f->elsewhere, f->nelsewhere);
                f->elsewhere[f->nelsewhere++] = t;
            }
            fresh = 0;
        } else {
            Tok t = {.line = line, .conditional = (uint8_t) (depth > 0 ? depth : 0), .at = p};
            p = read_token(p, &t);
            push(&f->t, t);
            fresh = 0;
        }
    }
    close_list(&f->t);
}

static int has_folders;                                      // does toolchain.json name folders for the includes ("projects")?

// The header an include names: for "x.h" one in the includer's own folder, else one in include/. -1 when there is none.
static int find_header(const File *f, int i)
{
    const char *want = f->include[i], *slash = strrchr(want, '/'), *folder = strrchr(f->name, '/');
    char path[600];
    snprintf(path, sizeof path, "%.*s%s", folder ? (int) (folder + 1 - f->name) : 0, f->name, want);
    for (char *p = path; *p;) {                              // leave out "./" and "folder/../"
        char *next = strchr(p, '/');
        if (!strncmp(p, "./", 2)) {
            memmove(p, p + 2, strlen(p + 2) + 1);
        } else if (next && strncmp(p, "../", 3) && !strncmp(next + 1, "../", 3)) {
            memmove(p, next + 4, strlen(next + 4) + 1);
            p = path;
        } else {
            p = next ? next + 1 : p + strlen(p);
        }
    }
    for (int k = 0; f->include_quoted[i] && k < nheader; k++) {
        if (header[k].is_local == f->is_local && !strcmp(header[k].name, path)) {
            return k;
        }
    }
    while (!strncmp(want, "../", 3) || !strncmp(want, "./", 2)) {
        want += want[1] == '.' ? 3 : 2;
    }
    int best = -1, nearest = -1;
    for (int k = 0; has_folders && f->include_quoted[i] && k < nheader; k++) {        // "maths/inc/Maths.h", by a folder of toolchain.json
        size_t have = strlen(header[k].name), tail = strlen(want);
        if (header[k].is_local && f->is_local && (have == tail || (have > tail && header[k].name[have - tail - 1] == '/')) && !strcasecmp(header[k].name + have - tail, want)) {
            int common = 0;                                  // ../inc of this library, not another library's header of the same name
            while (f->name[common] && f->name[common] == header[k].name[common]) {
                common++;
            }
            best = common > nearest ? k : best;
            nearest = common > nearest ? common : nearest;
        }
    }
    if (best >= 0) {
        return best;
    }
    want = f->include[i];
    for (int k = 0; k < nheader; k++) {
        if (!header[k].is_local && (header[k].name == want || (slash && !strcmp(header[k].name, slash + 1)))) {
            return k;
        }
    }
    return -1;
}

// Mark the headers a file reaches through its includes. Returns the line of the first one that isn't there, or 0.
static int reach(const File *f, uint8_t *seen)
{
    int missing = 0;
    for (int i = 0; i < f->ninclude; i++) {
        int k = find_header(f, i), gone = k < 0;
        if (k >= 0 && !seen[k]) {
            seen[k] = 1;
            gone = reach(&header[k], seen) != 0;
        }
        missing = missing ? missing : gone ? f->include_line[i] : 0;
    }
    return missing;
}

static int sees(const File *f, int k)                        // do the contents of header[k] count for f?
{
    return !header[k].is_local || (f && f->seen && f->seen[k]);
}

static int includes(const File *f, const File *h)            // both from the source folder
{
    for (int k = 0; h->is_header && k < nheader; k++) {
        if (header[k].is_local && header[k].name == h->name) {
            return f->seen && f->seen[k];
        }
    }
    return 0;
}

static const Macro *find_macro(const File *f, const char *name)
{
    for (int i = f->nmacro - 1; i >= 0; i--) {
        if (f->macro[i].name == name) {
            return &f->macro[i];
        }
    }
    for (int k = 0; k < nheader; k++) {
        for (int i = 0; sees(f, k) && i < header[k].nmacro; i++) {
            if (header[k].macro[i].name == name) {
                return &header[k].macro[i];
            }
        }
    }
    return NULL;
}

// Copy tokens [i, end) to out with their macros expanded.
static void expand(const File *f, const Tok *t, int i, int end, Toks *out, int depth, int in_macro, int line)
{
    int empty = 0;
    for (; i < end; i++) {
        const Macro *m = t[i].kind == T_WORD && depth < 12 ? find_macro(f, t[i].s) : NULL;
        if (m && m->nparam >= 0 && !(i + 1 < end && is(&t[i + 1], "("))) {
            m = NULL;
        }
        if (!m) {
            Tok c = t[i];
            c.macro |= (uint8_t) in_macro;
            c.after_empty = (uint8_t) empty;
            if (in_macro) {
                c.line = line;
            }
            push(out, c);
            empty = 0;
            continue;
        }
        int before = out->n, here = in_macro ? line : t[i].line, arg_at[17] = {0}, arg_end[17] = {0}, narg = 0;
        if (m->nparam >= 0) {
            int level = 0;
            i += 2;
            arg_at[0] = i;
            for (; i < end; i++) {
                if (level == 0 && (is(&t[i], ",") || is(&t[i], ")"))) {
                    arg_end[narg] = i;
                    narg += narg < 15;
                    if (is(&t[i], ")")) {
                        break;
                    }
                    arg_at[narg] = i + 1;
                }
                level += is(&t[i], "(") - is(&t[i], ")");
            }
        }
        Toks body = {0};
        for (int k = 0; k < m->body.n; k++) {
            const Tok *b = &m->body.t[k];
            int which = -1;
            for (int a = 0; a < m->nparam && a < narg; a++) {
                if (m->param[a] == b->s) {
                    which = a;
                }
            }
            if (b->s[0] == '#' && b->kind == T_PUNCT) {
                continue;
            }
            if (which < 0) {
                Tok c = *b;
                c.line = here;
                push(&body, c);
            } else {
                for (int a = arg_at[which]; a < arg_end[which]; a++) {
                    push(&body, t[a]);
                }
            }
        }
        for (int k = 0; k < body.n; k++) {                   // a macro never expands inside itself
            if (body.t[k].s == m->name) {
                body.n = 0;
            }
        }
        expand(f, body.t, 0, body.n, out, depth + 1, 0, here);
        free(body.t);
        empty = out->n == before;
    }
    close_list(out);
    if (empty) {
        out->t[out->n].after_empty = 1;
    }
}

// ---------------------------------------------------------------- constants and types in the source

static int closing(const Tok *t, int i, int end)             // the bracket that closes the one at i
{
    int level = 0;
    for (; i < end; i++) {
        if (t[i].kind == T_PUNCT && !t[i].s[1]) {
            level += strchr("([{", t[i].s[0]) ? 1 : strchr(")]}", t[i].s[0]) ? -1 : 0;
            if (level <= 0) {
                return i;
            }
        }
    }
    return end;
}

typedef struct {
    const Tok *t;
    int i, end, bad;
} Eval;

static long long eval_level(Eval *e, int level);

static long long eval_atom(Eval *e)
{
    const Tok *t = &e->t[e->i];
    if (e->i >= e->end) {
        e->bad = 1;
        return 0;
    }
    e->i++;
    if (t->kind == T_NUMBER && t->s[0] != '\'' && (strchr("xX", t->s[1]) || !strpbrk(t->s, ".eEfF"))) {
        return (long long) strtoull(t->s, NULL, 0);
    }
    if (is(t, "(")) {
        long long v = eval_level(e, 0);
        e->bad |= !(e->i < e->end && is(&e->t[e->i], ")"));
        e->i++;
        return v;
    }
    if (is(t, "-")) {
        return -eval_atom(e);
    }
    if (is(t, "+")) {
        return eval_atom(e);
    }
    if (is(t, "~")) {
        return ~eval_atom(e);
    }
    if (t->kind == T_WORD) {                                 // an enumerator
        for (int k = 0; k < nheader + nfile; k++) {
            const File *f = k < nheader ? &header[k] : &file[k - nheader];
            for (int j = 0; j < f->ntype; j++) {
                for (int n = 0; f->type[j].kind[0] == 'e' && n < f->type[j].nfield; n++) {
                    if (f->type[j].field[n].name == t->s) {
                        return f->type[j].field[n].value;
                    }
                }
            }
        }
    }
    e->bad = 1;
    return 0;
}

static long long eval_level(Eval *e, int level)
{
    static const char *const OPS[] = {"|", "^", "&", "|<<|>>|", "|+|-|", "|*|/|%|"};
    if (level == 6) {
        return eval_atom(e);
    }
    long long v = eval_level(e, level + 1);
    while (e->i < e->end && !e->bad) {
        const char *op = e->t[e->i].s;
        if (!(level < 3 ? !strcmp(op, OPS[level]) : one_of(op, OPS[level]))) {
            break;
        }
        e->i++;
        long long w = eval_level(e, level + 1);
        switch (op[0]) {
        case '|':
            v |= w;
            break;
        case '^':
            v ^= w;
            break;
        case '&':
            v &= w;
            break;
        case '<':
            v = w >= 0 && w < 64 ? (long long) ((unsigned long long) v << w) : 0;
            break;
        case '>':
            v = w >= 0 && w < 64 ? v >> w : 0;
            break;
        case '+':
            v += w;
            break;
        case '-':
            v -= w;
            break;
        case '*':
            v *= w;
            break;
        default:
            if (!w) {
                e->bad = 1;
            } else {
                v = op[0] == '/' ? v / w : v % w;
            }
        }
    }
    return v;
}

static int constant(const Tok *t, int i, int end, long long *value)
{
    Eval e = {t, i, end, i >= end};
    long long v = e.bad ? 0 : eval_level(&e, 0);
    *value = v;
    return !e.bad && e.i == end;
}

#define STORAGE "|static|extern|typedef|register|auto|inline|__inline|__inline__|__extension__|"
#define QUALIFIER "|const|volatile|__const|__volatile__|__volatile|__const__|"
#define BUILTIN "|void|char|short|int|long|float|double|signed|unsigned|__signed__|__signed|"

static int is_volatile_word(const char *s)
{
    return one_of(s, "|volatile|__volatile__|__volatile|");
}

static struct { const char *name; const TypeDef *type; } shared[2][1 << 14];           // the types in include/, once all are read
static int shared_ready;

static size_t slot_of(const char *name)
{
    return ((uintptr_t) name >> 4) * 2654435761u >> 7 & ((1 << 14) - 1);
}

static void index_types(void)
{
    memset(shared, 0, sizeof shared);
    for (int k = 0; k < nheader; k++) {
        for (int i = 0; i < header[k].ntype; i++) {
            const TypeDef *d = &header[k].type[i];
            int tag = d->kind[0] != 't';
            if (d->name && (d->has_body || !tag)) {
                size_t h = slot_of(d->name);
                while (shared[tag][h].name && shared[tag][h].name != d->name) {
                    h = (h + 1) % (1 << 14);
                }
                if (!shared[tag][h].name) {
                    shared[tag][h].name = d->name;
                    shared[tag][h].type = d;
                }
            }
        }
    }
    shared_ready = 1;
}

static const TypeDef *find_shared(const char *name, int tag)
{
    for (size_t h = slot_of(name); shared_ready && shared[tag][h].name; h = (h + 1) % (1 << 14)) {
        if (shared[tag][h].name == name) {
            return shared[tag][h].type;
        }
    }
    return NULL;
}

static const TypeDef *find_type(const File *f, const char *name, int tag)
{
    for (int i = 0; f && i < f->ntype; i++) {
        if (f->type[i].name == name && (f->type[i].kind[0] != 't') == tag && f->type[i].has_body) {
            return &f->type[i];
        }
    }
    for (int k = 0; k < nheader; k++) {
        for (int i = 0; (header[k].is_local || !shared_ready) && sees(f, k) && i < header[k].ntype; i++) {
            if (header[k].type[i].name == name && (header[k].type[i].kind[0] != 't') == tag && header[k].type[i].has_body) {
                return &header[k].type[i];
            }
        }
    }
    return find_shared(name, tag);
}

static int is_type_word(const File *f, const Tok *t)
{
    return t->kind == T_WORD && (one_of(t->s, BUILTIN) || one_of(t->s, QUALIFIER) || one_of(t->s, "|struct|union|enum|") || find_type(f, t->s, 0) != NULL);
}

static void add_text(char *s, size_t n, const char *word)
{
    size_t len = strlen(s);
    if (len < n) {
        snprintf(s + len, n - len, "%s%s", len ? " " : "", word);
    }
}

static int read_type_body(File *f, const Tok *t, int i, int end, TypeDef *d);

typedef struct {
    char text[600];
    int is_static, is_extern, is_typedef, is_volatile, seen;
} Spec;

// The words before the declarators: storage, qualifiers and the type, which may be defined on the spot.
static int read_spec(File *f, const Tok *t, int i, int end, Spec *s)
{
    int is_unsigned = 0, is_signed = 0, nlong = 0, is_short = 0;
    const char *base = NULL;
    memset(s, 0, sizeof *s);
    for (; i < end && t[i].kind == T_WORD; i++) {
        const char *w = t[i].s;
        if (one_of(w, STORAGE)) {
            s->is_static |= !strcmp(w, "static");
            s->is_extern |= !strcmp(w, "extern");
            s->is_typedef |= !strcmp(w, "typedef");
        } else if (one_of(w, QUALIFIER)) {
            s->is_volatile |= is_volatile_word(w);
        } else if (one_of(w, "|unsigned|signed|__signed__|__signed|long|short|")) {
            is_unsigned |= w[0] == 'u';
            is_signed |= strstr(w, "signed") && w[0] != 'u';
            nlong += w[0] == 'l';
            is_short |= !strcmp(w, "short");
            s->seen = 1;
        } else if (one_of(w, BUILTIN)) {
            base = w;
            s->seen = 1;
        } else if (one_of(w, "|struct|union|enum|") && !s->seen) {
            TypeDef d = {.kind = w, .line = t[i].line};
            char name[300] = "";
            add_text(name, sizeof name, w);
            if (t[i + 1].kind == T_WORD) {
                d.name = t[++i].s;
                add_text(name, sizeof name, d.name);
            }
            if (is(&t[i + 1], "{")) {
                int close = read_type_body(f, t, i + 1, end, &d);
                if (!d.name) {
                    snprintf(name, sizeof name, "%s { %.250s }", w, d.body);
                }
                GROW(f->type, f->ntype);
                f->type[f->ntype++] = d;
                i = close;
            }
            snprintf(s->text, sizeof s->text, "%s", name);
            s->seen = 1;
        } else if (!strcmp(w, "__attribute__") && is(&t[i + 1], "(")) {
            i = closing(t, i + 1, end);
        } else if (!s->seen) {
            const TypeDef *d = find_type(f, w, 0);
            s->is_volatile |= d && d->nfield && d->field[0].volatile_object;
            snprintf(s->text, sizeof s->text, "%.500s", w);
            s->seen = 1;
        } else {
            break;
        }
    }
    if (!s->text[0]) {
        const char *b = base ? base : "int";
        int plain = !strcmp(b, "int");
        snprintf(s->text, sizeof s->text, "%s%s%s%s", is_unsigned ? "unsigned " : is_signed && !strcmp(b, "char") ? "signed " : "", is_short ? "short" : nlong > 1 ? "long long" : nlong ? "long" : "",
                 (is_short || nlong) && !plain ? " " : "", (is_short || nlong) && plain ? "" : b);
    }
    return i;
}

// One declarator, with its initialiser or bit-field width. The type's normal form leaves out const and volatile, and
// the parameters of function pointers, because the debug info does.
static int read_declarator(const Tok *t, int i, int end, const Spec *s, Decl *d)
{
    char left[200] = "", right[300] = "";
    int stars = 0, close[8], nclose = 0;
    memset(d, 0, sizeof *d);
    d->is_static = s->is_static;
    d->is_extern = s->is_extern;
    d->is_typedef = s->is_typedef;
    for (; i < end; i++) {                                   // up to the name
        if (is(&t[i], "*")) {
            stars++;
            d->volatile_object = 0;
            add_text(left, sizeof left, "*");
        } else if (is(&t[i], "(") && nclose < 8 && !is(&t[i + 1], ")")) {
            close[nclose++] = closing(t, i, end);
            add_text(left, sizeof left, "(");
        } else if (t[i].kind == T_WORD && one_of(t[i].s, QUALIFIER)) {
            d->volatile_object |= stars && is_volatile_word(t[i].s);
        } else if (is(&t[i], "__attribute__") && is(&t[i + 1], "(")) {
            i = closing(t, i + 1, end);
        } else {
            break;
        }
    }
    d->line = t[i < end ? i : end - 1].line;
    d->at = i;
    if (i < end && t[i].kind == T_WORD) {
        d->name = t[i++].s;
    }
    for (int inner = 1; i < end;) {                          // arrays and parameter lists
        if (is(&t[i], "[")) {
            int c = closing(t, i, end);
            long long v;
            add_text(right, sizeof right, c == i + 1 ? "[]" : constant(t, i + 1, c, &v) ? keepf("[%lld]", v) : "[?]");
            i = c + 1;
        } else if (is(&t[i], "(")) {
            d->is_function |= inner && !nclose && !right[0];
            d->no_params |= d->is_function && closing(t, i, end) == i + 1;
            add_text(right, sizeof right, "()");
            i = closing(t, i, end) + 1;
        } else if (nclose && i == close[nclose - 1]) {
            nclose--;
            add_text(right, sizeof right, ")");
            i++;
            inner = 0;
        } else {
            break;
        }
    }
    while (i < end && (is(&t[i], "__attribute__") || is(&t[i], "asm") || is(&t[i], "__asm__")) && is(&t[i + 1], "(")) {
        i = closing(t, i + 1, end) + 1;
    }
    if (is(&t[i], ":")) {
        long long v;
        int stop = i + 1;
        while (stop < end && !is(&t[stop], ",") && !is(&t[stop], ";")) {
            stop++;
        }
        d->bits = constant(t, i + 1, stop, &v) ? (int) v : -1;
        while (i < end && !is(&t[i], ",") && !is(&t[i], ";")) {
            i++;
        }
    }
    if (is(&t[i], "=")) {
        d->has_value = 1;
        d->value = ++i;
        while (i < end && !is(&t[i], ",") && !is(&t[i], ";") && !is(&t[i], ")")) {
            i = strchr("([{", t[i].s[0]) && t[i].kind == T_PUNCT ? closing(t, i, end) + 1 : i + 1;
        }
        d->value_end = i;
    }
    d->volatile_target = stars && s->is_volatile;
    d->volatile_object |= !stars && s->is_volatile;
    d->type = keepf("%s%s%s%s%s", s->text, *left ? " " : "", left, *right ? " " : "", right);
    return i;
}

static int read_type_body(File *f, const Tok *t, int i, int end, TypeDef *d)
{
    int close = closing(t, i, end);
    char text[3000] = "";
    d->has_body = 1;
    for (int k = i + 1; k < close; k++) {
        add_text(text, sizeof text, t[k].s);
    }
    d->body = intern(text, strlen(text));
    long long next = 0;
    for (int k = i + 1; k < close;) {
        if (d->kind[0] == 'e') {
            Decl e = {.name = t[k].s, .line = t[k].line, .type = ""};
            int stop = k + 1;
            while (stop < close && !is(&t[stop], ",")) {
                stop = is(&t[stop], "(") ? closing(t, stop, close) + 1 : stop + 1;
            }
            if (is(&t[k + 1], "=") && !constant(t, k + 2, stop, &next)) {
                next = 0;
            }
            e.value = (int) next++;
            GROW(d->field, d->nfield);
            d->field[d->nfield++] = e;
            k = stop + 1;
            continue;
        }
        Spec s;
        int from = k;
        k = read_spec(f, t, k, close, &s);
        while (k < close && !is(&t[k], ";")) {
            Decl m;
            int at = k;
            k = read_declarator(t, k, close, &s, &m);
            GROW(d->field, d->nfield);
            d->field[d->nfield++] = m;
            k += is(&t[k], ",") || k == at;
        }
        k += k < close || k == from;
    }
    return close;
}

static void read_params(File *f, const Tok *t, int open, int close, Decl **list, int *n)
{
    *list = NULL;
    *n = 0;
    for (int i = open + 1; i < close;) {
        Spec s;
        Decl d;
        int from = i;
        i = read_spec(f, t, i, close, &s);
        i = read_declarator(t, i, close, &s, &d);
        if (d.name || strcmp(d.type, "void")) {
            GROW(*list, *n);
            (*list)[(*n)++] = d;
        }
        while (i < close && !is(&t[i], ",")) {
            i++;
        }
        i += i < close || i == from;
    }
}

static void check_file_scope(File *f, const Decl *d, const Tok *t);

// Read a file's declarations and find its functions.
static int has_word(const Tok *t, int i, int end, const char *words)
{
    for (; i < end; i++) {
        if (t[i].kind == T_WORD && one_of(t[i].s, words)) {
            return 1;
        }
    }
    return 0;
}

static void parse_file(File *f)
{
    const Tok *t = f->t.t;
    int n = f->t.n;
    for (int i = 0; i < n;) {
        Spec s;
        int start = i, stop = 0;
        if (is(&t[i], ";") || is(&t[i], "}")) {
            i++;
            continue;
        }
        if (t[i].kind == T_WORD && one_of(t[i].s, "|asm|__asm|__asm__|_asm|INCLUDE_ASM|INCLUDE_RODATA|GLOBAL_ASM|")) {
            report(f, t[i].line, NULL, "R18", 1, "assembly outside a function: %s", t[i].s);
            while (i < n && !is(&t[i], ";") && !is(&t[i], ")")) {
                i = is(&t[i], "(") ? closing(t, i, n) : i + 1;
            }
            i++;
            continue;
        }
        i = read_spec(f, t, i, n, &s);
        while (i < n && !stop) {
            Decl d;
            int at = i;
            i = read_declarator(t, i, n, &s, &d);
            if (d.is_function && !is(&t[i], ";") && !is(&t[i], ",")) {
                while (i < n && !is(&t[i], "{") && !is(&t[i], "}")) {                  // an old-style parameter list
                    i++;
                }
                if (is(&t[i], "{")) {
                    int close = closing(t, i, n), open = d.at + 1;
                    Function fn = {.name = d.name ? d.name : "?", .line = d.line, .first_line = t[start].line, .is_static = s.is_static, .prototype = d.type,
                                   .is_inline = has_word(t, start, d.at, "|inline|__inline|__inline__|"),
                                   .last_line = t[close < n ? close : n - 1].line, .order = f->nfunc};
                    read_params(f, t, open, closing(t, open, n), &fn.param, &fn.nparam);
                    expand(f, t, i, close < n ? close + 1 : n, &fn.body, 0, 0, 0);
                    GROW(f->func, f->nfunc);
                    f->func[f->nfunc++] = fn;
                    i = close;
                }
                stop = 1;
            } else if (d.name) {
                if (s.is_typedef) {
                    TypeDef y = {.name = d.name, .kind = "typedef", .line = d.line, .has_body = 1, .body = d.type};
                    GROW(y.field, y.nfield);
                    y.field[y.nfield++] = d;
                    GROW(f->type, f->ntype);
                    f->type[f->ntype++] = y;
                } else {
                    GROW(f->var, f->nvar);
                    f->var[f->nvar++] = d;
                    check_file_scope(f, &d, t);
                }
            }
            if (is(&t[i], ",")) {
                i++;
            } else if (is(&t[i], ";") || i == at) {
                stop = 1;
            } else if (!stop) {                              // something this parser doesn't know: go on after it
                while (i < n && !is(&t[i], ";") && !is(&t[i], "}")) {
                    i = is(&t[i], "{") || is(&t[i], "(") ? closing(t, i, n) + 1 : i + 1;
                }
                stop = 1;
            }
        }
        i += i < n;
    }
}

// The normal form of a declaration from the debug info, and the name in it.
static Decl recorded_decl(const char *text, Decl **param, int *nparam)
{
    File f = {.text = strdup(keepf("%s;", text))};
    Spec s;
    Decl d;
    tokenize(&f);
    int i = read_spec(&f, f.t.t, 0, f.t.n, &s);
    read_declarator(f.t.t, i, f.t.n, &s, &d);
    if (param) {
        read_params(&f, f.t.t, d.at + 1, closing(f.t.t, d.at + 1, f.t.n), param, nparam);
    }
    return d;
}

static const char *recorded_type(Type *t, const char *name)
{
    char s[700];
    declare(s, sizeof s, t, name);
    return recorded_decl(s, NULL, NULL).type;
}

// ---------------------------------------------------------------- comments

static int contains_word(const char *text, const char *word)
{
    size_t n = strlen(word);
    for (const char *p = text; (p = strcasestr(p, word)); p++) {
        if (!(p > text && (isalnum((unsigned char) p[-1]) || p[-1] == '_')) && !(isalnum((unsigned char) p[n]) || p[n] == '_')) {
            return 1;
        }
    }
    return 0;
}

static int comment_says(const File *f, int first, int last, const char *const *words)
{
    for (int i = 0; i < f->ncomment; i++) {
        if (f->comment[i].last >= first && f->comment[i].first <= last) {
            for (int k = 0; words[k]; k++) {
                if (contains_word(f->comment[i].text, words[k])) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

static const char *const SAYS_UNUSED[] = {"unused", "not used", "never used", "never read", "debug info", "R36", NULL};
static const char *const SAYS_VOLATILE[] = {"volatile", NULL};
static const char *const SAYS_UNREACHED[] = {"never reached", "can't be reached", NULL};
static const char *const SAYS_OUR_NAME[] = {"our name", NULL};

// The debug info doesn't record volatile, so a note is needed, and somebody has to read it.
static void report_volatile(const File *f, int line, const char *function, const char *what, const char *name)
{
    int noted = comment_says(f, line - 1, line, SAYS_VOLATILE);
    report(f, line, function, "R17", !noted, noted ? "volatile %s%s: is the evidence in its note right?" : "volatile %s%s without a `// volatile: <evidence>` note", what, name);
}

// ---------------------------------------------------------------- one function

typedef struct {
    File *f;
    const char *unit;                                        // the source file whose copy of the function this is; not f for a header
    Function *fn;
    struct { int offset, size, loads; } own[32];             // members the original's code sets to themselves, less those already seen
    int nown;
    const Tok *t;
    int n;
    Decl *local;
    int nlocal;
    const DebugFunc *debug;                                  // NULL when the debug info has no such function
    uint8_t *handled;                                        // casts already reported
    Decl *proto;                                             // functions declared inside this one
    int nproto;
    int *lost;                                               // the empty loops that macros give: where their tokens begin
    int nlost;
} Ctx;

static const DebugFunc *find_debug(const char *unit, const char *name)
{
    for (int i = 0; i < debug.nfunc; i++) {
        if (!strcmp(debug.func[i].name, name) && !strcmp(debug.func[i].file, unit)) {
            return &debug.func[i];
        }
    }
    return NULL;
}

static const HhRow *find_row(const HhRow *rows, int n, const char *unit, const char *name)
{
    const HhRow *other = NULL;
    for (int i = 0; i < n; i++) {
        if (!strcmp(rows[i].name, name)) {
            if (!strcmp(rows[i].file, unit)) {
                return &rows[i];
            }
            other = other ? other : &rows[i];
        }
    }
    return other;
}

static const Local *recorded_local(const DebugFunc *d, const char *name)
{
    for (int i = 0; d && i < d->nparam + d->nlocal; i++) {
        const Local *l = i < d->nparam ? &d->param[i] : &d->local[i - d->nparam];
        if (!strcmp(l->name, name)) {
            return l;
        }
    }
    return NULL;
}

static int recorded_static(const DebugFunc *d, const char *name)
{
    for (int i = 0; d && i < d->nstatic; i++) {
        if (!strcmp(d->static_name[i], name)) {
            return 1;
        }
    }
    return 0;
}

static const Decl *local_at(const Ctx *c, const char *name, int at)
{
    const Decl *found = NULL;
    for (int i = 0; i < c->nlocal; i++) {
        if (c->local[i].name == name && c->local[i].at <= at && at < c->local[i].scope_end && (!found || c->local[i].at > found->at)) {
            found = &c->local[i];
        }
    }
    return found;
}

static int is_param(const Ctx *c, const char *name)
{
    for (int i = 0; i < c->fn->nparam; i++) {
        if (c->fn->param[i].name == name) {
            return 1;
        }
    }
    return 0;
}

// ---------------------------------------------------------------- what the original's instructions show
//
// Only the original's code can excuse an odd statement, never a comment: a comment is the claim of whoever wrote it.
// Without optimisation `p->m = p->m` works out the same address twice, loads and stores. The statement `x = x` leaves
// nothing when x is a plain variable. A load and a store through one register don't count: an assignment used as a value
// gives those when its type converts, as in `if ((fd = f()) == -1)` with an unsigned fd, or `y = x = p->a_short`. Tests
// with nothing under them are further down, at "empty branches".

typedef struct {
    int offset, loads, bad;
    char text[240];                                          // where the pointer comes from
} Address;

static int is_jump(uint32_t w)
{
    uint32_t op = w >> 26, fn = w & 63;
    return (op >= 1 && op <= 7) || (op >= 20 && op <= 23) || (op == 17 && (w >> 21 & 31) == 8) || (!op && (fn == 8 || fn == 9));
}

static uint32_t register_set(uint32_t w)                     // the register an instruction changes, or 0
{
    uint32_t op = w >> 26, rs = w >> 21 & 31;
    if (op == 0 || op == 28) {
        return w >> 11 & 31;
    }
    return (op >= 8 && op <= 15) || (op >= 24 && op <= 27) || op == 30 || (op >= 32 && op <= 39) || op == 55 || (op == 17 && rs < 4) ? w >> 16 & 31 : 0;
}

// How the value of a register before instruction i was worked out.
static Address trace(const uint8_t *code, int i, uint32_t reg, int depth)
{
    Address a = {.bad = depth > 14};
    if (reg >= 28 && reg <= 30) {
        snprintf(a.text, sizeof a.text, "$%u", reg);
        return a;
    }
    if (!reg || a.bad) {
        return a;
    }
    uint32_t w = 0;
    int k = i - 1;
    for (; k >= 0; k--) {
        w = get32(code + 4 * k);
        if (is_jump(w) || register_set(w) == reg) {
            break;
        }
    }
    uint32_t op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, fn = w & 63;
    int imm = (int16_t) w;
    a.bad = 1;
    if (k < 0 || is_jump(w)) {
        return a;
    }
    if (op == 9 || op == 25) {
        a = trace(code, k, rs, depth + 1);
        a.offset += imm;
    } else if (op == 15) {
        a = (Address) {.offset = (int) ((w & 0xFFFF) << 16)};
    } else if (op == 13 && !rs) {
        a = (Address) {.offset = (int) (w & 0xFFFF)};
    } else if (op == 35) {
        Address from = trace(code, k, rs, depth + 1);
        a = (Address) {.loads = from.loads + 1, .bad = from.bad};
        a.bad |= snprintf(a.text, sizeof a.text, "[%s+%d]", from.text, from.offset + imm) >= (int) sizeof a.text;
    } else if (op == 0 || op == 28) {
        Address x = trace(code, k, rs, depth + 1), y = trace(code, k, rt, depth + 1);
        int sum = !op && (fn == 0x21 || fn == 0x2D || fn == 0x25);
        a = (Address) {.loads = x.loads + y.loads, .bad = x.bad || y.bad};
        if (sum && (!x.text[0] || !y.text[0])) {
            a.bad |= snprintf(a.text, sizeof a.text, "%s%s", x.text, y.text) >= (int) sizeof a.text;
            a.offset = x.offset + y.offset;
        } else if (sum) {
            a.offset = x.offset + y.offset;
            a.bad |= snprintf(a.text, sizeof a.text, "(%s %s)", x.text, y.text) >= (int) sizeof a.text;
        } else {
            a.bad |= snprintf(a.text, sizeof a.text, "(%s+%d %u:%u:%u %s+%d)", x.text, x.offset, op, fn, w >> 6 & 31, y.text, y.offset) >= (int) sizeof a.text;
        }
    }
    return a;
}

static void read_original(Ctx *c)
{
    static const struct { uint8_t load, store, size; } PAIR[] = {{32, 40, 1}, {36, 40, 1}, {33, 41, 2}, {37, 41, 2}, {35, 43, 4}, {49, 57, 4}, {55, 63, 8}};
    const HhRow *r = find_row(recorded, nrecorded, c->unit, c->fn->name);
    const uint8_t *p = r && !strcmp(r->file, c->unit) ? elf_at(&game, r->addr, r->size) : NULL;
    for (int i = 0; p && i + 1 < (int) r->size / 4; i++) {
        uint32_t w = get32(p + 4 * i), next = get32(p + 4 * i + 4), op = w >> 26, rs = w >> 21 & 31, rt = w >> 16 & 31, base = next >> 21 & 31;
        for (size_t k = 0; k < sizeof PAIR / sizeof *PAIR; k++) {
            if (op != PAIR[k].load || next >> 26 != PAIR[k].store || (next >> 16 & 31) != rt || rs == base) {
                continue;
            }
            Address from = trace(p, i, rs, 0), to = trace(p, i, base, 0);
            from.offset += (int16_t) w;
            to.offset += (int16_t) next;
            if (!from.bad && !to.bad && from.loads && from.offset == to.offset && !strcmp(from.text, to.text) && c->nown < 32) {
                c->own[c->nown].offset = from.offset;
                c->own[c->nown].size = PAIR[k].size;
                c->own[c->nown++].loads = from.loads;
            }
        }
    }
}

static int ends_operand(const Tok *t)                        // can a binary operator follow this token?
{
    return t->kind == T_NUMBER || t->kind == T_STRING || (t->kind == T_WORD && !one_of(t->s, "|return|case|else|do|sizeof|goto|")) || is(t, ")") || is(t, "]") || is(t, "++") || is(t, "--");
}

// Is there a cast at i? Gives its closing bracket and the number of stars.
static int is_cast(const Ctx *c, int i, int *close, int *stars)
{
    const Tok *t = c->t;
    if (!is(&t[i], "(") || !is_type_word(c->f, &t[i + 1]) || (i && t[i - 1].kind == T_WORD && !one_of(t[i - 1].s, "|return|case|else|do|"))) {
        return 0;
    }
    *stars = 0;
    for (i++; i < c->n && !is(&t[i], ")"); i++) {
        if (is(&t[i], "*")) {
            ++*stars;
        } else if (t[i].kind != T_WORD) {
            return 0;
        }
    }
    *close = i;
    return 1;
}

// The end of the unary expression that starts at i.
static int operand_end(const Ctx *c, int i, int end)
{
    const Tok *t = c->t;
    int close, stars;
    while (i < end && (is(&t[i], "*") || is(&t[i], "&") || is(&t[i], "-") || is(&t[i], "~") || is(&t[i], "!") || is(&t[i], "++") || is(&t[i], "--") || is_cast(c, i, &close, &stars))) {
        i = is(&t[i], "(") ? close + 1 : i + 1;
    }
    i = is(&t[i], "(") ? closing(t, i, end) + 1 : i + 1;
    while (i < end) {
        if (is(&t[i], "[") || is(&t[i], "(")) {
            i = closing(t, i, end) + 1;
        } else if (is(&t[i], "->") || is(&t[i], ".")) {
            i += 2;
        } else if (is(&t[i], "++") || is(&t[i], "--")) {
            i++;
        } else {
            break;
        }
    }
    return i < end ? i : end;
}

static const File *checking;                                 // the file whose own types go before the others
static const char *checking_unit;                            // and the source file that has them in the debug info

static Type *type_called(const char *name)
{
    int own = 0;
    for (int i = 0; checking && i < checking->ntype; i++) {
        own |= checking->type[i].name && !strcmp(checking->type[i].name, name);
    }
    for (int i = 0; own && i < debug.ntypedef + debug.ntag; i++) {
        Type *t = i < debug.ntypedef ? debug.typedefs[i] : debug.tag[i - debug.ntypedef];
        if (!strcmp(t->name, name) && !strcmp(t->file, checking_unit)) {
            return t;
        }
    }
    for (int i = 0; i < debug.ntypedef; i++) {
        if (!strcmp(debug.typedefs[i]->name, name)) {
            return debug.typedefs[i];
        }
    }
    for (int i = 0; i < debug.ntag; i++) {
        if (!strcmp(debug.tag[i]->name, name)) {
            return debug.tag[i];
        }
    }
    return NULL;
}

static Type *pointer_type(Type *to)
{
    Type *p = new_type(K_POINTER);
    p->to = to;
    return p;
}

// The type of a simple expression, or NULL when it isn't simple enough.
static Type *expression_type(const Ctx *c, int a, int b)
{
    const Tok *t = c->t;
    int close, stars;
    if (a >= b) {
        return NULL;
    }
    if (is_cast(c, a, &close, &stars)) {
        Type *y = operand_end(c, close + 1, b) == b ? type_called(t[close - stars - 1].s) : NULL;
        for (; y && stars > 0; stars--) {
            y = pointer_type(y);
        }
        return y;
    }
    if (is(&t[a], "&")) {
        Type *y = operand_end(c, a + 1, b) == b ? expression_type(c, a + 1, b) : NULL;
        return y ? pointer_type(y) : NULL;
    }
    if (is(&t[a], "*")) {
        Type *y = operand_end(c, a + 1, b) == b ? real_type(&debug, expression_type(c, a + 1, b)) : NULL;
        return y && (y->kind == K_POINTER || y->kind == K_ARRAY) ? y->to : NULL;
    }
    Type *y = NULL;
    int i = a + 1;
    if (is(&t[a], "(")) {
        close = closing(t, a, b);
        y = expression_type(c, a + 1, close);
        i = close + 1;
    } else if (t[a].kind == T_WORD) {
        const Local *l = recorded_local(c->debug, t[a].s);
        const Decl *d = local_at(c, t[a].s, a);
        if (l) {
            y = l->type;
        } else if (d) {                                      // "AI *": a pointer to a type we know
            char name[200];
            const char *gap = strrchr(d->type, ' ');
            if (gap && !strcmp(gap, " *")) {
                const char *from = strncmp(d->type, "struct ", 7) ? d->type : d->type + 7;
                snprintf(name, sizeof name, "%.*s", (int) (gap - from), from);
                y = type_called(name);
                y = y ? pointer_type(y) : NULL;
            }
        } else if (is(&t[a + 1], "(")) {
            for (int k = 0; k < debug.nfunc && !y; k++) {
                y = !strcmp(debug.func[k].name, t[a].s) ? debug.func[k].result : NULL;
            }
            i = closing(t, a + 1, b) + 1;
        } else {
            for (int k = 0; k < debug.nvar; k++) {
                if (!strcmp(debug.var[k].name, t[a].s) && (!y || !strcmp(debug.var[k].file, c->unit))) {
                    y = debug.var[k].type;
                }
            }
        }
    }
    while (y && i < b) {
        Type *r = real_type(&debug, y);
        y = NULL;
        if (!r) {
            break;
        }
        if (is(&t[i], "[") && (r->kind == K_POINTER || r->kind == K_ARRAY)) {
            y = r->to;
            i = closing(t, i, b) + 1;
        } else if (is(&t[i], "->") || is(&t[i], ".")) {
            Type *o = is(&t[i], ".") ? r : r->kind == K_POINTER || r->kind == K_ARRAY ? real_type(&debug, r->to) : NULL;
            for (int k = 0; o && k < o->nmember; k++) {
                if (!strcmp(o->member[k].name, t[i + 1].s)) {
                    y = o->member[k].type;
                }
            }
            i += 2;
        }
    }
    return y;
}

static int is_cast(const Ctx *c, int i, int *close, int *stars);

// The offset of [a, b) from the last pointer it goes through, and how many pointers it loads on the way (below 0 when
// an index hides that). `value`: [a, b) is itself the pointer.
static int place(const Ctx *c, int a, int b, int value, int *offset, int *loads)
{
    const Tok *t = c->t;
    int close, stars, last = -1;
    while (a < b && is(&t[a], "(") && closing(t, a, b) == b - 1 && !is_cast(c, a, &close, &stars)) {
        a++;
        b--;
    }
    Type *y = real_type(&debug, expression_type(c, a, b));
    if (!y) {
        return 0;
    }
    if (value) {
        if (is(&t[a], "&")) {
            return place(c, a + 1, b, 0, offset, loads);
        }
        if (y->kind != K_ARRAY) {
            int inner;
            int ok = place(c, a, b, 0, &inner, loads);
            *offset = 0;
            ++*loads;
            return ok;
        }
    }
    if (is(&t[a], "*")) {
        return place(c, a + 1, b, 1, offset, loads);
    }
    for (int i = is(&t[a], "(") ? closing(t, a, b) + 1 : a + 1; i < b;) {
        if (!is(&t[i], "[") && !is(&t[i], "->") && !is(&t[i], ".")) {
            return 0;
        }
        last = i;
        i = is(&t[i], "[") ? closing(t, i, b) + 1 : i + 2;
    }
    *offset = *loads = 0;
    if (last < 0) {
        return t[a].kind == T_WORD;
    }
    Type *x = real_type(&debug, expression_type(c, a, last));
    int through = !is(&t[last], ".") && x && x->kind == K_POINTER;
    if (!x || !place(c, a, last, !is(&t[last], "."), offset, loads)) {
        return 0;
    }
    if (is(&t[last], "[")) {
        long long v;
        if (constant(t, last + 1, b - 1, &v)) {
            *offset += (int) v * type_size(&debug, y);
        } else {
            *loads = -1000;
        }
        return 1;
    }
    Type *in = through ? real_type(&debug, x->to) : x;
    for (int k = 0; in && k < in->nmember; k++) {
        if (!strcmp(in->member[k].name, t[last + 1].s)) {
            *offset += in->member[k].bit / 8;
            return 1;
        }
    }
    return 0;
}

// Does the original's code set this same operand to itself? Each place there speaks for one statement.
static int original_sets_itself(Ctx *c, int a, int b, int *loads)
{
    int offset = 0, size = type_size(&debug, expression_type(c, a, b));
    *loads = -1;
    if (!place(c, a, b, 0, &offset, loads) || !*loads) {
        return 0;
    }
    for (int i = 0; i < c->nown; i++) {
        if (c->own[i].offset == offset && c->own[i].size == size && (*loads < 0 || c->own[i].loads == *loads)) {
            c->own[i].size = 0;
            return 1;
        }
    }
    return 0;
}

// ---------------------------------------------------------------- R4: offset casts

static const char *behind_typedefs(const File *f, const char *type)
{
    const char *text = intern(type, strlen(type));
    for (int k = 0; k < 20; k++) {
        const TypeDef *d = find_type(f, text, 0);
        if (!d || !d->nfield) {
            break;
        }
        text = d->field[0].type;
    }
    return text;
}

// The plain C type of the words [i, end): "char", "unsigned int", ... or "" when there is more than a type.
static const char *plain_type(const Ctx *c, const Tok *t, int i, int end)
{
    Spec s;
    if (read_spec(c->f, t, i, end, &s) < end) {
        return "";
    }
    return behind_typedefs(c->f, s.text);
}

typedef struct {
    long long offset;
    int a, b, cast;                                          // the expression under the cast; the cast's token, or -1
} Offset;

// Does [a, b) add a constant to a pointer that was cast to bytes or to an integer?
static int byte_offset(const Ctx *c, int a, int b, Offset *o)
{
    const Tok *t = c->t;
    int close, stars, found = 0, constants = 0;
    if (a >= b) {
        return 0;
    }
    if (is(&t[a], "(") && closing(t, a, b) == b - 1 && !is_cast(c, a, &close, &stars)) {
        return byte_offset(c, a + 1, b - 1, o);
    }
    if (is(&t[a], "&") && is(&t[b - 1], "]")) {              // &((char *) p)[N]
        int open = a + 1;
        for (int i = a + 1; i < b; i = is(&t[i], "(") || is(&t[i], "[") ? closing(t, i, b) + 1 : i + 1) {
            open = is(&t[i], "[") ? i : open;
        }
        long long v;
        if (open > a + 1 && constant(t, open + 1, b - 1, &v)) {
            int x = a + 1, y = open;
            while (is(&t[x], "(") && closing(t, x, y) == y - 1 && !is_cast(c, x, &close, &stars)) {
                x++;
                y--;
            }
            if (is_cast(c, x, &close, &stars) && stars == 1 && one_of(plain_type(c, t, x + 1, close - 1), "|char|unsigned char|signed char|void|") && operand_end(c, close + 1, y) == y) {
                *o = (Offset) {v, close + 1, y, x};
                return 1;
            }
        }
        return 0;
    }
    o->offset = 0;
    for (int i = a, sign = 1; i < b;) {                      // the terms of a sum
        int end = i, x = i, y;
        long long v;
        while (end < b && !(end > i && (is(&t[end], "+") || is(&t[end], "-")) && ends_operand(&t[end - 1]))) {
            end = is(&t[end], "(") || is(&t[end], "[") ? closing(t, end, b) + 1 : end + 1;
        }
        y = end < b ? end : b;
        while (is(&t[x], "(") && closing(t, x, y) == y - 1 && !is_cast(c, x, &close, &stars)) {
            x++;
            y--;
        }
        if (constant(t, x, y, &v)) {
            o->offset += sign * v;
            constants++;
        } else if (is_cast(c, x, &close, &stars) && operand_end(c, close + 1, y) == y) {
            const char *plain = stars < 2 ? plain_type(c, t, x + 1, close - stars) : "";
            if (stars ? one_of(plain, "|char|unsigned char|signed char|void|") : one_of(plain, "|int|unsigned int|long|unsigned long|long long|unsigned long long|")) {
                found = 1;
                o->a = close + 1;
                o->b = y;
                o->cast = x;
            }
        } else if (y == x + 1 && t[x].kind == T_WORD && c->debug && !recorded_local(c->debug, t[x].s)) {
            const Decl *d = local_at(c, t[x].s, x);          // a byte pointer that the original doesn't have
            if (d && !d->is_static && one_of(d->type, "|char *|unsigned char *|signed char *|void *|u_char *|RwUInt8 *|RwInt8 *|RwChar *|")) {
                found = 1;
                o->a = x;
                o->b = y;
                o->cast = -1;
            }
        }
        if (end < b) {
            sign = is(&t[end], "-") ? -1 : 1;
            end++;
        }
        i = end;
    }
    return found && constants && o->offset;
}

enum { OWN_UNKNOWN, OWN_MEMBER, OWN_BEYOND, OWN_UNTYPED };

// What does the offset lead to? A member of a known struct, something after it, or data without a recorded type.
static int owner(const Ctx *c, const Offset *o, char *what, size_t n)
{
    Type *y = o->cast < 0 ? NULL : real_type(&debug, expression_type(c, o->a, o->b));
    const Tok *t = c->t;
    what[0] = 0;
    if (!y || (is(&t[o->a], "&") && (is(&t[o->b - 2], "->") || is(&t[o->b - 2], ".")))) {                        // from one member to another
        return OWN_UNKNOWN;
    }
    if (y->kind == K_BASE || y->kind == K_ENUM) {
        return OWN_UNTYPED;
    }
    Type *to = y->kind == K_POINTER || y->kind == K_ARRAY ? real_type(&debug, y->to) : NULL;
    if (!to || to->kind == K_VOID || (to->kind == K_BASE && to->size == 1)) {
        return OWN_UNTYPED;
    }
    if (to->kind != K_STRUCT && to->kind != K_UNION) {
        return OWN_UNKNOWN;
    }
    if (o->offset < 0 || o->offset >= to->size) {
        return OWN_BEYOND;
    }
    const char *name = type_name(y->to);
    member_path(&debug, what, n, name ? name : "", y->to, (int) o->offset, 0, 0);
    return OWN_MEMBER;
}

static const char *source_text(const Tok *t, int a, int b)
{
    char s[200] = "";
    for (int i = a; i < b && strlen(s) < 90; i++) {
        size_t len = strlen(s);
        int tight = i == a || strchr("([.!~&", t[i - 1].s[0]) || !strcmp(t[i - 1].s, "->") || strchr(")].,;", t[i].s[0]) || !strcmp(t[i].s, "->") || is(&t[i], "[") || (is(&t[i], "(") && t[i - 1].kind == T_WORD);
        snprintf(s + len, sizeof s - len, "%s%s", tight ? "" : " ", t[i].s);
    }
    return keepf("%s", s);
}

typedef struct Accepted Accepted;
static Accepted *accepted_place(const char *function, const char *form, const char *text);
static void use_accepted(Accepted *a);

// The only name in t[a..b), or NULL when there are several
static const char *only_name(const Tok *t, int a, int b)
{
    const char *name = NULL;
    for (int i = a; i < b; i++) {
        if (t[i].kind == T_WORD) {
            if (name) {
                return NULL;
            }
            name = t[i].s;
        }
    }
    return name;
}

// A macro that indexes the bytes of a colour, ((u8 *) &colour)[1]? It is allowed for GAME_COLOUR: the member gives other instructions.
// For a colour that the records have as a plain u32 it is allowed variable by variable: config/accepted.csv.
static int is_colour_byte(const Ctx *c, int at, const Offset *o)
{
#ifdef GAME_COLOUR
    const Tok *t = c->t;
    if (!t[at].macro || o->cast < 0 || o->offset < 1 || o->offset > 3 || !is(&t[o->cast + 1], "u8") || !is(&t[o->cast + 2], "*")) {
        return 0;
    }
    Type *y = expression_type(c, o->a, o->b);
    y = y && real_type(&debug, y)->kind == K_POINTER ? real_type(&debug, y)->to : NULL;
    const char *name = y ? type_name(y) : NULL, *of = name && !strcmp(name, "u32") ? only_name(t, o->a, o->b) : NULL;
    Accepted *a = of ? accepted_place(c->fn->name, "colour", of) : NULL;
    if (a) {
        use_accepted(a);
        return 1;
    }
    return name && !strcmp(name, GAME_COLOUR);
#else
    (void) c, (void) at, (void) o;
    return 0;
#endif
}

static void report_offset(Ctx *c, int at, int end, const Offset *o, int reached)
{
    char what[300];
    int own = owner(c, o, what, sizeof what), match;
    const Tok *t = c->t;
    if (o->cast >= 0) {
        if (c->handled[o->cast]) {
            return;
        }
        c->handled[o->cast] = 1;
        if (!strchr(source_text(t, o->cast, o->a), '*') && (o->offset >= 0x10000 || o->offset < 0) && own != OWN_MEMBER) {
            return;                                          // (int) p + 0x20000000: an address in another memory segment
        }
    }
    const char *text = source_text(t, at, end);
    if (own == OWN_MEMBER) {
        report(c->f, t[at].line, c->fn->name, "R4", 1, "%s: a fixed offset for %s", text, what);
    } else if (own == OWN_UNKNOWN) {
        if (is_colour_byte(c, at, o)) {
            return;
        }
        match = reached && o->offset > 0;
        report(c->f, t[at].line, c->fn->name, "R4", match, "%s: a fixed offset; %s", text, match ? "use the member" : "is this a member?");
    } else if (own == OWN_BEYOND && reached) {
        report(c->f, t[at].line, c->fn->name, "R4", 0, "%s: a fixed offset past the end of the struct: is this data that follows it?", text);
    } else if (own == OWN_UNTYPED && reached) {
        report(c->f, t[at].line, c->fn->name, "R4", 0, "%s: a fixed offset into data the debug info gives no struct for: fine for a file or packet", text);
    }
}

static int is_unary_star(const Tok *t, int i)
{
    return is(&t[i], "*") && !(i > 0 && ends_operand(&t[i - 1])) ;
}

static int after_cast_or_operator(const Ctx *c, int i)       // is the star at i a dereference?
{
    const Tok *t = c->t;
    if (!is(&t[i], "*")) {
        return 0;
    }
    if (is_unary_star(t, i)) {
        return 1;
    }
    if (is(&t[i - 1], ")")) {                                // `(int) *p` is one, `(a) * b` isn't
        int level = 0, k = i - 1, close, stars;
        for (; k >= 0; k--) {
            level += is(&t[k], ")") - is(&t[k], "(");
            if (!level) {
                break;
            }
        }
        return k >= 0 && is_cast(c, k, &close, &stars) && close == i - 1;
    }
    return 0;
}

static void check_offsets(Ctx *c)
{
    const Tok *t = c->t;
    int close, stars;
    Offset o;
    for (int i = 0; i < c->n; i++) {                         // (T *) (... + N), dereferenced or not
        if (is_cast(c, i, &close, &stars) && stars) {
            int end = operand_end(c, close + 1, c->n), l = i - 1, r = end;
            if (byte_offset(c, close + 1, end, &o)) {
                while (l >= 0 && r < c->n && is(&t[l], "(") && is(&t[r], ")")) {
                    l--;
                    r++;
                }
                report_offset(c, i, end, &o, (l >= 0 && after_cast_or_operator(c, l)) || is(&t[r], "->") || is(&t[r], "["));
            }
        }
    }
    for (int i = 0; i < c->n; i++) {                         // *((char *) p + N), ((char *) p)[N], and what is left
        if (after_cast_or_operator(c, i) && is(&t[i + 1], "(")) {
            int end = closing(t, i + 1, c->n) + 1;
            if (end < c->n && byte_offset(c, i + 1, end, &o)) {
                report_offset(c, i, end, &o, 1);
            }
        }
        if (is_cast(c, i, &close, &stars) && !c->handled[i]) {
            int end = operand_end(c, close + 1, c->n), stop = end, l = i;
            const char *plain = stars < 2 ? plain_type(c, t, i + 1, close - stars) : "";
            char what[300];
            long long v;
            if (stars == 1 && one_of(plain, "|short|unsigned short|int|unsigned int|float|long|unsigned long|")) {
                // ((int *) p)[N] and *((int *) p + N): the same trick with a wider step
                int size = strstr(plain, "short") ? 2 : strstr(plain, "long") ? 8 : 4, plus = is(&t[end], "+") && t[end + 1].kind == T_NUMBER;
                int open = end + (is(&t[end], ")") && is(&t[end + 1], "["));
                if (plus ? constant(t, end + 1, end + 2, &v) : open > end && constant(t, open + 1, closing(t, open, c->n), &v)) {
                    o = (Offset) {v * size, close + 1, end, i};
                    if (v && owner(c, &o, what, sizeof what) == OWN_MEMBER) {
                        report(c->f, t[i].line, c->fn->name, "R4", 0, "%s: a fixed offset for %s", source_text(t, i, plus ? end + 2 : closing(t, open, c->n) + 1), what);
                    }
                }
                continue;
            }
            if (!stars || !one_of(plain, "|char|unsigned char|signed char|")) {
                continue;
            }
            while (l > 0 && is(&t[l - 1], "(") && is(&t[stop], ")")) {
                l--;
                stop++;
            }
            if (is(&t[stop], "[") && l < i && constant(t, stop + 1, closing(t, stop, c->n), &v)) {
                o = (Offset) {v, close + 1, end, i};
                if (v) {
                    report_offset(c, l, closing(t, stop, c->n) + 1, &o, 1);
                }
            } else if (is(&t[end], "+")) {
                int far = end + 1;
                while (far < c->n && (t[far].kind == T_NUMBER || is(&t[far], "*") || is(&t[far], "+"))) {
                    far++;
                }
                o = (Offset) {0, close + 1, end, i};
                if (constant(t, end + 1, far, &o.offset) && o.offset && owner(c, &o, what, sizeof what) == OWN_MEMBER) {
                    c->handled[i] = 1;
                    report(c->f, t[i].line, c->fn->name, "R4", 0, "%s: a fixed offset for %s", source_text(t, i, far), what);
                }
            }
        }
    }
}

// ---------------------------------------------------------------- R17: statements and expressions

static int boundary(const Tok *t)                            // ends the left operand of a + or *
{
    return t->kind == T_PUNCT && one_of(t->s, "|(|[|{|,|;|=|:|?|<|>|<=|>=|==|!=|&&|+=|-=|*=|/=|&=|^=|%=|!|&|");
}

// Is the constant part of a series (i * 3 + 0, i * 3 + 1, ...)? Then a person wrote it.
static int in_series(const Ctx *c, int op)
{
    const Tok *t = c->t;
    int a = op, level = 0, numbers = 1;
    while (a > 0) {
        const Tok *p = &t[a - 1];
        if (is(p, ")") || is(p, "]")) {
            level++;
        } else if ((is(p, "(") || is(p, "[")) && level) {
            level--;
        } else if (!level && (boundary(p) || is(p, "||") || is(p, "|") || is(p, "return") || is(p, "case"))) {
            break;
        }
        numbers &= p->kind == T_NUMBER || p->macro;
        a--;
    }
    if (is(&t[op], "*") && numbers) {                        // 60 * 1: one second
        return 1;
    }
    int n = op - a;
    for (int i = 0; i + n + 1 < c->n; i++) {
        int k = 0;
        while (k <= n && t[i + k].s == t[a + k].s) {
            k++;
        }
        if (k > n && i != a && t[i + k].kind == T_NUMBER && t[i + k].s != t[op + 1].s) {
            return 1;
        }
    }
    return 0;
}

static int is_zero(const Ctx *c, int a, int b)
{
    long long v;
    return constant(c->t, a, b, &v) && !v;
}

// Does the statement in tokens [a, b) call, assign or count nothing?
static int has_no_effect(const Ctx *c, int a, int b, int *all_macro)
{
    const Tok *t = c->t;
    int does = 0;
    *all_macro = 1;
    for (int i = a; i < b; i++) {
        does |= t[i].kind == T_PUNCT && one_of(t[i].s, "|=|+=|-=|*=|/=|%=|&=|<<=|>>=|^=|++|--|");
        does |= !strcmp(t[i].s, "|=") || (is(&t[i], "(") && i > a && (t[i - 1].kind == T_WORD || is(&t[i - 1], ")") || is(&t[i - 1], "]")) && !one_of(t[i - 1].s, "|sizeof|"));
        *all_macro &= t[i].macro;
    }
    return !does;
}

static void check_expression(Ctx *c, int a, int b, int is_statement)
{
    const Tok *t = c->t;
    int close, stars;
    for (int i = a; i < b; i++) {
        long long v;
        if (t[i + 1].kind == T_NUMBER && !t[i + 1].macro && !t[i].macro && i > a && ends_operand(&t[i - 1]) && constant(t, i + 1, i + 2, &v)) {
            int zero = is(&t[i], "+") && v == 0 && !one_of(t[i + 2].s, "|*|/|%|"), one = is(&t[i], "*") && v == 1;
            if ((zero || one) && !in_series(c, i)) {
                report(c->f, t[i].line, c->fn->name, "R17", 1, "`%s %s` does nothing", t[i].s, t[i + 1].s);
            }
        }
        if (is(&t[i], "!") && is(&t[i + 1], "!")) {
            report(c->f, t[i].line, c->fn->name, "R17", 0, "`!!`: is this how the original says it?");
        }
        if (is_cast(c, i, &close, &stars) && t[close + 1].kind == T_WORD && operand_end(c, close + 1, b) == close + 2) {
            const Decl *d = local_at(c, t[close + 1].s, close + 1);
            for (int k = 0; !d && k < c->fn->nparam; k++) {
                d = c->fn->param[k].name == t[close + 1].s ? &c->fn->param[k] : NULL;
            }
            Spec s;
            Decl cast;
            read_declarator(t, read_spec(c->f, t, i + 1, close, &s), close, &s, &cast);
            if (d && cast.type == d->type && !s.is_volatile) {
                report(c->f, t[i].line, c->fn->name, "R19", 0, "a cast to the type `%s` already has", d->name);
            }
        }
        if (is_cast(c, i, &close, &stars) && stars) {        // a volatile cast
            Spec s;
            read_spec(c->f, t, i + 1, close, &s);
            int end = operand_end(c, close + 1, b), x = close + 1;
            while (is(&t[x], "(")) {
                x++;
            }
            if (s.is_volatile && is(&t[x], "&") && t[x + 1].kind == T_WORD) {
                int own = (local_at(c, t[x + 1].s, x) != NULL || is_param(c, t[x + 1].s)) && !is(&t[x + 2], "->");
                int noted = !own && comment_says(c->f, t[i].line - 1, t[i].line, SAYS_VOLATILE);
                report(c->f, t[i].line, c->fn->name, "R17", !noted, "%s: volatile forced on ordinary data%s", source_text(t, i, end), noted ? "; is its note right?" : "");
            }
        }
    }
    for (int eq = a + 1; eq < b; eq++) {                     // self-assignment, wherever it stands
        if (!is(&t[eq], "=") || t[eq].macro) {
            continue;
        }
        int from = eq, n, same = 1;
        while (from > a && !boundary(&t[from - 1]) && !(is(&t[from - 1], "||"))) {
            from--;
            if (is(&t[from], ")") || is(&t[from], "]")) {
                int level = 0;
                do {
                    level += is(&t[from], ")") || is(&t[from], "]");
                    level -= is(&t[from], "(") || is(&t[from], "[");
                } while (level && from-- > a);
                from = from < a ? a : from;
            }
        }
        n = eq - from;
        for (int k = 0; k < n && same; k++) {
            same = eq + 1 + k < b && t[from + k].s == t[eq + 1 + k].s && !is(&t[from + k], "++") && !is(&t[from + k], "--");
        }
        const Tok *after = &t[eq + 1 + n < b ? eq + 1 + n : b];
        if (n && same && (eq + 1 + n >= b || is(after, ")") || is(after, ","))) {
            int loads, own = original_sets_itself(c, from, eq, &loads);
            report(c->f, t[from].line, c->fn->name, "R17", !own, "`%s` assigns a value to itself%s", source_text(t, from, eq + 1 + n),
                   own ? ": the original's code does it too, perhaps through a macro"
                   : !is_statement || from > a || eq + 1 + n < b ? ": look for an assignment used as a value, `if ((x = f()) == -1)` or `y = x = f()`"
                   : !loads ? ", which leaves no code: nothing in the original asks for it" : ", and the original's code doesn't");
        }
    }
    if (!is_statement || a >= b) {
        return;
    }
    int all_macro;
    if (has_no_effect(c, a, b, &all_macro) && !all_macro) {
        report(c->f, t[a].line, c->fn->name, "R17", 0, "`%s;` has no effect", source_text(t, a, b));
    }
}

// The places where the older release alone shows a test, or code that can't be reached.
typedef struct {
    const char *function, *what, *condition, *weaker;        // what: if, else or return
    int line, used;                                          // the line in the older release
} Older;

// The compiler of this release leaves out nothing. Taking an empty if, an empty else or a statement that can't be reached out of a
// matching function has changed its instructions each time that it was tried.
static int keeps_all;

static Older *older;
static int nolder;

static void load_older(const char *path)
{
    char *text = read_file(path, NULL), *field[5];
    older = NULL;
    nolder = 0;
    if (text && csv_next(&text, field, 5)) {
        for (int got; (got = csv_next(&text, field, 5)) > 0;) {
            if (got != 5) {
                die("%s: the entry \"%.40s\" has %d fields, not 5", path, field[0], got);
            }
            GROW(older, nolder);
            older[nolder++] = (Older) {field[0], field[1], field[2], field[4], atoi(field[3]), 0};
        }
    }
}

static int same_words(const Tok *t, int n, const char *text) // the same condition, whatever the spaces
{
    for (int i = 0; i < n; i++) {
        size_t len = strlen(t[i].s);
        text += strspn(text, " ");
        if (strncmp(text, t[i].s, len)) {
            return 0;
        }
        text += len;
    }
    return !text[strspn(text, " ")];
}

static int names_line(const char *note, int line)            // does the comment name the older release and the line?
{
    const char *want = keepf(GAME_OLDER ", line %d", line), *p = note ? strstr(note, want) : NULL;
    return p && !isdigit((unsigned char) p[strlen(want)]);
}

// The entry for this place. With several of the same words the comment says which, and *named is set when it does.
static Older *find_older(const char *function, const char *what, const Tok *cond, int ncond, const char *note, int *named)
{
    Older *any = NULL;
    *named = 0;
    for (int i = 0; i < nolder; i++) {
        Older *o = &older[i];
        if (!o->used && !strcmp(o->function, function) && !strcmp(o->what, what) && same_words(cond, ncond, o->condition)) {
            if (names_line(note, o->line)) {
                *named = 1;
                return o;
            }
            any = any ? any : o;
        }
    }
    return any;
}

// ---------------------------------------------------------------- accepted places
//
// Forms that a rule forbids, and that are allowed at one place each, because the original's code shows that something stood there:
// config/accepted.csv [function, form, text, evidence]. AGENTS.md says when. An entry is no excuse by itself. The function must match with the
// form, and its instructions must be others when the form is taken out of it: both are compiled each time (judge_accepted). An entry that nothing needs is
// reported, so that it can't let something else through later. The forms, and what their text is:
//
//   unread   a local that is set and never read, and that the records don't have: its name
//   if       an if with nothing under it, whose test leaves no instruction of its own: the condition
//   return   the code behind a return: nothing
//   macro    a macro that gives an empty loop, LOST_MACRO of include/library.h: how often the function has it
//   colour   the byte macros on a colour that the records have as a u32: the variable. For this one nothing is compiled: it isn't about a statement

struct Accepted {
    const char *function, *form, *text;
    int used;
};

static Accepted *accepted;
static int naccepted;

static void load_accepted(const char *path)
{
    char *text = read_file(path, NULL), *field[4];
    accepted = NULL;
    naccepted = 0;
    if (text && csv_next(&text, field, 4)) {
        for (int got; (got = csv_next(&text, field, 4)) > 0;) {
            int found = 0;
            for (int i = 0; got == 4 && i < nrecorded; i++) {
                found += !strcmp(recorded[i].name, field[0]);
            }
            if (got != 4 || found != 1 || !one_of(field[1], "|unread|if|return|macro|colour|") || !*field[3]) {
                die("%s: the entry \"%.40s\" needs four fields: a function that the game has once, a form that tools/rules.c knows, its text and the evidence", path, field[0]);
            }
            GROW(accepted, naccepted);
            accepted[naccepted++] = (Accepted) {field[0], field[1], field[2], 0};
        }
    }
}

static Accepted *accepted_place(const char *function, const char *form, const char *text)      // text: NULL for any
{
    for (int i = 0; i < naccepted; i++) {
        if (!strcmp(accepted[i].function, function) && !strcmp(accepted[i].form, form) && (!text || !strcmp(accepted[i].text, text))) {
            return &accepted[i];
        }
    }
    return NULL;
}

static void use_accepted(Accepted *a)
{
    a->used = 1;
}

static int to_semicolon(const Ctx *c, int i, int end)
{
    while (i < end && !is(&c->t[i], ";") && !is(&c->t[i], "}")) {
        i = is(&c->t[i], "(") || is(&c->t[i], "[") || is(&c->t[i], "{") ? closing(c->t, i, end) + 1 : i + 1;
    }
    return i < end ? i : end;
}

static int is_declaration(const Ctx *c, int i)
{
    const Tok *t = &c->t[i];
    if (t->kind != T_WORD || one_of(t->s, "|return|goto|case|default|break|continue|if|else|for|while|do|switch|sizeof|asm|__asm|__asm__|_asm|")) {
        return 0;
    }
    if (one_of(t->s, STORAGE) || one_of(t->s, QUALIFIER) || one_of(t->s, BUILTIN) || one_of(t->s, "|struct|union|enum|")) {
        return 1;
    }
    if (local_at(c, t->s, i) || is_param(c, t->s)) {
        return 0;
    }
    if (t[1].kind == T_WORD) {
        return 1;
    }
    return find_type(c->f, t->s, 0) && (is(&t[1], "*") || (is(&t[1], "(") && is(&t[2], "*")));
}

static int read_locals(Ctx *c, int i, int end)
{
    Spec s;
    const Tok *t = c->t;
    i = read_spec(c->f, t, i, end, &s);
    while (i < end && !is(&t[i], ";")) {
        Decl d;
        int at = i;
        i = read_declarator(t, i, end, &s, &d);
        if (d.name && s.is_extern) {
            report(c->f, d.line, c->fn->name, d.is_function ? "R25" : "R2", !d.is_function, "local extern of %s: declare it in a header", d.name);
            if (d.is_function) {
                GROW(c->proto, c->nproto);
                c->proto[c->nproto++] = d;
            }
        } else if (d.name && d.is_function) {
            report(c->f, d.line, c->fn->name, "R25", 0, "local prototype of %s: declare it in a header", d.name);
            GROW(c->proto, c->nproto);
            c->proto[c->nproto++] = d;
        } else if (d.name && !s.is_typedef) {
            d.scope_end = end;
            GROW(c->local, c->nlocal);
            c->local[c->nlocal++] = d;
            if (d.has_value) {
                check_expression(c, d.value, d.value_end, 0);
            }
        }
        if (i == at || (i < end && !is(&t[i], ",") && !is(&t[i], ";"))) {
            return to_semicolon(c, i, end) + 1;
        }
        i += is(&t[i], ",");
    }
    return i + 1;
}

enum { IN_BLOCK, IN_LOOP, IN_IF, AFTER_LABEL };

static int read_statement(Ctx *c, int i, int end, int where);

// An if or else with nothing in it. Whether the original has it is settled later, for all files together.
typedef struct {
    const char *from, *to, *text;                            // put text in the place of [from, to)
} Edit;

enum { EDITS = 16 };
enum { E_ALONE, E_BOTH, E_CODE };                            // what the else has: there is none, it is empty too, it has code

typedef struct {
    const File *f;
    const char *unit;                                        // the source file that is compiled for it
    const Function *fn;
    const DebugFunc *debug;
    int kind, is_else_if, shares_line;
    int first, last;                                         // the lines of its condition
    int line, else_line;                                     // where the empty blocks begin
    const char *noted, *else_noted;                          // their comment that nothing is under it, or NULL
    const Tok *cond;
    int ncond;
    const char *jump;                                        // break, continue or return, when one there would go to what follows
    Edit edit[2][EDITS];                                     // two other ways to write it, to see whether the code changes: without
    int nedit[2];                                            // what may be superfluous, and with that jump
    const char *accepted;                                    // an accepted place, and what it is; then edit[0] takes it out
} Empty;

static Empty *empty;
static int nempty;

// Remember an accepted place, to compile the function without it later. what: what it is, for the finding.
static void add_accepted(const Ctx *c, int line, const char *what, const Edit *without, int n)
{
    Empty e = {.f = c->f, .unit = c->unit, .fn = c->fn, .debug = c->debug, .line = line, .accepted = what};
    if (n > EDITS) {
        die("%s: %s: more than %d statements", c->fn->name, what, EDITS);
    }
    memcpy(e.edit[0], without, (size_t) n * sizeof *without);
    e.nedit[0] = n;
    GROW(empty, nempty);
    empty[nempty++] = e;
}

static int read_block(Ctx *c, int i, int end)                // i: the {
{
    const Tok *t = c->t;
    int close = closing(t, i, end), left = 0;                // left: the statement before goes elsewhere
    for (i++; i < close;) {
        int before = i;
        Accepted *yes = left && !keeps_all ? accepted_place(c->fn->name, "return", NULL) : NULL;
        if (yes && !yes->used && t[i].at && t[close].at) {
            use_accepted(yes);
            if (!comment_says(c->f, t[i - 1].line, t[i].line, SAYS_UNREACHED)) {
                report(c->f, t[i].line, c->fn->name, "R17", 1, "code that can't be reached: config/accepted.csv has it, but it needs a comment behind the return that says so");
            }
            Edit without = {t[i].at, t[close].at, ""};
            add_accepted(c, t[i].line, "code that can't be reached", &without, 1);
        } else if (left && !is(&t[i], "case") && !is(&t[i], "default") && !is(&t[i + 1], ":") && !t[i].macro && !keeps_all) {
            int named, next = i;
            while (next < close && !t[next].at) {            // a macro stands there
                next++;
            }
            const char *note = i && t[i - 1].at && t[next].at > t[i - 1].at ? keepf("%.*s", (int) (t[next].at - t[i - 1].at), t[i - 1].at) : NULL;
            Older *o = find_older(c->fn->name, "return", NULL, 0, note, &named);
            if (o && !named) {
                o->used = 1;
                report(c->f, t[i].line, c->fn->name, "R17", 1, "code that can't be reached: only " GAME_OLDER " shows it, so it needs the comment `// can't be reached; " GAME_OLDER ", line %d` in front", o->line);
            } else if (o) {
                o->used = 1;
                report(c->f, t[i].line, c->fn->name, "R17", 0, "code that can't be reached: only " GAME_OLDER " shows it, from its line %d%s%s", o->line, *o->weaker ? "; weaker: " : "", o->weaker);
            } else {
                report(c->f, t[i].line, c->fn->name, "R17", 1, "code that can't be reached: nothing in the original shows it");
            }
        }
        left = one_of(t[i].s, "|return|break|continue|goto|");
        i = is_declaration(c, i) ? read_locals(c, i, close) : read_statement(c, i, close, IN_BLOCK);
        i += i == before;
    }
    return close + 1;
}

static const char NOTHING_UNDER[] = "nothing under this test in the release";

static const char *says_nothing_under(const Ctx *c, int open, int close)
{
    for (int i = 0; i < c->f->ncomment; i++) {
        const Comment *m = &c->f->comment[i];
        if (m->at > c->t[open].at && m->at < c->t[close].at && !strncmp(m->text, "//", 2) && strstr(m->text, NOTHING_UNDER)) {
            return m->text;
        }
    }
    return NULL;
}

// Is there nothing under the if or else whose body starts at i? Says so at once when it can never be shown.
static int is_empty_branch(Ctx *c, int i, int end, const char *word)
{
    const Tok *t = c->t;
    if (i >= end || (!is(&t[i], "{") && !is(&t[i], ";"))) {
        return 0;
    }
    int braces = is(&t[i], "{"), close = braces ? closing(t, i, end) : i, dropped = t[close].after_empty, conditional = 0, idle = 0, all_macro;
    for (int k = i + braces; k < close; k++) {
        dropped |= t[k].after_empty;
        int added = t[k].conditional > t[i].conditional;     // not the #ifndef around a whole header
        conditional |= added;
        if (!is(&t[k], ";") && !added) {
            int stop = to_semicolon(c, k, close);
            if (one_of(t[k].s, "|{|if|for|while|do|switch|case|default|break|continue|return|goto|asm|__asm__|") || is(&t[k + 1], ":") || is_declaration(c, k)
                || !has_no_effect(c, k, stop, &all_macro)) {
                return 0;
            }
            idle = 1;
            k = stop;
        }
    }
    const char *why = idle ? "only a statement without effect: don't invent what was removed, leave the braces empty and put the comment in them"
        : conditional ? "only code between #if and #endif: don't invent the message that was removed"
        : dropped ? "only a macro that gives nothing: don't invent one for the message that was removed"
        : t[i].macro || !t[i].at || !t[close].at ? "it comes out of a macro"
        : !braces ? "a `;` instead of braces with the comment in them" : NULL;
    if (why) {
        report(c->f, t[i].line, c->fn->name, "R17", 1, "empty %s: %s", word, why);
        return 0;
    }
    return close == i + 1;                                   // a `;` in braces is reported by itself
}

// Could a break, continue or return just before token i go to where the code goes on anyway?
static const char *idle_jump(const Ctx *c, int i)
{
    const Tok *t = c->t;
    int is_void = c->debug && real_type(&debug, c->debug->result) && real_type(&debug, c->debug->result)->kind == K_VOID;
    while (i < c->n) {
        int open = i, level = 0;
        if (is(&t[i], "case") || is(&t[i], "default") || (t[i].kind == T_WORD && is(&t[i + 1], ":"))) {
            while (i < c->n && !is(&t[i], ":")) {            // labels give no code
                i++;
            }
            i++;
            continue;
        }
        if (!is(&t[i], "}")) {
            return is(&t[i], "break") ? "break" : is(&t[i], "continue") ? "continue" : is_void && is(&t[i], "return") ? "return" : NULL;
        }
        for (; open >= 0; open--) {
            level += is(&t[open], "}") - is(&t[open], "{");
            if (!level) {
                break;
            }
        }
        if (open <= 0) {
            return is_void ? "return" : NULL;
        }
        int k = open - 1;
        if (is(&t[k], ")")) {
            for (level = 0; k >= 0; k--) {
                level += is(&t[k], ")") - is(&t[k], "(");
                if (!level) {
                    break;
                }
            }
            k--;
        }
        if (k >= 0 && (is(&t[k], "for") || is(&t[k], "while") || is(&t[k], "do"))) {
            return "continue";
        }
        if (k >= 0 && is(&t[k], "switch")) {
            return "break";
        }
        for (i++; i < c->n && is(&t[i], "else");) {          // the branches that are not taken
            i++;
            i = is(&t[i], "if") ? closing(t, i + 1, c->n) + 1 : i;
            i = is(&t[i], "{") ? closing(t, i, c->n) + 1 : to_semicolon(c, i, c->n) + 1;
        }
    }
    return NULL;
}

// i: the if, close: the ) of its condition, next: what follows the whole statement
static void find_empty(Ctx *c, int i, int close, int next, int end)
{
    const Tok *t = c->t;
    int open = close + 1, stop = is(&t[open], "{") ? closing(t, open, end) : open, other = -1, others_stop = -1;
    int is_empty = is_empty_branch(c, open, end, "if"), else_is_empty = 0;
    if (!is(&t[open], "{") && !is(&t[open], ";")) {
        for (stop = open; stop + 1 < next && !is(&t[stop + 1], "else"); stop++) {
        }
    }
    if (stop + 1 < next && is(&t[stop + 1], "else")) {
        other = stop + 1;
        if (!is(&t[other + 1], "if")) {
            else_is_empty = is_empty_branch(c, other + 1, end, "else");
            others_stop = is(&t[other + 1], "{") ? closing(t, other + 1, end) : -1;
        }
    }
    if (!is_empty) {
        if (else_is_empty && !keeps_all) {
            int named, at = t[other + 1].line;
            Older *o = find_older(c->fn->name, "else", &t[i + 2], close - i - 2, says_nothing_under(c, other + 1, others_stop), &named);
            if (!o) {
                report(c->f, at, c->fn->name, "R17", 1, "empty else: the code is the same without it");
            } else if (!named) {
                o->used = 1;
                report(c->f, at, c->fn->name, "R17", 1, "empty else: only " GAME_OLDER " shows it, so the braces need the comment `// %s; " GAME_OLDER ", line %d: ...`", NOTHING_UNDER, o->line);
            } else {
                o->used = 1;
                report(c->f, at, c->fn->name, "R17", 0, "empty else: only " GAME_OLDER " shows it, on its line %d%s%s", o->line, *o->weaker ? "; weaker: " : "", o->weaker);
            }
        }
        return;
    }
    Empty e = {.f = c->f, .unit = c->unit, .fn = c->fn, .debug = c->debug, .first = t[i].line, .last = t[close].line, .line = t[open].line, .cond = &t[i + 2], .ncond = close - i - 2};
    e.noted = says_nothing_under(c, open, stop);
    for (int k = 0; k < naccepted && other < 0; k++) {
        if (!accepted[k].used && !strcmp(accepted[k].function, c->fn->name) && !strcmp(accepted[k].form, "if") && same_words(e.cond, e.ncond, accepted[k].text)) {
            accepted[k].used = 1;
            if (!e.noted) {
                report(c->f, e.line, c->fn->name, "R17", 1, "empty if: config/accepted.csv has it, but the braces need the comment `// %s`", NOTHING_UNDER);
            }
            Edit without = {t[i].at, t[stop].at + 1, ";"};
            add_accepted(c, e.line, "empty if", &without, 1);
            return;
        }
    }
    int k = i - 1;
    e.is_else_if = k >= 0 && is(&t[k], "else");
    k -= e.is_else_if;
    e.shares_line = k >= 0 && t[k].line == t[i].line && !is(&t[k], "}");
    e.kind = other < 0 ? E_ALONE : else_is_empty ? E_BOTH : E_CODE;
    const Tok *last = &t[next - 1];
    if (e.kind == E_ALONE) {                                 // if (x) { } else { }
        e.edit[0][e.nedit[0]++] = (Edit) {t[stop].at + 1, t[stop].at + 1, " else { }"};
    } else if (e.kind == E_BOTH) {                           // if (x) { }
        e.else_line = t[other + 1].line;
        e.else_noted = says_nothing_under(c, other + 1, others_stop);
        e.edit[0][e.nedit[0]++] = (Edit) {t[stop].at + 1, t[others_stop].at + 1, ""};
    } else if (t[i + 1].at && t[other].at && last->at && !last->macro) {       // if (!(x)) { the else's code }
        e.edit[0][e.nedit[0]++] = (Edit) {t[i + 1].at, t[i + 1].at, "(!"};
        e.edit[0][e.nedit[0]++] = (Edit) {t[open].at, t[other].at + 4, ") {"};
        e.edit[0][e.nedit[0]++] = (Edit) {last->at + strlen(last->s), last->at + strlen(last->s), " }"};
    }
    e.jump = idle_jump(c, next);
    if (e.jump) {                                            // if (x) { continue; }
        e.edit[1][e.nedit[1]++] = (Edit) {t[stop].at, t[e.kind == E_BOTH ? others_stop : stop].at, keepf(" %s; ", e.jump)};
    }
    GROW(empty, nempty);
    empty[nempty++] = e;
}

// The statement under an if, else or loop.
static int read_body(Ctx *c, int i, int end, int where, const char *word)
{
    const Tok *t = c->t;
    if (i >= end) {
        return end;
    }
    if (is(&t[i], "{")) {
        int close = closing(t, i, end);
        if (where == IN_LOOP && close == i + 2 && is(&t[i + 1], ";")) {                // an empty loop, with braces
            return close + 1;
        }
        return read_block(c, i, end);
    }
    if (is(&t[i], ";")) {
        return i + 1;
    }
    if (!t[i].macro) {
        report(c->f, t[i].line, c->fn->name, "R35", 0, "no braces around the body of %s", word);
    }
    return read_statement(c, i, end, where);
}

static int asm_only(const char *text)                        // does it use an instruction the C compiler never emits?
{
    static const char *const WORDS[] = {"sync", "ei", "di", "mfc0", "mtc0", "cache", "pref", "mtsab", "mtsah", "mfsa", "mtsa", "qfsrv", "lqc2", "sqc2", "qmtc2", "qmfc2",
                                        "cfc1", "ctc1", "max.s", "min.s", "cfc2", "ctc2", "eret", "syscall", "break", NULL};
    for (int i = 0; WORDS[i]; i++) {
        if (contains_word(text, WORDS[i])) {
            return 1;
        }
    }
    for (const char *p = text; (p = strpbrk(p, "pv")); p++) {                          // paddw, pextlb, vmulaq, ...
        if ((p == text || !isalnum((unsigned char) p[-1])) && isalpha((unsigned char) p[1]) && isalpha((unsigned char) p[2]) && isalpha((unsigned char) p[3])) {
            return 1;
        }
    }
    return 0;
}

// How many instructions of the original function can only come from inline assembly?
static int is_asm_only(uint32_t w)
{
    uint32_t op = w >> 26, fn = w & 63;
    return op == 16 || (op == 17 && ((w >> 21 & 31) == 2 || (w >> 21 & 31) == 6 || ((w >> 21 & 31) == 16 && (fn == 40 || fn == 41)))) || op == 18 || op == 47 || op == 51 || op == 54 || op == 62 || (op == 0 && (fn == 15 || fn == 40 || fn == 41 || fn == 12 || w == 0x1000D || w == 0x4D)) || (op == 1 && (w >> 16 & 31) >= 24)
        || (op == 28 && (fn == 4 || fn == 8 || fn == 9 || fn == 40 || fn == 41 || fn >= 48));
}

// The inline functions have no code of their own here: every call was inlined, and the debug info doesn't name them. config/inlines.csv says which lines of the
// original's header each one stands on, and config/header_lines.csv (tools/extract.py) how much code each line gave, and how much of it C can't give. Both have .c files
// too, with the lines that stand in another function's code: those in front of that function's own first line, which only an inline function of the file itself gives.
typedef struct {
    const char *file, *name;
    int first, last;                                         // in code[]: the line, and the instructions that C can't give
} Lines;

static Lines *inlined, *code_line;
static int ninlined, ncode_line;

static void load_inlines(const char *folder)
{
    ninlined = ncode_line = 0;
    inlined = code_line = NULL;
    for (int k = 0; k < 2; k++) {
        char *text = read_file(keepf("%s/%s", folder, k ? "header_lines.csv" : "inlines.csv"), NULL), *field[5];
        if (text && csv_next(&text, field, 5)) {
            while (csv_next(&text, field, 5) >= 4) {
                Lines row = {field[0], k ? "" : field[1], atoi(field[k ? 1 : 2]), atoi(field[3])};
                if (k) {
                    GROW(code_line, ncode_line);
                    code_line[ncode_line++] = row;
                } else {
                    GROW(inlined, ninlined);
                    inlined[ninlined++] = row;
                }
            }
        }
    }
}

// Is `name` of this file listed? *asm_count: how many instructions of its lines C can't give
static int inline_function(const char *in, const char *name, int *asm_count)
{
    *asm_count = 0;
    for (int i = 0; i < ninlined; i++) {
        if (!strcmp(inlined[i].name, name) && !strcasecmp(inlined[i].file, in)) {
            for (int k = 0; k < ncode_line; k++) {
                *asm_count += !strcasecmp(code_line[k].file, in) && code_line[k].first >= inlined[i].first && code_line[k].first <= inlined[i].last ? code_line[k].last : 0;
            }
            return 1;
        }
    }
    return 0;
}

// An inline function of a .c file that the debug info doesn't name, because each call was inlined
static int is_nameless_inline(const Ctx *c)
{
    const HhRow *r = find_row(recorded, nrecorded, c->unit, c->fn->name);
    return !c->f->is_header && c->fn->is_static && c->fn->is_inline && !(r && !strcmp(r->file, c->unit));
}

static int original_asm(const char *unit, const char *name)
{
    const HhRow *r = find_row(recorded, nrecorded, unit, name);
    int n = 0;
    for (uint32_t i = 0; r && !strcmp(r->file, unit) && i < r->size; i += 4) {
        const uint8_t *p = elf_at(&game, r->addr + i, 4);
        n += is_asm_only(p ? get32(p) : 0);
    }
    return n;
}

// Does config/original_asm.csv list this function: the original wrote it in assembly, though C could give its instructions?
static int listed_assembly(const char *name)
{
    static char *list;
    char line[200];
    if (!list) {
        list = read_file(hh_path("config/original_asm.csv"), NULL);
        list = keepf("\n%s\n", list ? list : "");
    }
    snprintf(line, sizeof line, "\n%s\n", name);
    return strstr(list, line) != NULL;
}

static int read_asm(Ctx *c, int i, int end)
{
    const Tok *t = c->t;
    int stop = to_semicolon(c, i, end), only = 0, ordinary = 0, line = t[i].line;
    if (is(&t[i + 1], "{")) {
        stop = closing(t, i + 1, end);
    }
    for (int k = i; k < stop; k++) {
        if (t[k].kind == T_STRING) {
            only |= asm_only(t[k].s);
            ordinary |= strstr(t[k].s, ".word") || strstr(t[k].s, "jr ") || strstr(t[k].s, "$sp") || strstr(t[k].s, "$29");
        }
    }
    int count = original_asm(c->unit, c->fn->name);
    if (!count && (c->f->is_header || is_nameless_inline(c))) {
        inline_function(c->f->name, c->fn->name, &count);
        if (count && !c->f->is_header && !comment_says(c->f, c->fn->first_line, c->fn->line, SAYS_OUR_NAME)) {
            report(c->f, line, c->fn->name, "R18", 1, "inline assembly in an inline function that the debug info doesn't name: its first line needs the comment `// our name`");
            return stop + 1;
        }
    }
    if (count && t[i].macro && stop > i + 2 && t[i + 2].kind == T_STRING && !strcmp(t[i + 2].s, "\"break 1\"")) {
        return stop + 1;                                     // the game's assert: UASSERT of include/library.h
    }
    if (listed_assembly(c->fn->name) && !ordinary) {
        report(c->f, line, c->fn->name, "R18", 0, "assembly in the original: listed in config/original_asm.csv and counted apart");
    } else if (count && only && !ordinary) {
        report(c->f, line, c->fn->name, "R18", 0, "inline assembly, and the original has %d instruction%s that C can't give: list this function", count, count == 1 ? "" : "s");
    } else {
        report(c->f, line, c->fn->name, "R18", 1, "inline assembly%s", count ? "" : ", and the original has nothing that C can't give");
    }
    return stop + 1;
}

// Is there nothing between these tokens but braces, `;` and declarations?
static int gives_nothing(const Ctx *c, int i, int end)
{
    while (i < end) {
        if (is(&c->t[i], "{") || is(&c->t[i], "}") || is(&c->t[i], ";")) {
            i++;
        } else if (is_declaration(c, i)) {
            i = to_semicolon(c, i, end);
        } else {
            return 0;
        }
    }
    return 1;
}

// The empty loops that macros gave this function. The compiler moves no instruction across one, so it can turn the order of instructions: each needs an entry in config/accepted.csv.
static void check_lost(Ctx *c)
{
    Accepted *a = c->nlost ? accepted_place(c->fn->name, "macro", NULL) : NULL;
    Edit without[EDITS];
    int n = 0;
    for (int i = 0; i < c->nlost; i++) {
        const Tok *t = c->t;
        int from = c->lost[i] - 1, to = c->lost[i];
        while (from > 0 && !t[from].at) {                    // the text of the call stands between the tokens around it
            from--;
        }
        while (to < c->n && !t[to].at) {
            to++;
        }
        if (!a) {
            report(c->f, t[c->lost[i]].line, c->fn->name, "R17", 1, "a macro that gives an empty loop: that turns the order of instructions, and config/accepted.csv doesn't have it here");
        } else if (n < EDITS && to < c->n) {
            without[n++] = (Edit) {t[from].at + strlen(t[from].s), t[to].at, " "};
        }
    }
    if (a) {
        use_accepted(a);
        if (atoi(a->text) != c->nlost || n != c->nlost) {
            report(c->f, c->t[c->lost[0]].line, c->fn->name, "R17", 1, "%d macros that give an empty loop, and config/accepted.csv has %s", c->nlost, a->text);
        } else {
            add_accepted(c, c->t[c->lost[0]].line, "a macro that gives an empty loop", without, n);
        }
    }
}

static int read_statement(Ctx *c, int i, int end, int where)
{
    const Tok *t = c->t;
    if (i >= end) {
        return end;
    }
    if (is(&t[i], "{")) {                                    // a block of its own
        int close = closing(t, i, end), declares = 0;
        for (int k = i + 1; k < close && !declares; k++) {
            declares = (is(&t[k - 1], "{") || is(&t[k - 1], ";")) && is_declaration(c, k);
        }
        if (where == IN_BLOCK && !t[i].macro) {
            if (close == i + 1 && !t[close].after_empty) {
                report(c->f, t[i].line, c->fn->name, "R17", 1, "empty block");
            } else if (!declares) {
                report(c->f, t[i].line, c->fn->name, "R17", 0, "a block of its own that declares nothing");
            }
            // A block with variables passes: GCC doesn't mark those in the debug info, so its silence proves nothing.
        }
        return read_block(c, i, end);
    }
    if (is(&t[i], ";")) {
        if (where != AFTER_LABEL && !t[i].after_empty && !t[i].macro && !(i && t[i - 1].macro)) {
            report(c->f, t[i].line, c->fn->name, "R17", 1, "a bare `;`");
        }
        return i + 1;
    }
    const char *w = t[i].kind == T_WORD ? t[i].s : "";
    if (!strcmp(w, "if") || !strcmp(w, "while") || !strcmp(w, "for") || !strcmp(w, "switch")) {
        int close = closing(t, i + 1, end);
        if (w[0] == 'f') {
            int first = to_semicolon(c, i + 2, close), second = to_semicolon(c, first + 1, close);
            check_expression(c, i + 2, first, 1);
            check_expression(c, first + 1, second, 0);
            check_expression(c, second + 1, close, 1);
        } else {
            check_expression(c, i + 2, close, 0);
        }
        if (w[0] == 'i' && is_zero(c, i + 2, close) && !t[i].macro) {
            report(c->f, t[i].line, c->fn->name, "R17", 0, "`if (0)`: is this code in the original?");
        }
        int next = read_body(c, close + 1, end, w[0] == 'i' ? IN_IF : IN_LOOP, w);
        int never = w[0] == 'w' ? i + 2 : w[0] == 'f' ? to_semicolon(c, i + 2, close) + 1 : close, till = w[0] == 'f' ? to_semicolon(c, never, close) : close;
        if (never < till && is_zero(c, never, till)) {       // while (0) or for (; 0;)
            if (!t[i].macro) {
                report(c->f, t[i].line, c->fn->name, "R17", 1, "a loop that never runs");
            } else if (gives_nothing(c, close + 1, next)) {
                GROW(c->lost, c->nlost);
                c->lost[c->nlost++] = i;
            }
        }
        if (w[0] == 'i' && next < end && is(&t[next], "else")) {
            next = is(&t[next + 1], "if") ? read_statement(c, next + 1, end, IN_IF) : read_body(c, next + 1, end, IN_IF, "else");
        }
        if (w[0] == 'i') {
            find_empty(c, i, close, next, end);
        }
        return next;
    }
    if (!strcmp(w, "do")) {
        int next = read_body(c, i + 1, end, IN_LOOP, "do");
        if (is(&t[next], "while")) {
            int close = closing(t, next + 1, end);
            if (is_zero(c, next + 2, close) && !t[i].macro) {
                report(c->f, t[i].line, c->fn->name, "R17", 1, "do { } while (0) outside a macro");
            } else if (t[i].macro && is_zero(c, next + 2, close) && gives_nothing(c, i + 1, next)) {
                GROW(c->lost, c->nlost);
                c->lost[c->nlost++] = i;
            }
            check_expression(c, next + 2, close, 0);
            next = close + 2;                                // its semicolon too
        }
        return next;
    }
    if (one_of(w, "|asm|__asm|__asm__|_asm|INCLUDE_ASM|INCLUDE_RODATA|GLOBAL_ASM|")) {
        return read_asm(c, i, end);
    }
    if (!strcmp(w, "case") || !strcmp(w, "default") || (*w && is(&t[i + 1], ":"))) {
        int k = i + 1;
        while (k < end && !is(&t[k], ":")) {
            k = is(&t[k], "(") ? closing(t, k, end) + 1 : k + 1;
        }
        return k + 1 < end && !is(&t[k + 1], "case") && !is(&t[k + 1], "default") && is(&t[k + 1], ";") ? read_statement(c, k + 1, end, AFTER_LABEL) : k + 1;
    }
    int stop = to_semicolon(c, i, end), from = i + (!strcmp(w, "return") || !strcmp(w, "goto"));
    if (!strncmp(w, "PERM_", 5)) {
        report(c->f, t[i].line, c->fn->name, "R17", 1, "a permuter macro: %s", w);
    }
    check_expression(c, from, stop, from == i && !one_of(w, "|break|continue|"));
    return stop + 1;
}

// ---------------------------------------------------------------- locals

static void count_uses(Ctx *c)
{
    const Tok *t = c->t;
    for (int i = 0; i < c->n; i++) {
        if (t[i].kind != T_WORD || (i && (is(&t[i - 1], ".") || is(&t[i - 1], "->"))) || is(&t[i - 1], "goto")) {
            continue;
        }
        Decl *d = (Decl *) local_at(c, t[i].s, i);
        if (!d || d->at == i) {
            continue;
        }
        const Tok *next = &t[i + 1], *prev = &t[i - 1];
        int starts = one_of(prev->s, "|;|{|}|:|else|do|") || (is(prev, ")") && !is(next, ")"));
        int sets = next->kind == T_PUNCT && (one_of(next->s, "|=|+=|-=|*=|/=|%=|&=|^=|<<=|>>=|") || !strcmp(next->s, "|=") || (one_of(next->s, "|++|--|") && is(&t[i + 2], ";")));
        if ((starts && sets) || (one_of(prev->s, "|++|--|") && is(next, ";") && one_of(t[i - 2].s, "|;|{|}|"))) {
            d->writes++;
        } else {
            d->reads++;
        }
    }
    for (int i = 0; i < c->f->nelsewhere; i++) {
        const Tok *w = &c->f->elsewhere[i];
        for (int k = 0; k < c->nlocal && w->line >= c->fn->first_line && w->line <= c->fn->last_line; k++) {
            c->local[k].reads += c->local[k].name == w->s;
        }
    }
}

// The same type, or an array whose first size is left out: `int t[] = { ... };` takes 4 bytes of stack more than `int t[3]`, and
// the debug info has the size either way.
static int same_but_size(const char *ours, const char *recorded)
{
    const char *open = strstr(ours, "[]");
    size_t n = open ? (size_t) (open - ours) + 1 : 0;
    if (!open || strncmp(ours, recorded, n)) {
        return !strcmp(ours, recorded);
    }
    return !strcmp(open + 1, recorded + n + strcspn(recorded + n, "]"));
}

// Two blocks of a function may each have a local of this name: one of the recorded types is enough.
static int has_recorded_type(const DebugFunc *f, const Decl *d)
{
    for (int i = 0; i < f->nparam + f->nlocal; i++) {
        const Local *l = i < f->nparam ? &f->param[i] : &f->local[i - f->nparam];
        if (!strcmp(l->name, d->name) && same_but_size(d->type, recorded_type(l->type, l->name))) {
            return 1;
        }
    }
    return 0;
}

// Does the prototype's debug info list this local? It was built without optimisation, so it has them all: config/prototype_locals.csv (tools/extract.py).
static int is_prototype_local(const char *function, const char *name)
{
    static const char *list;
    char line[300];
    if (!list) {
        list = read_file(hh_path("config/prototype_locals.csv"), NULL);
        list = list ? list : "";
    }
    snprintf(line, sizeof line, "\n%s,%s\n", function, name);
    return strstr(list, line) != NULL;
}

// A local that is set and never read, at an accepted place: take all its statements out for the other version.
static int accept_unread(Ctx *c, const Decl *d)
{
    Accepted *a = accepted_place(c->fn->name, "unread", d->name);
    const Tok *t = c->t;
    Edit without[EDITS];
    int n = 0, sets = d->has_value ? 1 : 0, noted = comment_says(c->f, d->line - 1, d->line, SAYS_UNUSED);
    if (!a || a->used) {
        return 0;
    }
    use_accepted(a);
    if (d->has_value && t[d->value - 1].at && t[d->value_end].at) {
        without[n++] = (Edit) {t[d->value - 1].at, t[d->value_end].at, ""};
    }
    for (int k = d->at + 1; k < d->scope_end; k++) {
        if (t[k].kind == T_WORD && t[k].s == d->name && local_at(c, d->name, k) == d && t[k + 1].kind == T_PUNCT && one_of(t[k + 1].s, "|=|+=|-=|*=|/=|%=|&=|^=|<<=|>>=|")) {
            int stop = to_semicolon(c, k, d->scope_end);
            noted |= comment_says(c->f, t[k].line, t[stop].line, SAYS_UNUSED);
            if (n < EDITS && t[k].at && t[stop].at) {
                without[n++] = (Edit) {t[k].at, t[stop].at, ""};
            }
        }
    }
    sets += d->writes;
    if (n != sets) {
        report(c->f, d->line, c->fn->name, "R17", 1, "local %s is set but never read: config/accepted.csv has it, but it can't be taken out for the comparison", d->name);
    } else if (!noted) {
        report(c->f, d->line, c->fn->name, "R17", 1, "local %s is set but never read: config/accepted.csv has it, but it needs a comment that says so", d->name);
    } else {
        add_accepted(c, d->line, keepf("local %s is set but never read", d->name), without, n);
    }
    return 1;
}

static void check_locals(Ctx *c)
{
    const char *name = c->fn->name;
    for (int i = 0; i < c->nlocal; i++) {
        const Decl *d = &c->local[i];
        const Local *l = recorded_local(c->debug, d->name);
        int known = d->is_static ? recorded_static(c->debug, d->name) : l != NULL;
        if (d->volatile_object && !d->is_static) {
            report(c->f, d->line, name, "R17", 1, "volatile local %s", d->name);
        } else if (d->volatile_object) {
            report_volatile(c->f, d->line, name, "", d->name);
        } else if (d->volatile_target) {                     // fine for a hardware register, not for the address of a variable
            for (int k = d->at; k < d->scope_end; k++) {
                int x = k + 2, close, stars;
                if (c->t[k].s == d->name && is(&c->t[k + 1], "=") && local_at(c, d->name, k) == d) {
                    while (is(&c->t[x], "(")) {
                        x = is_cast(c, x, &close, &stars) ? close + 1 : x + 1;
                    }
                    if (is(&c->t[x], "&")) {
                        report(c->f, c->t[k].line, name, "R17", 1, "%s makes ordinary data volatile", d->name);
                    }
                }
            }
        }
        if (!d->reads && !d->writes && !d->has_value) {
            if (!known) {
                report(c->f, d->line, name, "R17", 1, "unused %s %s%s", d->is_static ? "static" : "local", d->name, c->debug ? ", which the debug info doesn't list" : "");
            } else if (known && !d->is_static && !comment_says(c->f, d->line - 1, d->line, SAYS_UNUSED)) {
                report(c->f, d->line, name, "R17", 1, "unused local %s: the debug info lists it, so say so in a comment", d->name);
            }
        } else if (!d->reads && !known && !d->is_static && c->debug && accept_unread(c, d)) {
            ;                                                // compiled without it later
        } else if (!d->reads && !known && !d->is_static) {
            report(c->f, d->line, name, "R17", c->debug != NULL, "local %s is set but never read%s", d->name, c->debug ? ", and the debug info doesn't list it" : "");
        } else if (!known && c->debug && !d->is_static) {
            if (!is_prototype_local(name, d->name)) {
                report(c->f, d->line, name, "R7", 0, "local %s is in the debug info neither of this release nor of the prototype", d->name);
            }
        }
        if (l && !d->is_static && !has_recorded_type(c->debug, d) && !strstr(d->type, "[?]")) {
            char s[600];
            declare(s, sizeof s, l->type, l->name);
            report(c->f, d->line, name, "R6", 0, "local %s: the debug info says `%s`", d->name, s);
        }
        if (d->is_static && c->debug && !known) {
            const HhRow *v = find_row(variable, nvariable, c->unit, d->name);
            int here = v && !strcmp(v->file, c->unit);
            const char *in = NULL;
            for (int k = 0; here && k < debug.nvar; k++) {
                if (!strcmp(debug.var[k].name, d->name) && !strcmp(debug.var[k].file, c->unit)) {
                    in = debug.var[k].in_function ? debug.var[k].in_function : "";
                }
            }
            report(c->f, d->line, name, "R7", 0, !in ? "static %s is not in the debug info" : *in ? "static %s: the original declares it in another function, %s" : "static %s: the original declares it at file scope%s", d->name, in ? in : "");
        }
    }
    char missing[900] = "";
    for (int i = 0; c->debug && i < c->debug->nlocal; i++) {
        const Local *l = &c->debug->local[i];
        int found = is_param(c, intern(l->name, strlen(l->name))) || l->nested;       // a nested one can belong to an inlined function
        for (int k = 0; k < c->nlocal; k++) {
            found |= !strcmp(c->local[k].name, l->name);
        }
        if (!found) {
            char s[600];
            size_t len = strlen(missing);
            declare(s, sizeof s, l->type, l->name);
            snprintf(missing + len, sizeof missing - len, "%s%s", len ? ", " : "", s);
        }
    }
    if (missing[0]) {
        report(c->f, c->fn->line, name, "R7", 0, "the debug info also lists these locals: %s", missing);
    }
}

// ---------------------------------------------------------------- R1: a second view of a struct

// Are S's members the first members of R, with the same types (and names, when `names` is set)?
static int copies_prefix(const Decl *s, int ns, const Decl *r, int nr, int names)
{
    if (!ns || ns > nr) {
        return 0;
    }
    for (int i = 0; i < ns; i++) {
        if (s[i].type != r[i].type || (names && s[i].name != r[i].name)) {
            return 0;
        }
    }
    return 1;
}

static const TypeDef *struct_of(const File *f, const char *type)       // "struct X *", "X *", "X": the struct behind it
{
    char name[300];
    snprintf(name, sizeof name, "%s", type);
    char *star = strstr(name, " *");
    if (star) {
        *star = 0;
    }
    if (!strncmp(name, "struct ", 7)) {
        return name[7] == '{' ? NULL : find_type(f, intern(name + 7, strlen(name + 7)), 1);
    }
    const TypeDef *d = find_type(f, intern(name, strlen(name)), 0);
    if (!d || !d->nfield) {
        return NULL;
    }
    if (strncmp(d->field[0].type, "struct {", 8)) {
        return !strncmp(d->field[0].type, "struct ", 7) ? find_type(f, intern(d->field[0].type + 7, strlen(d->field[0].type + 7)), 1) : NULL;
    }
    for (int k = -1; k < nheader; k++) {                     // an unnamed struct: the one just before its typedef
        const File *g = k < 0 ? f : &header[k];
        if (g && d >= g->type && d < g->type + g->ntype) {
            for (const TypeDef *b = d - 1; b >= g->type; b--) {
                if (!b->name && b->kind[0] == 's') {
                    return b;
                }
            }
        }
    }
    return NULL;
}

static int is_own_type(const File *f, const TypeDef *d)
{
    return d && d >= f->type && d < f->type + f->ntype;
}

static void check_views(Ctx *c)
{
    const Tok *t = c->t;
    int close, stars;
    for (int i = 0; i < c->n; i++) {
        if (!is_cast(c, i, &close, &stars) || stars != 1) {
            continue;
        }
        Spec s;
        read_spec(c->f, t, i + 1, close, &s);
        const TypeDef *to = struct_of(c->f, s.text), *from = NULL, *view, *whole;
        int end = operand_end(c, close + 1, c->n), x = close + 1;
        if (end == x + 1 && t[x].kind == T_WORD) {
            const Decl *d = local_at(c, t[x].s, x);
            for (int k = 0; !d && k < c->fn->nparam; k++) {
                d = c->fn->param[k].name == t[x].s ? &c->fn->param[k] : NULL;
            }
            from = d ? struct_of(c->f, d->type) : NULL;
        }
        if (!from) {
            Type *y = real_type(&debug, expression_type(c, x, end));
            const char *name = y && y->kind == K_POINTER ? type_name(y->to) : NULL;
            from = name ? struct_of(c->f, intern(name, strlen(name))) : NULL;
            from = from || !name ? from : find_type(c->f, intern(name, strlen(name)), 1);
        }
        view = is_own_type(c->f, to) ? to : is_own_type(c->f, from) ? from : NULL;
        whole = view == to ? from : to;
        if (!view || view == whole) {
            continue;
        }
        if (whole) {
            if (copies_prefix(view->field, view->nfield, whole->field, whole->nfield, 0)) {
                report(c->f, view->line, NULL, "R1", 1, "struct %s copies the first members of %s, and %s casts between them", view->name ? view->name : s.text, whole->name ? whole->name : "another struct", c->fn->name);
            }
            continue;
        }
        for (int k = 0; k < nheader; k++) {                  // cast from something of unknown type: go by the names
            for (int m = 0; sees(c->f, k) && m < header[k].ntype; m++) {
                const TypeDef *d = &header[k].type[m];
                if (d->kind[0] == 's' && copies_prefix(view->field, view->nfield, d->field, d->nfield, 1)) {
                    report(c->f, view->line, NULL, "R1", 1, "struct %s copies the first members of %s, and %s reads through a cast to it", view->name ? view->name : s.text, d->name ? d->name : "another struct", c->fn->name);
                    k = nheader - 1;
                    break;
                }
            }
        }
    }
}

// ---------------------------------------------------------------- R25: calls without a prototype

enum { NOWHERE, HIDDEN, NO_PARAMETERS, NOT_INCLUDED, IN_SCOPE };

static int better(int have, const Decl *d, int seen)
{
    int now = !seen ? NOT_INCLUDED : d && d->no_params ? NO_PARAMETERS : IN_SCOPE;
    return now > have ? now : have;
}

static int prototype_of(const Ctx *c, const uint8_t *seen, int at, const char **where)
{
    const char *name = c->t[at].s;
    int line = c->t[at].line, have = NOWHERE;
    for (int i = 0; i < c->nproto; i++) {
        if (c->proto[i].name == name && c->proto[i].at < at) {
            have = better(have, &c->proto[i], 1);
        }
    }
    for (int i = 0; i < c->f->nfunc; i++) {
        if (c->f->func[i].name == name && c->f->func[i].line <= line) {
            have = better(have, NULL, 1);
        }
    }
    for (int i = 0; i < c->f->nvar; i++) {
        if (c->f->var[i].name == name && c->f->var[i].line < line) {
            have = better(have, c->f->var[i].is_function ? &c->f->var[i] : NULL, 1);
        }
    }
    for (int i = 0; i < c->f->nhidden && have != IN_SCOPE; i++) {
        if (c->f->hidden[i] == name) {
            return HIDDEN;
        }
    }
    for (int k = 0; k < nheader && have != IN_SCOPE; k++) {
        const Decl *d = NULL;
        for (int i = 0; i < header[k].nvar && !d; i++) {
            d = header[k].var[i].name == name ? &header[k].var[i] : NULL;
        }
        int defined = 0;
        for (int i = 0; i < header[k].nfunc; i++) {
            defined |= header[k].func[i].name == name;
        }
        if (d || defined) {
            have = better(have, d, seen[k]);
            *where = header[k].name;
        }
    }
    return have;
}

// Without a prototype a float argument is passed as a double and the result is taken for an int. GCC knows the types of
// its own built-in functions.
static void check_calls(Ctx *c)
{
    const Tok *t = c->t;
    const uint8_t *seen = c->f->seen;
    if (c->f->missing) {                                     // a header we can't read may declare anything; reported once, for the file
        return;
    }
    for (int i = 1; i + 1 < c->n; i++) {
        if (t[i].kind != T_WORD || !is(&t[i + 1], "(") || is(&t[i - 1], ".") || is(&t[i - 1], "->") || local_at(c, t[i].s, i) || is_param(c, t[i].s) || is_type_word(c->f, &t[i])
            || one_of(t[i].s, "|if|while|for|switch|return|sizeof|case|do|else|goto|asm|__asm|__asm__|_asm|__attribute__|volatile|__volatile__|INCLUDE_ASM|INCLUDE_RODATA|GLOBAL_ASM|")
            || one_of(t[i].s, "|abs|labs|fabs|fabsf|sin|cos|sqrt|sinf|cosf|sqrtf|") || !strncmp(t[i].s, "__builtin_", 10) || !strncmp(t[i].s, "PERM_", 5)) {
            continue;
        }
        int own = 0, earlier = 0;
        for (int k = 0; k < c->nproto; k++) {
            own |= c->proto[k].at == i;
        }
        for (int k = 1; k < i && !earlier; k++) {            // once for each function and name
            earlier = t[k].s == t[i].s && is(&t[k + 1], "(");
        }
        const char *where = "";
        int have = own || earlier ? IN_SCOPE : prototype_of(c, seen, i, &where);
        if (have == NOT_INCLUDED) {
            report(c->f, t[i].line, c->fn->name, "R25", 0, "%s has its prototype in %s, which this file doesn't include: a float argument would be passed as a double", t[i].s, where);
        } else if (have != IN_SCOPE) {
            const HhRow *r = find_row(recorded, nrecorded, c->unit, t[i].s);
            report(c->f, t[i].line, c->fn->name, "R25", 0, "%s is called without a prototype, so a float argument is passed as a double: %s", t[i].s,
                   have == NO_PARAMETERS ? "its declaration has empty brackets" : have == HIDDEN ? "a #define hides the header's here" : r && !strcmp(r->file, c->unit) ? "declare it above" : r ? "it is static in another file" : "a library function belongs in include/library.h");
        }
    }
}

// ---------------------------------------------------------------- one file

static int is_probe(const char *s)                           // a comment that marks its statement as an experiment
{
    static const char *const WORDS[] = {"probe", "fakematch", "fake match", "fake", "permuter"};
    s += strspn(s, "/* \t\n");
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) {
        size_t n = strlen(WORDS[i]);
        if (!strncasecmp(s, WORDS[i], n)) {
            const char *rest = s + n;
            int capitals = isupper((unsigned char) s[0]) && isupper((unsigned char) s[1]);
            if (!isalnum((unsigned char) *rest) && *rest != '_' && (capitals || !rest[strspn(rest, " \t*/\r\n")] || strchr(":-.!(", rest[strspn(rest, " \t")]))) {
                return 1;
            }
        }
    }
    return 0;
}

// functions.h leaves out what it can't declare for every file: a function that is static elsewhere, or takes a type of
// which its file has its own version. Such a function is declared in its file.
static int left_out(const File *f, const char *name)
{
    const HhRow *r = find_row(recorded, nrecorded, f->name, name);
    if (!r || strcmp(r->file, f->name)) {
        return 0;
    }
    for (int k = 0; k < nheader; k++) {
        for (int i = 0; sees(f, k) && i < header[k].nvar + header[k].nfunc; i++) {
            if ((i < header[k].nvar ? header[k].var[i].name : header[k].func[i - header[k].nvar].name) == name) {
                return 0;
            }
        }
    }
    return 1;
}

static void check_file_scope(File *f, const Decl *d, const Tok *t)
{
    if (f->is_header) {
        return;
    }
    if (d->is_extern || d->is_function) {
        int own = 0;
        for (const Tok *p = &t[d->at + 1]; d->is_function && p->kind != T_END; p++) {  // is it defined further down?
            own |= p->s == d->name && is(&p[1], "(") && is(&p[closing(p, 1, f->t.n - (int) (p - f->t.t)) + 1], "{");
        }
        if (!d->is_function) {
            report(f, d->line, NULL, "R2", 1, "extern of %s outside a header", d->name);
        } else if (!(own && (d->is_static || left_out(f, d->name)))) {
            report(f, d->line, NULL, "R25", 0, "prototype of %s outside a header", d->name);
        }
        return;
    }
    if (d->volatile_object) {
        report_volatile(f, d->line, NULL, "", d->name);
    }
    int count = 0;
    const char *in = NULL, *also = NULL;
    for (int i = 0; i < debug.nvar; i++) {
        if (!strcmp(debug.var[i].name, d->name) && !strcmp(debug.var[i].file, f->name)) {
            if (!debug.var[i].in_function) {
                in = NULL;
                count = 1;
                break;
            }
            count++;
            also = in ? also ? also : debug.var[i].in_function : NULL;
            in = in ? in : debug.var[i].in_function;
        }
    }
    const HhRow *v = find_row(variable, nvariable, f->name, d->name);
    if (in) {
        report(f, d->line, NULL, "R7", 0, "%s: the original declares it inside %s%s%s", d->name, in, also ? ", " : "", also ? keepf("%s%s", also, count > 2 ? " and others" : "") : "");
        return;
    }
    if (count && (!v || strcmp(v->file, f->name))) {         // two variables share the name, and the table has the other
        return;
    }
    if (!v || (d->is_static && strcmp(v->file, f->name))) {
        report(f, d->line, NULL, "R7", 0, "%s is not in the debug info", d->name);
        return;
    }
    if (strcmp(v->file, f->name)) {
        report(f, d->line, NULL, "R2", 0, "%s belongs in %s", d->name, v->file);
    }
    const char *type = recorded_decl(v->text, NULL, NULL).type;
    if (type != d->type && !strstr(d->type, "[]") && !strstr(d->type, "[?]")) {
        report(f, d->line, NULL, d->is_static ? "R6" : "R2", !d->is_static, "%s: the original's type is `%s`", d->name, v->text);
    }
}

static void check_function(File *f, Function *fn, const char *unit)
{
    Ctx c = {.f = f, .unit = unit, .fn = fn, .t = fn->body.t, .n = fn->body.n, .debug = find_debug(unit, fn->name)};
    c.handled = xalloc((size_t) c.n + 1);
    checking_unit = unit;
    const HhRow *r = find_row(recorded, nrecorded, unit, fn->name);
    if (!r) {
        int count;
        if (!f->is_header && fn->is_static && fn->is_inline && inline_function(f->name, fn->name, &count)) {
            ;                                                // the original has code of it in front of the functions that call it
        } else if (!f->is_header) {
            report(f, fn->line, fn->name, "R7", 0, "not one of the game's functions");
        } else if (!inline_function(f->name, fn->name, &count)) {
            report(f, fn->line, fn->name, "R7", 0, "config/inlines.csv doesn't say on which lines of the original's header this function stands");
        }
    } else if (strcmp(r->file, unit)) {
        report(f, fn->line, fn->name, "R15", 0, "the original has it in %s", r->file);
    } else {
        Decl *param;
        int n, same, in_register = 0;
        const char *text = r->text;
        for (int i = 0; c.debug && i < c.debug->nparam; i++) {
            in_register |= c.debug->param[i].in_register;
        }
        if (in_register) {                                   // the table leaves out parameters that only have a register
            char all[900] = "", one[300];
            declare(one, sizeof one, c.debug->result, fn->name);
            snprintf(all, sizeof all, "%s(", one);
            for (int i = 0; i < c.debug->nparam; i++) {
                size_t len = strlen(all);
                declare(one, sizeof one, c.debug->param[i].type, c.debug->param[i].name);
                snprintf(all + len, sizeof all - len, "%s%s", i ? ", " : "", one);
            }
            text = keepf("%s)", all);
        }
        Decl whole = recorded_decl(text, &param, &n);
        same = whole.type == fn->prototype && n == fn->nparam;
        for (int i = 0; same && i < n; i++) {
            same = param[i].type == fn->param[i].type && param[i].name == fn->param[i].name;
        }
        if (!same) {
            report(f, fn->line, fn->name, "R25", 0, "the debug info says `%s`", text);
        }
        if (r->is_static != fn->is_static) {
            report(f, fn->line, fn->name, "R25", 0, "the original is %sstatic", r->is_static ? "" : "not ");
        }
    }
    for (int i = 0; i < fn->nparam; i++) {
        if (fn->param[i].volatile_object) {
            report(f, fn->param[i].line, fn->name, "R17", 1, "volatile parameter %s", fn->param[i].name ? fn->param[i].name : "");
        }
    }
    int banner = 0;
    for (int i = 0; i < f->ncomment; i++) {
        const Comment *m = &f->comment[i];
        banner |= m->last < fn->first_line && m->last >= fn->first_line - 2 && contains_word(m->text, fn->name);
        if (m->first > fn->first_line && m->last <= fn->last_line && is_probe(m->text)) {
            report(f, m->first, fn->name, "R17", 1, "a statement marked as a probe");
        }
    }
    if (!banner) {
        report(f, fn->line, fn->name, "R33", 0, "no header comment that names it");
    }
    read_original(&c);
    read_block(&c, 0, c.n);
    count_uses(&c);
    check_locals(&c);
    check_offsets(&c);
    check_views(&c);
    check_calls(&c);
    check_lost(&c);
    free(c.lost);
    free(c.proto);
    free(c.handled);
    free(c.local);
}

static int has_recorded_member(const char *type, const char *member)
{
    Type *t = real_type(&debug, type_called(type));
    for (int i = 0; t && i < t->nmember; i++) {
        if (!strcmp(t->member[i].name, member)) {
            return 1;
        }
    }
    return 0;
}

static int is_number_or_array(const File *f, const char *type)
{
    char base[200];
    snprintf(base, sizeof base, "%.*s", (int) strcspn(type, "[*("), type);
    size_t n = strlen(base);
    if (n && base[n - 1] == ' ') {
        base[n - 1] = 0;
    }
    return !strpbrk(type, "*(") && one_of(behind_typedefs(f, base), "|char|unsigned char|signed char|short|unsigned short|int|unsigned int|long|unsigned long|long long|unsigned long long|");
}

// A type can differ between the original's files. Then the headers have one version at most, and the debug info shows
// which file had which.

// Add the C text of a recorded struct's or union's body. Returns 0 when it holds something that has no text here.
static int write_body(char *out, size_t room, const Type *t, int depth)
{
    size_t n = strlen(out);
    snprintf(out + n, room - n, "%s {", t->kind == K_UNION ? "union" : "struct");
    for (int i = 0; i < t->nmember; i++) {
        const Member *m = &t->member[i];
        Type *x = m->type, *real = real_type(&debug, m->type);
        char one[700];
        while (x && !x->name && (x->kind == K_ALIAS || x->kind == K_POINTER || x->kind == K_ARRAY || x->kind == K_FUNCTION)) {
            x = x->to;
        }
        declare(one, sizeof one, m->type, m->name);
        char *gap = strstr(one, "{ ... }");
        if (gap) {                                           // an unnamed struct inside
            if (depth > 8 || !x || (x->kind != K_STRUCT && x->kind != K_UNION)) {
                return 0;
            }
            if (!write_body(out, room, x, depth + 1)) {
                return 0;
            }
            memmove(one, gap + 7, strlen(gap + 7) + 1);
        }
        n = strlen(out);
        int bits = real && (real->kind == K_BASE || real->kind == K_ENUM) && m->bits != 8 * (real->kind == K_ENUM ? 4 : real->size) ? m->bits : 0;
        if (n + strlen(one) + 32 > room) {
            return 0;
        }
        snprintf(out + n, room - n, bits ? " %s : %d;" : " %s;", one, bits);
    }
    n = strlen(out);
    snprintf(out + n, room - n, " }");
    return 1;
}

static int same_members(const TypeDef *a, const TypeDef *b)
{
    if (a->name != b->name || strcmp(a->kind, b->kind) || a->nfield != b->nfield) {
        return 0;
    }
    for (int i = 0; i < a->nfield; i++) {
        const Decl *x = &a->field[i], *y = &b->field[i];
        const char *p = strrchr(x->type, '}'), *q = strrchr(y->type, '}');
        if (x->name != y->name || x->bits != y->bits || !p != !q || strcmp(p ? p : x->type, q ? q : y->type) || (p && x->type[0] != y->type[0])) {
            return 0;
        }
    }
    return 1;
}

// Is the definition at d the one that is read from the debug info into g? Unnamed structs stand before it in both.
static int is_same_type(const File *f, const TypeDef *d, const File *g)
{
    for (int i = 1; i <= g->ntype; i++) {
        if (d - f->type < i - 1 || !same_members(d - (i - 1), &g->type[g->ntype - i])) {
            return 0;
        }
    }
    return g->ntype > 0;
}

static const TypeDef *in_header(const File *f, int k, const TypeDef *d)                 // the type of that name in header[k], if f sees it
{
    int tag = d->kind[0] != 't';
    if (!sees(f, k) || header[k].type == f->type) {
        return NULL;
    }
    if (!header[k].is_local) {
        const TypeDef *s = find_shared(d->name, tag);
        return s && s >= header[k].type && s < header[k].type + header[k].ntype ? s : NULL;
    }
    for (int i = 0; i < header[k].ntype; i++) {
        const TypeDef *s = &header[k].type[i];
        if (s->name == d->name && s->has_body && (s->kind[0] != 't') == tag) {
            return s;
        }
    }
    return NULL;
}

enum { OWN_NONE, OWN_OTHER_BODY, OWN_AS_HEADER, OWN_VERSION };

// Does the debug info give this file a version of the type, and is this it? OWN_VERSION: yes, and the headers have
// another one or none.
static int own_version(const File *f, const char *unit, const TypeDef *d)
{
    int is_typedef = d->kind[0] == 't';
    const Type *r = NULL;
    for (int i = 0; !r && i < (is_typedef ? debug.ntypedef : debug.ntag); i++) {
        const Type *t = is_typedef ? debug.typedefs[i] : debug.tag[i];
        r = !strcmp(t->name, d->name) && !strcmp(t->file, unit) ? t : NULL;
    }
    if (!r && is_typedef && !strncmp(d->field[0].type, "struct ", 7)) {                // typedef struct TAG { ... } NAME;
        for (const TypeDef *b = d - 1; b >= f->type; b--) {
            if (b->name && b->has_body && b->kind[0] == 's' && !strcmp(b->name, d->field[0].type + 7)) {
                return own_version(f, unit, b);
            }
        }
    }
    int hides = 0;                                           // the file takes the headers' version away: #define NAME SharedNAME
    for (int i = 0; i < f->nhidden; i++) {
        hides |= !strcmp(f->hidden[i], d->name);
    }
    while (r && r->kind == K_ALIAS && r->to && (!r->to->name || hides)) {
        r = r->to;
    }
    if (!r || (r->kind != K_STRUCT && r->kind != K_UNION)) {
        return OWN_NONE;
    }
    size_t room = 1 << 17;
    char *body = xalloc(room), *text = xalloc(room + 300);
    int own = OWN_NONE;
    if (write_body(body, room, r, 0)) {
        size_t word = strcspn(body, " ");
        File g = {.name = "", .text = text};
        if (is_typedef) {
            snprintf(text, room + 300, "typedef %s %s;", body, d->name);
        } else {
            snprintf(text, room + 300, "%.*s %s%s;", (int) word, body, d->name, body + word);
        }
        tokenize(&g);
        parse_file(&g);
        own = is_same_type(f, d, &g) ? OWN_VERSION : OWN_OTHER_BODY;
        for (int k = 0; own == OWN_VERSION && k < nheader; k++) {
            const TypeDef *s = in_header(f, k, d);
            if (s && is_same_type(&header[k], s, &g)) {
                own = OWN_AS_HEADER;
            }
        }
    }
    free(body);
    return own;
}

// The same for all source files that get the type: a header's has to be right for each of them.
static int own_type(const File *f, const TypeDef *d)
{
    int own = OWN_NONE;
    for (int i = 0; i < nfile; i++) {
        if (&file[i] == f || (!file[i].is_header && includes(&file[i], f))) {
            int one = own_version(f, file[i].name, d);
            own = one != OWN_NONE && (own == OWN_NONE || one < own) ? one : own;
        }
    }
    return own;
}

static void check_types(File *f)
{
    for (int i = 0; i < f->ntype; i++) {
        const TypeDef *d = &f->type[i];
        int is_typedef = d->kind[0] == 't';
        const char *shown = d->name;
        if (!shown && i + 1 < f->ntype && f->type[i + 1].kind[0] == 't') {
            shown = f->type[i + 1].name;                     // typedef struct { ... } NAME;
        }
        for (int k = 0; !is_typedef && d->kind[0] != 'e' && k < d->nfield; k++) {
            const Decl *m = &d->field[k];
            const char *p = m->name ? m->name + strspn(m->name, "_") : "";
            if (!strncmp(p, "pad", 3) && !p[3 + strspn(p + 3, "_0123456789abcdefABCDEF")] && is_number_or_array(f, m->type) && !(shown && has_recorded_member(shown, m->name))) {
                report(f, m->line, NULL, "R17", 1, "padding member %s in %s", m->name, shown ? shown : "a struct");
            }
            if (m->volatile_object) {
                report_volatile(f, m->line, NULL, "member ", m->name ? m->name : "");
            }
        }
        if (!d->name || !d->has_body) {
            continue;
        }
        int own = own_type(f, d), said = 0, already = 0;
        for (int k = 0; k < nheader; k++) {
            already |= in_header(f, k, d) != NULL;
        }
        if (already && own != OWN_VERSION) {
            report(f, d->line, NULL, "R1", 1, "%s %s is already defined in a header%s", d->kind, d->name,
                   own == OWN_OTHER_BODY ? ", and the version that the debug info has for this file isn't this one" : "");
            continue;
        }
        for (int k = 0; k < nfile; k++) {
            for (int j = 0; &file[k] != f && !includes(f, &file[k]) && !includes(&file[k], f) && j < file[k].ntype; j++) {
                const TypeDef *o = &file[k].type[j];
                if (o->name == d->name && o->has_body && (o->kind[0] == 't') == is_typedef && (o->body == d->body || own < OWN_VERSION)) {
                    report(f, d->line, NULL, "R1", o->body != d->body, "%s %s is also defined in %s%s%s", d->kind, d->name, file[k].name, o->body != d->body ? ", with another body" : "",
                           own == OWN_OTHER_BODY ? ", and the version that the debug info has for this file isn't this one" : "");
                    said = 1;
                }
            }
        }
        if (!type_called(d->name)) {
            report(f, d->line, NULL, "R1", 0, "%s %s is not in the debug info", d->kind, d->name);
        } else if (own == OWN_OTHER_BODY && !said) {
            report(f, d->line, NULL, "R1", 0, "%s %s: the version that the debug info has for this file isn't this one", d->kind, d->name);
        }
    }
}

// The source file whose copy of a function to look at: for a header the first one that includes it and has the function.
static const char *unit_of(const File *f, const char *function)
{
    const char *first = NULL;
    for (int i = 0; f->is_header && i < nfile; i++) {
        if (!file[i].is_header && includes(&file[i], f)) {
            const HhRow *r = find_row(recorded, nrecorded, file[i].name, function);
            if (r && !strcmp(r->file, file[i].name)) {
                return file[i].name;
            }
            first = first ? first : file[i].name;
        }
    }
    return first ? first : f->name;
}

// With -fcommon several files can define one variable, and a header without `extern` makes them. Do the records have it in both files?
static int shared_by(const char *name, const char *one, const char *two)
{
    const HhRow *a = find_row(variable, nvariable, one, name), *b = find_row(variable, nvariable, two, name);
    return a && b && a != b && a->addr == b->addr && !a->is_static && !strcmp(a->file, one) && !strcmp(b->file, two);
}

static void check_file(File *f)
{
    checking = f;
    checking_unit = unit_of(f, "");
    for (int i = 0; i < f->nzero_if; i++) {
        report(f, f->zero_if[i], NULL, "R37", 0, "#if 0");
    }
    for (int i = 0; i < f->nasm_include; i++) {
        report(f, f->asm_include[i], NULL, "R18", 1, "included assembly");
    }
    check_types(f);
    if (f->missing) {
        report(f, f->missing, NULL, "R25", 0, "this includes a header that isn't in the project, so calls are not checked for prototypes");
    }
    for (int i = 0; !f->is_header && i < f->nvar; i++) {     // one definition of each global
        const Decl *d = &f->var[i];
        for (int k = 0; !d->is_static && !d->is_extern && !d->is_function && k < nfile; k++) {
            for (int j = 0; &file[k] != f && j < file[k].nvar; j++) {
                const Decl *o = &file[k].var[j];
                if (o->name == d->name && !o->is_static && !o->is_extern && !shared_by(d->name, f->name, file[k].name)) {
                    report(f, d->line, NULL, "R2", 1, "%s is also defined in %s", d->name, file[k].name);
                }
            }
        }
    }
    // The original's order is that of its source lines. The addresses don't show it for a static inline function, which
    // the compiler puts after those that call it.
    const char *before = NULL;
    int line = 0;
    for (int i = 0; i < f->nfunc; i++) {
        Function *fn = &f->func[i];
        const char *unit = unit_of(f, fn->name);
        const DebugFunc *d = find_debug(unit, fn->name);
        if (d && strcmp(d->home, f->name)) {
            report(f, fn->line, fn->name, "R15", 0, "the original has it in %s", d->home);
        } else if (d && d->nline) {
            if (d->line[0].line < line) {
                report(f, fn->line, fn->name, "R15", 0, "stands after %s, but comes before it in the original", before);
            }
            before = fn->name;
            line = d->line[0].line;
        }
        check_function(f, fn, unit);
    }
}

// ---------------------------------------------------------------- files, the examples, and the command line

typedef struct {
    const char *file;
    int line, match, seen;
    const char *rule;
} Expected;

static Expected *expected;
static int nexpected;

// Take the `//! R17 match, R35` marks of an example out of its text, and remember what they ask for.
static void take_marks(File *f)
{
    int line = 1;
    for (char *p = f->text; *p; p++) {
        line += *p == '\n';
        if (!strncmp(p, "//!", 3)) {
            for (char *q = p + 3; *q && *q != '\n';) {
                q += strspn(q, " ,");
                size_t n = strcspn(q, " ,\r\n");
                if (n) {
                    char *next = q + n + strspn(q + n, " ");
                    int match = !strncmp(next, "match", 5);
                    GROW(expected, nexpected);
                    expected[nexpected++] = (Expected) {f->name, line, match, 0, intern(q, n)};
                    q = match ? next + 5 : next;
                } else {
                    q += strspn(q, "\r");
                }
            }
            for (; *p && *p != '\n'; p++) {
                *p = ' ';
            }
            p--;
        }
    }
}

static int cmp_name(const void *a, const void *b)
{
    return strcmp(*(const char *const *) a, *(const char *const *) b);
}

static void list_files(const char *folder, const char *rel, const char *ending, const char ***list, int *n)
{
    DIR *dir = opendir(keepf("%s/%s", folder, rel));
    for (struct dirent *en; dir && (en = readdir(dir));) {
        size_t len = strlen(en->d_name), tail = strlen(ending);
        const char *path = keepf("%s%s%s", rel, *rel ? "/" : "", en->d_name);
        if (en->d_name[0] == '.') {
            continue;
        }
        if (len > tail && !strcmp(en->d_name + len - tail, ending)) {
            GROW(*list, *n);
            (*list)[(*n)++] = path;
        } else if (!strchr(en->d_name, '.')) {
            list_files(folder, path, ending, list, n);
        }
    }
    if (dir) {
        closedir(dir);
    }
}

static void list_headers(const char *folder, const char ***list, int *n)
{
    list_files(folder, "", ".h", list, n);
    list_files(folder, "", ".inl", list, n);
}

static File open_file(const char *folder, const char *name, int is_header, int asked)
{
    File f = {.name = name, .is_header = is_header, .asked = asked, .text = read_file(keepf("%s/%s", folder, name), NULL)};
    if (!f.text) {
        die("can't read %s/%s", folder, name);
    }
    return f;
}

static void load_headers(const char *folder)
{
    const char **list = NULL;
    int n = 0;
    list_headers(folder, &list, &n);
    if (n) {
        qsort(list, (size_t) n, sizeof *list, cmp_name);
    }
    for (int first = 1; first >= 0; first--) {               // types.h before what uses it
        for (int i = 0; i < n; i++) {
            if ((strcmp(list[i], "types.h") == 0) == first) {
                File f = open_file(folder, list[i], 1, 0);
                tokenize(&f);
                parse_file(&f);
                GROW(header, nheader);
                header[nheader++] = f;
            }
        }
    }
}

// ---------------------------------------------------------------- empty branches
//
// `if (x) { }` is the original's own where its code shows the test. What the compiler makes of the source is lined up
// with the original's instructions, so the proof is about this statement: the instructions its condition leaves must
// stand at this place in the original, all of them the same, on a source line of their own. Then the if is written
// another way. If an empty block could be left out, or a part of the condition, nothing shows that it was there.
//
// The jump over the else has the line of the test when there is really nothing in the braces. It has the line of the
// `} else` when they held a statement that gave no code, such as the `;` that is left of a removed message. An early
// `return;` can't be told from an empty branch that way: the original often has `if (x) return;` on one line.

static int in_words(const Empty *e, const char *name)
{
    for (int i = 0; i < e->ncond; i++) {
        if (e->cond[i].kind == T_WORD && !strcmp(e->cond[i].s, name)) {
            return 1;
        }
    }
    return 0;
}

static int line_starts(const DebugFunc *d, int offset)       // the line of the function's own file that starts at this instruction, or 0
{
    int line = 0;
    for (int i = 0; d && i < d->nline; i++) {
        line = d->line[i].addr == d->addr + (uint32_t) offset && !d->line[i].elsewhere ? d->line[i].line : line;
    }
    return line;
}

static int is_named(const char *instruction, const char *name)
{
    size_t n = strlen(name);
    return !strncmp(instruction, name, n) && (instruction[n] == ' ' || !instruction[n]);
}

// A branch with a condition: beq, bnez, bgtzl, bc1t and the like, not b, bal or break.
static int is_condition(const char *instruction)
{
    if (!strncmp(instruction, "bc1", 3)) {
        return 1;
    }
    return instruction[0] == 'b' && strchr("engl", instruction[1]) && instruction[1];
}

// A load, a comparison or a call: what is left of a test when its branch is gone. Without optimisation it always leaves these.
static int reads_or_compares(const char *instruction)
{
    static const char *const WORDS[] = {"lb", "lbu", "lh", "lhu", "lw", "lwu", "ld", "ldl", "ldr", "lwl", "lwr", "lq", "lwc1", "slt", "sltu", "slti", "sltiu", "xor", "xori", "jal", "jalr", NULL};
    for (int i = 0; WORDS[i]; i++) {
        if (is_named(instruction, WORDS[i])) {
            return 1;
        }
    }
    return !strncmp(instruction, "c.", 2);
}

// Why the original does not show the test of e, or NULL when it does; then *at is where, *line its source line, and
// *held is set when the braces held something.
static const char *not_shown(const Empty *e, const Built *b, int *at, int *line, int *held)
{
    int shown = 0;
    if (e->shares_line) {
        return "its line has another statement too, so the two can't be told apart";
    }
    int tested = 0;
    for (int i = 0; i < b->nrow; i++) {
        tested |= b->row[i].ours >= 0 && b->row[i].line >= e->first && b->row[i].line <= e->last && is_condition(b->row[i].text);
    }
    int left = 0, reads = 0;                                 // an address or a constant may be left of any other statement
    for (int i = 0; i < b->nrow; i++) {
        if (b->row[i].ours >= 0 && b->row[i].line >= e->first && b->row[i].line <= e->last && !is_named(b->row[i].text, "nop")) {
            left = 1;
            reads |= reads_or_compares(b->row[i].text);
        }
    }
    if (left && !tested && !reads) {
        return "its test leaves only an address or a constant, which could be another statement's";
    }
    for (int i = 0, end; i < b->nrow; i = end) {
        const Row *r = b->row;
        end = i + 1;
        if (r[i].line < e->first || r[i].line > e->last) {
            continue;
        }
        while (end < b->nrow && r[end].line >= e->first && r[end].line <= e->last) {
            end++;
        }
        int from = i, last = -1, jump = -1;
        if (e->is_else_if && is_named(r[i].text, "b")) {     // the jump over it, from the branch before
            from += 1 + (i + 1 < end && is_named(r[i + 1].text, "nop"));
        }
        int branches = 0;
        for (int k = from; k < end; k++) {
            branches |= is_condition(r[k].text);
        }
        if (tested && !branches) {      // optimised code spreads a line: a constant loaded early isn't the test
            continue;
        }
        for (int k = from; k < end; k++) {
            if (r[k].ours >= 0 && !is_named(r[k].text, "nop") && !(k > from && is_condition(r[k - 1].text))) {      // the slot of a branch may hold any statement's
                jump = is_named(r[k].text, "b") ? k : -1;
                last = jump < 0 ? k : last;
            }
        }
        if (last < 0) {
            continue;
        }
        const char *w = r[last].text, *name = w + strcspn(w, " ");
        name += strspn(name, " ");
        if (is_named(w, "jalr") || (is_named(w, "jal") && in_words(e, name))) {
            return "all that is left is a call; nothing tests its result";
        }
        if (w[0] == 's' && strchr("bhwdq", w[1]) && (w[2] == ' ' || !strncmp(w + 1, "wc1 ", 4))) {
            return "all that is left is an assignment; nothing tests it";
        }
        int same = 0, differ = 0;
        for (int k = i; k < end; k++) {
            same += r[k].state == R_SAME;
            differ += r[k].state != R_SAME;
        }
        if (differ) {
            return same ? "the original's instructions at this place are others" : "the original has no such test at this place";
        }
        int over = i >= 2 && e->is_else_if && is_named(r[i - 1].text, "nop") && is_named(r[i - 2].text, "b") ? i - 2 : i;       // the jump may have our line
        if (!line_starts(e->debug, r[i].want) && !line_starts(e->debug, r[from].want) && !line_starts(e->debug, r[over].want)) {
            return "in the original these instructions belong to the statement before";
        }
        for (int k = from + 1; k < end; k++) {
            int start = line_starts(e->debug, r[k].want);
            if (is_condition(r[k - 1].text) || (is_named(r[k].text, "nop") && start == line_starts(e->debug, r[from].want))) {
                continue;       // a slot may hold the statement before; the nop of a comparison may start its line again
            }
            if (start) {
                if (k != jump) {
                    return "in the original these instructions belong to more than one statement";
                }
                *held = 1;
            }
        }
        if (end < b->nrow && r[end].want >= 0 && !line_starts(e->debug, r[end].want) && !*held) {
            return "in the original the statement goes on";
        }
        for (int k = i - 1; k >= 0 && r[k].line == r[i - 1].line; k--) {
            differ |= r[k].state == R_DIFFERS;
        }
        for (int k = end; k < b->nrow && r[k].line == r[end].line; k++) {
            differ |= r[k].state == R_DIFFERS;
        }
        if (differ) {
            return "the statement before or after it doesn't match yet, so its place can't be checked";
        }
        if (!shown++) {
            *at = r[from].want;
            for (int k = from; k >= over && !(*line = line_starts(e->debug, r[k].want)); k--) {
            }
        }
    }
    return shown ? NULL : "its test leaves no instructions, so nothing in the original shows it";
}

// A place that only the older release shows. It counts while the whole function has the original's bytes, stack included.
static void report_older(const Empty *e, int at, const char *what, Older *o, int named, const Built *b)
{
    o->used = 1;
    if (!b || !b->matches) {
        report(e->f, at, e->fn->name, "R17", 1, "empty %s: only " GAME_OLDER " shows it, and the function doesn't match with it", what);
    } else if (!named) {
        report(e->f, at, e->fn->name, "R17", 1, "empty %s: only " GAME_OLDER " shows it, so the braces need the comment `// %s; " GAME_OLDER ", line %d: ...`", what, NOTHING_UNDER, o->line);
    } else {
        report(e->f, at, e->fn->name, "R17", 0, "empty %s: only " GAME_OLDER " shows it, on its line %d%s%s", what, o->line, *o->weaker ? "; weaker: " : "", o->weaker);
    }
}

// An accepted place counts only as long as the function matches with it and has other instructions without it.
static void judge_accepted(const Empty *e, const Built *b, const Built *without, const char *trouble)
{
    const char *name = e->fn->name, *in = "config/accepted.csv has it";
    if (trouble || !b) {
        report(e->f, e->line, name, "R17", 1, "%s: %s, but %s", e->accepted, in, trouble ? trouble : "match has nothing on this function, so nothing shows it");
    } else if (!b->matches) {
        report(e->f, e->line, name, "R17", 1, "%s: %s, but the function doesn't match with it", e->accepted, in);
    } else if (!without) {
        report(e->f, e->line, name, "R17", 1, "%s: %s, but without it the file doesn't compile, so nothing shows it", e->accepted, in);
    } else if (without->matches || same_code(b, without)) {
        report(e->f, e->line, name, "R17", 1, "%s: %s, but the instructions are the same without it, so nothing shows it", e->accepted, in);
    } else {
        report(e->f, e->line, name, "R17", 0, "%s: accepted in config/accepted.csv; the function matches with it, and without it the instructions differ", e->accepted);
    }
}

// other: what the two other ways to write it give
static void judge(const Empty *e, const Built *b, const Built *const *other, const char *trouble)
{
    if (e->accepted) {
        judge_accepted(e, b, other[0], trouble);
        return;
    }
    if (keeps_all && b && b->matches) {
        if (!e->noted) {
            report(e->f, e->line, e->fn->name, "R17", 1, "empty if: the function matches with it, but the braces need the comment `// %s`", NOTHING_UNDER);
        }
        if (e->kind == E_BOTH && !e->else_noted) {
            report(e->f, e->else_line, e->fn->name, "R17", 1, "empty else: the function matches with it, but the braces need the comment `// %s`", NOTHING_UNDER);
        }
        return;
    }
    int at = 0, line = 0, held = 0, same = b && other[0] && same_code(b, other[0]), idle = b && other[1] && same_code(b, other[1]);
    const char *name = e->fn->name, *why = trouble ? trouble : "it can't be shown, because match has nothing on this function: see what it says about the file";
    if (b && e->kind == E_CODE && same) {
        why = "`if (!(...))` around the else's code gives the same instructions, so nothing in the original shows an empty branch";
    } else if (b && e->kind == E_CODE && idle) {
        why = keepf("`%s;` under it gives the same instructions, so nothing in the original shows an empty branch", e->jump);
    } else if (b) {
        why = not_shown(e, b, &at, &line, &held);
    }
    if (!why && !other[0]) {
        why = "it can't be shown: written another way the file doesn't compile";
    } else if (!why && e->kind == E_ALONE && !same) {
        why = "the last part of its test leaves no instructions, so nothing in the original shows that part";
    }
    int named = 0, else_named = 0;
    Older *there = why ? find_older(name, "if", e->cond, e->ncond, e->noted, &named) : NULL;
    if (there) {
        report_older(e, e->line, "if", there, named, b);
    } else if (why) {
        report(e->f, e->line, name, "R17", 1, "empty if: %s", why);
    } else if (!e->noted) {
        report(e->f, e->line, name, "R17", 1, "empty if: the original has this test at +0x%x, its line %d, but the braces need the comment `// %s`", at, line, NOTHING_UNDER);
    } else {
        report(e->f, e->line, name, "R17", 0, "empty if: the original has this test at +0x%x, its line %d, and %s under it%s%s%s", at, line,
               held ? "a statement that left no code" : "no code", idle ? "; `" : "", idle ? e->jump : "", idle ? ";` there gives the same code" : "");
    }
    if (e->kind == E_BOTH) {
        there = same && !why ? find_older(name, "else", e->cond, e->ncond, e->else_noted, &else_named) : NULL;
        if (there) {
            report_older(e, e->else_line, "else", there, else_named, b);
        } else if (why) {
            report(e->f, e->else_line, name, "R17", 1, "empty else: nothing shows the if it belongs to");
        } else if (same) {
            report(e->f, e->else_line, name, "R17", 1, "empty else: the code is the same without it");
        } else if (!e->else_noted) {
            report(e->f, e->else_line, name, "R17", 1, "empty else: without it the test would leave nothing, so it is the original's, but the braces need the comment `// %s`", NOTHING_UNDER);
        } else {
            report(e->f, e->else_line, name, "R17", 0, "empty else: without it the test would leave nothing");
        }
    }
}

static int cmp_edit(const void *a, const void *b)
{
    const Edit *x = a, *y = b;
    return x->from < y->from ? -1 : x->from > y->from;
}

static void make_folders(char *path)
{
    for (char *p = path + 1; (p = strchr(p, '/')); p++) {
        *p = 0;
        mkdir(path, 0755);
        *p = '/';
    }
}

typedef struct {
    const Empty *e;
    int way;                                                 // which of its edits
    int nth;                                                 // among those of its function
    const Built *built;
} Variant;

// Write the files with the edits of these variants into `to`, with links to the folder's headers.
static void write_variants(const char *folder, const char *to, const Variant *const *v, int n)
{
    const char **list = NULL;
    int count = 0;
    list_headers(folder, &list, &count);
    for (int i = 0; i < count; i++) {
        char *path = strdup(keepf("%s/%s", to, list[i]));
        make_folders(path);
        if (symlink(keepf("%s/%s", folder, list[i]), path)) {
            die("can't write %s", path);
        }
        free(path);
    }
    free(list);
    for (int i = 0, end; i < n; i = end) {
        Edit *edit = NULL;
        int nedit = 0;
        for (end = i; end < n && v[end]->e->f == v[i]->e->f; end++) {
            for (int k = 0; k < v[end]->e->nedit[v[end]->way]; k++) {
                GROW(edit, nedit);
                edit[nedit++] = v[end]->e->edit[v[end]->way][k];
            }
        }
        qsort(edit, (size_t) nedit, sizeof *edit, cmp_edit);
        char *path = strdup(keepf("%s/%s", to, v[i]->e->f->name));
        make_folders(path);
        unlink(path);                                        // for a header this is a link, and the file behind it must stay as it is
        FILE *out = fopen(path, "wb");
        const char *p = v[i]->e->f->text;
        if (!out) {
            die("can't write %s", path);
        }
        for (int k = 0; k < nedit; k++) {
            fwrite(p, 1, (size_t) (edit[k].from - p), out);
            fputs(edit[k].text, out);
            p = edit[k].to;
        }
        fputs(p, out);
        if (fclose(out)) {
            die("can't write %s", path);
        }
        free(path);
        free(edit);
    }
    for (int i = 0; i < n; i++) {                            // what is compiled for a header's function
        char *path = strdup(keepf("%s/%s", to, v[i]->e->unit));
        make_folders(path);
        if (access(path, F_OK) && symlink(keepf("%s/%s", folder, v[i]->e->unit), path)) {
            die("can't write %s", path);
        }
        free(path);
    }
}

static void remove_folder(const char *path)                  // one that write_variants made
{
    DIR *d = opendir(path);
    for (struct dirent *en; d && (en = readdir(d));) {
        if (strcmp(en->d_name, ".") && strcmp(en->d_name, "..")) {
            const char *in = keepf("%s/%s", path, en->d_name);
            if (unlink(in)) {
                remove_folder(in);
            }
        }
    }
    if (d) {
        closedir(d);
    }
    rmdir(path);
}

static void check_empties(const char *folder)
{
    const char **name = xalloc((size_t) (2 * nempty + 1) * sizeof *name);
    Variant *all = xalloc((size_t) (2 * nempty + 1) * sizeof *all);
    const Variant **chosen = xalloc((size_t) (2 * nempty + 1) * sizeof *chosen);
    Build build[80] = {{0}};
    int n = 0, nall = 0, turns = 0;
    for (int i = 0; i < nempty; i++) {
        if (empty[i].f->asked) {
            if (!n || name[n - 1] != empty[i].fn->name) {
                name[n++] = empty[i].fn->name;
            }
            for (int way = 0; way < 2; way++) {
                int nth = nall && all[nall - 1].e->fn == empty[i].fn ? all[nall - 1].nth + 1 : 0;
                if (empty[i].nedit[way]) {
                    all[nall++] = (Variant) {&empty[i], way, nth, NULL};
                    turns = nth + 1 > turns ? nth + 1 : turns;
                }
            }
        }
    }
    Build real = n ? build_functions(folder, name, n) : (Build) {0};
    for (int turn = 0; turn < turns && turn < 80 && real.n; turn++) {                  // one change in each function at a time
        char to[] = "/tmp/hh-rules.XXXXXX";
        n = 0;
        for (int i = 0; i < nall; i++) {
            if (all[i].nth == turn && find_built(&real, all[i].e->unit, all[i].e->fn->name)) {
                chosen[n] = &all[i];
                name[n++] = all[i].e->fn->name;
            }
        }
        if (!n) {
            continue;
        }
        if (!mkdtemp(to)) {
            die("can't make a folder in /tmp");
        }
        write_variants(folder, to, chosen, n);
        build[turn] = build_functions(to, name, n);
        remove_folder(to);
        for (int i = 0; i < nall; i++) {
            if (all[i].nth == turn) {
                all[i].built = find_built(&build[turn], all[i].e->unit, all[i].e->fn->name);
            }
        }
    }
    for (int i = 0, k = 0; i < nempty; i++) {
        const Built *other[2] = {NULL, NULL};
        for (; k < nall && all[k].e == &empty[i]; k++) {
            other[all[k].way] = all[k].built;
        }
        if (empty[i].f->asked) {
            judge(&empty[i], find_built(&real, empty[i].unit, empty[i].fn->name), other, real.trouble);
        }
    }
    for (int turn = 0; turn < 80; turn++) {
        free_build(&build[turn]);
    }
    free_build(&real);
    free(name);
    free(all);
    free(chosen);
    nempty = 0;
}

static void parse_with_headers(File *f, int shared_headers)
{
    if (f->is_parsed) {
        return;
    }
    f->is_parsed = 1;
    for (int i = 0; i < f->ninclude; i++) {
        int k = find_header(f, i);
        if (k >= shared_headers) {
            parse_with_headers(&file[k - shared_headers], shared_headers);
        }
    }
    parse_file(f);
    if (f->is_header) {
        header[shared_headers + (f - file)] = *f;
    }
}

// Check the files in `folder`: all of them, or those named.
static void check_folder(const char *folder, char **only, int nonly, int marks)
{
    const char **list = NULL;
    int n = 0, headers = 0, shared_headers = nheader;
    list_headers(folder, &list, &n);
    headers = n;
    list_files(folder, "", ".c", &list, &n);
    if (headers) {
        qsort(list, (size_t) headers, sizeof *list, cmp_name);
    }
    if (n > headers) {
        qsort(list + headers, (size_t) (n - headers), sizeof *list, cmp_name);
    }
    for (int i = 0; i < nonly; i++) {
        int found = 0;
        for (int k = 0; k < n; k++) {
            found |= !strcmp(list[k], only[i]);
        }
        if (!found) {
            die("%s is not in %s", only[i], folder);
        }
    }
    file = xalloc((size_t) (n + 1) * sizeof *file);
    nfile = n;
    char *toolchain = marks ? NULL : read_file(hh_path("config/toolchain.json"), NULL);
    has_folders = toolchain && strstr(toolchain, "\"projects\"");
    char *cc = toolchain ? strstr(toolchain, "\"cc\"") : NULL;
    if (cc) {                                                // that line alone: every release has the assembler or the preprocessor of gcc2.9
        cc = keepf("%.*s", (int) strcspn(cc, "\n"), cc);
        // SN's 2.95.3 keeps everything as well: without the part that can't be reached ShowSplashScreen (XGRA) is 215 instructions short
        keeps_all = (strstr(cc, "gcc2.9-") || strstr(cc, "gcc2.95.3-")) && strstr(toolchain, "-O0");
    }
    load_accepted(marks ? keepf("%s/accepted.csv", folder) : hh_path("config/accepted.csv"));
    load_inlines(marks ? folder : hh_path("config"));
    load_older(marks ? keepf("%s/older-tests.csv", folder) : hh_path("config/older-tests.csv"));                       // marks: an example
    for (int i = 0; i < n; i++) {
        int asked = !nonly;
        for (int k = 0; k < nonly; k++) {
            asked |= !strcmp(list[i], only[k]);
        }
        file[i] = open_file(folder, list[i], i < headers, asked);
        file[i].is_local = 1;
        if (marks) {
            take_marks(&file[i]);
        }
        tokenize(&file[i]);
        if (i < headers) {
            GROW(header, nheader);
            header[nheader++] = file[i];
        }
    }
    for (int i = 0; i < n; i++) {
        file[i].seen = xalloc((size_t) nheader + 1);
        file[i].missing = reach(&file[i], file[i].seen);
    }
    for (int i = headers; i < n; i++) {                      // a header is read after what its includer has before it
        for (int h = 0; h < headers; h++) {
            for (int k = 0; file[i].seen[shared_headers + h] && k < nheader; k++) {
                file[h].seen[k] |= file[i].seen[k];
            }
            file[h].asked |= file[i].asked && file[i].seen[shared_headers + h];
        }
    }
    for (int h = 0; h < headers; h++) {
        file[h].seen[shared_headers + h] = 0;
        header[shared_headers + h] = file[h];
    }
    for (int i = headers; i < n + headers; i++) {            // the headers in the order of the includes, then those nobody includes
        parse_with_headers(&file[i % n], shared_headers);
    }
    for (int i = 0; i < n; i++) {
        check_file(&file[i]);
    }
    check_empties(folder);
    for (int i = 0; i < nolder; i++) {                       // an entry that nothing needs would let something else through later
        for (int k = 0; k < n && !older[i].used; k++) {
            for (int m = 0; file[k].asked && m < file[k].nfunc; m++) {
                const Function *fn = &file[k].func[m];
                if (!strcmp(fn->name, older[i].function)) {
                    report(&file[k], fn->line, fn->name, "R17", 1, "older-tests.csv has the %s of " GAME_OLDER ", line %d (%s) for this function, and nothing here needs it", older[i].what, older[i].line, older[i].condition);
                    older[i].used = 1;
                    break;
                }
            }
        }
    }
    for (int i = 0; i < naccepted; i++) {
        for (int k = 0; k < n && !accepted[i].used; k++) {
            for (int m = 0; file[k].asked && m < file[k].nfunc; m++) {
                const Function *fn = &file[k].func[m];
                if (!strcmp(fn->name, accepted[i].function)) {
                    report(&file[k], fn->line, fn->name, "R17", 1, "config/accepted.csv has \"%s\" of this function (%s), and nothing here needs it", accepted[i].form, accepted[i].text);
                    accepted[i].used = 1;
                    break;
                }
            }
        }
    }
    nheader = shared_headers;
}

static int cmp_finding(const void *a, const void *b)
{
    const Finding *x = a, *y = b;
    int c = strcmp(x->file, y->file);
    return c ? c : x->line != y->line ? x->line - y->line : strcmp(x->rule, y->rule);
}

static void print_finding(const char *folder, const Finding *x)
{
    printf("%s/%s:%d: %s: %s %s %s\n", folder, x->file, x->line, x->function, x->rule, x->match ? "[match]" : "advisory", x->text);
}

// Every example must give exactly the findings its marks ask for.
static int test(void)
{
    const char *top = hh_shared("tools/tests/rules");
    const char **list = NULL;
    int n = 0, bad = 0, wanted = 0, folders = 0, functions = 0, clean = 0;
    DIR *dir = opendir(top);
    for (struct dirent *en; dir && (en = readdir(dir));) {
        if (en->d_name[0] != '.' && !strchr(en->d_name, '.')) {
            GROW(list, n);
            list[n++] = keepf("%s", en->d_name);
        }
    }
    if (!n) {
        die("no examples in %s", top);
    }
    qsort(list, (size_t) n, sizeof *list, cmp_name);
    for (int i = 0; i < n; i++) {
        nfinding = nexpected = 0;
        finding = NULL;
        expected = NULL;
        check_folder(keepf("%s/%s", top, list[i]), NULL, 0, 1);
        folders++;
        for (int k = 0; k < nfile; k++) {
            functions += file[k].nfunc;
        }
        for (int k = 0; k < nfinding; k++) {
            int asked = 0;
            for (int m = 0; m < nexpected; m++) {
                if (expected[m].file == finding[k].file && expected[m].line == finding[k].line && expected[m].match == finding[k].match && !strcmp(expected[m].rule, finding[k].rule)) {
                    expected[m].seen = asked = 1;
                }
            }
            if (!asked) {
                printf("not expected: ");
                print_finding(keepf("tools/tests/rules/%s", list[i]), &finding[k]);
                bad++;
            }
        }
        for (int m = 0; m < nexpected; m++) {
            wanted++;
            if (!expected[m].seen) {
                printf("missed: tools/tests/rules/%s/%s:%d: %s %s\n", list[i], expected[m].file, expected[m].line, expected[m].rule, expected[m].match ? "[match]" : "advisory");
                bad++;
            }
        }
        clean += !nexpected;
    }
    printf("%d planted findings and %d functions in %d folders (%d of them must give nothing): %s\n", wanted, functions, folders, clean, bad ? "FAILED" : "all as expected");
    return bad != 0;
}

int main(int argc, char **argv)
{
    const char *env = getenv("HH_SRC"), *src = env && *env ? env : "src";
    if (argc > 1 && argv[1][0] == '-' && strcmp(argv[1], "--test")) {
        printf("rules [FILE.c ...] | rules --test\n");
        return 2;
    }
    if (!elf_open(&game, game_exe())) {
        die("%s", elf_error);
    }
    if (!debug_load(&debug, &game)) {
        die("the executable has no debug info");
    }
    own_debug = &debug;
    recorded = hh_table("functions", &nrecorded);
    variable = hh_table("variables", &nvariable);
    load_headers(hh_path("include"));
    index_types();
    if (argc > 1 && !strcmp(argv[1], "--test")) {
        return test();
    }
    size_t skip = strlen(src);
    for (int i = 1; i < argc; i++) {                         // "src\\ai\\ai_cmn.c", "src/ai/ai_cmn.c" and "ai/ai_cmn.c" are the same file
        for (char *p = argv[i]; *p; p++) {
            *p = *p == '\\' ? '/' : *p;
        }
        char *in = strstr(argv[i], keepf("%s/", src));
        if (in && (in == argv[i] || in[-1] == '/') && access(hh_path(keepf("%s/%s", src, argv[i])), F_OK)) {               // main/src/cycle.c has a src/ of its own
            argv[i] = in + skip + 1;
        }
    }
    check_folder(hh_path(src), argv + 1, argc - 1, 0);
    if (nfinding) {
        qsort(finding, (size_t) nfinding, sizeof *finding, cmp_finding);
    }
    int match = 0, files = 0, functions = 0, blocked = 0;
    char names[1500] = "";
    for (int i = 0; i < nfinding; i++) {
        print_finding(src, &finding[i]);
        match += finding[i].match;
    }
    for (int i = 0; i < nfile; i++) {
        files += file[i].asked;
        for (int k = 0; file[i].asked && k < file[i].nfunc; k++) {
            int pending = 0;
            functions++;
            for (int m = 0; m < nfinding; m++) {
                pending |= finding[m].match && finding[m].file == file[i].name && finding[m].function == file[i].func[k].name;
            }
            blocked += pending;
            if (pending && strlen(names) < 1300) {
                snprintf(names + strlen(names), sizeof names - strlen(names), "%s%s", *names ? ", " : "", file[i].func[k].name);
            }
        }
    }
    printf("%d file%s, %d function%s: %d [match] finding%s, %d advisory\n", files, files == 1 ? "" : "s", functions, functions == 1 ? "" : "s", match, match == 1 ? "" : "s", nfinding - match);
    if (blocked) {
        printf("not matched under the rules: %s%s\n", names, strlen(names) >= 1300 ? ", ..." : "");
    }
    return match != 0;
}
