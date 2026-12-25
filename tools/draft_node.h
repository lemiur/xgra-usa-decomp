// draft_node.h -- values as the instructions compute them, with this compiler's idioms folded back

#ifndef DRAFT_NODE_H
#define DRAFT_NODE_H

#include "draft_proto.h"

enum {
    N_CONST, N_ADDR, N_FRAME, N_FCONST, N_PARAM, N_LOAD, N_CALL,
    N_NEG, N_COM, N_LNOT, N_EXT, N_I2F, N_F2I, N_U2F, N_F2U, N_FNEG, N_FABS, N_FSQRT, N_ABS, N_F2D, N_D2F, N_I2D, N_D2I,
    N_ADD, N_SUB, N_MUL, N_DIV, N_MOD, N_DIVU, N_MODU, N_AND, N_OR, N_XOR, N_SHL, N_SHR, N_SAR,
    N_EQ, N_NE, N_LT, N_LTU, N_LE, N_LEU, N_GT, N_GTU, N_GE, N_GEU,
    N_FADD, N_FSUB, N_FMUL, N_FDIV, N_FEQ, N_FLT, N_FLE, N_FGT, N_FGE, N_DCMP,
    N_LAND, N_LOR, N_COND, N_PTRDIFF,
    N_POST, N_PRE, N_ASSIGN, N_COMMA, N_INIT, N_UNKNOWN
};

typedef struct Node Node;

struct Node {
    u8 op;
    u8 size;                      // N_LOAD: bytes read; N_EXT: bytes kept
    bool wide;                    // a 64-bit operation, or a double
    bool uns;                     // N_LOAD, N_EXT: zero-extends
    bool flt;                     // N_LOAD: into a floating-point register; N_CALL: returns in one
    bool via;                     // N_ADD: a member of the object whose address was computed first: (&p->pos)->x
    bool small;                   // N_ADD: one instruction added a constant to a register
    u8 turned;                    // a compare put together from two: 1: its second side was read first, 2: its first
    u8 first;                     // a compare of two values just loaded from the stack: 1: the second side came first, 2: the first
    int kept;                     // the temporary it was stored in, + 1
    bool turn;                    // x * (y + z) with the simple side first in the source
    u8 mult;                      // N_SHL of 2.9, which copies the value first for x * 2: 1: that, 2: x << 1
    bool made;                    // built by folding, so its operands have no order of their own
    i64 k;                        // N_CONST, N_ADDR, N_FRAME (offset), N_PARAM (register), N_POST/N_PRE (step)
    Node *a, *b, *c;
    Node **arg;                   // N_CALL; N_INIT: the values of a braced initialiser
    int *at;                      // N_INIT: where each value goes
    int nargs;
    Func *f;                      // N_CALL
    Node *base;                   // N_LOAD: the register it was addressed through, and the offset from it
    int off;
    Node *left, *right;           // N_ADD: the two registers added, before constants moved outwards
    int seq;                      // when it was computed
    int refs;
    u32 pc;
    int mark;
    Type *type;                   // of the expression it prints as, once known
};

static int node_seq;
static u32 node_pc;
static Node **all_nodes;          // of the function being worked on
static int n_all, c_all;

static Node *node(int op, Node *a, Node *b)
{
    Node *n = NEW(Node);

    n->op = op;
    n->a = a;
    n->b = b;
    n->seq = ++node_seq;
    n->pc = node_pc;
    GROW(all_nodes, n_all, c_all);
    all_nodes[n_all++] = n;
    return n;
}

static Node *konst(i64 k)
{
    Node *n = node(N_CONST, NULL, NULL);

    n->k = k;
    return n;
}

static bool is_k(const Node *n, i64 k)
{
    return n && n->op == N_CONST && n->k == k;
}

static bool is_const(const Node *n)
{
    return n && n->op == N_CONST;
}

// The same value, loads of the same place counting as equal
static bool same(const Node *a, const Node *b)
{
    if (a == b) {
        return true;
    }
    if (!a || !b || a->op != b->op || a->k != b->k || a->size != b->size || a->wide != b->wide || a->op == N_CALL || a->op == N_POST || a->op == N_PRE || a->op == N_ASSIGN) {
        return false;
    }
    if (a->op == N_LOAD) {
        return same(a->a, b->a);
    }
    return same(a->a, b->a) && same(a->b, b->b) && same(a->c, b->c);
}

// The earliest moment any part of it was computed.  Calls don't count: the compiler makes them before everything else.
static int first_seq(const Node *n)
{
    int s, best = 1 << 30;
    const Node *kid[3] = { n->a, n->b, n->c };

    if (n->op == N_CONST || n->op == N_ADDR || n->op == N_FRAME || n->op == N_FCONST || n->op == N_CALL) {
        return best;
    }
    for (int i = 0; i < 3; i++) {
        if (kid[i]) {
            s = first_seq(kid[i]);
            best = s < best ? s : best;
        }
    }
    return best == 1 << 30 ? n->seq : best;
}

// Was b written before a?  A value in memory is only fetched when both sides are ready, but its address is worked out in
// its turn.  So a load that waited while the other side was computed was written first.
static bool is_call(const Node *n)
{
    return n->op == N_CALL || (n->a && !n->b && n->op != N_LOAD && is_call(n->a));
}

static bool swapped(const Node *a, const Node *b)
{
    return !is_call(a) && b->op == N_LOAD && a->op != N_LOAD && first_seq(b) < first_seq(a);
}

// n as atom * coefficient, where the shifts and adds are this compiler's multiplication by a constant
static Node *factor(Node *n, i64 *coef)
{
    i64 x, y;
    Node *a, *b;

    if (n->op == N_SHL && is_const(n->b)) {
        a = factor(n->a, &x);
        *coef = x << n->b->k;
        return a;
    }
    if (n->op == N_MUL && is_const(n->b)) {
        a = factor(n->a, &x);
        *coef = x * n->b->k;
        return a;
    }
    if (n->op == N_NEG) {
        a = factor(n->a, &x);
        *coef = -x;
        return a;
    }
    if (n->op == N_ADD || n->op == N_SUB) {
        a = factor(n->a, &x);
        b = factor(n->b, &y);
        if (a == b && a->op != N_CONST) {
            *coef = n->op == N_ADD ? x + y : x - y;
            return a;
        }
    }
    if (n->op == N_COND) {                               // t[x ? i : 4]: the compiler multiplies both arms
        a = factor(n->b, &x);
        b = factor(n->c, &y);
        i64 k = is_const(a) ? y : x;
        if ((is_const(a) || is_const(b) || x == y) && k != 1 && k && (!is_const(a) || a->k * x % k == 0) && (!is_const(b) || b->k * y % k == 0) && !(is_const(a) && is_const(b))) {
            Node *w = node(N_COND, n->a, is_const(a) ? konst(a->k * x / k) : a);
            w->c = is_const(b) ? konst(b->k * y / k) : b;
            w->size = n->size;
            *coef = k;
            return w;
        }
    }
    *coef = 1;
    return n;
}

static Node *times(Node *a, i64 k, bool wide)
{
    Node *n = node(N_MUL, a, konst(k));

    n->made = true;
    n->wide = wide;
    return n;
}

static int log2_of(i64 k)
{
    for (int i = 0; i < 63; i++) {
        if (k == (i64) 1 << i) {
            return i;
        }
    }
    return -1;
}

static Node *make(int op, Node *a, Node *b, bool wide);

static Node *fold(int op, Node *a, Node *b, bool wide)
{
    i64 x, y;
    int s;

    if (is_const(a) && is_const(b)) {
        i64 p = a->k, q = b->k, r = 0;
        bool ok = true;
        switch (op) {
        case N_ADD: r = p + q; break;
        case N_SUB: r = p - q; break;
        case N_OR: r = p | q; break;
        case N_SHL: r = p << (q & 63); break;
        default: ok = false;
        }
        if (ok) {
            return konst(wide ? r : (int32_t) r);
        }
    }
    if (op == N_ADD && is_k(b, 0)) {
        return a;
    }
    if (op == N_ADD || op == N_SUB) {
        if (a->op == N_ADDR && is_const(b)) {
            Node *n = node(N_ADDR, NULL, NULL);
            n->k = op == N_ADD ? a->k + b->k : a->k - b->k;
            return n;
        }
        if (a->op == N_FRAME && is_const(b)) {
            Node *n = node(N_FRAME, NULL, NULL);
            n->k = op == N_ADD ? a->k + b->k : a->k - b->k;
            return n;
        }
        // x*3 as (x << 1) + x
        Node *fa = factor(a, &x), *fb = factor(b, &y);
        if (fa == fb && fa->op != N_CONST && fa->op != N_ADDR && fa->op != N_FRAME) {
            return times(fa, op == N_ADD ? x + y : x - y, wide);
        }
    }
    if (op == N_SHL && is_const(b) && a->op == N_MUL && a->made) {
        return times(a->a, a->b->k << b->k, wide);
    }
    // a signed division by two rounds towards zero: (x + (x < 0)) >> 1
    if (op == N_SAR && is_k(b, 1) && a->op == N_ADD && a->b->op == N_SHR && is_k(a->b->b, wide ? 63 : 31)) {
        Node *t = a->b->a;
        if (t->op == N_SAR && t->a == a->a) {
            t = t->a;
        }
        if (t == a->a) {
            Node *n = node(N_DIV, a->a, konst(2));
            n->wide = wide;
            return n;
        }
    }
    // and by a larger power of two: (x < 0 ? x + 2^k - 1 : x) >> k
    if (op == N_SAR && is_const(b) && a->op == N_COND) {
        Node *neg = a->b, *pos = a->c, *c = a->a;
        if (c->op == N_GE) {
            Node *t = neg;
            neg = pos;
            pos = t;
        }
        if ((c->op == N_GE || c->op == N_LT) && is_k(c->b, 0) && same(c->a, pos) && neg->op == N_ADD && same(neg->a, pos) && is_k(neg->b, ((i64) 1 << b->k) - 1)) {
            Node *n = node(N_DIV, pos, konst((i64) 1 << b->k));
            n->wide = wide;
            return n;
        }
    }
    // the same when the value was already in a temporary: x + (x < 0 ? 2^k - 1 : 0)
    if (op == N_SAR && is_const(b) && a->op == N_ADD && a->b->op == N_COND) {
        Node *c = a->b->a, *neg = a->b->b, *pos = a->b->c;
        if (c->op == N_GE) {
            Node *t = neg;
            neg = pos;
            pos = t;
        }
        if ((c->op == N_GE || c->op == N_LT) && is_k(c->b, 0) && same(c->a, a->a) && is_k(pos, 0) && is_k(neg, ((i64) 1 << b->k) - 1)) {
            Node *n = node(N_DIV, a->a, konst((i64) 1 << b->k));
            n->wide = wide;
            return n;
        }
    }
    if (op == N_SUB && b->op == N_SHL && is_const(b->b) && b->a->op == N_DIV && same(b->a->a, a) && is_k(b->a->b, (i64) 1 << b->b->k)) {
        Node *n = node(N_MOD, a, konst((i64) 1 << b->b->k));
        n->wide = wide;
        return n;
    }
    // !x and x != 0
    if (op == N_LTU && is_k(b, 1)) {
        if (a->op == N_XOR && !is_k(a->b, 0)) {
            return node(N_EQ, a->a, a->b);
        }
        if (a->op == N_XOR) {
            a = a->a;
        }
        return node(N_EQ, a, konst(0));
    }
    if (op == N_LTU && is_k(a, 0)) {
        if (b->op == N_XOR) {
            return node(N_NE, b->a, b->b);
        }
        return node(N_NE, b, konst(0));
    }
    if (op == N_XOR && is_k(b, 1) && (a->op == N_LT || a->op == N_LTU)) {
        return node(a->op == N_LT ? N_GE : N_GEU, a->a, a->b);
    }
    if (op == N_ADD && b->op == N_CONST && a->op == N_ADD && is_const(a->b)) {
        // p[i + 1].x: keep both steps, the address resolver adds them up
    }
    if (op == N_SUB && is_k(a, 0)) {
        return node(N_NEG, b, NULL);
    }
    // the exact division in a pointer difference is a multiplication by the inverse
    if (op == N_MUL && is_const(a) && !is_const(b)) {
        Node *t = a;
        a = b;
        b = t;
    }
    if (op == N_MUL && is_const(b)) {
        Node *d = a;
        s = 0;
        if (d->op == N_SAR && is_const(d->b)) {
            s = d->b->k;
            d = d->a;
        }
        if (d->op == N_SUB && !wide) {
            u32 inv = b->k, n = inv;
            for (int i = 0; i < 5; i++) {
                n *= 2 - inv * n;
            }
            if (n < 0x10000 && (b->k > 0x10000 || b->k < -0x10000)) {
                Node *r = node(N_PTRDIFF, d->a, d->b);
                r->k = (i64) n << s;
                return r;
            }
        }
    }
    // (x << 24) >> 24
    if ((op == N_SAR || op == N_SHR) && is_const(b) && a->op == N_SHL && is_const(a->b) && a->b->k == b->k && a->wide == wide) {
        int bits = (wide ? 64 : 32) - b->k;
        if (bits == 8 || bits == 16 || (wide && bits == 32)) {
            Node *n = node(N_EXT, a->a, NULL);
            n->size = bits / 8;
            n->uns = op == N_SHR;
            n->wide = wide;
            return n;
        }
    }
    return NULL;
}

static Node *make(int op, Node *a, Node *b, bool wide)
{
    Node *n;

    if (!a || !b) {
        return node(N_UNKNOWN, NULL, NULL);
    }
    n = fold(op, a, b, wide);
    if (n == a) {                                          // + 0: still the value it was, computed when it was
        return n;
    }
    if (n) {
        n->seq = ++node_seq;
        return n;
    }
    n = node(op, a, b);
    n->wide = wide;
    return n;
}

static Node *unary(int op, Node *a)
{
    return a ? node(op, a, NULL) : node(N_UNKNOWN, NULL, NULL);
}

static bool alike(const Node *a, const Node *b)            // one value used twice, or a constant repeated
{
    if (a->op == N_LOAD && b->op == N_LOAD && a->a->op == N_FRAME) {       // a plain variable is read again instead of being kept
        return same(a, b);
    }
    return a == b || ((a->op == N_CONST || a->op == N_FCONST || a->op == N_ADDR) && same(a, b));
}

static void absorb(Node *n)                                // a repetition that the source has only once
{
    if (!n || n->mark == 1) {
        return;
    }
    n->mark = 1;
    absorb(n->a);
    absorb(n->b);
    absorb(n->c);
}

// x * (c ? 1 : 2) and x += c ? 1 : 2 are compiled as c ? x * 1 : x * 2, with x read once before the test
// Two forms of one compare: which side was read first, where both are plain variables?
static int read_order(const Node *a, const Node *b)
{
    int turned = 0;

    if (!(a->op >= N_EQ && a->op <= N_GEU) && !(a->op >= N_FEQ && a->op <= N_FGE)) {
        return 0;
    }
    for (int k = 0; k < 2 && !turned; k++) {
        const Node *w = k ? b : a;
        if (w->first) {
            turned = w->first;
        } else if (w->a->op == N_LOAD && w->b->op == N_LOAD) {
            turned = w->b->seq < w->a->seq ? 1 : 2;
        }
    }
    return turned;
}

static Node *choose(Node *c, Node *a, Node *b)
{
    // 2.9: x * (c ? -1 : 1) becomes c ? -x : x, where -x is still a multiplication: it copies x first
    if (a->op == N_MUL && a->mult == 1 && is_k(a->b, -1) && same(a->a, b)) {
        return node(N_MUL, b, choose(c, a->b, konst(1)));
    }
    if (b->op == N_MUL && b->mult == 1 && is_k(b->b, -1) && same(b->a, a)) {
        return node(N_MUL, a, choose(c, konst(1), b->b));
    }
    Node *n, *in;

    if (a->op == b->op && a->a && a->b && b->a && b->b && a->wide == b->wide && a->op != N_LAND && a->op != N_LOR && a->op != N_COND) {
        if (alike(a->a, b->a) && !alike(a->b, b->b)) {
            in = choose(c, a->b, b->b);
            absorb(b->a);
            n = node(a->op, a->a, in);
            n->wide = a->wide;
            n->turned = read_order(a, b);
            return n;
        }
        if (alike(a->b, b->b) && !alike(a->a, b->a)) {
            in = choose(c, a->a, b->a);
            absorb(b->b);
            n = node(a->op, in, a->b);
            n->wide = a->wide;
            n->turned = read_order(a, b);
            return n;
        }
    }
    if (a->op == b->op && a->a && b->a && !a->b && (a->op == N_I2F || a->op == N_F2I || a->op == N_F2D || a->op == N_D2F || a->op == N_I2D || a->op == N_FNEG || a->op == N_FABS) && a->a != b->a) {
        n = node(a->op, choose(c, a->a, b->a), NULL);
        n->wide = a->wide;
        return n;
    }
    // (float) u, of an unsigned int: from 2^31 on it is halved before and doubled afterwards
    for (int k = 0; k < 2; k++) {
        Node *all = k ? b : a, *twice = k ? a : b, *one = twice->a;
        bool doubled = twice->op == N_FADD ? one == twice->b || same(one, twice->b) : twice->op == N_FMUL && twice->b->op == N_FCONST && twice->b->k == 0x40000000;
        if (all->op == N_I2F && doubled && one->op == N_I2F && one->a->op == N_OR) {
            Node *odd = one->a->a, *half = one->a->b;
            if (odd->op != N_AND) {
                odd = one->a->b;
                half = one->a->a;
            }
            if (odd->op == N_AND && is_const(odd->b) && odd->b->k == 1 && half->op == N_SHR && is_const(half->b) && half->b->k == 1 && same(odd->a, all->a) && same(half->a, all->a)) {
                absorb(twice);
                absorb(c);                                 // the test of its sign
                return node(N_U2F, all->a, NULL);
            }
        }
    }
    // (unsigned int) f: a float from 2^31 on is converted in two steps
    if (a->op == N_F2I && b->op == N_OR) {
        Node *k = is_const(b->a) ? b->b : b->a;
        if (k->op == N_F2I && k->a->op == N_FSUB && k->a->b->op == N_FCONST && k->a->b->k == 0x4F000000 && same(k->a->a, a->a)) {
            return node(N_F2U, a->a, NULL);
        }
    }
    // x * (c ? -1 : 1): the arm with 1 is just x
    for (int k = 0; k < 2; k++) {
        Node *m = k ? b : a, *x = k ? a : b;
        if ((m->op == N_ADD || m->op == N_SUB) && m->a == x && (is_const(m->b) || m->b->op == N_COND)) {
            absorb(x);
            in = node(N_COND, c, k ? konst(0) : m->b);     // x + (c ? 1 : 0)
            in->c = k ? m->b : konst(0);
            return node(m->op, x, in);
        }
        if ((m->op == N_FMUL || m->op == N_MUL) && m->a == x && (m->b->op == N_CONST || m->b->op == N_FCONST || m->b->op == N_COND)) {
            Node *one = node(m->op == N_FMUL ? N_FCONST : N_CONST, NULL, NULL);
            one->k = m->op == N_MUL ? 1 : m->wide ? 0x3FF0000000000000 : 0x3F800000;
            one->wide = m->wide;
            in = node(N_COND, c, k ? one : m->b);
            in->c = k ? m->b : one;
            n = node(m->op, x, in);
            n->wide = m->wide;
            return n;
        }
    }
    // the same for a compare, where the shared side is read again on each side
    if (a->op == b->op && ((a->op >= N_EQ && a->op <= N_GEU) || (a->op >= N_FEQ && a->op <= N_FGE)) && a->wide == b->wide) {
        if (same(a->b, b->b) || same(a->a, b->a)) {
            a->mark = b->mark = 1;                         // both become part of the new one
        }
        int turned = read_order(a, b);
        if (same(a->b, b->b)) {
            absorb(b->b);
            n = node(a->op, choose(c, a->a, b->a), a->b);
            n->wide = a->wide;
            n->turned = turned;
            return n;
        }
        if (same(a->a, b->a)) {
            absorb(b->a);
            n = node(a->op, a->a, choose(c, a->b, b->b));
            n->wide = a->wide;
            n->turned = turned;
            return n;
        }
    }
    n = node(N_COND, c, a);
    n->c = b;
    // fabs() of a double
    if (c->op == N_LNOT && c->a->op == N_FGE && c->a->wide && a->op == N_FSUB && a->wide && a->a->op == N_FCONST && !a->a->k && same(a->b, b) && same(c->a->a, b) && c->a->b->op == N_FCONST && !c->a->b->k) {
        absorb(c);
        absorb(a);
        n = node(N_FABS, b, NULL);
        n->wide = true;
    }
    return n;
}

static Node *load(Node *addr, int size, bool uns, bool flt)
{
    Node *n = unary(N_LOAD, addr);

    n->size = size;
    n->uns = uns;
    n->flt = flt;
    return n;
}

static Node *negate(Node *c)
{
    static const u8 inverse[][2] = {
        { N_EQ, N_NE }, { N_NE, N_EQ }, { N_LT, N_GE }, { N_GE, N_LT }, { N_LTU, N_GEU }, { N_GEU, N_LTU },
        { N_LE, N_GT }, { N_GT, N_LE }, { N_LEU, N_GTU }, { N_GTU, N_LEU }
    };
    Node *n;

    if (!c) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(inverse) / sizeof(inverse[0]); i++) {
        if (c->op == inverse[i][0]) {
            n = node(N_EQ, NULL, NULL);
            Node copy = *c;
            *n = copy;
            n->op = inverse[i][1];
            return n;
        }
    }
    if (c->op == N_LNOT) {
        return c->a;
    }
    return node(N_LNOT, c, NULL);
}

// The truth value a branch tests: compares of a flag with zero collapse
static Node *truth(int op, Node *a, Node *b)
{
    static const u8 dbl[][2] = { { N_LT, N_FLT }, { N_LE, N_FLE }, { N_GT, N_FGT }, { N_GE, N_FGE }, { N_EQ, N_FEQ }, { N_NE, N_FEQ } };

    if (!a || !b) {
        return node(N_UNKNOWN, NULL, NULL);
    }
    if (is_k(b, 0) && a->op == N_DCMP) {
        for (size_t i = 0; i < sizeof(dbl) / sizeof(dbl[0]); i++) {
            if (op == dbl[i][0]) {
                Node *n = node(dbl[i][1], a->a, a->b);
                n->wide = true;
                return op == N_NE ? node(N_LNOT, n, NULL) : n;
            }
        }
    }
    if (is_k(b, 0) && (op == N_NE || op == N_EQ)) {
        bool flag = (a->op >= N_EQ && a->op <= N_GEU) || (a->op >= N_FEQ && a->op <= N_FGE) || a->op == N_LAND || a->op == N_LOR || a->op == N_LNOT;
        if (flag) {
            return op == N_NE ? a : negate(a);
        }
    }
    return node(op, a, b);
}

#endif
