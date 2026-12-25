// draft_debug.h -- types, functions, variables, source lines and scopes from the debug records

#ifndef DRAFT_DEBUG_H
#define DRAFT_DEBUG_H

#include "draft_base.h"

enum { T_VOID, T_INT, T_FLOAT, T_PTR, T_ARRAY, T_STRUCT, T_UNION, T_ENUM, T_FUNC, T_CONST, T_VOLATILE, T_ALIAS, T_XREF };

typedef struct Type Type;

typedef struct {
    const char *name;
    Type *type;
    int off, bits;                // both in bits
} Member;

typedef struct {
    const char *name;
    int value;
} Enumerator;

struct Type {
    u8 kind;
    bool uns, is_tag, known;
    int size;                     // of T_INT and T_FLOAT, and of a struct or union
    int count;                    // of an array
    Type *sub;
    Member *m;
    int nm, cm;
    Enumerator *e;
    int ne, ce;
    const char *name;             // typedef name, tag or basic type
    char xkind;                   // of T_XREF
};

typedef struct {
    const char *name;
    Type *type;
    int slot;                     // from the debug record; counts from the top of the frame
    int reg;                      // register number, or -1
    u32 lo, hi;                   // the addresses where it is in scope
    int block;                    // index of the lexical block, 0 for the function's own
    bool used;
    int order;                    // among the function's locals and statics
    int arg;                      // of a parameter: the register it arrives in, 32 more for a floating-point one
    int home;                     // the stack slot of a parameter that lives in a register, or -1
    bool hidden;                  // the pointer through which a structure parameter arrives has a record of its own
    const char *init;             // an array or structure filled from a constant where it is declared
    bool touched;                 // an instruction reads or writes it
} Local;

typedef struct Var {
    const char *name;
    Type *type;
    u32 addr, size;
    bool is_static;
    struct Func *in;              // a static declared inside this function
    int file;
    bool used;
    int block, order;             // of a static inside a function
    bool early;                   // named by an initialiser before its own definition
    int after;                    // how many functions its record follows
    int place;                    // its number among the file's variables, in the order of the records
    bool valued;                  // its record says that it has an initial value
    bool first;                   // its type has no name, so it is defined before everything that names it
    bool open;                    // a table of the file declared as x[]: its record has no size (ar1;0;-1)
} Var;

typedef struct {
    u32 addr;
    int line, order;              // order: among the records; the last of several at one address counts
} Line;

typedef struct {
    u32 lo, hi;
    int parent;
    bool open;                    // printed already
    bool lost;                    // no code uses its variables
} Scope;

typedef struct Func {
    const char *name;
    u32 addr, size;
    bool reordered;               // its variables are declared in another order than the recorded one
    bool undeclared;              // the file being written calls it without a prototype
    bool is_static, unknown_args, varargs, is_library, no_proto;
    Type *ret;
    Local *p, *l;
    int np, cp, nl, cl;
    Var **s;                      // statics declared inside it
    int ns, cs;
    Scope *b;
    int nb, cb;
    Scope *mark;                  // the blocks that the compiler marked
    int nmark, cmark;
    int *marked_l, *marked_s;     // the mark that follows each variable in the records, or 0
    int marked_nl, marked_ns;
    int file;
    int split;                    // variables recorded before the first inner block: its own, or the function's?
    int n_order;
    bool is_inline;
    const char *header;           // the header that defines it, under src/, or NULL
    int header_line;
} Func;

typedef struct {
    const char *name, *spelled;   // under src/, and in the records of the file that included it
} Include;

typedef struct {
    const char *name;
    u32 addr;
    Type **types;                 // by stab type number
    int nt, ct;
    Type **named;                 // every named type in the order defined
    int nn, cn;
    Func **f;
    int nf, cf;
    Var **v;
    int nv, cv;
    Line *line;
    int nl, cl;
    Include *inc;                 // the headers with inline functions, in the order of the records
    int ni, ci;
    int inlines;                  // does it have inline functions?  0: not looked yet, 1: no, 2: yes
} File;

static File *files;
static int n_files, c_files;
static Func **funcs;
static int n_funcs, c_funcs;
static Var **vars;
static int n_vars, c_vars;

static Type type_void = { .kind = T_VOID, .name = "void", .known = true };
static Type type_int = { .kind = T_INT, .size = 4, .name = "int", .known = true };
static Type type_uint = { .kind = T_INT, .size = 4, .uns = true, .name = "unsigned int", .known = true };
static Type type_long = { .kind = T_INT, .size = 8, .name = "long", .known = true };
static Type type_ulong = { .kind = T_INT, .size = 8, .uns = true, .name = "unsigned long", .known = true };
static Type type_char = { .kind = T_INT, .size = 1, .name = "char", .known = true };
static Type type_uchar = { .kind = T_INT, .size = 1, .uns = true, .name = "unsigned char", .known = true };
static Type type_short = { .kind = T_INT, .size = 2, .name = "short", .known = true };
static Type type_ushort = { .kind = T_INT, .size = 2, .uns = true, .name = "unsigned short", .known = true };
static Type type_quad = { .kind = T_INT, .size = 16, .uns = true, .name = "u_long128", .known = true };
static Type type_float = { .kind = T_FLOAT, .size = 4, .name = "float", .known = true };
static Type type_double = { .kind = T_FLOAT, .size = 8, .name = "double", .known = true };

static Type *new_type(int kind, Type *sub)
{
    Type *t = NEW(Type);

    t->kind = kind;
    t->sub = sub;
    t->known = true;
    return t;
}

static Type *pointer_to(Type *t)
{
    return new_type(T_PTR, t);
}

// ---------------------------------------------------------------- tags and typedefs of all files

typedef struct {
    const char *name;
    Type *type;
    bool tag;
} Named;

static Named *names;
static int n_names, c_names;

static Type *find_named(const char *name, bool tag)
{
    for (int i = 0; i < n_names; i++) {
        if (names[i].tag == tag && eq(names[i].name, name)) {
            return names[i].type;
        }
    }
    return NULL;
}

// The type itself, behind typedef names, const and volatile
static Type *strip(Type *t)
{
    while (t) {
        if (t->kind == T_ALIAS || t->kind == T_CONST || t->kind == T_VOLATILE) {
            t = t->sub;
        } else if (t->kind == T_XREF) {
            Type *r = find_named(t->name, true);
            if (!r || r == t) {
                return t;
            }
            t = r;
        } else {
            return t;
        }
    }
    return &type_void;
}

static int own_align(Type *t)                              // of an element: game_alignment, through arrays and typedefs
{
    for (; t; t = t->sub) {
        if (t->name && game_alignment(t->name)) {
            return game_alignment(t->name);
        }
        if (t->kind != T_ALIAS && t->kind != T_ARRAY) {
            break;
        }
    }
    return 1;
}

static int size_of(Type *t)
{
    t = strip(t);
    switch (t->kind) {
    case T_INT: case T_FLOAT: case T_STRUCT: case T_UNION:
        return t->size;
    case T_PTR: case T_ENUM:
        return 4;
    case T_ARRAY:
        return old_compiler ? t->count * size_of(t->sub) : (t->count * size_of(t->sub) + own_align(t->sub) - 1) / own_align(t->sub) * own_align(t->sub);
    }
    return 0;
}

static bool is_ptr(Type *t) { return t && strip(t)->kind == T_PTR; }
static bool is_array(Type *t) { return t && strip(t)->kind == T_ARRAY; }
static bool is_struct(Type *t) { return t && (strip(t)->kind == T_STRUCT || strip(t)->kind == T_UNION); }
static bool is_float(Type *t) { return t && strip(t)->kind == T_FLOAT; }
static bool is_enum(Type *t) { return t && strip(t)->kind == T_ENUM; }
static bool is_void(Type *t) { return !t || strip(t)->kind == T_VOID; }
static Type *target(Type *t) { return strip(t)->sub; }

static bool enum_is_unsigned(Type *t)
{
    t = strip(t);
    for (int i = 0; i < t->ne; i++) {
        if (t->e[i].value < 0) {
            return false;
        }
    }
    return true;
}

static bool same_type(Type *a, Type *b)
{
    for (;;) {
        a = strip(a);
        b = strip(b);
        if (a == b) {
            return true;
        }
        if (a->kind != b->kind) {
            return false;
        }
        switch (a->kind) {
        case T_INT: case T_FLOAT:
            return a->size == b->size && a->uns == b->uns && (a->size != 1 || !eq(a->name, "signed char") == !eq(b->name, "signed char"));
        case T_VOID:
            return true;
        case T_PTR: case T_ARRAY: case T_FUNC:
            a = a->sub;
            b = b->sub;
            continue;
        case T_ENUM:
            return a->ne == b->ne && (!a->ne || eq(a->e[0].name, b->e[0].name));
        case T_STRUCT: case T_UNION:
            return a->size == b->size && a->nm == b->nm && (!a->nm || (eq(a->m[0].name, b->m[0].name) && eq(a->m[a->nm - 1].name, b->m[b->nm - 1].name)));
        case T_XREF:
            return eq(a->name, b->name);
        }
        return false;
    }
}

// ---------------------------------------------------------------- C spelling of a declaration

static int outer_kind(Type *t)
{
    while (t->kind == T_ALIAS && !t->name) {
        t = t->sub;
    }
    return t->name && t->kind != T_XREF ? -1 : t->kind;
}

static int natural_align(Type *t)
{
    int most = own_align(t);

    if (most > 1) {
        return most;
    }
    t = strip(t);
    if (t->kind == T_ARRAY) {
        return natural_align(t->sub);
    }
    if (t->kind != T_STRUCT && t->kind != T_UNION) {
        return size_of(t) ? size_of(t) : 1;
    }
    for (int i = 0; i < t->nm; i++) {
        int a = natural_align(t->m[i].type);
        most = a > most ? a : most;
    }
    return most;
}

// A member further on than its type asks for: the type had an alignment of its own
static const char *alignment(Type *s, int i)
{
    int end = i ? (s->m[i - 1].off + s->m[i - 1].bits + 7) / 8 : 0, off = s->m[i].off / 8, a = natural_align(s->m[i].type);

    if (s->kind != T_STRUCT || s->m[i].off % 8 || (end + a - 1) / a * a >= off) {
        return "";
    }
    while (a < 128 && (end + a - 1) / a * a < off) {
        a *= 2;
    }
    return (end + a - 1) / a * a == off ? fmt(" __attribute__((aligned(%d)))", a) : "";
}

static char *declare(Type *t, const char *name)
{
    const char *gap = name[0] && name[0] != '[' ? " " : "";

    if (!t) {
        return fmt("void%s%s", gap, name);
    }
    if (t->name && t->kind != T_XREF) {
        if (eq(t->name, "__builtin_va_list") || eq(t->name, "__gnuc_va_list")) {
            return fmt("void *%s", name);
        }
        if (t->is_tag) {
            int k = strip(t)->kind;
            return fmt("%s %s%s%s", k == T_UNION ? "union" : k == T_ENUM ? "enum" : "struct", t->name, gap, name);
        }
        return fmt("%s%s%s", t->name, gap, name);
    }
    switch (t->kind) {
    case T_ALIAS:
        return declare(t->sub, name);
    case T_CONST: case T_VOLATILE: {
        const char *w = t->kind == T_CONST ? "const" : "volatile";
        if (name[0] == '*' || outer_kind(t->sub) == T_PTR) {
            return declare(t->sub, fmt("%s%s%s", w, gap, name));
        }
        return fmt("%s %s", w, declare(t->sub, name));
    }
    case T_XREF:
        return fmt("%s %s%s%s", t->xkind == 's' ? "struct" : t->xkind == 'u' ? "union" : "enum", t->name, gap, name);
    case T_PTR: {
        int k = outer_kind(t->sub);
        return declare(t->sub, k == T_FUNC || k == T_ARRAY ? fmt("(*%s)", name) : fmt("*%s", name));
    }
    case T_FUNC:
        return declare(t->sub, fmt("%s()", name));
    case T_ARRAY:
        return declare(t->sub, t->count ? fmt("%s[%d]", name, t->count) : fmt("%s[]", name));
    case T_STRUCT: case T_UNION: {
        char *s = fmt("%s { ", t->kind == T_STRUCT ? "struct" : "union");
        if (t->nm > 3) {
            s = fmt("%s {\n", t->kind == T_STRUCT ? "struct" : "union");
            for (int i = 0; i < t->nm; i++) {
                s = fmt("%s%-52s// 0x%X\n", s, fmt("    %s%s;", declare(t->m[i].type, t->m[i].name), alignment(t, i)), t->m[i].off / 8);
            }
            return fmt("%s}%s%s", s, gap, name);
        }
        for (int i = 0; i < t->nm; i++) {
            s = fmt("%s%s%s; ", s, declare(t->m[i].type, t->m[i].name), alignment(t, i));
        }
        return fmt("%s}%s%s", s, gap, name);
    }
    case T_INT:                                            // a bare range is the 128-bit integer
        return fmt("u_long128%s%s", gap, name);
    case T_ENUM: {
        char *s = "enum { ";
        for (int i = 0; i < t->ne; i++) {
            s = fmt("%s%s = %d%s", s, t->e[i].name, t->e[i].value, i + 1 < t->ne ? ", " : " ");
        }
        return fmt("%s}%s%s", s, gap, name);
    }
    }
    return fmt("void%s%s", gap, name);
}

// ---------------------------------------------------------------- stab types

static File *cur_file;
static bool stab_bad;

static Type *type_number(int n)
{
    File *f = cur_file;

    while (n >= f->ct) {
        int c = f->ct ? f->ct * 2 : 2048;
        Type **p = mem(sizeof(*p) * c);
        if (f->nt) {
            memcpy(p, f->types, sizeof(*p) * f->nt);
        }
        f->types = p;
        f->ct = c;
    }
    if (n >= f->nt) {
        f->nt = n + 1;
    }
    if (!f->types[n]) {
        f->types[n] = NEW(Type);
        f->types[n]->kind = T_ALIAS;
        f->types[n]->sub = NULL;
    }
    return f->types[n];
}

static i64 stab_number(const char **s)
{
    char *end;
    const char *p = *s;
    int base = (p[0] == '0' && isdigit((u8) p[1])) ? 8 : 10;
    i64 v = p[0] == '-' ? strtoll(p, &end, 10) : (i64) strtoull(p, &end, base);

    *s = end;
    return v;
}

static Type *stab_type(const char **s)
{
    char c = **s;
    Type *t;

    if (isdigit((u8) c)) {
        int n = strtol(*s, (char **) s, 10);
        t = type_number(n);
        if (**s == '=') {
            ++*s;
            Type *def = stab_type(s);
            if (!def) {
                return NULL;
            }
            if (def == t) {
                t->kind = T_VOID;
            } else if (def->name || def->kind == T_ALIAS) {
                t->kind = T_ALIAS;
                t->sub = def;
            } else {
                const char *name = t->name;
                bool tag = t->is_tag;
                *t = *def;
                t->name = name ? name : def->name;
                t->is_tag = name ? tag : def->is_tag;
            }
            t->known = true;
        }
        return t;
    }
    switch (c) {
    case '@':
        *s = strchr(*s, ';') + 1;
        return stab_type(s);
    case 'r':
        for (int i = 0; i < 3; i++) {
            *s = strchr(*s, ';');
            if (!*s) {
                stab_bad = true;
                *s = "";
                return NULL;
            }
            ++*s;
        }
        t = new_type(T_INT, NULL);
        t->size = 16;
        t->uns = true;
        return t;
    case '*': case '&': case 'f': case 'k': case 'B':
        ++*s;
        t = stab_type(s);
        return t ? new_type(c == 'f' ? T_FUNC : c == 'k' ? T_CONST : c == 'B' ? T_VOLATILE : T_PTR, t) : NULL;
    case 'x': {
        const char *e = strchr(*s, ':');
        t = new_type(T_XREF, NULL);
        t->xkind = (*s)[1];
        t->name = dupn(*s + 2, e - *s - 2);
        *s = e + 1;
        return t;
    }
    case 'a': {
        i64 lo, hi;
        *s += 2;
        stab_type(s);
        ++*s;
        lo = stab_number(s);
        ++*s;
        hi = stab_number(s);
        ++*s;
        t = new_type(T_ARRAY, stab_type(s));
        t->count = hi == 0xFFFFFFFFLL ? 0 : hi - lo + 1;
        return t;
    }
    case 'e':
        t = new_type(T_ENUM, NULL);
        ++*s;
        while (**s && **s != ';') {
            const char *e = strchr(*s, ':');
            GROW(t->e, t->ne, t->ce);
            t->e[t->ne].name = dupn(*s, e - *s);
            *s = e + 1;
            t->e[t->ne++].value = strtol(*s, (char **) s, 10);
            ++*s;
        }
        ++*s;
        return t;
    case 's': case 'u':
        t = new_type(c == 's' ? T_STRUCT : T_UNION, NULL);
        ++*s;
        t->size = strtol(*s, (char **) s, 10);
        while (**s && **s != ';') {
            const char *e = strchr(*s, ':');
            Member m;
            m.name = dupn(*s, e - *s);
            *s = e + 1;
            m.type = stab_type(s);
            if (!m.type || **s != ',') {
                stab_bad = true;
                return NULL;
            }
            ++*s;
            m.off = strtol(*s, (char **) s, 10);
            ++*s;
            m.bits = strtol(*s, (char **) s, 10);
            ++*s;
            GROW(t->m, t->nm, t->cm);
            t->m[t->nm++] = m;
        }
        ++*s;
        return t;
    }
    stab_bad = true;
    return NULL;
}

static const struct { const char *name, *shown; int size; bool uns, flt; } basic[] = {
    { "int", "int", 4, false, false }, { "char", "char", 1, false, false }, { "long int", "long", 8, false, false },
    { "unsigned int", "unsigned int", 4, true, false }, { "long unsigned int", "unsigned long", 8, true, false },
    { "long long int", "long long", 8, false, false }, { "long long unsigned int", "unsigned long long", 8, true, false },
    { "short int", "short", 2, false, false }, { "short unsigned int", "unsigned short", 2, true, false },
    { "signed char", "signed char", 1, false, false }, { "unsigned char", "unsigned char", 1, true, false },
    { "float", "float", 4, false, true }, { "double", "double", 8, false, true }, { "long double", "long double", 8, false, true },
};

static void define_type(const char *stab)
{
    const char *colon = strchr(stab, ':');
    const char *s = colon + 1;
    bool tag = false, type = false;
    char *name = dupn(stab, colon - stab);
    Type *t;

    for (; *s == 't' || *s == 'T'; s++) {
        tag |= *s == 'T';
        type |= *s == 't';
    }
    t = stab_type(&s);
    if (!t || !name[0] || name[0] == ' ') {
        return;
    }
    for (size_t i = 0; i < sizeof(basic) / sizeof(basic[0]); i++) {
        if (eq(basic[i].name, name)) {
            t->kind = basic[i].flt ? T_FLOAT : T_INT;
            t->size = basic[i].size;
            t->uns = basic[i].uns;
            t->name = basic[i].shown;
            return;
        }
    }
    if (eq(name, "long128") || eq(name, "u_long128")) {
        t->kind = T_INT;
        t->size = 16;
        t->uns = name[0] == 'u';
        t->name = NULL;
    }
    if (tag) {
        t->name = name;
        t->is_tag = true;
    } else if (type && !t->name) {
        t->name = name;
    } else {
        return;
    }
    if (type && tag) {
        t->is_tag = true;
    }
    GROW(cur_file->named, cur_file->nn, cur_file->cn);
    cur_file->named[cur_file->nn++] = t;
}

// ---------------------------------------------------------------- the records of one file

enum { N_GSYM = 0x20, N_FUN = 0x24, N_STSYM = 0x26, N_LCSYM = 0x28, N_RSYM = 0x40, N_SO = 0x64, N_SOL = 0x84, N_LSYM = 0x80, N_PSYM = 0xA0,
       N_LBRAC = 0xC0, N_RBRAC = 0xE0 };

static int by_line_addr(const void *a, const void *b)
{
    const Line *x = a, *y = b;

    return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : x->order - y->order;
}

static void add_var(Var *v)
{
    GROW(vars, n_vars, c_vars);
    vars[n_vars++] = v;
}

// The number that the draft uses for a register of the records: $f0 is 32
static int reg_number(u32 value)
{
    return value >= GAME_FIRST_FLOAT ? (int) value - GAME_FIRST_FLOAT + 32 : (int) value;
}

static void read_debug(void)
{
    Section *sec = section_named(".mdebug");
    const u8 *d = exe + sec->off, *h = d + 4;
    u32 base = sec->off;
    u32 sym = rd32(h + 32) - base, strs = rd32(h + 56) - base, nfd = rd32(h + 68), fds = rd32(h + 72) - base;

    for (u32 i = 0; i < nfd; i++) {
        const u8 *fd = d + fds + 72 * i;
        u32 adr = rd32(fd), rss = rd32(fd + 4), issb = rd32(fd + 8), isymb = rd32(fd + 16), csym = rd32(fd + 20);
        const char *text = (const char *) d + strs + issb;
        const char *folder = "", *src = text + rss;
        const char *joined = "";
        File *f;
        Func *cur = NULL;
        int open = -1, seen_l = 0, seen_s = 0;
        const char *header = NULL;

        for (u32 j = 0; j < csym; j++) {                   // only the studio's own files
            const u8 *r = d + sym + 12 * (isymb + j);
            u32 idx = rd32(r + 8) >> 12;
            if ((idx & 0xFFF00) == 0x8F300 && (idx & 0xFF) == N_SO && rd32(r) != 0xFFFFFFFF) {
                const char *s = text + rd32(r);
                if (s[0] && s[strlen(s) - 1] == '/') {
                    folder = s;
                } else if (s[0]) {
                    src = s;
                }
            }
        }
        src = game_source(folder, src);
        if (!src) {
            continue;
        }
        GROW(files, n_files, c_files);
        f = &files[n_files++];
        memset(f, 0, sizeof(*f));
        f->name = src;
        f->addr = adr;
        cur_file = f;
        for (u32 j = 0; j < csym; j++) {
            const u8 *r = d + sym + 12 * (isymb + j);
            u32 iss = rd32(r), value = rd32(r + 4), idx = rd32(r + 8) >> 12;
            const char *s = iss == 0xFFFFFFFF ? "" : text + iss, *colon, *p;
            int code = (idx & 0xFFF00) == 0x8F300 ? (int) (idx & 0xFF) : -1;
            char kind;

            if (code < 0) {
                if (strncmp(s, "$LM", 3) == 0 && idx != 0xFFFFF) { // SN's linker adds a second record without a line
                    GROW(f->line, f->nl, f->cl);
                    f->line[f->nl++] = (Line) { value, idx, f->nl };
                }
                continue;
            }
            if (s[0] && s[strlen(s) - 1] == '\\') {
                joined = fmt("%s%.*s", joined, (int) strlen(s) - 1, s);
                continue;
            }
            if (joined[0]) {
                s = fmt("%s%s", joined, s);
                joined = "";
            }
            if (code == N_SOL && s[0]) {                   // the file that the next function stands in
                const char *name = game_source(folder, s);
                header = name && !eq(name, f->name) ? name : NULL;
                bool known = !header;
                for (int k = 0; k < f->ni; k++) {
                    known |= header && eq(f->inc[k].name, header);
                }
                if (!known) {
                    GROW(f->inc, f->ni, f->ci);
                    f->inc[f->ni++] = (Include) { header, s };
                }
                continue;
            }
            if (code == N_LBRAC && cur) {
                GROW(cur->mark, cur->nmark, cur->cmark);
                cur->mark[cur->nmark] = (Scope) { value + adr, 0, open, false, false };
                cur->marked_l = realloc(cur->marked_l, sizeof(int) * (cur->nl + 1));
                cur->marked_s = realloc(cur->marked_s, sizeof(int) * (cur->ns + 1));
                for (int k = seen_l; k < cur->nl; k++) {
                    cur->marked_l[k] = cur->nmark + 1;
                }
                for (int k = seen_s; k < cur->ns; k++) {
                    cur->marked_s[k] = cur->nmark + 1;
                }
                cur->marked_nl = seen_l = cur->nl;
                cur->marked_ns = seen_s = cur->ns;
                open = cur->nmark++;
                continue;
            }
            if (code == N_RBRAC && cur) {
                if (open >= 0) {
                    cur->mark[open].hi = value + adr;
                    open = cur->mark[open].parent;
                }
                continue;
            }
            colon = strchr(s, ':');
            if (!colon) {
                continue;
            }
            kind = colon[1];
            p = colon + 2;
            if (code == N_LSYM && (kind == 't' || kind == 'T')) {
                define_type(s);
            } else if (code == N_FUN && (kind == 'F' || kind == 'f')) {
                cur = NEW(Func);
                cur->name = dupn(s, colon - s);
                cur->addr = value;
                cur->is_static = kind == 'f';
                cur->header = header;
                cur->ret = stab_type(&p);
                cur->file = n_files - 1;
                GROW(cur->b, cur->nb, cur->cb);
                cur->b[cur->nb++] = (Scope) { value, 0xFFFFFFFF, 0, false, false };
                open = -1;
                seen_l = seen_s = 0;
                GROW(f->f, f->nf, f->cf);
                f->f[f->nf++] = cur;
                GROW(funcs, n_funcs, c_funcs);
                funcs[n_funcs++] = cur;
            } else if (code == N_PSYM && cur && kind == 'p') {
                GROW(cur->p, cur->np, cur->cp);
                cur->p[cur->np++] = (Local) { dupn(s, colon - s), stab_type(&p), (int) value, -1, 0, 0xFFFFFFFF, 0, false, 0, 0, -1, false, NULL, false };
            } else if (code == N_LSYM && cur && isdigit((u8) kind)) {
                p = colon + 1;
                GROW(cur->l, cur->nl, cur->cl);
                cur->l[cur->nl++] = (Local) { dupn(s, colon - s), stab_type(&p), (int) value, -1, 0, 0xFFFFFFFF, 0, false, cur->n_order++, 0, -1, false, NULL, false };
            } else if (code == N_RSYM && (kind == 'P' || kind == 'a') && cur) {       // a: 2.9, a structure of which the register has the address
                Type *t = stab_type(&p);
                char *n = dupn(s, colon - s);
                for (int k = 0; k < cur->np; k++) {
                    if (eq(cur->p[k].name, n)) {
                        t = NULL;
                    }
                }
                if (t) {
                    GROW(cur->p, cur->np, cur->cp);
                    cur->p[cur->np++] = (Local) { n, t, 0, reg_number(value), 0, 0xFFFFFFFF, 0, false, 0, 0, -1, false, NULL, false };
                }
            } else if (code == N_RSYM && kind == 'r' && cur) {
                GROW(cur->l, cur->nl, cur->cl);
                cur->l[cur->nl++] = (Local) { dupn(s, colon - s), stab_type(&p), 0, reg_number(value), 0, 0xFFFFFFFF, 0, false, cur->n_order++, 0, -1, false, NULL, false };
            } else if ((code == N_GSYM && kind == 'G') || ((code == N_STSYM || code == N_LCSYM) && (kind == 'S' || kind == 'V'))) {
                Var *v = NEW(Var);
                Symbol *y;
                v->name = dupn(s, colon - s);
                v->type = stab_type(&p);
                v->is_static = kind != 'G';
                v->file = n_files - 1;
                if (kind == 'G') {
                    y = symbol_named(v->name);
                    v->addr = y ? y->addr : 0;
                } else {
                    v->addr = value;
                }
                if (kind == 'V' && cur) {
                    v->in = cur;
                    v->order = cur->n_order++;
                    GROW(cur->s, cur->ns, cur->cs);
                    cur->s[cur->ns++] = v;
                } else {
                    v->after = f->nf;
                    v->place = f->nv;
                    v->valued = code == N_STSYM;
                    GROW(f->v, f->nv, f->cv);
                    f->v[f->nv++] = v;
                }
                add_var(v);
            }
        }
        for (int k = 0; k < f->nv; k++) {                  // the record of a global without a value stands behind the last function
            f->v[k]->valued |= !f->v[k]->is_static && (!f->v[k]->after || f->v[k]->after < f->nf);
        }
        qsort(f->line, f->nl, sizeof(Line), by_line_addr);
        for (int k = 0; k < f->nn; k++) {
            Type *t = f->named[k];
            Type *s = t;
            while (s->kind == T_ALIAS && s->sub && !s->sub->name) {
                s = s->sub;
            }
            if (s->kind != T_XREF && !find_named(t->name, t->is_tag)) {
                GROW(names, n_names, c_names);
                names[n_names++] = (Named) { t->name, t, t->is_tag };
            }
        }
    }
    for (int i = 0; i < n_funcs; i++) {
        Symbol *y = symbol_at(funcs[i]->addr);
        for (; y && y < symbols + n_symbols && y->addr == funcs[i]->addr; y++) {
            if (y->func && y->size > funcs[i]->size) {
                funcs[i]->size = y->size;
            }
        }
    }
    for (int i = 0; i < n_vars; i++) {
        Symbol *y = symbol_at(vars[i]->addr);
        vars[i]->size = size_of(vars[i]->type);
        for (; y && y < symbols + n_symbols && y->addr == vars[i]->addr; y++) {
            if (!y->func && y->size > vars[i]->size) {
                vars[i]->size = y->size;
            }
        }
        if (is_array(vars[i]->type) && !strip(vars[i]->type)->count) {       // declared as name[]
            Type *a = new_type(T_ARRAY, target(vars[i]->type));
            int one = size_of(a->sub);
            a->count = one ? vars[i]->size / one : 0;
            vars[i]->open = !vars[i]->in;
            vars[i]->type = a;
        }
    }
}

// ---------------------------------------------------------------- looking things up by address

static Func **func_table;         // by address
static Var **var_table;

static int func_order(const void *a, const void *b)
{
    const Func *x = *(Func *const *) a, *y = *(Func *const *) b;

    return x->addr < y->addr ? -1 : x->addr > y->addr;
}

static int var_order(const void *a, const void *b)
{
    const Var *x = *(Var *const *) a, *y = *(Var *const *) b;

    return x->addr < y->addr ? -1 : x->addr > y->addr;
}

static void index_debug(void)
{
    func_table = mem(sizeof(*func_table) * n_funcs);
    memcpy(func_table, funcs, sizeof(*func_table) * n_funcs);
    qsort(func_table, n_funcs, sizeof(*func_table), func_order);
    var_table = mem(sizeof(*var_table) * n_vars);
    memcpy(var_table, vars, sizeof(*var_table) * n_vars);
    qsort(var_table, n_vars, sizeof(*var_table), var_order);
}

static Func *func_at(u32 addr)
{
    int lo = 0, hi = n_funcs;

    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (func_table[m]->addr < addr) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }
    return lo < n_funcs && func_table[lo]->addr == addr ? func_table[lo] : NULL;
}

// The variable that contains an address, as seen from a file
static Var *var_at(u32 addr, int file)
{
    int lo = 0, hi = n_vars;
    Var *best = NULL;

    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (var_table[m]->addr <= addr) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }
    for (int i = lo - 1; i >= 0 && i > lo - 12; i--) {
        Var *v = var_table[i];
        if (v->addr && addr < v->addr + v->size && (!best || (best->file != file && v->file == file))) {
            best = v;
        }
    }
    return best;
}

// The source line in effect at an address
static int line_at(int file, u32 addr)
{
    File *f = &files[file];
    int lo = 0, hi = f->nl;

    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (f->line[m].addr <= addr) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }
    return lo ? f->line[lo - 1].line : 0;
}

// Index of the first line record at an address, or -1
static int note_at(int file, u32 addr)
{
    File *f = &files[file];
    int lo = 0, hi = f->nl;

    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (f->line[m].addr < addr) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }
    return lo < f->nl && f->line[lo].addr == addr ? lo : -1;
}

#endif
