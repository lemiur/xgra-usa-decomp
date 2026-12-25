// match_game.h -- the retail game, one compiled unit, and whether a function in the second is the same as in the first
//
// The rules are the ones compare.py documents, written separately so that each program can check the other.

#ifndef MATCH_GAME_H
#define MATCH_GAME_H

#include <iconv.h>

#include "elf.h"
#include "match_dis.h"

enum { R_32 = 2, R_26 = 4, R_HI16 = 5, R_LO16 = 6, R_GPREL16 = 7, R_LITERAL = 8 };
enum { SEC_BSS = 8, SEC_REL = 9, SHN_COMMON = 0xFF00 };
enum { N_SO = 0x64, N_GSYM = 0x20, N_FUN = 0x24, N_STSYM = 0x26, N_LCSYM = 0x28, N_SOL = 0x84, N_RSYM = 0x40, N_LSYM = 0x80, N_PSYM = 0xA0, N_LBRAC = 0xC0, N_RBRAC = 0xE0 };

// ---------------------------------------------------------------- debug records

typedef struct {
    uint32_t addr;
    int line, number;                                        // number: its place among the records
    const char *header;                                      // the line is one of this file, from an inline function; NULL: of the function's own file
} Line;

typedef struct {
    uint32_t func, addr;
    const char *name;
    int number;
    char kind;                                               // 'p' a parameter, 'v' a variable, '{' and '}' of a marked block
} Event;

typedef struct {
    const char *func, *name;
    int offset;                                              // from the top of the stack frame, so negative
} Local;

typedef struct {
    const char *file, *func, *name;
    uint32_t addr;
} Inner;                                                     // a static variable declared inside a function

typedef struct {
    const char *file, *func, *name;                          // func: only for a static declared inside one
    uint32_t addr;                                           // 0 for a global: its record doesn't have it
    char kind;                                               // F function, G global, D static with a value, B without, R const
    char in_header;
} Defined;                                                   // what a file defines, in the order of its records

typedef struct {
    Line *lines;                                             // in address order
    int nlines;
    Local *locals;
    int nlocals;
    Inner *inner;
    int ninner;
    Defined *defined;
    int ndefined;
    Event *events;                                           // as recorded, and sorted by function
    int nevents;
} Debug;

static void *grow(void *p, int n, size_t each)
{
    if (n == 0 || (n >= 64 && !(n & (n - 1)))) {
        p = realloc(p, (size_t) (n ? 2 * n : 64) * each);
        if (!p) {
            die("out of memory");
        }
    }
    return p;
}

static char *copy(const char *s, size_t n)
{
    char *p = xalloc(n + 1);
    memcpy(p, s, n);
    return p;
}

static int by_line_addr(const void *a, const void *b)
{
    const Line *x = a, *y = b;
    return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : x->number - y->number;
}

static int by_function(const void *a, const void *b)
{
    const Event *x = a, *y = b;
    return x->func != y->func ? (x->func < y->func ? -1 : 1) : x->number - y->number;
}

static void add_defined(Debug *d, Defined v)
{
    d->defined = grow(d->defined, d->ndefined, sizeof *d->defined);
    d->defined[d->ndefined++] = v;
}

// Read the stabs that GCC keeps inside .mdebug.
static void debug_read(const Elf *e, Debug *d)
{
    const ElfSection *s = elf_section(e, ".mdebug");
    memset(d, 0, sizeof *d);
    if (!s || s->size < 96) {
        return;
    }
    const uint8_t *f = e->data, *h = f + s->offset;
    uint32_t syms = get32(h + 36), strs = get32(h + 60), nfd = get32(h + 72), fds = get32(h + 76);
    for (uint32_t i = 0; i < nfd; i++) {
        const uint8_t *fd = f + fds + 72 * i;
        const char *base = (const char *) f + strs + get32(fd + 8), *file = base + get32(fd + 4), *folder = "", *func = "";
        uint32_t in = 0;
        const uint8_t *sym = f + syms + 12 * get32(fd + 16);
        int continued = 0, in_header = 0;
        const char *own = "", *header = NULL;
        for (uint32_t j = 0, n = get32(fd + 20); j < n; j++, sym += 12) {
            uint32_t iss = get32(sym), value = get32(sym + 4), bits = get32(sym + 8), index = bits >> 12;
            const char *name = iss == 0xFFFFFFFF ? "" : base + iss, *colon;
            if ((index & 0xFFF00) != 0x8F300) {
                if ((bits & 63) == 5 && !strncmp(name, "$LM", 3) && index != 0xFFFFF) {
                    d->lines = grow(d->lines, d->nlines, sizeof *d->lines);
                    d->lines[d->nlines] = (Line) {value, (int) index, d->nlines, header};
                    d->nlines++;
                }
                continue;
            }
            int mark = index & 0xFF;
            if ((mark == N_LBRAC || mark == N_RBRAC) && func[0]) {
                d->events = grow(d->events, d->nevents, sizeof *d->events);
                d->events[d->nevents] = (Event) {in, value + get32(fd), "", d->nevents, mark == N_LBRAC ? '{' : '}'};
                d->nevents++;
            }
            if (mark == N_SO && name[0]) {
                if (name[strlen(name) - 1] == '/') {
                    folder = name;
                } else {
                    file = file_name(folder, name);
                    own = name;
                }
                header = NULL;
                continue;
            }
            if (mark == N_SOL) {                             // the file that the next records come from
                size_t n = strlen(name);
                in_header = n > 2 && !strcmp(name + n - 2, ".h");
                header = strcmp(name, own) && strcmp(file_name(folder, name), file) ? name : NULL;
                continue;
            }
            int was = continued;
            continued = name[0] && name[strlen(name) - 1] == '\\';
            if (was || !(colon = strchr(name, ':'))) {
                continue;
            }
            char kind = colon[1];
            int code = index & 0xFF, stack = code == N_PSYM || code == N_LSYM;
            size_t len = (size_t) (colon - name);
            if ((code == N_FUN && (kind == 'F' || kind == 'f')) || (code == N_GSYM && kind == 'G')) {
                add_defined(d, (Defined) {file, NULL, copy(name, len), code == N_FUN ? value : 0, code == N_FUN ? 'F' : 'G', (char) in_header});
            } else if ((code == N_FUN || code == N_STSYM || code == N_LCSYM) && (kind == 'S' || kind == 'V')) {
                add_defined(d, (Defined) {file, kind == 'V' ? func : NULL, copy(name, len), value, code == N_STSYM ? 'D' : code == N_LCSYM ? 'B' : 'R', (char) in_header});
            }
            if (code == N_FUN && (kind == 'F' || kind == 'f')) {
                func = copy(name, len);
                in = value;
            } else if ((code == N_FUN || code == N_STSYM || code == N_LCSYM) && kind == 'V') {
                d->inner = grow(d->inner, d->ninner, sizeof *d->inner);
                d->inner[d->ninner++] = (Inner) {file, func, copy(name, len), value};
            } else if (code == N_RSYM && func[0]) {
                d->events = grow(d->events, d->nevents, sizeof *d->events);
                d->events[d->nevents] = (Event) {in, 0, copy(name, len), d->nevents, kind == 'P' ? 'p' : 'v'};
                d->nevents++;
            } else if (stack && func[0] && (kind == 'p' || kind == '(' || (kind >= '0' && kind <= '9'))) {
                d->locals = grow(d->locals, d->nlocals, sizeof *d->locals);
                d->locals[d->nlocals++] = (Local) {func, copy(name, len), (int) value};
                d->events = grow(d->events, d->nevents, sizeof *d->events);
                d->events[d->nevents] = (Event) {in, 0, d->locals[d->nlocals - 1].name, d->nevents, code == N_PSYM ? 'p' : 'v'};
                d->nevents++;
            }
        }
    }
    if (d->nlines) {
        qsort(d->lines, (size_t) d->nlines, sizeof *d->lines, by_line_addr);
    }
    if (d->nevents) {
        qsort(d->events, (size_t) d->nevents, sizeof *d->events, by_function);
    }
}

// The first record at or after an address.
static int first_line(const Debug *d, uint32_t addr)
{
    int lo = 0, hi = d->nlines;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (d->lines[mid].addr < addr) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

// The events of a function; *n: how many.
static const Event *function_events(const Debug *d, uint32_t func, int *n)
{
    int lo = 0, hi = d->nevents;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (d->events[mid].func < func) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    for (*n = 0; lo + *n < d->nevents && d->events[lo + *n].func == func;) {
        ++*n;
    }
    return d->events + lo;
}

// The source line an instruction came from, or 0. *header: the file of that line when it isn't the function's own, else NULL
static int debug_line_in(const Debug *d, uint32_t addr, uint32_t start, const char **header)
{
    int lo = 0, hi = d->nlines;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (d->lines[mid].addr <= addr) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    int found = lo && d->lines[lo - 1].addr >= start;
    *header = found ? d->lines[lo - 1].header : NULL;
    return found ? d->lines[lo - 1].line : 0;
}

static int debug_line(const Debug *d, uint32_t addr, uint32_t start)
{
    const char *header;
    return debug_line_in(d, addr, start, &header);
}

// ---------------------------------------------------------------- the retail game

typedef struct {
    Elf elf;
    Debug debug;
    HhRow *funcs, *vars;
    int nfuncs, nvars;
} Game;

static Game game;

static void game_open(void)
{
    const char *path = game_exe();
    if (!elf_open(&game.elf, path)) {
        die("%s", elf_error);
    }
    debug_read(&game.elf, &game.debug);
    game.funcs = hh_table("functions", &game.nfuncs);
    game.vars = hh_table("variables", &game.nvars);
}

static const HhRow *game_function(const char *unit, const char *name)
{
    for (int i = 0; i < game.nfuncs; i++) {
        if (!strcmp(game.funcs[i].name, name) && (!unit || !strcmp(game.funcs[i].file, unit))) {
            return &game.funcs[i];
        }
    }
    return NULL;
}

static int is_inner(const char *file, const char *name, uint32_t addr)
{
    for (int i = 0; i < game.debug.ninner; i++) {
        const Inner *v = &game.debug.inner[i];
        if (v->addr == addr && !strcmp(v->file, file) && !strcmp(v->name, name)) {
            return 1;
        }
    }
    return 0;
}

static const ElfSymbol *game_global(const char *name)
{
    for (const ElfSymbol *s = elf_symbol(&game.elf, name), *end = game.elf.symbols + game.elf.nsymbols; s && s < end; s++) {
        if (s->bind && s->section && !strcmp(s->name, name)) {
            return s;
        }
    }
    return NULL;
}

// Bytes of the game's memory when it starts; zeros where the file has none. NULL outside it.
static const uint8_t *game_bytes(uint32_t addr, uint32_t size)
{
    static uint8_t zeros[32 << 20];                          // as large as the memory of the console, for the largest buffers
    const uint8_t *p = elf_at(&game.elf, addr, size);
    const ElfSection *s = p ? NULL : elf_section_at(&game.elf, addr);
    return p ? p : s && s->type == SEC_BSS && addr + size <= s->addr + s->size && size <= sizeof zeros ? zeros : NULL;
}

static const char *game_name(uint32_t addr)
{
    static char text[4][300];
    static int turn;
    char *out = text[turn++ & 3];
    const ElfSymbol *s = elf_symbol_at(&game.elf, addr);
    if (!s) {
        snprintf(out, sizeof text[0], "0x%X", addr);
    } else if (s->addr == addr) {
        return s->name;
    } else {
        snprintf(out, sizeof text[0], "%s+0x%X", s->name, addr - s->addr);
    }
    return out;
}

// ---------------------------------------------------------------- one compiled unit

typedef struct {
    uint32_t off;
    int type;
    const ElfSymbol *sym;
} Reloc;

typedef struct {
    const char *name;
    uint32_t size;
    int is_text;                                             // written with .ascii
    const char *func;                                        // the function a static is declared in, or NULL
} Datum;                                                     // a constant or variable in the compiler's output

enum { KIND_NONE, KIND_TEXT, KIND_FLOAT, KIND_INT };         // how to show contents

typedef struct {
    const char *unit;                                        // "ai/ai_cmn.c"
    // See tools/cc.sh. Only names are taken from `named`. Offsets come from `real`: when a static is reached through $gp
    // with an offset that isn't 0, the assembler writes that offset less the static's address into `named`.
    Elf real, named;
    int real_section[64];                                    // the section of `real` with the name of each one of `named`
    Debug debug;
    Reloc *rel[64];                                          // relocations of each section of `named`
    int nrel[64];
    Reloc *real_rel[64];                                     // and of the same section of `real`
    int real_nrel[64];
    Datum *data;
    int ndata;
    const ElfSection *text;
    uint32_t gp0;
    const char *trouble;
} Unit;

static int by_offset(const void *a, const void *b)
{
    const Reloc *x = a, *y = b;
    return x->off < y->off ? -1 : x->off > y->off;
}

static const Datum *unit_datum(const Unit *u, const char *name)
{
    static const Datum none;
    for (int i = 0; i < u->ndata; i++) {
        if (!strcmp(u->data[i].name, name)) {
            return &u->data[i];
        }
    }
    return &none;
}

// GCC calls a static inside a function "name.7": the length of "name", or 0 when it isn't one.
static size_t inner_name(const char *name)
{
    const char *dot = strchr(name, '.');
    return dot && dot[1] && strspn(dot + 1, "0123456789") == strlen(dot + 1) ? (size_t) (dot - name) : 0;
}

static const Reloc *find_reloc(const Reloc *list, int n, uint32_t off)
{
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (list[mid].off < off) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < n && list[lo].off == off ? &list[lo] : NULL;
}

static const Reloc *reloc_at(const Unit *u, int section, uint32_t off)
{
    return find_reloc(u->rel[section], u->nrel[section], off);
}

// `value` is what the real object has in the address field that relocation r of `named` is for. How far is that from r's
// symbol? 0 when the two objects don't say the same thing.
static int real_offset(const Unit *u, int section, const Reloc *r, int32_t value, int32_t *offset)
{
    const Reloc *q = find_reloc(u->real_rel[section], u->real_nrel[section], r->off);
    if (!q || q->type != r->type) {
        return 0;
    }
    if (q->sym->type != ELF_SECTION) {                       // the symbol itself. SN's assembler has the names of statics, too
        *offset = q->type == R_GPREL16 && !q->sym->bind && q->sym->section ? value + (int32_t) u->gp0 : value;
        return !strcmp(q->sym->name, r->sym->name);
    }
    if (!r->sym->section || r->sym->section >= 64 || u->real_section[r->sym->section] != q->sym->section) {
        return 0;
    }
    if (q->type == R_GPREL16 || q->type == R_LITERAL) {
        value += (int32_t) u->gp0;
    }
    *offset = (int32_t) (q->sym->addr + (uint32_t) value - r->sym->addr);        // both count from the start of the section
    return 1;
}

static Datum *add_datum(Unit *u, const char *name, size_t n, uint32_t size)
{
    u->data = grow(u->data, u->ndata, sizeof *u->data);
    u->data[u->ndata] = (Datum) {.name = copy(name, n), .size = size};
    return &u->data[u->ndata++];
}

// Sum the directives after each label of the compiler's output. It writes a function's statics just before the function.
static void read_data(Unit *u, char *text)
{
    int in_data = 0, before = 0, waiting = 0;
    Datum *at = NULL;
    for (char *line = text, *next; line && *line; line = next) {
        if ((next = strchr(line, '\n'))) {
            *next++ = 0;
        }
        char word[16] = "";
        int used = 0;
        if (sscanf(line, "\t.%15[a-z]%n", word, &used) == 1) {
            const char *rest = line + used + strspn(line + used, " \t");
            int section = !strcmp(word, "section");
            if (!strcmp(word, "previous")) {
                in_data = before;
                at = NULL;
            } else if (section || !strcmp(word, "data") || !strcmp(word, "rdata") || !strcmp(word, "sdata") || !strcmp(word, "text")) {
                before = in_data;
                const char *n = section ? rest + (rest[0] == '.') : word;
                n += n[0] == 's';
                in_data = !strncmp(n, "data", 4) || !strncmp(n, "rdata", 5) || !strncmp(n, "rodata", 6) || !strncmp(n, "bss", 3);
                at = NULL;
            } else if (!strcmp(word, "comm") || !strcmp(word, "lcomm")) {
                size_t n = strcspn(rest, ",");
                add_datum(u, rest, n, (uint32_t) atoi(rest + n + 1));
            } else if (!strcmp(word, "ent")) {
                for (; waiting < u->ndata; waiting++) {
                    if (inner_name(u->data[waiting].name)) {
                        u->data[waiting].func = copy(rest, strcspn(rest, " \t"));
                    }
                }
            } else if (at && !strcmp(word, "ascii")) {
                at->is_text = 1;
                for (const char *p = strchr(rest, '"') + 1, *end = strrchr(p, '"'); p < end; at->size++) {
                    if (*p != '\\') {
                        p++;
                    } else if (p[1] >= '0' && p[1] <= '7') {
                        p++;
                        for (int k = 0; k < 3 && *p >= '0' && *p <= '7'; k++) {
                            p++;
                        }
                    } else {
                        p += 2;
                    }
                }
            } else if (at && !strcmp(word, "space")) {
                at->size += (uint32_t) atoi(rest);
            } else if (at) {
                uint32_t each = !strcmp(word, "byte") ? 1 : !strcmp(word, "half") ? 2 : !strcmp(word, "word") || !strcmp(word, "float") ? 4
                    : !strcmp(word, "dword") || !strcmp(word, "double") ? 8 : 0, n = 1;
                for (const char *p = rest; *p && *p != '#'; p++) {
                    n += *p == ',';
                }
                at->size += each * n;
            }
        } else if (in_data && line[0] && !strchr(" \t#", line[0]) && strchr(line, ':')) {
            at = add_datum(u, line, (size_t) (strchr(line, ':') - line), 0);
        }
    }
}

static uint32_t reloc_mask(int type)
{
    return type == R_26 ? 0xFC000000 : 0xFFFF0000;
}

static Reloc *read_relocs(const Elf *e, int section, int *count)
{
    const ElfSection *r = &e->sections[section];
    int n = *count = (int) (r->size / 8);
    Reloc *list = xalloc((size_t) n * sizeof *list);
    for (int k = 0; k < n; k++) {
        const uint8_t *p = e->data + r->offset + 8 * k;
        list[k] = (Reloc) {get32(p), (int) (get32(p + 4) & 0xFF), &e->symbols[get32(p + 4) >> 8]};
    }
    qsort(list, (size_t) n, sizeof *list, by_offset);
    return list;
}

// SN's assembler reaches a variable of .sdata as "section + offset" even in the named assembly, and a switch table names the labels in it, where
// Sony's says ".text + offset". Give the first its name back, and the second its offset.
static void name_what_sn_does_not(Unit *u, int section)
{
    const ElfSection *real = u->real_section[section] ? &u->real.sections[u->real_section[section]] : NULL, *named = &u->named.sections[section];
    for (int k = 0; real && k < u->nrel[section]; k++) {
        Reloc *r = &u->rel[section][k];
        if (r->off + 4 > real->size) {
            continue;
        }
        if (r->type == R_GPREL16 && r->sym->type == ELF_SECTION) {
            uint32_t at = (uint32_t) (int16_t) get32(u->real.data + real->offset + r->off) + u->gp0;
            const ElfSymbol *best = NULL;
            for (int i = 0; i < u->named.nsymbols; i++) {
                const ElfSymbol *s = &u->named.symbols[i];
                if (s->name[0] && s->type != ELF_SECTION && s->section == r->sym->section && s->addr <= at && (!best || s->addr >= best->addr)) {
                    best = s;
                }
            }
            r->sym = best ? best : r->sym;
        } else if (r->type == R_32 && !strncmp(r->sym->name, "$L", 2) && isdigit((unsigned char) r->sym->name[2])) {
            for (int i = 0; i < u->named.nsymbols; i++) {
                const ElfSymbol *s = &u->named.symbols[i];
                if (s->type == ELF_SECTION && s->section == r->sym->section) {
                    r->sym = s;
                    memcpy((uint8_t *) u->named.data + named->offset + r->off, u->real.data + real->offset + r->off, 4);
                    break;
                }
            }
        }
    }
}

// Load UNIT.o, UNIT.sym.o and UNIT.s from the folder `dir`, where they are called o, sym.o and s.
static Unit *unit_open(const char *unit, const char *dir)
{
    char path[4300];
    Unit *u = xalloc(sizeof *u);
    u->unit = unit;
    snprintf(path, sizeof path, "%s/o", dir);
    if (!elf_open(&u->real, path)) {
        die("%s", elf_error);
    }
    snprintf(path, sizeof path, "%s/sym.o", dir);
    if (!elf_open(&u->named, path)) {
        die("%s", elf_error);
    }
    snprintf(path, sizeof path, "%s/s", dir);
    char *s = read_file(path, NULL);
    if (!s) {
        die("can't read %s", path);
    }
    read_data(u, s);
    debug_read(&u->real, &u->debug);
    const ElfSection *info = elf_section(&u->real, ".reginfo");
    u->gp0 = info ? get32(u->real.data + info->offset + 20) : 0;       // what $gp offsets into this file's own data count from
    for (int i = 0; i < u->named.nsections && i < 64; i++) {
        for (int k = 0; k < u->real.nsections; k++) {
            if (!strcmp(u->named.sections[i].name, u->real.sections[k].name)) {
                u->real_section[i] = k;
            }
        }
    }
    for (int i = 0; i < u->named.nsections && i < 64; i++) {
        if (u->named.sections[i].type == SEC_REL && u->named.sections[i].info < 64) {
            uint32_t to = u->named.sections[i].info;
            u->rel[to] = read_relocs(&u->named, i, &u->nrel[to]);
            u->real_rel[to] = u->real_section[i] ? read_relocs(&u->real, u->real_section[i], &u->real_nrel[to]) : NULL;
            name_what_sn_does_not(u, (int) to);
        }
    }
    u->text = elf_section(&u->named, ".text");
    const ElfSection *real = elf_section(&u->real, ".text");
    static const char *const data[] = {".data", ".sdata", ".rodata", ".lit4", ".lit8", ".sbss", ".bss"};
    for (int i = 0; i < 7; i++) {
        const ElfSection *a = elf_section(&u->named, data[i]), *b = elf_section(&u->real, data[i]);
        if ((a ? a->size : 0) != (b ? b->size : 0)) {
            u->trouble = "the named assembly has other data than the real one";
        }
    }

    for (int i = 0; i < u->real.nsymbols; i++) {
        const char *name = u->real.symbols[i].name;
        if (name[0] != '$' && inner_name(name) && !unit_datum(u, name)->func) {
            u->trouble = "can't tell which function a static variable belongs to";
        }
    }

    // Both assemblies must be the same code, or the names can't be trusted.
    int t = (int) (u->text - u->named.sections);
    const ElfSection *rr = elf_section(&u->real, ".rel.text");
    if (!real || real->size != u->text->size || (rr ? (int) (rr->size / 8) : 0) != u->nrel[t]) {
        u->trouble = "the named assembly differs from the real one";
    }
    for (int k = 0; !u->trouble && k < u->nrel[t]; k++) {
        const uint8_t *p = u->real.data + rr->offset + 8 * k;
        const Reloc *n = reloc_at(u, t, get32(p));
        if (!n || n->type != (int) (get32(p + 4) & 0xFF)) {
            u->trouble = "the named assembly has other relocations than the real one";
        }
    }
    for (uint32_t off = 0; !u->trouble && off < real->size; off += 4) {
        uint32_t a = get32(u->real.data + real->offset + off), b = get32(u->named.data + u->text->offset + off);
        const Reloc *n = a != b ? reloc_at(u, t, off) : NULL;
        if (a != b && (!n || ((a ^ b) & reloc_mask(n->type)))) {
            u->trouble = "the named assembly differs from the real one";
        }
    }
    return u;
}

// Is the name static in this unit?
static int unit_static(const Unit *u, const char *name)
{
    for (int i = 0; i < u->real.nsymbols; i++) {
        const ElfSymbol *s = &u->real.symbols[i];
        if (!s->bind && s->type <= ELF_FUNC && s->section && !strcmp(s->name, name)) {
            return 1;
        }
    }
    return 0;
}

// Where the original has what this unit calls `name`. 0 when it has no such thing.
static uint32_t retail_address(const Unit *u, const char *name)
{
    size_t n = inner_name(name);
    if (n) {
        const char *func = unit_datum(u, name)->func;
        int before = 0;                                      // a function can have several of one name, in blocks of its own: count them
        for (int i = 0; func && i < u->ndata; i++) {
            const Datum *d = &u->data[i];
            before += d->func && !strcmp(d->func, func) && inner_name(d->name) == n && !strncmp(d->name, name, n) && atoi(d->name + n + 1) < atoi(name + n + 1);
        }
        for (int i = 0; func && i < game.debug.ninner; i++) {
            const Inner *v = &game.debug.inner[i];
            if (!strncmp(v->name, name, n) && !v->name[n] && !strcmp(v->func, func) && !strcmp(v->file, u->unit) && !before--) {
                return v->addr;
            }
        }
        return 0;
    }
    const ElfSymbol *global = game_global(name);
    int is_static = unit_static(u, name), at_home = 0;
    uint32_t inside = 0;                                     // the original's static of this name in this file
    for (int k = 0; k < 2; k++) {
        const HhRow *t = k ? game.vars : game.funcs;
        for (int i = 0, count = k ? game.nvars : game.nfuncs; i < count; i++) {
            if (!strcmp(t[i].name, name) && !strcmp(t[i].file, u->unit) && !is_inner(u->unit, name, t[i].addr)) {
                at_home = 1;
                if (t[i].is_static && !inside) {
                    inside = t[i].addr;
                }
            }
        }
    }
    if (is_static) {                                         // not the same thing as a global of another file
        return inside ? inside : global && at_home ? global->addr : 0;
    }
    if (global) {                                            // never this file's static of the same name
        return global->addr;
    }
    // a static that is global here (DECLARE says so), or a static function that isn't written yet
    return elf_symbol(&u->named, name) || game_function(u->unit, name) ? inside : 0;
}

// ---------------------------------------------------------------- constants

// How to show a variable's contents, from its declaration.
static int kind_of(uint32_t addr)
{
    for (int i = 0; i < game.nvars; i++) {
        if (game.vars[i].addr == addr) {
            const char *d = game.vars[i].text, *c = strstr(d, "char ");
            return strchr(d, '*') ? KIND_NONE : strstr(d, "float ") || strstr(d, "RwReal ") ? KIND_FLOAT : c && strchr(c, '[') ? KIND_TEXT
                : strstr(d, "int ") || strstr(d, "RwInt32 ") || strstr(d, "BOOL ") || strstr(d, "long ") ? KIND_INT : KIND_NONE;
        }
    }
    return KIND_NONE;
}

static void show_bytes(const uint8_t *b, uint32_t size, int kind, char *out, size_t room)
{
    size_t at = 0;
    out[0] = 0;
    if (kind == KIND_TEXT) {
        while (size && !b[size - 1]) {
            size--;
        }
        char in[200], conv[700], *ip = in, *op = conv;
        size_t il = 0, ol = sizeof conv - 1;
        for (uint32_t i = 0; i < size && il < sizeof in - 2; i++) {
            if (b[i] < 32) {
                in[il++] = '\\';
                in[il++] = b[i] == '\n' ? 'n' : b[i] == '\t' ? 't' : b[i] == '\r' ? 'r' : b[i] == 27 ? 'e' : '?';
            } else {
                in[il++] = (char) b[i];
            }
        }
        iconv_t cd = iconv_open("UTF-8", "CP932");
        int ok = cd != (iconv_t) -1 && iconv(cd, &ip, &il, &op, &ol) != (size_t) -1;
        *op = 0;
        if (cd != (iconv_t) -1) {
            iconv_close(cd);
        }
        if (ok) {
            snprintf(out, room, "\"%s\"", conv);
            return;
        }
    } else if (kind != KIND_NONE && size >= 4) {
        for (uint32_t i = 0; i + 4 <= size && i < 32 && at + 20 < room; i += 4) {
            float f;
            memcpy(&f, b + i, 4);
            at += (size_t) (kind == KIND_FLOAT ? snprintf(out + at, room - at, "%s%.9g", i ? ", " : "", f)
                                               : snprintf(out + at, room - at, "%s%d", i ? ", " : "", (int) get32(b + i)));
        }
        return;
    } else if (size == 4) {
        snprintf(out, room, "0x%08x", get32(b));
        return;
    }
    for (uint32_t i = 0; i < size && i < 32 && at + 8 < room; i++) {
        at += (size_t) snprintf(out + at, room - at, "%s%02x", i && !(i & 3) ? " " : "", b[i]);
    }
}

static const uint8_t *unit_bytes(const Unit *u, int section)
{
    const ElfSection *s = &u->named.sections[section];
    return s->type == SEC_BSS ? NULL : u->named.data + s->offset;
}

static int points_at(const Unit *u, const ElfSymbol *sym, int32_t addend, uint32_t have, const char *func, char *note, size_t room);

// `size` bytes of our section against the game's memory at `have`, following pointers.
static int same_bytes(const Unit *u, int section, uint32_t start, uint32_t size, uint32_t have, const char *func, int kind, char *note, size_t room)
{
    const ElfSection *in_real = &u->real.sections[u->real_section[section]];
    const uint8_t *all = unit_bytes(u, section), *theirs = game_bytes(have, size);
    uint32_t limit = u->named.sections[section].size;
    if (!theirs) {
        snprintf(note, room, "0x%X is not in the game", have);
        return 0;
    }
    int pointers = 0;
    for (uint32_t i = 0; i < size; i++) {
        const Reloc *r = i % 4 ? NULL : reloc_at(u, section, start + i);
        if (r) {
            pointers = 1;
            uint32_t word = get32(theirs + i);
            int32_t addend;
            char inside[400] = "";
            if (r->type != R_32 || !real_offset(u, section, r, (int32_t) get32(u->real.data + in_real->offset + start + i), &addend)) {
                snprintf(note, room, "entry %u of the table can't be checked", i / 4);
                return 0;
            }
            if (r->sym->type == ELF_SECTION && &u->named.sections[r->sym->section] == u->text) {     // a switch table
                const HhRow *f = func ? game_function(u->unit, func) : NULL;
                const ElfSymbol *mine = func ? elf_symbol(&u->real, func) : NULL;
                uint32_t to = r->sym->addr + (uint32_t) addend - (mine ? mine->addr : 0);
                if (!f || !mine || word - f->addr != to) {
                    snprintf(note, room, "switch entry %u goes to +%x, original to +%x", i / 4, to, word - (f ? f->addr : 0));
                    return 0;
                }
            } else if (!points_at(u, r->sym, addend, word, func, inside, sizeof inside)) {
                snprintf(note, room, strstr(inside, ", original has ") ? "entry %u is %s" : "entry %u is %s, original has %s", i / 4, inside, game_name(word));
                return 0;
            }
            i += 3;
        } else if ((all && start + i < limit ? all[start + i] : 0) != theirs[i]) {
            char a[300], b[300];
            uint8_t mine[128] = {0};
            uint32_t from = kind == KIND_TEXT ? 0 : i / 4 * 4, n = kind == KIND_TEXT ? size : size - from < 4 ? size - from : 4;
            n = n > sizeof mine ? sizeof mine : n;
            for (uint32_t k = 0; all && k < n && start + from + k < limit; k++) {
                mine[k] = all[start + from + k];
            }
            show_bytes(mine, n, kind, a, sizeof a);
            show_bytes(theirs + from, n, kind, b, sizeof b);
            if (pointers) {
                snprintf(note, room, "byte %u of the table differs", i);
            } else if (kind == KIND_TEXT) {
                snprintf(note, room, "%s, original has %s", a, b);
            } else {
                snprintf(note, room, "%s at byte %u, original has %s", a, from, b);
            }
            return 0;
        }
    }
    if (!pointers && all && start + size <= limit) {
        show_bytes(all + start, size, kind, note, room);
    } else {
        snprintf(note, room, "table");
    }
    return 1;
}

// Does the game's address `have` stand for our symbol + addend?  `note` says what ours is.
static int points_at(const Unit *u, const ElfSymbol *sym, int32_t addend, uint32_t have, const char *func, char *note, size_t room)
{
    const char *section = sym->section && sym->section < SHN_COMMON ? u->named.sections[sym->section].name : "";
    if (sym->type == ELF_SECTION && (!strcmp(section, ".lit4") || !strcmp(section, ".lit8") || !strcmp(section, ".rodata"))) {
        // a float or double that the assembler set aside; the compiler's own constants have names here
        uint32_t n = !strcmp(section, ".lit4") ? 4 : 8, at = sym->addr + (uint32_t) addend;
        const uint8_t *a = at + n <= u->named.sections[sym->section].size ? unit_bytes(u, sym->section) + at : NULL, *b = game_bytes(have, n);
        double v[2] = {0, 0};
        for (int k = 0; k < 2; k++) {
            const uint8_t *p = k ? b : a;
            float f;
            if (p && n == 4) {
                memcpy(&f, p, 4);
                v[k] = f;
            } else if (p) {
                memcpy(&v[k], p, 8);
            }
        }
        int same = a && b && !memcmp(a, b, n);
        if (same) {
            snprintf(note, room, "%.*g", n == 4 ? 9 : 17, v[0]);
        } else {
            snprintf(note, room, "%.*g, original has %.*g", n == 4 ? 9 : 17, v[0], n == 4 ? 9 : 17, v[1]);
        }
        return same;
    }
    if (sym->type == ELF_SECTION || sym->name[0] == '$') {
        const Datum *d = unit_datum(u, sym->name);
        uint32_t size = d->size;
        if (!size || addend < 0 || (uint32_t) addend >= size) {
            snprintf(note, room, "%s%+d (outside any constant)", sym->name[0] ? sym->name : section, addend);
            return 0;
        }
        return same_bytes(u, sym->section, sym->addr, size, have - (uint32_t) addend, func, d->is_text ? KIND_TEXT : KIND_NONE, note, room);
    }
    uint32_t a = retail_address(u, sym->name);
    size_t n = inner_name(sym->name);
    int at = snprintf(note, room, "%.*s", n ? (int) n : 200, sym->name);
    if (addend) {
        at += snprintf(note + at, room - (size_t) at, addend < 0 ? "-0x%X" : "+0x%X", (unsigned) (addend < 0 ? -addend : addend));
    }
    const ElfSymbol *zero = a ? NULL : game_global(sym->name);        // a program of vector unit 1 can start at address 0 of that unit
    if (!a && (!zero || zero->addr || unit_static(u, sym->name))) {
        snprintf(note + at, room - (size_t) at, " (the original has no such name here)");
        return 0;
    }
    return a + (uint32_t) addend == have;
}

// ---------------------------------------------------------------- one function

typedef struct {
    uint32_t want, ours;
    const Reloc *rel;                                        // of our instruction
    int high, low;                                           // the lui and the instruction that complete our address
    uint32_t have;                                           // the retail address, when rel is set and it could be read
    int same;
    char note[240];                                          // what our address is, and what the original's is
} Row;

typedef struct {
    const Unit *unit;
    const HhRow *retail;
    const char *name;
    const uint32_t *want, *ours;                             // instructions
    int nwant, nours;
    uint32_t start;                                          // of ours, in .text
    Row *rows;                                               // the straight comparison: max(nwant, nours) of them
    int same;                                                // the verdict
    int wrong;                                               // rows that differ
    char statics[600];                                       // what is wrong with the static variables declared inside
} Pair;

static int32_t sext16(uint32_t w)
{
    return (int16_t) w;
}

// Find, for each of our instructions with a relocation, the two halves of its address.
static void pair_halves(const Unit *u, uint32_t start, int n, int (*half)[2])
{
    int t = (int) (u->text - u->named.sections);
    const uint32_t *code = (const uint32_t *) (const void *) (u->real.data + elf_section(&u->real, ".text")->offset + start);
    for (int i = 0; i < n; i++) {
        half[i][0] = half[i][1] = -1;
    }
    for (int i = 0; i < n; i++) {
        const Reloc *r = reloc_at(u, t, start + 4 * (uint32_t) i);
        if (!r) {
            continue;
        }
        if (r->type == R_LO16) {
            int last = -1, own = -1;                         // two addresses in one symbol: the register tells which half is ours
            for (int h = i - 1; h >= 0 && own < 0; h--) {
                const Reloc *q = reloc_at(u, t, start + 4 * (uint32_t) h);
                if (q && q->type == R_HI16 && q->sym == r->sym) {
                    last = last < 0 ? h : last;
                    if ((code[h] >> 16 & 31) == (code[i] >> 21 & 31) && half[h][1] < 0) {
                        own = h;
                    }
                }
            }
            half[i][1] = i;
            half[i][0] = own >= 0 ? own : last;
            if (half[i][0] >= 0 && half[half[i][0]][1] < 0) {
                half[half[i][0]][0] = half[i][0];
                half[half[i][0]][1] = i;
            }
        } else if (r->type != R_HI16) {
            half[i][0] = half[i][1] = i;
        }
    }
    for (int h = 0; h < n; h++) {                            // optimised code has a high half on each path to one low half
        const Reloc *q = reloc_at(u, t, start + 4 * (uint32_t) h);
        for (int i = h + 1; q && q->type == R_HI16 && half[h][1] < 0 && i < n; i++) {
            const Reloc *r = reloc_at(u, t, start + 4 * (uint32_t) i);
            if (r && r->type == R_LO16 && r->sym == q->sym) {
                half[h][0] = h;
                half[h][1] = i;
            }
        }
    }
    for (int h = 1; h < n; h++) {                            // one behind a jump back: its low half is where the jump goes
        const Reloc *q = reloc_at(u, t, start + 4 * (uint32_t) h);
        if (!q || q->type != R_HI16 || half[h][1] >= 0 || !is_branch(code[h - 1])) {
            continue;
        }
        for (int i = h + sext16(code[h - 1]); i >= 0 && i < h && half[h][1] < 0; i++) {
            const Reloc *r = reloc_at(u, t, start + 4 * (uint32_t) i);
            if (r && r->type == R_LO16 && r->sym == q->sym) {
                half[h][0] = h;
                half[h][1] = i;
                if (half[i][0] < 0 && (code[h] >> 16 & 31) == (code[i] >> 21 & 31)) {
                    half[i][0] = h;                          // the loop is entered at its end: no other high half comes before
                }
            }
        }
    }
}

// Does our instruction i, which has relocation r, mean the same address as the original's?
// want_hi/want_lo are the original's words that correspond to the halves.
static int same_address(const Unit *u, const Reloc *r, uint32_t base, int i, uint32_t w, uint32_t o, const uint32_t *want_half, const uint32_t *our_half,
                        const char *func, uint32_t *have, char *note, size_t room)
{
    int32_t addend;
    if ((w ^ o) & reloc_mask(r->type)) {
        return 0;
    }
    switch (r->type) {
    case R_26:
        *have = ((base + 4 * (uint32_t) i) & 0xF0000000) | (w & 0x3FFFFFF) << 2;
        addend = (int32_t) ((o & 0x3FFFFFF) << 2);
        break;
    case R_GPREL16:
    case R_LITERAL:
        *have = game.elf.gp + (uint32_t) sext16(w);
        addend = sext16(o);
        break;
    case R_HI16:
    case R_LO16:
        if (!want_half || !our_half) {
            snprintf(note, room, "an address that can't be checked");
            return 0;
        }
        *have = (want_half[0] << 16) + (uint32_t) sext16(want_half[1]);
        addend = (int32_t) ((our_half[0] << 16) + (uint32_t) sext16(our_half[1]));
        break;
    default:
        snprintf(note, room, "relocation type %d", r->type);
        return 0;
    }
    if (!real_offset(u, (int) (u->text - u->named.sections), r, addend, &addend)) {
        snprintf(note, room, "an address that can't be checked");
        return 0;
    }
    if (points_at(u, r->sym, addend, *have, func, note, room)) {
        return 1;
    }
    if (!strstr(note, ", original ")) {
        size_t n = strlen(note);
        const char *theirs = game_name(*have);
        snprintf(note + n, room - n, ", original has %s%s", theirs, strcmp(note, theirs) ? "" : " of another file, or static in this one and not defined yet");
    }
    return 0;
}

// What is wrong with the size or contents of a variable this unit defines. 1 when something is, and says so in `note`.
static int wrong_static(const Unit *u, const char *name, char *note, size_t room)
{
    const ElfSymbol *s = elf_symbol(&u->real, name), *here = elf_symbol(&u->named, name);
    uint32_t a = retail_address(u, name), theirs = 0, mine = s->size ? s->size : unit_datum(u, name)->size;
    if (!a) {
        snprintf(note, room, "the original has no such name here");
        return 1;
    }
    for (int k = 0; k < game.nvars; k++) {                   // `int x[] = { };`: what stands at its address is the next variable
        if (!game.vars[k].size && !strcmp(game.vars[k].name, name) && !strcmp(game.vars[k].file, u->unit)) {
            snprintf(note, room, "has %u bytes, and the original's is empty", mine);
            return mine != 0;
        }
    }
    for (int k = 0; k < game.elf.nsymbols; k++) {
        const ElfSymbol *q = &game.elf.symbols[k];
        if (q->addr == a && q->section && (q->type == ELF_OBJECT || q->type == ELF_FUNC) && q->size > theirs) {
            theirs = q->size;
        }
    }
    for (int k = 0; !theirs && k < game.nvars; k++) {        // the symbol table has no size for some statics
        theirs = game.vars[k].addr == a ? game.vars[k].size : 0;
    }
    if (mine && theirs && mine != theirs) {
        snprintf(note, room, "has %u bytes, original has %u", mine, theirs);
        return 1;
    }
    uint32_t size = theirs ? theirs : mine;
    if (s->section >= SHN_COMMON || u->real.sections[s->section].type == SEC_BSS) {
        const uint8_t *b = game_bytes(a, size);
        int any = size && !b;
        for (uint32_t k = 0; b && k < size; k++) {
            any |= b[k];
        }
        snprintf(note, room, "has initial values in the original");
        return any;
    }
    int n = snprintf(note, room, "initial value: ");
    return !same_bytes(u, here->section, here->addr, size, a, unit_datum(u, name)->func, kind_of(a), note + n, room - (size_t) n);
}

static Pair *compare(const Unit *u, const ElfSymbol *f)
{
    Pair *p = xalloc(sizeof *p);
    p->unit = u;
    p->name = f->name;
    p->retail = game_function(u->unit, f->name);
    p->start = f->addr;
    p->nours = (int) (f->size / 4);
    p->ours = (const uint32_t *) (const void *) (u->real.data + elf_section(&u->real, ".text")->offset + f->addr);
    if (!p->retail) {
        return p;
    }
    p->nwant = (int) (p->retail->size / 4);
    p->want = (const uint32_t *) (const void *) elf_at(&game.elf, p->retail->addr, p->retail->size);
    if (!p->want) {
        die("%s is not in the game's code", f->name);
    }
    int t = (int) (u->text - u->named.sections), n = p->nwant > p->nours ? p->nwant : p->nours;
    int (*half)[2] = xalloc((size_t) p->nours * sizeof *half + 8);
    pair_halves(u, p->start, p->nours, half);
    p->rows = xalloc((size_t) n * sizeof *p->rows);
    for (int i = 0; i < n; i++) {
        Row *r = &p->rows[i];
        if (i >= p->nwant || i >= p->nours) {
            p->wrong++;
            continue;
        }
        uint32_t w = r->want = p->want[i], o = r->ours = p->ours[i];
        r->rel = reloc_at(u, t, p->start + 4 * (uint32_t) i);
        r->high = half[i][0];
        r->low = half[i][1];
        if (!r->rel) {
            r->same = w == o;
        } else {
            int whole = r->high >= 0 && r->low >= 0 && r->high < p->nwant && r->low < p->nwant;
            uint32_t wh[2], oh[2];
            if (whole) {
                wh[0] = p->want[r->high], wh[1] = p->want[r->low];
                oh[0] = p->ours[r->high], oh[1] = p->ours[r->low];
            }
            r->same = same_address(u, r->rel, p->retail->addr, i, w, o, whole ? wh : NULL, whole ? oh : NULL, p->name, &r->have, r->note, sizeof r->note);
        }
        p->wrong += !r->same;
    }
    for (int i = 0; i < u->ndata; i++) {
        char note[500];
        const Datum *d = &u->data[i];
        size_t at = strlen(p->statics);
        if (d->func && !strcmp(d->func, p->name) && wrong_static(u, d->name, note, sizeof note)) {
            snprintf(p->statics + at, sizeof p->statics - at, "  static %.*s: %s\n", (int) inner_name(d->name), d->name, note);
            p->wrong++;
        }
    }
    for (int i = 0; i < game.debug.ninner; i++) {            // the ones the original has and ours doesn't
        const Inner *v = &game.debug.inner[i];
        int have = strcmp(v->func, p->name) || strcmp(v->file, u->unit);
        for (int k = 0; k < u->ndata && !have; k++) {
            const Datum *d = &u->data[k];
            size_t len = d->func && !strcmp(d->func, p->name) ? inner_name(d->name) : 0;
            have = len && !strncmp(d->name, v->name, len) && !v->name[len];
        }
        if (!have) {
            size_t at = strlen(p->statics);
            snprintf(p->statics + at, sizeof p->statics - at, "  static %s: missing; the original declares it in this function\n", v->name);
            p->wrong++;
        }
    }
    p->same = !p->wrong && p->nwant == p->nours && !u->trouble;
    free(half);
    return p;
}

#endif
