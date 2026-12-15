/* Streaming initializer layout. The producer visits the typed tree and
** sends resolved member offsets, widths and values. Only the consumer
** tracks the physical layout cursor, byte prefixes and aggregate gaps.
** No AST, type graph or symbol ownership is transferred here.
*/
#ifndef CC_INIT_LAYOUT_H
#define CC_INIT_LAYOUT_H
#include "ccinitout.h"
#if !KCC_PHASE_GEN
#include <stdlib.h>
#include "ccchar.h"

static INT init_loc;
static int init_pos, init_width;
struct init_frame {
    INT base, extent;
    int kind, saved;
};
static struct init_frame *init_frames;
static int init_depth, init_capacity;

static int
init_push(int kind, INT extent)
{
    struct init_frame *f;
    int cap;

    if (init_depth == init_capacity) {
        cap = init_capacity ? 2*init_capacity : 8;
        if (cap <= init_capacity || cap > 0777777)
            return -1;
        f = (struct init_frame *)realloc(init_frames,
                cap*sizeof(*f));
        if (!f)
            return -1;
        init_frames = f;
        init_capacity = cap;
    }
    f = &init_frames[init_depth++];
    f->kind = kind;
    f->extent = extent;
    f->base = init_loc;
    f->saved = init_width;
    return 0;
}

static void
init_begin(int width)
{
    if (!init_width)
        init_pos = TGSIZ_WORD;
    init_width = width;
}

static void
init_align(void)
{
    if (init_width && init_pos != TGSIZ_WORD) {
        outnl();
        ++init_loc;
        init_pos = TGSIZ_WORD;
    }
}

static void
init_end(void)
{
    init_align();
    init_width = 0;
}

static int
init_byte(int kind, int size, INT value)
{
    int mode;

    if (!init_width || size < 1 || size > TGSIZ_WORD)
        return -1;
    if (init_pos < size)
        init_align();
    if (init_pos == TGSIZ_WORD)
        mode = INIT_FIRST;
    else if (size == init_width)
        mode = INIT_SAME;
    else
        mode = INIT_CHANGE;
    init_width = size;
    init_pos -= size;
    return init_emit(kind, mode, size, value);
}

static int
init_zero_words(INT words)
{
    if (words < 0 || words > 0777777)
        return -1;
    if (!words)
        return 0;
    init_loc += words;
    return init_emit(INIT_ZERO_WORDS, 0, 0, words);
}

static int
init_value(INT v)
{
    if (init_width)
        return init_byte(INIT_BYTE, init_width, v);
    ++init_loc;
    return init_emit(INIT_WORD, 0, 0, v);
}

static int
init_run(int bits, INT value, SYMBOL *left, SYMBOL *right)
{
    INT extent, words;
    int last, chunk;

    if (!init_width || bits < 1 || bits > 0777777L*TGSIZ_WORD)
        return -1;
    if (init_bits((init_pos << 6) | init_width,
                      bits, (unsigned INT)value, left, right) != 0)
        return -1;
    chunk = left ? TGSIZ_WORD : TGSIZ_CHAR;
    extent = (INT)bits + TGSIZ_WORD - init_pos;
    words = (extent - 1) / TGSIZ_WORD;
    init_loc += words;
    init_pos = TGSIZ_WORD - (int)(extent - words*TGSIZ_WORD);
    last = words ? TGSIZ_WORD-init_pos : bits;
    init_width = (last-1)%chunk+1;
    return 0;
}

static int
init_zero_bytes(INT zeros)
{
    int bpw;

    if (!init_width || zeros < 0 || zeros > 0777777L*TGSIZ_WORD)
        return -1;
    if (!zeros)
        return 0;
    while (init_pos != TGSIZ_WORD &&
           init_pos >= init_width && --zeros >= 0)
        if (init_value(0) != 0)
            return -1;
    bpw = TGSIZ_WORD/init_width;
    if (zeros >= bpw) {
        init_align();
        if (init_zero_words(zeros/bpw) != 0)
            return -1;
        zeros %= bpw;
    }
    while (--zeros >= 0)
        if (init_value(0) != 0)
            return -1;
    return 0;
}

static int
init_member(INT off, int bits, struct init_frame *f)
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
            if (!init_width)
                init_begin(1);
            curbit = (init_loc-f->base)*TGSIZ_WORD
                   + TGSIZ_WORD-init_pos;
            if (curbit > bitoff)
                return -1;
            while (curbit < bitoff) {
                take = (int)(bitoff-curbit);
                if (take > TGSIZ_WORD) take = TGSIZ_WORD;
                if (init_run(take, 0, NULL, NULL) != 0)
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
        init_end();
        w = off;
    }
    woff = init_loc-f->base;
    if (w != woff) {
        init_end();
        woff = init_loc-f->base;
        if (woff > w || init_zero_words(w-woff) != 0)
            return -1;
    }
    if (off >= 0)
        return 0;
    if (!init_width)
        init_begin(1);
    gap = init_pos-(p+size);
    if (gap < 0)
        return -1;
    if (gap)
        return init_byte(INIT_BYTE, gap, 0);
    return 0;
}

/* Return failure on malformed layout events, including mismatched
** nesting. All state is per output module and the stack grows only
** with aggregate nesting, never with the number of array elements. */
/* A finalized pointer is one complete word, never a partial BYTE.
** The producer retains constant-expression classification and symbols. */
static int
init_pointer(SYMBOL *sym, int size, INT offset)
{
    extern void outptr(SYMBOL *, int, INT);

    if (init_width || size < 0 || size > TGSIZ_WORD)
        return -1;
    outstr(asmdialect == ASM_GAS ? "\t.word " : "\t");
    outptr(sym, size, offset);
    outnl();
    ++init_loc;
    return ferror(out) ? -1 : 0;
}

/* Complete raw pointer-as-integer word, with arbitrary carry/borrow. */
static int
init_word36(SYMBOL *sym, INT addend)
{
    extern void outword36(INT);

    if (!sym || init_width || asmdialect != ASM_GAS)
        return -1;
    outstr("\t.word %WORD36(");
    outmiref(sym);
    outstr(",");
    outword36(addend);
    outstr(")");
    outnl();
    ++init_loc;
    return ferror(out) ? -1 : 0;
}

/* Standalone label difference, including native byte slot alignment
** and the optional exact-width unsigned mask. Size is the C value
** width, not an assembler byte prefix or a pointer representation. */
static int
init_scalar_diff(SYMBOL *left, SYMBOL *right, int bits, int flags)
{
    int pad, prefix;

    if (!left || !right || init_width || bits < 1 ||
        bits > TGSIZ_WORD || flags < 0 || flags > 3 ||
        ((flags & 1) && bits >= TGSIZ_WORD))
        return -1;
    if (flags & 1) {
        pad = TGSIZ_WORD % bits;
        prefix = TGSIZ_WORD-bits-pad;
        init_begin(bits);
        if (prefix && init_byte(INIT_BYTE,prefix,0)!=0)
            return -1;
        if (init_run(bits,0,left,right)!=0)
            return -1;
        if (pad && init_byte(INIT_BYTE,pad,0)!=0)
            return -1;
        init_end();
    } else {
        outstr(asmdialect == ASM_GAS ? "\t.word " : "\t");
        if (init_diff(left,right,0)!=0)
            return -1;
        if (bits < TGSIZ_WORD && (flags & 2)) {
            outstr("&");
            outnum(((unsigned INT)1 << bits)-1);
        }
        outnl();
        ++init_loc;
    }
    return ferror(out) ? -1 : 0;
}

static int
init_layout(int kind, int mode, int size, INT value)
{
    struct init_frame *f;

    if (mode)
        return -1;
    if (kind != INIT_LAYOUT_BYTE &&
        kind != INIT_LAYOUT_BEGIN &&
        kind != INIT_LAYOUT_SCOPE &&
        kind != INIT_LAYOUT_MEMBER &&
        kind != INIT_LAYOUT_BITS &&
        kind != INIT_LAYOUT_SCALAR && size)
        return -1;
    switch (kind) {
    case INIT_LAYOUT_SCALAR:
        if (size < 1 || size >= TGSIZ_WORD)
            return -1;
        return init_value((INT)(((unsigned INT)value &
            (((unsigned INT)1 << size)-1)) << (TGSIZ_WORD%size)));
    case INIT_LAYOUT_VALUE:
        return init_value(value);
    case INIT_LAYOUT_STRING:
        if (value < 0 || value > 0777)
            return -1;
        if (init_width == 6)
            value = tosixbit((int)value);
        return init_value(value);
    case INIT_LAYOUT_BYTE:
        return init_byte(INIT_BYTE, size, value);
    case INIT_LAYOUT_PREFIX:
        if (value) return -1;
        return init_byte(INIT_PREFIX, init_width, 0);
    case INIT_LAYOUT_BEGIN:
    case INIT_LAYOUT_SCOPE:
        if (size < 1 || size > TGSIZ_WORD ||
            value < 0 || value > (kind == INIT_LAYOUT_SCOPE))
            return -1;
        if (kind == INIT_LAYOUT_SCOPE &&
            init_push(kind, 0) != 0)
            return -1;
        if (!value || !init_width)
            init_begin(size);
        break;
    case INIT_LAYOUT_END:
        if (value) return -1;
        init_end();
        break;
    case INIT_LAYOUT_UNSCOPE:
        if (value || !init_depth ||
            init_frames[init_depth-1].kind != INIT_LAYOUT_SCOPE)
            return -1;
        if (!init_frames[--init_depth].saved)
            init_end();
        break;
    case INIT_LAYOUT_STRUCT:
        if (value < 1 || value > 0777777 || init_width)
            return -1;
        return init_push(kind, value);
    case INIT_LAYOUT_MEMBER:
    case INIT_LAYOUT_FINISH:
        if (!init_depth)
            return -1;
        f = &init_frames[init_depth-1];
        if (f->kind != INIT_LAYOUT_STRUCT)
            return -1;
        if (kind == INIT_LAYOUT_MEMBER)
            return init_member(value, size, f);
        if (value) return -1;
        init_end();
        --init_depth;
        return init_zero_words(f->extent-(init_loc-f->base));
    case INIT_LAYOUT_BITS:
        return init_run(size, value, NULL, NULL);
    case INIT_LAYOUT_ZERO_BYTES:
        return init_zero_bytes(value);
    case INIT_ZERO_WORDS:
        return init_zero_words(value);
    case INIT_LAYOUT_ADVANCE:
        if (value < 1 || value > 2 || init_width)
            return -1;
        init_loc += value;
        break;
    default:
        return -1;
    }
    return ferror(out) ? -1 : 0;
}

static int
init_layout_done(void)
{
    int bad = init_depth || init_width;
    free(init_frames);
    init_frames = NULL;
    init_depth = init_capacity = 0;
    init_loc = init_pos = init_width = 0;
    return bad ? -1 : 0;
}
#endif
#endif
