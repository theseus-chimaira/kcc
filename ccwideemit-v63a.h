/* Fixed-register wide instruction expansion, shared by integrated KCC and
 * KOPT. KGEN sends the selected physical ACs and label number only.
 * No expression tree, allocator state, or extra scratch AC is required.
 */
#ifndef CCWIDEEMIT_V63A_H
#define CCWIDEEMIT_V63A_H

#define WIDE_ADD_SUB_V63A 1
#define WIDE_COMPARE_V63A 2
#define WIDE_UNSIGNED_V63A 1
#define WIDE_STACK_V63A 2
#define WIDE_WORDS_V63A 9

#if !KCC_PHASE_GEN
static int
wide_emit_v63a(const INT *w)
{
    int kind, flags, op, lab;
    unsigned int h1, l1, h2, l2, flag;
    const char *prefix, *hrel, *lrel;

    kind = (int)w[0];
    flags = (int)w[1];
    op = (int)w[2];
    lab = (int)w[3];
    h1 = (unsigned int)w[4];
    l1 = (unsigned int)w[5];
    h2 = (unsigned int)w[6];
    l2 = (unsigned int)w[7];
    flag = (unsigned int)w[8];
    if (lab < 0 || !h1 || h1 > 017 || !l1 || l1 > 017 ||
        !h2 || h2 > 017 || !l2 || l2 > 017)
        return -1;

    if (kind == WIDE_ADD_SUB_V63A) {
        if (op || flag || (flags != 0 && flags != 1))
            return -1;
        if (flags)
            return fprintf(out,
                "\tSUB\t%o,%o\n"
                "\tJUMPGE\t%o,%%DISUB%d\n"
                "\tADD\t%o,[0400000000000]\n"
                "\tSUBI\t%o,1\n"
                "%%DISUB%d:\n"
                "\tSUB\t%o,%o\n",
                l1, l2, l1, lab, l1, h1, lab, h1, h2) < 0 ? -1 : 0;
        return fprintf(out,
            "\tADD\t%o,%o\n"
            "\tJUMPGE\t%o,%%DIADD%d\n"
            "\tAND\t%o,[0377777777777]\n"
            "\tADDI\t%o,1\n"
            "%%DIADD%d:\n"
            "\tADD\t%o,%o\n",
            l1, l2, l1, lab, l1, h1, lab, h1, h2) < 0 ? -1 : 0;
    }

    if (kind != WIDE_COMPARE_V63A || (flags & ~3) ||
        !flag || flag > 017)
        return -1;
    switch (op) {
    case P_CAM+POF_ISSKIP+POS_SKPL:
        hrel = lrel = "CAML"; break;
    case P_CAM+POF_ISSKIP+POS_SKPLE:
        hrel = "CAML"; lrel = "CAMLE"; break;
    case P_CAM+POF_ISSKIP+POS_SKPG:
        hrel = lrel = "CAMG"; break;
    case P_CAM+POF_ISSKIP+POS_SKPGE:
        hrel = "CAMG"; lrel = "CAMGE"; break;
    default:
        return -1;
    }
    prefix = (flags & WIDE_UNSIGNED_V63A) ? "%DIUCMP" : "%DICMP";
    if (!(flags & WIDE_STACK_V63A) && (flags & WIDE_UNSIGNED_V63A))
        if (fprintf(out, "\tTLC\t%o,0400000\n\tTLC\t%o,0400000\n",
                h1, h2) < 0)
            return -1;
    if (fprintf(out, "\tSETZ\t%o,\n", flag) < 0)
        return -1;
    if (flags & WIDE_STACK_V63A) {
        if (fprintf(out, "\tMOVE\t%o,-1(17)\n", h1) < 0)
            return -1;
        if ((flags & WIDE_UNSIGNED_V63A) &&
            fprintf(out, "\tTLC\t%o,0400000\n", h1) < 0)
            return -1;
        if (fprintf(out, "\tMOVE\t%o,0(17)\n", l1) < 0)
            return -1;
        if ((flags & WIDE_UNSIGNED_V63A) &&
            fprintf(out, "\tTLC\t%o,0400000\n\tTLC\t%o,0400000\n",
                l1, h2) < 0)
            return -1;
    }
    if (fprintf(out,
        "\t%s\t%o,%o\n"
        "\tJRST\t%s%dH\n"
        "\tJRST\t%s%dT\n"
        "%s%dH:\n"
        "\tCAME\t%o,%o\n"
        "\tJRST\t%s%dD\n"
        "\tJRST\t%s%dE\n"
        "%s%dE:\n"
        "\t%s\t%o,%o\n"
        "\tJRST\t%s%dD\n"
        "%s%dT:\n"
        "\tMOVEI\t%o,1\n"
        "%s%dD:\n",
        hrel, h1, h2, prefix, lab, prefix, lab, prefix, lab,
        h1, h2, prefix, lab, prefix, lab, prefix, lab,
        lrel, l1, l2, prefix, lab, prefix, lab, flag, prefix, lab) < 0)
        return -1;
    if ((flags & WIDE_STACK_V63A) && fputs("\tSUB\t17,[2,,2]\n", out) < 0)
        return -1;
    return fprintf(out, "\tJUMPN\t%o,.+2\n", flag) < 0 ? -1 : 0;
}
#endif
#endif
