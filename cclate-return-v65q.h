/* Final return-chain rewrites. The caller has proved a normal C ABI
** return; generic POPJ does not prove death. No allocator access. */
#ifndef CCLATE_RETURN_V65Q_H
#define CCLATE_RETURN_V65Q_H

static int
late_ret_def_v65q(PCODE *p, int reg)
{
    if (p->Preg != reg || prevskips(p))
        return 0;
    switch (p->Pop) {
    case P_SETZ: case P_SETO:
        return p->Ptype == PTA_ONEREG;
    case P_MOVE: case P_MOVN: case P_HLRZ: case P_HRRZ:
        return p->Ptype == PTA_REGIS || p->Ptype == PTV_IMMED ||
            p->Ptype == PTA_RCONST || p->Ptype == PTA_MINDEXED ||
            p->Ptype == PTV_IINDEXED;
    default:
        return 0;
    }
}

/* The modifier must not read the former temporary or AC1 as its
** explicit operand. An arbitrary indexed memory access may alias AC
** memory; reject it instead of relying on the allocator's assumptions. */
static int
late_ret_mod_v65q(PCODE *p, int reg)
{
    if (p->Preg != reg || prevskips(p))
        return 0;
    switch (p->Pop) {
    case P_TLC: case P_TLO: case P_TLZ:
    case P_TRC: case P_TRO: case P_TRZ:
        return p->Ptype == PTA_RCONST;
    case P_ADD: case P_SUB: case P_AND: case P_IOR: case P_XOR:
        if (p->Ptype == PTA_REGIS)
            return p->Pr2 != reg && p->Pr2 != R_RETVAL;
        if (p->Ptype == PTV_IMMED)
            return 1;
        /* Unmarked numeric E is a memory address, including AC memory. */
        if (p->Ptype == PTA_RCONST)
            return p->Pvalue >= 0 && p->Pvalue <= 0777777L &&
                p->Pvalue != reg && p->Pvalue != R_RETVAL;
        return p->Ptype == PTA_MINDEXED && !p->Pptr && !p->Pindex &&
            p->Poffset >= 0 && p->Poffset <= 0777777L &&
            p->Poffset != reg && p->Poffset != R_RETVAL;
    default:
        return 0;
    }
}

static int
late_prev_v65q(PCODE *buf, int first, int i)
{
    while (--i >= first)
        if (LATE_AT(buf,i)->Pop != P_NOP)
            break;
    return i;
}

static void
late_returns_v65q(PCODE *buf, int first, int end)
{
    int i, j, k, l, reg;
    PCODE *p, *m, *q, *d;

    for (i = first; i < end; ++i) {
        p = LATE_AT(buf,i);
        if (p->Pop != P_POPJ)
            continue;
        j = late_prev_v65q(buf, first, i);
        if (j < first) continue;
        m = LATE_AT(buf,j);
        if (m->Pop != P_MOVE || m->Ptype != PTA_REGIS ||
            m->Preg != R_RETVAL)
            continue;
        reg = m->Pr2;
        if (!late_return_dead_v65q(p, reg))
            continue;
        k = late_prev_v65q(buf, first, j);
        if (k < first) continue;
        q = LATE_AT(buf,k);
        if (late_ret_def_v65q(q, reg)) {
            q->Preg = R_RETVAL;
            m->Pop = P_NOP;
        } else if (late_ret_mod_v65q(q, reg)) {
            l = late_prev_v65q(buf, first, k);
            if (l < first) continue;
            d = LATE_AT(buf,l);
            if (late_ret_def_v65q(d, reg)) {
                d->Preg = q->Preg = R_RETVAL;
                m->Pop = P_NOP;
            }
        }
    }
}
#endif
