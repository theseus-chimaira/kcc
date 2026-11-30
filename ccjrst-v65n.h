/* Pure physical-register branch fusion, shared by early generation and
** final output. No label count, ring, or virtual register operations. */
#ifndef CCJRST_V65N_H
#define CCJRST_V65N_H
static int
jrst_pair_v65n(PCODE *a, PCODE *b)
{
    int op, cond, reg;

    if (!a || b->Pop != P_JRST || b->Preg || b->Pindex || b->Poffset ||
        (b->Ptype & ~PTF_SKIPPED) != PTA_MINDEXED || prevskips(a) ||
        (a->Pop & POF_BOTH) || (!!isskip(a->Pop) != !!prevskips(b)))
        return 0;
    op = a->Pop & POF_OPCODE;
    cond = (a->Pop & POF_OPSKIP) ^ POSF_INVSKIP;
    reg = a->Preg;
    switch (op) {
    case P_SKIP:
        if (a->Ptype != PTA_REGIS || reg != a->Pr2) return 0;
        op = P_JUMP;
        break;
    case P_CAI:
        if (a->Ptype != PTA_RCONST || a->Pvalue != 0) return 0;
        op = P_JUMP;
        break;
    case P_ADD: case P_SUB:
        if (a->Pop != op || a->Ptype != PTV_IMMED || a->Pvalue != 1)
            return 0;
        op = op == P_ADD ? P_AOJ : P_SOJ;
        cond = POS_SKPA;
        break;
    case P_AOS: case P_SOS:
        if (a->Ptype != PTA_REGIS || (reg && reg != a->Pr2)) return 0;
        reg = a->Pr2;
        op = op == P_AOS ? P_AOJ : P_SOJ;
        break;
    default:
        return 0;
    }
    /* A non-skipping compare/increment has no condition to invert. */
    if (!isskip(a->Pop)) cond = POS_SKPA;
    b->Pop = op + cond;
    b->Preg = reg;
    clrskip(b);
    return 1;
}
#endif
