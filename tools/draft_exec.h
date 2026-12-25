// draft_exec.h -- runs the instructions symbolically, statement by statement

#ifndef DRAFT_EXEC_H
#define DRAFT_EXEC_H

#include "draft_flow.h"

typedef struct {
    St **s;
    int n, cap;
} List;

#define MAX_TEMP 2048
#define ASSERT_BREAK "__asm__(\"break 1\")"

static struct {
    Node *r[32], *f[32], *hi, *lo, *fcc;
    bool fresh_r[32], fresh_f[32];
    u32 set_at[32];
    struct { int off; Node *n; } temp[MAX_TEMP];
    int n_temp;
    Node *stack[32];              // arguments on their way to a call, by 8-byte slot
    Node *ret;                    // the last call that returned a structure
} m;

static List *out;
static Node *ret_struct;          // what a function that returns a structure returns
static int ret_size;
static bool in_prologue;
static bool dest_moved;           // the first two arguments were ready before either was put in its place
static bool size_moved;           // the third argument was put in another register first
static u32 pc_now;

static void push(List *l, St *s)
{
    GROW(l->s, l->n, l->cap);
    l->s[l->n++] = s;
}

static St *emit(int kind)
{
    St *s = NEW(St);

    s->kind = kind;
    s->addr = pc_now;
    s->line = line_at(fn->file, pc_now);
    push(out, s);
    return s;
}

static void mark_used(Node *n)
{
    if (!n || n->mark == 1) {
        return;
    }
    n->mark = 1;
    mark_used(n->a);
    mark_used(n->b);
    mark_used(n->c);
    for (int i = 0; i < n->nargs; i++) {
        mark_used(n->arg[i]);
    }
}

static void forget(void)
{
    memset(&m, 0, sizeof(m));
}

static Node *temp_get(int off)
{
    for (int i = 0; i < m.n_temp; i++) {
        if (m.temp[i].off == off) {
            return m.temp[i].n;
        }
    }
    return NULL;
}

static void temp_set(int off, Node *n)
{
    if (n) {
        n->kept = off + 1;
    }
    for (int i = 0; i < m.n_temp; i++) {
        if (m.temp[i].off == off) {
            m.temp[i].n = n;
            return;
        }
    }
    if (m.n_temp < MAX_TEMP) {
        m.temp[m.n_temp].off = off;
        m.temp[m.n_temp++].n = n;
    } else {
        problem("too many values on the stack");
    }
}

// 2.9 keeps the address for a returned structure in a register all through the function
static Node *result_at;
static int result_reg;

// A parameter of an inline function stays in a register of its own all through the function -> what that register has, or NULL
static Node *parameter_in(int i)
{
    for (int k = 0; k < fn->np; k++) {
        if (fn->p[k].reg == i && !in_prologue) {
            Node *n = node(N_PARAM, NULL, NULL);
            n->k = fn->p[k].arg;
            return n;
        }
    }
    return NULL;
}

static Node *reg(int i)
{
    if (i == 0) {
        return konst(0);
    }
    if (i == 30) {
        Node *n = node(N_FRAME, NULL, NULL);
        n->k = 0;
        return n;
    }
    if (i == 28) {
        Node *n = node(N_ADDR, NULL, NULL);
        n->k = gp_value;
        return n;
    }
    if (!m.r[i] && parameter_in(i)) {
        return parameter_in(i);
    }
    if (!m.r[i]) {
        return i == result_reg ? result_at : node(N_UNKNOWN, NULL, NULL);
    }
    return m.r[i];
}

static Node *freg(int i)
{
    return m.f[i] ? m.f[i] : parameter_in(32 + i) ? parameter_in(32 + i) : node(N_UNKNOWN, NULL, NULL);
}

static void set(int i, Node *n)
{
    if (i >= 16 && i < 24 && n && n->op == N_PARAM && n->k == 4 && is_struct(fn->ret)) {
        result_reg = i;
        result_at = n;
    }
    if (i) {
        m.r[i] = n;
        m.fresh_r[i] = true;
        m.set_at[i] = pc_now;
    }
}

static void setf(int i, Node *n)
{
    m.f[i] = n;
    m.fresh_f[i] = true;
}

static Node *float_bits(u32 bits)
{
    Node *n = node(N_FCONST, NULL, NULL);

    n->k = bits;
    return n;
}

static Node *double_bits(Node *n)
{
    Node *d;

    if (!is_const(n) || (n->k && n->k > -0x10000 && n->k < 0x10000)) {     // a small one is an int, passed as it is
        return n;
    }
    d = node(N_FCONST, NULL, NULL);
    d->k = n->k;
    d->wide = true;
    return d;
}

static Node *address(int base, int off)
{
    Node *b = reg(base);

    if (is_const(b) && b->size == 1 && (u32) b->k < 0x10000000) {          // lui and the low half in the load itself
        Node *n = node(N_ADDR, NULL, NULL);
        n->k = b->k + off;
        return n;
    }
    if (b->op == N_ADD && !b->made && is_const(b->b) && (b->small || ((off || b->b->k > 0x7FFF) && b->a->op == N_LOAD))) {
        Node *n = node(N_ADD, b, konst(off));              // the compiler would have added both offsets up
        n->via = true;
        return n;
    }
    return make(N_ADD, b, konst(off), false);
}

static struct { int off; Node *n; } homes[32];
static int n_homes;

static void param_home(int off, Node *n)
{
    if (n_homes < 32) {
        homes[n_homes].off = off;
        homes[n_homes++].n = n;
    }
    temp_set(off, n);
}

// What has been put together in a temporary, as the parts of an initialiser
static Node *parts(int from, int size)
{
    Node *in = node(N_INIT, NULL, NULL);
    int cap = 0;

    for (int k = from; k < from + size && !slot_owner(k, pc_now); k++) {
        Node *v = temp_get(k);
        if (v) {
            GROW(in->arg, in->nargs, cap);
            in->at = realloc(in->at, sizeof(int) * cap);
            in->at[in->nargs] = k - from;
            in->arg[in->nargs++] = v;
        }
    }
    return in->nargs ? in : NULL;
}

static void load_to(u32 w, int size, bool uns, bool flt)
{
    int base = RS(w), off = IMM(w), rt = RT(w);
    Node *a, *n;

    if (base == 30 && !slot_owner(off, pc_now)) {
        n = temp_get(off);
        for (int i = 0; i < n_homes && !n; i++) {
            n = homes[i].off == off ? homes[i].n : NULL;
        }
        if (n) {
            if (flt) {
                setf(rt, n);
            } else {
                set(rt, n);
            }
            return;
        }
    }
    a = address(base, off);
    if (a->op == N_ADDR) {
        Section *s = section_at(a->k);
        bool literal = s && (eq(s->name, ".lit4") || eq(s->name, ".lit8"));
        // a double that doesn't fit in two instructions is in .rodata, where nothing with a name is
        literal |= s && size == 8 && base != 30 && is_const(reg(base)) && eq(s->name, ".rodata") && !var_at(a->k, fn->file);
        if (literal && at(a->k)) {
            if (flt) {
                setf(rt, float_bits(rd32(at(a->k))));
            } else {
                set(rt, konst(size == 8 ? (i64) rd64(at(a->k)) : (int32_t) rd32(at(a->k))));
            }
            return;
        }
    }
    n = load(a, size, uns, flt);
    emit(S_LOADED)->e = n;
    n->base = base == 30 || base == 28 ? NULL : m.r[base];
    n->off = off;
    if (base != 30 && off == 0 && a->op == N_FRAME && !slot_owner(a->k, pc_now)) {
        n->b = parts(a->k, 4096);
    }
    if (flt) {
        setf(rt, n);
    } else {
        set(rt, n);
    }
}

static void store_from(u32 w, int size, Node *v, bool flt)
{
    int base = RS(w), off = IMM(w);
    St *s;

    if (base == 29) {
        if (in_prologue) {
            return;                                        // a saved register
        }
        if (off >= 0 && off < 32 * 8) {
            m.stack[off / 8] = v;
        }
        return;
    }
    if (base == 30) {
        Local *l = slot_owner(off, pc_now);
        if (v->op == N_PARAM && (!l || (l >= fn->p && l < fn->p + fn->np))) {
            if (!l) {                                      // the address of a result, or a parameter without a slot of its own
                param_home(off, v);
            }
            return;                                        // a parameter goes home
        }
        if (!l) {
            for (int i = 0; i < n_homes; i++) {            // a structure parameter now lives in the function's own copy
                if (homes[i].off == off && v->op == N_FRAME) {
                    return;
                }
            }
            temp_set(off, v);
            return;
        }
    }
    if (base != 28 && reg(base)->op == N_FRAME && !slot_owner(reg(base)->k + off, pc_now)) {
        temp_set(reg(base)->k + off, v);
        if (v->op == N_LOAD && v->base && v->base->op == N_PARAM) {
            mark_used(v);                                  // the function's own copy of a structure parameter
        }
        return;
    }
    s = emit(S_STORE);
    s->to = address(base, off);
    s->base = base == 30 || base == 28 ? NULL : m.r[base];
    s->off = off;
    s->e = v;
    s->size = size;
    s->flt = flt;
    mark_used(v);
    mark_used(s->to);
}

// ---------------------------------------------------------------- calls

static int count_formats(const char *s)
{
    int n = 0;

    for (; *s; s++) {
        if (*s != '%') {
            continue;
        }
        s++;
        if (*s == '%') {
            continue;
        }
        while (*s && !isalpha((u8) *s)) {
            n += *s == '*';
            s++;
        }
        n++;
        if (!*s) {
            break;
        }
    }
    return n;
}

static void call(Func *f, Node *through)
{
    static const struct { const char *name; int op; int args; bool wide; } soft[] = {
        { "fptodp", N_F2D, -1, true }, { "dptofp", N_D2F, 1, false }, { "litodp", N_I2D, 1, true }, { "dptoli", N_D2I, 1, false },
        { "dpadd", N_FADD, 2, true }, { "dpsub", N_FSUB, 2, true }, { "dpmul", N_FMUL, 2, true }, { "dpdiv", N_FDIV, 2, true },
        { "dpcmp", N_DCMP, 2, true }, { "__udivdi3", N_DIVU, 2, true }, { "__umoddi3", N_MODU, 2, true },
        { "__divdi3", N_DIV, 2, true }, { "__moddi3", N_MOD, 2, true }, { "__muldi3", N_MUL, 2, true },
        { "fptosi", N_F2I, -1, false }, { "fptoui", N_F2U, -1, false }, { "__fixunssfdi", N_F2U, -1, true },       // 2.9 has them for every float
        { "__floatdisf", N_I2F, 1, false }
    };
    Node *n;
    int nr = 4, nf = 12, stack = 0, cap = 0;
    bool in_struct = false;

    if (f && eq(f->name, "__main")) {
        return;
    }
    for (size_t i = 0; f && i < sizeof(soft) / sizeof(soft[0]); i++) {
        if (eq(f->name, soft[i].name)) {
            if (soft[i].args == -1) {
                n = unary(soft[i].op, freg(12));
                m.fresh_f[12] = false;
            } else if (soft[i].args == 1) {
                n = unary(soft[i].op, soft[i].op == N_I2D || soft[i].op == N_I2F ? reg(4) : double_bits(reg(4)));
            } else if ((soft[i].op >= N_DIV && soft[i].op <= N_MODU) || soft[i].op == N_MUL) {
                n = node(soft[i].op, reg(4), reg(5));
            } else {
                n = node(soft[i].op, double_bits(reg(4)), double_bits(reg(5)));
            }
            n->wide = soft[i].wide;
            set(2, n);
            setf(0, n);
            return;
        }
    }
    if (f && eq(f->name, "memset") && size_moved && is_k(reg(5), 0) && is_const(reg(6)) && reg(4)->op == N_FRAME) {
        St *s = emit(S_COPY);                              // T x = { 0 }; a written memset loads the size directly
        s->to = reg(4);
        s->e = node(N_INIT, NULL, NULL);
        s->size = reg(6)->k;
        size_moved = false;
        if (!slot_owner(s->to->k, pc_now)) {
            out->n--;
            for (int i = 0; i < m.n_temp; i++) {
                if (m.temp[i].off >= s->to->k && m.temp[i].off < s->to->k + s->size) {
                    m.temp[i].n = NULL;
                }
            }
            temp_set(s->to->k, s->e);
        }
        return;
    }
    if (f && eq(f->name, "memcpy") && dest_moved && is_const(reg(6))) {
        St *s = emit(S_COPY);                              // *p = q[i], for a large structure
        s->to = reg(4);
        s->e = reg(5);
        s->size = reg(6)->k;
        if (s->e->op == N_FRAME && !slot_owner(s->e->k, pc_now) && parts(s->e->k, s->size)) {
            s->e = parts(s->e->k, s->size);
        }
        mark_used(s->to);
        mark_used(s->e);
        if (s->to->op == N_PARAM && is_struct(fn->ret)) {
            out->n--;
            ret_struct = s->e;
            ret_size = s->size;
        }
        dest_moved = false;
        return;
    }
    dest_moved = false;
    size_moved = false;
    n = node(N_CALL, through, NULL);
    n->f = f;
    in_struct = f && f->ret && is_struct(f->ret) && size_of(f->ret) > 8;
    if (in_struct) {
        n->b = reg(nr++);                                  // where the result goes
    }
    for (int i = 0; f && i < f->np; i++) {
        Type *t = f->p[i].type;
        Node *v;
        if (is_float(t) && size_of(t) == 4 && f->undeclared) {
            v = nr < 12 ? double_bits(reg(nr++)) : m.stack[stack++];
        } else if (is_float(t) && size_of(t) == 4) {
            v = nf < 20 ? freg(nf++) : m.stack[stack++];
        } else {
            v = nr < 12 ? reg(nr++) : m.stack[stack++];
            if (is_struct(t) && v && v->op == N_FRAME && temp_get(v->k) && !slot_owner(v->k, pc_now)) {
                Node *made = temp_get(v->k);               // the result of another call, or a copy
                v = made->op == N_LOAD && made->base ? made->base : made;
            }
            if (is_float(t)) {
                v = v ? double_bits(v) : v;
            }
        }
        GROW(n->arg, n->nargs, cap);
        n->arg[n->nargs++] = v ? v : node(N_UNKNOWN, NULL, NULL);
    }
    if (!f || f->varargs || f->unknown_args) {             // what else is waiting in the argument registers
        int most = 20;
        bool counted = false;
        if (f && f->varargs && n->nargs) {
            Node *s = n->arg[n->nargs - 1];
            if (s->op == N_ADDR && at(s->k) && !var_at(s->k, fn->file)) {
                most = count_formats((const char *) at(s->k));
                counted = true;
                for (int i = nr + most; i < 12 && m.fresh_r[i] && m.set_at[i] > m.set_at[i - 1]; i++) {
                    most++;                                // more than the format asks for
                }
            }
        }
        while (most-- > 0) {
            Node *v = NULL;
            if (nr < 12 && (m.fresh_r[nr] || counted)) {
                v = m.r[nr];
                nr++;
            } else if (nr >= 12) {
                v = m.stack[stack++];
            }
            if (!v) {
                break;
            }
            GROW(n->arg, n->nargs, cap);
            n->arg[n->nargs++] = v;
        }
        while (!f && nf < 20 && m.fresh_f[nf] && m.f[nf]) {
            GROW(n->arg, n->nargs, cap);
            n->arg[n->nargs++] = m.f[nf++];
        }
    }
    mark_used(n);
    n->mark = 0;
    if (in_struct && n->b->op == N_PARAM && is_struct(fn->ret)) {
        ret_struct = n;
        ret_size = size_of(fn->ret);
    } else if (in_struct && !(n->b->op == N_FRAME && !slot_owner(n->b->k, pc_now))) {
        St *s = emit(S_COPY);
        s->to = n->b;
        s->e = n;
        s->size = size_of(f->ret);
    } else {
        emit(S_CALL)->e = n;
        if (in_struct) {
            temp_set(n->b->k, n);
        }
    }
    memset(m.fresh_r, 0, sizeof(m.fresh_r));
    memset(m.fresh_f, 0, sizeof(m.fresh_f));
    memset(m.stack, 0, sizeof(m.stack));
    m.ret = in_struct ? n : NULL;
    for (int i = 1; i < 16; i++) {
        m.r[i] = NULL;
    }
    for (int i = 0; i < 20; i++) {
        m.f[i] = NULL;
    }
    m.r[2] = n;
    m.f[0] = n;
}

// ---------------------------------------------------------------- one instruction

static void asm_insn(const char *text)
{
    emit(S_EXPR)->text = fmt("/* ?? %s */", text);
    problem("an instruction the compiler doesn't produce from C");
}

// Which of two registers was loaded from the stack first?  0: at least one holds something else
static int first_loaded(int a, int b)
{
    u32 at_a = 0, at_b = 0;

    for (u32 pc = pc_now - 4; pc > pc_now - 24 && pc > fn->addr && !(at_a && at_b); pc -= 4) {
        u32 w = insn(pc);
        int to = OP(w) == 49 ? (int) RT(w) : OP(w) == 17 && RS(w) == 4 ? (int) RD(w) : OP(w) == 17 && RS(w) >= 16 ? (int) SA(w) : -1;
        if ((to == a && !at_a) || (to == b && !at_b)) {
            if (OP(w) != 49 || RS(w) != 30) {
                return 0;
            }
            at_a = to == a ? pc : at_a;
            at_b = to == b ? pc : at_b;
        }
    }
    return !at_a || !at_b ? 0 : at_b < at_a ? 1 : 2;
}

static bool copied_just_now(int r)                         // move r, x: 2.9 does that before it multiplies by shifting or negating
{
    u32 w = insn(pc_now - 4);

    return OP(w) == 0 && (FN(w) == 45 || FN(w) == 33 || FN(w) == 37) && (int) RD(w) == r && RT(w) == 0 && RS(w);
}

static Node *shifted(Node *x, int by, bool wide, int from)
{
    Node *n = make(N_SHL, x, konst(by), wide);

    if (old_compiler && n->op == N_SHL) {
        n->mult = copied_just_now(from) ? 1 : x->op == N_CALL ? 0 : 2;                 // a call's result was copied anyway
    }
    return n;
}

static bool is_compound(const Node *n)
{
    return (n->op >= N_FADD && n->op <= N_FDIV) || n->op == N_FNEG || n->op == N_I2F;
}

// x * (y + z) and (y + z) * x are both computed with y + z first. But the compiler keeps that where the result goes only if the source has it
// first; otherwise the result gets another register. In a later term of a sum both look the same: it is written like the first.
static Node *float_sides(int op, int to, int left, int right)
{
    Node *n = node(op, freg(left), freg(right));
    bool simple = n->b->op == N_LOAD || n->b->op == N_FCONST;

    if (op != N_FSUB) {
        n->turn = is_compound(n->a) && simple && to != left;
    }
    if (op != N_FMUL && n->b->op == N_FMUL && is_compound(n->b->a) && n->b->b->op == N_LOAD) {
        Node *first = n->a;
        while (first->op == N_FADD || first->op == N_FSUB) {
            first = first->a;
        }
        n->b->turn |= first->op == N_FMUL && first->turn;
    }
    return n;
}

static void step(u32 w)
{
    int op = OP(w), rs = RS(w), rt = RT(w), rd = RD(w), sa = SA(w), imm = IMM(w);
    Node *n;

    if (w == 0) {
        return;
    }
    switch (op) {
    case 0:
        switch (FN(w)) {
        case 0:
            if (sa == 0) {
                n = unary(N_EXT, reg(rt));
                n->size = 4;
                set(rd, n);
            } else {
                set(rd, shifted(reg(rt), sa, false, rt));
            }
            return;
        case 2: set(rd, make(N_SHR, reg(rt), konst(sa), false)); return;
        case 3: set(rd, make(N_SAR, reg(rt), konst(sa), false)); return;
        case 4: set(rd, make(N_SHL, reg(rt), reg(rs), false)); return;
        case 6: set(rd, make(N_SHR, reg(rt), reg(rs), false)); return;
        case 7: set(rd, make(N_SAR, reg(rt), reg(rs), false)); return;
        case 9: call(NULL, reg(rs)); return;
        case 13:
            if (w == 0x0000004D) {                         // the end of an assert; 7 is the break of a division check
                emit(S_EXPR)->text = ASSERT_BREAK;
            }
            return;
        case 15: asm_insn("sync"); return;
        case 16: set(rd, m.hi); return;
        case 18: set(rd, m.lo); return;
        case 20: set(rd, make(N_SHL, reg(rt), reg(rs), true)); return;
        case 22: set(rd, make(N_SHR, reg(rt), reg(rs), true)); return;
        case 23: set(rd, make(N_SAR, reg(rt), reg(rs), true)); return;
        case 24: case 25:
            n = make(N_MUL, reg(rs), reg(rt), false);
            m.lo = n;
            set(rd, n);
            return;
        case 26: m.lo = make(N_DIV, reg(rs), reg(rt), false); m.hi = make(N_MOD, reg(rs), reg(rt), false); return;
        case 27: m.lo = make(N_DIVU, reg(rs), reg(rt), false); m.hi = make(N_MODU, reg(rs), reg(rt), false); return;
        case 32: case 33: {
            Node *l = reg(rs), *r = reg(rt), *sum = make(N_ADD, l, r, false);
            if (sum->op == N_ADD && sum != l && sum != r) {
                sum->left = l;
                sum->right = r;
            }
            set(rd, sum);
            return;
        }
        case 34: case 35:
            if (rs ? is_k(reg(rs), 0) : old_compiler && rd != rt && copied_just_now(rt)) {                  // x * -1; the compiler negates with subu x, $0, x
                n = times(reg(rt), -1, false);
                n->mult = old_compiler ? 1 : 0;
                set(rd, n);
                return;
            }
            set(rd, make(N_SUB, reg(rs), reg(rt), false));
            return;
        case 36: set(rd, make(N_AND, reg(rs), reg(rt), false)); return;
        case 37: set(rd, rt == 0 ? reg(rs) : make(N_OR, reg(rs), reg(rt), false)); return;
        case 38: set(rd, make(N_XOR, reg(rs), reg(rt), false)); return;
        case 39: set(rd, unary(N_COM, rs == 0 ? reg(rt) : rt == 0 ? reg(rs) : make(N_OR, reg(rs), reg(rt), false))); return;
        case 42: set(rd, make(N_LT, reg(rs), reg(rt), false)); return;
        case 43: set(rd, make(N_LTU, reg(rs), reg(rt), false)); return;
        case 45:
            if (rd == 30 || rd == 29) {
                return;
            }
            if (rt == 0 && rd == 4 && rs && OP(insn(pc_now + 4)) == 0 && FN(insn(pc_now + 4)) == 45 && RD(insn(pc_now + 4)) == 5 && RT(insn(pc_now + 4)) == 0 && RS(insn(pc_now + 4))) {
                dest_moved = true;
            }
            size_moved = rd == 6 && rt == 0 && rs && is_const(reg(rs));
            set(rd, rt == 0 ? reg(rs) : make(N_ADD, reg(rs), reg(rt), true));
            return;
        case 47: set(rd, make(N_SUB, reg(rs), reg(rt), true)); return;
        case 56: set(rd, shifted(reg(rt), sa, true, rt)); return;
        case 58: set(rd, make(N_SHR, reg(rt), konst(sa), true)); return;
        case 59: set(rd, make(N_SAR, reg(rt), konst(sa), true)); return;
        case 60: set(rd, make(N_SHL, reg(rt), konst(sa + 32), true)); return;
        case 62:
            n = reg(rt);
            if (is_const(n) && n->size == 1 && !sa) {      // lui 0xFFFF and this: 0xFFFFFFFF
                set(rd, konst((i64) ((u64) n->k >> 32)));
                return;
            }
            set(rd, make(N_SHR, n, konst(sa + 32), true));
            return;
        case 63: set(rd, make(N_SAR, reg(rt), konst(sa + 32), true)); return;
        }
        break;
    case 1:                                                // bltzl x, 1f; negu x, x: abs
        if (rt == 2) {
            set(rs, unary(N_ABS, reg(rs)));
            m.r[rs]->made = true;
            return;
        }
        break;
    case 3:
        call(callee_at((w & 0x3FFFFFF) << 2), NULL);
        return;
    case 8: case 9:
        if (rt == 29) {
            return;
        }
        n = reg(rs);
        if (rs == 0) {
            set(rt, konst(imm));
        } else if (is_const(n) && n->size == 1) {          // la
            Node *a = node(N_ADDR, NULL, NULL);
            a->k = n->k + imm;
            set(rt, a);
        } else {
            set(rt, make(N_ADD, n, konst(imm), false));
            m.r[rt]->small = m.r[rt]->op == N_ADD;
        }
        return;
    case 10: set(rt, make(N_LT, reg(rs), konst(imm), false)); return;
    case 11: set(rt, make(N_LTU, reg(rs), konst(imm), false)); return;
    case 12: set(rt, make(N_AND, reg(rs), konst(w & 0xFFFF), false)); return;
    case 13:
        n = rs == 0 ? konst(w & 0xFFFF) : make(N_OR, reg(rs), konst(w & 0xFFFF), true);
        if (is_const(n) && n->k < 0 && n->k >= -0x8000) {
            n = konst(n->k + 0x100000000LL);               // 0xFFFFFFF0 comes in two halves, and -16 or ~0xF in one instruction
        }
        set(rt, n);
        return;
    case 14: set(rt, make(N_XOR, reg(rs), konst(w & 0xFFFF), false)); return;
    case 15:
        n = konst((int32_t) (w << 16));
        n->size = 1;
        set(rt, n);
        return;
    case 17:
        switch (rs) {
        case 0: set(rt, freg(rd)); return;
        case 4: n = reg(rt); setf(rd, is_const(n) ? float_bits(n->k) : n); return;
        case 16:
            switch (FN(w)) {
            case 0:
                if (freg(rd) == freg(rt)) {                // x * 2.0f
                    Node *two = node(N_FCONST, NULL, NULL);
                    two->k = 0x40000000;
                    setf(sa, node(N_FMUL, freg(rd), two));
                    return;
                }
                setf(sa, float_sides(N_FADD, sa, rd, rt));
                return;
            case 1: setf(sa, float_sides(N_FSUB, sa, rd, rt)); return;
            case 2: setf(sa, float_sides(N_FMUL, sa, rd, rt)); return;
            case 3: setf(sa, node(N_FDIV, freg(rd), freg(rt))); return;
            case 4: setf(sa, unary(N_FSQRT, freg(rt))); return;
            case 5: setf(sa, unary(N_FABS, freg(rd))); return;
            case 6: setf(sa, freg(rd)); return;
            case 7: setf(sa, unary(N_FNEG, freg(rd))); return;
            case 13: case 36: setf(sa, unary(N_F2I, freg(rd))); return;
            case 50: case 52: case 54:
                m.fcc = node(FN(w) == 50 ? N_FEQ : FN(w) == 52 ? N_FLT : N_FLE, freg(rd), freg(rt));
                m.fcc->first = first_loaded(rd, rt);
                emit(S_LOADED)->e = m.fcc;
                return;
            }
            break;
        case 20:
            if (FN(w) == 32) {
                setf(sa, unary(N_I2F, freg(rd)));
                return;
            }
            break;
        }
        break;
    case 16:
        asm_insn(w == 0x42000038 ? "ei" : w == 0x42000039 ? "di" : "cop0");
        return;
    case 24: case 25:
        n = reg(rs);
        set(rt, rs == 0 ? konst(imm) : make(N_ADD, n, konst(imm), true));
        return;
    case 26: case 34: case 44: case 42: return;            // the left half of an unaligned pair; the right half follows
    case 27: load_to(w, 8, false, false); m.r[rt]->made = true; return;
    case 38: load_to(w, 4, false, false); m.r[rt]->made = true; return;
    case 45: store_from(w, 8, reg(rt), false); return;
    case 46: store_from(w, 4, reg(rt), false); return;
    case 30: load_to(w, 16, true, false); return;
    case 31: store_from(w, 16, reg(rt), false); return;
    case 32: load_to(w, 1, false, false); return;
    case 33: load_to(w, 2, false, false); return;
    case 35: load_to(w, 4, false, false); return;
    case 36: load_to(w, 1, true, false); return;
    case 37: load_to(w, 2, true, false); return;
    case 39: load_to(w, 4, true, false); return;
    case 40: store_from(w, 1, reg(rt), false); return;
    case 41: store_from(w, 2, reg(rt), false); return;
    case 43: store_from(w, 4, reg(rt), false); return;
    case 49: load_to(w, 4, false, true); return;
    case 55: load_to(w, 8, false, false); return;
    case 57: store_from(w, 4, freg(rt), true); return;
    case 63: store_from(w, 8, reg(rt), false); return;
    }
    if ((w & 0xFFFF07FF) == 0x700004A9) {   // por rd, $0, $0
        set(rd, konst(0));
        return;
    }
    asm_insn(fmt(".word 0x%08X", w));
}

static Node *branch_value(u32 addr)
{
    u32 w = insn(addr);
    Node *zero = konst(0);

    pc_now = node_pc = addr;
    switch (OP(w)) {
    case 4: return truth(N_EQ, reg(RS(w)), reg(RT(w)));
    case 5: return truth(N_NE, reg(RS(w)), reg(RT(w)));
    case 6: return truth(N_LE, reg(RS(w)), zero);
    case 7: return truth(N_GT, reg(RS(w)), zero);
    case 1: return truth(RT(w) == 0 ? N_LT : N_GE, reg(RS(w)), zero);
    case 17: return m.fcc ? (RT(w) & 1 ? m.fcc : negate(m.fcc)) : node(N_UNKNOWN, NULL, NULL);
    }
    return node(N_UNKNOWN, NULL, NULL);
}

static Node *run_cond(Cond *c);

// In "c ? (x + y) * z : 0" the compiler keeps x + y where the result goes.  When it didn't, the source said z * (x + y).
static void mark_turned(Node *n, int off)
{
    if ((n->op == N_FMUL || n->op == N_FADD) && !n->wide && n->b->op == N_LOAD && n->a->op >= N_FADD && n->a->op <= N_FDIV && n->a->kept != off + 1) {
        n->turn = true;
    }
}

static void run_items(Item *it)
{
    for (; it; it = it->next) {
        if (!it->c) {
            for (u32 a = it->lo; a < it->hi; a += 4) {
                u32 w = insn(a);
                pc_now = node_pc = a;
                // beql: the check for a division by zero. The old compiler puts the zero into a register first
                if (OP(w) == 20 && (RT(w) == 0 || (a + 4 < it->hi && (insn(a + 4) & 0xFC00003F) == 0x0000000D))) {
                    a += 4;
                    continue;
                }
                step(w);
                if (w == 0x03A0F02D) {                     // move fp, sp
                    in_prologue = false;
                }
                if (OP(w) == 1 && RT(w) == 2) {
                    a += 4;
                }
            }
            continue;
        }
        Node *c = run_cond(it->c);
        int n0 = m.n_temp;
        struct { int off; Node *n; } old[MAX_TEMP], yes[MAX_TEMP];
        Node *r0[32], *f0[32], *r1[32], *f1[32];
        int ny;
        memcpy(old, m.temp, sizeof(old));
        memcpy(r0, m.r, sizeof(r0));
        memcpy(f0, m.f, sizeof(f0));
        run_items(it->yes);
        ny = m.n_temp;
        memcpy(yes, m.temp, sizeof(yes));
        memcpy(r1, m.r, sizeof(r1));
        memcpy(f1, m.f, sizeof(f1));
        if (it->live) {
            memcpy(m.r, r0, sizeof(r0));
            memcpy(m.f, f0, sizeof(f0));
        }
        memcpy(m.temp, old, sizeof(old));
        m.n_temp = n0;
        run_items(it->no);
        for (int i = 0; i < ny; i++) {
            Node *no = temp_get(yes[i].off);
            if (no == yes[i].n) {
                continue;
            }
            if (!no) {
                temp_set(yes[i].off, yes[i].n);
                continue;
            }
            Node *x = yes[i].n, *r;
            mark_turned(x, yes[i].off);
            mark_turned(no, yes[i].off);
            if (is_k(x, 1) && is_k(no, 0)) {
                r = c;
            } else if (is_k(x, 0) && is_k(no, 1)) {
                r = negate(c);
            } else {
                r = choose(c, x, no);
            }
            temp_set(yes[i].off, r);
        }
        for (int i = 0; it->live && i < 64; i++) {         // 2.9 keeps the value in a register
            Node **now = i < 32 ? &m.r[i] : &m.f[i - 32], *x = i < 32 ? r1[i] : f1[i - 32], *no = *now;
            if (x == no) {
                continue;
            }
            if (!(it->live >> i & 1)) {
                *now = NULL;
            } else if (!x || !no) {
                *now = x ? x : no;
            } else {
                *now = is_k(x, 1) && is_k(no, 0) ? c : is_k(x, 0) && is_k(no, 1) ? negate(c) : choose(c, x, no);
            }
        }
    }
}

static Node *run_cond(Cond *c)
{
    Node *a, *n;

    switch (c->op) {
    case C_LEAF:
        run_items(c->pre);
        n = branch_value(c->branch);
        if (old_compiler && insn(c->branch + 4)) {         // the assembler moved the instruction before the branch behind it
            pc_now = node_pc = c->branch + 4;
            step(insn(c->branch + 4));
        }
        return n;
    case C_NOT:
        return negate(run_cond(c->a));
    }
    a = run_cond(c->a);
    if (c->op == C_SELECT) {
        struct { int off; Node *n; } old[MAX_TEMP];
        int n0 = m.n_temp;
        memcpy(old, m.temp, sizeof(old));
        n = run_cond(c->b);
        memcpy(m.temp, old, sizeof(old));
        m.n_temp = n0;
        return choose(a, n, run_cond(c->c));
    }
    n = node(c->op == C_AND ? N_LAND : N_LOR, a, run_cond(c->b));
    return n;
}

// ---------------------------------------------------------------- statements

static List run(St *s);

static St *chain(const List *l)
{
    St *first = NULL, **tail = &first;

    for (int i = 0; i < l->n; i++) {
        *tail = l->s[i];
        l->s[i]->next = NULL;
        tail = &l->s[i]->next;
    }
    return first;
}

static bool below(const Node *n, const Node *x, int depth)
{
    if (!n || depth > 60) {
        return false;
    }
    if (n == x || below(n->a, x, depth + 1) || below(n->b, x, depth + 1) || below(n->c, x, depth + 1)) {
        return true;
    }
    for (int i = 0; i < n->nargs; i++) {
        if (below(n->arg[i], x, depth + 1)) {
            return true;
        }
    }
    return false;
}

// A test whose branches are both empty leaves the value it tested, sometimes with the constant to compare it with
static void left_over(const Block *b)
{
    Node *last = NULL, *value = NULL;
    u32 w, at_ = 0;

    if (b->end == E_TWO || b->end == E_SWITCH || (b->t == the_end && !is_void(fn->ret)) || !out->n || out->s[out->n - 1]->kind != S_LOADED) {
        return;
    }
    for (Item *it = b->items; it; it = it->next) {
        for (u32 a = it->lo; !it->c && a < it->hi; a += 4) {
            at_ = insn(a) ? a : at_;
        }
    }
    w = at_ ? insn(at_) : 0;
    for (int r = 2; r < 8; r++) {
        if (m.r[r] && m.r[r]->pc == at_) {
            last = m.r[r];
        } else if (m.r[r] && m.r[r]->mark != 1 && (m.r[r] == out->s[out->n - 1]->e || below(m.r[r], out->s[out->n - 1]->e, 0))) {
            value = m.r[r];
        }
    }
    if (!w || !last || last->mark == 1 || last->op == N_LOAD) {
        return;
    }
    if (last->op == N_CONST) {
        if (!value) {
            return;
        }
        last = node(N_EQ, value, last);
    } else if (!below(last, out->s[out->n - 1]->e, 0)) {
        return;
    }
    emit(S_LOADED)->e = last;
}

static bool holds_load(const Node *n)
{
    return n && (n->op == N_LOAD || n->op == N_CALL || holds_load(n->a) || holds_load(n->b));
}

// x->y++; as a statement
static bool is_step(const St *s)
{
    const Node *v = s->e;

    if (s->kind != S_STORE || !v) {
        return false;
    }
    while ((v->op == N_EXT || v->op == N_D2F || v->op == N_F2D) && v->a) {
        v = v->a;
    }
    return (v->op == N_ADD || v->op == N_FADD || v->op == N_FSUB) && v->a->op == N_LOAD && same(v->a->a, s->to) && is_const(v->b);
}

// Values that were computed and then not used stay as statements of their own; the rest of the markers go
static St *dropped(St *s)
{
    St *first = NULL, **tail = &first;

    for (; s; s = s->next) {
        s->init = dropped(s->init);
        s->body = dropped(s->body);
        s->other = dropped(s->other);
        s->step = dropped(s->step);
        if (s->kind == S_LOADED) {
            bool part = s->e->mark == 1;
            for (St *q = s->next; q && !part; q = q->next) {
                part = q->kind == S_LOADED && below(q->e, s->e, 0);
            }
            if (part) {
                continue;
            }
            St *q = s->next;
            while (q && q->kind == S_LOADED) {
                q = q->next;
            }
            if (old_compiler && q && is_step(q) && q->line == s->line) {
                q->stepped = true;
                continue;
            }
        }
        // if (a || b) with nothing under it: the last test is gone, what it loaded is still there
        if (s->kind == S_IF && s->body && !s->body->next && s->body->kind == S_LOADED && !s->other) {
            s->e = node(N_LOR, negate(s->e), s->body->e);
            s->body->kind = S_EXPR;
            s->body->text = "// nothing under this test in the release";
            problem("a test with nothing under it");
        }
        *tail = s;
        tail = &s->next;
    }
    *tail = NULL;
    return first;
}

// An address as an object and an offset from it. -> the object, or NULL for the frame and for a fixed address
static Node *offset_of(Node *addr, int *kind, i64 *off)
{
    *off = 0;
    while (addr->op == N_ADD && is_const(addr->b)) {
        *off += addr->b->k;
        addr = addr->a;
    }
    *kind = addr->op == N_FRAME || addr->op == N_ADDR ? addr->op : N_LOAD;
    if (*kind != N_LOAD) {
        *off += addr->k;
        return NULL;
    }
    return addr;
}

static bool goes_on(Node *first, Node *next, int size)     // is next the address `size` bytes behind first?
{
    int a, b;
    i64 x, y;
    Node *p = offset_of(first, &a, &x), *q = offset_of(next, &b, &y);

    return a == b && p == q && y == x + size;
}

// A structure aligned to 8 or more, such as a MagVec: ld, sd, and smaller pieces for what is left at the end. In two statements the
// pointers would be fetched twice; where there is no pointer the line decides
static void join_aligned_copies(List *l)
{
    int w = 0;

    for (int i = 0; i < l->n; i++) {
        St *s = l->s[i];
        if (s->kind == S_STORE && s->size == 8 && !s->flt && s->e->op == N_LOAD && s->e->size == 8) {
            int j = i + 1, size = 8;
            while (j < l->n) {
                St *t = l->s[j];
                if (t->kind != S_STORE || t->flt || t->line != s->line || t->e->op != N_LOAD || t->e->size != t->size || t->size > l->s[j - 1]->size
                        || !goes_on(s->to, t->to, size) || !goes_on(s->e->a, t->e->a, size)) {
                    break;
                }
                size += t->size;
                j++;
            }
            if (j > i + 1) {
                s->kind = S_COPY;
                s->size = size;
                s->e = s->e->a;
                i = j - 1;
            }
        }
        l->s[w++] = s;
    }
    l->n = w;
}

// Pieces of a structure copied through one pair of registers
static void join_copies(List *l)
{
    int w = 0;

    for (int i = 0; i < l->n; i++) {                       // the loads between them are parts of the copy
        if (l->s[i]->kind == S_LOADED && l->s[i]->e->mark == 1) {
            continue;
        }
        l->s[w++] = l->s[i];
    }
    l->n = w;
    join_aligned_copies(l);
    w = 0;

    for (int i = 0; i < l->n; i++) {
        St *s = l->s[i];
        if (s->kind == S_STORE && s->off == 0 && s->e->op == N_LOAD && s->base && s->e->base && s->e->off == 0 && !s->flt) {
            int j = i + 1, size = s->size;
            bool piece = s->e->made;
            while (j < l->n && l->s[j]->kind == S_STORE && l->s[j]->base == s->base && l->s[j]->off == size && l->s[j]->e->op == N_LOAD && l->s[j]->e->base == s->e->base && l->s[j]->e->off == size) {
                piece |= l->s[j]->e->made;
                size += l->s[j]->size;
                j++;
            }
            if (piece || j > i + 1) {
                Node *built = s->e->b;
                s->kind = S_COPY;
                s->size = size;
                s->to = s->base;
                s->e = s->e->base;
                i = j - 1;
                if (s->e->op == N_FRAME && built && !(built->nargs && built->arg[0]->op == N_CALL)) {
                    s->e = built;                          // T x = { a, b } is put together elsewhere first
                }
                if (s->e->op == N_FRAME && !slot_owner(s->e->k, s->addr) && temp_get(s->e->k)) {
                    s->e = temp_get(s->e->k);              // the result of a call
                }
                if (s->e->op == N_PARAM && s->to->op == N_FRAME && !slot_owner(s->to->k, s->addr)) {
                    continue;                              // a structure parameter goes home
                }
                if (s->to->op == N_PARAM && is_struct(fn->ret)) {
                    ret_struct = s->e;
                    ret_size = s->size;
                    continue;
                }
            }
        }
        l->s[w++] = s;
    }
    l->n = w;
}

static Node *returned(void)
{
    Node *n;

    if (is_struct(fn->ret) && ret_struct) {
        n = ret_struct;
        ret_struct = NULL;
        return n;
    }
    if (is_void(fn->ret)) {
        return NULL;
    }
    n = is_float(fn->ret) && size_of(fn->ret) == 4 ? m.f[0] : m.r[2];
    if (!n || (n->mark == 1 && n->op != N_CONST)) {
        return NULL;
    }
    return is_float(fn->ret) && size_of(fn->ret) == 8 ? double_bits(n) : n;
}

static St *jump_statement(int kind, const St *from)
{
    St *s = NEW(St);

    s->kind = kind;
    s->addr = from->addr;
    s->label = from->label;
    s->line = from->line;
    return s;
}

static List run(St *s)
{
    List l = { NULL, 0, 0 };
    List *outer = out;

    out = &l;
    for (; s; s = s->next) {
        St *t;
        List pre = { NULL, 0, 0 }, body;

        out = &l;
        pc_now = s->addr;
        switch (s->kind) {
        case S_NOTE:
            for (int i = 0; i < n_labels; i++) {
                if (labels[i] == s->label) {
                    t = emit(S_LABEL);
                    t->label = s->label;
                }
            }
            memset(m.fresh_r, 0, sizeof(m.fresh_r));
            memset(m.fresh_f, 0, sizeof(m.fresh_f));
            break;
        case S_CODE:
            run_items(blk[s->block].items);
            left_over(&blk[s->block]);
            join_copies(&l);
            break;
        case S_IF:
            t = jump_statement(S_IF, s);
            t->text = s->text;
            t->empty_else = s->empty_else;
            t->e = run_cond(s->c);
            if (s->text && eq(s->text, "not")) {
                if (!s->invert) {
                    t->e = negate(t->e);
                }
                t->e = node(N_LNOT, node(N_COMMA, t->e, NULL), NULL);
                t->text = NULL;
            } else if (s->text && eq(s->text, "opposite")) {               // the condition in terms of the way out
                if (!s->invert) {
                    t->e = negate(t->e);
                }
                t->e = node(N_LNOT, node(N_COMMA, t->e, NULL), NULL);
                t->text = NULL;
            } else if (s->invert) {
                t->e = negate(t->e);
            }
            mark_used(t->e);
            push(&l, t);
            forget();
            body = run(s->body);
            t->body = chain(&body);
            forget();
            body = run(s->other);
            t->other = chain(&body);
            forget();
            break;
        case S_WHILE: case S_FOR:
            t = jump_statement(s->kind, s);
            forget();
            if (s->c) {
                out = &pre;
                run_items(blk[s->init->block].items);
                t->e = run_cond(s->c);
                if (s->text) {
                    if (!s->invert) {
                        t->e = negate(t->e);
                    }
                    t->e = node(N_LNOT, node(N_COMMA, t->e, NULL), NULL);
                } else if (s->invert) {
                    t->e = negate(t->e);
                }
                mark_used(t->e);
                t->init = chain(&pre);                     // assignments that must fit in the condition
            }
            out = &l;
            forget();
            body = run(s->body);
            t->body = chain(&body);
            forget();
            body = run(s->step);
            t->step = chain(&body);
            forget();
            push(&l, t);
            break;
        case S_DO:
            t = jump_statement(S_DO, s);
            forget();
            body = run(s->body);
            if (!s->c) {                                   // do { } while (0)
                t->body = chain(&body);
                push(&l, t);
                break;
            }
            forget();
            out = &body;
            run_items(blk[s->init->block].items);
            join_copies(&body);
            t->e = run_cond(s->c);
            if (s->invert) {
                t->e = negate(t->e);
            }
            mark_used(t->e);
            out = &l;
            t->body = chain(&body);
            push(&l, t);
            forget();
            break;
        case S_SWITCH: {
            Switch *sw = s->sw;
            Node *x;
            i64 low = 0;
            t = jump_statement(S_SWITCH, s);
            if (sw->table) {
                x = branch_value(sw->test);
                x = x && x->a ? x->a : x;
                if (x && x->op == N_ADD && is_const(x->b)) {
                    low = -x->b->k;
                    x = x->a;
                }
            } else {
                x = sw->slot <= -100 ? m.r[-100 - sw->slot] : temp_get(sw->slot);
            }
            t->e = x ? x : node(N_UNKNOWN, NULL, NULL);
            mark_used(t->e);
            t->sw = sw;
            push(&l, t);
            St **tail = &t->body;
            for (St *c = s->body; c; c = c->next) {
                St *k = jump_statement(S_CASE, c);
                k->labels = mem(sizeof(CaseValue) * (c->nlabels + 1));
                k->nlabels = c->nlabels;
                for (int i = 0; i < c->nlabels; i++) {
                    k->labels[i] = c->labels[i];
                    k->labels[i].value += low;
                }
                k->is_default = c->is_default;
                forget();
                body = run(c->body);
                k->body = chain(&body);
                *tail = k;
                tail = &k->next;
            }
            forget();
            break;
        }
        case S_RETURN:
            t = jump_statement(S_RETURN, s);
            t->e = returned();
            t->size = ret_size;
            mark_used(t->e);
            if (t->e || is_void(fn->ret) || blk[s->block].end != E_FALL) {
                push(&l, t);
            }
            forget();
            break;
        default:
            t = jump_statement(s->kind, s);
            push(&l, t);
            break;
        }
    }
    out = outer;
    return l;
}

static St *run_function(St *flow)
{
    List l;
    Node *n;

    forget();
    in_prologue = true;
    n_homes = 0;
    ret_struct = NULL;
    result_reg = 0;
    for (int i = 4; i < 12; i++) {
        n = node(N_PARAM, NULL, NULL);
        n->k = i;
        m.r[i] = n;
        n = node(N_PARAM, NULL, NULL);
        n->k = i + 32 + 8;
        m.f[i + 8] = n;
    }
    l = run(flow);
    if (!is_void(fn->ret) && (l.n == 0 || l.s[l.n - 1]->kind != S_RETURN)) {
        Node *v = returned();                              // the last return just runs into the end
        if (v) {
            St *t = NEW(St);
            t->kind = S_RETURN;
            t->addr = fn_ret;
            t->line = line_at(fn->file, fn_ret - 4);
            t->e = v;
            t->size = ret_size;
            push(&l, t);
        }
    }
    return dropped(chain(&l));
}

#endif
