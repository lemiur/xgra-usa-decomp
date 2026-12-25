// near_game.h -- a release of the game with every operand of every function named, and its sibling releases
//
//   Game game;
//   load_game(&game, game_setting("name"), game_exe(), 0);
//   Func *f = find(&game, "game_AnmDummy", NULL);
//   analyse(&game, f);                                      // fills f->ins

#ifndef HH_NEAR_GAME_H
#define HH_NEAR_GAME_H

#include "near_stabs.h"
#include <math.h>

enum { O_NONE, O_BRANCH, O_CALL, O_GLOBAL, O_STRING, O_FLOAT, O_NUMBER, O_MEMBER, O_LOCAL, O_OFFSET, O_TABLE, O_DATA, O_FRAME, O_PAIR };

static const char *const KIND[] = {"code", "branch", "call", "global", "string", "float", "number", "member", "local", "offset",
                                   "switch", "data", "frame", "address"};

typedef struct {
    uint32_t word;
    uint32_t strict;                                         // the word without addresses and offsets
    uint32_t skel;                                           // also without branch distances and stack offsets
    uint8_t kind;
    uint8_t frame;                                           // part of the prologue or epilogue
    int32_t value;                                           // the immediate, the address, or the branch's target instruction
    const char *text;                                        // what the operand stands for
} Ins;

typedef struct {
    const char *name, *file;
    uint32_t addr, size;
    int is_static;
    const char *prototype;
    DebugFunc *debug;
    Ins *ins;
    int n, body;                                             // instructions; those outside the prologue and epilogue
    uint32_t *sorted;                                        // the body's skeletons in numeric order
    const char *source;                                      // "ai/ai_cmn.c:12" when it is in src
    int state;
} Func;

enum { NOT_WRITTEN, MATCHED, DIFFERS, NOT_COMPILED };

typedef struct {
    const char *title;
    Elf elf;
    Debug debug;
    DebugVar **var;                                          // by address
    int nvar;
    Func *func;
    int nfunc;
} Game;

// ---------------------------------------------------------------- names for addresses, members and constants

static char *keep(const char *s)
{
    static char *room;
    static size_t left;
    size_t n = strlen(s) + 1;
    if (n > left) {
        left = n > 65536 ? n : 65536;
        room = xalloc(left);
    }
    char *p = room;
    memcpy(p, s, n);
    room += n;
    left -= n;
    return p;
}

static __attribute__((format(printf, 1, 2))) const char *keepf(const char *fmt, ...)
{
    char s[1200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    return keep(s);
}

static int cmp_var(const void *a, const void *b)
{
    const DebugVar *x = *(DebugVar *const *) a, *y = *(DebugVar *const *) b;
    return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : 0;
}

static int var_size(const Game *g, const DebugVar *v)
{
    int size = type_size(&g->debug, v->type);
    const ElfSymbol *s = elf_symbol_at(&g->elf, v->addr);
    return size > 0 ? size : s && s->addr == v->addr ? (int) s->size : 0;
}

static DebugVar *var_at(const Game *g, uint32_t addr)
{
    int lo = 0, hi = g->nvar;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (g->var[mid]->addr <= addr) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    DebugVar *v = lo ? g->var[lo - 1] : NULL;
    return v && (v->addr == addr || addr < v->addr + (uint32_t) var_size(g, v)) ? v : NULL;
}

static const char *float_text(uint32_t bits)
{
    float f;
    char s[64];
    int digits = 1;
    memcpy(&f, &bits, 4);
    do {                                                     // the shortest spelling that gives these bits
        snprintf(s, sizeof s, "%.*g", digits, (double) f);
    } while (strtof(s, NULL) != f && ++digits <= 9);
    if (strchr(s, 'e') && fabsf(f) >= 1.0f && fabsf(f) < 1e7f) {
        snprintf(s, sizeof s, "%.0f", (double) f);
    }
    return keepf("%s%sf", s, isfinite(f) && !strpbrk(s, ".e") ? ".0" : "");
}

static const char *number_text(int32_t v)
{
    return v > -65536 && v < 65536 ? keepf("%d", v) : keepf("0x%X", (unsigned) v);
}

// A C string literal's text when the bytes at addr look like one; Japanese bytes are shown as \x escapes.
static const char *string_at(const Elf *e, uint32_t addr)
{
    char out[260] = "\"";
    size_t n = 1;
    for (uint32_t i = 0;; i++) {
        const uint8_t *c = elf_at(e, addr + i, 1);
        if (!c) {
            return NULL;
        }
        if (!*c || n > 240) {
            strcpy(out + n, *c ? "...\"" : "\"");
            return keep(out);
        }
        const char *special = strchr("\nn\tt\rr\033e", *c);
        if (special && !isalpha(*c)) {
            n += (size_t) snprintf(out + n, sizeof out - n, "\\%c", special[1]);
        } else if (*c >= 0x80) {
            n += (size_t) snprintf(out + n, sizeof out - n, "\\x%02x", *c);
        } else if (*c >= 32 && *c < 127) {
            out[n++] = (char) *c;
        } else {
            return NULL;
        }
    }
}

typedef struct {
    int kind;
    const char *text;
    Type *type;                                              // of the thing there, when known
    DebugVar *var;
} Place;

// What is at an address: a function, a variable or a part of one, a string, a constant, a switch table.
static Place describe(const Game *g, const Func *f, uint32_t addr, int indexed, int address)
{
    char s[400];
    Place p = {O_GLOBAL, NULL, NULL, NULL};
    DebugVar *v = var_at(g, addr);
    if (v) {
        const char *base = v->name;
        if (v->in_function && f && strcmp(v->in_function, f->name)) {
            base = keepf("%s (static in %s)", v->name, v->in_function);
        }
        p.var = v;
        p.type = member_path(&g->debug, s, sizeof s, base, v->type, (int) (addr - v->addr), indexed, address);
        p.text = keep(s);
        return p;
    }
    const ElfSymbol *sym = elf_symbol_at(&g->elf, addr);
    if (sym) {
        const char *dot = strrchr(sym->name, '.');
        int len = dot && isdigit((unsigned char) dot[1]) ? (int) (dot - sym->name) : (int) strlen(sym->name);
        p.text = addr == sym->addr ? keepf("%.*s", len, sym->name) : keepf("%.*s+0x%X", len, sym->name, addr - sym->addr);
        return p;
    }
    const ElfSection *sec = elf_section_at(&g->elf, addr);
    const uint8_t *d = elf_at(&g->elf, addr, 4);
    if (sec && d && !strcmp(sec->name, ".lit4")) {
        p.kind = O_FLOAT;
        p.text = float_text(get32(d));
        return p;
    }
    if (f && d && !(addr & 3)) {
        uint32_t count = 0;
        while ((d = elf_at(&g->elf, addr + 4 * count, 4)) && get32(d) - f->addr < f->size) {
            count++;
        }
        if (count) {
            p.kind = O_TABLE;
            p.text = keepf("table of %u", count);
            return p;
        }
    }
    p.text = d || elf_at(&g->elf, addr, 1) ? string_at(&g->elf, addr) : NULL;
    p.kind = p.text ? O_STRING : O_DATA;
    p.text = p.text ? p.text : "constant data";
    return p;
}

// ---------------------------------------------------------------- one function

enum { V_NONE, V_HIGH, V_NUMBER, V_POINTER, V_VALUE, V_DATA };

typedef struct {
    int kind, indexed;
    int origin;                                              // the instruction that made it
    uint32_t value;                                          // V_HIGH, V_NUMBER, V_DATA
    Type *type;                                              // V_POINTER: what it points into; V_VALUE: its type
    int off;                                                 // V_POINTER: how far into it
    const char *base;                                        // V_POINTER: the variable's name, or the type's
} Reg;

static Reg loaded(const Game *g, Type *t)
{
    Type *real = real_type(&g->debug, t);
    if (!real) {
        return (Reg) {0};
    }
    if (real->kind == K_POINTER) {
        const char *name = type_name(real->to);
        return (Reg) {.kind = V_POINTER, .type = real->to, .base = name ? name : ""};
    }
    return (Reg) {.kind = V_VALUE, .type = t};
}

static Local *slot(const Game *g, const DebugFunc *d, int off)
{
    for (int i = 0; d && i < d->nparam + d->nlocal; i++) {
        Local *l = i < d->nparam ? &d->param[i] : &d->local[i - d->nparam];
        int size = type_size(&g->debug, l->type);
        if (!l->in_register && l->offset <= off && off < l->offset + (size > 0 ? size : 4)) {
            return l;
        }
    }
    return NULL;
}

static Func *func_at(const Game *g, uint32_t addr)
{
    int lo = 0, hi = g->nfunc;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (g->func[mid].addr < addr) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < g->nfunc && g->func[lo].addr == addr ? &g->func[lo] : NULL;
}

// Bytes moved by each load and store, by opcode; 0 for every other instruction.
static const uint8_t ACCESS[64] = {[26] = 8, [27] = 8, [30] = 16, [31] = 16, [32] = 1, [33] = 2, [34] = 4, [35] = 4, [36] = 1, [37] = 2,
                                   [38] = 4, [39] = 4, [40] = 1, [41] = 2, [42] = 4, [43] = 4, [44] = 8, [45] = 8, [46] = 4, [49] = 4,
                                   [54] = 16, [55] = 8, [57] = 4, [62] = 16, [63] = 8};

static int is_store(int op)
{
    return op == 31 || (op >= 40 && op <= 46) || op == 57 || op == 62 || op == 63;
}

static int any_branch(uint32_t w)
{
    int op = (int) (w >> 26);
    return (op >= 4 && op <= 7) || (op >= 20 && op <= 23) || op == 1 || (op == 17 && (w >> 21 & 31) == 8);
}

// Constants without a name: a double, or words that initialise a local array or struct.
static const char *data_text(const Game *g, uint32_t addr, int size, int is_double)
{
    char s[300] = "";
    const uint8_t *p = elf_at(&g->elf, addr, (uint32_t) size);
    if (!p) {
        return "constant data";
    }
    if (is_double) {
        double v;
        int digits = 1;
        memcpy(&v, p, 8);
        do {
            snprintf(s, sizeof s, "double %.*g", digits, v);
        } while (strtod(s + 7, NULL) != v && ++digits <= 17);
        return keep(s);
    }
    if (size < 4) {
        return keepf("constant %d", size == 1 ? (int8_t) *p : (int16_t) get16(p));
    }
    for (int i = 0; i < size; i += 4) {
        uint32_t w = get32(p + i);
        const Place to = w >= 0x100000 && w < 0x2000000 ? describe(g, NULL, w, 0, 1) : (Place) {.kind = O_DATA};
        const char *text = to.kind == O_GLOBAL || to.kind == O_STRING ? to.text : w + 65536 < 131072 || w >> 28 == 0 ? number_text((int32_t) w) : float_text(w);
        snprintf(s + strlen(s), sizeof s - strlen(s), "%s%s", i ? ", " : "constant ", text);
    }
    return keep(s);
}

static void set(Ins *x, int kind, int32_t value, const char *text)
{
    x->kind = (uint8_t) kind;
    x->value = value;
    x->text = text;
}

// Name every operand by following the registers through the unoptimised code.
static __attribute__((unused)) void analyse(const Game *g, Func *f)
{
    const uint8_t *code = elf_at(&g->elf, f->addr, f->size);
    f->n = code ? (int) (f->size / 4) : 0;
    f->ins = xalloc((size_t) f->n * sizeof *f->ins);
    uint8_t *target = xalloc((size_t) f->n + 1);
    Reg reg[32] = {0}, temp[64] = {0};
    int temp_at[64], ntemp = 0, frame = 0, started = 0;
    char s[400];
    for (int i = 0; i < f->n; i++) {
        uint32_t w = get32(code + 4 * i);
        int t = i + 1 + (int16_t) w;
        if (any_branch(w) && t >= 0 && t < f->n) {
            target[t] = 1;
        }
    }
    for (int i = 0; i < f->n; i++) {
        Ins *x = &f->ins[i];
        uint32_t w = x->word = get32(code + 4 * i), low = w & 0xFFFF;
        int op = (int) (w >> 26), rs = w >> 21 & 31, rt = w >> 16 & 31, rd = w >> 11 & 31, fn = w & 63, imm = (int16_t) w;
        x->strict = x->skel = w;
        if (target[i]) {
            memset(reg, 0, sizeof reg);
        }
        Reg base = reg[rs], got = {0};
        if (op == 2 || op == 3) {
            x->strict = x->skel = w & 0xFC000000;
        } else if (any_branch(w)) {
            x->skel = w & 0xFFFF0000;
            set(x, O_BRANCH, i + 1 + imm, NULL);
        } else if ((op >= 8 && op <= 15) || op == 24 || op == 25 || ACCESS[op]) {
            x->skel = w & 0xFFFF0000;
            if (rs < 29 || rs == 31) {
                x->strict = x->skel;
            }
        }
        if (ACCESS[op] || op == 9 || op == 25 || op == 8 || op == 24) {
            int access = ACCESS[op], store = is_store(op);
            int is_int = op != 49 && op != 57 && op != 54 && op != 62;                 // rt is an ordinary register
            if (rs == 0 && !access) {
                set(x, O_NUMBER, imm, number_text(imm));
                got = (Reg) {.kind = V_NUMBER, .value = (uint32_t) imm};
            } else if (rs == 29) {
                set(x, O_FRAME, imm, NULL);
                x->frame = access ? is_int && (rt == 31 || rt == 30 || rt == 28 || (rt >= 16 && rt < 24)) : rt == 29;
                if (!access && rt == 29 && !started) {
                    frame = -imm;
                    started = 1;
                }
            } else if (rs == 30) {
                Local *l = slot(g, f->debug, imm - frame);
                if (l) {
                    int off = imm - frame - l->offset;
                    Type *t = member_path(&g->debug, s, sizeof s, l->name, l->type, off, 0, !access);
                    set(x, O_LOCAL, imm, keep(s));
                    got = access ? loaded(g, t) : (Reg) {.kind = V_POINTER, .type = l->type, .off = off, .base = l->name};
                } else {                                     // a slot the compiler made for an unfinished expression
                    int k = 0;
                    set(x, O_FRAME, imm, NULL);
                    while (k < ntemp && temp_at[k] != imm) {
                        k++;
                    }
                    if (access && k < 64) {
                        if (k == ntemp) {
                            temp_at[ntemp++] = imm;
                        }
                        if (store) {
                            temp[k] = is_int ? reg[rt] : got;
                        } else {
                            got = temp[k];
                        }
                    }
                }
            } else if (rs == 28 || base.kind == V_HIGH || base.kind == V_DATA) {
                uint32_t a = (rs == 28 ? g->elf.gp : base.value) + (uint32_t) imm;
                int indexed = rs != 28 && base.indexed;
                Place p = describe(g, f, a, indexed, !access);
                if (access && (p.kind == O_STRING || p.kind == O_DATA)) {
                    p.kind = O_DATA;
                    p.text = indexed ? "constant data[]" : data_text(g, op == 26 ? a - 7 : a, access, op == 55 && base.kind == V_HIGH);
                }
                set(x, p.kind, (int32_t) a, p.text);
                if (rs != 28 && base.kind == V_HIGH) {
                    set(&f->ins[base.origin], O_PAIR, i, p.text);
                }
                if (access) {
                    got = loaded(g, p.type);
                } else if (p.var) {
                    got = (Reg) {.kind = V_POINTER, .type = p.var->type, .off = (int) (a - p.var->addr), .base = p.var->name, .indexed = indexed};
                } else if (p.kind == O_STRING || p.kind == O_DATA) {
                    got = (Reg) {.kind = V_DATA, .value = a, .indexed = indexed};
                } else if (p.kind == O_TABLE) {
                    const uint8_t *d;
                    for (uint32_t k = 0; (d = elf_at(&g->elf, a + 4 * k, 4)) && get32(d) - f->addr < f->size; k++) {
                        target[(get32(d) - f->addr) / 4] = 1;
                    }
                }
            } else if (base.kind == V_POINTER) {
                Type *t = member_path(&g->debug, s, sizeof s, base.base, base.type, base.off + imm, base.indexed, !access);
                set(x, O_MEMBER, imm, keep(s));
                if (access) {
                    got = loaded(g, t);
                } else {
                    got = base;
                    got.off += imm;
                }
            } else if (!access) {
                set(x, O_NUMBER, imm, number_text(imm));
            } else if (base.kind == V_NUMBER) {
                set(x, O_NUMBER, imm, keepf("address 0x%X", base.value + (uint32_t) imm));
            } else {
                set(x, O_OFFSET, imm, keepf("+0x%X from an untyped pointer", imm));
            }
            if (!store && is_int) {
                got.origin = i;
                reg[rt] = op == 26 || op == 27 ? (Reg) {0} : got;
            }
        } else if (op == 15) {
            set(x, O_NUMBER, (int32_t) (low << 16), number_text((int32_t) (low << 16)));
            reg[rt] = (Reg) {.kind = V_HIGH, .value = low << 16, .origin = i};
        } else if (op >= 10 && op <= 14) {
            int32_t v = op < 12 ? imm : (int32_t) low;
            if (op == 13 && (rs == 0 || base.kind == V_HIGH)) {
                v = (int32_t) (rs ? base.value | low : low);
                got = (Reg) {.kind = V_NUMBER, .value = (uint32_t) v, .origin = i};
            }
            set(x, O_NUMBER, v, number_text(v));
            if (got.kind && rs) {
                set(&f->ins[base.origin], O_PAIR, i, x->text);
            }
            reg[rt] = got;
        } else if (op == 3 || op == 2) {
            uint32_t to = ((f->addr + 4 * (uint32_t) i) & 0xF0000000) | (w & 0x3FFFFFF) << 2;
            const ElfSymbol *sym = elf_symbol_at(&g->elf, to);
            const Func *callee = func_at(g, to);
            set(x, O_CALL, (int32_t) to, callee ? callee->name : sym && sym->addr == to ? sym->name : number_text((int32_t) to));
            for (int k = 1; k < 26; k++) {
                if (k < 16 || k > 23) {
                    reg[k] = (Reg) {0};
                }
            }
            reg[2] = loaded(g, callee && callee->debug ? callee->debug->result : NULL);
        } else if (op == 0) {
            if (fn == 8 && rs == 31) {
                x->frame = 1;
                if (i + 1 < f->n && !get32(code + 4 * i + 4)) {
                    f->ins[i + 1].frame = 1;
                }
            } else if (fn == 9) {
                memset(reg, 0, sizeof reg);
            } else if ((fn == 0x21 || fn == 0x2D || fn == 0x25) && rd) {
                Reg other = reg[rt];
                int left = base.kind == V_POINTER || base.kind == V_HIGH || base.kind == V_DATA;
                int right = other.kind == V_POINTER || other.kind == V_HIGH || other.kind == V_DATA;
                Reg *far = base.kind == V_POINTER ? &other : &base;                    // an offset too long for one instruction
                if (fn == 0x21 && left + right > 0 && (base.kind == V_POINTER || other.kind == V_POINTER)
                    && (far->kind == V_NUMBER || (far->kind == V_HIGH && far->value < 0x100000))) {
                    Ins *from = &f->ins[far->origin];
                    got = far == &other ? base : other;
                    got.off += (int) far->value;
                    if (far->kind == V_NUMBER) {
                        member_path(&g->debug, s, sizeof s, got.base, got.type, got.off, got.indexed, 1);
                        set(from, O_MEMBER, from->value, keep(s));
                    } else {
                        set(from, O_PAIR, i, NULL);
                    }
                } else if ((rd == 30 && rs == 29) || (rd == 29 && rs == 30)) {
                    x->frame = 1;
                } else if (rt == 0 || rs == 0) {
                    got = rt ? other : base;
                } else if (fn != 0x25 && left != right) {
                    got = left ? base : other;
                    got.indexed = 1;
                }
                reg[rd] = got;
            } else if (fn != 8) {
                reg[rd] = got;
            }
        } else if (op == 17 && rs == 4 && (reg[rt].kind == V_HIGH || reg[rt].kind == V_NUMBER)) {
            Ins *from = &f->ins[reg[rt].origin];             // a float constant
            int how = (int) (from->word >> 26);
            if (from->kind == O_NUMBER && (how == 15 || how == 13)) {
                set(from, O_FLOAT, from->value, float_text(reg[rt].value));
            }
        } else if (op == 17 && rs == 0) {
            reg[rt] = got;
        } else if (op == 28) {
            reg[rd] = got;
        }
        reg[0] = (Reg) {0};
    }
    for (int i = 0; i < f->n; i++) {
        f->body += !f->ins[i].frame;
    }
    free(target);
}

// ---------------------------------------------------------------- the releases

static int cmp_func(const void *a, const void *b)
{
    const Func *x = a, *y = b;
    return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : 0;
}

static int load_game(Game *g, const char *title, const char *path, int is_sibling)
{
    memset(g, 0, sizeof *g);
    g->title = title;
    if (!elf_open(&g->elf, path) || !debug_load(&g->debug, &g->elf)) {
        return 0;
    }
    g->var = xalloc((size_t) g->debug.nvar * sizeof *g->var);
    for (int i = 0; i < g->debug.nvar; i++) {
        DebugVar *v = &g->debug.var[i];
        if (!v->is_static) {
            const ElfSymbol *s = elf_symbol(&g->elf, v->name);
            v->addr = s ? s->addr : 0;
        }
        if (v->addr) {
            g->var[g->nvar++] = v;
        }
    }
    qsort(g->var, (size_t) g->nvar, sizeof *g->var, cmp_var);
    if (!is_sibling) {
        own_debug = &g->debug;
        HhRow *r = hh_table("functions", &g->nfunc);
        g->func = xalloc((size_t) g->nfunc * sizeof *g->func);
        for (int i = 0; i < g->nfunc; i++) {
            g->func[i] = (Func) {.name = r[i].name, .file = r[i].file, .addr = r[i].addr, .size = r[i].size, .is_static = r[i].is_static, .prototype = r[i].text};
        }
        qsort(g->func, (size_t) g->nfunc, sizeof *g->func, cmp_func);
        for (int i = 0; i < g->debug.nfunc; i++) {
            Func *f = func_at(g, g->debug.func[i].addr);
            if (f) {
                f->debug = &g->debug.func[i];
            }
        }
        return 1;
    }
    g->func = xalloc((size_t) g->debug.nfunc * sizeof *g->func);
    for (int i = 0; i < g->debug.nfunc; i++) {
        DebugFunc *d = &g->debug.func[i];
        const ElfSymbol *s = elf_symbol_at(&g->elf, d->addr);
        if (s && s->addr == d->addr && s->size) {
            g->func[g->nfunc++] = (Func) {.name = d->name, .file = d->file, .addr = d->addr, .size = s->size, .is_static = d->is_static, .debug = d};
        }
    }
    qsort(g->func, (size_t) g->nfunc, sizeof *g->func, cmp_func);
    return 1;
}

static Func *find(const Game *g, const char *name, const char *file)
{
    Func *found = NULL;
    for (int i = 0; i < g->nfunc; i++) {
        if (!strcmp(g->func[i].name, name)) {
            if (!file || !strcmp(g->func[i].file, file)) {
                return &g->func[i];
            }
            found = found ? found : &g->func[i];
        }
    }
    return found;
}

static Game sibling[8];
static int nsibling;

// The releases that a list names. HH_SIBLINGS names another list to use instead, or "none".
static void load_siblings(const char *standard)
{
    const char *list = getenv("HH_SIBLINGS");
    if (list && !strcmp(list, "none")) {
        return;
    }
    const char *own = keepf("config/%s", strrchr(standard, '/') + 1);      // a release under games/ can have a list of its own
    char *text = read_file(list && *list ? hh_shared(list) : access(hh_path(own), R_OK) ? hh_shared(standard) : hh_path(own), NULL);
    for (char *line = text ? strtok(text, "\r\n") : NULL; line && nsibling < 8; line = strtok(NULL, "\r\n")) {
        char *eq = strstr(line, " = ");
        if (line[0] == '#' || !eq) {
            continue;
        }
        *eq = 0;
        const char *path = eq + 3;
        if (isalpha((unsigned char) path[0]) && path[1] == ':') {
            path = keepf("/mnt/%c%s", tolower((unsigned char) path[0]), path + 2);
        }
        if (load_game(&sibling[nsibling], line, path, 1)) {
            nsibling++;
        }
    }
}

#endif
