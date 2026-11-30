/* Included by cclate-v63i.h after the common liveness proof.
** These folds never remove a live accumulator value. They use exact
** PCODE address modes, not assembler syntax or allocator state. */
#ifndef CCLATE_V63J_H
#define CCLATE_V63J_H

static int
late_address_v63j(PCODE *buf, int i, int end, unsigned liveout)
{
    PCODE *p = LATE_AT(buf, i), *q = LATE_AT(buf, i+1);
    PCODE *r = i+2 < end ? LATE_AT(buf, i+2) : NULL;
    PCODE *s;
    int t = p->Preg, src = p->Pr2;
    INT delta;

    /* AC0 is not an index register. Do not remove changes to the
    ** stack pointer, reserved scratch or preserved machine state. */
    if (t < 1 || t > R_MAXREG)
        return 0;

    /* MOVE T,S ; TRNx T,M. The test itself is unchanged apart
    ** from its AC. Its skipped successor must not prove a kill. */
    if (p->Pop == P_MOVE && p->Ptype == PTA_REGIS &&
        ((q->Pop & POF_OPCODE) == P_TRN ||
         (q->Pop & POF_OPCODE) == P_TLN) &&
        !(q->Pop & POF_BOTH) && q->Ptype == PTA_RCONST &&
        q->Preg == t &&
        late_dead_v63i(buf, i+2, end, t, liveout)) {
        q->Preg = src;
        p->Pop = P_NOP;
        return 2;
    }

    /* MOVE T,S ; ANDI T,M ; CAIx T,0. Keep the skip in its
    ** original slot: the last slot may control the next flush. */
    if (r && p->Pop == P_MOVE && p->Ptype == PTA_REGIS &&
        q->Pop == P_AND && q->Ptype == PTV_IMMED && q->Preg == t &&
        r->Preg == t && r->Ptype == PTA_RCONST && !r->Pvalue &&
        (r->Pop == P_CAI+POF_ISSKIP+POS_SKPE ||
         r->Pop == P_CAI+POF_ISSKIP+POS_SKPN) &&
        late_dead_v63i(buf, i+3, end, t, liveout)) {
        r->Pop ^= P_CAI ^ P_TRN;
        r->Preg = src;
        r->Pvalue = q->Pvalue;
        p->Pop = q->Pop = P_NOP;
        return 3;
    }

    /* Constant displacement is folded only when the modified index
    ** is overwritten by the load or demonstrably dead afterwards.
    ** The addition is bounded to prevent host or target overflow. */
    if (r && p->Pop == P_ADD && p->Ptype == PTV_IMMED &&
        p->Pvalue >= -0400000L && p->Pvalue <= 0377777L) {
        s = r;
        if (q->Pop == P_ADD && q->Preg == t &&
            (q->Ptype == PTV_IMMED ||
             (q->Ptype == PTA_REGIS && q->Pr2 != t))) {
            /* three slots */
        } else if (i+3 < end && q->Pop == P_MOVE && q->Preg != t &&
            (q->Ptype == PTV_IMMED ||
             (q->Ptype == PTA_REGIS && q->Pr2 != t)) &&
            r->Pop == P_ADD && r->Ptype == PTA_REGIS &&
            r->Preg == t && r->Pr2 == q->Preg) {
            s = LATE_AT(buf, i+3);
        } else s = NULL;
        if (s && s->Pop == P_MOVE && s->Ptype == PTA_MINDEXED &&
            !prevskips(r) && s->Pptr == NULL && s->Pindex == t &&
            s->Poffset >= -0400000L && s->Poffset <= 0377777L &&
            (s->Preg == t ||
             late_dead_v63i(buf, i+(s == r ? 3 : 4), end, t, liveout))) {
            delta = s->Poffset + p->Pvalue;
            if (delta >= -0400000L && delta <= 0377777L) {
                s->Poffset = delta;
                p->Pop = P_NOP;
                return s == r ? 3 : 4;
            }
        }
    }

    /* SETZB/SETOB produce the same value in the AC and memory.
    ** Both forms calculate the same EA before writing the constant.
    ** Even if E aliases an AC, the only potentially different word
    ** is the old result AC; require its death. */
    if ((p->Pop == P_SETZ+POF_BOTH || p->Pop == P_SETO+POF_BOTH) &&
        q->Preg && p->Ptype == PTA_MINDEXED &&
        (((q->Pop == P_MOVE || q->Pop == P_SETM) &&
          q->Ptype == PTA_REGIS && q->Pr2 == t) ||
         (q->Pop == (p->Pop & POF_OPCODE) && q->Ptype == PTA_ONEREG)) &&
        (q->Preg == t || late_dead_v63i(buf, i+2, end, t, liveout))) {
        p->Preg = q->Preg;
        q->Pop = P_NOP;
        return 2;
    }

    /* SETM is a full-word copy. A second pointer can be discarded
    ** only when its value is dead and the first access cannot change
    ** the source pointer before the second access. */
    if (r && p->Pop == P_SETM && p->Ptype == PTA_REGIS &&
        src > 0 && src != t && src != R_SP &&
        q->Ptype == PTA_MINDEXED && r->Ptype == PTA_MINDEXED &&
        !q->Pptr && !r->Pptr && q->Pindex == t && r->Pindex == src &&
        q->Poffset >= -0400000L && q->Poffset < 0377777L &&
        r->Poffset == q->Poffset+1) {
        if (q->Pop == P_PUSH && r->Pop == P_PUSH &&
            q->Preg == R_SP && r->Preg == R_SP &&
            late_dead_v63i(buf, i+3, end, t, liveout)) {
            q->Pindex = src;
            p->Pop = P_NOP;
            return 3;
        }
        if (q->Pop == P_MOVE && r->Pop == P_MOVE &&
            q->Preg != src && r->Preg == q->Preg+1 &&
            q->Preg < 017 &&
            (q->Preg == t || r->Preg == t ||
             late_dead_v63i(buf, i+3, end, t, liveout))) {
            q->Pindex = src;
            /* Keep the two original memory accesses in order. The
            ** normal pair matcher may combine them if target-safe. */
            p->Pop = P_NOP;
            return 1;
        }
    }
    return 0;
}
#endif
