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
#include <stdlib.h>	/* qsort */

/* Exported functions */
void gswitch(NODE *n);

/* Imported functions */
extern VREG *genexpr(NODE *);
extern void codlabel(SYMBOL *), codgolab(SYMBOL *);	/* CCCODE */
extern SYMBOL *newlabel(void);		/* CCSYM */
extern void genstmt(NODE *);			/* CCGEN1 */
extern void code00(int, int, int), code1(int, VREG *, INT),
	code6(int, VREG *, SYMBOL *), code8(int, VREG *, INT),
	code15(int, SYMBOL *, INT, VREG *),
	code16(int, VREG *, SYMBOL *, VREG *), code17(INT);
extern void freelabel(SYMBOL *);
extern VREG *vrdget(void);
extern void vrfree (VREG *);
extern VREG *vrget(void);
extern void vrnarrow (VREG *);
extern int vrreal (VREG *);
extern int vrstoreal (VREG *, VREG *);
extern void vrufcreg(VREG *);

/* Internal functions */
struct lablist {		/* To hold labs for sorting */
    SYMBOL *label;		/* label itself */
    INT caseval;		/* value to jump to label on */
};
static void casejump(VREG *a, struct lablist *b, INT c, unsigned char *d,
	SYMBOL *e);
static INT countcases(NODE *a, struct lablist b[], SYMBOL **c, int d, int e);
static int labcomp(const void *, const void *),
	   unique(int a, struct lablist b[], int c, unsigned char *d);
static INT caseword_v63o(INT);
static int casehash_v63o(INT, int);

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
    unsigned char slots[128];       /* One-based case indices, not labels. */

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
    casejump(r, caselab, ncase, slots, deflab ? deflab : brklabel);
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

/*
** Generate code to jump to appropriate case label
**
** If there are at most five cases, we test for each of them successively
** using CAIN R,val followed by a  JRST  to the appropriate label, and all
** followed by a JRST to the default to the default or the end of the switch
** to catch the case when none of the three tests succeeds.
**
** If the number of cases is greater than a third of the inclusive
** range of case values, or that range is less than 16, we
** do a range check by cascading two CAILs and jump either to the default or
** to a label from a table indexed by the value minus the least value, where
** the places with no corresponding case statement are filled by the default.
**
** The next method we try is a hash table.  We look at formulae of the form
** abs(val%x), or low bits for power-of-two x, where x ranges between
** the number of cases and twice that.
** If we find an x which hashes all case values to different moduli, we
** perform our case jump by hashing the value and comparing the original value
** to the contents of a table indexed by the hash and containing the given
** case values at their hashes.  If it matches, we jump to a label from a
** parallel table, and otherwise to the default.  It doesn't matter what
** the values of non-case-value entries are in the first table, because their
** entries in the label table are the default.
**
** If none of these works, we have to split the cases.  We sort the cases,
** split the table into two, compare the value to the start of the second
** half, and go to recursively contructed code for the appropriate half.
**
** All recursive calls share the compact 128-slot hash map. Dense
** tables are emitted directly from the sorted case vector.
*/

static void
casejump(VREG *r, struct lablist *caselab, INT ncase,
	unsigned char *slots, SYMBOL *xlabel)
{
    INT min, max, range, val, off;
    unsigned INT span;
    int i, j, hash;
    SYMBOL *halflab, *jtable, *vtable;

    vrufcreg(r);	/* Flush pointless MOVE R,S changereg if any */
			/* This also ensures register is active! */

    /*
    ** If we have five or less cases, the fastest way of seeing which one
    ** to use is merely "is it x?  is it y?  is it z?".  Zero cases is even
    ** easier.  We use reverse order in hopes of saving a label.
    */

    if (ncase <= 0) {			/* no cases? */
	code6(P_JRST, (VREG *)NULL, xlabel);	/* odd.  but just use default. */
	return;				/* that's it for now. */
    }

    /* 8/91, dump CAIN code for ncase 4 or 5 (was only 3) */
    if (ncase <= 5) {			/* less than six cases? */
	for (i = ncase-1; i >= 0; i--) { /* yes, run back through them */
	    code8(P_CAI+POF_ISSKIP+POS_SKPN, r, caselab[i].caseval); /* test */
	    code6(P_JRST, (VREG *)NULL, caselab[i].label); /* and jump if found value */
	}
	code6(P_JRST, (VREG *)NULL, xlabel);	/* if not found, jump to default */
	return;
    }

    /*
    ** There are more than five cases.  Next we calculate the range of
    ** all the cases, so we can see if they are dense enough to use a
    ** simple jump table.
    */

    min = max = caselab[0].caseval;	/* get initial value for min and max */
    for (i = 1; i < ncase; i++) {	/* then look through rest of cases */
	val = caselab[i].caseval;	/* find value at that case */
	if (val < min) min = val;	/* and update min */
	else if (val > max) max = val;	/* and max with it */
    }
    /* Subtract as unsigned target words: the signed span may overflow.
    ** Test before adding one, including the full 36-bit range. */
    span = (unsigned INT)max - (unsigned INT)min;
    if (span < 15 || span < (unsigned INT)(ncase*3-1)) {
        range = (INT)span + 1;

	/*
	** Generate test for range and jump into table.
	** The way we do the range check and jump is:
	**	CAIL   R,min
	**	CAIL   R,range+min
	**	JRST   xlabel
	**	JRST   @table-min(R)
	** Note that code6() must be smart enough not to fold the second
	** CAIL together with the JRST into a JUMPGE.
	**
	** Do not ever "optimize" the case of min == 0 into:
	**	CAIGE   R,range
	**	JUMPGE  R,@table(R)
	**	JRST    xlabel
	** (causes infinite loop in effective address calc when R contains -2).
	*/

	code8(P_CAI+POF_ISSKIP+POS_SKPL, r, min);
        if (max == (INT)0377777777777ULL)
            code8(P_CAI+POF_ISSKIP+POS_SKPLE, r, max);
        else code8(P_CAI+POF_ISSKIP+POS_SKPL, r, max+1);
	code6(P_JRST, (VREG *)NULL, xlabel);

	/*
	** Set up the actual labels in the jump table.  We also take a
	** little effort to detect the case that they are all the same
	** label (yes, I've seen it happen).
	*/

        /* Sort once and stream the table in increasing order. No array
        ** proportional to the span is needed (the span can exceed MAXCASE).
        ** The selector's high half does not participate in effective
        ** address calculation; use a signed 18-bit displacement. */
        qsort(caselab, ncase, sizeof(*caselab), labcomp);
        jtable = caselab[0].label;
        if (range != ncase && jtable != xlabel) jtable = NULL;
        for (i=1; jtable && i<ncase; ++i)
            if (caselab[i].label != jtable) jtable = NULL;
        if (jtable == NULL) {
            jtable = newlabel();
            off = (INT)(-(unsigned INT)min & 0777777);
            if (off & 0400000) off -= 01000000;
            code15(P_JRST, jtable, off, r);
            codgolab(jtable);
            freelabel(jtable);
            j = 0;
            for (i=0; i<range; ++i) {
                SYMBOL *lab = xlabel;
                if (j<ncase && caselab[j].caseval == min+i)
                    lab = caselab[j++].label;
                code6(P_IFIW, (VREG *)NULL, lab);
            }
        } else code6(P_JRST, (VREG *)NULL, jtable);
	return;
    }

    /*
    ** Here to try using a hash table.
    **
    ** We limit the range of hash searches to something reasonable.
    ** If there are too many cases, a hash that does not introduce
    ** clashes will probably not be found, in which case the number
    ** of cases is divided in two and each of them is done by
    ** recurring on this procedure.
    */

    range = (ncase <= 64) ? ncase+ncase : 128; /* get how many hashes to try */
    if (range < 16) range = 16;		/* make sure it's reasonable */

    for (hash=ncase; hash < range; hash++) {
	if (unique(hash, caselab, ncase, slots)) {
	    /* Generate code to compute hash value.
	    ** We must use code00 instead of code0 to avoid the premature
	    ** release of r that would otherwise happen; that reg is only
	    ** freed by the caller of casejump.
	    */
	    VREG *r2;
	    if (((hash-1)&hash) == 0) {		/* Power of two? */
		r2 = vrget();			/* Yes, get a new register */
		(void) vrstoreal(r, r2);	/* Ensure both regs active */
		code00(P_MOVE, vrreal(r2), vrreal(r)); /* Low bits, including negatives. */
		code1(P_AND, r2, hash-1); /* % power-of-2 is just AND */
	    } else {
		r2 = vrdget();			/* Get doubleword for div */
		(void) vrstoreal(r, r2);	/* Ensure both regs active */
                code00(P_MOVE, vrreal(r2), vrreal(r));
                code1(P_IDIV, r2, hash);
                vrnarrow(r2 = VR2(r2));
                /* abs(INT_MIN) is not representable; abs(remainder) is. */
                code00(P_MOVM, vrreal(r2), vrreal(r2));
	    }

	    /* generate code to check hash and jump */
	    vtable = newlabel();	/* label for hash result compare */
	    jtable = newlabel();	/* and for jump table */
	    code16(P_CAM+POF_ISSKIP+POS_SKPE, r, vtable, r2); /* what we expected? */
	    code6(P_JRST, (VREG *)NULL, xlabel);	/* no, must be the default case */
	    code15(P_JRST, jtable, 0, r2); /* yes, go to jump table */
	    vrfree(r2);			/* no longer need hash value */

            /* unique() already built the bounded slot map. Emit both
            ** tables directly from the case vector; zero means default. */
            codgolab(vtable);
            freelabel(vtable);
            for (i=0; i<hash; ++i)
                code17(slots[i] ? caselab[slots[i]-1].caseval : -1);
            codgolab(jtable);
            freelabel(jtable);
            for (i=0; i<hash; ++i)
                code6(P_IFIW, (VREG *)NULL,
                    slots[i] ? caselab[slots[i]-1].label : xlabel);
	    return;
	}
    }

    /*
    ** Cannot find unique hash, break cases into two.
    **
    ** Emit
    **		CAIL R,val
    **		JRST lab
    **		(code for first half)
    ** lab::
    **		(code for second half)
    **
    ** where val is the first value in the second half.
    **
    ** Sorting causes this to be O(n log n) rather than the linear time
    ** compilers are supposed to take.  Not checking that it's already
    ** sorted when called recursively adds another factor of log n.  Tough.
    */


    halflab = newlabel();
    range = ncase / 2;
    qsort((char *) caselab, ncase, sizeof (struct lablist), labcomp);
    code8(P_CAI+POF_ISSKIP+POS_SKPL, r, caselab[range].caseval);
    code6(P_JRST, (VREG *)NULL, halflab);
    casejump(r, caselab, range, slots, xlabel);
    codlabel(halflab);
    casejump(r, caselab+range, ncase-range, slots, xlabel);
}

/*
** Compare two lablist entries.
**
** This is a comparison routine to be passed to qsort() when
** casejump() wants to sort the list and split it in half.
**
** Because this is for qsort(), the arguments are (char *).
*/

static int
labcomp(const void * l1, const void * l2)
{
    INT a = ((const struct lablist *)l1)->caseval;
    INT b = ((const struct lablist *)l2)->caseval;
    return a < b ? -1 : a > b;
}

/*
** Find out if hash produces unique cases
**
** Use a bounded slot map (hash < 128), matching the emitted
** target calculation. A nonzero slot is a one-based case index.
** If so, we can use a hash table for the case jump.
*/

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

static int
casehash_v63o(INT value, int hash)
{
    if (!(hash & (hash-1))) return (int)(value & (hash-1));
    return abs((int)(value % hash));
}

static int
unique(int hash, struct lablist caselab[], int ncase, unsigned char *slots)
{
    int i, n;
    for (i=0; i<hash; ++i) slots[i] = 0;
    for (i=0; i<ncase; ++i) {
        n = casehash_v63o(caselab[i].caseval, hash);
        if (slots[n]) return 0;
        slots[n] = i+1;
    }
    return 1;
}
