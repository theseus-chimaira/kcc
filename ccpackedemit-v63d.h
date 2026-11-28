/* Final packed aggregate operations. All ACs have been allocated and
 * the ordinary PCODE buffer has been drained before these records.
 * The pointer addresses the first byte (not the byte before it).
 */
#ifndef CC_PACKED_EMIT_V63D_H
#define CC_PACKED_EMIT_V63D_H

#define PACKED_COPY_V63D 1
#define PACKED_RETURN_V63D 2
#define PACKED_BITCOPY_V63D 3
#define PACKED_RECORD_WORDS_V63D 8

#if !KCC_PHASE_GEN
extern void realcode(PCODE *);

static void
packed_reg_v63d(int op, int ac, int ea)
{
    PCODE p;

    p.Ptype = PTA_REGIS;
    p.Pop = op;
    p.Preg = ac;
    p.Pr2 = ea;
    realcode(&p);
}

static void
packed_shift_v63d(int ac, int count)
{
    PCODE p;

    p.Ptype = PTA_RCONST;
    p.Pop = P_LSH;
    p.Preg = ac;
    p.Pvalue = count;
    realcode(&p);
}

/* Read and replace only the requested bits of each containing byte. */
static void
packed_mask_v63d(int ac, INT mask)
{
    PCODE p;

    p.Ptype = PTV_IMMED;
    p.Pop = P_AND;
    p.Preg = ac;
    p.Pvalue = mask;
    realcode(&p);
}

static int
packed_bitcopy_v63d(const INT *w)
{
    int dst, src, sv, dv, ds, ss, take, sh;
    INT bits, mask;

    if (w[4] < 1 || w[4] > 0777777L * 9 ||
        w[5] < 1 || w[5] > 016 ||
        w[6] < 0 || w[6] > 8 || w[7] < 0 || w[7] > 8 ||
        w[1] == w[2] || w[1] == w[3] || w[2] == w[3] ||
        w[5] == w[1] || w[5] == w[2] || w[5] == w[3])
        return -1;
    dst = (int)w[1];
    src = (int)w[2];
    sv = (int)w[3];
    bits = w[4];
    dv = (int)w[5];
    ds = (int)w[6];
    ss = (int)w[7];

    while (bits) {
        take = 9 - ss;
        if (take > 9 - ds) take = 9 - ds;
        if (take > bits) take = (int)bits;
        packed_reg_v63d(P_LDB, sv, src);
        if (take == 9) {
            packed_reg_v63d(P_DPB, sv, dst);
        } else {
            sh = 9 - ss - take;
            if (sh) packed_shift_v63d(sv, -sh);
            mask = ((INT)1 << take) - 1;
            packed_mask_v63d(sv, mask);
            sh = 9 - ds - take;
            packed_reg_v63d(P_LDB, dv, dst);
            packed_mask_v63d(dv, 0777L ^ (mask << sh));
            if (sh) packed_shift_v63d(sv, sh);
            packed_reg_v63d(P_IOR, dv, sv);
            packed_reg_v63d(P_DPB, dv, dst);
        }
        bits -= take;
        ss += take;
        ds += take;
        if (bits && ss == 9) {
            packed_reg_v63d(P_IBP, 0, src);
            ss = 0;
        }
        if (bits && ds == 9) {
            packed_reg_v63d(P_IBP, 0, dst);
            ds = 0;
        }
    }
    return ferror(out) ? -1 : 0;
}

#endif
#include "ccpackedscalar-v63e.h"
#if !KCC_PHASE_GEN
static int
packed_emit_v63d(const INT *w)
{
    int src, dst, tmp, bytes, pad, i, ac, used;

    if (w[0] >= PACKED_LOAD_V63E)
        return packed_scalar_v63e(w);

    /* Validate before narrowing INT or emitting any instructions. */
    if (w[1] < 1 || w[1] > 016 || w[2] < 1 || w[2] > 016 ||
        w[3] < 1 || w[3] > 016)
        return -1;
    if (w[0] == PACKED_BITCOPY_V63D)
        return packed_bitcopy_v63d(w);
    if (w[4] < 1 || w[4] > 0777777 || w[6] || w[7] ||
        w[5] < 0 || w[5] > 3)
        return -1;
    dst = (int)w[1];
    src = (int)w[2];
    tmp = (int)w[3];
    bytes = (int)w[4];
    pad = (int)w[5];

    if (w[0] == PACKED_COPY_V63D) {
        if (dst == src || dst == tmp || src == tmp)
            return -1;
        packed_reg_v63d(P_LDB, tmp, src);
        packed_reg_v63d(P_DPB, tmp, dst);
        for (i = 1; i < bytes; ++i) {
            /* Increment and access exactly the next byte. Neither
             * pointer advances past the copied object. */
            packed_reg_v63d(P_ILDB, tmp, src);
            packed_reg_v63d(P_IDPB, tmp, dst);
        }
        /* Only ABI-owned padded storage may request this tail. */
        if (pad) {
            packed_reg_v63d(P_SETZ, tmp, 0);
            for (i = 0; i < pad; ++i)
                packed_reg_v63d(P_IDPB, tmp, dst);
        }
        return ferror(out) ? -1 : 0;
    }

    /* Return a raw aggregate image in AC1..AC4. Pack only real
     * source bytes; shift the partial final word to the high end. */
    if (w[0] != PACKED_RETURN_V63D || dst != 1 || pad ||
        bytes <= 8 || bytes > 16 || src <= 4 || tmp <= 4 ||
        src == tmp)
        return -1;
    for (i = 0; i < bytes; ) {
        ac = 1 + i / 4;
        packed_reg_v63d(i ? P_ILDB : P_LDB, ac, src);
        ++i;
        used = 1;
        while (used < 4 && i < bytes) {
            packed_shift_v63d(ac, 9);
            packed_reg_v63d(P_ILDB, tmp, src);
            packed_reg_v63d(P_IOR, ac, tmp);
            ++i;
            ++used;
        }
        if (used < 4)
            packed_shift_v63d(ac, (4 - used) * 9);
    }
    return ferror(out) ? -1 : 0;
}
#endif
#endif
