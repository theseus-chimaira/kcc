/* CCPPIN.C - compact cooked-token stream reader for split native KCC */

#include "cc.h"
#include "cclex.h"
#include "ccphase.h"
#include <stdlib.h>
#include <string.h>

extern SYMBOL *symfind(char *, int);

static char *tokbuf;
static unsigned int tokcap;
static int pushed;
static int stream_eof;

static int
getbyte(FILE *fp)
{
    int c;

    c = getc(fp);
    return c == EOF ? -1 : (c & 0377);
}

static int
get16(FILE *fp, unsigned int *vp)
{
    int a;
    int b;

    a = getbyte(fp);
    b = getbyte(fp);
    if (a < 0 || b < 0)
        return -1;
    *vp = ((unsigned int)a << 8) | (unsigned int)b;
    return 0;
}

static int
get18(FILE *fp, unsigned int *vp)
{
    int a;
    int b;
    int c;

    a = getbyte(fp);
    b = getbyte(fp);
    c = getbyte(fp);
    if (a < 0 || b < 0 || c < 0)
        return -1;
    *vp = (((unsigned int)a & 3U) << 16) |
        ((unsigned int)b << 8) | (unsigned int)c;
    return 0;
}

static int
getchars(FILE *fp, char *dst, unsigned int n)
{
    int c;

    while (n-- != 0U) {
        c = getbyte(fp);
        if (c < 0)
            return -1;
        *dst++ = (char)c;
    }
    *dst = 0;
    return 0;
}

static int
ensure_tokbuf(unsigned int n)
{
    char *p;
    unsigned int cap;

    if (n + 1U <= tokcap)
        return 0;
    cap = tokcap != 0U ? tokcap : 64U;
    while (cap < n + 1U) {
        if (cap > KCC_PHASE_MAX_PAYLOAD / 2U) {
            cap = KCC_PHASE_MAX_PAYLOAD + 1U;
            break;
        }
        cap *= 2U;
    }
    p = (char *)realloc(tokbuf, (size_t)cap);
    if (p == NULL)
        return -1;
    tokbuf = p;
    tokcap = cap;
    return 0;
}

void
ppinit(void)
{
    int a;
    int b;
    int c;
    int d;

    pushed = 0;
    stream_eof = 0;
    eof = 0;
    a = getbyte(in);
    b = getbyte(in);
    c = getbyte(in);
    d = getbyte(in);
    if (a != KCC_PHASE_MAGIC_0 || b != KCC_PHASE_MAGIC_1 ||
        c != KCC_PHASE_MAGIC_2 || d != KCC_PHASE_MAGIC_3)
        jerr("Input is not a KCC KPTA preprocessor stream");
}

int
nextpp(void)
{
    int tag;
    unsigned int n;
    unsigned int fl;
    unsigned int tl;
    unsigned int pg;
    unsigned int ln;

    if (pushed) {
        pushed = 0;
        return curpp;
    }

    /* T_EOF is a terminal lexer state, not merely another record.  Native
     * DAIMOS files contain complete 36-bit words, so a byte-oriented KPTA
     * stream can have up to three zero padding bytes after its final record.
     * Parsers are allowed to request EOF repeatedly; never expose that
     * physical container padding as token data. */
    if (stream_eof)
        return T_EOF;

    for (;;) {
        tag = getbyte(in);
        if (tag < 0)
            jerr("Unexpected EOF in KCC preprocessor stream");

        if (tag == KCC_PHASE_LOCATION) {
            if (get18(in, &fl) != 0 || get18(in, &tl) != 0 ||
                get18(in, &pg) != 0 || get18(in, &ln) != 0 ||
                get16(in, &n) != 0 || n >= FNAMESIZE ||
                ensure_tokbuf(n) != 0 || getchars(in, tokbuf, n) != 0)
                jerr("Corrupt location record in KCC preprocessor stream");
            fline = (int)fl;
            tline = (int)tl;
            page = (int)pg;
            line = (int)ln;
            _ch_cpy = '\n';
            {
                unsigned int i;
                for (i = 0U; i <= n; ++i)
                    inpfname[i] = tokbuf[i];
            }
            continue;
        }

        if (tag != KPT_ATTR_EVENT_V63T && tag != KPT_ATTR_INTDIAG_V63T && tag != KPT_KEYWORD_V63S && (tag <= 0 || tag >= NTOKDEFS))
            jerr("Corrupt token type %d in KCC preprocessor stream", tag);
        if (get16(in, &n) != 0)
            jerr("Corrupt token record in KCC preprocessor stream");
        if (ensure_tokbuf(n) != 0 || getchars(in, tokbuf, n) != 0)
            jerr("Corrupt token record in KCC preprocessor stream");

        if (tag == T_FCONST &&
            (n != KPT_FP_BYTES ||
             (unsigned char)tokbuf[0] > KPT_FP_LONGDOUBLE ||
             (unsigned char)tokbuf[1] > KPT_FP_OVERFLOW_D ||
             (unsigned char)tokbuf[2] > 1 ||
             (unsigned char)tokbuf[3] > 017 ||
             (unsigned char)tokbuf[8] > 017))
            jerr("Corrupt floating token in KCC preprocessor stream");

        if (tag == T_ICONST || tag == KPT_ATTR_INTDIAG_V63T) {
            unsigned int kind, prefix;
            if (n < 7)
                jerr("Corrupt integer token in KCC preprocessor stream");
            kind = (unsigned char)tokbuf[0];
            prefix = KPT_INT_PREFIX(kind);
            if (kind > KPT_INT_ULL || n < prefix ||
                (unsigned char)tokbuf[2] >
                    (kind >= KPT_INT_LL ? 7 : 017) ||
                (kind >= KPT_INT_LL && (unsigned char)tokbuf[7] > 017) ||
                ((tokbuf[1] & KPT_INT_SPELLING) ?
                    n == prefix || strlen(tokbuf+prefix) != n-prefix :
                    n != prefix))
                jerr("Corrupt integer token in KCC preprocessor stream");
        }

        if (tag==KPT_ATTR_EVENT_V63T) {
            unsigned int e=(unsigned char)tokbuf[0], v;
            if (!n || e>ATTR_UNSUPPORTED_V63T)
                jerr("Corrupt attribute event");
            if (e==ATTR_ALIGN_V63T || e==ATTR_WIDTH_V63T) {
                v=(unsigned char)tokbuf[1];
                if (n!=2 || (e==ATTR_ALIGN_V63T ?
                    (v!=1 && v!=2 && v!=4) :
                    (v!=6 && v!=7 && v!=8 && v!=9 && v!=16 &&
                     v!=18 && v!=32 && v!=36)))
                    jerr("Corrupt attribute event operand");
            } else if (e>=ATTR_UNKNOWN_V63T) {
                if (n<2 || strlen(tokbuf+1)!=n-1)
                    jerr("Corrupt attribute event name");
            } else if (n!=1) jerr("Corrupt attribute event length");
        }

        curpp = tag;
        curptr = NULL;
        curval.cp = n != 0U ? tokbuf : NULL;
        if (tag == KPT_KEYWORD_V63S) {
            unsigned int k=(unsigned char)tokbuf[0];
            if (n!=1 || !k || k>=NTOKDEFS ||
                tok[k].tktype<TKTY_RWTYPE || tok[k].tktype>TKTY_RWOP)
                jerr("Corrupt keyword token");
            curpp=k;
            curval.cp=NULL;
        }
        cursym = curpp == T_IDENT && curval.cp != NULL && *curval.cp != SPC_IDQUOT
            ? symfind(curval.cp, 1) : NULL;
        if (curpp == T_EOF) {
            stream_eof = 1;
            eof = 1;
        }
        return curpp;
    }
}

void
pushpp(void)
{
    if (pushed)
        jerr("KCC preprocessor stream pushback overflow");
    pushed = 1;
}
