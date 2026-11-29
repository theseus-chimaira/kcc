/* Reserved word classification for the final preprocessor stream.
** Build a compact sorted index once, using the same dialect rules
** as the integrated compiler's historical keyword symbol table.
*/
#ifndef CCKEYWORD_V63S_H
#define CCKEYWORD_V63S_H
struct keyword_v63s {
    const char *name;
    unsigned char token;
    unsigned short flags;
};
#define KW_TKTY_NULL(n,s,p)
#define KW_TKTY_PRIMARY(n,s,p)
#define KW_TKTY_UNOP(n,s,p)
#define KW_TKTY_BOOLUN(n,s,p)
#define KW_TKTY_BINOP(n,s,p)
#define KW_TKTY_BOOLOP(n,s,p)
#define KW_TKTY_ASOP(n,s,p)
#define KW_TKTY_TERNARY(n,s,p)
#define KW_TKTY_SEQ(n,s,p)
#define KW_TKTY_RWTYPE(n,s,p) {s,n,p},
#define KW_TKTY_RWSC(n,s,p) {s,n,p},
#define KW_TKTY_RWCOMP(n,s,p) {s,n,p},
#define KW_TKTY_RWOP(n,s,p) {s,n,p},
static const struct keyword_v63s keywords_v63s[] = {
#define tokdef(n,s,t,p) KW_##t(n,s,p)
#include "cctoks.h"
#undef tokdef
    {"__const",T_CONST,RWF_KCC},
    {"__const__",T_CONST,RWF_KCC},
    {"__volatile",T_VOLATILE,RWF_KCC},
    {"__volatile__",T_VOLATILE,RWF_KCC},
    {"__signed",T_SIGNED,RWF_KCC},
    {"__signed__",T_SIGNED,RWF_KCC}
};
#undef KW_TKTY_NULL
#undef KW_TKTY_PRIMARY
#undef KW_TKTY_UNOP
#undef KW_TKTY_BOOLUN
#undef KW_TKTY_BINOP
#undef KW_TKTY_BOOLOP
#undef KW_TKTY_ASOP
#undef KW_TKTY_TERNARY
#undef KW_TKTY_SEQ
#undef KW_TKTY_RWTYPE
#undef KW_TKTY_RWSC
#undef KW_TKTY_RWCOMP
#undef KW_TKTY_RWOP

#define KEYWORDS_V63S (sizeof(keywords_v63s)/sizeof(keywords_v63s[0]))
static unsigned char kwindex_v63s[KEYWORDS_V63S];
static int kwcount_v63s;

static void
kwinit_v63s(void)
{
    int i,j,f;
    kwcount_v63s=0;
    for (i=0;i<KEYWORDS_V63S;++i) {
        f=keywords_v63s[i].flags;
        if ((f&RWF_ANSI) && clevel<CLEV_ANSI) continue;
        if ((f&RWF_KCC) && !clevkcc) continue;
        if ((f&RWF_C99) && !CSTD_HAS(CSTD_C99)) continue;
        if ((f&RWF_C11) && cstdmode!=CSTD_LEGACY && !clevkcc) continue;
        j=kwcount_v63s++;
        while (j>0 && strcmp(keywords_v63s[i].name,
                keywords_v63s[kwindex_v63s[j-1]].name)<0) {
            kwindex_v63s[j]=kwindex_v63s[j-1];
            --j;
        }
        kwindex_v63s[j]=i;
    }
}

static int
kwclass_v63s(const char *s)
{
    int lo=0,hi=kwcount_v63s,mid,cmp;
    const struct keyword_v63s *k;
    while (lo<hi) {
        mid=lo+(hi-lo)/2;
        k=&keywords_v63s[kwindex_v63s[mid]];
        cmp=strcmp(s,k->name);
        if (!cmp) return k->token;
        if (cmp<0) hi=mid;
        else lo=mid+1;
    }
    return 0;
}
#endif
