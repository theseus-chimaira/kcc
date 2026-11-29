/* CCPPOUT.C - compact cooked-token stream writer for split native KCC */

#include "cc.h"
#include "cclex.h"
#include "ccphase.h"
#include "ccchar.h"
#include "ccfloatlit-v63k.h"
#include <string.h>
#include "ccattr-v63r.h"
#include "cckeyword-v63s.h"

extern int nextpp(void);
static int
putbyte(FILE *fp, unsigned int v)
{
    return fputc((int)(v & 0377U), fp) == EOF ? -1 : 0;
}

static int
put16(FILE *fp, unsigned int v)
{
    return putbyte(fp, v >> 8) || putbyte(fp, v) ? -1 : 0;
}

static int
put18(FILE *fp, unsigned int v)
{
    return putbyte(fp, v >> 16) || putbyte(fp, v >> 8) || putbyte(fp, v)
        ? -1 : 0;
}

static int
putchars(FILE *fp, const char *s, unsigned int n)
{
    while (n-- != 0U)
        if (putbyte(fp, (unsigned int)(unsigned char)*s++) != 0)
            return -1;
    return 0;
}

static int
token_has_text(int tok)
{
    switch (tok) {
    case T_IDENT:
    case T_ICONST:
    case T_FCONST:
    case T_CCONST:
    case T_SCONST:
    case T_UNKNWN:
        return 1;
    default:
        return 0;
    }
}

static int
put_location(FILE *fp)
{
    unsigned int n;

    n = (unsigned int)strlen(inpfname);
    if (n > KCC_PHASE_MAX_PAYLOAD)
        return -1;
    if (putbyte(fp, KCC_PHASE_LOCATION) != 0 ||
        put18(fp, (unsigned int)fline) != 0 ||
        put18(fp, (unsigned int)tline) != 0 ||
        put18(fp, (unsigned int)page) != 0 ||
        put18(fp, (unsigned int)line) != 0 ||
        put16(fp, n) != 0)
        return -1;
    return putchars(fp, inpfname, n);
}

static int
putword_v63l(FILE *fp, unsigned INT word)
{
    int shift;
    for (shift=32;shift>=0;shift-=8)
        if (putbyte(fp, word>>shift)) return -1;
    return 0;
}

/* Narrow integer records need only one target word. */
static int
put_integer_v63l(FILE *fp)
{
    struct kpt_int_v63l lit;
    unsigned int n, prefix;
    char *s = curval.cp;

    if (!s || !*s) return -1;
    int_literal_v63l(s, &lit);
    n = lit.status & KPT_INT_SPELLING ? (unsigned int)strlen(s) : 0;
    prefix = KPT_INT_PREFIX(lit.kind);
    if (n > KCC_PHASE_MAX_PAYLOAD - prefix ||
        putbyte(fp, T_ICONST) || put16(fp, n+prefix) ||
        putbyte(fp, lit.kind) || putbyte(fp, lit.status) ||
        putbyte(fp, attralign_v63m(s)) ||
        putword_v63l(fp, (unsigned INT)lit.word[0]) ||
        (lit.kind >= KPT_INT_LL &&
         putword_v63l(fp, (unsigned INT)lit.word[1])))
        return -1;
    return putchars(fp, s, n);
}

/* Store target words in five octets (only four bits in the first).
** Carry the lexical diagnostic rather than reporting it here. */
static int
put_float_v63k(FILE *fp)
{
    struct kpt_float_v63k lit;
    int i;

    fp_literal_v63k(curval.cp, &lit);
    if (putbyte(fp, T_FCONST) || put16(fp, KPT_FP_BYTES) ||
        putbyte(fp, lit.kind) || putbyte(fp, lit.status) ||
        putbyte(fp, lit.hex))
        return -1;
    for (i=0;i<2;++i)
        if (putword_v63l(fp, (unsigned INT)lit.word[i])) return -1;
    return 0;
}

static int
put_token(FILE *fp, int tok)
{
    char *s;
    unsigned int n;

    if (tok == T_FCONST) return put_float_v63k(fp);
    if (tok == T_ICONST) return put_integer_v63l(fp);
    s = NULL;
    if (token_has_text(tok))
        s = curval.cp;
    n = 0U;
    if (s != NULL)
        n = (unsigned int)strlen(s);
    if (tok == T_IDENT && n && n < KCC_PHASE_MAX_PAYLOAD) {
        int kind = attrclass_v63r(s,n);
        int keyword = kwclass_v63s(s);
        if (keyword && n <= KCC_PHASE_MAX_PAYLOAD-2) {
            if (putbyte(fp,KPT_KEYWORD_V63S) || put16(fp,n+2) ||
                putbyte(fp,keyword) || putbyte(fp,kind)) return -1;
            return putchars(fp,s,n);
        }
        if (kind) {
            if (putbyte(fp,KPT_ATTR_IDENT_V63R) || put16(fp,n+1) ||
                putbyte(fp,kind)) return -1;
            return putchars(fp,s,n);
        }
    }
    if (tok <= 0 || tok >= NTOKDEFS || tok == KCC_PHASE_LOCATION ||
        n > KCC_PHASE_MAX_PAYLOAD)
        return -1;
    if (putbyte(fp, (unsigned int)tok) != 0 || put16(fp, n) != 0)
        return -1;
    return n != 0U ? putchars(fp, s, n) : 0;
}

int
ppstream_write(FILE *fp)
{
    char lastfile[FNAMESIZE];
    int lastfline;
    int lasttline;
    int lastpage;
    int lastline;
    int tok;

    if (putbyte(fp, KCC_PHASE_MAGIC_0) != 0 ||
        putbyte(fp, KCC_PHASE_MAGIC_1) != 0 ||
        putbyte(fp, KCC_PHASE_MAGIC_2) != 0 ||
        putbyte(fp, KCC_PHASE_MAGIC_3) != 0)
        return -1;

    kwinit_v63s();
    lastfile[0] = 0;
    lastfline = -1;
    lasttline = -1;
    lastpage = -1;
    lastline = -1;
    for (;;) {
        tok = nextpp();
        if (fline != lastfline || tline != lasttline ||
            page != lastpage || line != lastline ||
            strcmp(lastfile, inpfname) != 0) {
            if (put_location(fp) != 0)
                return -1;
            strncpy(lastfile, inpfname, FNAMESIZE - 1);
            lastfile[FNAMESIZE - 1] = 0;
            lastfline = fline;
            lasttline = tline;
            lastpage = page;
            lastline = line;
        }
        if (put_token(fp, tok) != 0)
            return -1;
        if (tok == T_EOF)
            break;
    }
    return ferror(fp) ? -1 : 0;
}
