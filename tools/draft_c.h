// draft_c.h -- from computed values to typed C: members, indices, casts and constants

#ifndef DRAFT_C_H
#define DRAFT_C_H

#include <iconv.h>

#include "draft_shape.h"

enum { P_COMMA = 1, P_ASSIGN, P_COND, P_LOR, P_LAND, P_OR, P_XOR, P_AND, P_EQ, P_REL, P_SHIFT, P_ADD, P_MUL, P_UNARY, P_POST, P_PRIMARY };

typedef struct {
    const char *s;
    int prec;
    Type *t;
} CE;

static bool raw_bits;              // the consumer converts an int held in a floating-point register
static Var *defining;             // the file-scope variable whose initialiser is being written
static int narrow;                // bytes kept of the value being computed; 0 when all of it matters

static CE ce(const char *s, int prec, Type *t)
{
    return (CE) { s, prec, t };
}

static const char *in(CE e, int prec)
{
    return e.prec < prec ? fmt("(%s)", e.s) : e.s;
}

static CE unknown(const char *why)
{
    problem(why);
    return ce(fmt("0 /* ?? %s */", why), P_PRIMARY, &type_int);
}

static CE rv(Node *n, Type *want);
static bool bit_context;          // below &, | or ^: a shift is a shift, not a multiplication
static CE call_text(Node *n);
static CE condition(Node *n);
static CE place(Node *addr, int size, bool flt, bool uns, Type *want);

static CE cast(CE e, Type *t)
{
    return ce(fmt("(%s) %s", declare(t, ""), in(e, P_UNARY)), P_UNARY, t);
}

// Fit an expression to the pointer type it is assigned to; numbers convert by themselves
static bool is_plain_char(Type *t);

static CE convert(CE e, Type *want)
{
    if (!want || !e.t || is_void(want)) {
        return e;
    }
    if (is_ptr(want) && !eq(e.s, "NULL")) {
        Type *a = target(want), *b;
        if (is_array(e.t) || is_ptr(e.t)) {
            b = target(e.t);
            if (strip(a)->kind == T_VOID || strip(b)->kind == T_VOID || same_type(a, b)) {
                return e;
            }
            if (strip(a)->kind == T_FUNC && strip(b)->kind == T_FUNC) {
                return e;
            }
            if (is_plain_char(a) && is_plain_char(b)) {    // RwChar
                return e;
            }
            if (strip(a)->kind == T_INT && size_of(a) == 1 && strip(b)->kind == T_INT && size_of(b) == 1 && (is_plain_char(a) || is_plain_char(b))) {
                return e;                                  // char and u_char: the compiler doesn't mind
            }
            return cast(e, want);
        }
        if (strip(e.t)->kind == T_FUNC) {
            return e;
        }
        if (strip(e.t)->kind == T_INT || strip(e.t)->kind == T_ENUM) {
            return cast(e, want);
        }
    }
    if ((strip(want)->kind == T_INT || strip(want)->kind == T_ENUM) && (is_ptr(e.t) || is_array(e.t))) {
        return cast(e, want);
    }
    return e;
}

// ---------------------------------------------------------------- constants

static int folded;                // constants that the compiler put together from others

// Nobody writes 1.2125001f: the source had two constants there, such as 0.97f * 1.25f.  The same for a double with exactly
// the value of a float, such as 6.4f + 1.0.  Pi is the one constant written with that many digits.
static bool looks_folded(const char *text, u64 bits, bool wide)
{
    int digits = 0;

    for (const char *p = text; *p && *p != 'e' && *p != 'f'; p++) {
        digits += isdigit((u8) *p) && (digits || *p != '0');
    }
    if (wide) {
        double d;
        memcpy(&d, &bits, 8);
        return digits > 9 && (double) (float) d == d;
    }
    return digits > 7 && strncmp(text, "3.1415927", 9) && !strstr(text, "2147483648");
}

static bool cut_floats;                                    // does the release's compiler cut decimal constants off, instead of rounding them?

static float read_float(const char *text)
{
    double d = strtod(text, NULL);
    float f = (float) d;

    return cut_floats && fabs((double) f) > fabs(d) ? nextafterf(f, 0.0f) : f;
}

static CE float_text(u64 bits, bool wide)
{
    char b[64];

    for (int p = 1; p <= 17; p++) {                        // the shortest that the compiler makes the same bits of
        if (wide) {
            double d, back;
            memcpy(&d, &bits, 8);
            snprintf(b, sizeof(b), "%.*g", p, d);
            back = strtod(b, NULL);
            if (memcmp(&back, &d, 8) == 0) {
                break;
            }
        } else {
            float d, back;
            u32 w = bits;
            memcpy(&d, &w, 4);
            snprintf(b, sizeof(b), "%.*g", p, d);
            back = read_float(b);
            if (memcmp(&back, &d, 4) == 0) {
                break;
            }
        }
    }
    if (strstr(b, "nan") || strstr(b, "inf")) {
        return unknown("a float that is not a number");
    }
    if (strstr(b, "e+")) {                                 // whole numbers in full
        double d = strtod(b, NULL);
        if (fabs(d) < 1e15) {
            float f;
            u32 w = bits;
            memcpy(&f, &w, 4);
            snprintf(b, sizeof(b), "%.0f", wide ? d : (double) f);
        }
    }
    if (!strpbrk(b, ".e")) {
        strcat(b, ".0");
    }
    return ce(fmt("%s%s", b, wide ? "" : "f"), b[0] == '-' ? P_UNARY : P_PRIMARY, wide ? &type_double : &type_float);
}

static const char *enum_name(Type *t, i64 k)
{
    t = strip(t);
    for (int i = 0; i < t->ne; i++) {
        if (t->e[i].value == (int32_t) k) {
            return t->e[i].name;
        }
    }
    return NULL;
}

static bool is_plain_char(Type *t)
{
    for (; t; t = t->sub) {
        if (eq(t->name, "RwChar") || (t->kind == T_INT && eq(t->name, "char"))) {
            return true;
        }
        if ((t->kind != T_ALIAS && t->kind != T_CONST) || (t->kind == T_ALIAS && t->name)) {
            return false;
        }
    }
    return false;
}

static const char *char_text(int c)
{
    switch (c) {
    case 0: return "'\\0'";
    case '\n': return "'\\n'";
    case '\t': return "'\\t'";
    case '\r': return "'\\r'";
    case '\'': return "'\\''";
    case '\\': return "'\\\\'";
    }
    return c >= 32 && c < 127 ? fmt("'%c'", c) : NULL;
}

// Is this a character of a text: an element of a char array, or what a char pointer points to?  The names are the game's
// arrays of small numbers: they count, are compared with numbers, or are set to 1.
static bool is_text(const char *object)
{
    static const char *const numbers[] = {
        "buf_alloc", "chara_slct_name_timer", "chr_no", "chr_rslt", "cnt", "conv", "court_sw", "flag", "game_cnt", "plyr_1st_volley_flag", "plyr_conc_stat",
        "plyr_conc_stat_rec", "point", "rno", "set_cnt"
    };
    const char *e = object + strlen(object), *b;

    if (object[0] == '*') {
        return object[1] != '(';                           // *(volatile char *) 0x70000000 is a flag in memory
    }
    if (!isalpha((u8) object[0])) {                        // (char) --timer[i]
        return false;
    }
    if (e == object || e[-1] != ']') {
        return false;
    }
    while (e > object && e[-1] == ']') {
        int depth = 0;
        do {
            e--;
            depth += (*e == ']') - (*e == '[');
        } while (e > object && depth);
    }
    for (b = e; b > object && (isalnum((u8) b[-1]) || b[-1] == '_'); b--) {
    }
    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++) {
        if (strlen(numbers[i]) == (size_t) (e - b) && !strncmp(numbers[i], b, e - b)) {
            return false;
        }
    }
    return true;
}

// The zero that ends a text is '\0', any other is 0
static CE zero_for(CE zero, const CE *object)
{
    bool local = object->t && is_plain_char(object->t) && !strpbrk(object->s, ".>[*( ");           // char c;

    if (object->t && is_plain_char(object->t) && (is_text(object->s) || local) && (!strcmp(zero.s, "13") || !strcmp(zero.s, "10") || !strcmp(zero.s, "9"))) {
        return ce(char_text(atoi(zero.s)), P_PRIMARY, &type_int);
    }
    return !strcmp(zero.s, "0") && object->t && is_plain_char(object->t) && is_text(object->s) ? ce("'\\0'", P_PRIMARY, &type_int) : zero;
}

static bool counting;              // in a sum, a product or a table a number is a number

// 0x1000, 0x3FFF, 0x9050: few bits, or all below some bit.  Other numbers of that size are 5000 or 12000
static bool looks_like_bits(i64 k)
{
    int n = 0;

    for (i64 x = k; x > 0; x &= x - 1) {
        n++;
    }
    if (counting || k < 0x1000 || k > 0x7FFFFFFF || (k % 100 == 0 && k % 1024)) {
        return false;
    }
    return n <= 3 || (n == 4 && (k % 16 == 0 || k >= 0x8000)) || (k + 1) % 0x1000 == 0;
}

static const Node *digit_of;       // what the function tested for being a digit
static Node *a_load(Node *n);
static bool equal(const Node *a, const Node *b);

static CE number(i64 k, Type *want)
{
    Type *w = want ? strip(want) : NULL;
    const char *s;

    if (w && w->kind == T_ENUM && (s = enum_name(w, k))) {
        return ce(s, P_PRIMARY, want);
    }
    if (w && w->kind == T_PTR) {
        return k == 0 ? ce("NULL", P_PRIMARY, want) : ce((u32) k == 0xFFFFFFFF ? fmt("(%s) -1", declare(want, "")) : fmt("(%s) 0x%X", declare(want, ""), (u32) k), P_UNARY, want);
    }
    if (w && w->kind == T_FLOAT) {
        return k == 0 ? ce(w->size == 8 ? "0.0" : "0.0f", P_PRIMARY, want) : float_text(k, w->size == 8);
    }
    if (w && k && is_plain_char(want) && (s = char_text(k)) && k >= 32) {
        return ce(s, P_PRIMARY, &type_int);
    }
    if (w && w->kind == T_INT && w->uns && w->size < 4 && k < 0) {         // -1 in a colour is 255
        k &= w->size == 1 ? 0xFF : 0xFFFF;
    }
    if (k > 0x7FFFFFFFLL || k < -0x80000000LL) {
        if (k > 0 && k <= 0xFFFFFFFFLL) {
            return ce(fmt("0x%llX", (long long) k), P_PRIMARY, &type_uint);
        }
        return ce(k > 0 && k < 100000000000LL ? fmt("%lldL", (long long) k) : fmt("0x%llXL", (long long) k), P_PRIMARY, &type_long);
    }
    if (w && w->kind == T_INT && w->uns && w->size == 4 && k < -0x8000) {
        return ce(fmt(k == 0xFFFFFFF ? "0x0%X" : "0x%X", (u32) k), P_PRIMARY, &type_uint);
    }
    if (k == -0x80000000LL) {
        return ce("0x80000000", P_PRIMARY, &type_uint);
    }
    if ((k >= 0x10000 && (k & 0xFFF) == 0) || looks_like_bits(k)) {
        return ce(fmt("0x%llX", (long long) k), P_PRIMARY, &type_int);
    }
    return ce(fmt("%lld", (long long) k), k < 0 ? P_UNARY : P_PRIMARY, &type_int);
}

static CE mask(i64 k, bool wide)
{
    if (k >= 0 && k < 10) {
        return number(k, NULL);
    }
    if (k < 0 && ~k < 0x100000000LL) {
        CE e = mask(~k, wide);
        return ce(fmt("~%s", e.s), P_UNARY, &type_int);
    }
    if (wide && (k > 0x7FFFFFFFLL || k < 0)) {
        return ce(fmt("0x%llXL", (long long) k), P_PRIMARY, k < 0 ? &type_ulong : &type_long);
    }
    return ce(fmt("0x%X", (u32) k), P_PRIMARY, k > 0x7FFFFFFFLL ? &type_uint : &type_int);
}

// One Shift-JIS character as UTF-8, or NULL when it doesn't survive the way there and back
static const char *from_sjis(const u8 *s, int n)
{
    static iconv_t to, back;
    char u[16], r[8], *in_ = (char *) s, *out_ = u;
    size_t a = n, b = sizeof(u) - 1;

    if (!to) {
        to = iconv_open("UTF-8", "CP932");
        back = iconv_open("CP932", "UTF-8");
    }
    if (to == (iconv_t) -1 || iconv(to, &in_, &a, &out_, &b) == (size_t) -1 || a) {
        iconv(to, NULL, NULL, NULL, NULL);
        return NULL;
    }
    *out_ = 0;
    in_ = u;
    a = out_ - u;
    out_ = r;
    b = sizeof(r);
    if (iconv(back, &in_, &a, &out_, &b) == (size_t) -1 || out_ - r != n || memcmp(r, s, n)) {
        iconv(back, NULL, NULL, NULL, NULL);
        return NULL;
    }
    return dupn(u, strlen(u));
}

static int sjis_length(const u8 *s)
{
    if ((s[0] >= 0x81 && s[0] <= 0x9F) || (s[0] >= 0xE0 && s[0] <= 0xFC)) {
        return (s[1] >= 0x40 && s[1] <= 0xFC && s[1] != 0x7F) ? 2 : 1;
    }
    return 1;
}

static CE string_bytes(const u8 *s, int len)
{
    Text r = { NULL, 0, 0 };

    text_add(&r, "\"");
    for (int i = 0; i < len;) {
        u8 c = s[i];
        const char *e = NULL;
        int n = 1;
        switch (c) {
        case '\n': e = "\\n"; break;
        case '\t': e = "\\t"; break;
        case '\r': e = "\\r"; break;
        case '"': e = "\\\""; break;
        case '\\': e = "\\\\"; break;
        default:
            if (c >= 128) {
                n = i + 1 < len ? sjis_length(s + i) : 1;
                e = n == 2 && s[i + 1] == '\\' ? NULL : from_sjis(s + i, n);        // the compiler reads bytes: a trailing \ would escape
                if (!e) {
                    n = 1;
                }
            }
            if (!e) {
                e = c < 32 || c >= 127 ? fmt("\\%03o", c) : fmt("%c", c);
            }
        }
        text_add(&r, e);
        i += n;
    }
    text_add(&r, "\"");
    return ce(text_done(&r), P_PRIMARY, pointer_to(&type_char));
}

static CE string_text(u32 addr)
{
    const u8 *s = at(addr);

    return string_bytes(s, strlen((const char *) s));
}

static bool looks_like_string(u32 addr)
{
    Section *s = section_at(addr);
    const u8 *p = at(addr);
    int n = 0;

    if (!p || !s || (!eq(s->name, ".rodata") && !eq(s->name, ".sdata"))) {
        return false;
    }
    for (; p[n]; n++) {
        if (n > 4000 || (p[n] < 32 && !strchr("\n\t\r\033\a\b\f\v", p[n]))) {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------- places in memory

typedef struct {
    Node *n;
    i64 coef;
} Term;

#define MAX_TERM 8

typedef struct {
    CE base;
    Type *type;
    bool ptr;                     // base points at type; otherwise it is the object
    bool have;
    i64 off;
    Term t[MAX_TERM];
    int nt;
    bool fail;
    bool frame;                   // base is the frame pointer itself
    Node *root;                   // where the base came from, and the offset it brought
    i64 root_off;
    u32 pc;
} Place;

typedef struct {
    int size;                     // bytes accessed; 0 when only the address is wanted
    bool flt, uns;
    Type *type;                   // wanted type (the pointee for an address), or NULL
    int bit, bits;                // a bit-field: its first bit in the unit, and its width
    bool cut;                     // a wider variable will do
    bool whole;                   // a structure
} Want;

static void collect_part(Node *n, i64 coef, Place *p)
{
    if (n->op == N_ADD) {
        i64 x, y;
        if (factor(n->a, &x) != factor(n->b, &y)) {
            collect_part(n->a, coef, p);
            collect_part(n->b, coef, p);
            return;
        }
    }
    if (n->op == N_SUB && coef == 1) {
        collect_part(n->a, coef, p);
        collect_part(n->b, -coef, p);
        return;
    }
    if (n->op == N_CONST) {
        p->off += coef * (int32_t) n->k;
        return;
    }
    if (n->op == N_FRAME && n->k == 0 && coef == 1 && !p->have) {
        p->frame = true;
        p->have = true;
        p->root = n;
        p->pc = n->pc;
        return;
    }
    if (n->op == N_PARAM && coef == 1 && !p->have) {       // a structure parameter arrives as its address
        for (int i = 0; i < fn->np; i++) {
            if (fn->p[i].arg == n->k && is_struct(fn->p[i].type)) {
                fn->p[i].used = true;
                p->base = ce(fn->p[i].name, P_PRIMARY, fn->p[i].type);
                p->type = fn->p[i].type;
                p->have = true;
                p->root = n;
                return;
            }
        }
    }
    if (n->op == N_FRAME && coef == 1 && !p->have) {
        Local *l = slot_owner(n->k, n->pc);
        if (l) {
            l->used = true;
            p->base = ce(l->name, P_PRIMARY, l->type);
            p->type = l->type;
            p->root_off = n->k - (l->slot + fn_frame);
            p->off += p->root_off;
            p->have = true;
            p->root = n;
            return;
        }
        p->fail = true;
        return;
    }
    if (n->op == N_ADDR && coef == 1 && !p->have) {
        Var *v = var_at(n->k, fn->file);
        if (v && (!v->is_static || v->file == fn->file) && (!v->in || v->in == fn)) {
            v->used = true;
            if (defining && v != defining && v->place > defining->place && v->file == fn->file && !v->in && v->is_static) {
                v->early = true;
            }
            const char *view = game_view(files[fn->file].name, v->name);
            p->type = view ? find_named(view, false) : v->type;
            p->base = ce(v->name, P_PRIMARY, p->type);
            p->root_off = (i64) n->k - v->addr;
            p->off += p->root_off;
            p->have = true;
            p->root = n;
            return;
        }
        if (looks_like_string(n->k)) {
            p->base = string_text(n->k);
            p->type = &type_char;
            p->ptr = true;
            p->have = true;
            p->root = n;
            return;
        }
        Symbol *y = symbol_at(n->k);
        if (y && !y->func) {
            problem(fmt("a library variable without a declaration: %s", y->name));
            p->base = ce(y->name, P_PRIMARY, &type_int);
            p->type = &type_int;
            p->have = true;
            p->root = n;
            return;
        }
        p->fail = true;
        return;
    }
    if (coef == 1 && !p->have && n->op != N_MUL && n->op != N_SHL) {
        CE e = rv(n, NULL);
        const char *pointee = is_ptr(e.t) && is_void(target(e.t)) ? game_pointee(files[fn->file].name, e.s) : NULL;
        if (pointee) {
            e = cast(e, pointer_to(find_named(pointee, false)));
        }
        if (is_ptr(e.t) || is_array(e.t)) {
            p->base = e;
            p->type = target(e.t);
            p->ptr = true;
            p->have = true;
            p->root = n;
            return;
        }
    }
    if (p->nt < MAX_TERM) {
        i64 x;
        Node *a = factor(n, &x);
        p->t[p->nt++] = (Term) { a, x * coef };
    } else {
        p->fail = true;
    }
}

// common.NpcPlayer[i - 7]: the constant part of the address lies in front of the table, inside another member. The step of
// the index tells which table it is, if only one member has elements of that size
static void rebase(Place *p)
{
    Type *s = p->have && !p->fail && p->type ? strip(p->type) : NULL;

    if (!s || s->kind != T_STRUCT || (p->ptr && (p->off < 0 || p->off >= size_of(s)))) {
        return;
    }
    for (int i = 0; i < p->nt; i++) {
        i64 one = p->t[i].coef, in = -1;
        int tables = 0;
        for (int k = 0; k < s->nm && one >= 16; k++) {
            i64 from = s->m[k].off / 8;
            if (is_array(s->m[k].type) && is_struct(target(s->m[k].type)) && size_of(target(s->m[k].type)) == one) {
                tables++;
                in = p->off >= from && p->off < from + size_of(s->m[k].type) ? -1 : from;
            }
        }
        if (tables == 1 && in >= 0) {
            i64 n = (p->off - in) / one;
            if (p->off - in < n * one) {
                n--;
            }
            p->t[i].n = node(N_ADD, p->t[i].n, konst(n));
            p->off -= n * one;
            return;
        }
    }
}

static void collect(Node *n, i64 coef, Place *p)
{
    collect_part(n, coef, p);
    rebase(p);
    if (p->frame) {                                        // fp + i * 12 + 160: the variable at 160
        Local *l = slot_owner(p->off, p->pc);
        if (!l) {
            p->fail = true;
            return;
        }
        l->used = true;
        p->base = ce(l->name, P_PRIMARY, l->type);
        p->type = l->type;
        p->off -= l->slot + fn_frame;
    }
}

static CE index_text(Term *t, int nt, i64 k, int size)
{
    CE e = ce("", P_ADD, &type_int);
    bool any = false;

    for (int i = 0; i < nt; i++) {
        i64 c = t[i].coef / size;
        int save = narrow;
        narrow = 0;
        CE x = rv(t[i].n, NULL);
        narrow = save;
        bool minus = c < 0 && any;
        if (is_ptr(x.t)) {
            x = cast(x, &type_int);
        }
        if (minus) {
            c = -c;
        }
        if (c != 1) {
            x = c == -1 ? ce(fmt("-%s", in(x, P_UNARY)), P_UNARY, x.t) : ce(fmt("%s * %lld", in(x, P_MUL), (long long) c), P_MUL, x.t);
        }
        if (!any) {
            e = x;
        } else {
            e = ce(fmt("%s %c %s", in(e, P_ADD), minus ? '-' : '+', in(x, P_MUL)), P_ADD, &type_int);
        }
        any = true;
    }
    if (!any) {
        return number(k, NULL);
    }
    if (k) {
        e = ce(fmt("%s %c %lld", in(e, P_ADD), k < 0 ? '-' : '+', (long long) (k < 0 ? -k : k)), P_ADD, &type_int);
    }
    return e;
}

// The compiler splits a member's offset at 16 bytes when an index comes after it: s->a[i] is (s + a % 16) + (i * 4 + a / 16 * 16).
// That tells s->a[i + 2] from s->b[i - 1].
typedef struct { int want, bits; bool array, ptr; } Split;

static Split split = { -1, 0, false, false };

// "(&x)->m" as "x.m", for the places where both give the same code
static const char *plain(const char *t)
{
    int depth = 0;
    const char *e = t;

    if (strncmp(t, "(&", 2)) {
        return t;
    }
    for (; *e; e++) {
        depth += (*e == '(' || *e == '[') - (*e == ')' || *e == ']');
        if (!depth) {
            break;
        }
    }
    return strncmp(e, ")->", 3) ? t : fmt("%s.%s", dupn(t + 2, e - t - 2), plain(e + 3));
}

// &p[2] as p + 2, for text
static void string_plus(CE *e)
{
    size_t n = strlen(e->s), i = n - 1;
    int depth = 0;

    if (e->s[0] != '&' || e->s[1] == '(' || e->s[i] != ']') {
        return;
    }
    do {
        depth += (e->s[i] == ']') - (e->s[i] == '[');
    } while (depth && --i);
    const char *index = dupn(e->s + i + 1, n - i - 2);
    for (const char *p = index; *p; p++) {
        depth += (*p == '(' || *p == '[') - (*p == ')' || *p == ']');
        if (*p == ' ' && !depth) {
            return;
        }
    }
    *e = eq(index, "0") ? ce(dupn(e->s + 1, i - 1), P_POST, e->t) : ce(fmt("%s + %s", dupn(e->s + 1, i - 1), index), P_ADD, e->t);
}

static bool finish(CE cur, Type *t, const Want *w, CE *r)
{
    Type *s = strip(t);
    int n = size_of(t);

    if (split.want >= 0 && split.array && !split.ptr && split.bits != split.want) {
        return false;
    }

    if (w->bits) {
        return false;
    }
    if (!w->size) {                                        // an address
        if (!w->type) {
            return false;
        }
        if (same_type(t, w->type)) {
            *r = ce(fmt("&%s", plain(in(cur, P_UNARY))), P_UNARY, pointer_to(t));
            if (is_plain_char(t)) {
                string_plus(r);
            }
            return true;
        }
        if (s->kind == T_ARRAY && same_type(s->sub, w->type)) {
            *r = ce(cur.s, cur.prec, pointer_to(s->sub));
            return true;
        }
        return false;
    }
    if (w->whole) {
        if (n == w->size && (s->kind == T_STRUCT || s->kind == T_UNION || s->kind == T_ARRAY)) {
            *r = ce(cur.s, cur.prec, t);
            return true;
        }
        return false;
    }
    if (s->kind == T_STRUCT || s->kind == T_UNION || s->kind == T_ARRAY || s->kind == T_VOID || s->kind == T_FUNC || s->kind == T_XREF) {
        return false;
    }
    if (n == w->size || (w->cut && n > w->size && !(w->size == 4 && n >= 8))) {
        *r = ce(cur.s, cur.prec, t);
        return true;
    }
    return false;
}

static bool ends_in_arrow(const char *s)
{
    size_t n = strlen(s);

    return n > 2 && s[n - 1] == '>' && s[n - 2] == '-';
}

static bool descend(CE cur, bool ptr, Type *t, i64 off, const Term *terms, int nt, const Want *w, CE *r, int depth)
{
    Type *s = strip(t);
    i64 size = size_of(t);

    if (depth > 12) {
        return false;
    }
    if (ptr) {
        Term idx[MAX_TERM], rest[MAX_TERM];
        int ni = 0, nr = 0;
        i64 q = 0;
        CE obj;
        if (size <= 0) {
            return false;
        }
        for (int i = 0; i < nt; i++) {
            if (terms[i].coef % size == 0) {
                idx[ni++] = terms[i];
            } else {
                rest[nr++] = terms[i];
            }
        }
        bool tail = s->kind == T_STRUCT && s->nm && is_array(s->m[s->nm - 1].type) && !size_of(s->m[s->nm - 1].type) && off >= s->m[s->nm - 1].off / 8;
        if ((off < 0 || off >= size) && !tail) {           // a table without a size at the end goes on
            q = off / size;
            if (off - q * size < 0) {
                q--;
            }
        }
        if (ni == 0 && q == 0) {
            bool member = s->kind == T_STRUCT || s->kind == T_UNION, array = is_array(cur.t);
            CE first = array ? ce(fmt("%s[0]", in(cur, P_POST)), P_POST, t) : ce(fmt("*%s", in(cur, P_UNARY)), P_UNARY, t);
            if (off == 0 && nr == 0 && finish(first, t, w, r)) {
                if (!w->size && r->s[0] == '&') {
                    *r = cur;                              // &*p
                }
                return true;
            }
            obj = member && !array ? ce(fmt("%s->", in(cur, P_POST)), P_POST, t) : first;
        } else {
            obj = ce(fmt("%s[%s]", in(cur, P_POST), index_text(idx, ni, q, size).s), P_POST, t);
        }
        bool before = split.ptr;
        split.ptr |= ni > 0;
        bool found = descend(obj, false, t, off - q * size, rest, nr, w, r, depth + 1);
        split.ptr = before;
        return found;
    }
    if (off == 0 && nt == 0 && !ends_in_arrow(cur.s) && finish(cur, t, w, r)) {
        return true;
    }
    if (s->kind == T_STRUCT || s->kind == T_UNION) {
        bool arrow = ends_in_arrow(cur.s);
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < s->nm; i++) {
                Member *b = &s->m[i];
                int n = size_of(b->type);
                CE sub;
                bool field = b->bits != n * 8 && !is_array(b->type) && !is_struct(b->type);
                if (w->bits && field && nt == 0) {
                    if (b->off == off * 8 + w->bit && b->bits == w->bits) {
                        *r = ce(arrow ? fmt("%s%s", cur.s, b->name) : fmt("%s.%s", in(cur, P_POST), b->name), P_POST, b->type);
                        return true;
                    }
                    continue;
                }
                if (field && w->size && !w->flt && nt == 0 && b->bits == w->size * 8 && b->off == off * 8) {
                    *r = ce(arrow ? fmt("%s%s", cur.s, b->name) : fmt("%s.%s", in(cur, P_POST), b->name), P_POST, basic_type(w->size, strip(b->type)->uns));
                    return true;                           // a bit-field that is a whole byte or halfword
                }
                if (field || b->off % 8) {
                    continue;
                }
                if (off * 8 < b->off || (n && off * 8 >= b->off + b->bits)) {
                    continue;
                }
                if (nt && !is_array(b->type) && !is_struct(b->type)) {
                    continue;
                }
                Type *part = b->type;
                while (is_array(part)) {
                    part = target(part);
                }
                if (s->kind == T_UNION && pass == 0 && w->size && !is_struct(part) && is_float(part) != w->flt) {
                    continue;                              // the member of the right kind first
                }
                sub = ce(arrow ? fmt("%s%s", cur.s, b->name) : fmt("%s.%s", in(cur, P_POST), b->name), P_POST, b->type);
                int before = split.bits;
                split.bits += b->off / 8 % 16;
                bool found = descend(sub, false, b->type, off - b->off / 8, terms, nt, w, r, depth + 1);
                split.bits = before;
                if (found) {
                    return true;
                }
            }
        }
        return false;
    }
    if (s->kind == T_ARRAY) {
        i64 one = size_of(s->sub), q;
        Term idx[MAX_TERM], rest[MAX_TERM];
        int ni = 0, nr = 0;
        if (one <= 0) {
            return false;
        }
        for (int i = 0; i < nt; i++) {
            if (terms[i].coef % one == 0) {
                idx[ni++] = terms[i];
            } else if (terms[i].n->op == N_ADD || terms[i].n->op == N_SUB) {        // (i * 9 + j) * 4
                i64 x, y, more = 0;
                Node *a = factor(terms[i].n->a, &x), *b = factor(terms[i].n->b, &y);
                Term t2[MAX_TERM];
                int n2 = 0;
                i64 c = terms[i].coef, sg = terms[i].n->op == N_SUB ? -1 : 1;
                for (int k = 0; k < nt && n2 < MAX_TERM - 2; k++) {
                    if (k != i) {
                        t2[n2++] = terms[k];
                    }
                }
                if (a->op == N_CONST) {
                    more += a->k * x * c;
                } else {
                    t2[n2++] = (Term) { a, x * c };
                }
                if (b->op == N_CONST) {
                    more += sg * b->k * y * c;
                } else {
                    t2[n2++] = (Term) { b, sg * y * c };
                }
                return descend(cur, false, t, off + more, t2, n2, w, r, depth + 1);
            } else {
                rest[nr++] = terms[i];
            }
        }
        q = off / one;
        if (off - q * one < 0) {
            q--;
        }
        CE sub = ce(fmt("%s[%s]", in(cur, P_POST), index_text(idx, ni, q, one).s), P_POST, s->sub);
        bool before = split.array;
        split.array |= ni > 0;
        bool found = descend(sub, false, s->sub, off - q * one, rest, nr, w, r, depth + 1);
        split.array = before;
        return found;
    }
    return false;
}

static bool resolve(const Place *p, const Want *w, CE *r)
{
    if (p->fail || !p->have) {
        return false;
    }
    return descend(p->base, p->ptr, p->type, p->off, p->t, p->nt, w, r, 0);
}

// The object at an address, read or written with `size` bytes
// The member at `inner` of an object that starts at p, reached through the object's address
static bool object_in(const Place *p, Type *t, i64 off, i64 inner, const Want *w, CE *r, int depth)
{
    Type *s = strip(t);
    Want whole = { .size = 0, .type = t };
    CE a;

    if (depth > 8 || off < 0) {
        return false;
    }
    if (is_struct(t) && off == 0 && inner < size_of(t) && resolve(p, &whole, &a) && a.s[0] == '&' && descend(a, true, t, inner, NULL, 0, w, r, 0)) {
        size_t n = strlen(a.s);
        if (a.s[n - 1] == ']') {                           // p[i - 1].x and p[1].x take two steps anyway
            const char *q = a.s + n - 2;
            while (q > a.s && isdigit((u8) *q)) {
                q--;
            }
            if ((q > a.s + 1 && isdigit((u8) q[1]) && *q == ' ' && (q[-1] == '-' || q[-1] == '+')) || ((*q == '[' || (*q == '-' && q[-1] == '[')) && p->ptr && !p->nt)) {
                r->s = plain(r->s);
            }
        }
        return true;
    }
    if (s->kind == T_ARRAY) {
        i64 one = size_of(s->sub);
        return one && object_in(p, s->sub, off % one, inner, w, r, depth + 1);
    }
    for (int i = 0; is_struct(t) && i < s->nm; i++) {
        int n = size_of(s->m[i].type);
        if (s->m[i].off <= off * 8 && off * 8 < s->m[i].off + n * 8 && object_in(p, s->m[i].type, off - s->m[i].off / 8, inner, w, r, depth + 1)) {
            return true;
        }
    }
    return false;
}

static bool object_at(const Place *p, i64 inner, const Want *w, CE *r)
{
    i64 size = size_of(p->type), off = p->off;

    if (p->ptr && size > 0) {
        off = ((off % size) + size) % size;
    }
    return p->type && object_in(p, p->type, off, inner, w, r, 0);
}

static int split_of(Node *n, const Place *p)
{
    i64 c = p->root_off;

    if (n->op == N_ADD && !n->left && is_const(n->b) && n->a->op == N_ADD) {
        c += n->b->k;
        n = n->a;
    }
    if (n->op != N_ADD || !n->left || !p->root) {
        return -1;
    }
    for (int k = 0; k < 2; k++) {
        Node *x = k ? n->right : n->left;
        i64 add = 0;
        if (x->op == N_ADD && is_const(x->b)) {
            add = x->b->k;
            x = x->a;
        }
        if (x == p->root && c + add >= 0 && c + add < 64) {
            return c + add;
        }
    }
    return -1;
}

// table[i - 1]: the constant part of the address points before the table
static bool moved(const Place *p, const Want *w, CE *r)
{
    Place q = *p;

    for (int i = 0; i < q.nt; i++) {                       // (i * 3 + j) * 4
        Node *n = q.t[i].n;
        if ((n->op == N_ADD || n->op == N_SUB) && q.nt < MAX_TERM) {
            i64 x, y, c = q.t[i].coef;
            Node *a = factor(n->a, &x), *b = factor(n->b, &y);
            if (a->op != N_CONST && b->op != N_CONST) {
                q.t[i] = (Term) { a, x * c };
                q.t[q.nt++] = (Term) { b, n->op == N_SUB ? -y * c : y * c };
            }
        }
    }
    for (int by = 1; by <= 3; by++) {
        for (int i = 0; i < q.nt; i++) {
            for (int sign = -1; sign <= 1; sign += 2) {
                Place t = q;
                t.t[i].n = node(N_ADD, q.t[i].n, konst(-sign * by));
                t.off += q.t[i].coef * sign * by;
                if (resolve(&t, w, r)) {
                    return true;
                }
            }
        }
    }
    return false;
}

// ((unsigned char *) p)[i * 2048 - 1], where p points to void or to bytes
static bool in_buffer(const Place *p, int size, Type *t, CE *r)
{
    if (!p->have || p->fail || !p->ptr || !size || p->off % size || !(strip(p->type)->kind == T_VOID || size_of(p->type) == 1 || strip(p->type)->kind == T_INT)) {
        return false;
    }
    for (int i = 0; i < p->nt; i++) {
        if (p->t[i].coef % size) {
            return false;
        }
    }
    CE b = ce(fmt("(%s) %s", declare(pointer_to(t), ""), in(p->base, P_UNARY)), P_UNARY, pointer_to(t));
    *r = !p->nt && !p->off ? ce(fmt("*%s", b.s), P_UNARY, t) : ce(fmt("(%s)[%s]", b.s, index_text((Term *) p->t, p->nt, p->off / size, size).s), P_POST, t);
    return true;
}

static CE place_text(Node *addr, int size, bool flt, bool uns, Type *want)
{
    Place p = { .have = false };
    Want w = { .size = size, .flt = flt, .uns = uns };
    CE r;
    int save = narrow;

    if (addr->op == N_POST && addr->k == 8) {
        CE ap = place(addr->a, addr->size, false, addr->uns, NULL);
        if (ap.t->name && eq(ap.t->name, "va_list")) {
            Type *t = flt ? &type_float : want && size_of(want) == size ? want : basic_type(size, uns);
            return ce(fmt("va_arg(%s, %s)", ap.s, declare(t, "")), P_POST, t);
        }
    }
    narrow = 0;
    Node *top = addr->op == N_ADD && is_const(addr->b) ? addr->a : addr;
    Node *symbol = top->op != N_ADD ? NULL : top->b->op == N_ADDR ? top->b : top->a->op == N_ADDR ? top->a : NULL;
    Var *table = symbol ? var_at(symbol->k, fn->file) : NULL;
    if (table && table->addr != symbol->k && is_array(table->type)) {                          // (&table[i].pos)->x
        i64 one = size_of(target(table->type));
        collect(top, 1, &p);
        narrow = save;
        if (is_struct(target(table->type)) && one && (symbol->k - table->addr) % one && p.have && !p.fail && (p.off - (symbol->k - table->addr)) % one == 0 && object_at(&p, top == addr ? 0 : addr->b->k, &w, &r)) {
            return r;
        }
        p = (Place) { .have = false };
        narrow = 0;
    }
    if (addr->via) {                                       // (&p->pos)->x
        collect(addr->a, 1, &p);
        narrow = save;
        if (p.have && !p.fail && object_at(&p, addr->b->k, &w, &r)) {
            return r;
        }
        p = (Place) { .have = false };
        narrow = 0;
    }
    collect(addr, 1, &p);
    split.want = p.nt ? split_of(addr, &p) : -1;
    narrow = save;
    if (split.want >= 0) {
        bool found = resolve(&p, &w, &r) || moved(&p, &w, &r);
        split.want = -1;
        if (found) {
            return r;
        }
    }
    if (resolve(&p, &w, &r)) {
        return r;
    }
    w.cut = true;
    if (resolve(&p, &w, &r)) {
        return r;
    }
    w.cut = false;
    if (moved(&p, &w, &r)) {
        return r;
    }
    // no member fits: a cast shows it
    Type *t = want && size_of(want) == size ? want : flt ? &type_float : basic_type(size, uns);
    if (p.have && !p.fail && p.ptr && p.nt == 0 && p.off == 0 && !is_struct(p.type)) {
        return ce(fmt("*(%s) %s", declare(pointer_to(t), ""), in(p.base, P_UNARY)), P_UNARY, t);
    }
    if (p.have && !p.fail && p.ptr && size_of(p.type) == 1) {
        w = (Want) { .size = 0, .type = p.type };
        if (resolve(&p, &w, &r)) {
            return ce(fmt("*(%s) %s", declare(pointer_to(t), ""), in(r, P_UNARY)), P_UNARY, t);
        }
    }
    if (size && in_buffer(&p, size, t, &r)) {
        return r;
    }
    if (addr->op == N_CONST) {
        return ce(fmt("*(volatile %s) 0x%X", declare(pointer_to(t), ""), (u32) addr->k), P_UNARY, t);
    }
    CE a = rv(addr, NULL);
    if (size == 16) {                                      // Sony's code clears a tag as one quadword
        return ce(fmt("*(u_long128 *) %s", in(a, P_UNARY)), P_UNARY, t);
    }
    problem("an address without a matching member");
    return ce(fmt("*(%s) %s /* ?? */", declare(pointer_to(t), ""), in(a, P_UNARY)), P_UNARY, t);
}

static CE place(Node *addr, int size, bool flt, bool uns, Type *want)
{
    Split outer = split;                                   // this may be the index of another one
    CE r;

    split = (Split) { -1, 0, false, false };
    r = place_text(addr, size, flt, uns, want);
    split = outer;
    return r;
}

static bool bit_field(Node *addr, int bit, int bits, CE *r)
{
    Place p = { .have = false };
    Want w = { .bit = bit, .bits = bits };
    int before_problems = problems;
    const char *text = problem_text;
    bool ok;

    collect(addr, 1, &p);
    ok = resolve(&p, &w, r);
    problems = before_problems;
    problem_text = text;
    return ok;
}

// The address of whatever object starts exactly there, the largest first
static bool natural_type(const Place *p, Type *t, i64 off, CE *r, int depth)
{
    Type *s = strip(t);
    Want w = { .size = 0, .type = t };

    if (depth > 8) {
        return false;
    }
    if (resolve(p, &w, r)) {
        return true;
    }
    if (s->kind == T_ARRAY) {
        return natural_type(p, s->sub, off, r, depth + 1);
    }
    if (s->kind == T_STRUCT || s->kind == T_UNION) {
        for (int i = 0; i < s->nm; i++) {
            int n = size_of(s->m[i].type);
            if (s->m[i].off <= off * 8 && off * 8 < s->m[i].off + n * 8 && natural_type(p, s->m[i].type, is_array(s->m[i].type) && size_of(target(s->m[i].type)) ? (off - s->m[i].off / 8) % size_of(target(s->m[i].type)) : off - s->m[i].off / 8, r, depth + 1)) {
                return true;
            }
        }
    }
    return false;
}

static CE natural_address(const Place *p)
{
    CE r;
    i64 off = p->off, size = size_of(p->type);

    if (p->nt == 0 && p->off == 0) {
        if (p->ptr) {
            return p->base;
        }
        if (is_array(p->type)) {
            return ce(p->base.s, p->base.prec, pointer_to(target(p->type)));
        }
        return ce(fmt("&%s", in(p->base, P_UNARY)), P_UNARY, pointer_to(p->type));
    }
    if (p->ptr && size && p->nt == 0 && off % size == 0) {
        return ce(fmt("%s %c %lld", in(p->base, P_ADD), off < 0 ? '-' : '+', (long long) (llabs(off) / size)), P_ADD, pointer_to(p->type));
    }
    if (p->ptr && size) {
        off = ((off % size) + size) % size;
    }
    if (natural_type(p, p->type, off, &r, 0)) {
        return r;
    }
    return ce(NULL, 0, NULL);
}

static CE address_value(Node *n, Type *want)
{
    Place p = { .have = false };
    CE r;
    int save = narrow;

    if (n->op == N_ADDR) {
        Func *f = func_at(n->k);
        Symbol *y;
        if (f) {
            return ce(f->name, P_PRIMARY, pointer_to(new_type(T_FUNC, f->ret)));
        }
        y = symbol_at(n->k);
        if (y && y->func) {
            f = callee_at(n->k);
            if (f->no_proto) {
                problem(fmt("no prototype for %s", f->name));
            }
            return ce(y->name, P_PRIMARY, pointer_to(new_type(T_FUNC, f->ret)));
        }
        if (!var_at(n->k, fn->file)) {
            if (looks_like_string(n->k)) {
                return string_text(n->k);
            }
            if (!y) {
                return unknown(fmt("address 0x%X", (u32) n->k));
            }
        }
    }
    narrow = 0;
    collect(n, 1, &p);
    narrow = save;
    if (p.fail || !p.have) {
        return ce(NULL, 0, NULL);
    }
    if (want && is_ptr(want) && !is_void(target(want))) {
        Want w = { .size = 0, .type = target(want) };
        if (resolve(&p, &w, &r)) {
            return r;
        }
    }
    return natural_address(&p);
}

// ---------------------------------------------------------------- operators

static Type *promote(Type *t)
{
    Type *s = t ? strip(t) : &type_int;

    if (s->kind == T_ENUM) {
        return enum_is_unsigned(s) ? &type_uint : &type_int;
    }
    if (s->kind == T_INT) {
        return s->size < 4 ? &type_int : s->size == 4 ? (s->uns ? &type_uint : &type_int) : s->size == 8 ? (s->uns ? &type_ulong : &type_long) : s;
    }
    if (s->kind == T_FLOAT) {
        return s->size == 8 ? &type_double : &type_float;
    }
    return s;
}

static Type *usual(Type *a, Type *b)
{
    a = promote(a);
    b = promote(b);
    if (a->kind == T_FLOAT || b->kind == T_FLOAT) {
        return a == &type_double || b == &type_double ? &type_double : &type_float;
    }
    if (a->kind != T_INT) {
        return a;
    }
    if (b->kind != T_INT) {
        return b;
    }
    if (a->size != b->size) {
        return a->size > b->size ? a : b;
    }
    return a->uns ? a : b;
}

static Type *hint(Node *n);

static bool points(Node *n)                                // is there a pointer in this sum?
{
    if (n->op == N_ADD || n->op == N_SUB) {
        return points(n->a) || (n->op == N_ADD && points(n->b));
    }
    Type *t = n->op == N_MUL || n->op == N_SHL ? NULL : hint(n);
    return t && (is_ptr(t) || is_array(t));
}

static Type *hint(Node *n)                                 // the type of one side, to spell a constant on the other
{
    int p = problems, save = narrow;
    const char *text = problem_text;
    Type *t;

    if (n->op == N_CONST || n->op == N_FCONST) {
        return NULL;
    }
    if (n->type) {
        return n->type;
    }
    narrow = 0;
    t = n->type = rv(n, NULL).t;
    narrow = save;
    problems = p;
    problem_text = text;
    return t;
}

static CE cast_to_sign(CE e, bool uns)
{
    return cast(e, size_of(e.t) == 8 ? (uns ? &type_ulong : &type_long) : uns ? &type_uint : &type_int);
}

static CE negated(CE e);

static CE compare(Node *n)
{
    int op = n->op;
    Node *na = n->a, *nb = n->b;
    static const char *const sym[] = { "==", "!=", "<", "<", "<=", "<=", ">", ">", ">=", ">=" };
    const char *o = sym[op - N_EQ];
    bool uns = op == N_LTU || op == N_LEU || op == N_GTU || op == N_GEU, order = op >= N_LT;
    CE a, b;
    Type *u;

    if ((op == N_EQ || op == N_NE) && is_const(nb) && (nb->k == -1 || nb->k == 0xFFFFFFFF) && na->op == N_ASSIGN && na->b->op == N_ADD && is_k(na->b->b, -1)) {
        a = rv(na, NULL);                                  // the compiler makes --x != -1 of x--
        if (!strncmp(a.s, "--", 2)) {
            a = ce(fmt("%s--", a.s + 2), P_POST, a.t);
            return op == N_NE ? a : negated(a);
        }
    }
    if ((op == N_LE || op == N_GT) && is_const(nb) && nb->k >= 0xFFFF && ((nb->k + 1) & 0xFFF) == 0) {
        nb = konst(nb->k + 1);
        o = op == N_LE ? "<" : ">=";
    }
    if ((op == N_LE || op == N_GT) && is_k(nb, 0x7FFFFFFE)) {
        nb = konst(0x7FFFFFFF);
        o = op == N_LE ? "<" : ">=";
    }
    if ((op == N_EQ || op == N_NE) && na->op == N_AND && nb->op == N_EXT && nb->a->op == N_AND) {
        nb = nb->a;                                        // both are bits of a char or short: no cast needed
    }
    a = rv(na, hint(nb));
    b = zero_for(rv(nb, a.t), &a);
    if ((op == N_EQ || op == N_NE) && na->op == N_EXT && nb->op == N_EXT && na->a->op == N_AND && nb->a->op == N_AND && !strncmp(b.s, "(char) (", 8) && a.s[0] != '(') {
        b = ce(fmt("%.*s", (int) strlen(b.s) - 9, b.s + 8), P_AND, a.t);                   // the same on both sides: no cast needed
    }
    if (is_ptr(a.t) || is_ptr(b.t) || is_array(a.t)) {
        if (is_const(nb) && !is_ptr(b.t)) {
            b = number(nb->k, a.t);
        }
        if (order && !uns) {                               // pointers compare as unsigned
            a = !is_ptr(a.t) && !is_array(a.t) && promote(a.t)->uns ? cast_to_sign(a, false) : a;
            b = !is_ptr(b.t) && !is_array(b.t) && !is_const(nb) && promote(b.t)->uns ? cast_to_sign(b, false) : b;
            a = is_ptr(a.t) || is_array(a.t) ? cast(a, &type_int) : a;
            b = is_ptr(b.t) || is_array(b.t) ? is_const(nb) ? number(nb->k, NULL) : cast(b, &type_int) : b;
        }
        return ce(fmt("%s %s %s", in(a, P_SHIFT), o, in(b, P_SHIFT)), order ? P_REL : P_EQ, &type_int);
    }
    if (order) {
        u = usual(a.t, b.t);
        if (u->kind == T_INT && u->uns != uns && !(is_const(nb) && is_const(na))) {
            if (uns && is_const(nb)) {
                b = ce(fmt("%lluU", (unsigned long long) nb->k), P_PRIMARY, &type_uint);
            } else if (uns) {
                a = cast_to_sign(a, true);
            } else {
                if (promote(a.t)->uns) {
                    a = cast_to_sign(a, false);
                }
                if (promote(b.t)->uns) {
                    b = cast_to_sign(b, false);
                }
            }
        }
    }
    return ce(fmt("%s %s %s", in(a, P_SHIFT), o, in(b, P_SHIFT)), order ? P_REL : P_EQ, &type_int);
}

// c.lt.s computes a > b as b < a.  -> the compare as it was written
static bool in_loop_test;           // the condition of a for loop is being printed

static bool is_counter(const Node *n)                      // i, j, k: a comparison starts with it.  A limit such as max doesn't
{
    const Local *l = slot_owner(n->a->k, n->pc);

    return in_loop_test || (l && l->name && strlen(l->name) <= 2);
}

static Node *oriented(Node *n)
{
    Node *a = n->a, *b = n->b, *r;
    bool turn;

    if (n->wide || !((n->op >= N_LT && n->op <= N_GEU) || (n->op >= N_FLT && n->op <= N_FGE)) || is_const(b)) {
        return n;
    }
    if (n->turned) {
        turn = n->turned == 1;
    } else if (a->op == N_LOAD && b->op == N_LOAD) {
        turn = b->seq < a->seq;
    } else {
        turn = first_seq(b) < first_seq(a) || is_const(a) || (a->op == N_FCONST && b->op != N_FCONST && a->seq > b->seq);
        if (a->op == N_CALL && a->pc && !(b->op == N_LOAD && b->a->op == N_FRAME) && first_pc(b) != 0xFFFFFFFF && first_pc(b) > a->pc) {
            turn = false;                                  // the other side was only looked at after the call
        }
        if (n->op <= N_GEU && b->op == N_LOAD && b->a->op == N_FRAME && a->op != N_LOAD && a->op != N_CALL) {
            turn = true;                                   // a variable comes first: i < n + 1
        }
        if (n->op <= N_GEU && a->op == N_LOAD && a->a->op == N_FRAME && b->op != N_LOAD && b->op != N_CALL && is_counter(a)) {
            turn = false;                                  // it is only read when the other side is there
        }
    }
    if (!turn) {
        return n;
    }
    r = node(N_LT, NULL, NULL);
    *r = *n;
    r->a = b;
    r->b = a;
    r->turned = n->turned ? 2 : 0;
    switch (n->op) {
    case N_LT: r->op = N_GT; break;
    case N_LTU: r->op = N_GTU; break;
    case N_LE: r->op = N_GE; break;
    case N_LEU: r->op = N_GEU; break;
    case N_GT: r->op = N_LT; break;
    case N_GTU: r->op = N_LTU; break;
    case N_GE: r->op = N_LE; break;
    case N_GEU: r->op = N_LEU; break;
    case N_FLT: r->op = N_FGT; break;
    case N_FLE: r->op = N_FGE; break;
    case N_FGT: r->op = N_FLT; break;
    case N_FGE: r->op = N_FLE; break;
    }
    return r;
}

static bool float_is(const Node *n, float v)
{
    u32 w;

    memcpy(&w, &v, 4);
    return n->op == N_FCONST && !n->wide && (u32) n->k == w;
}

static CE float_op(Node *n)
{
    static const struct { u8 op; const char *s; int prec; } ops[] = {
        { N_FADD, "+", P_ADD }, { N_FSUB, "-", P_ADD }, { N_FMUL, "*", P_MUL }, { N_FDIV, "/", P_MUL },
        { N_FEQ, "==", P_EQ }, { N_FLT, "<", P_REL }, { N_FLE, "<=", P_REL }, { N_FGT, ">", P_REL }, { N_FGE, ">=", P_REL }
    };
    Node *na = n->a, *nb = n->b;
    Type *full = n->wide ? &type_double : &type_float;
    const char *o = "?";
    int prec = 0, save = narrow;
    CE a, b;

    if (n->op == N_FDIV && !n->wide && n->a->op == N_FMUL && !n->a->wide && n->b->op == N_FCONST && n->a->b->op == N_FCONST) {
        bool deg = float_is(n->b, 180.0f) && float_is(n->a->b, 3.1415927f), rad = float_is(n->b, 3.1415927f) && float_is(n->a->b, 180.0f);
        if (deg || rad) {
            narrow = 0;
            a = rv(n->a->a, full);
            narrow = save;
            return ce(fmt("%s(%s)", deg ? "DEG2RAD" : "RAD2DEG", a.s), P_POST, full);
        }
    }
    n = oriented(n);
    na = n->a;
    nb = n->b;
    narrow = 0;
    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        if (ops[i].op == n->op) {
            o = ops[i].s;
            prec = ops[i].prec;
        }
    }
    if ((n->op == N_FADD || n->op == N_FMUL) && !n->wide && (n->turn || swapped(na, nb))) {
        Node *t = na;
        na = nb;
        nb = t;
    }
    if (n->op == N_FADD && !n->wide && na == nb) {         // x * 2.0f is computed as x + x
        a = rv(na, full);
        narrow = save;
        return ce(fmt("%s * 2.0f", in(is_float(a.t) ? a : cast(a, full), P_MUL)), P_MUL, full);
    }
    a = rv(na, full);
    b = rv(nb, full);
    if (is_ptr(a.t)) {
        a = cast(a, &type_int);
    }
    if (is_ptr(b.t)) {
        b = cast(b, &type_int);
    }
    if (n->wide ? !(is_float(a.t) && size_of(a.t) == 8) && !(is_float(b.t) && size_of(b.t) == 8) : !is_float(a.t) && !is_float(b.t)) {
        a = cast(a, full);                                 // at least one side has to have the type
    } else if (!n->wide && usual(a.t, b.t) == &type_double) {
        problem("a float operation on doubles");
    }
    narrow = save;
    return ce(fmt("%s %s %s", in(a, prec), o, in(b, prec + 1)), prec, prec == P_EQ || prec == P_REL ? &type_int : full);
}

static bool bit_field_read(Node *n, CE *r)
{
    Node *l;
    int lo = 0, bits;

    if (n->op == N_AND && is_const(n->b)) {
        l = n->a;
        if (l->op == N_SHR && is_const(l->b)) {
            lo = l->b->k;
            l = l->a;
        }
        bits = log2_of(n->b->k + 1);
        if (l->op == N_LOAD && bits > 0 && bits < 64) {
            return bit_field(l->a, lo, bits, r);
        }
    }
    if (n->op == N_SHR && is_const(n->b) && n->a->op == N_LOAD) {
        lo = n->b->k;
        return bit_field(n->a->a, lo, n->a->size * 8 - lo, r);
    }
    if ((n->op == N_SAR || n->op == N_SHR) && is_const(n->b) && n->a->op == N_SHL && is_const(n->a->b) && n->a->a->op == N_LOAD) {
        int w = n->wide ? 64 : 32;
        bits = w - n->b->k;
        lo = w - n->a->b->k - bits;
        return bits > 0 && lo >= 0 && bit_field(n->a->a->a, lo, bits, r);
    }
    return false;
}

// A structure, given its address or the call that returns it
static CE struct_value(Node *addr, int size, Type *want)
{
    Place p = { .have = false };
    Want w = { .size = size, .whole = true };
    CE r;

    if (addr->op == N_CALL && addr->f && is_struct(addr->f->ret)) {
        return call_text(addr);
    }
    if (addr->op == N_ASSIGN) {
        CE to = struct_value(addr->a, size, NULL), from = struct_value(addr->b, size, to.t);
        return ce(fmt("%s = %s", to.s, from.s), P_ASSIGN, to.t);
    }
    if (addr->op == N_COND) {
        CE c = condition(addr->a), a = struct_value(addr->b, size, want), b = struct_value(addr->c, size, want);
        return ce(fmt("%s ? %s : %s", in(c, P_LOR), in(a, P_COND), in(b, P_COND)), P_COND, a.t);
    }
    if (addr->via && addr->b->k) {                         // (&p->pos)->v
        collect(addr->a, 1, &p);
        if (p.have && !p.fail && object_at(&p, addr->b->k, &w, &r)) {
            return r;
        }
        p = (Place) { .have = false };
    }
    collect(addr, 1, &p);
    if (resolve(&p, &w, &r)) {
        return r;
    }
    r = addr->op == N_UNKNOWN || addr->op == N_FRAME ? ce("", 0, NULL) : rv(addr, NULL);
    if (want && r.t && (is_ptr(r.t) || strip(r.t)->kind == T_INT)) {       // *(T *) data
        return ce(fmt("*(%s) %s", declare(pointer_to(want), ""), in(r, P_UNARY)), P_UNARY, want);
    }
    problem("a structure at an unknown place");
    return ce("0 /* ?? a structure */", P_PRIMARY, &type_int);
}

// The address of a structure of up to 8 bytes that was put together in a register, or NULL
static Node *in_register(Node *n)
{
    Node *a, *b;

    if (n->op == N_LOAD) {
        return n->a;
    }
    if (n->op == N_AND || (n->op == N_SHL && n->wide) || n->op == N_EXT) {
        return in_register(n->a);
    }
    if (n->op != N_OR) {
        return NULL;
    }
    a = in_register(n->a);
    b = in_register(n->b);
    return a && b ? (a->k < b->k ? a : b) : a ? a : b;
}

// Arguments that types.h has names for.  An argument of RwRenderStateSet depends on the state.
static const struct { const char *f; int arg; const char *type; bool flags; } named_args[] = {
    { "RwCameraClear", 2, "RwCameraClearMode", true }, { "RwCameraShowRaster", 2, "RwRasterFlipMode", false }, { "RpLightCreate", 0, "RpLightType", false },
    { "RpLightSetFlags", 1, "RpLightFlag", true }, { "RwStreamFindChunk", 1, "RwCorePluginID", false }, { "RwRasterLock", 2, "RwRasterLockMode", true },
    { "RwRasterLockPalette", 1, "RwRasterLockMode", true }, { "RwIm3DTransform", 3, "RwIm3DTransformFlags", true }, { "RwRasterCreate", 3, "", true },
    { "RwImageFindRasterFormat", 1, "RwRasterType", false }, { "RwRasterSetFromImage", 9, "", false }
};
static const struct { const char *state, *type; } states[] = {
    { "SRCBLEND", "RwBlendFunction" }, { "DESTBLEND", "RwBlendFunction" }, { "TEXTUREFILTER", "RwTextureFilterMode" }, { "SHADEMODE", "RwShadeMode" },
    { "TEXTUREADDRESS", "RwTextureAddressMode" }, { "TEXTUREADDRESSU", "RwTextureAddressMode" }, { "TEXTUREADDRESSV", "RwTextureAddressMode" }, { "FOGTYPE", "RwFogType" },
    { "TEXTUREPERSPECTIVE", NULL }, { "ZTESTENABLE", NULL }, { "ZWRITEENABLE", NULL }, { "VERTEXALPHAENABLE", NULL }, { "FOGENABLE", NULL }
};

static const char *enum_value(const char *type, i64 k, bool flags)
{
    Type *t = find_named(type, false);
    const char *s;
    char *r = "";

    if (!t && !(t = find_named(type, true))) {
        return NULL;
    }
    if ((s = enum_name(t, k)) != NULL) {
        return s;
    }
    for (i64 bit = 1; flags && bit <= k; bit <<= 1) {
        if (k & bit) {
            s = enum_name(t, bit);
            if (!s) {
                return NULL;
            }
            r = fmt("%s%s%s", r, r[0] ? " | " : "", s);
        }
    }
    return r[0] ? r : NULL;
}

static const char *raster_flags(i64 k)                     // a type, a format and more
{
    const char *type = enum_value("RwRasterType", k & 7, false), *format = k & 0xF00 ? enum_value("RwRasterFormat", k & 0xF00, false) : "", *more = "";

    if (k & 0xF000) {
        more = enum_value("RwRasterFormat", k & 0xF000, true);
    }
    if (!type || !format || !more || k & ~0xFF07LL || !k) {
        return NULL;
    }
    return fmt("%s%s%s%s%s", type, format[0] ? " | " : "", format, more[0] ? " | " : "", more);
}

static const char *named_argument(const char *f, int arg, i64 k, const char *first)
{
    if (eq(f, "RwRenderStateSet") && arg == 1 && !strncmp(first, "rwRENDERSTATE", 13)) {
        for (size_t i = 0; i < sizeof(states) / sizeof(states[0]); i++) {
            if (eq(states[i].state, first + 13)) {
                const char *s = states[i].type ? enum_value(states[i].type, k, false) : k == 0 ? "FALSE" : k == 1 ? "TRUE" : NULL;
                return s ? fmt("(void *) %s", s) : NULL;
            }
        }
    }
    for (size_t i = 0; i < sizeof(named_args) / sizeof(named_args[0]); i++) {
        if (named_args[i].arg == arg && eq(named_args[i].f, f)) {
            return named_args[i].type[0] ? enum_value(named_args[i].type, k, named_args[i].flags) : raster_flags(k);
        }
    }
    return NULL;
}

static bool whole_object(Node *n, i64 size, CE *r)         // the object at this address with exactly this size
{
    Place p = { .have = false };
    Want w = { .size = size, .whole = true };
    int save = narrow;
    bool ok;

    if (n->op == N_ADDR && !var_at(n->k, fn->file)) {
        return false;
    }
    narrow = 0;
    collect(n, 1, &p);
    ok = size > 0 && resolve(&p, &w, r);
    narrow = save;
    return ok;
}

// The conversion in a format string that an argument belongs to
static int conversion(const char *format, int arg)
{
    for (const char *p = format; *p; p++) {
        if (*p != '%') {
            continue;
        }
        for (p++; *p && strchr("-+ #0123456789.lh", *p); p++) {
        }
        if (!*p) {
            break;
        }
        if (*p != '%' && arg-- == 0) {
            return *p;
        }
    }
    return 0;
}

static CE call_text(Node *n)
{
    Func *f = n->f;
    char *s = "";
    const char *first = "", *of = NULL, *format = NULL;
    int format_arg = 0, size_arg = f && (eq(f->name, "memcpy") || eq(f->name, "memset") || eq(f->name, "memmove")) && n->nargs == 3 ? 2 : f && eq(f->name, "bzero") && n->nargs == 2 ? 1 : 0;
    CE fun;
    Type *ret;
    int save = narrow;

    narrow = 0;
    if (f) {
        if (f->no_proto) {
            problem(fmt("no prototype for %s", f->name));
        }
        fun = ce(f->name, P_PRIMARY, NULL);
        ret = f->ret;
    } else {
        fun = rv(n->a, NULL);
        ret = is_ptr(fun.t) && strip(target(fun.t))->kind == T_FUNC ? target(target(fun.t)) : &type_int;
        if (!is_ptr(fun.t) || strip(target(fun.t))->kind != T_FUNC) {
            problem("a call through something that isn't a function pointer");
        }
    }
    for (int i = 0; i < n->nargs; i++) {
        Type *t = f && i < f->np && !(f->undeclared && is_float(f->p[i].type)) ? f->p[i].type : NULL;
        Node *v = n->arg[i];
        CE a;
        if (t && is_struct(t) && size_of(t) > 8) {
            a = struct_value(v, size_of(t), t);
        } else if (t && is_struct(t) && v->op == N_CALL) {
            a = call_text(v);
        } else if (t && is_struct(t)) {
            Node *w = in_register(v);
            a = w ? struct_value(w, size_of(t), t) : unknown("a structure in a register");
        } else if (!t && v->op == N_F2D) {
            a = rv(v->a, NULL);                            // float arguments become double by themselves
        } else {
            CE whole;
            const char *name = f && v->op == N_CONST ? named_argument(f->name, i, v->k, first) : NULL;
            if (name) {
                a = ce(name, name[0] == '(' ? P_UNARY : strchr(name, '|') ? P_OR : P_PRIMARY, t);
            } else if (i < 2 && size_arg && v->op != N_CONST && (size_arg == 2 || !i) && is_const(n->arg[size_arg]) && whole_object(v, n->arg[size_arg]->k, &whole)) {
                bool all = whole.s[0] == '*' && is_struct(whole.t);
                a = is_array(whole.t) ? whole : all ? ce(whole.s + 1, P_UNARY, pointer_to(whole.t)) : ce(fmt("&%s", plain(in(whole, P_UNARY))), P_UNARY, pointer_to(whole.t));
                if (!i) {
                    of = whole.s;
                }
            } else if (i == size_arg && i && of) {
                a = ce(fmt("sizeof(%s)", of), P_UNARY, &type_uint);
            } else if (!t && format && conversion(format, i - format_arg - 1) == 's' && v->op != N_LOAD && v->op != N_CALL) {
                a = rv(v, pointer_to(&type_char));
            } else {
                a = convert(rv(v, t), t);
            }
        }
        if (!i) {
            first = a.s;
        }
        if (!format && a.s[0] == '"' && f && f->varargs && i == f->np - 1) {
            format = a.s;
            format_arg = i;
        }
        s = fmt("%s%s%s", s, i ? ", " : "", in(a, P_ASSIGN));
    }
    narrow = save;
    return ce(fmt("%s(%s)", in(fun, P_POST), s), P_POST, ret);
}

static CE assign_text(Node *to, int size, bool flt, Node *v, bool nested);

static CE negated(CE e)
{
    return ce(fmt("!%s", in(e, P_UNARY)), P_UNARY, &type_int);
}

static int count_nots(const Node *n)                       // of !(x < y), which is no x >= y for floats
{
    if (n->op == N_LAND || n->op == N_LOR) {
        return count_nots(n->a) + count_nots(n->b);
    }
    return n->op == N_LNOT && n->a->op >= N_FLT && n->a->op <= N_FGE;
}

// Variables that hold a yes or a no: the finished files write !x for them, and x == 0 for a count
static bool is_flag(const char *text)
{
    static const char *const names[] = {
        "second_service", "wall_reflect", "lefty", "lock", "drop_shot", "disp", "lob_shot", "pickup", "powerful", "let", "use",
        "hit_simulate", "change_volley", "pass_by_lob", "after_play", "tie_break", "not_back", "growing", "ipt_discon", "cam_enable",
        "done", "boot", "intro_vs_mode", "front_run", "arrive_net", "arrive_wall", "hit", "side_step", "bound_in", "loop",
        "SkinSystemInited", "z_hit", "load_ball_end", "ball_stop", "growth_end", "end_plyr", "at_pos_ok", "adjust_z", "special", "net",
        "sw", "skip", "force_single_hand", "slip", "unable", "grunting", "disp_help", "disp_quit_yn", "mc_init", "active", "allclear",
        "aflag", "bang", "ipt_mtap", "ipt_enable", "ipt_vblank_call", "trng_skip_ok", "isEnd"
    };
    const char *p = text + strlen(text);
    size_t n;

    while (p > text && (isalnum((u8) p[-1]) || p[-1] == '_')) {
        p--;
    }
    n = strlen(p);
    if (!n || eq(p, "mem_backward_search_sw")) {
        return false;
    }
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (eq(p, names[i])) {
            return true;
        }
    }
    return !strncmp(p, "is_", 3) || !strncmp(p, "flg_", 4) || !strncmp(p, "flag_", 5) || !strncmp(p, "chk_lob", 7) || !strncmp(p, "chk_move", 8) || eq(p, "chk_smash") || (n > 3 && eq(p + n - 3, "_sw")) || (n > 5 && eq(p + n - 5, "_flag"));
}

static Node *de_morgan(Node *n)                            // !(a && b) as !a || !b
{
    if (n->op == N_LAND || n->op == N_LOR) {
        return node(n->op == N_LAND ? N_LOR : N_LAND, de_morgan(n->a), de_morgan(n->b));
    }
    return negate(n);
}

static CE condition(Node *n);

static CE without(Node *n)                                 // !n
{
    CE e;

    if (n->op == N_FEQ) {
        e = rv(n, NULL);
        char *p = strstr(e.s, " == ");
        if (p && !strstr(p + 1, " == ")) {
            return ce(fmt("%s != %s", dupn(e.s, p - e.s), p + 4), P_EQ, &type_int);
        }
    }
    return negated(condition(n));
}

static Node *a_load(Node *n)
{
    while (n->op == N_EXT) {
        n = n->a;
    }
    return n;
}

// c >= 48 && c < 58, for the digits and the letters
static bool char_range(Node *n, CE *r)
{
    static const char ends[][2] = { { '0', '9' }, { 'a', 'z' }, { 'A', 'Z' }, { 'a', 'f' }, { 'A', 'F' } };
    Node *p, *q;
    CE x;

    if (n->op != N_LAND) {
        return false;
    }
    p = oriented(n->a);
    q = oriented(n->b);
    if ((p->op != N_GE && p->op != N_GT) || (q->op != N_LT && q->op != N_LE) || !is_const(p->b) || !is_const(q->b) || !equal(a_load(p->a), a_load(q->a))) {
        return false;
    }
    i64 lo = p->b->k + (p->op == N_GT), hi = q->b->k - (q->op == N_LT);
    for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++) {
        if (lo == ends[i][0] && hi == ends[i][1]) {
            x = rv(p->a, NULL);
            if (lo == '0') {
                digit_of = a_load(p->a);
            }
            *r = ce(fmt("%s >= '%c' && %s <= '%c'", in(x, P_SHIFT), (char) lo, in(x, P_SHIFT), (char) hi), P_LAND, &type_int);
            return true;
        }
    }
    return false;
}

static CE condition(Node *n)
{
    CE a, b;

    if (char_range(n, &a)) {
        return a;
    }
    if ((n->op == N_NE || n->op == N_EQ) && is_k(n->b, 0) && n->a->op == N_ASSIGN) {
        a = rv(n->a, NULL);
        if (a.prec >= P_UNARY) {                           // --n, n--
            return n->op == N_NE ? a : negated(a);
        }
        return ce(fmt("(%s) %s %s", a.s, n->op == N_NE ? "!=" : "==", is_ptr(a.t) ? "NULL" : "0"), P_EQ, &type_int);
    }
    switch (n->op) {
    case N_NE:
        if (is_k(n->b, 0)) {
            a = rv(n->a, NULL);
            if (n->a->op == N_AND || is_ptr(a.t) || n->a->op == N_CALL || n->a->op == N_LOAD) {
                return a;
            }
        }
        break;
    case N_EQ:
        if (is_k(n->b, 0)) {
            a = rv(n->a, NULL);
            if (is_ptr(a.t) || n->a->op == N_AND || n->a->op == N_CALL || (n->a->op == N_LOAD && is_flag(a.s))) {
                return negated(a);
            }
        }
        break;
    case N_LAND: case N_LOR: {
        int prec = n->op == N_LAND ? P_LAND : P_LOR;
        bool la = n->a->op == N_LAND || n->a->op == N_LOR, lb = n->b->op == N_LAND || n->b->op == N_LOR;
        a = condition(n->a);
        b = condition(n->b);
        if (a.prec == P_AND || a.prec == P_OR || a.prec == P_XOR) {
            a = ce(fmt("(%s)", a.s), P_PRIMARY, a.t);
        }
        if (b.prec == P_AND || b.prec == P_OR || b.prec == P_XOR) {
            b = ce(fmt("(%s)", b.s), P_PRIMARY, b.t);
        }
        // && inside || gets parentheses for the reader
        return ce(fmt("%s %s %s", la && n->a->op != n->op ? fmt("(%s)", a.s) : in(a, prec), n->op == N_LAND ? "&&" : "||", lb && n->b->op != n->op ? fmt("(%s)", b.s) : lb ? b.s : in(b, prec + 1)), prec, &type_int);
    }
    case N_COMMA:                                          // keep it as it is
        return condition(n->a);
    case N_LNOT:
        if (n->a->op == N_COMMA) {
            return ce(fmt("!(%s)", condition(n->a->a).s), P_UNARY, &type_int);
        }
        if (n->a->op == N_LAND || n->a->op == N_LOR) {
            Node *flip = de_morgan(n->a);
            if (count_nots(flip) <= count_nots(n->a)) {
                return condition(flip);
            }
        }
        return without(n->a);
    }
    return rv(n, NULL);
}

// ---------------------------------------------------------------- MIN and MAX
//
// #define MIN(a, b) ((a) <= (b) ? (a) : (b)), #define MAX(a, b) ((a) >= (b) ? (a) : (b)).  The game puts the limit first,
// as in MIN(1.0f, MAX(0.0f, x)).  The compiler moves a constant to the second place of a compare, turns the condition round
// where that puts the constant last, and moves what follows, such as "* 100.0f", into the branches.

static bool any_const(const Node *n)
{
    return n && (n->op == N_CONST || n->op == N_FCONST);
}

typedef struct {
    bool least;                   // MIN
    Node *x, *y;                  // its arguments
} Extreme;

static bool extreme(Node *c, Node *yes, Node *no, Extreme *e);

static bool equal(const Node *a, const Node *b)            // the same text, calls included
{
    if (a == b) {
        return true;
    }
    if (a && b && any_const(a) && any_const(b) && !a->k && !b->k) {
        return true;                                       // 0 and 0.0f
    }
    if (!a || !b || a->op != b->op || a->k != b->k || a->size != b->size || a->wide != b->wide || a->f != b->f || a->nargs != b->nargs) {
        return false;
    }
    if (a->op == N_COND) {
        Extreme x, y;
        if (extreme(a->a, a->b, a->c, &x) && extreme(b->a, b->b, b->c, &y)) {
            return x.least == y.least && equal(x.x, y.x) && equal(x.y, y.y);
        }
        if (equal(a->a, negate(b->a)) && equal(a->b, b->c) && equal(a->c, b->b)) {
            return true;                                   // turned round
        }
    }
    for (int i = 0; i < a->nargs; i++) {
        if (!equal(a->arg[i], b->arg[i])) {
            return false;
        }
    }
    return equal(a->a, b->a) && equal(a->b, b->b) && equal(a->c, b->c);
}

static bool extreme(Node *c, Node *yes, Node *no, Extreme *e)
{
    while (c->op == N_LNOT) {
        Node *t = yes;
        yes = no;
        no = t;
        c = c->a;
    }
    c = oriented(c);
    bool ge = c->op == N_FGE || c->op == N_GE, le = c->op == N_FLE || c->op == N_LE;
    if ((c->op == N_LT || c->op == N_GT) && !any_const(c->a) && !any_const(c->b)) {              // b <= a ? b : a, turned round
        bool same = equal(yes, c->a) && equal(no, c->b);
        *e = (Extreme) { (c->op == N_LT) == same, no, yes };
        return same || (equal(yes, c->b) && equal(no, c->a));
    }
    if (!ge && !le) {
        return false;
    }
    if (equal(yes, c->a) && equal(no, c->b)) {
        *e = (Extreme) { le, yes, no };
        return true;
    }
    if (equal(yes, c->b) && equal(no, c->a) && (any_const(c->b) || c->a->op != N_LOAD || c->b->op != N_LOAD)) {
        *e = (Extreme) { ge, yes, no };
        return true;
    }
    return false;
}

static Node *make_extreme(const Node *like, bool least, Node *limit, Node *x)
{
    bool flt = like->op == N_FGE || like->op == N_FLE;
    Node *c = node(flt ? least ? N_FLE : N_FGE : least ? N_LE : N_GE, limit, x), *n;

    c->wide = like->wide;
    n = node(N_COND, c, limit);
    n->c = x;
    return n;
}

static Node *with(Node *tree, const Node *old, Node *new, int *found)          // a copy with one part exchanged
{
    Node *n;

    if (!tree) {
        return NULL;
    }
    if (equal(tree, old)) {
        ++*found;
        return new;
    }
    n = node(tree->op, NULL, NULL);
    int seq = n->seq;
    *n = *tree;
    (void) seq;
    n->type = NULL;
    n->a = with(tree->a, old, new, found);
    n->b = with(tree->b, old, new, found);
    return n;
}

static bool worked_out(const Node *n, double *v)           // the value of a constant expression, as the compiler folds it
{
    double a, b = 0;
    float f;
    u32 w;

    switch (n->op) {
    case N_CONST:
        *v = n->k;
        return true;
    case N_FCONST:
        if (n->wide) {
            memcpy(v, &n->k, 8);
        } else {
            w = n->k;
            memcpy(&f, &w, 4);
            *v = f;
        }
        return true;
    case N_FADD: case N_FSUB: case N_FMUL: case N_FDIV: case N_ADD: case N_SUB: case N_MUL:
        if (!worked_out(n->a, &a) || !worked_out(n->b, &b)) {
            return false;
        }
        a = n->op == N_FADD || n->op == N_ADD ? a + b : n->op == N_FSUB || n->op == N_SUB ? a - b : n->op == N_FMUL || n->op == N_MUL ? a * b : a / b;
        break;
    case N_FNEG: case N_F2I: case N_I2F: case N_NEG: case N_D2F: case N_F2D: case N_I2D: case N_D2I:
        if (!worked_out(n->a, &a)) {
            return false;
        }
        a = n->op == N_FNEG || n->op == N_NEG ? -a : n->op == N_F2I || n->op == N_D2I ? (double) (i64) a : a;
        break;
    default:
        return false;
    }
    *v = n->wide || n->op == N_ADD || n->op == N_SUB || n->op == N_MUL ? a : (double) (float) a;
    return true;
}

static bool comes_to(Node *tree, const Node *part, Node *value, const Node *result)
{
    int found = 0;
    double a, b;

    tree = with(tree, part, value, &found);
    return found == 1 && worked_out(tree, &a) && worked_out(result, &b) && a == b;
}

static bool unit(const Node *n, double v)
{
    double x;

    return any_const(n) && worked_out(n, &x) && x == v;
}

static bool amounts_to(const Node *a, const Node *b)       // the same value, however the compiler folded it
{
    double x, y;

    if (equal(a, b)) {
        return true;
    }
    if (worked_out(a, &x) && worked_out(b, &y)) {
        return x == y;
    }
    if ((a->op == N_FMUL || a->op == N_MUL || a->op == N_FDIV) && unit(a->b, 1)) {
        return amounts_to(a->a, b);
    }
    if ((a->op == N_FMUL || a->op == N_MUL) && unit(a->a, 1)) {
        return amounts_to(a->b, b);
    }
    if (a->op != b->op || !a->a || !a->b || !b->a || !b->b || a->wide != b->wide || a->op == N_LOAD || a->op == N_CALL || a->op == N_COND) {
        return false;
    }
    if (amounts_to(a->a, b->a) && amounts_to(a->b, b->b)) {
        return true;
    }
    return (a->op == N_FADD || a->op == N_FMUL || a->op == N_ADD || a->op == N_MUL) && amounts_to(a->a, b->b) && amounts_to(a->b, b->a);
}

// f(MIN(k, x)) comes out as "x >= k ? f(k) : f(x)", with f(k) worked out
static Node *moved_out(Node *n)
{
    Node *c = n->a, *yes = n->b, *no = n->c, *y;
    int found = 0;

    while (c->op == N_LNOT) {
        Node *t = yes;
        yes = no;
        no = t;
        c = c->a;
    }
    c = oriented(c);
    bool ge = c->op == N_FGE || c->op == N_GE, le = c->op == N_FLE || c->op == N_LE;
    if ((!ge && !le) || !any_const(c->b) || any_const(c->a)) {
        return NULL;
    }
    bool last = true;                                      // x is in the second branch
    y = with(no, c->a, c->b, &found);
    if (found != 1 || equal(no, c->a) || !amounts_to(y, yes)) {
        last = false;
        found = 0;
        y = with(yes, c->a, c->b, &found);
        if (found != 1 || equal(yes, c->a) || !amounts_to(y, no)) {
            return NULL;
        }
    }
    y = last ? make_extreme(c, ge, c->b, c->a) : make_extreme(c, le, c->a, c->b);
    found = 0;
    return with(last ? no : yes, c->a, y, &found);
}

// MIN(hi, MAX(lo, x)) and the like, with whatever was done to it afterwards.  -> NULL when it is something else
static Node *clamp(Node *n)
{
    Node *p, *q, *in, *plain, *x, *y;
    bool least;
    int found = 0;

    Node *c = n->a, *yes = n->b, *no = n->c;
    if (c->op == N_LAND || (c->op == N_LNOT && c->a->op == N_LOR)) {
        c = c->op == N_LAND ? node(N_LNOT, c, NULL) : c->a;
        yes = n->c;
        no = n->b;
    }
    if (c->op == N_LNOT && c->a->op == N_LAND) {
        c = de_morgan(c->a);
    }
    if (c->op != N_LOR || !any_const(no) || yes->op != N_COND) {
        return NULL;
    }
    p = oriented(c->a);
    q = oriented(c->b->op == N_LNOT ? c->b->a : negate(c->b));
    if (!any_const(p->b) || !any_const(q->b)) {
        return NULL;
    }
    if ((p->op == N_FLE && q->op == N_FGE) || (p->op == N_LE && q->op == N_GE)) {
        least = false;                                     // the inner one is MAX
    } else if ((p->op == N_FGE && q->op == N_FLE) || (p->op == N_GE && q->op == N_LE)) {
        least = true;
    } else {
        return NULL;
    }
    in = yes;
    if (in->a->op == N_LNOT && equal(oriented(in->a->a), p)) {
        plain = in->b;
        in = in->c;
    } else if (equal(oriented(in->a), p) || equal(oriented(negate(in->a)), p)) {
        bool turned = !equal(oriented(in->a), p);
        plain = turned ? in->b : in->c;
        in = turned ? in->c : in->b;
    } else {
        return NULL;
    }
    if (!comes_to(plain, p->a, p->b, in) || !comes_to(plain, q->a, q->b, no)) {
        return NULL;
    }
    x = make_extreme(p, least, p->b, p->a);
    y = with(q->a, p->a, x, &found);
    if (found != 1) {
        return NULL;
    }
    y = make_extreme(q, !least, q->b, y);
    found = 0;
    y = with(plain, q->a, y, &found);
    return found == 1 ? y : NULL;
}

static u32 deepest_pc(const Node *n)                        // where the evaluation of a load through a load began
{
    while (n->a && n->a->op == N_ADD && n->a->b && is_const(n->a->b)) {
        n = n->a;
    }
    return n->a && n->a->op == N_LOAD ? n->a->pc : n->pc;
}

static bool has_load(const Node *n)
{
    return n && (n->op == N_LOAD || has_load(n->a) || has_load(n->b));
}

static CE binary(Node *n, Type *want)
{
    static const struct { u8 op; const char *s; int prec; bool low; } ops[] = {
        { N_ADD, "+", P_ADD, true }, { N_SUB, "-", P_ADD, true }, { N_MUL, "*", P_MUL, true }, { N_DIV, "/", P_MUL, false },
        { N_MOD, "%", P_MUL, false }, { N_DIVU, "/", P_MUL, false }, { N_MODU, "%", P_MUL, false }, { N_AND, "&", P_AND, true },
        { N_OR, "|", P_OR, true }, { N_XOR, "^", P_XOR, true }, { N_SHL, "<<", P_SHIFT, true }, { N_SHR, ">>", P_SHIFT, false }, { N_SAR, ">>", P_SHIFT, false }
    };
    int save = narrow, i;
    CE a, b;
    Type *t;
    bool count = counting;

    for (i = 0; i < 13 && ops[i].op != n->op; i++) {
    }
    if (i == 13) {
        return unknown(fmt("operation %d", n->op));
    }
    bool low = ops[i].low, bitwise = n->op == N_AND || n->op == N_OR || n->op == N_XOR;
    const char *o = ops[i].s;
    int prec = ops[i].prec;
    if (n->op == N_AND && is_const(n->b) && want && strip(want)->kind == T_INT && strip(want)->uns && n->b->k == (size_of(want) == 1 ? 0xFF : size_of(want) == 2 ? 0xFFFF : -1)) {
        narrow = size_of(want);                            // the conversion to an unsigned char or short
        a = rv(n->a, want);
        narrow = save;
        return a;
    }
    // p->flags & x with 64-bit flags: the address of the flags comes first, then x is loaded and widened
    bool widened = bitwise && n->a->op == N_LOAD && n->a->size == 4 && n->a->a->op == N_FRAME && n->b->op == N_LOAD && n->b->size == 8 && first_pc(n->b->a) < n->a->pc;
    // p->w * q->k where k is widened: p, q, k, then w
    bool crossed = n->a->op == N_LOAD && n->b->op == N_LOAD && has_load(n->a->a) && has_load(n->b->a) && first_pc(n->b->a) < first_pc(n->a->a);
    if ((n->op == N_ADD || n->op == N_MUL || bitwise) && (widened || crossed || swapped(n->a, n->b))) {
        Node copy = *n;
        copy.a = n->b;
        copy.b = n->a;
        *n = copy;
    }
    if (n->op == N_AND && is_k(n->b, -1) && !n->wide && (save == 1 || save == 2)) {          // & 0xFF on its way into a char
        a = rv(n->a, NULL);
        return ce(fmt("%s & %s", in(a, P_UNARY), save == 1 ? "0xFF" : "0xFFFF"), P_AND, promote(a.t));
    }
    const Node *up = n->op == N_SHL && is_const(n->b) && n->a->op == N_SHR && is_const(n->a->b) && n->a->b->k == n->b->k ? n->a->a : NULL;
    if (up && up->op == N_ADD && is_k(up->b, ((i64) 1 << n->b->k) - 1)) {                  // rounded up to a multiple of 2, 4, 8, ...
        a = rv(up->a, NULL);
        return ce(fmt("((u_int) %s + %d) / %d * %d", in(a, P_UNARY), (int) up->b->k, (int) up->b->k + 1, (int) up->b->k + 1), P_MUL, &type_uint);
    }
    bool among_bits = bit_context;
    bit_context = bitwise;
    narrow = low ? save : 0;
    a = rv(n->a, bitwise ? hint(n->b) : NULL);
    narrow = low && n->op != N_SHL ? save : 0;
    if (bitwise && is_const(n->b)) {
        b = is_enum(a.t) && enum_name(a.t, n->b->k) ? number(n->b->k, a.t) : mask(n->b->k, size_of(a.t) == 8);
    } else {
        counting = is_const(n->b) && n->op != N_SHL && n->op != N_SHR && n->op != N_SAR;
        b = rv(n->b, NULL);
        counting = count;
    }
    bit_context = false;
    narrow = save;
    if (n->op == N_ADD && is_const(n->b) && n->b->k < 0) {
        o = "-";
        b = number(-n->b->k, NULL);
        const Node *last = n->a->op == N_ADD ? n->a->b : n->a;
        if (n->b->k == -'0' && digit_of && equal(a_load((Node *) last), digit_of)) {
            b = ce("'0'", P_PRIMARY, &type_int);
        }
    }
    if (n->op == N_SHL && is_const(n->b) && (n->mult ? n->mult == 1 : n->b->k <= 6 && !n->wide && !among_bits)) {     // the compiler shifts for * 2 to * 64 too
        o = "*";
        prec = P_MUL;
        b = number((i64) 1 << n->b->k, NULL);
    }
    t = n->op == N_SHL || n->op == N_SHR || n->op == N_SAR ? promote(a.t) : usual(a.t, b.t);
    if (n->op == N_SHR && n->a->op == N_LOAD && n->a->uns && n->a->size < 4) {
        // the compiler shifts an unsigned char or short as unsigned
    } else if (n->op == N_DIVU || n->op == N_MODU || n->op == N_SHR) {
        if (!t->uns) {
            a = cast_to_sign(a, true);
            t = a.t;
        }
    } else if ((n->op == N_DIV || n->op == N_MOD || n->op == N_SAR) && t->uns) {
        if (promote(a.t)->uns) {
            a = cast_to_sign(a, false);
        }
        if (n->op != N_SAR && promote(b.t)->uns) {
            b = cast_to_sign(b, false);
        }
        t = &type_int;
    }
    if (is_ptr(a.t)) {                                     // (int) p & 15
        a = cast(a, &type_int);
        t = &type_int;
    }
    if (is_ptr(b.t)) {
        b = cast(b, &type_int);
    }
    if (n->wide && size_of(t) < 8 && n->op != N_ADD && n->op != N_OR) {
        a = cast(a, &type_long);
        t = &type_long;
    }
    // bit operators get parentheses around anything that isn't a single value
    if (prec == P_AND || prec == P_OR || prec == P_XOR || prec == P_SHIFT) {
        return ce(fmt("%s %s %s", a.prec < P_UNARY && a.prec != prec ? fmt("(%s)", a.s) : a.s, o, b.prec < P_UNARY ? fmt("(%s)", b.s) : b.s), prec, t);
    }
    return ce(fmt("%s %s %s", in(a, prec), o, in(b, prec + 1)), prec, t);
}

// 1.0471976f as DEG2RAD(60.0f), when a round number of degrees gives exactly these bits
static const char *in_degrees(u32 bits)
{
    float rad;

    memcpy(&rad, &bits, 4);
    for (int k = 2; k > 0; k--) {                          // whole and half degrees
        float deg = rintf(rad * 180.0f / 3.1415927f * k) / k, back = deg * 3.1415927f;
        back /= 180.0f;
        if (back == rad && fabsf(deg) >= 1.0f && fabsf(deg) <= 720.0f) {
            u32 w;
            memcpy(&w, &deg, 4);
            return float_text(w, false).s;
        }
    }
    return NULL;
}

typedef struct {
    Node *x;                      // SIGN(x), or SIGN(-x)
    bool minus;
    double k;                     // times this constant,
    Node *by;                     // or this value
    bool negated;                 // or with a minus
} Sign;

// (x < 0 ? -1 : x > 0 ? 1 : 0) * k, with the multiplication moved into the arms
static bool is_sign(Node *n, Sign *s)
{
    Node *arm[2], *c[2];
    double v[3];
    bool less[2];

    for (int i = 0; i < 2; i++) {
        Node *yes, *no;
        if (n->op == N_COND) {
            c[i] = n->a;
            yes = n->b;
            no = n->c;
        } else if (i && (n->op == N_FLT || n->op == N_FGT)) {
            c[i] = n;                                      // x > 0.0f ? 1 : 0
            yes = konst(1);
            no = konst(0);
        } else {
            return false;
        }
        while (c[i]->op == N_LNOT) {
            Node *t = yes;
            yes = no;
            no = t;
            c[i] = c[i]->a;
        }
        c[i] = oriented(c[i]);
        if ((c[i]->op != N_FLT && c[i]->op != N_FGT) || c[i]->wide || !float_is(c[i]->b, 0.0f)) {
            return false;
        }
        less[i] = c[i]->op == N_FLT;
        arm[i] = yes;
        n = no;
    }
    if (less[0] == less[1] || !equal(c[0]->a, c[1]->a)) {
        return false;
    }
    *s = (Sign) { .x = c[0]->a, .minus = !less[0] };       // the test for > came first: the argument has a minus
    if ((arm[0]->op == N_MUL || arm[0]->op == N_FMUL) && (unit(arm[0]->b, -1)) && equal(arm[0]->a, arm[1])) {
        s->by = arm[1];
        return is_k(n, 0) || (any_const(n) && !n->k) || (n->op == N_FMUL && equal(n->a, arm[1]) && unit(n->b, 0));
    }
    if (!any_const(arm[0]) || !any_const(arm[1]) || !any_const(n)) {
        return false;
    }
    if (!worked_out(arm[0], &v[0]) || !worked_out(arm[1], &v[1]) || !worked_out(n, &v[2]) || v[2] != 0 || v[0] != -v[1] || v[0] == 0) {
        return false;
    }
    s->k = v[1];
    if (s->k < 0 && !s->minus && !(n->op == N_FCONST && (u32) n->k == 0x80000000)) {
        s->negated = true;                                 // -SIGN(x): SIGN(x) * -1.0f would have given -0.0f
        s->k = -s->k;
    }
    return true;
}

static CE sign_text(const Sign *s, bool whole)
{
    CE a = rv(s->x, &type_float), r;

    if (s->minus) {
        a = ce(fmt("-%s", in(a, P_UNARY)), P_UNARY, a.t);
    }
    r = ce(fmt("SIGN(%s)", a.s), P_POST, &type_int);
    if (s->negated) {
        r = ce(fmt("-%s", r.s), P_UNARY, &type_int);
    }
    if (s->by) {
        a = rv(s->by, NULL);
        return ce(fmt("%s * %s", in(a, P_MUL), r.s), P_MUL, a.t);
    }
    if (s->k != 1.0) {
        float f = s->k;
        u32 w;
        memcpy(&w, &f, 4);
        r = ce(fmt("%s * %s", r.s, whole ? fmt("%d", (int) s->k) : float_text(w, false).s), P_MUL, whole ? &type_int : &type_float);
    }
    return r;
}

static bool value_for(Node *n, const Node *x, i64 v, i64 *r);

// s == 0 ? 0 : s < 0 ? 2 : 1 for a sign: SIGN2COURSE(s)
static Node *course_of(Node *n, Sign *sign)
{
    Node *c = n->a, *yes = n->b, *no = n->c, *s = NULL;
    i64 v;

    if (is_const(n->b) == is_const(n->c)) {
        return NULL;
    }
    for (; c->op == N_LNOT; c = c->a) {
        Node *t = yes;
        yes = no;
        no = t;
    }
    if (c->op == N_LOR && is_k(no, 0) && yes->op == N_COND) {              // the sign is written out as well
        Node *p = c->a, *q = c->b;
        if (p->op == N_FLT && q->op == N_FGT && float_is(p->b, 0.0f) && float_is(q->b, 0.0f) && equal(p->a, q->a) && yes->a->op == N_LAND && is_k(yes->b, 1) && is_k(yes->c, 2)) {
            *sign = (Sign) { .x = p->a, .k = 1 };
            return p->a;
        }
        return NULL;
    }
    s = (c->op == N_NE || c->op == N_EQ) && is_k(c->b, 0) ? c->a : c->op == N_LOAD ? c : NULL;
    sign->x = NULL;
    if (!s || !value_for(n, s, 0, &v) || v != 0) {
        return NULL;
    }
    for (int k = 1; k < 5; k++) {
        if (!value_for(n, s, k, &v) || v != 1 || !value_for(n, s, -k, &v) || v != 2) {
            return NULL;
        }
    }
    return s;
}

// The value of nested tests of x for one x; false when there is anything else in it
static bool value_for(Node *n, const Node *x, i64 v, i64 *r)
{
    i64 a, b;

    if (equal(n, x)) {
        *r = v;
        return true;
    }
    if (n->op == N_CONST) {
        *r = n->k;
        return true;
    }
    if (n->op == N_COND) {
        return value_for(n->a, x, v, &a) && value_for(a ? n->b : n->c, x, v, r);
    }
    if (n->op == N_LNOT) {
        return value_for(n->a, x, v, &a) && (*r = !a, true);
    }
    if (n->op < N_EQ || n->op > N_GEU || n->op == N_LTU || n->op == N_LEU || n->op == N_GTU || n->op == N_GEU || !value_for(n->a, x, v, &a) || !value_for(n->b, x, v, &b)) {
        return false;
    }
    *r = n->op == N_EQ ? a == b : n->op == N_NE ? a != b : n->op == N_LT ? a < b : n->op == N_LE ? a <= b : n->op == N_GT ? a > b : a >= b;
    return true;
}

// Whole numbers: the compiler changes the limits by one, x >= 9 ? 8 : x is MIN(8, x)
static Node *whole_clamp(Node *n)
{
    Node *c = n->a, *x, *r, *like = node(N_GE, NULL, NULL);
    i64 lo = 0, hi = 0, v;
    bool has_lo = false, has_hi = false;

    while (c->op == N_LNOT) {
        c = c->a;
    }
    if (c->op < N_LT || c->op > N_GE || (is_const(c->a) == is_const(c->b))) {
        return NULL;
    }
    x = is_const(c->a) ? c->b : c->a;
    if (value_for(n, x, -0x40000000, &v) && v != -0x40000000) {
        lo = v;
        has_lo = true;
    }
    if (value_for(n, x, 0x40000000, &v) && v != 0x40000000) {
        hi = v;
        has_hi = true;
    }
    if ((!has_lo && !has_hi) || (has_lo && has_hi && lo >= hi) || (has_lo && has_hi && !(n->b->op == N_COND || n->c->op == N_COND))) {
        return NULL;
    }
    for (int k = 0; k < 14; k++) {
        i64 at = (k < 7 ? lo : hi) + k % 7 - 3, right = at;
        right = has_lo && right < lo ? lo : right;
        right = has_hi && right > hi ? hi : right;
        if (!value_for(n, x, at, &v) || v != right) {
            return NULL;
        }
    }
    if (!has_lo || !has_hi) {
        return make_extreme(like, has_hi, konst(has_hi ? hi : lo), x);
    }
    bool top = n->b->op == N_CONST ? n->b->k == hi : n->c->op == N_CONST && n->c->k == hi;           // the outer one is MIN
    r = make_extreme(like, !top, konst(top ? lo : hi), x);
    return make_extreme(like, top, konst(top ? hi : lo), r);
}

static CE frame_of(CE e)                                   // atomic->object.object.parent, clump->object.parent
{
    static const struct { const char *path, *macro; } macros[] = { { "->object.object.parent", "RpAtomicGetFrame" }, { "->object.parent", "RpClumpGetFrame" } };
    size_t n = strlen(e.s);

    for (int i = 0; i < 2; i++) {
        size_t m = strlen(macros[i].path);
        if (n > m && !strcmp(e.s + n - m, macros[i].path)) {
            return ce(fmt("%s(%s)", macros[i].macro, dupn(e.s, n - m)), P_POST, pointer_to(find_named("RwFrame", false)));
        }
    }
    return ce(NULL, 0, NULL);
}

static CE rv(Node *n, Type *want)
{
    CE a, b;
    Type *t;
    int save = narrow;

    if (!n) {
        return unknown("a missing value");
    }
    switch (n->op) {
    case N_CONST:
        return number(n->k, want);
    case N_FCONST:
        a = float_text(n->k, n->wide);
        if (looks_folded(a.s, n->k, n->wide)) {
            const char *deg = n->wide ? NULL : in_degrees(n->k);
            if (deg) {
                return ce(fmt("DEG2RAD(%s)", deg), P_POST, &type_float);
            }
            folded++;
            a.s = fmt("%s /* ?? folded */", a.s);
        }
        return a;
    case N_PARAM:
        for (int i = 0; i < fn->np; i++) {
            if (fn->p[i].arg == n->k) {
                fn->p[i].used = true;
                return ce(fn->p[i].name, P_PRIMARY, fn->p[i].type);
            }
        }
        return unknown("a parameter register");
    case N_ADDR: case N_FRAME:
        a = address_value(n, want);
        return a.s ? a : unknown("the address of a temporary");
    case N_LOAD:
        a = place(n->a, n->size, n->flt, n->uns, want);
        t = strip(a.t);
        if (t->kind == T_PTR && (b = frame_of(a)).s) {
            return b;
        }
        if (narrow && size_of(a.t) >= n->size && n->size >= narrow) {
            return a;
        }
        if (n->flt && t->kind != T_FLOAT && !raw_bits) {   // the bits of something else, read as a float
            return ce(fmt("*(float *) &%s", in(a, P_UNARY)), P_UNARY, &type_float);
        }
        if (n->size == 4 && n->uns && t->kind == T_PTR) {  // lwu: widened without a sign
            return cast(cast(a, &type_uint), &type_ulong);          // without the first cast it is lw
        }
        if (n->flt || t->kind == T_FLOAT || t->kind == T_PTR || t->kind == T_STRUCT) {
            return a;
        }
        if (size_of(a.t) > n->size) {                      // only the low part is read
            return cast(a, basic_type(n->size, n->uns));
        }
        if (n->size < 4 && t->kind == T_INT && t->uns != n->uns) {
            return cast(a, basic_type(n->size, n->uns));
        }
        if (n->size == 4 && n->uns && t->kind == T_INT && !t->uns) {
            return cast(a, &type_uint);
        }
        return a;
    case N_CALL:
        return call_text(n);
    case N_POST:
        a = place(n->a, n->size, n->flt, n->uns, NULL);
        t = strip(a.t);
        if (a.t->name && eq(a.t->name, "va_list") && n->k > 0) {
            return ce(fmt("va_arg_next(%s)", a.s), P_POST, a.t);
        }
        if (llabs(n->k) != (t->kind == T_PTR ? size_of(t->sub) : 1)) {
            problem("++ by an odd step");
        }
        return ce(fmt("%s%s", in(a, P_POST), n->k < 0 ? "--" : "++"), P_POST, a.t);
    case N_ASSIGN:
        return assign_text(n->a, n->size, n->flt, n->b, true);
    case N_NEG: case N_COM:
        a = rv(n->a, NULL);
        return ce(fmt("%c%s", n->op == N_NEG ? '-' : '~', a.s[0] == '-' ? fmt("(%s)", a.s) : in(a, P_UNARY)), P_UNARY, promote(a.t));
    case N_FNEG:
        a = rv(n->a, NULL);
        return ce(fmt("-%s", a.s[0] == '-' ? fmt("(%s)", a.s) : in(a, P_UNARY)), P_UNARY, a.t);
    case N_LNOT:
        return without(n->a);
    case N_ABS: case N_FABS: case N_FSQRT:
        narrow = 0;
        a = rv(n->a, NULL);
        narrow = save;
        return ce(fmt("%s(%s)", n->op == N_ABS ? "abs" : n->op == N_FABS ? n->wide ? "fabs" : "fabsf" : "sqrtf", a.s), P_POST, n->op == N_ABS ? &type_int : n->wide ? &type_double : &type_float);
    case N_EXT:
        t = basic_type(n->size, n->uns);
        if (narrow && n->size >= narrow) {
            return rv(n->a, want);
        }
        narrow = n->size;
        if (want && strip(want)->kind == T_INT && size_of(want) == n->size && strip(want)->uns == n->uns) {
            a = rv(n->a, want);
        } else {
            a = cast(rv(n->a, NULL), t);
        }
        narrow = save;
        return a;
    case N_I2F: case N_I2D: case N_U2F:
        narrow = 0;
        raw_bits = true;
        a = rv(n->a, NULL);
        raw_bits = false;
        narrow = save;
        t = promote(a.t);
        if (t->kind == T_INT && t->uns != (n->op == N_U2F)) {
            a = cast_to_sign(a, n->op == N_U2F);
        }
        return want && is_float(want) ? a : cast(a, n->op == N_I2D ? &type_double : &type_float);
    case N_F2D:
        a = rv(n->a, NULL);
        return want && is_float(want) ? a : cast(a, &type_double);
    case N_D2F:
        a = rv(n->a, &type_double);
        return want && is_float(want) && size_of(want) == 4 && is_float(a.t) && size_of(a.t) == 8 ? a : cast(a, &type_float);
    case N_F2I: case N_D2I: case N_F2U:
        narrow = 0;
        a = rv(n->a, NULL);
        narrow = save;
        return cast(a, n->op == N_F2U ? &type_uint : &type_int);
    case N_FADD: case N_FSUB: case N_FMUL: case N_FDIV: case N_FEQ: case N_FLT: case N_FLE: case N_FGT: case N_FGE:
        return float_op(n);
    case N_EQ: case N_NE: case N_LT: case N_LTU: case N_LE: case N_LEU: case N_GT: case N_GTU: case N_GE: case N_GEU:
        narrow = 0;
        a = compare(oriented(n));
        narrow = save;
        return a;
    case N_LAND: case N_LOR:
        narrow = 0;
        a = condition(n);
        narrow = save;
        return a;
    case N_COND: {
        CE c;
        Extreme e;
        Node *t, *x, *yes = n->b, *no = n->c, *test = n->a;
        Sign sign;
        if (is_sign(n, &sign)) {
            return sign_text(&sign, is_const(n->b) || is_const(n->c));
        }
        if ((x = course_of(n, &sign)) != NULL) {
            a = sign.x ? sign_text(&sign, true) : rv(x, NULL);
            return ce(fmt("SIGN2COURSE(%s)", a.s), P_POST, &type_int);
        }
        t = clamp(n);
        if (t) {
            return rv(t, want);
        }
        if (!extreme(n->a, n->b, n->c, &e) && (t = moved_out(n)) != NULL) {
            return rv(t, want);
        }
        if (!extreme(n->a, n->b, n->c, &e) && (t = whole_clamp(n)) != NULL) {
            return rv(t, want);
        }
        if (extreme(n->a, n->b, n->c, &e)) {
            Type *other = any_const(e.x) ? hint(e.y) : NULL;
            a = rv(e.x, want ? want : other);
            b = rv(e.y, want ? want : a.t);
            return ce(fmt("%s(%s, %s)", e.least ? "MIN" : "MAX", a.s, b.s), P_POST, usual(a.t, b.t));
        }
        while (test->op == N_LNOT && test->a->op >= N_FEQ && test->a->op <= N_FGE) {               // !(x > y) ? b : a is the same code
            t = yes;
            yes = no;
            no = t;
            test = test->a;
        }
        Node *cmp = oriented(test);
        if (cmp->op == N_FGT && !cmp->wide && float_is(cmp->b, 0.0f) && no->op == N_FNEG && equal(yes, cmp->a) && equal(no->a, cmp->a)) {
            a = rv(cmp->a, &type_float);
            return ce(fmt("ABS(%s)", a.s), P_POST, a.t);
        }
        narrow = 0;
        c = condition(test);
        narrow = save;
        a = rv(yes, want ? want : is_const(yes) ? hint(no) : NULL);
        b = rv(no, want ? want : a.t);
        return ce(fmt("%s ? %s : %s", in(c, P_LOR), in(a, P_COND), in(b, P_COND)), P_COND, yes->op == N_CONST ? b.t : a.t);
    }
    case N_PTRDIFF:
        a = rv(n->a, NULL);
        b = rv(n->b, NULL);
        if (is_ptr(a.t) && is_ptr(b.t) && size_of(target(a.t)) == n->k) {
            return ce(fmt("%s - %s", in(a, P_ADD), in(b, P_MUL)), P_ADD, &type_int);
        }
        problem("a pointer difference of another size");
        return ce(fmt("(%s - %s) / %lld", in(a, P_ADD), in(b, P_MUL), (long long) n->k), P_MUL, &type_int);
    case N_UNKNOWN:
        return unknown("a value from an unknown register");
    }

    // integer arithmetic
    if (bit_field_read(n, &a)) {
        return a;
    }
    if (n->op == N_ADD || n->op == N_SUB) {
        Type *x = hint(n->a), *y = hint(n->b);
        bool px = x && (is_ptr(x) || is_array(x)), py = y && (is_ptr(y) || is_array(y));
        if (n->op == N_SUB && px && py) {
            a = rv(n->a, NULL);
            b = rv(n->b, NULL);
            if (size_of(target(x)) != 1 || !same_type(target(x), target(y))) {
                a = cast(a, &type_int);
                b = cast(b, &type_int);
            }
            return ce(fmt("%s - %s", in(a, P_ADD), in(b, P_MUL)), P_ADD, &type_int);
        }
        if (n->op == N_ADD && want && n->right && n->right->op == N_LOAD && n->right->a->op != N_FRAME && n->left && !is_const(n->left) &&
            n->left->op != N_LOAD && n->right->pc && deepest_pc(n->right) > n->left->pc) {         // i + p: the pointer was fetched last
            Type *z = hint(n->right);
            i64 k, one = z && is_ptr(z) ? size_of(target(z)) : 0;
            Node *f = one ? factor(n->left, &k) : NULL;
            if (f && k == one) {
                a = rv(f, NULL);
                b = rv(n->right, NULL);
                return ce(fmt("%s + %s", in(a, P_ADD), in(b, P_MUL)), P_ADD, b.t);
            }
        }
        if (n->op == N_SUB && px && !is_const(n->b) && size_of(target(x))) {                     // p - i * 4, not &p[i * -4]
            i64 k, one = size_of(target(x));
            Node *f = factor(n->b, &k);
            if (k % one == 0 && f->op != N_CONST) {
                a = rv(n->a, NULL);
                b = rv(f, NULL);
                if (k / one != 1) {
                    b = ce(fmt("%s * %lld", in(b, P_MUL), (long long) (k / one)), P_MUL, b.t);
                }
                return ce(fmt("%s - %s", in(a, P_ADD), in(b, P_MUL)), P_ADD, pointer_to(target(x)));
            }
        }
        if (px || py || (want && points(n)) || n->a->op == N_ADDR || n->a->op == N_FRAME || n->b->op == N_ADDR || n->b->op == N_FRAME) {
            a = address_value(n, want);
            if (a.s) {
                return a;
            }
        }
    }
    if (n->op == N_SAR && is_k(n->b, 5) && n->a->op == N_CALL && n->a->f && eq(n->a->f->name, "RND_Generate") && n->a->nargs == 1 && is_k(n->a->arg[0], 0)) {
        return ce("RANDOM()", P_POST, &type_int);
    }
    if (n->op == N_SAR && is_const(n->b) && n->a->op == N_SUB) {           // p - q
        Type *x = hint(n->a->a), *y = hint(n->a->b);
        if (is_ptr(x) && is_ptr(y) && size_of(target(x)) == 1 << n->b->k) {
            a = rv(n->a->a, NULL);
            b = rv(n->a->b, NULL);
            return ce(fmt("%s - %s", in(a, P_ADD), in(b, P_MUL)), P_ADD, &type_int);
        }
    }
    return binary(n, want);
}

// ---------------------------------------------------------------- assignments

static bool bit_field_write(Node *to, int size, Node *v, CE *lv, Node **value)
{
    Node *keep, *x = NULL;
    u64 mk, all = size == 8 ? ~0ULL : size == 4 ? 0xFFFFFFFFu : size == 2 ? 0xFFFF : 0xFF;
    int lo, bits;

    if (v->op == N_OR && is_const(v->b) && v->a->op == N_LOAD && same(v->a->a, to)) {
        mk = v->b->k & all;                                // every bit set
        if (!mk) {
            return false;
        }
        lo = __builtin_ctzll(mk);
        bits = __builtin_popcountll(mk);
        *value = konst(bits < 63 ? (1LL << bits) - 1 : -1);
        return bit_field(to, lo, bits, lv);
    }
    if (v->op == N_OR) {
        keep = v->a;
        x = v->b;
        if (!(keep->op == N_AND && keep->a->op == N_LOAD && same(keep->a->a, to)) && x->op == N_AND) {
            Node *t = keep;
            keep = x;
            x = t;
        }
    } else {
        keep = v;
    }
    if (keep->op != N_AND || !is_const(keep->b) || keep->a->op != N_LOAD || !same(keep->a->a, to)) {
        return false;
    }
    mk = ~(u64) keep->b->k & all;
    if (!mk) {
        return false;
    }
    lo = __builtin_ctzll(mk);
    bits = __builtin_popcountll(mk);
    if (!bit_field(to, lo, bits, lv)) {
        return false;
    }
    if (!x) {
        *value = konst(0);
    } else if (is_const(x)) {
        *value = konst((i64) ((u64) (x->k & all) >> lo));
    } else {
        if (x->op == N_SHL && is_const(x->b) && x->b->k == lo) {
            x = x->a;
        }
        if (x->op == N_AND && is_const(x->b) && (u64) x->b->k == (mk >> lo)) {
            x = x->a;
        }
        *value = x;
    }
    return true;
}

static bool has_choice(const Node *n)
{
    return n && n->op != N_LOAD && n->op != N_CALL && (n->op == N_COND || has_choice(n->a) || has_choice(n->b));
}

static bool plain_step;           // 2.9: x->y += 1, not x->y++

static CE assign_text(Node *to, int size, bool flt, Node *v, bool nested)
{
    if (fn->varargs && v->op == N_FRAME && v->k == fn_frame - 8 * (8 - fn->np)) {              // where the unnamed arguments start
        CE ap = place(to, size, flt, false, NULL);
        return ce(fmt("va_start(%s, %s)", ap.s, fn->p[fn->np - 1].name), P_POST, &type_void);
    }
    static const struct { u8 op; const char *s; } ops[] = {
        { N_ADD, "+=" }, { N_SUB, "-=" }, { N_MUL, "*=" }, { N_DIV, "/=" }, { N_MOD, "%=" }, { N_DIVU, "/=" }, { N_MODU, "%=" }, { N_AND, "&=" },
        { N_OR, "|=" }, { N_XOR, "^=" }, { N_SHL, "<<=" }, { N_SHR, ">>=" }, { N_SAR, ">>=" }, { N_FADD, "+=" }, { N_FSUB, "-=" }, { N_FMUL, "*=" }, { N_FDIV, "/=" }
    };
    CE l, r;
    Node *val, *x = v, *old;
    int save = narrow;

    narrow = 0;
    if (bit_field_write(to, size, v, &l, &val)) {
        r = rv(val, l.t);
        narrow = save;
        return ce(fmt("%s = %s", l.s, in(r, P_ASSIGN)), P_ASSIGN, l.t);
    }
    l = place(to, size, flt, false, NULL);
    if (size_of(l.t) > size && !is_struct(l.t)) {
        problem("a store into part of a variable");
    }
    if (x->op == N_EXT && size_of(l.t) == x->size) {
        x = x->a;
    }
    if (x->op == N_D2F && x->a->wide) {                    // f *= 0.5
        x = x->a;
    }
    if (x->op == N_COND) {                                 // f *= MIN(1.0f, x), once the multiplication is out of the branches
        Node *y = clamp(x);
        y = y ? y : moved_out(x);
        if (y) {
            v = x = y;
        }
        if (y && (x->op == N_FMUL || x->op == N_FADD) && x->b->op == N_LOAD && same(x->b->a, to)) {
            x = node(y->op, y->b, y->a);
            x->wide = y->wide;
        }
    }
    if ((x->op == N_FMUL || x->op == N_FADD) && !x->wide && x->b->op == N_LOAD && same(x->b->a, to) && has_choice(x->a)) {
        Node *y = node(x->op, x->b, x->a);                 // d += x * (c ? -1.0f : 1.0f), also moved into the branches
        x = y;
    }
    old = x->op == N_LOAD || x->op == N_CALL ? NULL : x->a;
    if (old && old->op == N_F2D) {
        old = old->a;
    }
    if (old && old->op == N_LOAD && same(old->a, to)) {
        Type *t = strip(l.t);
        if (x->op == N_ADD && is_const(x->b)) {
            i64 k = x->b->k, one = t->kind == T_PTR ? size_of(t->sub) : 1;
            if (one && (k == one || k == -one) && !plain_step) {
                narrow = save;
                return nested ? ce(fmt("%s%s", k < 0 ? "--" : "++", in(l, P_UNARY)), P_UNARY, l.t) : ce(fmt("%s%s", in(l, P_POST), k < 0 ? "--" : "++"), P_POST, l.t);
            }
            if (one && k % one == 0) {
                k /= one;
                narrow = save;
                return ce(fmt("%s %s %lld", l.s, k < 0 ? "-=" : "+=", (long long) (k < 0 ? -k : k)), P_ASSIGN, l.t);
            }
        }
        for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]) && t->kind != T_PTR; i++) {
            if (ops[i].op != x->op) {
                continue;
            }
            const char *o = ops[i].s;
            bool bitwise = x->op == N_AND || x->op == N_OR || x->op == N_XOR;
            narrow = size < 4 && (bitwise || x->op == N_ADD || x->op == N_SUB || x->op == N_MUL) ? size : 0;
            if (x->op == N_SHL && is_const(x->b) && (x->mult ? x->mult == 1 : x->b->k <= 6 && !x->wide)) {
                o = "*=";
                r = number(1LL << x->b->k, NULL);
            } else if (bitwise && is_const(x->b)) {
                r = is_enum(l.t) && enum_name(l.t, x->b->k) ? number(x->b->k, l.t) : mask(x->b->k, size == 8);
            } else {
                r = rv(x->b, x->op >= N_FADD && x->op <= N_FDIV ? (x->wide ? &type_double : &type_float) : NULL);
            }
            narrow = save;
            return ce(fmt("%s %s %s", l.s, o, in(r, P_ASSIGN)), P_ASSIGN, l.t);
        }
    }
    narrow = size < 4 && !flt ? size : 0;
    r = zero_for(convert(rv(v, l.t), l.t), &l);
    narrow = save;
    if (is_ptr(l.t) && r.prec == P_ADD && !strncmp(r.s, fmt("%s + ", l.s), strlen(l.s) + 3) && !strpbrk(r.s + strlen(l.s) + 3, " ")) {
        return ce(fmt("%s += %s", l.s, r.s + strlen(l.s) + 3), P_ASSIGN, l.t);
    }
    if (is_ptr(l.t) && v->op == N_SUB && r.prec == P_ADD && !strncmp(r.s, fmt("%s - ", l.s), strlen(l.s) + 3)) {
        return ce(fmt("%s -= %s", l.s, r.s + strlen(l.s) + 3), P_ASSIGN, l.t);
    }
    return ce(fmt("%s = %s", l.s, in(r, P_ASSIGN)), P_ASSIGN, l.t);
}

static CE copy_text(St *s)
{
    CE a, b;
    int before = problems;
    const char *text = problem_text;

    a = struct_value(s->to, s->size, NULL);
    b = struct_value(s->e, s->size, a.t);
    if (problems > before && s->to->op != N_INIT && s->e->op != N_INIT && s->e->op != N_ASSIGN) {           // no structure there: it was a call
        problems = before;
        problem_text = text;
        a = rv(s->to, NULL);
        b = rv(s->e, NULL);
        return ce(fmt("memcpy(%s, %s, %d)", a.s, b.s, s->size), P_POST, &type_void);
    }

    if (is_array(a.t)) {
        problem("an array copied as a whole");
    }
    if (size_of(a.t) <= 8 && !same_type(a.t, b.t) && is_struct(b.t)) {
        problem("structures of two types");
    }
    return ce(fmt("%s = %s", a.s, b.s), P_ASSIGN, a.t);
}

#endif
