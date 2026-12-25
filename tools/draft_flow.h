// draft_flow.h -- basic blocks, short-circuit conditions, ?: and the statements around them
//
// At -O0 the compiler lays code out in source order and never threads jumps, so every construct keeps its shape.
// Line records split the code into statements; a branch without one of its own is part of an expression.

#ifndef DRAFT_FLOW_H
#define DRAFT_FLOW_H

#include "draft_node.h"

#define OP(w) ((w) >> 26)
#define RS(w) ((w) >> 21 & 31)
#define RT(w) ((w) >> 16 & 31)
#define RD(w) ((w) >> 11 & 31)
#define SA(w) ((w) >> 6 & 31)
#define FN(w) ((w) & 63)
#define IMM(w) ((int) (int16_t) (w))

enum { C_LEAF, C_AND, C_OR, C_NOT, C_SELECT };

typedef struct Item Item;
typedef struct Cond Cond;

struct Item {                     // straight code, or a ?: that only fills a temporary
    u32 lo, hi;
    Cond *c;
    Item *yes, *no;
    unsigned long long live;      // 2.9: the registers whose value differs between the two and is used below; the bits as in reads_of()
    Item *next;
};

struct Cond {
    int op;
    Cond *a, *b, *c;
    Item *pre;                    // leaf: code that runs before the branch
    u32 branch;                   // leaf: the branch instruction
};

typedef struct {
    i64 value;
    u32 to;
} CaseValue;

typedef struct {
    CaseValue *v;
    int n, cap;
    u32 other;                    // where the values without a case go
    bool table;
    int slot;                     // the temporary that holds the index, or -1
    u32 test;                     // the bounds check of a table
} Switch;

enum { E_FALL, E_JUMP, E_TWO, E_SWITCH };

typedef struct {
    u32 lo;                       // position: the address, until put_in_order() gives every block a new one
    u32 real;                     // its address in the game
    u32 back;                     // it closed a loop: where that starts
    Item *items, *last;
    int end;
    Cond *c;
    u32 t, f;                     // where it goes when the condition is true or false; t for a jump
    bool note;                    // a source line starts here
    bool dead;
    bool around;                  // the condition jumped around an unconditional jump
    bool hop;                     // 2.9: its jump goes to the instruction behind it
    int preds;
    Switch *sw;
    u32 closed;                   // loops already opened here end before this address
    bool closed_do;               // the one opened last is a do-while
} Block;

enum { S_CODE, S_IF, S_WHILE, S_FOR, S_DO, S_SWITCH, S_CASE, S_BREAK, S_CONTINUE, S_RETURN, S_GOTO, S_LABEL,
       S_STORE, S_CALL, S_COPY, S_LOADED, S_EXPR, S_NOTE };

typedef struct St St;

struct St {
    int kind;
    int line;
    u32 addr;
    int block;
    u32 label;                    // S_NOTE, S_LABEL, S_GOTO: the position jumped to
    Cond *c;
    bool invert;
    St *body, *other, *init, *step;
    Switch *sw;
    CaseValue *labels;            // S_CASE
    int nlabels;
    bool chained;                 // S_IF: stands on the line of the brace before it: } else if (x) {
    bool empty_else;              // S_IF: a jump over nothing
    bool stepped;                 // S_STORE: 2.9 worked out the address of x->y++ once more for its value
    bool is_default;
    Node *e, *to;                 // value; address stored to
    Node *base;                   // the register it was stored through, and the offset from it
    int off;
    int size;
    bool flt;
    const char *text;
    St *next;
};

// ---------------------------------------------------------------- the function being worked on

static Func *fn;
static u32 fn_ret;                // the epilogue: where every return goes
static int fn_frame;
static Block *blk;
static int n_blk, c_blk;
static int problems;              // things the draft could not express
static const char *problem_text;
static u32 *labels;               // addresses that need a label
static int n_labels, c_labels;

static u32 insn(u32 addr)
{
    return rd32(at(addr));
}

static void problem(const char *what)
{
    problems++;
    if (!problem_text) {
        problem_text = what;
    }
}

static Local *slot_owner(int off, u32 pc)
{
    Local *best = NULL;

    for (int i = 0; i < fn->np; i++) {
        int o = fn->p[i].slot + fn_frame, n = size_of(fn->p[i].type);
        if (fn->p[i].reg < 0 && off >= o && off < o + (n ? n : 4)) {
            return &fn->p[i];
        }
        if (fn->p[i].reg >= 0 && fn->p[i].home == off) {
            return &fn->p[i];
        }
    }
    for (int i = 0; i < fn->nl; i++) {
        Local *l = &fn->l[i];
        int o = l->slot + fn_frame, n = size_of(l->type);
        if (l->reg < 0 && !l->hidden && off >= o && off < o + (n ? n : 4)) {
            if (pc >= l->lo && pc < l->hi) {
                best = l;
            } else if (!best) {
                best = l;
            }
        }
    }
    return best;
}

// ---------------------------------------------------------------- branches

enum { B_NONE, B_ALWAYS, B_COND, B_TABLE };

static int branch_kind(u32 addr, u32 *to)
{
    u32 w = insn(addr);
    int op = OP(w);

    *to = addr + 4 + IMM(w) * 4;
    switch (op) {
    case 4:                                                // beq; b is beq zero,zero
        return RS(w) == 0 && RT(w) == 0 ? B_ALWAYS : B_COND;
    case 5: case 6: case 7:
        return B_COND;
    case 1:
        return RT(w) <= 1 ? B_COND : B_NONE;               // bltzl belongs to abs
    case 17:
        return RS(w) == 8 ? B_COND : B_NONE;
    case 2:
        *to = (w & 0x3FFFFFF) << 2;
        return B_ALWAYS;
    case 0:
        return FN(w) == 8 && RS(w) != 31 ? B_TABLE : B_NONE;
    }
    return B_NONE;
}

#define STEP 16                    // distance between two positions

static int *blk_index;            // block number + 1 by instruction
static u32 blk_from, blk_to;
static bool in_order;             // positions are in use instead of addresses
static u32 the_end;               // where every return goes: fn_ret, as a position once those are in use

static int block_number(u32 addr)
{
    if (in_order) {
        return addr >= STEP && addr < the_end ? (int) (addr / STEP) - 1 : -1;
    }
    return addr >= blk_from && addr < blk_to ? blk_index[(addr - blk_from) / 4] - 1 : -1;
}

static Block *block_at(u32 addr)
{
    int i = block_number(addr);

    return i >= 0 && !blk[i].dead ? &blk[i] : NULL;
}

static Block *after(const Block *b)
{
    for (int i = b - blk + 1; i < n_blk; i++) {
        if (!blk[i].dead) {
            return &blk[i];
        }
    }
    return NULL;
}

static Block *before(const Block *b)
{
    for (int i = b - blk - 1; i >= 0; i--) {
        if (!blk[i].dead) {
            return &blk[i];
        }
    }
    return NULL;
}

static u32 start_after(const Block *b)
{
    Block *n = after(b);

    return n ? n->lo : the_end;
}

static void find_blocks(u32 lo, u32 hi)
{
    u32 n = (hi - lo) / 4 + 2, to;
    bool *lead = calloc(n, 1), *hit = calloc(n, 1);

    lead[0] = true;
    for (u32 a = lo; a < hi; a += 4) {
        int k = branch_kind(a, &to);
        if (k == B_ALWAYS || k == B_COND) {
            if (to >= lo && to < hi) {
                lead[(to - lo) / 4] = hit[(to - lo) / 4] = true;
            }
        }
        if (k) {
            lead[(a + 8 - lo) / 4] = true;
            a += 4;
        } else if (note_at(fn->file, a) >= 0) {
            lead[(a - lo) / 4] = true;
        }
    }
    n_blk = c_blk = 0;
    blk = NULL;
    for (u32 a = lo; a < hi;) {
        Block b = { .lo = a, .real = a };
        u32 e = a, end;
        int k = B_NONE;
        while (e < hi) {
            k = branch_kind(e, &to);
            if (k) {
                break;
            }
            e += 4;
            if (e < hi && lead[(e - lo) / 4]) {
                break;
            }
        }
        end = k ? e + 8 : e;
        b.note = note_at(fn->file, a) >= 0;
        b.items = b.last = NEW(Item);
        b.items->lo = a;
        b.items->hi = e;
        b.end = k == B_ALWAYS ? E_JUMP : k == B_COND ? E_TWO : k == B_TABLE ? E_SWITCH : E_FALL;
        if (k == B_COND) {
            b.c = NEW(Cond);
            b.c->branch = e;
            b.t = to;
            b.f = end;
        } else if (k == B_ALWAYS) {
            b.t = to;
            b.hop = old_compiler && to == end;
        } else {
            b.t = end;
        }
        GROW(blk, n_blk, c_blk);
        blk[n_blk++] = b;
        a = end;
    }
    blk_from = lo;
    blk_to = hi;
    blk_index = mem(sizeof(int) * n);
    for (int i = 0; i < n_blk; i++) {
        blk_index[(blk[i].lo - lo) / 4] = i + 1;
    }
    free(lead);
    free(hit);
}

static void count_preds(void)
{
    for (int i = 0; i < n_blk; i++) {
        blk[i].preds = 0;
    }
    for (int i = 0; i < n_blk; i++) {
        Block *b = &blk[i], *to;
        if (b->dead) {
            continue;
        }
        if (b->end == E_SWITCH && b->sw) {
            for (int k = 0; k < b->sw->n; k++) {
                if ((to = block_at(b->sw->v[k].to))) {
                    to->preds++;
                }
            }
            if ((to = block_at(b->sw->other))) {
                to->preds++;
            }
            continue;
        }
        if ((to = block_at(b->t))) {
            to->preds++;
        }
        if (b->end == E_TWO && (to = block_at(b->f))) {
            to->preds++;
        }
    }
}

// ---------------------------------------------------------------- switch

static u32 code_end(const Block *b)
{
    return b->items->hi + (b->end == E_FALL ? 0 : 8);
}

static bool is_store(int op)
{
    return op == 40 || op == 41 || op == 43 || op == 57 || op == 63 || op == 44 || op == 45 || op == 31 || op == 42 || op == 46;
}

// The registers an instruction reads and writes: bit 0-31 r, 32-63 f
typedef unsigned long long Regs;

static Regs reads_of(u32 w, Regs *sets)
{
    int op = OP(w), fmt = RS(w);
    Regs one = 1, s = one << RS(w), t = one << RT(w), d = one << RD(w), ft = t << 32, fs = d << 32, fd = one << (32 + SA(w));

    *sets = 0;
    switch (op) {
    case 0:
        *sets = FN(w) == 8 ? 0 : FN(w) == 9 ? (Regs) 1 << 31 : d & ~one;
        return (s | t) & ~one;
    case 28:
        *sets = d & ~one;
        return (s | t) & ~one;
    case 1: case 6: case 7: case 22: case 23:
        return s & ~one;
    case 4: case 5: case 20: case 21:
        return (s | t) & ~one;
    case 2: case 3: case 47: case 51:
        return 0;
    case 15:
        *sets = t & ~one;
        return 0;
    case 26: case 27: case 34: case 38:                    // they keep a part of the register
        *sets = t & ~one;
        return (s | t) & ~one;
    case 17:
        if (fmt == 0 || fmt == 2) {
            *sets = t & ~one;
            return fs;
        }
        if (fmt == 4 || fmt == 6) {
            *sets = fs;
            return t & ~one;
        }
        if (fmt == 8) {
            return 0;
        }
        *sets = FN(w) >= 48 ? 0 : fd;
        return fmt == 20 ? fs : FN(w) == 5 || FN(w) == 6 || FN(w) == 7 || FN(w) == 36 ? fs : FN(w) == 4 ? ft : fs | ft;
    case 49:
        *sets = ft;
        return s & ~one;
    case 57:
        return (s & ~one) | ft;
    }
    if (is_store(op)) {
        return (s | t) & ~one;
    }
    *sets = t & ~one;                                      // the arithmetic with constants, and loads
    return s & ~one;
}

// A block that only compares the index in stack slot `slot` with constants. 2.9 keeps it in a register: slot is -100 - its number
static bool tests_only(const Block *b, u32 from, int slot)
{
    bool reads = false;
    int kept = slot <= -100 ? -100 - slot : 0;

    if (b->end == E_SWITCH || (b->note && from == b->lo)) {
        return false;
    }
    for (u32 a = from; a < code_end(b); a += 4) {
        u32 w = insn(a);
        int op = OP(w);
        if (w == 0) {
            continue;
        }
        if (kept) {
            bool sets = op == 9 || op == 25 || op == 15 || op == 13 || op == 10 || op == 11;
            if ((sets && (int) RT(w) == kept) || (op == 0 && (int) RD(w) == kept)) {
                return false;
            }
            reads |= (int) RS(w) == kept || ((op == 4 || op == 5 || op == 0) && (int) RT(w) == kept);
        }
        if ((op == 35 || op == 55) && RS(w) == 30 && IMM(w) == slot) {
            reads = true;
        } else if ((op == 9 || op == 25) && RS(w) == 0) {
        } else if (op == 15 || op == 13 || op == 10 || op == 11 || op == 4 || op == 5 || op == 6 || op == 7 || (op == 1 && RT(w) <= 1)) {
        } else if (op == 0 && (FN(w) == 42 || FN(w) == 43)) {
        } else {
            return false;
        }
    }
    return reads || b->end == E_JUMP;
}

// Where the tests send one value
static u32 run_tests(u32 pc, int reg, i64 value, const bool *test)
{
    i64 r[32] = { 0 };

    r[reg] = value;
    for (int steps = 0; steps < 2000; steps++) {
        u32 w, to;
        int i;
        i = block_number(pc);
        if (i >= 0 && !test[i]) {
            return pc;
        }
        if (pc >= fn_ret) {
            return pc;
        }
        w = insn(pc);
        to = pc + 4 + IMM(w) * 4;
        switch (OP(w)) {
        case 35: case 55: r[RT(w)] = value; break;
        case 9: case 25: r[RT(w)] = r[RS(w)] + IMM(w); break;
        case 15: r[RT(w)] = (int32_t) (w << 16); break;
        case 13: r[RT(w)] = r[RS(w)] | (w & 0xFFFF); break;
        case 10: r[RT(w)] = r[RS(w)] < IMM(w); break;
        case 11: r[RT(w)] = (u64) r[RS(w)] < (u64) (i64) IMM(w); break;
        case 0:
            if (FN(w) == 42) {
                r[RD(w)] = r[RS(w)] < r[RT(w)];
            } else if (FN(w) == 43) {
                r[RD(w)] = (u64) r[RS(w)] < (u64) r[RT(w)];
            }
            break;
        case 4: if (r[RS(w)] == r[RT(w)]) { pc = to; continue; } pc += 8; continue;
        case 5: if (r[RS(w)] != r[RT(w)]) { pc = to; continue; } pc += 8; continue;
        case 6: if (r[RS(w)] <= 0) { pc = to; continue; } pc += 8; continue;
        case 7: if (r[RS(w)] > 0) { pc = to; continue; } pc += 8; continue;
        case 1: if (RT(w) == 0 ? r[RS(w)] < 0 : r[RS(w)] >= 0) { pc = to; continue; } pc += 8; continue;
        }
        pc += 4;
    }
    return 0;
}

static void add_case(Switch *s, i64 v, u32 to)
{
    GROW(s->v, s->n, s->cap);
    s->v[s->n++] = (CaseValue) { v, to };
}

static void find_switches(void)
{
    for (int i = 0; i < n_blk; i++) {
        Block *b = &blk[i];
        u32 store = 0;
        int slot = 0, reg = 0, count = 0;

        if (b->dead) {
            continue;
        }
        if (b->end == E_SWITCH) {                          // a jump table: the block before checks the bounds
            Block *h = i ? &blk[i - 1] : NULL;
            u32 table = 0, hi = 0, n = 0;
            for (u32 a = b->lo; a < b->items->hi; a += 4) {
                u32 w = insn(a);
                if (OP(w) == 15) {
                    hi = w << 16;
                } else if (OP(w) == 9 && hi && !table) {
                    table = hi + IMM(w);
                }
            }
            for (u32 a = h ? h->lo : b->lo; h && a < h->items->hi; a += 4) {
                if (OP(insn(a)) == 11) {
                    n = IMM(insn(a));
                }
            }
            if (!h || !table || !n || !at(table) || h->end != E_TWO) {
                problem("a jump through a register");
                continue;
            }
            Switch *s = NEW(Switch);
            s->table = true;
            s->slot = -1;
            s->other = h->t == b->lo ? h->f : h->t;
            s->test = h->c->branch;
            for (u32 k = 0; k < n; k++) {
                u32 to = rd32(at(table + 4 * k));
                if (to != s->other || k == 0 || k == n - 1) {       // the table runs from the least case to the greatest
                    add_case(s, k, to);
                }
            }
            int cost = 0;                                  // fewer than five labels, ranges counted as two, make no table
            for (int k = 0, q; k < s->n; k = q) {
                for (q = k + 1; q < s->n && s->v[q].value == s->v[q - 1].value + 1 && s->v[q].to == s->v[k].to; q++) {
                }
                cost += q - k > 1 ? 2 : 1;
            }
            if (cost < 5) {
                s->n = 0;
                for (u32 k = 0; k < n; k++) {
                    add_case(s, k, rd32(at(table + 4 * k)));
                }
            }
            h->end = E_SWITCH;
            h->sw = s;
            b->dead = true;
            continue;
        }
        if (b->end != E_TWO) {
            continue;
        }
        for (u32 a = b->lo; a < b->items->hi; a += 4) {
            u32 w = insn(a);
            if ((OP(w) == 43 || OP(w) == 63) && RS(w) == 30 && !slot_owner(IMM(w), a)) {
                store = a;
                slot = IMM(w);
                reg = RT(w);
            }
        }
        if (!store && old_compiler) {                      // the last register set before a test of it, which the next test uses too
            for (int r = 2; r < 24 && !store; r++) {
                u32 last = 0;
                for (u32 a = b->lo; a < b->items->hi; a += 4) {
                    Regs sets;
                    reads_of(insn(a), &sets);
                    last = sets >> r & 1 ? a : last;
                }
                Block *q = last && tests_only(b, last + 4, -100 - r) ? block_at(b->f) : NULL;
                if (q && q->end == E_JUMP) {
                    q = block_at(b->t);
                }
                if (q && q->end == E_TWO && tests_only(q, q->lo, -100 - r)) {
                    store = last;
                    slot = -100 - r;
                    reg = r;
                }
            }
        }
        if (!store || !tests_only(b, store + 4, slot)) {
            continue;
        }
        bool *test = calloc(n_blk, 1);
        i64 seen[600], written[600];                       // written: every case has a test for its own value
        int ns = 0, nw = 0;
        test[i] = true;
        for (bool again = true; again;) {
            again = false;
            for (int k = i; k < n_blk; k++) {
                if (!test[k]) {
                    continue;
                }
                for (int side = 0; side < 2; side++) {
                    u32 to = side ? blk[k].f : blk[k].t;
                    for (int j = i + 1; j < n_blk; j++) {
                        if (blk[j].lo == to && to && !test[j] && tests_only(&blk[j], blk[j].lo, slot)) {
                            test[j] = again = true;
                        }
                    }
                    if (blk[k].end != E_TWO) {
                        break;
                    }
                }
            }
        }
        for (int k = 0; k < n_blk; k++) {
            count += test[k] && blk[k].end == E_TWO;
        }
        if (count >= 2) {
            Switch *s = NEW(Switch);
            i64 hi = 0;
            for (int k = 0; k < n_blk; k++) {
                i64 up = 0, last = 0;
                if (test[k] && blk[k].end == E_TWO && (OP(insn(blk[k].c->branch)) == 4 || OP(insn(blk[k].c->branch)) == 5) && nw < 600) {
                    u32 w = insn(blk[k].c->branch);
                    for (u32 a = k == i ? store + 4 : blk[k].lo; RT(w) && RS(w) && a < blk[k].c->branch; a += 4) {
                        u32 x = insn(a);
                        last = OP(x) == 15 ? (int32_t) (x << 16) : OP(x) == 13 ? (last | (x & 0xFFFF)) : OP(x) == 9 && !RS(x) ? IMM(x) : last;
                    }
                    bool range = false;                    // slti; bnez: not a case
                    for (u32 a = k == i ? store + 4 : blk[k].lo; a < blk[k].c->branch; a += 4) {
                        u32 x = insn(a);
                        range |= (OP(x) == 10 || OP(x) == 11) && (RT(x) == RS(w) || RT(x) == RT(w));
                        range |= OP(x) == 0 && (FN(x) == 42 || FN(x) == 43);
                    }
                    if (!range) {
                        written[nw++] = last;
                    }
                }
                for (u32 a = k == i ? store + 4 : blk[k].lo; test[k] && a < code_end(&blk[k]); a += 4) {
                    u32 w = insn(a);
                    int op = OP(w);
                    i64 v = 0;
                    if (op == 15) {
                        up = v = (int32_t) (w << 16);
                    } else if (op == 13) {
                        v = up | (w & 0xFFFF);
                        up = 0;
                    } else if ((op == 9 && RS(w) == 0) || op == 10 || op == 11) {
                        v = IMM(w);
                    } else if (op != 6 && op != 7 && op != 1 && !(op == 4 && RT(w) == 0) && !(op == 5 && RT(w) == 0)) {
                        continue;
                    }
                    for (int d = -1; d <= 1 && ns < 600; d++) {
                        bool old = false;
                        for (int q = 0; q < ns; q++) {
                            old |= seen[q] == v + d;
                        }
                        if (!old) {
                            seen[ns++] = v + d;
                        }
                        hi = v + d > hi ? v + d : hi;
                    }
                }
            }
            s->slot = slot;
            s->other = run_tests(store + 4, reg, hi + 1000, test);
            for (int p = 0; p < ns; p++) {                 // in increasing order
                for (int q = p + 1; q < ns; q++) {
                    if (seen[q] < seen[p]) {
                        i64 t = seen[p];
                        seen[p] = seen[q];
                        seen[q] = t;
                    }
                }
            }
            for (int p = 0; p < ns; p++) {
                u32 to = run_tests(store + 4, reg, seen[p], test);
                bool label = false;
                for (int q = 0; q < nw; q++) {
                    label |= written[q] == seen[p];
                }
                if (to == s->other && label) {             // case 1: break;
                    add_case(s, seen[p], to);
                }
                if (to != s->other) {
                    add_case(s, seen[p], to);
                    if (p + 1 < ns && seen[p + 1] > seen[p] + 1 && run_tests(store + 4, reg, seen[p] + 1, test) == to) {
                        for (i64 v = seen[p] + 1; v < seen[p + 1] && v < seen[p] + 300; v++) {
                            add_case(s, v, to);
                        }
                    }
                }
            }
            b->end = E_SWITCH;
            b->sw = s;
            b->items->hi = store + 4;
            for (int k = i + 1; k < n_blk; k++) {
                if (test[k]) {
                    blk[k].dead = true;
                }
            }
        }
        free(test);
    }
}

// ---------------------------------------------------------------- expressions that branch

// Does this code only fill temporaries?  0: no; 1: nothing stored; 2: ends with a temporary filled
static int temp_only(const Item *it)
{
    int state = 1;

    for (; it; it = it->next) {
        if (it->c) {
            int y = temp_only(it->yes), n = it->no ? temp_only(it->no) : 2;
            if (!y || !n) {
                return 0;
            }
            state = it->live ? state : 2;
            continue;
        }
        for (u32 a = it->lo; a < it->hi; a += 4) {
            u32 w = insn(a);
            int op = OP(w);
            if (is_store(op)) {
                if (RS(w) == 29) {
                    continue;                              // an argument on its way to a call
                }
                if (RS(w) != 30 || slot_owner(IMM(w), a)) {
                    return 0;
                }
                state = 2;
            } else if (op == 3 || (op == 0 && FN(w) == 9)) {
                state = 3;                                 // a call whose result must still be kept
            }
        }
    }
    return state == 3 ? 0 : state;
}

// 2.9 keeps the value of c ? x : y in a register. What this code may leave in registers. 0 when it does something else: a store, a call whose result is lost
static Regs values_only(const Item *it)
{
    Regs all = 0, call = 0;

    for (; it; it = it->next) {
        if (it->c) {
            if (!it->live && !(temp_only(it->yes) && (!it->no || temp_only(it->no)))) {
                return 0;
            }
            all |= it->live;
            continue;
        }
        for (u32 a = it->lo; a < it->hi; a += 4) {
            u32 w = insn(a);
            Regs sets, reads = reads_of(w, &sets);
            if (is_store(OP(w)) && RS(w) != 29 && (RS(w) != 30 || slot_owner(IMM(w), a))) {
                return 0;
            }
            if (reads & call) {
                call = 0;
            }
            all |= sets;
            if (OP(w) == 3 || (OP(w) == 0 && FN(w) == 9)) {
                if (call) {
                    return 0;
                }
                call = 1ull << 2 | 1ull << 32;             // its result: v0 or f0
                all |= call;
            }
        }
    }
    return all;
}

static void live_items(const Item *it, Regs *open, Regs *live);

static void live_cond(const Cond *c, Regs *open, Regs *live)
{
    if (!c) {
        return;
    }
    if (c->op == C_LEAF) {
        Regs sets, reads;
        live_items(c->pre, open, live);
        for (u32 a = c->branch; a <= c->branch + 4; a += 4) {
            reads = reads_of(insn(a), &sets);
            *live |= *open & reads;
            *open &= ~(reads | sets);
        }
        return;
    }
    live_cond(c->a, open, live);
    live_cond(c->b, open, live);
    live_cond(c->c, open, live);
}

static void live_items(const Item *it, Regs *open, Regs *live)
{
    static const Regs kept = 0xFF0000ull | 0xFFF00000ull << 32;            // over a call; a value on its way to one is moved there

    for (; it && *open; it = it->next) {
        if (it->c) {
            Regs yes = 0, no = 0;
            live_cond(it->c, open, live);
            yes = no = *open;
            live_items(it->yes, &yes, live);
            live_items(it->no, &no, live);
            *open = yes | no;
            continue;
        }
        for (u32 a = it->lo; a < it->hi && *open; a += 4) {
            u32 w = insn(a);
            Regs sets, reads = reads_of(w, &sets);
            *live |= *open & reads;
            *open &= ~(reads | sets);
            if (OP(w) == 3 || (OP(w) == 0 && FN(w) == 9)) {
                *open &= kept;
            }
        }
    }
}

// Which of these registers does the code from here on read before it sets them?
static Regs live_from(u32 at, Regs open, int depth)
{
    Block *b = at && at != the_end && depth < 6 ? block_at(at) : NULL;
    Regs live = 0;

    if (at && at == the_end && !is_void(fn->ret)) {        // return a <= b; leaves the value in v0 or f0
        return open & (is_float(fn->ret) && size_of(fn->ret) == 4 ? 1ull << 32 : 1ull << 2);
    }
    if (!b || !open) {
        return 0;
    }
    live_items(b->items, &open, &live);
    if (b->end == E_TWO) {
        live_cond(b->c, &open, &live);
        return live | live_from(b->t, open, depth + 1) | live_from(b->f, open, depth + 1);
    }
    return b->end == E_SWITCH ? live : live | live_from(b->t, open, depth + 1);
}

static bool only_jump(const Block *b)
{
    if (b->end != E_JUMP || b->note || !b->items || b->items->next || b->items->c) {
        return false;
    }
    for (u32 a = b->items->lo; a < b->items->hi; a += 4) {
        if (insn(a)) {
            return false;
        }
    }
    return true;
}

static void append(Block *b, Item *it)
{
    if (!b->items) {
        b->items = it;
    } else {
        b->last->next = it;
    }
    while (it->next) {
        it = it->next;
    }
    b->last = it;
}

static Cond *cond(int op, Cond *a, Cond *b)
{
    Cond *c;

    if (op == C_NOT && a->op == C_NOT) {
        return a->a;
    }
    c = NEW(Cond);
    c->op = op;
    c->a = a;
    c->b = b;
    return c;
}

// Does the last test of a condition, or of its opposite, belong to an ||?  That decides how the compiler ends the test:
// if (a || b) break;        the last test jumps out itself
// if (a && b) break;        it jumps to what follows, and a jump out comes after it, as for a single test
// if (!(a && b)) break;     the same, however the ! is arranged inside
static bool is_mixed(const Cond *c)                        // && and || in one condition
{
    int top = 0;

    for (; c && c->op == C_NOT; c = c->a) {
    }
    if (!c || (c->op != C_AND && c->op != C_OR)) {
        return false;
    }
    top = c->op;
    for (int k = 0; k < 2; k++) {
        const Cond *q = k ? c->b : c->a;
        bool turned = false;
        for (; q && q->op == C_NOT; q = q->a) {
            turned = !turned;
        }
        if (q && (q->op == C_AND || q->op == C_OR) && (((int) q->op != top) != turned)) {
            return true;
        }
        if (q && (q->op == C_AND || q->op == C_OR) && is_mixed(q)) {
            return true;
        }
    }
    return false;
}

static bool ends_in_or(const Cond *c, bool inverted)
{
    while (c && c->op != C_LEAF && c->op != C_SELECT) {
        if (c->op == C_NOT) {
            inverted = !inverted;
            c = c->a;
        } else {
            if (c->op == (inverted ? C_AND : C_OR)) {
                return true;
            }
            c = c->b;
        }
    }
    return false;
}

static bool is_float_test(const Block *b)
{
    const Cond *c = b->c;

    while (c && c->op != C_LEAF) {
        c = c->op == C_NOT ? c->a : c->b;
    }
    return c && OP(insn(c->branch)) == 17;
}

static bool reduce_once(int *from)
{
    for (int i = *from; i < n_blk; i++) {
        Block *a = &blk[i], *b, *c;

        *from = i;
        if (a->dead) {
            continue;
        }
        b = after(a);
        // a branch around a jump: L1 when true, else fall into "b L2"
        if (a->end == E_TWO && b && only_jump(b) && b->preds == 1 && (a->t == b->lo || a->f == b->lo) && a->t != a->f &&
            ((a->t == b->lo ? a->f : a->t) == start_after(b) || !(after(b) && after(b)->note) || !(a->t <= a->lo || a->f <= a->lo || b->t > start_after(b)))) {
            u32 *side = a->t == b->lo ? &a->t : &a->f;
            *side = b->t;
            a->around = true;
            b->dead = true;
            return true;
        }
        // a && b, a || b
        if (a->end == E_TWO && b && b->end == E_TWO && b->preds == 1 && !b->note && !b->sw && (a->t == b->lo || a->f == b->lo) && a->t != a->f) {
            bool when = a->t == b->lo;                     // b runs when a is this
            u32 skip = when ? a->f : a->t;
            Cond *right = b->c;
            bool of_float = is_float_test(a);              // always jumps around a jump
            if (a->around && !is_float_test(a) && ends_in_or(a->c, !when) && (skip == b->t || skip == b->f)) {
                continue;                                  // if (p || q) { if (r) { ... } }
            }
            if (skip == b->t || skip == b->f) {
                Cond *left = a->c;
                Item *pre = b->items;
                if (right->op == C_LEAF && !right->pre) {
                    right->pre = pre;
                } else if (pre) {                          // the code belongs to the first test
                    Cond *first = right;
                    while (first->op != C_LEAF) {
                        first = first->a;
                    }
                    Item *l = pre;
                    while (l->next) {
                        l = l->next;
                    }
                    l->next = first->pre;
                    first->pre = pre;
                }
                if (when) {                                // a false: skip
                    a->c = skip == b->f ? cond(C_AND, left, right) : cond(C_OR, cond(C_NOT, left, NULL), right);
                } else {
                    a->c = skip == b->t ? cond(C_OR, left, right) : cond(C_AND, cond(C_NOT, left, NULL), right);
                }
                a->t = b->t;
                a->f = b->f;
                a->around = b->around || (a->around && !of_float);
                b->dead = true;
                count_preds();
                return true;
            }
        }
        // (c ? x : y) < z: the compare is done on both sides, and both lead to the same two places
        if (a->end == E_TWO && a->t != a->f) {
            Block *p = block_at(a->t), *q = block_at(a->f);
            if (p && q && p != q && p > a && q > a && p->end == E_TWO && q->end == E_TWO && p->preds == 1 && q->preds == 1 && !p->note && !q->note && !p->sw && !q->sw && p->t != p->f) {
                bool straight = p->t == q->t && p->f == q->f, crossed = p->t == q->f && p->f == q->t;
                if (straight || crossed) {
                    Cond *n = NEW(Cond), *side[2] = { p->c, q->c };
                    for (int k = 0; k < 2; k++) {
                        Cond *first = side[k];
                        Item *pre = k ? q->items : p->items;
                        while (first->op != C_LEAF) {
                            first = first->a;
                        }
                        if (pre) {
                            Item *l = pre;
                            while (l->next) {
                                l = l->next;
                            }
                            l->next = first->pre;
                            first->pre = pre;
                        }
                    }
                    n->op = C_SELECT;
                    n->a = a->c;
                    n->b = side[0];
                    n->c = straight ? side[1] : cond(C_NOT, side[1], NULL);
                    a->c = n;
                    a->t = p->t;
                    a->f = p->f;
                    a->around |= p->around | q->around;
                    p->dead = q->dead = true;
                    count_preds();
                    return true;
                }
            }
        }
        // c ? x : y into a temporary
        if (a->end == E_TWO && b && b->preds == 1 && !b->note && (a->t == b->lo || a->f == b->lo) && a->t != a->f && (b->end == E_JUMP || b->end == E_FALL) && temp_only(b->items) == 2) {
            u32 join = b->t, skip = a->t == b->lo ? a->f : a->t;
            Item *it = NEW(Item);
            it->c = a->t == b->lo ? a->c : cond(C_NOT, a->c, NULL);
            it->yes = b->items;
            if (skip == join) {
                b->dead = true;
            } else {
                c = after(b);
                if (!c || c->lo != skip || c->preds != 1 || c->note || (c->end != E_JUMP && c->end != E_FALL) || c->t != join || temp_only(c->items) != 2) {
                    goto next;
                }
                it->no = c->items;
                b->dead = c->dead = true;
            }
            append(a, it);
            a->c = NULL;
            a->end = join == start_after(a) ? E_FALL : E_JUMP;
            a->t = join;
            a->f = 0;
            count_preds();
            return true;
        }
        // the same into a register
        if (old_compiler && a->end == E_TWO && b && b->preds == 1 && !b->note && (a->t == b->lo || a->f == b->lo) && a->t != a->f && (b->end == E_JUMP || b->end == E_FALL)) {
            u32 join = b->t, skip = a->t == b->lo ? a->f : a->t;
            Regs live = values_only(b->items);
            c = skip == join ? NULL : after(b);
            if (c && (c->lo != skip || c->preds != 1 || c->note || (c->end != E_JUMP && c->end != E_FALL) || c->t != join)) {
                goto next;
            }
            live = c ? live & values_only(c->items) : skip == join ? live : 0;
            live = live ? live_from(join, live, 0) : 0;
            if (live) {
                Item *it = NEW(Item);
                it->c = a->t == b->lo ? a->c : cond(C_NOT, a->c, NULL);
                it->yes = b->items;
                it->no = c ? c->items : NULL;
                it->live = live;
                b->dead = true;
                if (c) {
                    c->dead = true;
                }
                append(a, it);
                a->c = NULL;
                a->end = join == start_after(a) ? E_FALL : E_JUMP;
                a->t = join;
                a->f = 0;
                count_preds();
                return true;
            }
        }
next:
        // straight on into the rest of the same statement
        if ((a->end == E_FALL || (a->end == E_JUMP && a->t == start_after(a) && !a->hop)) && b && b->preds == 1 && !b->note && b->lo == a->t) {
            if (b->items) {
                append(a, b->items);
            }
            a->end = b->end;
            a->c = b->c;
            a->t = b->t;
            a->f = b->f;
            a->sw = b->sw;
            a->around = b->around;
            a->hop = b->hop;
            b->dead = true;
            count_preds();
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- statements

// Put moved blocks back.
//
// The compiler merges a block that has one way out with the next one when that has one way in, even at -O0, and moves
// code to do it: what follows a loop ends up at the loop's exit test, a lone return goes to the end of the function.
// Source lines only grow in the order the compiler first wrote the code, except for the step of a for loop.
static bool leads_to(const Block *b, u32 to)
{
    if (b->dead) {
        return false;
    }
    if (b->end == E_SWITCH) {
        bool r = b->sw && b->sw->other == to;
        for (int k = 0; b->sw && k < b->sw->n; k++) {
            r |= b->sw->v[k].to == to;
        }
        return r;
    }
    return b->t == to || (b->end == E_TWO && b->f == to);
}

typedef struct {
    int head, size;
    bool *in;
    bool *also;                   // blocks between its ends that leave it: { x = 1; break; }
    bool done;
} Loop;

static bool leads_past(int i, int last)                    // does this block lie behind a loop, if only through jumps?
{
    for (int k = 0; k < 4 && i >= 0 && i <= last && only_jump(&blk[i]); k++) {
        i = block_number(blk[i].t);
    }
    return i < 0 || i > last;
}

// The compiler writes a nop in front of a label of the source, and none in front of a loop: a jump back to such a place is a goto.
// (opgDataScreen: do while, while (1) and for (;;) were compiled, and each lacks the nop.) 2.9 writes it in front of every loop.
static bool source_label(const Block *b)
{
    u32 a = b->real, to;

    return !old_compiler && a >= fn->addr + 12 && !insn(a - 4) && branch_kind(a - 8, &to) == B_NONE && OP(insn(a - 8)) != 3 && !(OP(insn(a - 8)) == 0 && (FN(insn(a - 8)) == 8 || FN(insn(a - 8)) == 9))
        && OP(insn(a - 8)) != 17;                          // the nop after mtc1 or a float compare
}

static Loop *find_loops(int *count)
{
    Loop *loop = NULL;
    int n = 0, cap = 0, *stack = mem(sizeof(int) * (n_blk + 1));

    for (int h = 0; h < n_blk; h++) {
        Loop l = { .head = h };
        int top = 0;
        if (source_label(&blk[h])) {
            continue;
        }
        for (int i = h; i < n_blk && !blk[h].dead; i++) {
            if (blk[i].end != E_FALL && blk[i].end != E_SWITCH && leads_to(&blk[i], blk[h].lo)) {
                if (!l.in) {
                    l.in = mem(n_blk);
                    l.in[h] = true;
                }
                if (!l.in[i]) {
                    l.in[i] = true;
                    stack[top++] = i;
                }
            }
        }
        if (!l.in) {
            continue;
        }
        while (top) {
            int q = stack[--top];
            for (int i = 0; i < n_blk; i++) {
                if (!l.in[i] && leads_to(&blk[i], blk[q].lo)) {
                    l.in[i] = true;
                    stack[top++] = i;
                }
            }
        }
        for (int i = 0; i < n_blk; i++) {
            l.size += l.in[i];
        }
        l.also = mem(n_blk + 1);
        int last = h, line = line_at(fn->file, blk[h].real);
        for (int i = h; i < n_blk; i++) {
            last = l.in[i] && leads_to(&blk[i], blk[h].lo) ? i : last;
        }
        for (bool again = true; again;) {
            again = false;
            for (int i = h + 1; i < last; i++) {
                if (l.in[i] || l.also[i] || blk[i].dead || !blk[i].preds) {
                    continue;
                }
                bool ok = true;                            // what the loop's own test leads to was moved here
                for (int q = 0; q < n_blk; q++) {
                    if (!blk[q].dead && leads_to(&blk[q], blk[i].lo)) {
                        ok &= q == i || ((l.in[q] || l.also[q]) && line_at(fn->file, blk[q].real) != line);
                    }
                }
                if (ok) {
                    l.also[i] = again = true;
                }
            }
        }
        // the same for blocks that come after the end of the loop because the end itself was moved up
        u32 exit = 0;
        for (int i = h; i < n_blk && !exit; i++) {
            if (blk[i].dead || (i > h && blk[i].note)) {
                break;
            }
            if (blk[i].end == E_TWO) {
                int t = block_number(blk[i].t), f = block_number(blk[i].f);
                exit = t < 0 || (!l.in[t] && leads_past(t, last)) ? blk[i].t : f < 0 || (!l.in[f] && leads_past(f, last)) ? blk[i].f : 0;
            }
        }
        for (int k = 0; exit && k < 3 && block_number(exit) >= 0 && only_jump(&blk[block_number(exit)]); k++) {
            exit = blk[block_number(exit)].t;
        }
        for (int i = last + 1; i < n_blk; i++) {
            int from = -1, limit = exit ? line_at(fn->file, exit) : 1 << 30;
            if (blk[i].dead || blk[i].preds != 1 + leads_to(&blk[i], blk[i].lo) || !blk[i].note || blk[i].lo == exit || line_at(fn->file, blk[i].real) >= limit) {
                continue;
            }
            for (int q = 0; q < n_blk && from < 0; q++) {
                from = q != i && !blk[q].dead && leads_to(&blk[q], blk[i].lo) ? q : -1;
            }
            if (from >= 0 && !exit && !(line_at(fn->file, blk[i].real) == line_at(fn->file, blk[from].real) + 1 && blk[i].t == the_end)) {
                continue;                                  // while (1): only a return right below its test is inside for sure
            }
            if (from >= 0 && (l.in[from] || l.also[from]) && line_at(fn->file, blk[from].real) != line && line_at(fn->file, blk[i].real) > line) {
                l.also[i] = true;
            }
        }
        // and for whole groups of them, with loops of their own: everything between the head and what follows the loop that
        // can only be reached from inside
        if (exit) {
            bool *group = calloc(n_blk, 1);
            int limit = line_at(fn->file, exit);
            for (int i = h + 1; i < n_blk; i++) {
                int at_line = line_at(fn->file, blk[i].real);
                group[i] = !blk[i].dead && !l.in[i] && blk[i].lo != exit && at_line > line && at_line < limit;
            }
            for (bool again = true; again;) {
                again = false;
                for (int i = h + 1; i < n_blk; i++) {
                    bool ok = group[i] && blk[i].preds;
                    for (int q = 0; q < n_blk && ok; q++) {
                        if (!blk[q].dead && leads_to(&blk[q], blk[i].lo)) {
                            ok = l.in[q] ? line_at(fn->file, blk[q].real) != line : l.also[q] || group[q];
                        }
                    }
                    if (group[i] && !ok) {
                        group[i] = false;
                        again = true;
                    }
                }
            }
            for (int i = 0; i < n_blk; i++) {
                l.also[i] |= group[i];
            }
            free(group);
        }
        GROW(loop, n, cap);
        loop[n++] = l;
    }
    *count = n;
    return loop;
}

static double last_key(const Loop *l, const double *key, const bool *skip)
{
    double most = 0;

    for (int i = 0; i < n_blk; i++) {
        if ((l->in[i] || l->also[i]) && !blk[i].dead && !(skip && skip[i]) && key[i] > most) {
            most = key[i];
        }
    }
    return most;
}

static void put_in_order(void)
{
    double *key = mem(sizeof(*key) * (n_blk + 1));
    int *order = mem(sizeof(int) * (n_blk + 1)), n = 0, nl;
    u32 *place_of = mem(sizeof(u32) * (n_blk + 1));
    Loop *loop = find_loops(&nl);
    Block *now;

    // the source line of every block; one without a line of its own belongs to the statement before it
    for (int i = 0; i < n_blk; i++) {
        key[i] = blk[i].note ? line_at(fn->file, blk[i].real) : i ? key[i - 1] : 0;
        // "} else if (x) {": the line was noted at the jump over it already.  It is the last one since the test that leads here
        if (!blk[i].note && i && blk[i - 1].end == E_JUMP && !blk[i].dead) {
            int from = i - 1;
            while (from >= 0 && !leads_to(&blk[from], blk[i].lo)) {
                from--;
            }
            for (int k = from + 1; from >= 0 && k < i; k++) {
                for (u32 a = blk[k].lo; a < code_end(&blk[k]) && !blk[k].dead; a += 4) {
                    double here = line_at(fn->file, a);
                    key[i] = here > key[i] ? here : key[i];
                }
            }
        }
    }
    // the ends of loops, inner loops first: a step, or the way out of an inner loop that comes last
    for (int done = 0; done < nl; done++) {
        Loop *l = NULL;
        bool *tail = mem(n_blk + 1);
        for (int i = 0; i < nl; i++) {
            if (!loop[i].done && (!l || loop[i].size < l->size)) {
                l = &loop[i];
            }
        }
        l->done = true;
        int line = line_at(fn->file, blk[l->head].real);
        for (int i = 0; i < n_blk; i++) {
            Block *b = &blk[i];
            if (b->dead || !l->in[i] || b->end != E_JUMP || b->t != blk[l->head].lo || i == l->head) {
                continue;
            }
            int q = i;
            while (q - 1 > l->head && !blk[q].note && !blk[q - 1].dead && blk[q - 1].end == E_FALL && l->in[q - 1]) {
                q--;
            }
            bool step = !blk[q].note || line_at(fn->file, blk[q].real) <= line;         // the way back is the end of the loop
            for (int k = q; step && k <= i; k++) {
                tail[k] = true;
            }
        }
        double last = last_key(l, key, tail);
        for (int i = 0; i < n_blk; i++) {
            if (tail[i]) {
                key[i] = last + 0.001 * (done + 1);
            }
        }
        // the exit test of this loop falls into code that has no line of its own
        for (Block *p = &blk[l->head]; p && l->in[p - blk]; p = after(p)) {
            Block *q = after(p);
            if (!q || q->note) {
                break;
            }
            if (p->end == E_TWO && !l->in[q - blk] && q->preds == 1 && (q->end == E_JUMP || q->end == E_FALL) && key[q - blk] <= key[p - blk]) {
                double end = last_key(l, key, NULL);
                int to = block_number(q->t);
                bool next = only_jump(q) && (q->t >= fn_ret || (to >= 0 && key[to] > end));
                for (int i = 0; i < n_blk && next; i++) {  // nothing lies between the loop and where it goes
                    next = blk[i].dead || i == q - blk || i == to || key[i] <= end || (to >= 0 && key[i] >= key[to]);
                }
                if (!next) {
                    key[q - blk] = end + 0.0005;
                }
                break;
            }
        }
    }
    for (int i = 0; i < n_blk; i++) {
        if (!blk[i].dead) {
            int k = n++;
            while (k > 0 && key[order[k - 1]] > key[i]) {
                order[k] = order[k - 1];
                k--;
            }
            order[k] = i;
        }
    }
    for (int i = 0; i < n; i++) {
        place_of[order[i]] = STEP * (i + 1);
    }
    u32 last = STEP * (n + 1);
    now = mem(sizeof(Block) * (n + 1));
#define MOVED(x) ((x) >= fn_ret ? last : block_number(x) >= 0 && place_of[block_number(x)] ? place_of[block_number(x)] : (problem("a jump into nowhere"), last))
    for (int i = 0; i < n; i++) {
        Block *b = &now[i];
        *b = blk[order[i]];
        b->lo = STEP * (i + 1);
        if (b->end == E_SWITCH) {
            for (int k = 0; b->sw && k < b->sw->n; k++) {
                b->sw->v[k].to = MOVED(b->sw->v[k].to);
            }
            if (b->sw) {
                b->sw->other = MOVED(b->sw->other);
            }
            continue;
        }
        b->t = MOVED(b->t);
        if (b->end == E_TWO) {
            b->f = MOVED(b->f);
            if (b->f != STEP * (u32) (i + 2)) {            // what the test fell into has moved away: a jump stood there
                b->around = true;
            }
        } else if (b->end == E_FALL && b->t != STEP * (u32) (i + 2)) {
            b->end = E_JUMP;
        }
    }
#undef MOVED
    blk = now;
    n_blk = c_blk = n;
    the_end = last;
    in_order = true;
}

typedef struct {
    u32 brk, cont;                // where break and continue go
    u32 end;                      // the position after this region
    u32 then;                     // where running off its end leads, when that is somewhere else
    u32 brk2;                     // another name for brk: the compiler follows a jump to a jump
} Region;

static St *statement(int kind, const Block *b)
{
    St *s = NEW(St);

    s->kind = kind;
    s->block = b ? (int) (b - blk) : -1;
    s->addr = b ? b->real : 0;
    s->label = b ? b->lo : 0;
    s->line = b ? line_at(fn->file, b->real) : 0;
    return s;
}

static St **add(St **tail, St *s)
{
    *tail = s;
    while (s->next) {
        s = s->next;
    }
    return &s->next;
}

static void need_label(u32 addr)
{
    for (int i = 0; i < n_labels; i++) {
        if (labels[i] == addr) {
            return;
        }
    }
    GROW(labels, n_labels, c_labels);
    labels[n_labels++] = addr;
}

static bool special(u32 to, const Region *r)
{
    return to && (to == r->brk || to == r->brk2 || to == r->cont || to == the_end);
}

static St **add_jump(St **tail, const Block *b, u32 to, const Region *r)
{
    St *s;

    if (to == the_end && !is_void(fn->ret)) {              // it takes a value along
        s = statement(S_RETURN, b);
    } else if (r->brk && (to == r->brk || to == r->brk2)) {
        s = statement(S_BREAK, b);
    } else if (to == r->cont && r->cont) {
        s = statement(S_CONTINUE, b);
    } else if (to == the_end) {
        s = statement(S_RETURN, b);
    } else {
        s = statement(S_GOTO, b);
        s->label = to;
        need_label(to);
    }
    return add(tail, s);
}

static St *parse(Block *b, Region r);

static Block *last_in(u32 lo, u32 hi)
{
    Block *best = NULL;

    for (int i = 0; i < n_blk; i++) {
        if (!blk[i].dead && blk[i].lo >= lo && blk[i].lo < hi) {
            best = &blk[i];
        }
    }
    return best;
}

static bool no_code(const Block *b)
{
    for (const Item *it = b->items; it; it = it->next) {
        if (it->c) {
            return false;
        }
        for (u32 a = it->lo; a < it->hi; a += 4) {
            if (insn(a)) {
                return false;
            }
        }
    }
    return true;
}

// A jump with a source line of its own: a break, continue, return or goto
static bool written_jump(const Block *b)
{
    return b->end == E_JUMP && b->note && no_code(b);
}

static bool falls_to(u32 to, const Block *from, const Block *upto)         // does one of these blocks lead there?
{
    for (const Block *q = from; q < upto; q++) {
        if (leads_to(q, to)) {
            return true;
        }
    }
    return false;
}

// Integer tests can be inverted, so jumping around a jump means the source had one: if (x) break;
// A float test always looks like that.
static bool jumps_away(const Block *b)
{
    const Cond *c = b->c;

    while (c && c->op != C_LEAF) {
        c = c->op == C_NOT ? c->a : c->b;
    }
    return b->around && c && OP(insn(c->branch)) != 17;
}

static Block *parse_loop(Block *b, Block *s, St ***tail, const Region *r)
{
    u32 end = start_after(s), head = b->lo;
    Region in = { end, 0, end, 0, 0 };
    St *loop = statement(S_WHILE, b);
    int line = line_at(fn->file, b->real);
    u32 closed = b->closed;
    bool closed_do = b->closed_do;

    b->closed = s->lo;
    b->closed_do = s->end == E_TWO;
    if (block_at(end) && only_jump(block_at(end))) {
        in.brk2 = block_at(end)->t;
    } else if (block_at(end) && block_at(end)->back && no_code(block_at(end))) {
        in.brk2 = block_at(end)->back;                     // the last thing in a loop: leaving it starts that one again
    } else if (end == r->end) {
        in.brk2 = r->then;
    } else if (block_at(end) && no_code(block_at(end)) && block_at(end)->end == E_FALL && start_after(block_at(end)) == r->end) {
        in.brk2 = r->then;                                 // the jump over an else part, already taken away
    }
    Block *p = s->end == E_JUMP && old_compiler && s != b && no_code(s) ? before(s) : NULL;
    if (p && p->lo >= head && p->end == E_JUMP && p->t == end && !s->preds && insn(b->real) >> 16 != 0x1000) {
        // 2.9 leaves both jumps of do { } while (0): out of it, and the way back that is never taken
        Region once = { end, no_code(p) ? p->lo : 0, s->lo, 0, in.brk2 };
        p->end = E_FALL;
        p->t = s->lo;
        s->end = E_FALL;
        s->t = end;
        loop->kind = S_DO;
        loop->body = parse(b, once);
    } else if (s->end == E_JUMP) {
        Block *body = b, *step = NULL;
        bool cond_first = b->end == E_TWO && (b->t == end || b->f == end || (in.brk2 && (b->t == in.brk2 || b->f == in.brk2))) && b != s;
        if (cond_first && !b->around && !is_float_test(b)) {
            if (b->c->op == C_LEAF) {
                cond_first = false;                        // while (1) { if (a) { ... } else break; }
            } else {
                loop->text = "not";                        // while (!(a || b))
            }
        }
        Block *out = old_compiler && b != s && b->end == E_JUMP && no_code(b) ? after(b) : NULL;
        if (out && only_jump(out) && (out->t == end || out->t == in.brk2) && b->t == start_after(out)) {
            body = after(out);                             // 2.9 leaves both jumps of while (1) at its head: into the loop, and out of it
        } else if (old_compiler && b == s && no_code(s)) {
            loop->kind = S_FOR;                            // for (;;) { } has none
        }
        s->end = E_FALL;
        s->t = end;
        s->back = head;
        // the step of a for loop carries the line of its header again
        for (Block *q = s; q && q->lo > head; q = before(q)) {
            if (q->note) {
                step = line_at(fn->file, q->real) <= line ? q : NULL;
                break;
            }
            if (before(q) && before(q)->real > q->real) {
                step = q;                                  // it was moved into an inner loop and lost its line
                break;
            }
        }
        if (cond_first) {
            loop->c = b->c;
            loop->invert = b->t == end || b->t == in.brk2;
            loop->init = statement(S_CODE, b);             // code of the condition
            body = after(b);
        }
        in.cont = head;
        in.then = head;
        u32 jump = code_end(s);
        if (!step && !cond_first && OP(insn(jump)) == 4 && note_at(fn->file, jump) >= 0 && line_at(fn->file, jump) <= line) {
            loop->kind = S_FOR;                            // for (;;): the way back has the line of the head, not of the brace
        }
        if (step) {
            loop->kind = S_FOR;
            in.cont = in.end = step->lo;
            in.then = 0;
            loop->step = parse(step, (Region) { 0, 0, end, head, 0 });
        }
        loop->body = body && body->lo < in.end ? parse(body, in) : NULL;
    } else {                                               // the condition is at the bottom
        Region at_end = { end, s->lo, s->lo, 0, in.brk2 };
        loop->kind = s == b ? S_WHILE : S_DO;              // while (x) { }
        loop->c = s->c;
        loop->invert = s->f == head;
        loop->init = statement(S_CODE, s);
        if (s != b) {
            loop->body = parse(b, at_end);
        }
    }
    b->closed = closed;
    b->closed_do = closed_do;
    *tail = add(*tail, loop);
    return block_at(end);
}

static u32 switch_end(const Block *b, const Region *r)
{
    const Switch *s = b->sw;
    u32 last = 0, best = 0;

    for (int i = 0; i < s->n; i++) {
        last = s->v[i].to > last && s->v[i].to < r->end && s->v[i].to != s->other ? s->v[i].to : last;
    }
    // a jump just before a case label is that case's break
    for (int i = 0; i < n_blk; i++) {
        Block *q = &blk[i];
        bool label = false;
        u32 to = q->t, next = start_after(q);
        if (q->dead || q->lo <= b->lo || q->lo >= r->end || q->end != E_JUMP) {
            continue;
        }
        for (int k = 0; k < s->n; k++) {
            label |= s->v[k].to == next;
        }
        label |= s->other == next;
        if (r->then && to == r->then) {
            to = r->end;
        }
        if (!label || to <= last || to > r->end || to < s->other || (to == the_end && (!is_void(fn->ret) || r->end != the_end))) {
            continue;
        }
        best = !best || to < best ? to : best;
    }
    if (best) {
        return best;
    }
    if (last && last > s->other) {                         // case 1: case 2: break; at the end leaves only the labels
        Block *q = before(block_at(last));
        if (q && q->lo > b->lo && ((q->end == E_FALL && q->t == last) || (q->end == E_TWO && (q->t == last || q->f == last)))) {
            return last;
        }
    }
    return s->other > last && s->other <= r->end ? s->other : r->end;
}

static Block *parse_switch(Block *b, St ***tail, Region r)
{
    Switch *s = b->sw;
    u32 end, at_label = 0;
    St *sw = statement(S_SWITCH, b), **cases = &sw->body;
    Region in;

    for (int i = 0; r.then && i < s->n; i++) {
        s->v[i].to = s->v[i].to == r.then ? r.end : s->v[i].to;
    }
    s->other = r.then && s->other == r.then ? r.end : s->other;
    end = switch_end(b, &r);
    in = (Region) { end, r.cont, 0, 0, end == r.end ? r.then : 0 };
    sw->sw = s;
    St *on = NULL;                                         // case 0: continue; its label leads past what follows the switch
    for (int i = 0; i < s->n; i++) {
        if (r.cont && s->v[i].to == r.cont && r.cont > end) {
            if (!on) {
                on = statement(S_CASE, NULL);
                on->labels = mem(sizeof(CaseValue) * (s->n + 1));
                add_jump(&on->body, b, r.cont, &r);
            }
            on->labels[on->nlabels++] = s->v[i];
        }
    }
    if (on) {
        cases = add(cases, on);
    }
    for (;;) {                                             // the labels in the order of their code
        u32 to = 0xFFFFFFFF;
        St *c;
        for (int i = 0; i < s->n; i++) {
            if (s->v[i].to > at_label && s->v[i].to < to && !(on && s->v[i].to == r.cont)) {
                to = s->v[i].to;
            }
        }
        if (s->other != end && s->other > at_label && s->other < to) {
            to = s->other;
        }
        if (to == 0xFFFFFFFF) {
            break;
        }
        in.end = end;
        for (int i = 0; i < s->n; i++) {
            if (s->v[i].to > to && s->v[i].to < in.end) {
                in.end = s->v[i].to;
            }
        }
        if (s->other > to && s->other < in.end) {
            in.end = s->other;
        }
        c = statement(S_CASE, block_at(to));
        c->is_default = to == s->other;
        c->labels = mem(sizeof(CaseValue) * (s->n + 1));
        for (int i = 0; i < s->n; i++) {
            if (s->v[i].to == to) {
                c->labels[c->nlabels++] = s->v[i];
            }
        }
        if (to < end) {
            Block *q = block_at(to);
            if (!q) {
                problem("a case label inside a statement");
            } else if (q->lo <= b->lo) {                   // reading on from there would come back to this switch
                problem("a case that jumps back in front of its switch");
            } else {
                c->body = parse(q, in);
            }
        }
        cases = add(cases, c);
        at_label = to;
    }
    *tail = add(*tail, sw);
    return end >= r.end ? NULL : block_at(end);
}

static St *parse(Block *b, Region r)
{
    St *first = NULL, **tail = &first;
    Block *l = b ? last_in(b->lo, r.end) : NULL;
    Block *end_jump = NULL;
    u32 end_to = 0;

    // a jump at the very end: everything before it runs up to that point
    if (l && l->end == E_JUMP && (l->t < b->lo || l->t > r.end) && !r.then && !(l->t == the_end && !is_void(fn->ret)) && !falls_to(r.end, b, l)) {
        end_jump = l;
        end_to = l->t;
        l->end = E_FALL;
        l->t = r.end;
        r.then = end_to;
    }
    while (b && b->lo < r.end) {
        Block *s = NULL, *n;
        u32 next;

        for (int i = b - blk; i < n_blk && !source_label(b); i++) {            // the last jump back here closes a loop
            Block *q = &blk[i];
            if (q->dead || q->lo >= r.end) {
                continue;
            }
            // inside its loop already: other jumps back are continues, unless an inner do-while starts at the same place
            if (b->closed && (q->lo >= b->closed || q->end != E_TWO || (q->around && !b->closed_do) || is_float_test(q))) {
                continue;
            }
            if ((q->end == E_JUMP && q->t == b->lo) || (q->end == E_TWO && (q->t == b->lo || q->f == b->lo))) {
                s = q;
            }
        }
        if (!b->closed) {
            tail = add(tail, statement(S_NOTE, b));        // a place for a label
        }
        if (s) {
            b = parse_loop(b, s, &tail, &r);
            continue;
        }
        next = start_after(b);
        n = after(b);
        switch (b->end) {
        case E_FALL:
            tail = add(tail, statement(S_CODE, b));
            if (b->t == the_end && !is_void(fn->ret)) {    // the last return
                tail = add_jump(tail, b, the_end, &(Region) { 0, 0, 0, 0, 0 });
            }
            b = n;
            continue;
        case E_JUMP:
            tail = add(tail, statement(S_CODE, b));
            if (r.then && b->t == r.then && next == r.end && !written_jump(b)) {
                b = n;
                continue;
            }
            if (b->t != next || (b->t == the_end && !is_void(fn->ret))) {
                tail = add_jump(tail, b, b->t, &r);
            } else if (b->hop && special(b->t, &r)) {      // return; or break; as the last thing
                tail = add_jump(tail, b, b->t, &r);
            }
            b = n;
            continue;
        case E_SWITCH:
            tail = add(tail, statement(S_CODE, b));
            if (!b->sw) {
                problem("a jump through a register");
                b = n;
                continue;
            }
            b = parse_switch(b, &tail, r);
            continue;
        }
        // an if
        St *i = statement(S_IF, b);
        u32 far;
        tail = add(tail, statement(S_CODE, b));
        i->c = b->c;
        if (b->t != next && b->f != next) {
            Block *again = block_at(b->f);
            if (again && b->f <= b->lo && source_label(again)) {       // if (x) { goto label; } break;
                i->invert = true;
                add_jump(&i->body, b, b->f, &r);
                tail = add(tail, i);
                tail = add_jump(tail, b, b->t, &r);
                b = n;
                continue;
            }
            add_jump(&i->body, b, b->t, &r);
            tail = add(tail, i);
            tail = add_jump(tail, b, b->f, &r);
            b = n;
            continue;
        }
        i->invert = b->f == next;                          // the code that follows runs when the condition is false
        far = b->t == next ? b->f : b->t;
        if (special(far, &r) && jumps_away(b) && ((ends_in_or(b->c, false) && ends_in_or(b->c, true)) || (is_mixed(b->c) && ends_in_or(b->c, i->invert))) && n && n->lo < r.end) {
            i->body = parse(n, r);                         // if (a && (b || c)) { ... }: the opposite jumps out directly
            if (far != r.end && far != r.then) {
                add_jump(&i->other, b, far, &r);
            }
            tail = add(tail, i);
            b = NULL;
            continue;
        }
        if (special(far, &r) && jumps_away(b)) {           // if (x) break;
            i->text = ends_in_or(b->c, !i->invert) ? "not" : NULL;
            i->invert = !i->invert;
            add_jump(&i->body, b, far, &r);
            tail = add(tail, i);
            b = n;
            continue;
        }
        if (special(far, &r) && !b->around && !is_float_test(b) && ends_in_or(b->c, i->invert) && ends_in_or(b->c, !i->invert)) {
            i->invert = !i->invert;                        // if (a && (b || c)) { ... } would end in a jump around a jump
            add_jump(&i->body, b, far, &r);
            tail = add(tail, i);
            b = n;
            continue;
        }
        if (special(far, &r) && far != r.end && far != r.then && !is_float_test(b)) {
            if (ends_in_or(b->c, !i->invert)) {            // if (a || b) break;
                i->invert = !i->invert;
                add_jump(&i->body, b, far, &r);
                tail = add(tail, i);
                b = n;
                continue;
            }
            if (n && n->lo < r.end) {                      // if (a) { ... } else break;
                i->text = b->c->op == C_LEAF ? NULL : "opposite";
                i->body = parse(n, r);
                add_jump(&i->other, b, far, &r);
                tail = add(tail, i);
                b = NULL;
                continue;
            }
        }
        if (r.then && far == r.then) {
            far = r.end;
        }
        if (far > b->lo && far <= r.end) {
            Block *e = last_in(next, far);
            Region in = { r.brk, r.cont, far, 0, r.brk2 };
            if (e && n && e->hop && e->end == E_JUMP && e->t == far && !written_jump(e) && !falls_to(far, n, e)) {
                i->empty_else = true;
                e->end = E_FALL;
                e->hop = false;
            }
            u32 join = e && e->end == E_JUMP && !(written_jump(e) && special(e->t, &r)) ? e->t : 0;
            if (jumps_away(b)) {                           // a switch with one case, or an if with only an else part
                i->text = b->c->op == C_LEAF ? "case" : "empty";
            }
            if (r.then && join == r.then) {
                join = r.end;
            }
            // The old compiler keeps the jump over an else part behind a return or a break, where nothing can reach it
            if (e && n && e != n && e->end == E_JUMP && !e->preds && no_code(e) && (e->t == r.end || (r.then && e->t == r.then) || (e->t > far && e->t < r.end)) && far < r.end) {
                u32 to = e->t > far && e->t < r.end ? e->t : r.end;
                e->dead = true;
                i->body = parse(n, (Region) { r.brk, r.cont, e->lo, 0, r.brk2 });
                i->other = parse(block_at(far), (Region) { r.brk, r.cont, to, to == r.end ? r.then : 0, r.brk2 });
                tail = add(tail, i);
                b = to >= r.end ? NULL : block_at(to);
                continue;
            }
            if (e && n && falls_to(far, n, e + 1)) {       // a test inside leads there as well, so it is no else part
                join = 0;
                e = NULL;
            }
            // the jump over the else part is gone when the first part ends with a return or a break: look where its ifs lead
            if (!(join > far && join <= r.end && !(join == the_end && !is_void(fn->ret))) && e && e->end == E_JUMP) {
                u32 to = 0;
                for (int k = 0; k < n_blk; k++) {
                    Block *q = &blk[k];
                    for (int side = 0; side < 2 && !q->dead && q->lo >= next && q->lo < far && q->end != E_SWITCH && !(written_jump(q) && special(q->t, &r)); side++) {
                        u32 x = side ? q->f : q->t;
                        if (side && q->end != E_TWO) {
                            continue;
                        }
                        x = r.then && x == r.then ? r.end : x;
                        if (x > far && x <= r.end && (x == r.end ? !(x == the_end && !is_void(fn->ret)) : x != the_end && !special(x, &r))) {
                            to = x > to ? x : to;
                        }
                    }
                }
                if (to) {
                    in.then = 0;
                    in.end = far;
                    i->body = n && n->lo < far ? parse(n, (Region) { r.brk, r.cont, far, to == r.end && r.then ? r.then : to, r.brk2 }) : NULL;
                    i->other = parse(block_at(far), (Region) { r.brk, r.cont, to, to == r.end ? r.then : 0, r.brk2 });
                    tail = add(tail, i);
                    b = to >= r.end ? NULL : block_at(to);
                    continue;
                }
            }
            if (join > far && join <= r.end && !(join == the_end && !is_void(fn->ret))) {
                in.then = e->t;                            // the jump over the else part
                if (n == e && no_code(e) && !i->text) {
                    i->text = "empty";
                }
                e->end = E_FALL;
                e->t = far;
                i->body = n && n->lo < far ? parse(n, in) : NULL;
                i->other = parse(block_at(far), (Region) { r.brk, r.cont, join, join == r.end ? r.then : 0, r.brk2 });
                tail = add(tail, i);
                b = join >= r.end ? NULL : block_at(join);
                continue;
            }
            if (far == r.end) {
                in.then = r.then;
            }
            i->body = n && n->lo < far ? parse(n, in) : NULL;
            tail = add(tail, i);
            b = far >= r.end ? NULL : block_at(far);
            continue;
        }
        i->invert = !i->invert;
        add_jump(&i->body, b, far, &r);
        tail = add(tail, i);
        b = n;
    }
    if (end_jump) {
        St *j = NULL;
        add_jump(&j, end_jump, end_to, &r);
        tail = add(tail, j);
    }
    return first;
}

static void show_blocks(const char *when)                  // for finding out what went wrong: DRAFT_BLOCKS=1 draft NAME
{
    static const char *const end[] = { "falls to", "jumps to", "tests", "switches" };

    if (!getenv("DRAFT_BLOCKS")) {
        return;
    }
    fprintf(stderr, "%s\n", when);
    for (int i = 1; i < fn->nb && !in_order; i++) {
        fprintf(stderr, "block %d in %d, %06X-%06X:", i, fn->b[i].parent, fn->b[i].lo, fn->b[i].hi);
        for (int k = 0; k < fn->nl; k++) {
            fprintf(stderr, fn->l[k].block == i ? " %s" : "", fn->l[k].name);
        }
        fprintf(stderr, "\n");
    }
    for (int i = 0; i < n_blk; i++) {
        const Block *b = &blk[i];
        if (!b->dead) {
            fprintf(stderr, "%6X at %06X line %4d%c %d in, %s %X %X%s\n", b->lo, b->real, line_at(fn->file, b->real), b->note ? '*' : ' ', b->preds, end[b->end], b->t, b->end == E_TWO ? b->f : 0, b->around ? " around" : "");
        }
    }
}

static St *build_flow(u32 body)
{
    in_order = false;
    the_end = fn_ret;
    find_blocks(body, fn_ret);
    count_preds();
    find_switches();
    count_preds();
    show_blocks("in the order of the code");
    put_in_order();
    count_preds();
    for (bool again = true; again;) {
        int from = 0;
        again = false;
        while (reduce_once(&from)) {
            again = true;
        }
    }
    show_blocks("in the order of the source");
    return parse(&blk[0], (Region) { 0, 0, the_end, 0, 0 });
}

#endif
