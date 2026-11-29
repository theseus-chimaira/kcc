/* Final nonlinear switch dispatch. The selector and scratch pair are
** physical ACs. Labels visible to the source are owned by KGEN; internal
** labels come from a reserved, disjoint interval. No VREGs or tree
** nodes are needed in the output phase. Keep the v63o dispatch policy. */
#ifndef CCSWITCH_V63P_H
#define CCSWITCH_V63P_H

struct lablist {
    SYMBOL *label;
    INT caseval;
};

#define SWITCH_HEAD_V63P 5

#if !KCC_PHASE_GEN
#include <stdlib.h>
#include <string.h>

extern void realcode(PCODE *);
extern void outlab(SYMBOL *);

struct switch_ctx_v63p {
    int ac, tmp, next, skipped;
    SYMBOL lab;                  /* Reusable, synchronous output operand. */
    unsigned char slots[128];
};

static SYMBOL *
switch_label_v63p(struct switch_ctx_v63p *s, int id)
{
    /* Match CCSYM's ordinary internal label namespace and decimal names. */
    sprintf(s->lab.Sname,"$%u",(unsigned int)id);
    return &s->lab;
}

static void
switch_op_v63p(struct switch_ctx_v63p *s, int op, int typ, int ac,
    INT val, SYMBOL *lab, int ix)
{
    PCODE p;
    p.Pop = op;
    p.Ptype = typ | (s->skipped ? PTF_SKIPPED : 0);
    p.Preg = ac;
    if ((typ & PTF_ADRMODE) == PTA_REGIS) p.Pr2 = ix;
    else if ((typ & PTF_ADRMODE) == PTA_MINDEXED) {
        p.Pptr = lab;
        p.Poffset = val;
        p.Pindex = ix;
    } else p.Pvalue = val;
    s->skipped = isskip(op);
    realcode(&p);
}

static void
switch_test_v63p(struct switch_ctx_v63p *s, int cond, INT v)
{
    switch_op_v63p(s,P_CAI+POF_ISSKIP+cond,PTA_RCONST,s->ac,v,NULL,0);
}

static void
switch_jump_v63p(struct switch_ctx_v63p *s, SYMBOL *lab)
{
    switch_op_v63p(s,P_JRST,PTA_MINDEXED,0,0,lab,0);
}

static int
switch_cmp_v63p(const void *p, const void *q)
{
    INT a = ((const struct lablist *)p)->caseval;
    INT b = ((const struct lablist *)q)->caseval;
    return a < b ? -1 : a > b;
}

static int
switch_hash_v63p(INT v, int hash)
{
    if (!(hash & (hash-1))) return (int)(v & (hash-1));
    return abs((int)(v % hash));
}

static int
switch_unique_v63p(struct switch_ctx_v63p *s, struct lablist *c,
    int n, int hash)
{
    int i,k;
    for (i=0;i<hash;++i) s->slots[i]=0;
    for (i=0;i<n;++i) {
        k=switch_hash_v63p(c[i].caseval,hash);
        if (s->slots[k]) return 0;
        s->slots[k]=i+1;
    }
    return 1;
}

static void
switch_plan_v63p(struct switch_ctx_v63p *s, struct lablist *c,
    int n, SYMBOL *def, int sorted)
{
    INT min,max,off;
    unsigned INT span;
    int i,j,range,hash,tab,values,tmp;
    SYMBOL *lab;

    if (n<=5) {
        for (i=n-1;i>=0;--i) {
            switch_test_v63p(s,POS_SKPN,c[i].caseval);
            switch_jump_v63p(s,c[i].label);
        }
        switch_jump_v63p(s,def);
        return;
    }
    min=max=c[0].caseval;
    for (i=1;i<n;++i) {
        if (c[i].caseval<min) min=c[i].caseval;
        if (c[i].caseval>max) max=c[i].caseval;
    }
    span=(unsigned INT)max-(unsigned INT)min;
    if (span<15 || span<(unsigned INT)(n*3-1)) {
        range=(int)span+1;
        switch_test_v63p(s,POS_SKPL,min);
        if (max==(INT)0377777777777ULL)
            switch_test_v63p(s,POS_SKPLE,max);
        else switch_test_v63p(s,POS_SKPL,max+1);
        switch_jump_v63p(s,def);
        if (!sorted) qsort(c,n,sizeof(*c),switch_cmp_v63p);
        lab=c[0].label;
        if (range!=n && lab!=def) lab=NULL;
        for (i=1;lab && i<n;++i)
            if (c[i].label!=lab) lab=NULL;
        if (lab) {
            switch_jump_v63p(s,lab);
            return;
        }
        tab=s->next++;
        off=(INT)(-(unsigned INT)min & 0777777);
        if (off & 0400000) off-=01000000;
        switch_op_v63p(s,P_JRST,PTA_MINDEXED|PTF_IND,0,off,
            switch_label_v63p(s,tab),s->ac);
        outlab(switch_label_v63p(s,tab));
        j=0;
        for (i=0;i<range;++i) {
            lab=def;
            if (j<n && c[j].caseval==min+i) lab=c[j++].label;
            switch_op_v63p(s,P_IFIW,PTA_MINDEXED,0,0,lab,0);
        }
        return;
    }
    range=n<=64 ? 2*n : 128;
    if (range<16) range=16;
    for (hash=n;hash<range;++hash) {
        if (!switch_unique_v63p(s,c,n,hash)) continue;
        tmp=s->tmp;
        switch_op_v63p(s,P_MOVE,PTA_REGIS,tmp,0,NULL,s->ac);
        if (!(hash & (hash-1)))
            switch_op_v63p(s,P_AND,PTV_IMMED,tmp,hash-1,NULL,0);
        else {
            switch_op_v63p(s,P_IDIV,PTV_IMMED,tmp,hash,NULL,0);
            ++tmp;
            switch_op_v63p(s,P_MOVM,PTA_REGIS,tmp,0,NULL,tmp);
        }
        values=s->next++;
        tab=s->next++;
        switch_op_v63p(s,P_CAM+POF_ISSKIP+POS_SKPE,PTA_MINDEXED,
            s->ac,0,switch_label_v63p(s,values),tmp);
        switch_jump_v63p(s,def);
        switch_op_v63p(s,P_JRST,PTA_MINDEXED|PTF_IND,0,0,
            switch_label_v63p(s,tab),tmp);
        outlab(switch_label_v63p(s,values));
        for (i=0;i<hash;++i)
            switch_op_v63p(s,P_CVALUE,PTA_RCONST,0,
                s->slots[i] ? c[s->slots[i]-1].caseval : -1,NULL,0);
        outlab(switch_label_v63p(s,tab));
        for (i=0;i<hash;++i)
            switch_op_v63p(s,P_IFIW,PTA_MINDEXED,0,0,
                s->slots[i] ? c[s->slots[i]-1].label : def,0);
        return;
    }

    /* Split only once per unsorted subtree. Children inherit the order. */
    if (!sorted) qsort(c,n,sizeof(*c),switch_cmp_v63p);
    j=n/2;
    tab=s->next++;
    switch_test_v63p(s,POS_SKPL,c[j].caseval);
    switch_jump_v63p(s,switch_label_v63p(s,tab));
    switch_plan_v63p(s,c,j,def,1);
    outlab(switch_label_v63p(s,tab));
    switch_plan_v63p(s,c+j,n-j,def,1);
}

static void
switch_emit_v63p(int ac, int tmp, int first, SYMBOL *def,
    struct lablist *c, int n)
{
    struct switch_ctx_v63p s;
    s.ac=ac;
    s.tmp=tmp;
    s.next=first;
    s.skipped=0;
    memset((char *)&s.lab,0,sizeof(s.lab));
    s.lab.Sclass=SC_ILABEL;
    switch_plan_v63p(&s,c,n,def,0);
}
#endif
#endif
