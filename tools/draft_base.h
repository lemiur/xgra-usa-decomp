// draft_base.h -- memory, strings and the retail executable, for tools/draft.c

#ifndef DRAFT_BASE_H
#define DRAFT_BASE_H

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int64_t i64;
typedef uint64_t u64;

static void die(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(2);
}

// Nothing is ever freed: a run lasts a second or two.
static void *mem(size_t n)
{
    static char *p;
    static size_t left;
    void *r;

    n = (n + 15) & ~(size_t) 15;
    if (n > left) {
        left = n > (1 << 22) ? n : (1 << 22);
        p = calloc(1, left);
        if (!p) {
            die("out of memory");
        }
    }
    r = p;
    p += n;
    left -= n;
    return r;
}

#define NEW(T) ((T *) mem(sizeof(T)))

// A growing array: GROW makes room for one more element.
#define GROW(arr, n, cap) \
    do { \
        if ((n) >= (cap)) { \
            int cap_ = (cap) ? (cap) * 2 : 8; \
            void *p_ = mem(sizeof(*(arr)) * cap_); \
            if (n) { \
                memcpy(p_, (arr), sizeof(*(arr)) * (n)); \
            } \
            (arr) = p_; \
            (cap) = cap_; \
        } \
    } while (0)

static char *dupn(const char *s, size_t n)
{
    char *r = mem(n + 1);

    memcpy(r, s, n);
    return r;
}

static char *fmt(const char *f, ...)
{
    va_list ap;
    int n;
    char *r;

    va_start(ap, f);
    n = vsnprintf(NULL, 0, f, ap);
    va_end(ap);
    r = mem(n + 1);
    va_start(ap, f);
    vsnprintf(r, n + 1, f, ap);
    va_end(ap);
    return r;
}

// Text built piece by piece
typedef struct {
    char *s;
    size_t n, cap;
} Text;

static void text_add(Text *t, const char *s)
{
    size_t k = strlen(s);

    if (t->n + k + 1 > t->cap) {
        t->cap = (t->n + k + 64) * 2;
        t->s = realloc(t->s, t->cap);
        if (!t->s) {
            die("out of memory");
        }
    }
    memcpy(t->s + t->n, s, k + 1);
    t->n += k;
}

static char *text_done(Text *t)
{
    char *r = dupn(t->s ? t->s : "", t->n);

    free(t->s);
    *t = (Text) { NULL, 0, 0 };
    return r;
}

// The release was compiled by GCC 2.9. It leaves every jump over an else in the code, so nothing has to be told from the lines, and it doesn't
// round an array of an aligned type up
static bool old_compiler;

static bool eq(const char *a, const char *b)
{
    return a && b && strcmp(a, b) == 0;
}

static u8 *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    u8 *d;
    long n;

    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = calloc(1, n + 1);
    if (!d || fread(d, 1, n, f) != (size_t) n) {
        die("cannot read %s", path);
    }
    fclose(f);
    if (size) {
        *size = n;
    }
    return d;
}

static u16 rd16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 rd32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32) p[3] << 24; }
static u64 rd64(const u8 *p) { return rd32(p) | (u64) rd32(p + 4) << 32; }

// ---------------------------------------------------------------- the executable

typedef struct {
    const char *name;
    u32 type, flags, addr, off, size, link, info;
} Section;

typedef struct {
    const char *name;
    u32 addr, size;
    bool func, global;
} Symbol;

static u8 *exe;
static Section *sections;
static int n_sections;
static Symbol *symbols;           // by address
static int n_symbols;
static u32 gp_value;

static int by_addr(const void *a, const void *b)
{
    const Symbol *x = a, *y = b;

    return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : (int) y->global - (int) x->global;
}

static Section *section_named(const char *name)
{
    for (int i = 0; i < n_sections; i++) {
        if (eq(sections[i].name, name)) {
            return &sections[i];
        }
    }
    return NULL;
}

static Section *section_at(u32 addr)
{
    for (int i = 0; i < n_sections; i++) {
        Section *s = &sections[i];
        if (s->flags & 2 && addr >= s->addr && addr < s->addr + s->size) {
            return s;
        }
    }
    return NULL;
}

// The bytes at an address, or NULL when the file has none there (.bss)
static const u8 *at(u32 addr)
{
    Section *s = section_at(addr);

    return s && s->type != 8 ? exe + s->off + (addr - s->addr) : NULL;
}

static void load_exe(const char *path)
{
    u32 off;
    int ent, strx;
    const char *names;
    Section *st;

    exe = read_file(path, NULL);
    if (!exe || memcmp(exe, "\177ELF", 4)) {
        die("%s is missing or not an ELF file", path);
    }
    off = rd32(exe + 32);
    ent = rd16(exe + 46);
    n_sections = rd16(exe + 48);
    strx = rd16(exe + 50);
    sections = mem(sizeof(Section) * n_sections);
    names = (char *) exe + rd32(exe + off + strx * ent + 16);
    for (int i = 0; i < n_sections; i++) {
        const u8 *r = exe + off + i * ent;
        sections[i] = (Section) { names + rd32(r), rd32(r + 4), rd32(r + 8), rd32(r + 12), rd32(r + 16), rd32(r + 20), rd32(r + 24), rd32(r + 28) };
    }
    st = section_named(".symtab");
    symbols = mem(sizeof(Symbol) * (st->size / 16 + 1));
    for (u32 p = st->off; p < st->off + st->size; p += 16) {
        const u8 *r = exe + p;
        const char *n = (char *) exe + sections[st->link].off + rd32(r);
        if (rd32(r) && rd16(r + 14)) {
            if (eq(n, "_gp")) {
                gp_value = rd32(r + 4);
            }
            if ((r[12] & 15) <= 2) {
                symbols[n_symbols++] = (Symbol) { n, rd32(r + 4), rd32(r + 8), (r[12] & 15) == 2, r[12] >> 4 };
            }
        }
    }
    qsort(symbols, n_symbols, sizeof(Symbol), by_addr);
    if (!gp_value && section_named(".reginfo")) {          // SN's linker makes no symbol for it
        gp_value = rd32(exe + section_named(".reginfo")->off + 20);
    }
}

static Symbol *symbol_at(u32 addr)
{
    int lo = 0, hi = n_symbols;

    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (symbols[m].addr < addr) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }
    return lo < n_symbols && symbols[lo].addr == addr ? &symbols[lo] : NULL;
}

// A symbol every file can see
static Symbol *symbol_named(const char *name)
{
    static Symbol **table;
    u32 h = 5381, mask = 0xFFFF;

    if (!table) {
        table = mem(sizeof(*table) * (mask + 1));
        for (int i = 0; i < n_symbols; i++) {
            u32 k = 5381;
            if (!symbols[i].global) {
                continue;                                  // two files' statics can share a name
            }
            for (const char *s = symbols[i].name; *s; s++) {
                k = k * 33 + (u8) *s;
            }
            for (k &= mask; table[k]; k = (k + 1) & mask) {
            }
            table[k] = &symbols[i];
        }
    }
    for (const char *s = name; *s; s++) {
        h = h * 33 + (u8) *s;
    }
    for (h &= mask; table[h]; h = (h + 1) & mask) {
        if (eq(table[h]->name, name)) {
            return table[h];
        }
    }
    return NULL;
}

#endif
