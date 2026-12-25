// elf.h -- read a 32-bit little-endian ELF file and the project's config/*.csv tables
//
//   Elf e;
//   if (!elf_open(&e, game_exe())) die("%s", elf_error);
//   const uint8_t *code = elf_at(&e, f->addr, f->size);
//
// Everything stays loaded until the program ends, so names and pointers can be kept.

#ifndef HH_ELF_H
#define HH_ELF_H

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ELF_API static __attribute__((unused))

#include "game.h"

typedef struct {
    const char *name;
    uint32_t type, flags, addr, offset, size, link, info, align, entsize;
} ElfSection;

enum { ELF_NOTYPE, ELF_OBJECT, ELF_FUNC, ELF_SECTION };      // ElfSymbol.type

typedef struct {
    const char *name;
    uint32_t addr, size;
    uint8_t type, bind;                                      // bind: 0 local, 1 global, 2 weak
    uint16_t section;                                        // 0: not defined in this file
} ElfSymbol;

typedef struct {
    const char *path;
    uint8_t *data;
    size_t size;
    ElfSection *sections;
    int nsections;
    ElfSymbol *symbols;                                      // in the file's order, as relocations number them
    int nsymbols;
    uint32_t gp;                                             // the value of _gp, or 0
    int *by_addr, *by_name, nsorted;                         // the named, defined symbols
} Elf;

typedef struct {
    uint32_t addr, size;
    int is_static;
    const char *file, *name, *text;                          // text: the prototype or the declaration
} HhRow;                                                     // a row of functions.csv or variables.csv

static char elf_error[600];

ELF_API __attribute__((noreturn, format(printf, 1, 2))) void die(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(2);
}

ELF_API void *xalloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (!p) {
        die("out of memory");
    }
    return p;
}

// Read a whole file, with a zero byte after it. NULL if it can't be read.
ELF_API char *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    size_t cap = 1 << 16, n = 0, got;
    if (!fseek(f, 0, SEEK_END) && ftell(f) > 0) {
        cap = (size_t) ftell(f) + 1;
    }
    rewind(f);
    char *d = xalloc(cap + 1);
    while ((got = fread(d + n, 1, cap - n, f)) > 0) {
        n += got;
        if (n == cap && !(d = realloc(d, (cap *= 2) + 1))) {
            die("out of memory");
        }
    }
    fclose(f);
    d[n] = 0;
    if (size) {
        *size = n;
    }
    return d;
}

ELF_API uint32_t get32(const void *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

ELF_API uint32_t get16(const void *p)
{
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}

static const Elf *elf_sorting;

static int elf_cmp_addr(const void *a, const void *b)
{
    const ElfSymbol *x = &elf_sorting->symbols[*(const int *) a], *y = &elf_sorting->symbols[*(const int *) b];
    return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : *(const int *) a - *(const int *) b;
}

static int elf_cmp_name(const void *a, const void *b)
{
    const ElfSymbol *x = &elf_sorting->symbols[*(const int *) a], *y = &elf_sorting->symbols[*(const int *) b];
    int c = strcmp(x->name, y->name);
    return c ? c : *(const int *) a - *(const int *) b;
}

ELF_API const ElfSection *elf_section(const Elf *e, const char *name)
{
    for (int i = 0; i < e->nsections; i++) {
        if (!strcmp(e->sections[i].name, name)) {
            return &e->sections[i];
        }
    }
    return NULL;
}

// The defined symbol with this name, or NULL. A global one goes before a file's static of the same name.
ELF_API const ElfSymbol *elf_symbol(const Elf *e, const char *name)
{
    int lo = 0, hi = e->nsorted;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (strcmp(e->symbols[e->by_name[mid]].name, name) < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const ElfSymbol *found = NULL;
    for (; lo < e->nsorted && !strcmp(e->symbols[e->by_name[lo]].name, name); lo++) {
        const ElfSymbol *s = &e->symbols[e->by_name[lo]];
        if (!found || (!found->bind && s->bind)) {
            found = s;
        }
    }
    return found;
}

// The bytes at an address, or NULL when [addr, addr + size) is not in the file (.bss, or outside every section).
ELF_API const uint8_t *elf_at(const Elf *e, uint32_t addr, uint32_t size)
{
    for (int i = 0; i < e->nsections; i++) {
        const ElfSection *s = &e->sections[i];
        if ((s->flags & 2) && s->type != 8 && s->addr <= addr && (uint64_t) addr + size <= (uint64_t) s->addr + s->size) {
            return e->data + s->offset + (addr - s->addr);
        }
    }
    return NULL;
}

// The section that holds an address (.bss included), or NULL.
ELF_API const ElfSection *elf_section_at(const Elf *e, uint32_t addr)
{
    for (int i = 0; i < e->nsections; i++) {
        const ElfSection *s = &e->sections[i];
        if ((s->flags & 2) && s->addr <= addr && addr < s->addr + s->size) {
            return s;
        }
    }
    return NULL;
}

// The symbol that starts at an address or, failing that, whose recorded size covers it. NULL if there is none.
// Among several at one address: functions and objects first, then global ones.
ELF_API const ElfSymbol *elf_symbol_at(const Elf *e, uint32_t addr)
{
    int lo = 0, hi = e->nsorted;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (e->symbols[e->by_addr[mid]].addr <= addr) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const ElfSymbol *best = NULL;
    int best_rank = -1;
    for (int i = lo - 1, back = 0; i >= 0 && back < 64; i--, back++) {
        const ElfSymbol *s = &e->symbols[e->by_addr[i]];
        int exact = s->addr == addr;
        if (!exact && best && best->addr == addr) {
            break;
        }
        if (exact || (s->size && addr < s->addr + s->size)) {
            int rank = 8 * exact + 4 * (s->type == ELF_FUNC || s->type == ELF_OBJECT) + 2 * (s->bind != 0) + (s->size != 0);
            if (rank > best_rank) {
                best = s;
                best_rank = rank;
            }
        }
    }
    return best;
}

// 1 when the file was read. Otherwise 0, with the reason in elf_error.
ELF_API int elf_open(Elf *e, const char *path)
{
    memset(e, 0, sizeof *e);
    e->path = strdup(path);
    e->data = (uint8_t *) read_file(path, &e->size);
    if (!e->data) {
        snprintf(elf_error, sizeof elf_error, "can't read %.500s", path);
        return 0;
    }
    const uint8_t *d = e->data;
    if (e->size < 52 || memcmp(d, "\x7f" "ELF\1\1", 6)) {
        snprintf(elf_error, sizeof elf_error, "%s is not a 32-bit little-endian ELF file", path);
        return 0;
    }
    uint32_t off = get32(d + 32), ent = get16(d + 46), num = get16(d + 48), strx = get16(d + 50);
    if (!num || ent < 40 || strx >= num || (uint64_t) off + (uint64_t) ent * num > e->size) {
        snprintf(elf_error, sizeof elf_error, "%s has no usable section table", path);
        return 0;
    }
    e->nsections = (int) num;
    e->sections = xalloc(num * sizeof *e->sections);
    uint32_t names = get32(d + off + strx * ent + 16);
    for (uint32_t i = 0; i < num; i++) {
        const uint8_t *h = d + off + i * ent;
        ElfSection *s = &e->sections[i];
        s->name = names + get32(h) < e->size ? (const char *) d + names + get32(h) : "";
        s->type = get32(h + 4);
        s->flags = get32(h + 8);
        s->addr = get32(h + 12);
        s->offset = get32(h + 16);
        s->size = get32(h + 20);
        s->link = get32(h + 24);
        s->info = get32(h + 28);
        s->align = get32(h + 32);
        s->entsize = get32(h + 36);
        if (s->type != 8 && s->type != 0 && (uint64_t) s->offset + s->size > e->size) {
            snprintf(elf_error, sizeof elf_error, "%s is cut short: section %s runs past its end", path, s->name);
            return 0;
        }
    }
    const ElfSection *st = elf_section(e, ".symtab");
    if (st && st->link < num) {
        const char *strs = (const char *) d + e->sections[st->link].offset;
        e->nsymbols = (int) (st->size / 16);
        e->symbols = xalloc((size_t) e->nsymbols * sizeof *e->symbols);
        e->by_addr = xalloc((size_t) e->nsymbols * sizeof(int));
        e->by_name = xalloc((size_t) e->nsymbols * sizeof(int));
        for (int i = 0; i < e->nsymbols; i++) {
            const uint8_t *p = d + st->offset + 16 * i;
            ElfSymbol *s = &e->symbols[i];
            s->name = get32(p) < e->sections[st->link].size ? strs + get32(p) : "";
            s->addr = get32(p + 4);
            s->size = get32(p + 8);
            s->type = p[12] & 15;
            s->bind = p[12] >> 4;
            s->section = (uint16_t) get16(p + 14);
            if (s->section && s->name[0] && s->type <= ELF_FUNC) {
                e->by_addr[e->nsorted] = e->by_name[e->nsorted] = i;
                e->nsorted++;
            }
        }
        elf_sorting = e;
        qsort(e->by_addr, (size_t) e->nsorted, sizeof(int), elf_cmp_addr);
        qsort(e->by_name, (size_t) e->nsorted, sizeof(int), elf_cmp_name);
        const ElfSymbol *gp = elf_symbol(e, "_gp");
        const ElfSection *info = elf_section(e, ".reginfo");
        e->gp = gp ? gp->addr : info && info->size >= 24 ? get32(d + info->offset + 20) : 0;       // SN's linker makes no symbol for it
    }
    return 1;
}

// The folder that has tools/: HH_ROOT, or two levels above this program (build/bin), or the current folder.
ELF_API const char *hh_top(void)
{
    static char root[4096];
    if (!root[0]) {
        const char *env = getenv("HH_ROOT");
        ssize_t n = env ? 0 : readlink("/proc/self/exe", root, sizeof root - 32);
        if (env) {
            snprintf(root, sizeof root, "%s", env);
        } else if (n > 0) {
            root[n] = 0;
            for (int up = 0; up < 3; up++) {
                char *slash = strrchr(root, '/');
                if (slash) {
                    *slash = 0;
                }
            }
            char probe[4200];
            snprintf(probe, sizeof probe, "%s/config/functions.csv", root);
            if (access(probe, R_OK)) {
                strcpy(root, ".");
            }
        } else {
            strcpy(root, ".");
        }
    }
    return root;
}

// The folder of the release that is being worked on: games/NAME when HH_GAME names one, otherwise the project's own.
ELF_API const char *hh_root(void)
{
    static char root[4300];
    if (!root[0]) {
        const char *game = getenv("HH_GAME");
        if (game && *game) {
            snprintf(root, sizeof root, "%s/games/%s", hh_top(), game);
            if (access(root, R_OK)) {
                die("there is no %s (HH_GAME)", root);
            }
        } else {
            snprintf(root, sizeof root, "%s", hh_top());
        }
    }
    return root;
}

// A path that all releases share; the result can be kept.
ELF_API const char *hh_shared(const char *rel)
{
    size_t n = strlen(hh_top()) + strlen(rel) + 2;
    char *p = xalloc(n);
    snprintf(p, n, "%s/%s", hh_top(), rel);
    return p;
}

// A path inside the release's folder; absolute paths are returned as they are. The result can be kept.
ELF_API const char *hh_path(const char *rel)
{
    if (rel[0] == '/') {
        return strdup(rel);
    }
    size_t n = strlen(hh_root()) + strlen(rel) + 2;
    char *p = xalloc(n);
    snprintf(p, n, "%s/%s", hh_root(), rel);
    return p;
}

// One string out of config/game.json: "name" or "exe".
ELF_API const char *game_setting(const char *key)
{
    char *text = read_file(hh_path("config/game.json"), NULL), want[64], *p, *end;
    snprintf(want, sizeof want, "\"%s\"", key);
    if (!text || !(p = strstr(text, want)) || !(p = strchr(p + strlen(want), '"')) || !(end = strchr(++p, '"'))) {
        die("%s has no %s", hh_path("config/game.json"), key);
    }
    *end = 0;
    return p;
}

// Does the release's compiler round an array of an aligned type up? 2.96 does, 2.9 doesn't: see ROUNDS in tools/extract.py
ELF_API int game_rounds(void)
{
    static int known;
    if (!known) {
        char *text = read_file(hh_path("config/toolchain.json"), NULL), *cc = text ? strstr(text, "\"cc\"") : NULL;
        char *old = cc ? strstr(cc, "gcc2.9") : NULL;
        known = old && old[6] != '6' && old < cc + strcspn(cc, "\n") ? 1 : 2; // "cc" alone: every release has the assembler of gcc2.9
        free(text);
    }
    return known == 2;
}

// The retail executable. In a git worktree the main checkout's copy will do.
ELF_API const char *game_exe(void)
{
    static char other[4400];
    const char *exe = game_setting("exe"), *game = getenv("HH_GAME"), *path;
    snprintf(other, sizeof other, "orig/%s", exe);
    path = hh_path(other);
    if (access(path, R_OK)) {
        char *link = read_file(hh_shared(".git"), NULL), *dir = link ? strstr(link, "gitdir: ") : NULL, *cut, in[300] = "";
        if (dir && (cut = strstr(dir, "/.git/"))) {
            *cut = 0;
            dir += 8;
            if (game && *game) {
                snprintf(in, sizeof in, "/games/%s", game);
            }
            if (dir[1] == ':') {
                snprintf(other, sizeof other, "/mnt/%c%s%s/orig/%s", dir[0] | 32, dir + 2, in, exe);
            } else {
                snprintf(other, sizeof other, "%s%s/orig/%s", dir, in, exe);
            }
            path = other;
        }
    }
    return path;
}

// Split the next CSV row in place into at most `max` fields; returns how many it had, 0 at the end.
ELF_API int csv_next(char **at, char **field, int max)
{
    char *p = *at;
    int n = 0;
    if (!*p) {
        return 0;
    }
    for (;;) {
        char *out = p, *start = p;
        if (*p == '"') {
            start = out = ++p;
            while (*p && !(*p == '"' && p[1] != '"')) {
                p += *p == '"';                              // a doubled quote stands for one
                *out++ = *p++;
            }
            p += *p == '"';
        } else {
            while (*p && *p != ',' && *p != '\n' && *p != '\r') {
                p++;
            }
            out = p;
        }
        char stop = *p;
        if (stop) {
            p++;
        }
        *out = 0;
        if (n < max) {
            field[n] = start;
        }
        n++;
        if (stop != ',') {
            if (stop == '\r' && *p == '\n') {
                p++;
            }
            *at = p;
            return n;
        }
    }
}

// Load config/functions.csv or config/variables.csv, in address order. `table` is "functions" or "variables".
ELF_API HhRow *hh_table(const char *table, int *count)
{
    char rel[64], *f[8];
    snprintf(rel, sizeof rel, "config/%s.csv", table);
    const char *path = hh_path(rel);
    char *text = read_file(path, NULL);
    if (!text) {
        die("can't read %s (run python tools/extract.py)", path);
    }
    int cap = 0, n = 0;
    for (char *p = text; *p; p++) {
        cap += *p == '\n';
    }
    HhRow *rows = xalloc((size_t) (cap + 1) * sizeof *rows);
    csv_next(&text, f, 8);
    for (int got; (got = csv_next(&text, f, 8)) > 0;) {
        if (got >= 6) {
            rows[n++] = (HhRow) {(uint32_t) strtoul(f[0], NULL, 16), (uint32_t) strtoul(f[1], NULL, 10), f[3][0] != 0, f[2], f[4], f[5]};
        }
    }
    *count = n;
    return rows;
}

#endif
