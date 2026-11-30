/* Streaming initializer layout. The producer visits the typed tree and
** sends resolved member offsets, widths and values. Only the consumer
** tracks the physical layout cursor, byte prefixes and aggregate gaps.
** No AST, type graph or symbol ownership is transferred here.
*/
#ifndef CC_INIT_LAYOUT_V64Q_H
#define CC_INIT_LAYOUT_V64Q_H
#include "ccinitout-v63c.h"
#if !KCC_PHASE_GEN
#include <stdlib.h>
#include "ccchar.h"

static INT init_loc_v64q;
static int init_pos_v64q, init_width_v64q;
struct init_frame_v64q {
    INT base, extent;
    int kind, saved;
};
static struct init_frame_v64q *init_frames_v64q;
static int init_depth_v64q, init_capacity_v64q;

static int
init_push_v64q(int kind, INT extent)
{
    struct init_frame_v64q *f;
    int cap;

    if (init_depth_v64q == init_capacity_v64q) {
        cap = init_capacity_v64q ? 2*init_capacity_v64q : 8;
        if (cap <= init_capacity_v64q || cap > 0777777)
            return -1;
        f = (struct init_frame_v64q *)realloc(init_frames_v64q,
                cap*sizeof(*f));
        if (!f)
            return -1;
        init_frames_v64q = f;
        init_capacity_v64q = cap;
    }
    f = &init_frames_v64q[init_depth_v64q++];
    f->kind = kind;
    f->extent = extent;
    f->base = init_loc_v64q;
    f->saved = init_width_v64q;
    return 0;
}

static void
init_begin_v64q(int width)
{
    if (!init_width_v64q)
        init_pos_v64q = TGSIZ_WORD;
    init_width_v64q = width;
}

static void
init_align_v64q(void)
{
    if (init_width_v64q && init_pos_v64q != TGSIZ_WORD) {
        outnl();
        ++init_loc_v64q;
        init_pos_v64q = TGSIZ_WORD;
    }
}

static void
init_end_v64q(void)
{
    init_align_v64q();
    init_width_v64q = 0;
}

static int
init_byte_v64q(int kind, int size, INT value)
{
    int mode;

    if (!init_width_v64q || size < 1 || size > TGSIZ_WORD)
        return -1;
    if (init_pos_v64q < size)
        init_align_v64q();
    if (init_pos_v64q == TGSIZ_WORD)
        mode = INIT_FIRST_V63C;
    else if (size == init_width_v64q)
        mode = INIT_SAME_V63C;
    else
        mode = INIT_CHANGE_V63C;
    init_width_v64q = size;
    init_pos_v64q -= size;
    return init_emit_v63c(kind, mode, size, value);
}

static int
init_zero_words_v64q(INT words)
{
    if (words < 0 || words > 0777777)
        return -1;
    if (!words)
        return 0;
    init_loc_v64q += words;
    return init_emit_v63c(INIT_ZERO_WORDS_V63C, 0, 0, words);
}

static int
init_value_v64q(INT v)
{
    if (init_width_v64q)
        return init_byte_v64q(INIT_BYTE_V63C, init_width_v64q, v);
    ++init_loc_v64q;
    return init_emit_v63c(INIT_WORD_V63C, 0, 0, v);
}

static int
init_run_v64q(int bits, INT value, SYMBOL *left, SYMBOL *right)
{
    INT extent, words;
    int last, chunk;

    if (!init_width_v64q || bits < 1 || bits > 0777777L*TGSIZ_WORD)
        return -1;
    if (init_bits_v63g((init_pos_v64q << 6) | init_width_v64q,
                      bits, (unsigned INT)value, left, right) != 0)
        return -1;
    chunk = left ? TGSIZ_WORD : TGSIZ_CHAR;
    extent = (INT)bits + TGSIZ_WORD - init_pos_v64q;
    words = (extent - 1) / TGSIZ_WORD;
    init_loc_v64q += words;
    init_pos_v64q = TGSIZ_WORD - (int)(extent - words*TGSIZ_WORD);
    last = words ? TGSIZ_WORD-init_pos_v64q : bits;
    init_width_v64q = (last-1)%chunk+1;
    return 0;
}

static int
init_zero_bytes_v64q(INT zeros)
{
    int bpw;

    if (!init_width_v64q || zeros < 0 || zeros > 0777777L*TGSIZ_WORD)
        return -1;
    if (!zeros)
        return 0;
    while (init_pos_v64q != TGSIZ_WORD &&
           init_pos_v64q >= init_width_v64q && --zeros >= 0)
        if (init_value_v64q(0) != 0)
            return -1;
    bpw = TGSIZ_WORD/init_width_v64q;
    if (zeros >= bpw) {
        init_align_v64q();
        if (init_zero_words_v64q(zeros/bpw) != 0)
            return -1;
        zeros %= bpw;
    }
    while (--zeros >= 0)
        if (init_value_v64q(0) != 0)
            return -1;
    return 0;
}

static int
init_member_v64q(INT off, int bits, struct init_frame_v64q *f)
{
    INT w, woff, bitoff, curbit;
    unsigned INT code;
    int p = 0, size = 0, gap, take;

    if (off < -(0777777L*4096+07777L) || off > f->extent)
        return -1;
    if (off < 0) {
        code = (unsigned INT)(-off);
        if ((code & 07777L) == 07700L)
            return -1;
        if ((code & 07777L) == 07300L) {
            bitoff = (INT)(code >> 12);
            if (bits < 1 || bits > TGSIZ_LONGLONG ||
                bitoff+bits > f->extent*TGSIZ_WORD)
                return -1;
            if (!init_width_v64q)
                init_begin_v64q(1);
            curbit = (init_loc_v64q-f->base)*TGSIZ_WORD
                   + TGSIZ_WORD-init_pos_v64q;
            if (curbit > bitoff)
                return -1;
            while (curbit < bitoff) {
                take = (int)(bitoff-curbit);
                if (take > TGSIZ_WORD) take = TGSIZ_WORD;
                if (init_run_v64q(take, 0, NULL, NULL) != 0)
                    return -1;
                curbit += take;
            }
            return 0;
        }
        if (bits) return -1;
        w = (INT)(code >> 12);
        p = (int)((code >> 6)&077);
        size = (int)(code&077);
        if (w >= f->extent || !size || p+size > TGSIZ_WORD)
            return -1;
    } else {
        if (bits) return -1;
        init_end_v64q();
        w = off;
    }
    woff = init_loc_v64q-f->base;
    if (w != woff) {
        init_end_v64q();
        woff = init_loc_v64q-f->base;
        if (woff > w || init_zero_words_v64q(w-woff) != 0)
            return -1;
    }
    if (off >= 0)
        return 0;
    if (!init_width_v64q)
        init_begin_v64q(1);
    gap = init_pos_v64q-(p+size);
    if (gap < 0)
        return -1;
    if (gap)
        return init_byte_v64q(INIT_BYTE_V63C, gap, 0);
    return 0;
}

/* Return failure on malformed layout events, including mismatched
** nesting. All state is per output module and the stack grows only
** with aggregate nesting, never with the number of array elements. */
/* A finalized pointer is one complete word, never a partial BYTE.
** The producer retains constant-expression classification and symbols. */
static int
init_pointer_v64w(SYMBOL *sym, int size, INT offset)
{
    extern void outptr(SYMBOL *, int, INT);

    if (init_width_v64q || size < 0 || size > TGSIZ_WORD)
        return -1;
    outstr(asmdialect == ASM_GAS ? "\t.word " : "\t");
    outptr(sym, size, offset);
    outnl();
    ++init_loc_v64q;
    return ferror(out) ? -1 : 0;
}

/* Complete raw pointer-as-integer word, with arbitrary carry/borrow. */
static int
init_word36_v65h(SYMBOL *sym, INT addend)
{
    extern void outword36_v65h(INT);

    if (!sym || init_width_v64q || asmdialect != ASM_GAS)
        return -1;
    outstr("\t.word %WORD36(");
    outmiref(sym);
    outstr(",");
    outword36_v65h(addend);
    outstr(")");
    outnl();
    ++init_loc_v64q;
    return ferror(out) ? -1 : 0;
}

/* Standalone label difference, including native byte slot alignment
** and the optional exact-width unsigned mask. Size is the C value
** width, not an assembler byte prefix or a pointer representation. */
static int
init_scalar_diff_v64w(SYMBOL *left, SYMBOL *right, int bits, int flags)
{
    int pad, prefix;

    if (!left || !right || init_width_v64q || bits < 1 ||
        bits > TGSIZ_WORD || flags < 0 || flags > 3 ||
        ((flags & 1) && bits >= TGSIZ_WORD))
        return -1;
    if (flags & 1) {
        pad = TGSIZ_WORD % bits;
        prefix = TGSIZ_WORD-bits-pad;
        init_begin_v64q(bits);
        if (prefix && init_byte_v64q(INIT_BYTE_V63C,prefix,0)!=0)
            return -1;
        if (init_run_v64q(bits,0,left,right)!=0)
            return -1;
        if (pad && init_byte_v64q(INIT_BYTE_V63C,pad,0)!=0)
            return -1;
        init_end_v64q();
    } else {
        outstr(asmdialect == ASM_GAS ? "\t.word " : "\t");
        if (init_diff_v63c(left,right,0)!=0)
            return -1;
        if (bits < TGSIZ_WORD && (flags & 2)) {
            outstr("&");
            outnum(((unsigned INT)1 << bits)-1);
        }
        outnl();
        ++init_loc_v64q;
    }
    return ferror(out) ? -1 : 0;
}

static int
init_layout_v64q(int kind, int mode, int size, INT value)
{
    struct init_frame_v64q *f;

    if (mode)
        return -1;
    if (kind != INIT_LAYOUT_BYTE_V64Q &&
        kind != INIT_LAYOUT_BEGIN_V64Q &&
        kind != INIT_LAYOUT_SCOPE_V64Q &&
        kind != INIT_LAYOUT_MEMBER_V64Q &&
        kind != INIT_LAYOUT_BITS_V64Q &&
        kind != INIT_LAYOUT_SCALAR_V64W && size)
        return -1;
    switch (kind) {
    case INIT_LAYOUT_SCALAR_V64W:
        if (size < 1 || size >= TGSIZ_WORD)
            return -1;
        return init_value_v64q((INT)(((unsigned INT)value &
            (((unsigned INT)1 << size)-1)) << (TGSIZ_WORD%size)));
    case INIT_LAYOUT_VALUE_V64Q:
        return init_value_v64q(value);
    case INIT_LAYOUT_STRING_V64Q:
        if (value < 0 || value > 0777)
            return -1;
        if (init_width_v64q == 6)
            value = tosixbit((int)value);
        return init_value_v64q(value);
    case INIT_LAYOUT_BYTE_V64Q:
        return init_byte_v64q(INIT_BYTE_V63C, size, value);
    case INIT_LAYOUT_PREFIX_V64Q:
        if (value) return -1;
        return init_byte_v64q(INIT_PREFIX_V63C, init_width_v64q, 0);
    case INIT_LAYOUT_BEGIN_V64Q:
    case INIT_LAYOUT_SCOPE_V64Q:
        if (size < 1 || size > TGSIZ_WORD ||
            value < 0 || value > (kind == INIT_LAYOUT_SCOPE_V64Q))
            return -1;
        if (kind == INIT_LAYOUT_SCOPE_V64Q &&
            init_push_v64q(kind, 0) != 0)
            return -1;
        if (!value || !init_width_v64q)
            init_begin_v64q(size);
        break;
    case INIT_LAYOUT_END_V64Q:
        if (value) return -1;
        init_end_v64q();
        break;
    case INIT_LAYOUT_UNSCOPE_V64Q:
        if (value || !init_depth_v64q ||
            init_frames_v64q[init_depth_v64q-1].kind != INIT_LAYOUT_SCOPE_V64Q)
            return -1;
        if (!init_frames_v64q[--init_depth_v64q].saved)
            init_end_v64q();
        break;
    case INIT_LAYOUT_STRUCT_V64Q:
        if (value < 1 || value > 0777777 || init_width_v64q)
            return -1;
        return init_push_v64q(kind, value);
    case INIT_LAYOUT_MEMBER_V64Q:
    case INIT_LAYOUT_FINISH_V64Q:
        if (!init_depth_v64q)
            return -1;
        f = &init_frames_v64q[init_depth_v64q-1];
        if (f->kind != INIT_LAYOUT_STRUCT_V64Q)
            return -1;
        if (kind == INIT_LAYOUT_MEMBER_V64Q)
            return init_member_v64q(value, size, f);
        if (value) return -1;
        init_end_v64q();
        --init_depth_v64q;
        return init_zero_words_v64q(f->extent-(init_loc_v64q-f->base));
    case INIT_LAYOUT_BITS_V64Q:
        return init_run_v64q(size, value, NULL, NULL);
    case INIT_LAYOUT_ZERO_BYTES_V64Q:
        return init_zero_bytes_v64q(value);
    case INIT_ZERO_WORDS_V63C:
        return init_zero_words_v64q(value);
    case INIT_LAYOUT_ADVANCE_V64Q:
        if (value < 1 || value > 2 || init_width_v64q)
            return -1;
        init_loc_v64q += value;
        break;
    default:
        return -1;
    }
    return ferror(out) ? -1 : 0;
}

static int
init_layout_done_v64q(void)
{
    int bad = init_depth_v64q || init_width_v64q;
    free(init_frames_v64q);
    init_frames_v64q = NULL;
    init_depth_v64q = init_capacity_v64q = 0;
    init_loc_v64q = init_pos_v64q = init_width_v64q = 0;
    return bad ? -1 : 0;
}
#endif
#endif
