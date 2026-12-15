/* Loop-entry proof on the final typed tree. No mutations or allocation.
** A failed proof means the backend keeps the initial condition test.
** Only full-word integer operands are modeled; reject volatile access,
** unknown effects, wide operands and invalid division. Keep the
** evaluation bounded even for deeply nested generated expressions.
*/
#ifndef CCLOOPPROOF_H
#define CCLOOPPROOF_H
#define LOOP_MASK ((unsigned INT)0777777777777ULL)
#define LOOP_SIGN ((unsigned INT)0400000000000ULL)

static int
loop_word(TYPE *t)
{
    return t && tisinteg(t) && tbitsize(t)==TGSIZ_WORD &&
        !tisanyvolat(t);
}

/* The rightmost assignment wins. Every initializer must be a plain
** constant assignment; a later call or indirect store could invalidate
** an earlier binding. N_EXPRLIST links earlier operands on the left.
** No binding is obtained from a declaration initializer or unknown code.
*/
static int
loop_lookup(SYMBOL *s, NODE *init, unsigned INT *v)
{
    NODE *a;
    int found=0, budget=64;
    while (init) {
        if (!budget--) return 0;
        a=init;
        if (init->Nop==N_EXPRLIST) {
            a=init->Nright;
            init=init->Nleft;
        } else init=NULL;
        if (!a || a->Nop!=Q_ASGN || !a->Nleft ||
            a->Nleft->Nop!=Q_IDENT ||
            !loop_word(a->Nleft->Ntype) || !a->Nleft->Nid ||
            !loop_word(a->Nleft->Nid->Stype) ||
            !a->Nright || a->Nright->Nop!=N_ICONST ||
            !loop_word(a->Nright->Ntype) ||
            (a->Nright->Nflag & NF_WIDE))
            return 0;
        if (!found && a->Nleft->Nid==s) {
            *v=(unsigned INT)a->Nright->Niconst & LOOP_MASK;
            found=1;
        }
    }
    return found;
}

static int
loop_value(NODE *n, NODE *init, unsigned INT *v, int depth)
{
    unsigned INT a,b;
    INT sa,sb;
    int op,uns;
    if (!n || depth>64 || !loop_word(n->Ntype)) return 0;
    op=n->Nop;
    if (op==N_ICONST) {
        if (n->Nflag & NF_WIDE) return 0;
        *v=(unsigned INT)n->Niconst & LOOP_MASK;
        return 1;
    }
    if (op==Q_IDENT)
        return n->Nid && loop_word(n->Nid->Stype)
            && loop_lookup(n->Nid,init,v);
    switch (op) {
    case Q_NOT: case Q_LAND: case Q_LOR:
    case Q_EQUAL: case Q_NEQ: case Q_LESS: case Q_GREAT:
    case Q_LEQ: case Q_GEQ: case Q_PLUS: case Q_MINUS:
    case Q_MPLY: case Q_DIV: case Q_MOD:
        break;
    default: return 0;
    }
    if (!loop_value(n->Nleft,init,&a,depth+1)) return 0;
    if (op==Q_NOT) { *v=!a; return 1; }
    if ((op==Q_LAND && !a) || (op==Q_LOR && a)) {
        *v=!!a;
        return 1;
    }
    if (!loop_value(n->Nright,init,&b,depth+1)) return 0;
    uns=tisunsign(n->Nleft->Ntype);
    switch (op) {
    case Q_LAND: case Q_LOR: a=!!b; break;
    case Q_EQUAL: a=a==b; break;
    case Q_NEQ: a=a!=b; break;
    case Q_LESS: case Q_GREAT: case Q_LEQ: case Q_GEQ:
        /* Bias the sign bit for signed ordering on either host. */
        if (!uns) { a^=LOOP_SIGN; b^=LOOP_SIGN; }
        if (op==Q_LESS) a=a<b;
        else if (op==Q_GREAT) a=a>b;
        else if (op==Q_LEQ) a=a<=b;
        else a=a>=b;
        break;
    case Q_PLUS: a+=b; break;
    case Q_MINUS: a-=b; break;
    case Q_MPLY: a*=b; break;
    case Q_DIV: case Q_MOD:
        if (!b) return 0;
        if (uns) a=op==Q_DIV ? a/b : a%b;
        else {
            if (a==LOOP_SIGN && b==LOOP_MASK) return 0;
            sa=targetint(TGSIZ_WORD,0,(INT)a);
            sb=targetint(TGSIZ_WORD,0,(INT)b);
            a=(unsigned INT)(op==Q_DIV ? sa/sb : sa%sb);
        }
        break;
    default: return 0;
    }
    *v=a & LOOP_MASK;
    return 1;
}

int
for_entry(NODE *n)
{
    NODE *pair;
    unsigned INT v;
    if (!n || n->Nop!=Q_FOR || !n->Nleft ||
        !(pair=n->Nleft->Nleft)) return 0;
    return loop_value(pair->Nright,pair->Nleft,&v,0) && v!=0;
}
#undef LOOP_MASK
#undef LOOP_SIGN
#endif
