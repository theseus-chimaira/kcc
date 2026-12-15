/* Reserved word classification for the final preprocessor stream.
** Build a compact sorted index once, using the same dialect rules
** as the integrated compiler's historical keyword symbol table.
*/
#ifndef CCKEYWORD_H
#define CCKEYWORD_H
struct keyword_entry {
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
static const struct keyword_entry keyword_table[] = {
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

#define KEYWORDS (sizeof(keyword_table)/sizeof(keyword_table[0]))
static unsigned char kwindex[KEYWORDS];
static int kwcount;

static void
kwinit(void)
{
    int i,j,f;
    kwcount=0;
    for (i=0;i<KEYWORDS;++i) {
        f=keyword_table[i].flags;
        if ((f&RWF_ANSI) && clevel<CLEV_ANSI) continue;
        if ((f&RWF_KCC) && !clevkcc) continue;
        if ((f&RWF_C99) && !CSTD_HAS(CSTD_C99)) continue;
        if ((f&RWF_C11) && cstdmode!=CSTD_LEGACY && !clevkcc) continue;
        j=kwcount++;
        while (j>0 && strcmp(keyword_table[i].name,
                keyword_table[kwindex[j-1]].name)<0) {
            kwindex[j]=kwindex[j-1];
            --j;
        }
        kwindex[j]=i;
    }
}

static int
kwclass(const char *s)
{
    int lo=0,hi=kwcount,mid,cmp;
    const struct keyword_entry *k;
    while (lo<hi) {
        mid=lo+(hi-lo)/2;
        k=&keyword_table[kwindex[mid]];
        cmp=strcmp(s,k->name);
        if (!cmp) return k->token;
        if (cmp<0) hi=mid;
        else lo=mid+1;
    }
    return 0;
}
#endif
