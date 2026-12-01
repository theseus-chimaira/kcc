/* Fixed physical-register assembly fragments for KGEN/KOPT.
 * The record consists of an operation ID and its numeric operands.
 * Operand order is explicit in the producer and consumer; no pointers
 * or printf format strings are read from the intermediate stream.
 */
#ifndef CC_AS_EMIT_V63B_H
#define CC_AS_EMIT_V63B_H

#define ASM_MAX_WORDS_V63B 13
enum asm_kind_v63b {
    ASM_WIDE_MUL_V63B = 1,
    ASM_WIDE_DIV_V63B,
    ASM_NORMALIZE_V63B,
    ASM_ENCODE_V63B,
    ASM_SIGN_TEST_V63B,
    ASM_SIGN_COPY_V63B,
    ASM_STORE_HIGH_V63B,
    ASM_STORE_LOW_V63B,
    ASM_FROM_INT_V63B,
    ASM_COMPARE_PUSH_V63B,
    ASM_NEG_V63B,
    ASM_BITWISE_V63B,
    ASM_COMPL_V63B,
    ASM_SHIFT_PRE_V63B,
    ASM_SHIFT_SIGNED_POST_V63B,
    ASM_SHIFT_LOGICAL_POST_V63B,
    ASM_COMPARE_BIAS_V63B,
    ASM_COMPARE_RELOAD_V63B,
    ASM_STORE_RELOAD_DOUBLE_V63B,
    ASM_STORE_RELOAD_SCALAR_V63B,
    ASM_MASK_LOW_V63B,
    ASM_DIV_HIGH_UNSIGNED_V63B,
    ASM_ZERO_HIGH_V63B,
    ASM_MASK_HIGH_V63B,
    ASM_DIV_HIGH_SIGNED_V63B,
    ASM_MOD_HIGH_SIGNED_V63B,
    ASM_MOD_LOW_SIGNED_V63B,
    ASM_DIV_LOW_SIGNED_V63B,
    ASM_INC_V63B,
    ASM_DEC_V63B,
    ASM_PTRCAST_V64K,
    ASM_PTRADJUST_V64L,
    ASM_PTRSUB_V64L,
    ASM_ABI_ENTRY_V64N,
    ASM_ABI_CALL_V64N,
    ASM_ABI_TAIL_V64P,
    ASM_BYTEPTR_MINUS_V66V,
    ASM_FRAME_SAVE_V66W,
    ASM_FRAME_RESTORE_V66W,
    ASM_POWER2_V67A,
    ASM_STORE_PAIR_V67A,
};

/* Pointer cast flags: preserve a logical S=1 address, preserve a
** matching native byte size, or convert a logical address to native. */
#define FRAME_SCR_V66W 1
#define FRAME_VLA_V66W 2
#define FRAME_BLT_V66W 4

#define POWER2_UNSIGNED_V67A 1
#define POWER2_MOD_V67A 2

#define PTR_KEEP_BIT_V64K 1
#define PTR_KEEP_SIZE_V64K 2
#define PTR_CONVERT_BIT_V64K 4

#if !KCC_PHASE_GEN
#include <string.h>
#include <limits.h>
extern void realcode(PCODE *);
/* Write the original templates directly; no temporary assembly buffer. */
#define EMIT(...) do { if (fprintf(out, __VA_ARGS__) < 0) return -1; } while (0)

/* Finalized pointer conversion. The only clobbers are the result AC
** and CCOUT's reserved scratch AC16. Internal labels never enter KGEN's
** allocator or peephole state. Zero must survive every conversion.
** A zero source size means the historical word-address reconstruction.
*/
static int
asm_ptrcast_v64k(const INT *w)
{
    PCODE p;
    int ac, lab, from, to, flags;

    if (w[1] < 1 || w[1] > R_MAXREG || w[2] < 0 || w[2] > INT_MAX ||
        w[3] < 0 || w[3] > 36 || w[4] < 1 || w[4] > 36 ||
        w[5] < 0 || w[5] > 7 ||
        ((w[5] & PTR_CONVERT_BIT_V64K) &&
         (!w[3] || (w[5] & PTR_KEEP_BIT_V64K))) ||
        ((w[5] & PTR_KEEP_SIZE_V64K) && w[3]))
        return -1;
    ac = (int)w[1]; lab = (int)w[2];
    from = (int)w[3]; to = (int)w[4]; flags = (int)w[5];
    EMIT("\tJUMPE\t%o,%%PC64K%dD\n", ac, lab);
    if (flags) {
        EMIT("\tHLRZ\t16,0%o\n\tLSH\t16,-6\n\tANDI\t16,77\n", ac);
        if (flags & PTR_KEEP_BIT_V64K)
            EMIT("\tCAIN\t16,1\n\tJRST\t%%PC64K%dD\n", lab);
        if (flags & PTR_KEEP_SIZE_V64K)
            EMIT("\tCAIN\t16,%o\n\tJRST\t%%PC64K%dD\n", to, lab);
        if (flags & PTR_CONVERT_BIT_V64K)
            EMIT("\tCAIN\t16,1\n\tJRST\t%%PC64K%dB\n", lab);
    }
    p.Ptype = PTA_PCONST;
    p.Preg = ac;
    p.Pptr = NULL;
    p.Pbsize = to;
    p.Poffset = -from;
    p.Pop = from ? P_PTRCNV : P_IOR;
    if (from != to)
        realcode(&p);
    if (flags & PTR_CONVERT_BIT_V64K) {
        EMIT("\tJRST\t%%PC64K%dD\n%%PC64K%dB:\n", lab, lab);
        p.Poffset = -1;
        realcode(&p);
    }
    EMIT("%%PC64K%dD:\n", lab);
    return 0;
}

/* Finalized pointer arithmetic. KGEN supplies two distinct physical
** registers (left plus a pair mate for subtraction). KOPT owns the
** representation branch and target-specific ADJBP/SUBBP expansion.
** The result is the count AC for adjust and the left AC for subtract.
** Both internal branches preserve all other allocated ACs.
*/
static void
ptr_reg_v64l(int op, int ac, int ea, int size)
{
    PCODE p;
    memset(&p, 0, sizeof(p));
    p.Ptype = PTA_REGIS;
    p.Pop = op;
    p.Preg = ac;
    p.Pr2 = ea;
    p.Pbsize = size;
    realcode(&p);
}

static void
ptr_const_v64l(int op, int ac, INT value)
{
    PCODE p;
    memset(&p, 0, sizeof(p));
    p.Ptype = PTV_IMMED;
    p.Pop = op;
    p.Preg = ac;
    p.Pvalue = value;
    realcode(&p);
}

/* Subtract a constant number of native bytes on early CPUs. The
** operand AC remains allocated, the stack is balanced, and the only
** scratch is AC16. Use real stack memory to modify the address half.
** Divide before rounding so the intermediate cannot overflow a word. */
static int
asm_byteptr_minus_v66v(const INT *w)
{
    INT words;
    int ac, bpw, trail;

    if (w[1] < 1 || w[1] > R_MAXREG || w[2] <= 0 ||
        w[2] > 0377777777777L || w[3] < 1 || w[3] > 36)
        return -1;
    ac = (int)w[1];
    bpw = (int)w[3];
    words = w[2] / bpw;
    trail = (int)(w[2] % bpw);
    if (trail) {
        ++words;
        trail = bpw - trail;
    }
    ptr_reg_v64l(P_PUSH, R_SP, ac, 0);
    EMIT("\tHRRZ\t16,0(17)\n");
    ptr_const_v64l(P_SUB, R_SCRREG, words);
    EMIT("\tHRRM\t16,0(17)\n");
    ptr_reg_v64l(P_POP, R_SP, ac, 0);
    while (trail-- > 0)
        ptr_reg_v64l(P_IBP, 0, ac, 0);
    return 0;
}

static int
asm_ptrarith_v64l(const INT *w)
{
    int ac, ea, lab, size, neg, sub, path;
    INT native, stride, scale;

    sub = w[0] == ASM_PTRSUB_V64L;
    if (w[1] < 1 || w[1] > R_MAXREG || w[2] < 1 ||
        w[2] > R_MAXREG || w[1] == w[2] || w[3] < 0 ||
        w[3] > INT_MAX || w[4] < 0 || w[4] > 36 ||
        w[5] < 1 || w[6] < 1 || w[7] < 0 || w[7] > 1 ||
        (w[4] && w[5] != 1) ||
        (sub && (w[1] == R_MAXREG || w[2] == w[1]+1 || w[7])))
        return -1;
    ac = (int)w[1]; ea = (int)w[2]; lab = (int)w[3];
    size = (int)w[4]; native = w[5]; stride = w[6];
    neg = (int)w[7];

    EMIT("\tHLRZ\t16,0%o\n\tLSH\t16,-6\n\tANDI\t16,77\n"
         "\tCAIN\t16,1\n\tJRST\t%%PA64L%dB\n", ac, lab);
    for (path = 0; path < 2; ++path) {
        scale = path ? stride : native;
        if (sub) {
            if (path || size) {
                ptr_reg_v64l(P_SUBBP, ac, ea, path ? 1 : size);
                ptr_reg_v64l(P_MOVE, ac, ac+1, 0);
            } else
                ptr_reg_v64l(P_SUB, ac, ea, 0);
            if (scale > 1)
                ptr_const_v64l(P_IDIV, ac, scale);
        } else {
            if (scale > 1)
                ptr_const_v64l(P_IMUL, ea, scale);
            if (neg)
                ptr_reg_v64l(P_MOVN, ea, ea, 0);
            ptr_reg_v64l(path || size ? P_ADJBP : P_ADD, ea, ac, 0);
        }
        if (!path)
            EMIT("\tJRST\t%%PA64L%dD\n%%PA64L%dB:\n", lab, lab);
    }
    EMIT("%%PA64L%dD:\n", lab);
    return 0;
}

/* ABI stack mapping: four 9-bit fields indexed by AC1..AC4.
** A nonzero field is the old top-down word index plus one.
** AC6/AC7 are volatile, outside the incoming/outgoing argument set.
** No symbol, virtual register or type information enters the record. */
static void
abi_stack_v64n(int op, int ac, int index)
{
    PCODE p;
    memset(&p, 0, sizeof(p));
    p.Ptype = PTA_MINDEXED;
    p.Pop = op;
    p.Preg = ac;
    p.Pindex = R_SP;
    p.Poffset = -index;
    realcode(&p);
}

/* Fixed-frame save/restore. KGEN owns frame layout and the SP
** adjustment. The consumer only expands the final physical transfers.
** Use outnum for signed offsets and the assembler's octal convention. */
static int
asm_frame_v66w(const INT *w, unsigned int n)
{
    extern void outnum(INT);
    int first, count, flags, j, index;
    INT depth;

    if (w[0] == ASM_FRAME_SAVE_V66W) {
        if (n != 3 || w[1] < 1 || w[1] > R_MAXREG-3 ||
            w[2] < 1 || w[2] > 0777773)
            return -1;
        EMIT("\tMOVEI\t0,"); outnum(-3-w[2]);
        EMIT("(17)\n\tHRLI\t0,"); outnum(w[1]);
        EMIT("\n\tBLT\t0,"); outnum(-w[2]);
        EMIT("(17)\n");
        return ferror(out) ? -1 : 0;
    }
    if (n != 5 || w[1] < 1 || w[1] > R_MAXREG || w[2] < 0 ||
        w[2] > R_MAXREG-w[1]+1 || w[3] < 0 || w[3] > 0777777 ||
        w[4] < 0 || w[4] > 7 ||
        w[3] < w[2]+!!(w[4] & FRAME_SCR_V66W)+!!(w[4] & FRAME_VLA_V66W) ||
        ((w[4] & FRAME_BLT_V66W) && w[2] != 4) ||
        ((w[4] & FRAME_VLA_V66W) && w[1]+w[2] > R_MAXREG))
        return -1;
    first = (int)w[1]; count = (int)w[2]; depth = w[3]; flags = (int)w[4];
    index = (int)(depth-1-!!(flags & FRAME_SCR_V66W)-!!(flags & FRAME_VLA_V66W));
    if (flags & FRAME_BLT_V66W) {
        EMIT("\tMOVEI\t0,"); outnum(first);
        EMIT("\n\tHRLI\t0,"); outnum(-index);
        EMIT("(17)\n\tBLT\t0,"); outnum(first+count-1);
        EMIT("\n");
    } else
        for (j = 0; j < count; ++j)
            abi_stack_v64n(P_MOVE, first+j, index-j);
    if (flags & FRAME_SCR_V66W)
        abi_stack_v64n(P_MOVE, R_SCRREG, (int)depth-1);
    if (flags & FRAME_VLA_V66W)
        abi_stack_v64n(P_MOVE, R_MAXREG, (int)depth-1-!!(flags & FRAME_SCR_V66W));
    return ferror(out) ? -1 : 0;
}

static int
asm_abi_restack_v64n(const INT *w)
{
    int entry, extent, i, j, last, nreg, src, dst, ac;
    int pos[GCCABI_ARG_REGS];
    unsigned INT map;

    entry = w[0] == ASM_ABI_ENTRY_V64N;
    if (w[2] < 0 || w[2] > 256 || (entry && w[2] != 8))
        return -1;
    extent = (int)w[2];
    map = (unsigned INT)w[1];
    last = -1;
    nreg = 0;
    for (i = 0; i < GCCABI_ARG_REGS; ++i) {
        pos[i] = (int)(map & 0777) - 1;
        map >>= 9;
        if (pos[i] >= extent)
            return -1;
        if (pos[i] < 0)
            continue;
        for (j = 0; j < i; ++j)
            if (pos[j] == pos[i])
                return -1;
        if (pos[i] > last)
            last = pos[i];
        ++nreg;
    }
    if (!nreg || map)
        return -1;

    if (entry) {
        /* Pop the return PC, insert register arguments, then move the
        ** stack arguments top-down to avoid overlapping writes. */
        ptr_reg_v64l(P_POP, R_SP, R_ABITMP, 0);
        ptr_const_v64l(P_ADJSP, R_SP, nreg);
        src = nreg;
        for (i = 0; i <= last; ++i) {
            for (j = 0; j < GCCABI_ARG_REGS && pos[j] != i; ++j)
                ;
            if (j == GCCABI_ARG_REGS) {
                abi_stack_v64n(P_MOVE, R_MAX_NOPRESERVE, src++);
                abi_stack_v64n(P_MOVEM, R_MAX_NOPRESERVE, i);
            } else if (j > 0 && pos[j-1] == i+1) {
                /* Match the original reversed two-word slot store. */
                abi_stack_v64n(P_DMOVEM, j, ++i);
            } else
                abi_stack_v64n(P_MOVEM, j+1, i);
        }
        ptr_reg_v64l(P_PUSH, R_SP, R_ABITMP, 0);
    } else {
        /* Load every argument register before any stack compaction.
        ** Move stack-only words bottom-up; AC6 is volatile and cannot
        ** alias any loaded argument or hidden result pointer. */
        for (ac = 0; ac < GCCABI_ARG_REGS; ++ac)
            if (pos[ac] >= 0)
                abi_stack_v64n(P_MOVE, ac+1, pos[ac]);
        dst = extent-1;
        for (i = extent-1; i >= 0; --i) {
            for (j = 0; j < GCCABI_ARG_REGS && pos[j] != i; ++j)
                ;
            if (j != GCCABI_ARG_REGS)
                continue;
            if (dst != i) {
                abi_stack_v64n(P_MOVE, R_ABITMP, i);
                abi_stack_v64n(P_MOVEM, R_ABITMP, dst);
            }
            --dst;
        }
    }
    return ferror(out) ? -1 : 0;
}

/* Tail transfer: reload the external register view from the private
** argument image. No stack compaction is needed at this point. */
static int
asm_abi_tail_v64p(const INT *w)
{
    unsigned INT map = (unsigned INT)w[1];
    int pos[GCCABI_ARG_REGS];
    int i, j;

    if (w[2] < 1 || w[2] > 0777770)
        return -1;
    for (i = 0; i < GCCABI_ARG_REGS; ++i) {
        pos[i] = (int)(map & 0777);
        map >>= 9;
        if (pos[i] > 8)
            return -1;
        if (pos[i])
            for (j = 0; j < i; ++j)
                if (pos[j] == pos[i])
                    return -1;
    }
    if (map)
        return -1;
    for (i = 0; i < GCCABI_ARG_REGS; ++i)
        if (pos[i])
            abi_stack_v64n(P_MOVE, i+1, (int)w[2]+pos[i]-1);
    return ferror(out) ? -1 : 0;
}

static int
asm_mul_v63b(const INT *w)
{
    unsigned int ahi = (unsigned int)w[1], alo = (unsigned int)w[2];
    unsigned int bhi = (unsigned int)w[3], blo = (unsigned int)w[4];
    unsigned int scratch = (unsigned int)w[5];
    char saved[24];

    if (!ahi || ahi > 017 || !alo || alo > 017 ||
        !bhi || bhi > 017 || !blo || blo > 017 || scratch > 017)
        return -1;
    EMIT(
        "\tTRNE\t%o,1\n"
        "\t TLO\t%o,0400000\n", ahi, alo);
    if (scratch) {
        sprintf(saved, "0%o", scratch);
        EMIT("\tMOVE\t%o,0%o\n", scratch, alo);
    } else {
        strcpy(saved, "0(17)");
        EMIT("\tPUSH\t17,%o\n", alo);
    }

    /* First cross product in r1; keep the original blo in ahi after
    ** extracting the modular low word. Second cross product in r2.
    ** Accumulate the cross sum in BLO, not ALO: ALO will be overwritten
    ** by the final product. */
    EMIT(
        "\tMUL\t%o,0%o\n"
        "\tTLZ\t%o,0400000\n"
        "\tTRNE\t%o,1\n"
        "\t TLO\t%o,0400000\n"
        "\tMOVE\t%o,0%o\n"
        "\tMUL\t%o,%s\n"
        "\tTLZ\t%o,0400000\n"
        "\tTRNE\t%o,1\n"
        "\t TLO\t%o,0400000\n"
        "\tADD\t%o,0%o\n",
        ahi, blo, alo, ahi, alo, ahi, blo,
        bhi, saved, blo, bhi, blo, blo, alo);

    /* AHI still holds the original canonical BLO; BHI receives ALO
    ** from the saved word. Both are nonnegative 35-bit values.
    ** Form their product directly in AHI:ALO. Its low word already
    ** has a clear sign bit. The cross sum in BLO affects only AHI.
    ** This avoids two copies and a redundant low-word mask. */
    EMIT(
        "\tMOVE\t%o,%s\n"
        "\tTLZ\t%o,0400000\n"
        "\tMUL\t%o,0%o\n"
        "\tADD\t%o,0%o\n",
        bhi, saved, bhi, ahi, bhi, ahi, blo);
    if (!scratch)
        EMIT("\tSUB\t17,[1,,1]\n");
    return 0;
}

static int
asm_div_v63b(const INT *w)
{
    int is_signed = (int)w[1], wantmod = (int)w[2], lab = (int)w[3];
    unsigned int nhi = (unsigned int)w[4], nlo = (unsigned int)w[5];
    unsigned int dhi = (unsigned int)w[6], dlo = (unsigned int)w[7];
    unsigned int rhi = (unsigned int)w[8], rlo = (unsigned int)w[9];
    unsigned int cnt = (unsigned int)w[10], tmp1 = (unsigned int)w[11];
    unsigned int sgn = (unsigned int)w[12];
    unsigned int qhi = nhi, qlo = nlo;
    int i;

    if ((is_signed != 0 && is_signed != 1) ||
        (wantmod != 0 && wantmod != 1) || lab < 0)
        return -1;
    for (i = 4; i <= 11; ++i)
        if (w[i] <= 0 || w[i] > 017) return -1;
    if (sgn > 017 || (!!sgn != is_signed)) return -1;
    if (is_signed)
        {
        EMIT(
            "\tSETZ\t%o,\n"
            "\tMOVE\t%o,0%o\n"
            "\tLSH\t%o,-043\n"
            "\tANDI\t%o,1\n"
            "\tJUMPE\t%o,%%DIDIV%dN\n"
            "\tMOVN\t%o,0%o\n"
            "\tSKIPE\t%o\n"
            "\tSUBI\t%o,1\n"
            "\tMOVN\t%o,0%o\n"
            "\tAND\t%o,[0377777777777]\n"
            "%%DIDIV%dN:\n",
            sgn,
            sgn, nhi,
            sgn,
            sgn,
            sgn, lab,
            nhi, nhi,
            nlo,
            nhi,
            nlo, nlo,
            nlo,
            lab);

        if (wantmod)
            EMIT(
                "\tMOVE\t%o,0%o\n"
                "\tLSH\t%o,-043\n"
                "\tANDI\t%o,1\n"
                "\tJUMPE\t%o,%%DIDIV%dD\n"
                "\tMOVN\t%o,0%o\n"
                "\tSKIPE\t%o\n"
                "\tSUBI\t%o,1\n"
                "\tMOVN\t%o,0%o\n"
                "\tAND\t%o,[0377777777777]\n"
                "%%DIDIV%dD:\n",
                tmp1, dhi,
                tmp1,
                tmp1,
                tmp1, lab,
                dhi, dhi,
                dlo,
                dhi,
                dlo, dlo,
                dlo,
                lab);
        else
            EMIT(
                "\tMOVE\t%o,0%o\n"
                "\tLSH\t%o,-043\n"
                "\tANDI\t%o,1\n"
                "\tXOR\t%o,0%o\n"
                "\tJUMPE\t%o,%%DIDIV%dD\n"
                "\tMOVN\t%o,0%o\n"
                "\tSKIPE\t%o\n"
                "\tSUBI\t%o,1\n"
                "\tMOVN\t%o,0%o\n"
                "\tAND\t%o,[0377777777777]\n"
                "%%DIDIV%dD:\n",
                tmp1, dhi,
                tmp1,
                tmp1,
                sgn, tmp1,
                tmp1, lab,
                dhi, dhi,
                dlo,
                dhi,
                dlo, dlo,
                dlo,
                lab);
        }

    /* For magnitudes below 2^35, the native signed IDIV is exact.
    ** Reuse the numerator pair (no new scratch or stack words).
    ** The shared sign-restoration tail also handles signed operations. */
    if (nlo == nhi + 1) {
        EMIT(
            "\tJUMPN\t%o,%%DIDIV%dW\n"
            "\tJUMPN\t%o,%%DIDIV%dW\n"
            "\tJUMPE\t%o,%%DIDIV%dW\n"
            "\tMOVE\t%o,0%o\n"
            "\tIDIV\t%o,0%o\n"
            "\tMOVE\t%o,0%o\n"
            "\tSETZ\t%o,\n"
            "\tJRST\t%%DIDIV%dF\n"
            "%%DIDIV%dW:\n",
            nhi, lab, dhi, lab, dlo, lab,
            nhi, nlo, nhi, dlo,
            wantmod ? rlo : qlo, wantmod ? nlo : nhi,
            wantmod ? rhi : qhi,
            lab, lab);
    }

    /* The low word's sign bit after LSH is the carry into the high
    ** word.  Test and clear it in place instead of using a second
    ** scratch AC.  Bias the divisor high word once for unsigned CAM;
    ** subtracting that biased word then toggling bit 35 is equivalent
    ** to subtracting the original word modulo 2^36.  The divisor dies
    ** at the end of the operation. */
    EMIT(
        "\tAND\t%o,[0377777777777]\n"
        "\tAND\t%o,[0377777777777]\n"
        "\tTLC\t%o,0400000\n"
        "\tSETZ\t%o,\n"
        "\tSETZ\t%o,\n"
        "\tMOVEI\t%o,0107\n"
        "%%DIDIV%dL:\n"
        /* Save the next numerator bit and shift high36:low35. */
        "\tMOVE\t%o,0%o\n"
        "\tLSH\t%o,-043\n"
        "\tLSH\t%o,1\n"
        "\tLSH\t%o,1\n"
        "\tSKIPGE\t%o\n"
        "\t IORI\t%o,1\n"
        "\tTLZ\t%o,0400000\n"
        /* Shift the remainder and insert the saved bit. */
        "\tLSH\t%o,1\n"
        "\tLSH\t%o,1\n"
        "\tSKIPGE\t%o\n"
        "\t IORI\t%o,1\n"
        "\tTLZ\t%o,0400000\n"
        "\tIOR\t%o,0%o\n"
        /* Compare unsigned high words, then canonical low words. */
        "\tMOVE\t%o,0%o\n"
        "\tTLC\t%o,0400000\n"
        "\tCAML\t%o,0%o\n"
        "\t JRST\t%%DIDIV%dHC\n"
        "\tJRST\t%%DIDIV%dNS\n"
        "%%DIDIV%dHC:\n"
        "\tCAME\t%o,0%o\n"
        "\t JRST\t%%DIDIV%dSUB\n"
        "\tCAML\t%o,0%o\n"
        "\t JRST\t%%DIDIV%dSUB\n"
        "\tJRST\t%%DIDIV%dNS\n"
        "%%DIDIV%dSUB:\n"
        "\tSUB\t%o,0%o\n"
        "\tJUMPGE\t%o,%%DIDIV%dSB0\n"
        "\tADD\t%o,[0400000000000]\n"
        "\tSUBI\t%o,1\n"
        "%%DIDIV%dSB0:\n"
        "\tSUB\t%o,0%o\n"
        "\tTLC\t%o,0400000\n",
        nlo, dlo, dhi, rhi, rlo, cnt, lab,
        tmp1, nhi, tmp1, nhi, nlo, nlo, nhi, nlo,
        rhi, rlo, rlo, rhi, rlo, rlo, tmp1,
        tmp1, rhi, tmp1, tmp1, dhi, lab, lab, lab,
        tmp1, dhi, lab, rlo, dlo, lab, lab, lab,
        rlo, dlo, rlo, lab, rlo, rhi, lab, rhi, dhi, rhi);
    if (!wantmod) {
        EMIT("\tIORI\t%o,1\n", qlo);
    }
    EMIT(
        "%%DIDIV%dNS:\n\tSOJG\t%o,%%DIDIV%dL\n", lab, cnt, lab);
    if (nlo == nhi + 1) {
        EMIT("%%DIDIV%dF:\n", lab);
    }

    if (is_signed)
        {
        if (wantmod)
            {
            EMIT(
                "\tJUMPE\t%o,%%DIDIV%dMR\n"
                "\tMOVN\t%o,0%o\n"
                "\tSKIPE\t%o\n"
                "\tSUBI\t%o,1\n"
                "\tMOVN\t%o,0%o\n"
                "\tAND\t%o,[0377777777777]\n"
                "%%DIDIV%dMR:\n",
                sgn, lab,
                rhi, rhi,
                rlo,
                rhi,
                rlo, rlo,
                rlo,
                lab);
            }
        else
            {
            EMIT(
                "\tJUMPE\t%o,%%DIDIV%dMQ\n"
                "\tMOVN\t%o,0%o\n"
                "\tSKIPE\t%o\n"
                "\tSUBI\t%o,1\n"
                "\tMOVN\t%o,0%o\n"
                "\tAND\t%o,[0377777777777]\n"
                "%%DIDIV%dMQ:\n",
                sgn, lab,
                qhi, qhi,
                qlo,
                qhi,
                qlo, qlo,
                qlo,
                lab);
            }
        }

    if (wantmod) {
        EMIT(
            "\tMOVE\t%o,0%o\n"
            "\tMOVE\t%o,0%o\n",
            nhi, rhi, nlo, rlo);
    }

    return 0;
}

#undef EMIT

static int
asm_emit_v63b(const INT *w, unsigned int n)
{
    if (!n || n > ASM_MAX_WORDS_V63B) return -1;
    switch (w[0]) {
    case ASM_WIDE_MUL_V63B:
        return n == 6 ? asm_mul_v63b(w) : -1;
    case ASM_WIDE_DIV_V63B:
        return n == 13 ? asm_div_v63b(w) : -1;

    case ASM_NORMALIZE_V63B:
        if (n != 2) return -1;
        return fprintf(out, "\tTLZ\t%o,0400000\n",
            (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_ENCODE_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tTLNE\t%o,0400000\n"
            "\t TLO\t%o,0400000\n",
            (unsigned int)w[1], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_SIGN_TEST_V63B:
        if (n != 2) return -1;
        return fprintf(out, "\tTLNE\t%o,0400000\n",
            (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_SIGN_COPY_V63B:
        if (n != 2) return -1;
        return fprintf(out, "\t TLO\t%o,0400000\n",
            (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_STORE_HIGH_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tMOVEM\t%o,0(%o)\n",
            (unsigned int)w[1], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_STORE_LOW_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tMOVEM\t%o,1(%o)\n",
            (unsigned int)w[1], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_FROM_INT_V63B:
        if (n != 5) return -1;
        if (w[4] < 0 || w[4] > 1) return -1;
        return fprintf(out, "\tMOVE\t%o,0%o\n"
            "\tMOVE\t%o,0%o\n"
            "\t%s\t%o,-043\n"
            "\tAND\t%o,[0377777777777]\n",
            (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[3], (unsigned int)w[2],
            (w[4] ? "LSH" : "ASH"), (unsigned int)w[3], (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_COMPARE_PUSH_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tPUSH\t17,%o\n"
            "\tPUSH\t17,%o\n",
            (unsigned int)w[1], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_NEG_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tMOVN\t%o,%o\n"
            "\tSKIPE\t%o\n"
            "\tSUBI\t%o,1\n"
            "\tMOVN\t%o,%o\n"
            "\tAND\t%o,[0377777777777]\n",
            (unsigned int)w[1], (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[1],
            (unsigned int)w[2], (unsigned int)w[2], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_BITWISE_V63B:
        if (n != 6) return -1;
        if (w[1] < 0 || w[1] > 2) return -1;
        return fprintf(out, "\t%s\t%o,%o\n"
            "\t%s\t%o,%o\n",
            (w[1] == 0 ? "AND" : w[1] == 1 ? "IOR" : "XOR"), (unsigned int)w[2],
            (unsigned int)w[3], (w[1] == 0 ? "AND" : w[1] == 1 ? "IOR" : "XOR"),
            (unsigned int)w[4], (unsigned int)w[5]) < 0 ? -1 : 0;
    case ASM_COMPL_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tSETCA\t%o,\n"
            "\tSETCA\t%o,\n"
            "\tTLZ\t%o,0400000\n",
            (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_SHIFT_PRE_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tTRNE\t%o,1\n"
            "\t TLO\t%o,0400000\n"
            "\tLSH\t%o,-1\n",
            (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_SHIFT_SIGNED_POST_V63B:
        if (n != 2) return -1;
        return fprintf(out, "\tAND\t%o,[0377777777777]\n",
            (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_SHIFT_LOGICAL_POST_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tLSH\t%o,1\n"
            "\tJUMPGE\t%o,.+2\n"
            "\t TRO\t%o,1\n"
            "\tAND\t%o,[0377777777777]\n",
            (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[1],
            (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_COMPARE_BIAS_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tMOVE\t%o,%o\n"
            "\tTLC\t%o,0400000\n",
            (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_COMPARE_RELOAD_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tMOVE\t%o,37777777777(17)\n"
            "\tMOVE\t%o,0(17)\n",
            (unsigned int)w[1], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_STORE_RELOAD_DOUBLE_V63B:
        if (n != 4) return -1;
        return fprintf(out, "\tDMOVE\t%o,-1(17)\n"
            "\tSUB\t17,[2,,2]\n"
            "\tTLNE\t%o,0400000\n"
            "\t TLO\t%o,0400000\n"
            "\tDMOVEM\t%o,0(%o)\n"
            "\tTLZ\t%o,0400000\n",
            (unsigned int)w[1], (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[1],
            (unsigned int)w[3], (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_STORE_RELOAD_SCALAR_V63B:
        if (n != 4) return -1;
        return fprintf(out, "\tMOVE\t%o,-1(17)\n"
            "\tMOVE\t%o,0(17)\n"
            "\tSUB\t17,[2,,2]\n"
            "\tTLNE\t%o,0400000\n"
            "\t TLO\t%o,0400000\n"
            "\tMOVEM\t%o,0(%o)\n"
            "\tMOVEM\t%o,1(%o)\n"
            "\tTLZ\t%o,0400000\n",
            (unsigned int)w[1], (unsigned int)w[2], (unsigned int)w[1], (unsigned int)w[2],
            (unsigned int)w[1], (unsigned int)w[3], (unsigned int)w[2], (unsigned int)w[3],
            (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_MASK_LOW_V63B:
        if (n != 4) return -1;
        return fprintf(out, "\tSETZ\t%o,\n"
            "\tAND\t%o,[%lo]\n",
            (unsigned int)w[1], (unsigned int)w[2],
            (unsigned long)((unsigned INT)w[3] & 0777777777777)) < 0 ? -1 : 0;
    case ASM_DIV_HIGH_UNSIGNED_V63B:
        /* For sh >= 35, the original low35 contributes no quotient
        ** bits. Transfer the high36, then split at the canonical
        ** low35 boundary. LSHC would shift across a 36-bit low word. */
        if (n != 4 || w[2] < 35 || w[2] > 70) return -1;
        if (w[2] == 35)
            return fprintf(out, "\tMOVE\t%o,%o\n"
                "\tSETZ\t%o,\n"
                "\tTLZE\t%o,400000\n"
                "\t MOVEI\t%o,1\n",
                (unsigned int)w[3], (unsigned int)w[1],
                (unsigned int)w[1], (unsigned int)w[3],
                (unsigned int)w[1]) < 0 ? -1 : 0;
        return fprintf(out, "\tMOVE\t%o,%o\n"
            "\tLSH\t%o,-%o\n"
            "\tSETZ\t%o,\n",
            (unsigned int)w[3], (unsigned int)w[1],
            (unsigned int)w[3], (unsigned int)(w[2]-35),
            (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_ZERO_HIGH_V63B:
        if (n != 2) return -1;
        return fprintf(out, "\tSETZ\t%o,\n",
            (unsigned int)w[1]) < 0 ? -1 : 0;
    case ASM_MASK_HIGH_V63B:
        if (n != 3) return -1;
        return fprintf(out, "\tAND\t%o,[%lo]\n",
            (unsigned int)w[1], (unsigned long)((unsigned INT)w[2] & 0777777777777)) < 0 ? -1 : 0;
    case ASM_DIV_HIGH_SIGNED_V63B:
        if (n != 6) return -1;
        return fprintf(out, "\tJUMPGE\t%o,%%DIWP%d\n"
            "\tADD\t%o,[0377777777777]\n"
            "\tTLZE\t%o,400000\n"
            "\t ADDI\t%o,1\n"
            "\tADD\t%o,[%lo]\n"
            "%%DIWP%d:\n"
            "\tASHC\t%o,-%o\n"
            "\tAND\t%o,[0377777777777]\n",
            (unsigned int)w[1], (int)w[2], (unsigned int)w[3], (unsigned int)w[3],
            (unsigned int)w[1], (unsigned int)w[1],
            (unsigned long)((unsigned INT)w[4] & 0777777777777), (int)w[2], (unsigned int)w[1],
            (unsigned int)w[5], (unsigned int)w[3]) < 0 ? -1 : 0;
    case ASM_MOD_HIGH_SIGNED_V63B:
        if (n != 5) return -1;
        return fprintf(out, "\tJUMPGE\t%o,%%DIWM%dP\n"
            "\tMOVN\t%o,%o\n"
            "\tSKIPE\t%o\n"
            "\t SUBI\t%o,1\n"
            "\tMOVN\t%o,%o\n"
            "\tAND\t%o,[0377777777777]\n"
            "\tAND\t%o,[%lo]\n"
            "\tMOVN\t%o,%o\n"
            "\tSKIPE\t%o\n"
            "\t SUBI\t%o,1\n"
            "\tMOVN\t%o,%o\n"
            "\tAND\t%o,[0377777777777]\n"
            "\tJRST\t%%DIWM%dD\n"
            "%%DIWM%dP:\n"
            "\tAND\t%o,[%lo]\n"
            "%%DIWM%dD:\n",
            (unsigned int)w[1], (int)w[2], (unsigned int)w[1], (unsigned int)w[1],
            (unsigned int)w[3], (unsigned int)w[1], (unsigned int)w[3], (unsigned int)w[3],
            (unsigned int)w[3], (unsigned int)w[1],
            (unsigned long)((unsigned INT)w[4] & 0777777777777),
            (unsigned int)w[1], (unsigned int)w[1],
            (unsigned int)w[3], (unsigned int)w[1],
            (unsigned int)w[3], (unsigned int)w[3], (unsigned int)w[3],
            (int)w[2], (int)w[2], (unsigned int)w[1],
            (unsigned long)((unsigned INT)w[4] & 0777777777777), (int)w[2]) < 0 ? -1 : 0;
    case ASM_MOD_LOW_SIGNED_V63B:
        if (n != 5) return -1;
        return fprintf(out, "\tJUMPGE\t%o,%%DIM2%dP\n"
            "\tMOVN\t%o,%o\n"
            "\tSKIPE\t%o\n"
            "\t SUBI\t%o,1\n"
            "\tMOVN\t%o,%o\n"
            "\tAND\t%o,[0377777777777]\n"
            "\tSETZ\t%o,\n"
            "\tAND\t%o,[%lo]\n"
            "\tSKIPE\t%o\n"
            "\t SETO\t%o,\n"
            "\tMOVN\t%o,%o\n"
            "\tAND\t%o,[0377777777777]\n"
            "\tJRST\t%%DIM2%dD\n"
            "%%DIM2%dP:\n"
            "\tSETZ\t%o,\n"
            "\tAND\t%o,[%lo]\n"
            "%%DIM2%dD:\n",
            (unsigned int)w[1], (int)w[2], (unsigned int)w[1], (unsigned int)w[1],
            (unsigned int)w[3], (unsigned int)w[1], (unsigned int)w[3], (unsigned int)w[3],
            (unsigned int)w[3], (unsigned int)w[1], (unsigned int)w[3],
            (unsigned long)((unsigned INT)w[4] & 0777777777777), (unsigned int)w[3],
            (unsigned int)w[1], (unsigned int)w[3], (unsigned int)w[3], (unsigned int)w[3],
            (int)w[2], (int)w[2], (unsigned int)w[1], (unsigned int)w[3],
            (unsigned long)((unsigned INT)w[4] & 0777777777777), (int)w[2]) < 0 ? -1 : 0;
    case ASM_DIV_LOW_SIGNED_V63B:
        if (n != 6) return -1;
        return fprintf(out, "\tJUMPGE\t%o,%%DIP2%d\n"
            "\tADD\t%o,[%lo]\n"
            "\tTLZE\t%o,400000\n"
            "\t ADDI\t%o,1\n"
            "%%DIP2%d:\n"
            "\tASHC\t%o,-%o\n"
            "\tAND\t%o,[0377777777777]\n",
            (unsigned int)w[1], (int)w[2], (unsigned int)w[3],
            (unsigned long)((unsigned INT)w[4] & 0777777777777), (unsigned int)w[3],
            (unsigned int)w[1], (int)w[2], (unsigned int)w[1], (unsigned int)w[5],
            (unsigned int)w[3]) < 0 ? -1 : 0;
    case ASM_INC_V63B:
        if (n != 4) return -1;
        return fprintf(out, "\tADDI\t%o,1\n"
            "\tJUMPGE\t%o,%%DIINC%d\n"
            "\tAND\t%o,[0377777777777]\n"
            "\tADDI\t%o,1\n"
            "%%DIINC%d:\n",
            (unsigned int)w[1], (unsigned int)w[1], (int)w[2], (unsigned int)w[1],
            (unsigned int)w[3], (int)w[2]) < 0 ? -1 : 0;
    case ASM_POWER2_V67A:
        {
        INT args[6];
        int sh, uns, mod;
        /* These are resolved ACs, a nonzero exponent and a local label.
        ** Reject noncanonical flags and out-of-range operands before
        ** emitting anything. No type or virtual-register state is needed. */
        if (n != 6 || w[1] < 1 || w[1] > R_MAXREG ||
            w[2] < 1 || w[2] > R_MAXREG || w[1] == w[2] ||
            w[3] < 1 || w[3] > 70 || w[4] < 0 ||
            w[4] > INT_MAX || w[5] < 0 || w[5] > 3)
            return -1;
        sh = (int)w[3];
        uns = !!(w[5] & POWER2_UNSIGNED_V67A);
        mod = !!(w[5] & POWER2_MOD_V67A);
        if (uns && (sh < 35 || w[4])) return -1;
        args[1] = w[1];
        if (uns) {
            if (!mod) {
                args[0] = ASM_DIV_HIGH_UNSIGNED_V63B;
                args[2] = sh;
                args[3] = w[2];
                return asm_emit_v63b(args, 4);
            }
            if (sh == 35) {
                args[0] = ASM_ZERO_HIGH_V63B;
                return asm_emit_v63b(args, 2);
            }
            args[0] = ASM_MASK_HIGH_V63B;
            args[2] = ((unsigned INT)1 << (sh - 35)) - 1;
            return asm_emit_v63b(args, 3);
        }
        args[0] = sh >= 35
            ? (mod ? ASM_MOD_HIGH_SIGNED_V63B : ASM_DIV_HIGH_SIGNED_V63B)
            : (mod ? ASM_MOD_LOW_SIGNED_V63B : ASM_DIV_LOW_SIGNED_V63B);
        args[2] = w[4];
        args[3] = w[2];
        args[4] = ((unsigned INT)1 << (sh >= 35 ? sh - 35 : sh)) - 1;
        args[5] = sh;
        return asm_emit_v63b(args, mod ? 5 : 6);
        }
    case ASM_STORE_PAIR_V67A:
        if (n != 4 || w[1] < 1 || w[1] > R_MAXREG ||
            w[2] < 1 || w[2] > R_MAXREG ||
            w[3] < 1 || w[3] > R_MAXREG ||
            w[1] == w[2] || w[1] == w[3] || w[2] == w[3])
            return -1;
        return fprintf(out, "\tTLNE\t%o,0400000\n"
            "\t TLO\t%o,0400000\n"
            "\tMOVEM\t%o,0(%o)\n"
            "\tMOVEM\t%o,1(%o)\n"
            "\tTLZ\t%o,0400000\n",
            (unsigned int)w[1], (unsigned int)w[2],
            (unsigned int)w[1], (unsigned int)w[3],
            (unsigned int)w[2], (unsigned int)w[3],
            (unsigned int)w[2]) < 0 ? -1 : 0;
    case ASM_FRAME_SAVE_V66W:
    case ASM_FRAME_RESTORE_V66W:
        return asm_frame_v66w(w, n);
    case ASM_BYTEPTR_MINUS_V66V:
        if (n != 4) return -1;
        return asm_byteptr_minus_v66v(w);
    case ASM_ABI_TAIL_V64P:
        if (n != 3) return -1;
        return asm_abi_tail_v64p(w);
    case ASM_ABI_ENTRY_V64N:
    case ASM_ABI_CALL_V64N:
        if (n != 3) return -1;
        return asm_abi_restack_v64n(w);
    case ASM_PTRADJUST_V64L:
    case ASM_PTRSUB_V64L:
        if (n != 8) return -1;
        return asm_ptrarith_v64l(w);
    case ASM_PTRCAST_V64K:
        if (n != 6) return -1;
        return asm_ptrcast_v64k(w);
    case ASM_DEC_V63B:
        if (n != 4) return -1;
        return fprintf(out, "\tSUBI\t%o,1\n"
            "\tJUMPGE\t%o,%%DIDEC%d\n"
            "\tADD\t%o,[0400000000000]\n"
            "\tSUBI\t%o,1\n"
            "%%DIDEC%d:\n",
            (unsigned int)w[1], (unsigned int)w[1], (int)w[2], (unsigned int)w[1],
            (unsigned int)w[3], (int)w[2]) < 0 ? -1 : 0;
    default:
        return -1;
    }
}
#endif
#endif
