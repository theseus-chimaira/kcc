/* CCKPOUT.C - KGEN output shim writing the KPCODED stream. */

#include "cckpcode.h"
#include "ccwideemit-v63a.h"
#include "ccpackedemit-v63d.h"
#include "ccswitch-v63p.h"
#include <stdlib.h>
#include <string.h>

/* IDs are the one-based indices in this graph-local pointer vector. */
static SYMBOL **symmap;
static unsigned int nsymmap;
static unsigned int capsymmap;
static int kpseg;

int _word_cnt;

static int
write_words(unsigned int kind, const INT *words, unsigned int nwords)
{
    if (kpcode_write_record(out, kind, words, nwords) != 0) {
        jerr("Cannot write KPCODED record %u", kind);
        return -1;
    }
    return 0;
}

static int
write_string(unsigned int kind, const INT *prefix, unsigned int nprefix,
    const char *s, unsigned int len)
{
    unsigned int i, j;
    unsigned INT packed;

    /* Emit the existing wire format directly. Avoid a second copy of
    ** each string and a heap block as large as the maximum record. */
    if (nprefix >= KPCODE_MAX_RECORD_WORDS ||
        len > 4U * (KPCODE_MAX_RECORD_WORDS - nprefix - 1U))
        return -1;
    if (kpcode_write_record_start(out, kind, nprefix + 1U +
            (len + 3U)/4U) != 0)
        return -1;
    for (i = 0; i < nprefix; ++i)
        if (kpcode_write_word(out, prefix[i]) != 0) return -1;
    if (kpcode_write_word(out, (INT)len) != 0) return -1;
    for (i = 0; i < len; i += 4U) {
        packed = 0;
        for (j = 0; j < 4U && i + j < len; ++j)
            packed |= (unsigned INT)(unsigned char)s[i+j] << (24 - 8*j);
        if (kpcode_write_word(out, (INT)packed) != 0) return -1;
    }
    return 0;
}

static unsigned int
symid_raw(SYMBOL *s)
{
    SYMBOL **p;
    unsigned int i, cap;

    if (s == NULL)
        return 0;
    for (i = 0; i < nsymmap; ++i)
        if (symmap[i] == s)
            return i+1U;
    if (nsymmap >= 0777777U)
        efatal("Too many KPCODED symbols in one definition");
    if (nsymmap == capsymmap) {
        cap = capsymmap != 0U ? capsymmap * 2U : 64U;
        p = (SYMBOL **)realloc((char *)symmap,
            cap * sizeof(*p));
        if (p == NULL)
            efatal("Out of memory for KPCODED symbol map");
        symmap = p;
        capsymmap = cap;
    }
    symmap[nsymmap] = s;
    ++nsymmap;
    return nsymmap;
}

/* Only mark symbols used by generated records, not the global trailer.
** KOPT releases per-definition symbols, so carry the persistent marks
** in that trailer. This is needed when parsed inline bodies are omitted. */
static int kp_inline_refs_v66m;
extern int kir_has_inline_v66m(void);

static unsigned int
emit_symbol(SYMBOL *s)
{
    INT link[2];
    unsigned int id, sid;

    if (s == NULL)
        return 0;
    if (kp_inline_refs_v66m && (s->Sclass == SC_EXTREF ||
        s->Sclass == SC_XEXTREF || s->Sclass == SC_EXTDEF))
        s->Sflags |= SF_ASMREF;
    id = symid_raw(s);
    if (s->Sclass == SC_ISTATIC && s->Ssym != NULL) {
        sid = emit_symbol(s->Ssym);
        link[0] = (INT)id;
        link[1] = (INT)sid;
        if (kpcode_write_symbol(out, id, s) != 0 ||
            write_words(KPCODE_REC_SYMBOL_LINK, link, 2) != 0)
            jerr("Cannot write KPCODED symbol");
    } else if (kpcode_write_symbol(out, id, s) != 0)
        jerr("Cannot write KPCODED symbol");
    return id;
}

static INT
pack_target_flags(void)
{
    INT f;

#if HOST_DAIMOS || !defined(__COMPILER_KCC__)
    /* KPCODED carries canonical target words, not the producer's
    ** host floating representation. A native KOPT must not remap them. */
    f = 1;
#else
    f = (INT)((tgmachuse.mapdbl + 1) & KPCODE_TF_MAPDBL_MASK);
#endif
    if (tgmachuse.dmovx) f |= KPCODE_TF_DMOVX;
    if (tgmachuse.adjsp) f |= KPCODE_TF_ADJSP;
    if (tgmachuse.adjbp) f |= KPCODE_TF_ADJBP;
    if (tgmachuse.fltr) f |= KPCODE_TF_FLTR;
    if (tgmachuse.fpimm) f |= KPCODE_TF_FPIMM;
    if (tgits) f |= KPCODE_TF_ITS;
    return f;
}

void
outinit(void)
{
    struct kpcode_header h;
    INT prefix[1];
    INT cf;

    kp_inline_refs_v66m = kir_has_inline_v66m();
    h.target_cpu = (INT)tgcpu;
    h.target_arch = (INT)tgarch;
    h.target_flags = pack_target_flags();
    h.asm_dialect = (INT)asmdialect;
    cf = 0;
    if (optobj) cf |= KPCODE_CF_OPTOBJ;
    if (delete) cf |= KPCODE_CF_DELETE;
    if (longidents) cf |= KPCODE_CF_LONGIDENTS;
    h.compile_flags = cf;
    if (kpcode_write_header(out, &h) != 0)
        jerr("Cannot write KPCODED header");
    prefix[0] = (INT)debcsi;
    if (write_string(KPCODE_REC_MODULE_BEGIN, prefix, 1, inpfname,
            (unsigned int)strlen(inpfname)) != 0)
        jerr("Cannot write KPCODED module header");
    kpseg = 1;
    _word_cnt = 0;
}

/* All emitted operations for this external definition have been
** flushed. Drop its pointer identities before KIR frees the graph.
** The consumer also releases the corresponding symbol objects.
** Keep the vector capacity for the next definition. */
void
kpcode_scope_end_v64s(void)
{
    nsymmap = 0;
    write_words(KPCODE_REC_SYMSCOPE_V64S, NULL, 0);
}

void
outdone(int mainf)
{
    SYMBOL *s;
    INT rec[1];
    unsigned int id;

    kp_inline_refs_v66m = 0;
    for (s = symbol != NULL ? symbol->Snext : NULL; s != NULL; s = s->Snext) {
        id = emit_symbol(s);
        rec[0] = (INT)id;
        if (write_words(KPCODE_REC_GLOBAL_SYMBOL, rec, 1) != 0)
            break;
    }
    rec[0] = (INT)mainf;
    write_words(KPCODE_REC_MODULE_END, rec, 1);
    free((char *)symmap);
    symmap = NULL;
    nsymmap = capsymmap = 0;
}

/* A streaming begin stays open across capacity drains, but every
** explicit producer flush closes it before any semantic barrier. */
#if MAXCODE > KPCODE_MAX_FLUSH_SLOTS
#error KGEN ring exceeds KPCODE flush slot limit
#endif
void
kpcode_flush_v63h(int begin)
{
    write_words(begin == 2 ? KPCODE_REC_STREAM_BEGIN_V65L :
        (begin ? KPCODE_REC_FLUSH_BEGIN : KPCODE_REC_FLUSH_END),
        NULL, 0);
}

void
realcode(PCODE *p)
{
    unsigned int sid;

    /* A deleted slot has no operand. Do not retain or dereference a
    ** stale symbol pointer from the allocator's former instruction. */
    if (p->Pop == P_NOP) {
        static PCODE hole;
        p = &hole;
    }
    sid = KPCODE_HAS_SYMBOL(p) ? emit_symbol(p->Pptr) : 0U;
    if (kpcode_write_pcode(out, p, sid) != 0)
        jerr("Cannot write KPCODED pseudo instruction");
    ++_word_cnt;
}

void
kpcode_wide_v63a(const INT *w)
{
    write_words(KPCODE_REC_WIDE_V63A, w, WIDE_WORDS_V63A);
}

void
kpcode_asm_v63b(const INT *w, unsigned int n)
{
    write_words(KPCODE_REC_ASM_V63B, w, n);
}

/* Preserve the entire producer INT just like OUTNUM. */
void
kpcode_init_v63c(int kind, int mode, int size, INT value)
{
    INT rec[3 + KPCODE_INT_CHUNKS];

    rec[0] = kind;
    rec[1] = mode;
    rec[2] = size;
    kpcode_pack_int(rec + 3, value);
    write_words(KPCODE_REC_INIT_V63C, rec, 3 + KPCODE_INT_CHUNKS);
}

void
kpcode_initdiff_v63c(SYMBOL *left, SYMBOL *right, int shift)
{
    INT rec[3];

    rec[0] = (INT)emit_symbol(left);
    rec[1] = (INT)emit_symbol(right);
    rec[2] = shift;
    write_words(KPCODE_REC_INITDIFF_V63C, rec, 3);
}

void
kpcode_scalar_diff_v64w(SYMBOL *left, SYMBOL *right, int bits, int flags)
{
    INT rec[4];
    rec[0] = (INT)emit_symbol(left);
    rec[1] = (INT)emit_symbol(right);
    rec[2] = bits;
    rec[3] = flags;
    write_words(KPCODE_REC_INITDIFF_V63C, rec, 4);
}

void
kpcode_initdiff_run_v63g(SYMBOL *left, SYMBOL *right, int state, int bits)
{
    INT rec[5];

    rec[0] = (INT)emit_symbol(left);
    rec[1] = (INT)emit_symbol(right);
    rec[2] = state;
    rec[3] = bits;
    rec[4] = 0;
    write_words(KPCODE_REC_INITDIFF_V63C, rec, 5);
}

void
kpcode_packed_v63d(const INT *w)
{
    write_words(KPCODE_REC_PACKED_V63D, w, PACKED_RECORD_WORDS_V63D);
}

/* Symbol metadata precedes the switch record. Stream the existing case
** vector without allocating a second MAXCASE-sized word array. */
void
kpcode_switch_v63p(int ac, int tmp, int first, SYMBOL *def,
    struct lablist *cases, int n)
{
    int i;
    unsigned int sid=emit_symbol(def);
    for (i=0;i<n;++i) (void)emit_symbol(cases[i].label);
    if (kpcode_write_record_start(out,KPCODE_REC_SWITCH_V63P,
            SWITCH_HEAD_V63P+2*n) ||
        kpcode_write_word(out,ac) || kpcode_write_word(out,tmp) ||
        kpcode_write_word(out,first) || kpcode_write_word(out,sid) ||
        kpcode_write_word(out,n))
        jerr("Cannot write switch header");
    for (i=0;i<n;++i)
        if (kpcode_write_word(out,cases[i].caseval) ||
            kpcode_write_word(out,symid_raw(cases[i].label)))
            jerr("Cannot write switch case");
}

void
outlab(SYMBOL *s)
{
    INT rec[1];
    rec[0] = (INT)emit_symbol(s);
    write_words(KPCODE_REC_OUTLAB, rec, 1);
}

void
outmidef(SYMBOL *s)
{
    INT rec[1];
    rec[0] = (INT)emit_symbol(s);
    write_words(KPCODE_REC_OUTMIDEF, rec, 1);
}

void
outmiref(SYMBOL *s)
{
    INT rec[1];
    rec[0] = (INT)emit_symbol(s);
    write_words(KPCODE_REC_OUTMIREF, rec, 1);
}

void
kpcode_word36_v65h(SYMBOL *s, INT addend)
{
    INT rec[2];
    rec[0] = (INT)emit_symbol(s);
    rec[1] = addend;
    write_words(KPCODE_REC_WORD36_V65H, rec, 2);
}

void
outptr(SYMBOL *s, int bsize, INT offset)
{
    INT rec[3];
    rec[0] = (INT)emit_symbol(s);
    rec[1] = (INT)bsize;
    rec[2] = offset;
    write_words(KPCODE_REC_OUTPTR, rec, 3);
}

void
outid(char *s)
{
    if (write_string(KPCODE_REC_OUTID, NULL, 0, s,
            (unsigned int)strlen(s)) != 0)
        jerr("Cannot write KPCODED identifier");
}

/* Legacy writer retained for hosted compatibility; native generators
** use initializer layout records instead. KOPT still reads old records. */
#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN
void
outscon(char *s, int len, int bsiz)
{
    INT prefix[2];
    prefix[0] = (INT)len;
    prefix[1] = (INT)bsiz;
    if (write_string(KPCODE_REC_OUTSCON, prefix, 2, s,
            (unsigned int)len) != 0)
        jerr("Cannot write KPCODED string constant");
}
#endif

void
outnum(INT n)
{
    INT rec[KPCODE_INT_CHUNKS];
    kpcode_pack_int(rec, n);
    write_words(KPCODE_REC_OUTNUM, rec, KPCODE_INT_CHUNKS);
}

void
outstr(char *s)
{
    if (write_string(KPCODE_REC_TEXT, NULL, 0, s,
            (unsigned int)strlen(s)) != 0)
        jerr("Cannot write KPCODED text");
}

void
outnstr(char *s, int len)
{
    if (write_string(KPCODE_REC_TEXT, NULL, 0, s, (unsigned int)len) != 0)
        jerr("Cannot write KPCODED text");
}

void
outnl(void)
{
    write_words(KPCODE_REC_OUTNL, NULL, 0);
}

void
outpghdr(void)
{
    write_words(KPCODE_REC_OUTPGHDR, NULL, 0);
}

int
outflt(int typ, INT *ptr, int flags)
{
    INT rec[4];
    rec[2] = ptr[0];
    rec[3] = ptr[1];
    rec[0] = (INT)typ;
    rec[1] = (INT)flags;
    write_words(KPCODE_REC_OUTFLT, rec, 4);
    return typ == TS_FLOAT ? 1 : 2;
}

static int
setseg(int op, int seg)
{
    INT rec[2];
    int old;

    old = kpseg;
    rec[0] = (INT)op;
    rec[1] = (INT)seg;
    write_words(KPCODE_REC_SEGMENT, rec, 2);
    kpseg = seg;
    return old;
}

int codeseg(void) { return setseg(KPCODE_SEG_CODE, 1); }
int dataseg(void) { return setseg(KPCODE_SEG_DATA, -1); }
int bssseg(void) { return setseg(KPCODE_SEG_BSS, -2); }

int
prevseg(int seg)
{
    INT rec[2];
    int old;
    old = kpseg;
    rec[0] = KPCODE_SEG_PREV;
    rec[1] = (INT)seg;
    write_words(KPCODE_REC_SEGMENT, rec, 2);
    kpseg = seg == -2 ? -2 : (seg < 0 ? -1 : 1);
    return old;
}
