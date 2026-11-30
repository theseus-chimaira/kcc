/* Finalized-block rewrites. The caller supplies a bounded window.
** No allocator state or label manipulation is permitted here.
**
** Liveness is deliberately conservative: all ACs are live on exit
** unless a caller has proved a narrower live-out mask. A local kill
** is useful only before an intervening read or control-flow barrier.
** Unknown operations and addresses which can alias AC memory are
** barriers, not evidence that a temporary is dead.
*/
#ifndef CCLATE_V63I_H
#define CCLATE_V63I_H

#define LATE_ALL_LIVE_V63I 0177777U
/* Production consumers use linear indexing. Historical ring matcher
** fixtures may use circular indexing. */
#ifndef LATE_AT
#define LATE_AT(b,i) (&(b)[(i) & (MAXCODE-1)])
#endif

#include "ccjrst-v65n.h"

/* Final identities and direct branch fusions also see overflow slots.
** Preserve physical skip targets, even when the operand is an identity. */
static void
late_cleanup_v65n(PCODE *buf, int first, int end)
{
    PCODE *p, *prev = NULL;
    int i;
    for (i = first; i < end; ++i) {
        p = LATE_AT(buf,i);
        if (p->Pop == P_NOP) continue;
        if (!prevskips(p) &&
            (((p->Pop == P_MOVE || p->Pop == P_DMOVE) &&
              p->Ptype == PTA_REGIS && p->Preg == p->Pr2) ||
             ((p->Pop == P_ADD || p->Pop == P_SUB ||
               p->Pop == P_IOR || p->Pop == P_XOR) &&
              p->Ptype == PTV_IMMED && p->Pvalue == 0))) {
            p->Pop = P_NOP;
            continue;
        }
        if (jrst_pair_v65n(prev,p)) prev->Pop = P_NOP;
        prev = p;
    }
}

/* A known ordinary instruction is a predecessor proof; simulated
** PCODE may contain internal branches or skip chains. */
static int
late_trna_prefix_v65m(PCODE *p)
{
    if (!p) return 0;
    switch (p->Pop) {
    case P_MOVE: case P_MOVEM: case P_SETZ: case P_SETO:
    case P_ADD: case P_SUB: case P_AND: case P_IOR: case P_XOR:
        return 1;
    default:
        return 0;
    }
}

/* A finalized TRNA with no incoming skip makes its next machine
** word unreachable. Remove both words, not the allocator's former
** TRNA/JRST/MOVE -> SKIPA/JRST successor rewrite. Only explicitly
** single-word forms are accepted; a simulated operation is not a
** machine instruction. No labels can enter the interior of a window.
** Preserve an unknown incoming edge at the start of each window. */
static void
late_trna_v65m(PCODE *buf, int first, int end)
{
    PCODE *p, *q, *prev = NULL;
    int i, j, mode, op;

    for (i = first; i < end; ++i) {
        p = LATE_AT(buf, i);
        if (p->Pop == P_NOP) continue;
        if (late_trna_prefix_v65m(prev) && !prevskips(p) &&
            p->Pop == P_TRN+POF_ISSKIP+POS_SKPA &&
            (p->Ptype == PTA_ONEREG ||
             (p->Ptype == PTA_RCONST && p->Pvalue >= 0 &&
              p->Pvalue <= 0777777L))) {
            for (j = i+1; j < end; ++j)
                if (LATE_AT(buf,j)->Pop != P_NOP) break;
            if (j < end) {
                q = LATE_AT(buf,j);
                mode = q->Ptype & ~PTF_SKIPPED;
                op = q->Pop & POF_OPCODE;
                if (prevskips(q) &&
                    (mode == PTA_MINDEXED || mode == PTA_REGIS ||
                     mode == PTA_ONEREG) &&
                    (q->Pop == P_JRST || q->Pop == P_POPJ ||
                     (q->Pop == (op+POF_ISSKIP+POS_SKPA) &&
                      (op == P_SKIP || op == P_AOS || op == P_SOS)))) {
                    /* A skipped skip cannot control its successor.
                    ** Only clear that flag within this window. */
                    if (isskip(q->Pop)) {
                        int k;
                        for (k = j+1; k < end; ++k)
                            if (LATE_AT(buf,k)->Pop != P_NOP) break;
                        if (k == end || !prevskips(LATE_AT(buf,k))) {
                            prev = p;
                            continue;
                        }
                        clrskip(LATE_AT(buf,k));
                    }
                    p->Pop = q->Pop = P_NOP;
                    i = j;
                    continue;
                }
            }
        }
        prev = p;
    }
}

/* A normal C return observes the declared result ACs, all preserved
** ACs, AC0 (conservatively), and SP. Never infer this from bare POPJ,
** an indirect return or an interrupt exit. A skipped return also has
** a fall-through edge, so it cannot establish a dead value. */
static int
late_return_dead_v65q(PCODE *p, int reg)
{
    return p->Pop == P_POPJ && p->Ptype == PTA_ONEREG &&
        p->Preg == R_SP && p->Pvalue >= 1 &&
        p->Pvalue <= GCCABI_RET_REGS && reg > p->Pvalue &&
        reg <= R_MAX_NOPRESERVE;
}

#include "cclate-return-v65q.h"

/* Recognize only operations whose AC effects are independent of target
** expansion. An unconditional overwrite proves death; a skip, call,
** jump, unknown operation or indirect address never proves it. */
static int
late_dead_v63i(PCODE *buf, int first, int end, int reg, unsigned liveout)
{
    PCODE *p;
    int mode, op, kill, conditional, skipped = 0;

    if (reg < 1 || reg > R_MAXREG)
        return 0;
    for (; first < end; ++first) {
        p = LATE_AT(buf, first);
        if (p->Pop == P_NOP)
            continue;
        op = p->Pop & POF_OPCODE;
        if ((p->Ptype & PTF_IND) || (p->Pop & POF_BOTH))
            return 0;
        if (p->Pop != op &&
            !(isskip(p->Pop) && (op == P_TRN || op == P_TLN ||
                op == P_CAI || op == P_CAM ||
                (p->Pop == P_TDZ+POF_ISSKIP+POS_SKPA &&
                 (p->Ptype & ~PTF_SKIPPED) == PTA_REGIS &&
                 p->Preg == p->Pr2))))
            return 0;
        conditional = skipped || prevskips(p);
        skipped = isskip(p->Pop);
        if (p->Pop == P_POPJ)
            return !conditional && late_return_dead_v65q(p, reg);
        mode = p->Ptype & ~PTF_SKIPPED;
        kill = 0;
        switch (op) {
        case P_MOVE: case P_MOVN: case P_MOVS: case P_HRRZ:
        case P_HRLZ: case P_HLLZ: case P_SETCM:
        case P_SETZ: case P_SETO:
            kill = 1;
            break;
        case P_ADD: case P_SUB: case P_AND: case P_IOR:
        case P_XOR: case P_IMUL: case P_LSH: case P_ASH:
        case P_TLZ: case P_TRZ: case P_TLO: case P_TRO:
        case P_TRN: case P_TLN: case P_CAI: case P_CAM: case P_TDZ:
            if (p->Preg == reg) return 0;
            break;
        default:
            return 0;
        }
        switch (mode) {
        case PTA_REGIS:
            if (p->Pr2 == reg) return 0;
            break;
        case PTV_IMMED: case PTA_ONEREG:
            break;
        case PTA_RCONST:
            /* Ordinary memory constants below 020 are AC addresses;
            ** shift and test immediates do not reference memory. */
            if (op != P_LSH && op != P_ASH && op != P_TLZ &&
                op != P_TRZ && op != P_TLO && op != P_TRO &&
                (p->Pvalue == reg || p->Pvalue < 0 ||
                 p->Pvalue > 0777777L))
                return 0;
            break;
        case PTA_MINDEXED:
            if (p->Pindex == reg ||
                (p->Pindex && p->Pindex != R_SP) ||
                (!p->Pptr && !p->Pindex &&
                 (p->Poffset < NREGS || p->Poffset > 0777777L)))
                return 0;
            break;
        default:
            return 0;
        }
        if (kill && !conditional && p->Preg == reg)
            return 1;
    }
    return !skipped && !(liveout & (1U << reg));
}

/* The exact narrow signed-extension idiom is idempotent and can
** be emitted as LSH/ASH. Check the masks as well as all three
** skip slots; arbitrary TRNE/TDOA/AND sequences are not equivalent. */
static int
late_sign_v63i(PCODE *a, PCODE *b, PCODE *c)
{
    INT sign;

    if (a->Pop != P_TRN+POF_ISSKIP+POS_SKPE ||
        b->Pop != P_TRO+POF_ISSKIP+POS_SKPA ||
        c->Pop != P_AND ||
        a->Ptype != PTA_RCONST ||
        b->Ptype != (PTA_RCONST | PTF_SKIPPED) ||
        c->Ptype != (PTV_IMMED | PTF_SKIPPED) ||
        a->Preg != b->Preg || a->Preg != c->Preg)
        return 0;
    sign = a->Pvalue;
    if (sign <= 0 || sign > 0400000L || (sign & (sign-1)) ||
        b->Pvalue != -(sign << 1) ||
        c->Pvalue != (sign << 1)-1)
        return 0;
    return 1;
}

/* Remaining local address and copy rewrites. */
#include "cclate-v63j.h"

/* Return the number of consumed slots, or zero to try the pair pass. */
static int
late_local_v63i(PCODE *buf, int i, int end, unsigned liveout)
{
    PCODE *p = LATE_AT(buf, i);
    PCODE *q = LATE_AT(buf, i+1);
    PCODE *a, *b, *c;
    int reg, shift, op;
    INT sign;

    if (i+5 < end && late_sign_v63i(p, q, LATE_AT(buf, i+2))) {
        a = LATE_AT(buf, i+3);
        b = LATE_AT(buf, i+4);
        c = LATE_AT(buf, i+5);
        if (late_sign_v63i(a, b, c) && a->Preg == p->Preg &&
            a->Pvalue == p->Pvalue) {
            a->Pop = b->Pop = c->Pop = P_NOP;
        }
    }

    if (i+3 < end && p->Pop == P_MOVE && p->Ptype == PTA_REGIS &&
        q->Preg == p->Preg &&
        late_sign_v63i(q, LATE_AT(buf, i+2), LATE_AT(buf, i+3))) {
        sign = q->Pvalue;
        shift = 35;
        while (sign > 1) {
            sign >>= 1;
            --shift;
        }
        q->Pop = P_LSH;
        q->Pvalue = shift;
        a = LATE_AT(buf, i+2);
        a->Pop = P_ASH;
        a->Ptype = PTA_RCONST;
        a->Pvalue = -shift;
        LATE_AT(buf, i+3)->Pop = P_NOP;
        return 4;
    }

    if (prevskips(p) || prevskips(q))
        return 0;

    /* Only plain arithmetic/logical ops may substitute an E operand.
    ** In particular a BOTH form would overwrite the new source AC. */
    reg = p->Preg;
    if ((op = late_address_v63j(buf, i, end, liveout)) != 0)
        return op;
    if (p->Pop == P_MOVE && q->Ptype == PTA_REGIS &&
        q->Pr2 == reg && q->Preg != reg &&
        (p->Ptype == PTA_REGIS || p->Ptype == PTV_IMMED)) {
        op = q->Pop;
        if ((op == P_ADD || op == P_SUB || op == P_IMUL ||
            op == P_AND || op == P_IOR || op == P_XOR) &&
            late_dead_v63i(buf, i+2, end, reg, liveout)) {
            if (p->Ptype == PTA_REGIS)
                q->Pr2 = p->Pr2;
            else {
                q->Ptype = PTV_IMMED;
                q->Pvalue = p->Pvalue;
            }
            p->Pop = P_NOP;
            return 2;
        }
    }

    /* A complement can consume the original memory operand directly.
    ** The temporary may be the complement destination itself. */
    if (p->Pop == P_MOVE && q->Pop == P_SETCM &&
        q->Ptype == PTA_REGIS && q->Pr2 == reg &&
        ((p->Ptype & PTF_ADRMODE) == PTA_MINDEXED ||
         (p->Ptype & PTF_ADRMODE) == PTA_RCONST) &&
        (q->Preg == reg || late_dead_v63i(buf, i+2, end, reg, liveout))) {
        q->Ptype = p->Ptype;
        q->Pptr = p->Pptr;
        q->Poffset = p->Poffset;
        q->Pindex = p->Pindex;
        q->Pbsize = p->Pbsize;
        p->Pop = P_NOP;
        return 2;
    }

    /* AOS/SOS can return directly to the new destination only if the
    ** old AC is not observable afterwards. AC0 discards the result. */
    if ((p->Pop == P_AOS || p->Pop == P_SOS) && reg &&
        q->Pop == P_MOVE && q->Ptype == PTA_REGIS && q->Pr2 == reg &&
        q->Preg && (q->Preg == reg ||
            late_dead_v63i(buf, i+2, end, reg, liveout))) {
        p->Preg = q->Preg;
        q->Pop = P_NOP;
        return 2;
    }

    /* A register store can use the original source only if the
    ** destination EA does not use the removed temporary. */
    if (p->Pop == P_MOVE && p->Ptype == PTA_REGIS &&
        q->Pop == P_MOVEM && q->Preg == reg &&
        q->Ptype == PTA_MINDEXED && q->Pindex != reg &&
        (q->Pptr || q->Pindex == R_SP || q->Poffset >= NREGS) &&
        late_dead_v63i(buf, i+2, end, reg, liveout)) {
        q->Preg = p->Pr2;
        p->Pop = P_NOP;
        return 2;
    }
    return 0;
}

static void
late_block_v63i(PCODE *buf, int first, int end, unsigned liveout)
{
    int i, n;

    late_cleanup_v65n(buf, first, end);
    late_trna_v65m(buf, first, end);
    late_returns_v65q(buf, first, end);
    for (i = first; i+1 < end; ) {
        n = late_local_v63i(buf, i, end, liveout);
        if (!n)
            n = late_pair_v63h(LATE_AT(buf,i), LATE_AT(buf,i+1)) ? 2 : 1;
        i += n;
    }
}
#undef LATE_AT
#endif
