/* CCPPOUT.C - compact cooked-token stream writer for split native KCC */

#include "cc.h"
#include "cclex.h"
#include "ccphase.h"
#include "ccchar.h"
#include "ccfloatlit-v63k.h"
#include <string.h>
#include "ccattr-v63r.h"
#include "cckeyword-v63s.h"

extern int nextpp(void), nextpp_rawident_v63t(void);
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

static int attr_event_v63t(FILE *,int,int,const char *);

/* Reuse the deferred attribute event transport. The C lexer reports
** these errors only when it consumes them; raw ignored tokens never
** trigger a lexical diagnostic. Keep the two spelling-dependent
** messages distinct to avoid allocating a formatted message buffer. */
static int
intdiag_v64g(FILE *fp, int status, const char *spelling)
{
    static const char *const messages[] = {
        "Integer constant too long", NULL, NULL,
        "Binary constant cannot have digits other than 0 or 1",
        "Octal constant cannot have '8' or '9'",
        "Bad integer constant suffix", "Invalid floating point constant",
        "Integer constant overflow",
        "Wide integer constant truncated to 71 bits"
    };
    int i, event;
    const char *msg;
    for (i=0;status;++i,status>>=1) {
        if (!(status&1)) continue;
        msg=messages[i];
        event=i==8 ? ATTR_LEX_WIDE_OVERFLOW_V65T : ATTR_LEX_ERROR_V64G;
        if (!msg) {
            msg=spelling;
            event=i==1 ? ATTR_LEX_HEX_V64G : ATTR_LEX_BINARY_V64G;
        }
        if (attr_event_v63t(fp,event,0,msg)) return -1;
    }
    return 0;
}

/* Narrow integer records need only one target word. */
static int
put_integer_v64g(FILE *fp)
{
    struct kpt_int_v63l lit;
    char *s = curval.cp;
    if (!s || !*s) return -1;
    int_literal_v63l(s, &lit);
    if (lit.status && intdiag_v64g(fp,lit.status,s)) return -1;
    return putbyte(fp,T_ICONST) || put16(fp,KPT_INT_PREFIX(lit.kind)) ||
        putbyte(fp,lit.kind) || putword_v63l(fp,(unsigned INT)lit.word[0]) ||
        (lit.kind>=KPT_INT_LL && putword_v63l(fp,(unsigned INT)lit.word[1]))
        ? -1 : 0;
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
put_token(FILE *fp, int tok, int keyword)
{
    char *s;
    unsigned int n;

    if (tok == T_FCONST) return put_float_v63k(fp);
    if (tok == T_ICONST) return put_integer_v64g(fp);
    s = NULL;
    if (token_has_text(tok))
        s = curval.cp;
    n = 0U;
    if (s != NULL)
        n = (unsigned int)strlen(s);
    if (keyword)
        return putbyte(fp,KPT_KEYWORD_V63S) || put16(fp,1) ||
            putbyte(fp,keyword) ? -1 : 0;
    if (tok <= 0 || tok >= NTOKDEFS || tok == KCC_PHASE_LOCATION ||
        n > KCC_PHASE_MAX_PAYLOAD)
        return -1;
    if (putbyte(fp, (unsigned int)tok) != 0 || put16(fp, n) != 0)
        return -1;
    return n != 0U ? putchars(fp, s, n) : 0;
}

/* Keep the scanner streaming: no attribute token list or second literal
** pool. Location records are emitted by the caller before each event.
** Parser-owned conflicts and placement are intentionally not resolved here. */
struct attrscan_v63t {
    int depth, size, width, aligned, bracket;
};

static int
attr_event_v63t(FILE *fp,int event,int operand,const char *name)
{
    unsigned int n=name ? strlen(name) : 0;
    int hasarg=event==ATTR_ALIGN_V63T || event==ATTR_WIDTH_V63T;
    if (n>KCC_PHASE_MAX_PAYLOAD-1 ||
        putbyte(fp,KPT_ATTR_EVENT_V63T) || put16(fp,1+n+hasarg) ||
        putbyte(fp,event)) return -1;
    if (hasarg) return putbyte(fp,operand);
    return n ? putchars(fp,name,n) : 0;
}

/* Return 1 when consumed, 0 to emit the original token, -1 on I/O error.
** depth=-1 expects the first parenthesis. A failed lookahead is not
** consumed. The bracket state protects raw [[...]] contents. */
static int
attr_scan_v63t(FILE *fp,struct attrscan_v63t *s,int t,int keyword)
{
    int k,a;
    struct kpt_int_v63l lit;
    if (!s->depth) {
        if (s->bracket>=2) {
            if (t==T_RBRACK) {
                if (s->bracket==3) s->bracket=0;
                else s->bracket=3;
            } else s->bracket=2;
            return 0;
        }
        if (t==T_LBRACK) {
            ++s->bracket;
            return 0;
        }
        s->bracket=0;
        if (t!=T_IDENT || !curval.cp) return 0;
        if (keyword!=T_ATTRIBUTE && keyword!=T_ATTRIBUTE2) return 0;
        s->depth=-1;
        s->size=s->width=s->aligned=0;
        return attr_event_v63t(fp,ATTR_BARRIER_V63T,0,NULL) ? -1 : 1;
    }
    if (s->depth<0) {
        if (t==T_WSP || t==T_EOL) return 1;
        if (t==T_LPAREN) { s->depth=1; return 1; }
        s->depth=0;
        if (attr_event_v63t(fp,ATTR_BAD_SYNTAX_V63T,0,NULL)) return -1;
        return attr_scan_v63t(fp,s,t,keyword);
    }
    if (t==T_EOF) {
        s->depth=0;
        return attr_event_v63t(fp,ATTR_BAD_SYNTAX_V63T,0,NULL) ? -1 : 0;
    }
    if (s->size && t!=T_WSP && t!=T_EOL) {
        if (s->size==1 && s->depth==2 && t==T_LPAREN)
            s->size=2;
        else if (s->size==2 && s->depth==3 && t==T_ICONST) {
            int_literal_v63l(curval.cp,&lit);
            if (lit.status && intdiag_v64g(fp,lit.status,curval.cp))
                return -1;
            s->width=(lit.kind>=KPT_INT_LL && lit.word[1]) ? 0 :
                (lit.word[0]==6 || lit.word[0]==7 || lit.word[0]==8 ||
                 lit.word[0]==9 || lit.word[0]==16 || lit.word[0]==18 ||
                 lit.word[0]==32 || lit.word[0]==36) ? (int)lit.word[0] : 0;
            if (!s->width && attr_event_v63t(fp,ATTR_BAD_WIDTH_V63T,0,NULL))
                return -1;
            s->size=3;
        } else if (s->size==3 && s->depth==3 && t==T_RPAREN) {
            if (s->width && attr_event_v63t(fp,ATTR_WIDTH_V63T,s->width,NULL))
                return -1;
            s->size=0;
        } else {
            if (attr_event_v63t(fp,ATTR_BAD_ARG_V63T,0,NULL)) return -1;
            s->size=0;
        }
    }
    if (t==T_LPAREN) ++s->depth;
    else if (t==T_RPAREN) {
        if (--s->depth<3) s->aligned=0;
    } else if (t==T_COMMA && s->depth==2) s->aligned=0;
    else if (t==T_IDENT && s->depth==2 && curval.cp) {
        s->aligned=0;
        k=attrclass_v63r(curval.cp,strlen(curval.cp));
        switch (k) {
        case KPT_ATTR_NORETURN: a=ATTR_NORETURN_V63T; break;
        case KPT_ATTR_NOINSTR_V66F: a=ATTR_NOINSTR_V66F; break;
        case KPT_ATTR_NOINLINE: a=ATTR_NOINLINE_V63T; break;
        case KPT_ATTR_PACKED: a=ATTR_PACKED_V63T; break;
        case KPT_ATTR_SIZE: s->size=1; return 1;
        case KPT_ATTR_ALIGNED:
            s->aligned=1;
            return attr_event_v63t(fp,ATTR_ALIGN_V63T,4,NULL) ? -1 : 1;
        case KPT_ATTR_IGNORED: return 1;
        default:
            a=k==KPT_ATTR_UNSUPPORTED ? ATTR_UNSUPPORTED_V63T : ATTR_UNKNOWN_V63T;
            return attr_event_v63t(fp,a,0,curval.cp) ? -1 : 1;
        }
        if (attr_event_v63t(fp,a,0,NULL)) return -1;
    } else if (t==T_ICONST && s->depth==3 && s->aligned && curval.cp) {
        a=attralign_v63m(curval.cp);
        if (a>0 && attr_event_v63t(fp,ATTR_ALIGN_V63T,a>2?4:a,NULL))
            return -1;
    }
    return 1;
}

int
ppstream_write(FILE *fp)
{
    char lastfile[FNAMESIZE];
    int lastfline;
    int lasttline;
    int lastpage;
    int lastline;
    int tok, consumed, keyword;
    struct attrscan_v63t scan = {0,0,0,0,0};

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
        tok = scan.depth>0 ? nextpp_rawident_v63t() : nextpp();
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
        keyword=tok==T_IDENT && curval.cp ? kwclass_v63s(curval.cp) : 0;
        consumed=attr_scan_v63t(fp,&scan,tok,keyword);
        if (consumed<0) return -1;
        if (!consumed && put_token(fp, tok, keyword) != 0)
            return -1;
        if (tok == T_EOF)
            break;
    }
    return ferror(fp) ? -1 : 0;
}
