/*	CCGSWI.C - Generate code for parse-tree switch statement
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.52, 8-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.28, 8-Aug-1985
**
**	Original version (C) 1981  K. Chen
*/

#include "cc.h"
#include "ccgen.h"
#include <stdlib.h>
#include <limits.h>

/* Exported functions */
void gswitch(NODE *n);

/* Imported functions */
extern VREG *genexpr(NODE *);
extern void codlabel(SYMBOL *);	/* CCCODE */
extern SYMBOL *newlabel(void);		/* CCSYM */
extern void genstmt(NODE *);			/* CCGEN1 */
extern void code6(int, VREG *, SYMBOL *), code8(int, VREG *, INT);
extern VREG *vrdget(void);
extern void vrfree(VREG *);
extern int vrreal(VREG *);
extern int vrstoreal(VREG *, VREG *);
extern void vrufcreg(VREG *);

#include "ccswitch-v63p.h"

extern void codefixed_v63d(void);
extern void reflabel(SYMBOL *, int);
extern int labmax(void);
extern void labset(int);
#if KCC_PHASE_GEN
extern void kpcode_switch_v63p(int, int, int, SYMBOL *,
    struct lablist *, int);
#endif

static INT countcases(NODE *, struct lablist *, SYMBOL **, int, int);
static void casejump(VREG *, struct lablist *, int, SYMBOL *);
static INT caseword_v63o(INT);

/*
** Generate code for switch statement
*/
void
gswitch (NODE *n)
{
    SYMBOL *saveb, *deflab;
    VREG *r;
    INT ncase;
    struct lablist *caselab;

    saveb = brklabel;			/* save old break label */
    brklabel = (n->Nendlab != NULL)? n->Nendlab : newlabel(); /* get new one */

    r = genexpr(n->Nleft);		/* r selects case */
    deflab = NULL;			/* assume no default */
    /* Count without changing the tree, then allocate exactly what is
    ** needed. Release the dispatch workspace before entering nested
    ** statements. The old two MAXCASE arrays stayed on every switch frame. */
    ncase = countcases(n->Nright, NULL, &deflab, 0, 1);
    if (ncase < 0) efatal("Invalid switch case count");
    caselab = (struct lablist *)malloc((ncase ? ncase : 1)
                                      * sizeof(*caselab));
    if (!caselab) efatal("No memory for switch cases");
    ncase = countcases(n->Nright, caselab, &deflab, 0, 1);
    if (ncase < 0) efatal("Invalid switch case count");
    casejump(r, caselab, (int)ncase, deflab ? deflab : brklabel);
    free(caselab);
    vrfree(r);				/* don't need register after this */
    if (n->Nright) {			/* if we have a body */
	n->Nright->Nendlab = brklabel;	/* remember where to exit to */
	genstmt(n->Nright);		/* make individual cases */
    }
    if (n->Nendlab == NULL) codlabel(brklabel); /* emit new break label */
    brklabel = saveb;			/* and restore old one */
}

/*
** Find case labels and defaults
**
** The first pass counts cases without changing the tree; the second
** collects their labels and performs the existing label folding.
*/

static INT
countcases (struct node * n, struct lablist * caselab, struct symbol ** deflab, int ncase, int ismain)
{
    INT val;
    SYMBOL **thelab;

    if (n == NULL || ncase < 0) return ncase;

    while (1) {
	switch (n->Nop) {
	case N_STATEMENT:
	    for (; n != NULL; n = n->Nright)
		if (n->Nleft)
		    ncase = countcases(n->Nleft,caselab,deflab,ncase,ismain);
	    return ncase;
	case Q_IF:			/* yes, people really put cases */
	    n = n->Nright;		/* inside these things... */
	    ncase = countcases(n->Nright, caselab, deflab, ncase, ismain);
            if (ncase < 0) return ncase;
	/* FALLTHROUGH */
	case N_LABEL:
	    if ((n = n->Nleft) == NULL) return ncase; /* get body */
	    continue;

	case Q_DO:			/* these clear ismain */
	case Q_FOR:
	case Q_WHILE:
	    ismain = 0;			/* don't pass break up through here */
	    if ((n = n->Nleft) == NULL) return ncase; /* get body */
	    continue;			/* back up to try again */

	case Q_CASE:
            val = n->Nxfint;
            if (ncase >= MAXCASE) {
                int_error("countcases: %d cases", ncase);
                return -1;
            }
            if (caselab) {
                thelab = &caselab[ncase].label;
                caselab[ncase].caseval = caseword_v63o(val);
            }
            ++ncase;
	    break;

	case Q_DEFAULT:
	    thelab = deflab;
	    break;

	default:
	    return ncase;
	}
	break;				/* DEFAULT or CASE, break from loop */
    }

    /*
    ** Here when it was a case label or default.
    **
    ** Before making a label for this one, we look for further cases
    ** in the statement it is part of so that if we see a break, continue,
    ** goto, label, or other case that becomes a label as the statement
    ** that this is a label to, we can re-use the same label.
    ** Otherwise, we turn this one into a LABEL node so that it
    ** can be generated properly.
    */

    ncase = countcases(n->Nleft, caselab, deflab, ncase, ismain);
    if (!caselab || ncase < 0) return ncase;
    if (optgen) {
	if (n->Nleft == NULL) {
#if 0
	/* What the HELL was this for??  It's completely wrong and makes
	** broken code!! --KLH
	*/
	    if (ismain) {
		n->Nop = Q_BREAK;	/* turn final null stmt into break */
		*thelab = brklabel;	/* remember where it goes */
		return ncase;
	    }
#endif
	} else switch (n->Nleft->Nop) {
	case N_LABEL:
	case Q_GOTO:
	case Q_CASE:
	    *thelab = (n->Nxfsym = n->Nleft->Nxfsym);
	    n->Nop = n->Nleft->Nop;	/* copy node across */
	    n->Nleft = n->Nleft->Nleft;	/* so as not to dup label */
	    return ncase;
	case Q_BREAK:
	    if (!ismain) break;		/* only if still top level */
	    *thelab = brklabel;		/* use break label */
	    n->Nop = Q_BREAK;		/* propagate back */
	    return ncase;
	case Q_CONTINUE:
	    if (!ismain) break;		/* only if still top level */
	    *thelab = looplabel;	/* use loop label */
	    n->Nop = Q_CONTINUE;		/* propagate back */
	    return ncase;
	default:
	    ;	/* do nothing */
	}				/* end switch(n->Nleft->Nop) */
    }					/* end if(optimize) */

    /* didn't find other label, just make a new one */
    n->Nop = Q_CASE;			/* remember either case or default */
    n->Nxfsym = (*thelab = newlabel()); /* make label value */
    return ncase;			/* say how many we got */
}

/* Linear switches retain the original allocator-visible peepholes.
** A larger dispatch is a finalized operation with a single selector
** and one scratch pair, allocated before any control transfer.
** Reserve a disjoint interval of ordinary local label numbers.
** At most ncase labels are needed: each binary node needs one,
** each non-linear leaf at most two and contains at least six cases.
*/
static void
casejump(VREG *r, struct lablist *cases, int ncase, SYMBOL *def)
{
    VREG *scratch;
    int i, ac, tmp, first;

    vrufcreg(r);
    if (ncase <= 5) {
        for (i=ncase-1;i>=0;--i) {
            code8(P_CAI+POF_ISSKIP+POS_SKPN,r,cases[i].caseval);
            code6(P_JRST,NULL,cases[i].label);
        }
        code6(P_JRST,NULL,def);
        return;
    }
    scratch = vrdget();
    ac = vrstoreal(r,scratch);
    tmp = vrreal(scratch);
    codefixed_v63d();
    /* The later label optimizer cannot see inside the fixed record. */
    reflabel(def,1);
    for (i=0;i<ncase;++i) reflabel(cases[i].label,1);
    if (labmax()>INT_MAX-ncase-1)
        efatal("Switch label interval exhausted");
    first = labmax()+1;
    labset(first+ncase-1);
#if KCC_PHASE_GEN
    kpcode_switch_v63p(ac,tmp,first,def,cases,ncase);
#else
    switch_emit_v63p(ac,tmp,first,def,cases,ncase);
#endif
    vrfree(scratch);
}

/* Normalize both hosted and native case constants to the signed
** interpretation used by PDP-10 CAM/CAI comparisons. */
static INT
caseword_v63o(INT val)
{
#ifdef __COMPILER_KCC__
    /* INT is already a signed native word. */
    return val;
#else
    unsigned INT w = (unsigned INT)val & (unsigned INT)0777777777777ULL;
    if (w & (unsigned INT)0400000000000ULL)
        w |= ~(unsigned INT)0777777777777ULL;
    return (INT)w;
#endif
}
