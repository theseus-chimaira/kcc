/* CCKPWRITE.C - bounded KPCODED stream writer */

#include "cckpcode.h"
#include "ccucnid-v66t.h"
#include <string.h>

static int
putoctet(FILE *fp, unsigned int v)
{
    return fputc((int)(v & 0377U), fp) == EOF ? -1 : 0;
}

int
kpcode_write_word(FILE *fp, INT value)
{
    unsigned INT v;

    v = ((unsigned INT)value) & KPCODE_WORD_MASK;
    if (putoctet(fp, (unsigned int)(v >> 32)) != 0 ||
        putoctet(fp, (unsigned int)(v >> 24)) != 0 ||
        putoctet(fp, (unsigned int)(v >> 16)) != 0 ||
        putoctet(fp, (unsigned int)(v >> 8)) != 0 ||
        putoctet(fp, (unsigned int)v) != 0)
        return -1;
    return 0;
}

void
kpcode_pack_int(INT *dst, INT value)
{
    unsigned INT u;
    int i;

    u = (unsigned INT)value;
    for (i = 0; i < 4; ++i) {
        dst[i] = (INT)(u & 0777777U);
        u >>= 18;
    }
}

int
kpcode_write_header(FILE *fp, const struct kpcode_header *h)
{
    const char *p;

    for (p = KPCODE_MAGIC; *p != '\0'; ++p)
        if (putoctet(fp, (unsigned int)(unsigned char)*p) != 0)
            return -1;
    if (kpcode_write_word(fp, (INT)KPCODE_VERSION) != 0 ||
        kpcode_write_word(fp, h->target_cpu) != 0 ||
        kpcode_write_word(fp, h->target_arch) != 0 ||
        kpcode_write_word(fp, h->target_flags) != 0 ||
        kpcode_write_word(fp, h->asm_dialect) != 0 ||
        kpcode_write_word(fp, h->compile_flags) != 0)
        return -1;
    return 0;
}

/* Start a bounded record whose payload can be streamed directly. */
int
kpcode_write_record_start(FILE *fp, unsigned int kind, unsigned int nwords)
{
    if (!kind || nwords>KPCODE_MAX_RECORD_WORDS) return -1;
    return kpcode_write_word(fp,(INT)kind) ||
        kpcode_write_word(fp,(INT)nwords) ? -1 : 0;
}

int
kpcode_write_record(FILE *fp, unsigned int kind, const INT *words,
    unsigned int nwords)
{
    unsigned int i;
    if (kpcode_write_record_start(fp,kind,nwords)!=0) return -1;
    for (i = 0; i < nwords; ++i)
        if (kpcode_write_word(fp, words[i]) != 0)
            return -1;
    return 0;
}

int
kpcode_write_symbol(FILE *fp, unsigned int id, const SYMBOL *s)
{
    INT words[9 + ((IDENTSIZE + 3) / 4)];
    unsigned int n, i, j;
    unsigned INT packed;

    if (id == 0U || s == NULL)
        return -1;
    n = 0;
    while (n < IDENTSIZE && s->Sname[n] != '\0')
        ++n;
    words[0] = (INT)id;
    words[1] = (INT)s->Sclass;
    words[2] = (INT)s->Sflags;
    words[3] = (INT)s->Sreg;
    words[4] = (INT)s->Srefs;
    words[5] = (INT)s->Sinit;
    words[6] = (INT)s->Sused;
    words[7] = (INT)n;
    for (i = 0; i < n; i += 4) {
        packed = 0;
        for (j = 0; j < 4 && i + j < n; ++j)
            packed |= (unsigned INT)(unsigned char)s->Sname[i+j]
                << (24 - 8*j);
        words[8 + i/4] = (INT)packed;
    }
    i = 8 + (n + 3)/4;
    if (UCN_MAPPED_INTERNAL_V66T(s->Sname) && (s->Sclass == SC_INTREF ||
        s->Sclass == SC_INTDEF || s->Sclass == SC_INLINK))
        words[i++] = s->Smaplab;
    return kpcode_write_record(fp, KPCODE_REC_SYMBOL, words, i);
}

int
kpcode_write_pcode(FILE *fp, const PCODE *p, unsigned int symid)
{
    INT words[KPCODE_PCODE_WORDS];
#ifndef __COMPILER_KCC__
    int mode;
#endif

    if (p == NULL)
        return -1;
    if (KPCODE_HAS_SYMBOL(p)) {
        if ((p->Pptr == NULL) != (symid == 0U))
            return -1;
    } else if (symid != 0U)
        return -1;
    words[KPCODE_PCODE_PTYPE] = (INT)p->Ptype;
    words[KPCODE_PCODE_POP] = (INT)p->Pop;
    words[KPCODE_PCODE_PREG] = (INT)p->Preg;
    words[KPCODE_PCODE_REG2] = (INT)p->p_reg2;
    words[KPCODE_PCODE_SYMID] = (INT)symid;
    kpcode_pack_int(&words[KPCODE_PCODE_OFFSET0], p->p_off);
#ifdef __COMPILER_KCC__
    kpcode_pack_int(&words[KPCODE_PCODE_AUX00], p->p_u.p_di[0]);
    kpcode_pack_int(&words[KPCODE_PCODE_AUX10], p->p_u.p_di[1]);
#else
    mode = p->Ptype & PTF_ADRMODE;
    if (mode == PTA_FCONST) {
        /* KPCODE v3: compact, host-independent 36-bit target word. */
        kpcode_pack_int(&words[KPCODE_PCODE_AUX00], p->Pfloatword);
        kpcode_pack_int(&words[KPCODE_PCODE_AUX10], 0);
    } else if (mode == PTA_DCONST || mode == PTA_DCONST1 ||
               mode == PTA_DCONST2) {
        kpcode_pack_int(&words[KPCODE_PCODE_AUX00], p->Pdouble1);
        kpcode_pack_int(&words[KPCODE_PCODE_AUX10], p->Pdouble2);
    } else {
        kpcode_pack_int(&words[KPCODE_PCODE_AUX00], p->p_u.p_int);
        kpcode_pack_int(&words[KPCODE_PCODE_AUX10], 0);
    }
#endif
    return kpcode_write_record(fp, KPCODE_REC_PCODE, words,
        KPCODE_PCODE_WORDS);
}
