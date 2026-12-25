// draft_data.h -- initial values of variables, as C initialisers

#ifndef DRAFT_DATA_H
#define DRAFT_DATA_H

#include "draft_c.h"

static bool all_zero(const u8 *p, int n)
{
    for (int i = 0; i < n; i++) {
        if (p[i]) {
            return false;
        }
    }
    return true;
}

static i64 read_int(const u8 *p, int size, bool uns)
{
    switch (size) {
    case 1: return uns ? p[0] : (int8_t) p[0];
    case 2: return uns ? rd16(p) : (int16_t) rd16(p);
    case 4: return uns ? (i64) rd32(p) : (int32_t) rd32(p);
    }
    return rd64(p);
}

static const char *value_text(Type *t, const u8 *p, int depth);
static bool in_list;              // the values of an array: numbers, even if they are chars
static bool whole;                // the next array is written with all its values, zeros at the end too

static const char *pointer_text(Type *t, u32 v)
{
    Node *n;
    CE e;

    if (!v) {
        return "NULL";
    }
    n = node(N_ADDR, NULL, NULL);
    n->k = v;
    if (!section_at(v)) {
        return fmt("(%s) 0x%X", declare(t, ""), v);
    }
    e = convert(address_value(n, t), t);
    if (!e.s) {
        problem("a pointer in data to an unknown place");
        return fmt("(%s) 0x%X /* ?? */", declare(t, ""), v);
    }
    return e.s;
}

static const char *char_array(const u8 *p, int n)
{
    int len = n;

    while (len && !p[len - 1]) {
        len--;
    }
    if (len == n && n) {
        return NULL;                                       // no terminator: a list of numbers
    }
    for (int i = 0; i < len; i++) {
        if (!p[i] || (p[i] < 32 && !strchr("\n\t\r\033", p[i]))) {
            return NULL;
        }
    }
    return string_bytes(p, len).s;
}

static const char *list_text(const char **v, int n, int depth, bool lines)
{
    Text t = { NULL, 0, 0 };
    int col = depth * 4 + 4;
    size_t all = 4;
    bool tall = lines;

    for (int i = 0; i < n; i++) {
        all += strlen(v[i]) + 2;
        tall |= strchr(v[i], '\n') != NULL;
    }
    text_add(&t, "{");
    if (!tall && all < 110) {
        for (int i = 0; i < n; i++) {
            text_add(&t, i ? ", " : " ");
            text_add(&t, v[i]);
        }
        text_add(&t, " }");
        return text_done(&t);
    }
    for (int i = 0; i < n; i++) {
        int w = strlen(v[i]) + 2;
        if (i == 0 || lines || col + w > 116) {
            text_add(&t, fmt("\n%*s", depth * 4 + 4, ""));
            col = depth * 4 + 4;
        } else {
            text_add(&t, " ");
        }
        text_add(&t, v[i]);
        text_add(&t, i + 1 < n ? "," : "");
        col += w;
    }
    text_add(&t, fmt("\n%*s}", depth * 4, ""));
    return text_done(&t);
}

static const char *zeros(Type *t)                          // { { 0 } }: the first member of the first member, and so on
{
    Type *s = strip(t);

    if (s->kind == T_ARRAY) {
        return fmt("{ %s }", zeros(s->sub));
    }
    if ((s->kind == T_STRUCT || s->kind == T_UNION) && s->nm) {
        return fmt("{ %s }", zeros(s->m[0].type));
    }
    return s->kind == T_FLOAT ? "0.0f" : s->kind == T_PTR ? "NULL" : "0";
}

static const char *value_text(Type *t, const u8 *p, int depth)
{
    Type *s = strip(t);
    const char **v;
    int n;

    switch (s->kind) {
    case T_INT:
        if (s->size == 16) {
            return "0";
        }
        if (s->size == 1 && is_plain_char(t) && !in_list && *p >= 32 && *p < 127) {
            return char_text(*p);
        }
        counting = true;
        const char *text = number(read_int(p, s->size, s->uns), s->uns ? NULL : &type_int).s;
        counting = false;
        return text;
    case T_FLOAT:
        return float_text(s->size == 8 ? rd64(p) : rd32(p), s->size == 8).s;
    case T_ENUM:
        return number((int32_t) rd32(p), t).s;
    case T_PTR:
        return pointer_text(t, rd32(p));
    case T_ARRAY: {
        int one = size_of(s->sub);
        const char *text = one == 1 && strip(s->sub)->kind == T_INT ? char_array(p, s->count) : NULL;
        bool lines = is_struct(s->sub) || is_array(s->sub);
        if (text && (s->count > 1 || !p[0]) && (is_plain_char(s->sub) || p[0])) {
            return text;
        }
        n = s->count;
        while (!whole && n > 1 && all_zero(p + (n - 1) * one, one)) {
            n--;
        }
        if (!whole && n == 1 && all_zero(p, one) && s->count > 1) {
            return zeros(t);
        }
        whole = false;
        n += strip(s->sub)->kind == T_PTR && s->count == n + 1;                            // the NULL that ends a list
        v = mem(sizeof(*v) * (n + 1));
        bool outer = in_list;
        in_list = true;
        for (int i = 0; i < n; i++) {
            v[i] = value_text(s->sub, p + i * one, depth + 1);
        }
        in_list = outer;
        return list_text(v, n, depth, lines && n > 1);
    }
    case T_UNION:
        if (s->nm) {
            Type *first = s->m[0].type;
            if (!all_zero(p + size_of(first), s->size - size_of(first))) {
                problem("a union whose first member doesn't hold its value");
            }
            return fmt("{ %s }", value_text(first, p, depth + 1));
        }
        return "{ 0 }";
    case T_STRUCT: {
        int last = 0;
        if (!depth && s->nm > 1 && all_zero(p, s->size)) {
            return zeros(t);
        }
        v = mem(sizeof(*v) * (s->nm + 1));
        n = 0;
        for (int i = 0; i < s->nm; i++) {
            Member *b = &s->m[i];
            int full = size_of(b->type) * 8;
            if (b->bits != full && !is_array(b->type) && !is_struct(b->type)) {
                u64 raw = 0;
                for (int k = 0; k < b->bits; k++) {
                    int at_bit = b->off + k;
                    raw |= (u64) (p[at_bit / 8] >> (at_bit % 8) & 1) << k;
                }
                v[n] = number(raw, NULL).s;
                last = raw ? n + 1 : last;
            } else {
                v[n] = value_text(b->type, p + b->off / 8, depth + 1);
                last = all_zero(p + b->off / 8, full / 8) ? last : n + 1;
            }
            n++;
        }
        (void) last;
        return list_text(v, n, depth, false);
    }
    }
    return "0";
}

// "static int table[3] = { 1, 2, 3 };", or table[] where the original's record says so
static char *variable_text(Var *v, int depth)
{
    const u8 *p = at(v->addr);
    Section *home = section_at(v->addr);
    bool fixed = v->addr && home && eq(home->name, ".rodata");
    char *d = fmt("%s%s%s", v->is_static ? "static " : "", fixed ? "const " : "", declare(v->type, v->name));

    // "x[] = { ... }" has no size yet when the compiler picks a section, so a small one is not in .sdata
    if (v->addr && p && is_array(v->type) && (v->open || size_of(v->type) <= 8) && home && (v->open || fixed || eq(home->name, ".data"))) {
        Type *a = NEW(Type), *t = v->type;
        while (t->kind == T_ALIAS) {
            t = t->sub;
        }
        *a = *t;
        a->count = 0;
        d = fmt("%s%s%s", v->is_static ? "static " : "", fixed ? "const " : "", declare(a, v->name));
    }

    if (!v->addr || !p || !size_of(v->type)) {
        return fmt("%s;", d);
    }
    if (!v->is_static && !v->in && v->after == files[v->file].nf && v->after && all_zero(p, size_of(v->type))) {
        return fmt("%s;", d);                              // its record says that it had no initial value
    }
    whole = v->open;                                       // the values give x[] its size, so none may be left out
    d = fmt("%s = %s;", d, value_text(v->type, p, depth));
    whole = false;
    return d;
}

#endif
