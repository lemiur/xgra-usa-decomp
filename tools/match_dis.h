// match_dis.h -- instruction text for the R5900 instructions that this compiler emits
//
// dis() leaves the operand that may be an address to its caller: it writes the text with "@" in that place.

#ifndef MATCH_DIS_H
#define MATCH_DIS_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define OP(w) ((w) >> 26)
#define RS(w) ((w) >> 21 & 31)
#define RT(w) ((w) >> 16 & 31)
#define RD(w) ((w) >> 11 & 31)
#define SA(w) ((w) >> 6 & 31)
#define FN(w) ((w) & 63)
#define IMM(w) ((int32_t) (int16_t) (w))

enum { OP_J = 2, OP_JAL = 3, OP_ADDIU = 9, OP_LUI = 15, REG_GP = 28, REG_SP = 29, REG_FP = 30 };

// $8 to $11 carry the fifth to eighth argument, so they are a4 to a7 here.
static const char *const dis_reg[32] = {
    "zero", "at", "v0", "v1", "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "t4", "t5", "t6", "t7",
    "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"
};

static const char *const dis_op[64] = {
    [4] = "beq", [5] = "bne", [6] = "blez", [7] = "bgtz", [8] = "addi", [9] = "addiu", [10] = "slti", [11] = "sltiu",
    [12] = "andi", [13] = "ori", [14] = "xori", [15] = "lui", [20] = "beql", [21] = "bnel", [22] = "blezl", [23] = "bgtzl",
    [24] = "daddi", [25] = "daddiu", [26] = "ldl", [27] = "ldr", [30] = "lq", [31] = "sq", [32] = "lb", [33] = "lh",
    [34] = "lwl", [35] = "lw", [36] = "lbu", [37] = "lhu", [38] = "lwr", [39] = "lwu", [40] = "sb", [41] = "sh",
    [42] = "swl", [43] = "sw", [44] = "sdl", [45] = "sdr", [46] = "swr", [49] = "lwc1", [54] = "lqc2", [55] = "ld",
    [57] = "swc1", [62] = "sqc2", [63] = "sd"
};

static const char *const dis_special[64] = {
    [0] = "sll", [2] = "srl", [3] = "sra", [4] = "sllv", [6] = "srlv", [7] = "srav", [8] = "jr", [9] = "jalr",
    [10] = "movz", [11] = "movn", [12] = "syscall", [13] = "break", [15] = "sync", [16] = "mfhi", [17] = "mthi",
    [18] = "mflo", [19] = "mtlo", [20] = "dsllv", [22] = "dsrlv", [23] = "dsrav", [24] = "mult", [25] = "multu",
    [26] = "div", [27] = "divu", [32] = "add", [33] = "addu", [34] = "sub", [35] = "subu", [36] = "and", [37] = "or",
    [38] = "xor", [39] = "nor", [42] = "slt", [43] = "sltu", [44] = "dadd", [45] = "daddu", [46] = "dsub", [47] = "dsubu",
    [56] = "dsll", [58] = "dsrl", [59] = "dsra", [60] = "dsll32", [62] = "dsrl32", [63] = "dsra32"
};

static const char *const dis_fpu[64] = {
    [0] = "add.s", [1] = "sub.s", [2] = "mul.s", [3] = "div.s", [4] = "sqrt.s", [5] = "abs.s", [6] = "mov.s", [7] = "neg.s",
    [13] = "trunc.w.s", [36] = "cvt.w.s", [40] = "max.s", [41] = "min.s", [48] = "c.f.s", [50] = "c.eq.s", [52] = "c.lt.s",
    [54] = "c.le.s", [60] = "c.lt.s", [62] = "c.le.s"
};

static inline int is_branch(uint32_t w)
{
    uint32_t op = OP(w);
    return (op >= 4 && op <= 7) || (op >= 20 && op <= 23) || (op == 1 && (RT(w) & 0xE) == 0) || (op == 1 && (RT(w) & 0x1E) == 0x10)
        || (op == 17 && RS(w) == 8);
}

static inline int is_memory(uint32_t w)
{
    uint32_t op = OP(w);
    return op == 26 || op == 27 || op == 30 || op == 31 || (op >= 32 && op <= 46) || op == 49 || op >= 54;
}

// Names the operation alone, for telling a different instruction from a different operand.
static inline const char *dis_name(uint32_t w)
{
    uint32_t op = OP(w);
    const char *n = NULL;
    if (!w) {
        return "nop";
    }
    if (op == 0) {
        n = dis_special[FN(w)];
        if ((FN(w) == 37 || FN(w) == 45 || FN(w) == 33) && !RT(w)) {
            n = "move";
        }
        if (FN(w) == 35 && !RS(w)) {
            n = "negu";
        }
    } else if (op == 1) {
        static const char *const r[4] = {"bltz", "bgez", "bltzl", "bgezl"}, *const l[4] = {"bltzal", "bgezal", "bltzall", "bgezall"};
        n = (RT(w) & 0x1C) == 0 ? r[RT(w) & 3] : (RT(w) & 0x1C) == 0x10 ? l[RT(w) & 3] : NULL;
    } else if (op == OP_J || op == OP_JAL) {
        n = op == OP_J ? "j" : "jal";
    } else if (op == 17) {
        static const char *const b[4] = {"bc1f", "bc1t", "bc1fl", "bc1tl"};
        n = RS(w) == 0 ? "mfc1" : RS(w) == 4 ? "mtc1" : RS(w) == 2 ? "cfc1" : RS(w) == 6 ? "ctc1" : RS(w) == 8 ? b[RT(w) & 3]
            : RS(w) == 16 ? dis_fpu[FN(w)] : RS(w) == 20 && FN(w) == 32 ? "cvt.s.w" : NULL;
    } else {
        n = dis_op[op];
        if (op == OP_ADDIU && !RS(w)) {
            n = "li";
        }
        if (op == 4 && !RT(w)) {
            n = RS(w) ? "beqz" : "b";
        }
        if (op == 5 && !RT(w)) {
            n = "bnez";
        }
    }
    return n;
}

static inline void dis(uint32_t w, char *out, size_t size)
{
    uint32_t op = OP(w), fn = FN(w);
    const char *n = dis_name(w), *rs = dis_reg[RS(w)], *rt = dis_reg[RT(w)], *rd = dis_reg[RD(w)];
    if (!n) {
        snprintf(out, size, ".word    0x%08x", w);
    } else if (!w) {
        snprintf(out, size, "nop");
    } else if (is_branch(w)) {
        if ((op == 4 && !RS(w) && !RT(w)) || op == 17) {
            snprintf(out, size, "%-8s @", n);
        } else if ((op == 4 || op == 5 || op == 20 || op == 21) && RT(w)) {
            snprintf(out, size, "%-8s %s,%s,@", n, rs, rt);
        } else {
            snprintf(out, size, "%-8s %s,@", n, rs);
        }
    } else if (op == 0) {
        if (fn <= 3 || fn >= 56) {
            snprintf(out, size, "%-8s %s,%s,%u", n, rd, rt, SA(w));
        } else if (fn == 8 || fn == 17 || fn == 19) {
            snprintf(out, size, "%-8s %s", n, rs);
        } else if (fn == 9) {
            snprintf(out, size, "%-8s %s", n, rs);
        } else if (fn == 16 || fn == 18) {
            snprintf(out, size, "%-8s %s", n, rd);
        } else if (fn == 12 || fn == 13 || fn == 15) {
            snprintf(out, size, fn == 13 ? "%-8s %u" : "%s", n, w >> 6 & 1023);
        } else if (fn >= 24 && fn <= 27) {
            snprintf(out, size, "%-8s %s,%s,%s", n, rd, rs, rt);
        } else if (!strcmp(n, "move")) {
            snprintf(out, size, "%-8s %s,%s", n, rd, rs);
        } else if (!strcmp(n, "negu")) {
            snprintf(out, size, "%-8s %s,%s", n, rd, rt);
        } else if ((fn >= 4 && fn <= 7) || (fn >= 20 && fn <= 23)) {
            snprintf(out, size, "%-8s %s,%s,%s", n, rd, rt, rs);
        } else {
            snprintf(out, size, "%-8s %s,%s,%s", n, rd, rs, rt);
        }
    } else if (op == OP_J || op == OP_JAL) {
        snprintf(out, size, "%-8s @", n);
    } else if (op == 17) {
        if (RS(w) < 8) {
            snprintf(out, size, "%-8s %s,f%u", n, rt, RD(w));
        } else if (fn >= 48) {
            snprintf(out, size, "%-8s f%u,f%u", n, RD(w), RT(w));
        } else if ((fn >= 5 && fn <= 7) || fn == 4 || fn == 13 || fn == 32 || fn == 36) {
            snprintf(out, size, "%-8s f%u,f%u", n, SA(w), fn == 4 ? RT(w) : RD(w));
        } else {
            snprintf(out, size, "%-8s f%u,f%u,f%u", n, SA(w), RD(w), RT(w));
        }
    } else if (op == OP_LUI) {
        snprintf(out, size, "%-8s %s,@", n, rt);
    } else if (is_memory(w)) {
        if (op == 49 || op == 57) {
            snprintf(out, size, "%-8s f%u,@(%s)", n, RT(w), rs);
        } else {
            snprintf(out, size, "%-8s %s,@(%s)", n, rt, rs);
        }
    } else if (!strcmp(n, "li")) {
        snprintf(out, size, "%-8s %s,@", n, rt);
    } else {
        snprintf(out, size, "%-8s %s,%s,@", n, rt, rs);
    }
}

#endif
