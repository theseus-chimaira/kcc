/* Shared exact target floating rounding. No parser types or diagnostics.
** Returns -1 on exponent overflow, with a zero result. */
#ifndef CCFPPACK_V63K_H
#define CCFPPACK_V63K_H
#define FPKBIT(n) (1ULL << (n))
#define FPKM35 ((unsigned INT)0377777777777ULL)
#define FPKSIGN ((unsigned INT)0400000000000ULL)
#define FPKM36 ((unsigned INT)0777777777777ULL)

static int
fp_pack_core_v63k(INT *w, unsigned long long f, int e, int neg,
             int single, int tail, int mode)
{
    unsigned INT h,l;
    if (single) {
        unsigned long long lost=f&(FPKBIT(35)-1);
        f>>=35;
        /* An exact midpoint plus any nonzero tail is above half. */
        if (lost==FPKBIT(34)) tail=tail==-2?0:1;
        else tail=lost<FPKBIT(34)?-1:1;
    }
    if (mode!=2 && (tail>0 ||
        (tail==0 && (mode==3 || (mode==1?!neg:(f&1)))))) ++f;
    if (f >= FPKBIT(single?27:62)) { f>>=1; ++e; }
    /* Biased exponent zero is valid for normalized fractions. */
    if (!f || e<0) { w[0]=w[1]=0; return 0; }
    if (e>255) {
        w[0]=w[1]=0;
        return -1;
    }
    if (single) f<<=35;
    h=((unsigned INT)e<<27)|(unsigned INT)(f>>35);
    l=(unsigned INT)f&FPKM35;
    if (neg) {
        l=(-l)&FPKM35;
        h=(~h+(l==0))&FPKM36;
        if (!single) l|=FPKSIGN;
    }
    w[0]=(INT)h; w[1]=(INT)l;
    return 0;
}

#undef FPKBIT
#undef FPKM35
#undef FPKSIGN
#undef FPKM36
#endif
