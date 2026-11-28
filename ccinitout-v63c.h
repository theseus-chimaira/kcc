/* Final static-data emission. KGEN owns initializer layout and counters;
 * KOPT receives only the completed byte/word/space or label-difference
 * operation. Integrated KCC uses the same emission functions.
 */
#ifndef CC_INIT_OUT_V63C_H
#define CC_INIT_OUT_V63C_H

enum init_kind_v63c {
    INIT_WORD_V63C = 1,
    INIT_BYTE_V63C,
    INIT_PREFIX_V63C,
    INIT_ZERO_WORDS_V63C
};

enum init_prefix_v63c {
    INIT_FIRST_V63C = 1,
    INIT_SAME_V63C,
    INIT_CHANGE_V63C
};

#if !KCC_PHASE_GEN
extern void outstr(char *), outnum(INT), outnl(void), outmiref(SYMBOL *);

static int
init_emit_v63c(int kind, int mode, int size, INT value)
{
    switch (kind) {
    case INIT_WORD_V63C:
        if (mode || size) return -1;
        outstr(asmdialect == ASM_GAS ? "\t.word " : "\t");
        outnum(value);
        outnl();
        break;
    case INIT_ZERO_WORDS_V63C:
        if (mode || size || value <= 0) return -1;
        if (asmdialect == ASM_GAS)
            return fprintf(out, "\t.space %lu\n",
                (unsigned long)value * 4UL) < 0 ? -1 : 0;
        return fprintf(out, "\tBLOCK %" INT_OFMT "\n",
            (unsigned INT)value) < 0 ? -1 : 0;
    case INIT_BYTE_V63C:
    case INIT_PREFIX_V63C:
        if (size <= 0 || size > TGSIZ_WORD ||
            (kind == INIT_PREFIX_V63C && value != 0))
            return -1;
        switch (mode) {
        case INIT_FIRST_V63C:
            if (fprintf(out, asmdialect == ASM_GAS ?
                    "\t.byte %d," : "\tBYTE (%d) ", size) < 0)
                return -1;
            break;
        case INIT_SAME_V63C:
            outstr(",");
            break;
        case INIT_CHANGE_V63C:
            if (fprintf(out, " (%d) ", size) < 0) return -1;
            break;
        default:
            return -1;
        }
        if (kind == INIT_BYTE_V63C)
            outnum(value & (size == TGSIZ_WORD ? ~(unsigned INT)0 :
                (((unsigned INT)1 << size) - 1)));
        break;
    default:
        return -1;
    }
    return ferror(out) ? -1 : 0;
}

/* Both symbols belong to the same function's text section. Preserve the
 * symbolic expression until assembly; its unit is a C byte, not a word.
 */
static int
init_diff_v63c(SYMBOL *left, SYMBOL *right, int shift)
{
    if (!left || !right || shift < 0 || shift > TGSIZ_LONGLONG)
        return -1;
    outnum(TGSIZ_WORD / TGSIZ_CHAR);
    outstr("*(");
    outmiref(left);
    outstr("-");
    outmiref(right);
    outstr(")");
    if (shift) {
        outstr(">>");
        outnum(shift);
    }
    return ferror(out) ? -1 : 0;
}
#endif
#endif
