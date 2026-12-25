// draft_proto.h -- reads the library prototypes in include/library.h

#ifndef DRAFT_PROTO_H
#define DRAFT_PROTO_H

#include "draft_debug.h"

static Func **lib;
static int n_lib, c_lib;

static const char *pp;            // what is left to read of the current line

static char *word(void)
{
    const char *s;

    while (*pp == ' ' || *pp == '\t') {
        pp++;
    }
    s = pp;
    if (isalpha((u8) *pp) || *pp == '_') {
        while (isalnum((u8) *pp) || *pp == '_') {
            pp++;
        }
        return dupn(s, pp - s);
    }
    return NULL;
}

static bool sign(char c)
{
    while (*pp == ' ' || *pp == '\t') {
        pp++;
    }
    if (*pp == c) {
        pp++;
        return true;
    }
    return false;
}

static Type *basic_type(int size, bool uns)
{
    switch (size) {
    case 1: return uns ? &type_uchar : &type_char;
    case 2: return uns ? &type_ushort : &type_short;
    case 8: return uns ? &type_ulong : &type_long;
    case 16: return &type_quad;
    }
    return uns ? &type_uint : &type_int;
}

// "const RwV3d *name" -> the type; *name gets the name or ""
static Type *parse_declaration(char **name)
{
    Type *t = NULL;
    bool uns = false, cnst = false;
    int size = 0;
    const char *save;
    char *w;

    *name = "";
    for (;;) {
        save = pp;
        w = word();
        if (!w) {
            break;
        }
        if (eq(w, "const")) {
            cnst = true;
        } else if (eq(w, "unsigned")) {
            uns = true;
            size = size ? size : 4;
        } else if (eq(w, "int")) {
            size = size ? size : 4;
        } else if (eq(w, "char")) {
            size = 1;
        } else if (eq(w, "short")) {
            size = 2;
        } else if (eq(w, "long")) {
            size = 8;
        } else if (eq(w, "float")) {
            t = &type_float;
        } else if (eq(w, "double")) {
            t = &type_double;
        } else if (eq(w, "void")) {
            t = &type_void;
        } else if (eq(w, "struct") || eq(w, "union") || eq(w, "enum")) {
            w = word();
            t = find_named(w, true);
        } else if (!t && !size) {
            t = find_named(w, false);
            if (!t) {
                die("library.h: unknown type %s", w);
            }
        } else {
            pp = save;
            break;
        }
    }
    if (!t) {
        t = basic_type(size, uns);
    }
    if (cnst) {
        t = new_type(T_CONST, t);
    }
    while (sign('*')) {
        t = pointer_to(t);
    }
    if (sign('(')) {                                       // int (*compare)(...)
        int depth = 0;
        sign('*');
        w = word();
        *name = w ? w : "";
        sign(')');
        if (sign('(')) {
            for (depth = 1; *pp && depth; pp++) {
                depth += *pp == '(' ? 1 : *pp == ')' ? -1 : 0;
            }
        }
        return pointer_to(new_type(T_FUNC, t));
    }
    w = word();
    if (w) {
        *name = w;
    }
    if (strip(t)->kind == T_ARRAY) {                       // an array parameter is a pointer
        t = pointer_to(target(t));
    }
    return t;
}

static void read_library(const char *path)
{
    char *text = (char *) read_file(path, NULL);

    if (!text) {
        die("%s is missing: run tools/extract.py", path);
    }
    for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
        Func *f;
        char *name;
        size_t n = strlen(line);

        if (strncmp(line, "extern ", 7) == 0) {            // a variable
            Var *v = NEW(Var);
            Symbol *y;
            pp = line + 7;
            v->type = parse_declaration(&name);
            v->name = name;
            v->file = -1;
            y = symbol_named(name);
            v->addr = y ? y->addr : 0;
            v->size = size_of(v->type);
            add_var(v);
            continue;
        }
        if (!n || line[0] == '/' || line[0] == '#' || line[0] == ' ' || line[n - 1] != ';' || !strchr(line, '(')) {
            continue;
        }
        f = NEW(Func);
        pp = line;
        f->ret = parse_declaration(&name);
        f->name = name;
        f->is_library = true;
        if (!sign('(')) {
            continue;
        }
        while (!sign(')') && *pp) {
            if (pp[0] == '.' && pp[1] == '.') {
                f->varargs = true;
                pp += 3;
                continue;
            }
            Type *t = parse_declaration(&name);
            if (!is_void(t) || is_ptr(t)) {
                GROW(f->p, f->np, f->cp);
                f->p[f->np++] = (Local) { name, t, 0, -1, 0, 0, 0, false, 0, 0, -1, false, NULL, false };
            }
            sign(',');
        }
        Symbol *y = symbol_named(f->name);
        f->addr = y ? y->addr : 0;
        GROW(lib, n_lib, c_lib);
        lib[n_lib++] = f;
    }
}

static Func *lib_named(const char *name)
{
    for (int i = 0; i < n_lib; i++) {
        if (eq(lib[i]->name, name)) {
            return lib[i];
        }
    }
    return NULL;
}

static Func *callee_at(u32 addr)
{
    static struct { u32 addr; Func *f; } cache[4096];
    u32 h = (addr >> 2) & 4095;
    Func *f = func_at(addr);
    Symbol *y;

    if (f) {
        return f;
    }
    for (; cache[h].addr; h = (h + 1) & 4095) {
        if (cache[h].addr == addr) {
            return cache[h].f;
        }
    }
    y = symbol_at(addr);
    f = NULL;
    for (Symbol *s = y; s && s < symbols + n_symbols && s->addr == addr && !f; s++) {
        f = lib_named(s->name);
    }
    if (!f) {
        f = NEW(Func);
        f->name = y ? y->name : fmt("func_%X", addr);
        f->addr = addr;
        f->ret = &type_int;
        f->unknown_args = true;
        f->no_proto = true;
        f->is_library = true;
    }
    cache[h].addr = addr;
    cache[h].f = f;
    return f;
}

#endif
