/* Exact positive floating literal conversion, shared by KCPP and
** integrated KCC. Diagnostics are carried to the consuming lexer;
** ignored tokens do not become new diagnostics in a split build. */
#ifndef CCFLOATLIT_V63K_H
#define CCFLOATLIT_V63K_H
#include "ccfppack-v63k.h"
/* A fixed decimal grid retains every possible D-format rounding boundary:
** the smallest relevant midpoint has denominator 2^190. 198 decimal
** fractional places suffice, with a sticky bit for all remaining digits.
** Five integer limbs cover the target's 39-digit maximum magnitude.
** Each base-10^9 limb and twice that limb fit in a native word.
*/
#define FPDECBASE 1000000000UL
#define FPDECFRAC 22
#define FPDECLIMBS 27

static int
fp_decimal_nonzero(const unsigned INT *a)
{
    int i;
    for (i=0;i<FPDECLIMBS;++i) if (a[i]) return 1;
    return 0;
}

/* Return the integer carry from doubling the fixed decimal grid. */
static unsigned
fp_decimal_double(unsigned INT *a)
{
    unsigned INT x;
    unsigned carry=0;
    int i;
    for (i=0;i<FPDECLIMBS;++i) {
        x=a[i]*2+carry;
        carry=x>=FPDECBASE;
        a[i]=carry?x-FPDECBASE:x;
    }
    return carry;
}

static int
fp_decimal_half(unsigned INT *a)
{
    unsigned carry=0, next;
    int i;
    for (i=FPDECLIMBS-1;i>=0;--i) {
        next=(unsigned)(a[i]&1);
        a[i]=(a[i]>>1)+(carry?FPDECBASE/2:0);
        carry=next;
    }
    return carry;
}

/* Parse a positive literal. Unary minus is evaluated separately.
** Scan the exponent before converting digits, so very long tokens
** with compensating exponents need no large temporary allocation.
*/
static void
fp_literal_v63k(char *spelling, struct kpt_float_v63k *lit)
{
    char *start=spelling, *p=start, *end, *q;
    INT exponent=0, before=0, digits=0, first=-1, position;
    int hex=0, dot=0, c, negexp=0, single=0, digit, e, i, sticky=0;
    unsigned long long f=0;
    unsigned INT a[FPDECLIMBS];
    lit->kind = KPT_FP_DOUBLE;
    lit->status = KPT_FP_OK;
    lit->hex = 0;
    lit->word[0] = lit->word[1] = 0;
    if (!p) goto bad;
    if (p[0]=='0' && (p[1]=='x'||p[1]=='X')) {
        hex=1; p+=2; start=p;
        lit->hex=1;
    }
    for (;;) {
        c=*p;
        if (c=='.' && !dot) { dot=1; ++p; continue; }
        if (!(hex?isxdigit(c):isdigit(c))) break;
        digit=hex?toint((char)c):c-'0';
        if (digit && first<0) first=digits;
        ++digits;
        if (!dot) ++before;
        ++p;
    }
    end=p;
    if (!digits) goto bad;
    if ((hex && (*p=='p'||*p=='P')) ||
        (!hex && (*p=='e'||*p=='E'))) {
        ++p;
        if (*p=='+'||*p=='-') negexp=*p++=='-';
        if (!isdigit(*p)) goto bad;
        while (isdigit(*p)) {
            /* Saturate beyond any possible source-token compensation.
            ** The token itself is bounded by the compiler's input arena. */
            if (exponent<100000000L)
                exponent=exponent*10+(*p-'0');
            ++p;
        }
    } else if (hex) goto bad;
    if (negexp) exponent=-exponent;
    lit->kind=KPT_FP_DOUBLE;
    if (*p=='f'||*p=='F') { lit->kind=KPT_FP_FLOAT; single=1; ++p; }
    else if (*p=='l'||*p=='L') { lit->kind=KPT_FP_LONGDOUBLE; ++p; }
    if (*p) goto bad;
    lit->word[0]=lit->word[1]=0;
    if (first<0) return;

    if (hex) {
        int nbits=0, guard=0;
        /* Leading nonzero digit establishes the exact binary exponent.
        ** Retain 62 bits, the first discarded bit and sticky. */
        for (q=start;q<end;++q) {
            if (*q=='.') continue;
            digit=toint(*q);
            for (i=3;i>=0;--i) {
                c=(digit>>i)&1;
                if (!nbits && !c) continue;
                if (!nbits) {
                    position=4*(before-first-1)+i+1+exponent+128;
                    if (position>255) goto overflow;
                    /* Allow a rounding carry into biased exponent zero. */
                    if (position < -1) return;
                    e=(int)position;
                }
                if (nbits<62) f=(f<<1)|c;
                else if (nbits==62) guard=c;
                else sticky|=c;
                if (nbits<63) ++nbits;
            }
        }
        while (nbits<62) { f<<=1; ++nbits; }
        if (fp_pack_core_v63k(lit->word,f,e,0,single,
            guard?(sticky?1:0):(sticky?-1:-2),0) != 0)
            lit->status=single?KPT_FP_OVERFLOW_F:KPT_FP_OVERFLOW_D;
        return;
    }

    /* Decimal position of the first nonzero digit. Reject obviously
    ** out-of-range values before building the bounded fixed grid. */
    position=before-first-1+exponent;
    if (position>38) goto overflow;
    if (position < -40) return;
    for (i=0;i<FPDECLIMBS;++i) a[i]=0;
    position=before-1+exponent+9*FPDECFRAC;
    for (q=start;q<end;++q) {
        unsigned INT scale;
        if (*q=='.') continue;
        digit=*q-'0';
        if (digit) {
            if (position<0) sticky=1;
            else if (position<9*FPDECLIMBS) {
                i=(int)(position%9);
                scale=1;
                while (i--) scale*=10;
                a[position/9]+=(unsigned INT)digit*scale;
            }
        }
        --position;
    }
    e=128;
    /* Normalize to [0.5,1) without intermediate floating rounding. */
    for (;;) {
        for (i=FPDECLIMBS-1;i>=FPDECFRAC && !a[i];--i) ;
        if (i<FPDECFRAC) break;
        sticky|=fp_decimal_half(a);
        ++e;
    }
    while (a[FPDECFRAC-1]<FPDECBASE/2) {
        fp_decimal_double(a);
        --e;
    }
    /* Extract binary fraction by exact doubling and subtraction of 1. */
    for (i=0;i<62;++i) {
        fp_decimal_double(a);
        f=(f<<1)|a[FPDECFRAC];
        a[FPDECFRAC]=0;
    }
    fp_decimal_double(a);
    c=(int)a[FPDECFRAC]; a[FPDECFRAC]=0;
    sticky|=fp_decimal_nonzero(a);
    if (fp_pack_core_v63k(lit->word,f,e,0,single,
        c?(sticky?1:0):(sticky?-1:-2),0) != 0)
        lit->status=single?KPT_FP_OVERFLOW_F:KPT_FP_OVERFLOW_D;
    return;
overflow:
    lit->kind=KPT_FP_DOUBLE;
    lit->status=single?KPT_FP_OVERFLOW_F:KPT_FP_OVERFLOW_D;
    return;
bad:
    lit->kind=KPT_FP_DOUBLE;
    lit->status=KPT_FP_BAD;
    lit->word[0]=lit->word[1]=0;
    return;
}

#endif
