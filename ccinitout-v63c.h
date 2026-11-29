/* Final static-data emission primitives and layout-event identifiers.
 * Since v64q, KOPT owns initializer layout and counters; KGEN sends
 * resolved layout events. Integrated KCC shares the same consumer.
 */
#ifndef CC_INIT_OUT_V63C_H
#define CC_INIT_OUT_V63C_H

enum init_kind_v63c {
    INIT_WORD_V63C = 1,
    INIT_BYTE_V63C,
    INIT_PREFIX_V63C,
    INIT_ZERO_WORDS_V63C,
    INIT_BITS_V63G,
    INIT_LAYOUT_VALUE_V64Q,
    INIT_LAYOUT_BYTE_V64Q,
    INIT_LAYOUT_PREFIX_V64Q,
    INIT_LAYOUT_BEGIN_V64Q,
    INIT_LAYOUT_END_V64Q,
    INIT_LAYOUT_SCOPE_V64Q,
    INIT_LAYOUT_UNSCOPE_V64Q,
    INIT_LAYOUT_STRUCT_V64Q,
    INIT_LAYOUT_MEMBER_V64Q,
    INIT_LAYOUT_FINISH_V64Q,
    INIT_LAYOUT_BITS_V64Q,
    INIT_LAYOUT_ZERO_BYTES_V64Q,
    INIT_LAYOUT_ADVANCE_V64Q,
    INIT_LAYOUT_STRING_V64Q,
    INIT_LAYOUT_SCALAR_V64W
};

enum init_prefix_v63c {
    INIT_FIRST_V63C = 1,
    INIT_SAME_V63C,
    INIT_CHANGE_V63C
};

#if !KCC_PHASE_GEN
extern void outstr(char *), outnum(INT), outnl(void), outmiref(SYMBOL *);

static int init_emit_v63c(int, int, int, INT);
static int init_diff_v63c(SYMBOL *, SYMBOL *, int);

/* Emit a contiguous field or a zero-filled run. The value carries at
** most one target word; a wider run is zero-extended, never shifted
** by more than the native word width. The caller supplies the initial
** bit position and previous assembler byte width. */
static int
init_bits_v63g(int state, int bits, unsigned INT value,
    SYMBOL *left, SYMBOL *right)
{
    int pos = state >> 6;
    int width = state & 077;
    int take, shift, mode;
    unsigned INT fragment;

    if (pos > TGSIZ_WORD || pos < 0 || width < 1 ||
        width > TGSIZ_WORD || bits <= 0 ||
        bits > 0777777L * TGSIZ_WORD)
        return -1;
    while (bits) {
        if (!pos) {
            outnl();
            pos = TGSIZ_WORD;
        }
        /* Leave the last word pending for the producer's layout state.
        ** Compress only complete, strictly preceding zero words. */
        if (!left && !value && pos == TGSIZ_WORD && bits > TGSIZ_WORD) {
            INT words = (bits - 1) / TGSIZ_WORD;
            if (init_emit_v63c(INIT_ZERO_WORDS_V63C, 0, 0, words) != 0)
                return -1;
            bits -= words * TGSIZ_WORD;
        }
        take = bits;
        if (!left && take > TGSIZ_CHAR) take = TGSIZ_CHAR;
        if (take > pos) take = pos;
        shift = bits - take;
        fragment = left || shift >= TGSIZ_WORD ? 0 :
            (value >> shift) & (((unsigned INT)1 << take) - 1);
        mode = pos == TGSIZ_WORD ? INIT_FIRST_V63C :
            width == take ? INIT_SAME_V63C : INIT_CHANGE_V63C;
        if (left) {
            if (init_emit_v63c(INIT_PREFIX_V63C, mode, take, 0) != 0 ||
                init_diff_v63c(left, right, shift) != 0)
                return -1;
        } else if (init_emit_v63c(INIT_BYTE_V63C, mode, take,
                (INT)fragment) != 0)
            return -1;
        pos -= take;
        width = take;
        bits -= take;
    }
    return ferror(out) ? -1 : 0;
}

static int
init_emit_v63c(int kind, int mode, int size, INT value)
{
    switch (kind) {
    case INIT_BITS_V63G:
        return init_bits_v63g(mode, size, (unsigned INT)value, NULL, NULL);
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
