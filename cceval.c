/*	CCEVAL.C - Evaluate and optimize expression parse trees
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.24, 11-Jan-1988 including CCFOLD merge
**		All CCFOLD changes after v.116, 29-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.7, 8-Aug-1985
**		All CCFOLD changes after v.17, 8-Aug-1985
**
** Original CCEVAL by David Eppstein / Stanford University / 28-Jul-84
** Original CCFOLD (C) 1981  K. Chen
*/

#define NEW 3	/* temporary to allow shutting advanced optimiz off if buggy */

#include "cc.h"


/* Exported functions */
NODE *evalexpr(NODE *e);
NODE *evaldiscard(NODE *n);
int sideffp(NODE *n);				/* Used here and CCGEN2 */


/* Imported functions */
extern INT sizeptobj(TYPE *);
extern int elembsize(TYPE *);
extern INT sizetype(TYPE *);					/* CCSYM */
extern NODE *ndef(int op, TYPE *t, int f, NODE *l, NODE *r);	/* CCSTMT */
extern NODE *convbinary(NODE *), *convnullcomb(NODE *);	/* CCTYPE */
extern INT binexp(unsigned INT);		/* CCOUT */
extern int hash(char *);		/* CCSYM */

/* Internal functions */
static NODE *copyflag(NODE *, NODE *), *setlog(NODE *, int);
static INT ecanon(NODE *);
static NODE *eseqdisc(NODE *, NODE *), *evalcast(NODE *);
static NODE *eval(NODE *), *evalunop(NODE *), *evalbinop(NODE *);
static void dimode_neg_iconst(NODE *), dimode_compl_iconst(NODE *);
static NODE *evalb1op(NODE *), *evallog(NODE *), *evalfun(NODE *);
static NODE *evalasop(NODE *);
static int evalbool(NODE *);
static NODE *edisc(NODE *);	/* Auxiliary routine that does the work */
static INT tolong(TYPE *, INT), targetint(int, int, INT);
static NODE *evalincdec(NODE *, int);
#if 0
static NODE *edisc();	/* Auxiliary routine that does the work */
static INT tolong();
static NODE *evalincdec();
static NODE *copyflag(), *setlog(), *evalcast(), *eseqdisc();
static INT ecanon();
static INT value();
static NODE *lookup();
static NODE *eval();
static NODE *evalunop(), *evalbinop(), *evalb1op(), *evallog(), *evalfun();
static NODE *evalasop();
static int evalbool();
#endif

/* Handy macro to see if an operand node is a hackable constant */
#define eisconst(e) \
	(e->Nop == N_ICONST || e->Nop == N_PCONST || e->Nop == N_FCONST \
	 || e->Nop == N_ACONST)
#define eisiconst(e) (e->Nop == N_ICONST)

/* EVALEXPR(e) - Evaluates a parse-tree expression, folding constants and
**	reducing it as far as possible.  This includes discarding unused
**	values in sequential (comma) expressions.
*/
NODE *
evalexpr(struct node * e)
{
    ecanon(e = eval(e));
    return e;
}

/* Constant pointer differences do not need a relocation when both
** operands refer to the same static object.  Use physical bit coordinates
** from the high end of its first word; never subtract encoded P/S words.
** Keep this GNU extension limited to the native, evenly dividing byte
** sizes and word addresses.  Packed and representation-polymorphic
** pointers need their own coordinate rules.
*/
#define COORD_LIMIT (01000000L * TGSIZ_WORD)

static INT
coord_unit(TYPE *t)
{
    TYPE *p;
    int b;

    if (t->Tspec != TS_PTR || tispackedptr(t) || tisbitptr(t)
      || tismaybitptr(t))
        return 0;
    p = t->Tsubt;
    while (p->Tspec == TS_ARRAY) {
        if (tisvla(p) || tispacked(p))
            return 0;
        p = p->Tsubt;
    }
    if (tispacked(p) || p->Tspec == TS_VOID || p->Tspec == TS_FUNCT)
        return 0;
    if (!tisbytepointer(t))
        return TGSIZ_WORD;
    b = elembsize(t);
    return (b > 0 && TGSIZ_WORD % b == 0) ? b : 0;
}

/* Return the base expression: Q_IDENT, N_SCONST, or NULL for a
** null-derived member address. No new node or symbol is allocated. */
static int
ptrcoord(NODE *n, int address, NODE **base, INT *bit, int *member)
{
    NODE *p, *i;
    INT unit, stride, count, off, pos, width;

    if (address) {
        switch (n->Nop) {
        case N_PTR:
            return ptrcoord(n->Nleft, 0, base, bit, member);
        case Q_PLUS:
            /* Array subscripting retains the addition as an array
            ** lvalue instead of introducing a redundant dereference. */
            if (n->Ntype->Tspec == TS_ARRAY)
                goto arithmetic;
            return 0;
        case Q_IDENT:
            if (!(n->Nflag & NF_GLOBAL) || tispacked(n->Ntype))
                return 0;
            *base = n;
            *bit = tisbyte(n->Ntype)
                 ? TGSIZ_WORD - tbitsize(n->Ntype) : 0;
            return 1;
        case Q_DOT:
        case Q_MEMBER:
            if (tisbitf(n->Ntype) || tispacked(n->Ntype)
              || !ptrcoord(n->Nleft, n->Nop == Q_DOT, base, bit, member))
                return 0;
            off = n->Nxoff;
            if (off >= 0) {
                if (off > COORD_LIMIT / TGSIZ_WORD)
                    return 0;
                off *= TGSIZ_WORD;
            } else {
                /* Native member offset: word, hardware P, hardware S.
                ** S=0 is an exact/packed marker, not a native byte.
                */
                off = -off;
                width = off & 077;
                pos = (off >> 6) & 077;
                if (!width || pos + width > TGSIZ_WORD
                  || TGSIZ_WORD % width != 0
                  || (TGSIZ_WORD - pos - width) % width != 0
                  || (off >> 12) > COORD_LIMIT / TGSIZ_WORD)
                    return 0;
                off = (off >> 12) * TGSIZ_WORD
                    + TGSIZ_WORD - pos - width;
            }
            if (*bit < 0 || off > COORD_LIMIT - *bit)
                return 0;
            *bit += off;
            *member = 1;
            return 1;
        default:
            return 0;
        }
    }

    unit = coord_unit(n->Ntype);
    if (!unit)
        return 0;
    switch (n->Nop) {
    case N_SCONST:
        /* The two literal occurrences may denote a single merged
        ** object (C leaves their identity unspecified). Compare the
        ** exact payload, length and encoding before folding. */
        *base = n;
        *bit = 0;
        return 1;
    case N_PCONST:
        /* GNU offsetof idiom: a null structure base, never a raw
        ** nonzero machine pointer. No actual storage is accessed.
        */
        if (n->Niconst != 0)
            return 0;
        *base = NULL;
        *bit = 0;
        return 1;
    case N_ADDR:
        return ptrcoord(n->Nleft, 1, base, bit, member);
    case Q_IDENT:
        /* A decayed static array, not the value of a pointer object. */
        if (!(n->Nflag & NF_GLOBAL)
          || n->Nid->Stype->Tspec != TS_ARRAY
          || tispacked(n->Nid->Stype))
            return 0;
        *base = n;
        *bit = 0;
        return 1;
    case N_CAST:
        if ((n->Ncast != CAST_NONE && n->Ncast != CAST_PT_PT)
          || !ptrcoord(n->Nleft, 0, base, bit, member))
            return 0;
        /* Only exact coordinate-preserving conversions. */
        return *bit % unit == 0;
    case Q_PLUS:
    case Q_MINUS:
    arithmetic:
        p = n->Nleft;
        i = n->Nright;
        if (n->Nop == Q_PLUS && p->Nop == N_ICONST) {
            p = n->Nright;
            i = n->Nleft;
        }
        unit = coord_unit(p->Ntype);
        if (!unit || i->Nop != N_ICONST || (i->Nflag & NF_WIDE)
          || !ptrcoord(p, 0, base, bit, member))
            return 0;
        stride = sizeptobj(p->Ntype);
        if (stride <= 0 || stride > COORD_LIMIT / unit)
            return 0;
        stride *= unit;
        count = i->Niconst;
        if (count < -COORD_LIMIT / stride
          || count > COORD_LIMIT / stride)
            return 0;
        if (n->Nop == Q_MINUS)
            count = -count;
        off = count * stride;
        if (off < -*bit || off > COORD_LIMIT - *bit)
            return 0;
        *bit += off;
        return 1;
    default:
        return 0;
    }
}

static int
foldptrdiff(NODE *e)
{
    NODE *a, *b;
    INT left, right, unit, stride;
    int amember = 0, bmember = 0;

    if (e->Nleft->Nop == N_ACONST && e->Nright->Nop == N_ACONST
      && e->Nleft->Nxfsym == e->Nright->Nxfsym) {
        e->Nop = N_ICONST;
        e->Niconst = 0;
        return 1;
    }
    unit = coord_unit(e->Nleft->Ntype);
    if (!unit || unit != coord_unit(e->Nright->Ntype)
      || !ptrcoord(e->Nleft, 0, &a, &left, &amember)
      || !ptrcoord(e->Nright, 0, &b, &right, &bmember))
        return 0;
    if (!a || !b) {
        if (a != b || (!amember && !bmember))
            return 0;
    } else if (a->Nop != b->Nop)
        return 0;
    else if (a->Nop == N_SCONST) {
        INT extent;

        if (a->Nsconst != b->Nsconst || a->Nsclen != b->Nsclen
          || a->Ntype != b->Ntype
          || ((a->Nflag ^ b->Nflag) & (NF_STRWIDE | NF_STR9)))
            return 0;
        /* The lexer shares payload storage, including suffixes. The
        ** equal-length check above excludes suffix-only sharing.
        ** Permit one-past addresses, but not offsets beyond the object. */
        extent = (INT)a->Nsclen * coord_unit(a->Ntype);
        if (left > extent || right > extent)
            return 0;
    } else if (a->Nid != b->Nid)
        return 0;
    stride = sizeptobj(e->Nleft->Ntype);
    if (stride <= 0 || stride > COORD_LIMIT / unit)
        return 0;
    stride *= unit;
    if ((left - right) % stride != 0)
        return 0;
    e->Nop = N_ICONST;
    e->Niconst = (left - right) / stride;
    return 1;
}

static NODE *
eval(NODE *e)
{
    if (e) switch (TOKTYPE_V67C(e->Nop)) {

    /* FALLTHROUGH */
    case TKTY_RWOP:			/* Built-in Reserved-Word ops */
	break;				/* Only Q_ASM for now */

    case TKTY_PRIMARY:
	switch (e->Nop) {
	    case N_FNCALL:
		return evalfun(e);
	    case Q_DOT:
	    case Q_MEMBER:
		e->Nleft = eval(e->Nleft);
	}
	break;				/* Return e */

    case TKTY_SEQ:			/* Just one op, N_EXPRLIST (,) */
	e->Nright = eval(e->Nright);	/* Fold current expression */
	if ((e->Nleft = evaldiscard(eval(e->Nleft))) == NULL) /* Fold previous */
	    return e->Nright;		/* May have flushed Nleft */
	break;				/* Return e */

    case TKTY_UNOP:
	e->Nleft = eval(e->Nleft);
	if ((e->Nop == N_NEG || e->Nop == Q_COMPL)
	    && e->Nleft->Nop == N_CAST && eisconst(e->Nleft->Nleft)
	    && (tisdimode(e->Ntype) || tisdimode(e->Nleft->Ntype)))
	    {
	    NODE *cast = e->Nleft;

	    e->Nleft = cast->Nleft;
	    if (tisdimode(cast->Ntype))
		e->Ntype = cast->Ntype;
	    }
	if (eisconst(e->Nleft))
	    return evalunop(e);		/* Do unary op (or cast) on constant */
	break;

    /* Assignment ops have side effects, so can't eliminate them completely.
    ** However, it may be possible to optimize a non-simple assignment into
    ** a simple assignment, if the right operand is a specific constant
    ** (notably 0).
    ** Also, things like +=1 and -=1 should be turned into ++ and -- since the
    ** code generator has special optimizations for those.
    */
    case TKTY_ASOP:			/* Assignment ops */
	e->Nleft  = eval(e->Nleft);	/* Fold destination */
	e->Nright = eval(e->Nright);	/* Fold right operand, and */
	if (eisconst(e->Nright))	/* check further if it's a constant */
	    return evalasop(e);
	break;				/* return e */

    case TKTY_BINOP:			/* Ordinary binary ops */
	e->Nleft  = eval(e->Nleft);	/* First fold operands */
	e->Nright = eval(e->Nright);
        if (e->Nop == Q_MINUS && clevkcc
          && e->Nleft->Ntype->Tspec == TS_PTR
          && e->Nright->Ntype->Tspec == TS_PTR
          && e->Ntype->Tspec != TS_PTR && foldptrdiff(e))
            return e;
	if (eisconst(e->Nleft)) {
	    if (eisconst(e->Nright))
		return evalbinop(e);	/* Do binary op on two constants */
	    /* Have one constant on left -- not on right.
	    ** ecanon() should have put the constant on right, but
	    ** constant evaluation here may have changed things.
	    */
	    return evalb1op(e);		/* Do binary op on one constant */
	} else if (eisconst(e->Nright))	/* Have one constant on right? */
	    return evalb1op(e);		/* Do binary op on one constant */
	break;			/* Neither operand is a constant. */


    case TKTY_BOOLOP:			/* Relational & logical binary ops */
	e->Nleft  = eval(e->Nleft);

	if (e->Nop == Q_LAND || e->Nop == Q_LOR)      /* Logical operator? */
	    if (eisconst(e->Nleft))
		return evallog(e);

	e->Nright = eval(e->Nright);

	/* Relational or equality op.  Both operands must be constants
	** if we are to evaluate further.
	** Actually, there are a few special cases which could still
	** be optimized if one operand is a constant.  For example,
	** unsigned comparison with 0.
	*/
	if (eisconst(e->Nleft) && eisconst(e->Nright))
	    return evalbinop(e);
	break;

    case TKTY_BOOLUN:			/* Just one op, Q_NOT (!) */
	e->Nleft = eval(e->Nleft);
	if (eisconst(e->Nleft))		/* Is operand a constant? */
	    return setlog(e, !evalbool(e->Nleft));	/* Yes, win */
	break;				/* Return e */

    case TKTY_TERNARY:			/* Just one op, Q_QUERY (?:) */
	e->Nleft = eval(e->Nleft);
	if (eisconst(e->Nleft))		/* Is operand a constant? */
	    return (evalbool(e->Nleft)	/* Yes, return proper branch */
			? eval(e->Nright->Nleft)
			: eval(e->Nright->Nright));

	/* Conditional isn't a constant, so fold both results */
	e->Nright->Nleft = eval(e->Nright->Nleft);
	e->Nright->Nright = eval(e->Nright->Nright);
	break;				/* Return e */

    default:
	int_warn("eval: bad expr op %N", e);
	break;				/* Return e anyway */
    }
    return e;		/* This returns NULL if e was null */
}

/* EVALFUN - Evaluate function call.
*/
static NODE *
evalfun(NODE *e)
{
    NODE *list;
    e->Nleft = eval(e->Nleft);		/* First do function addr */
    for (list = e->Nright; list; list = list->Nleft) {
	if (list->Nop == N_EXPRLIST)
	    list->Nright = eval(list->Nright);
	else {
	    int_warn("evalfun: bad arglist %N", list);
	    break;
	}
    }
    return e;
}

/* EVALBOOL - find boolean truth value of node.
**    Only scalar constants are acceptable.  (float, int, pointer, enum)
**	+1 - TRUE
**	0  - FALSE
**	-1 - not a scalar constant
*/
static int
evalbool(NODE *e)
{
    switch (e->Nop) {
	case N_ACONST:		return 1;	/* Label address is never null */
	case N_PCONST: return (e->Niconst != 0);
	case N_ICONST:
	    if (tisdimode(e->Ntype)) {
		INT hi, lo;
		dimode_iconst_words(e, &hi, &lo);
		return (hi != 0 || lo != 0);
	    }
	    return (e->Niconst != 0);
	case N_FCONST:	return (e->Nfpwords[0] != 0 || e->Nfpwords[1] != 0);
    }
    return -1;
}

/* EVALLOG - Evaluate a logical binary expression, either && or ||.
*/
static NODE *
evallog(NODE *e)
{
    NODE *etmp;
    int torf;

    if ((torf = evalbool(e->Nleft)) < 0)
	return e;			/* 1st operand not constant. */
    if (e->Nop == Q_LAND) {		/* For logical AND, */
	if (torf == 0)			/* if 1st operand false, */
	    return setlog(e, 0);	/* entire result is false. */
    } else {				/* For logical OR, */
	if (torf != 0)			/* if 1st operand true, */
	    return setlog(e, 1);	/* entire result is true. */
    }
    e->Nright = eval(e->Nright);	/* No joy; must now eval right */
    /* A constant right operand needs no synthetic comparison or cast. */
    if ((torf = evalbool(e->Nright)) >= 0)
	return setlog(e, torf);
    e->Nop = Q_NEQ;			/* Transform 1&&e or 0||e */
    e->Nleft->Ntype = inttype;		/* into (0 != e) */
    setlog(e->Nleft, 0);
    etmp = e->Nleft;			/* Swap to make (e != 0) */
    e->Nleft = e->Nright;
    e->Nright = etmp;
    e = convnullcomb(convbinary(e));
    e->Ntype = inttype;			/* Result of != is int */

    if (eisconst(e->Nleft))		/* If both sides now constant, */
	return evalbinop(e);		/* evaluate (e != 0) */
    return e;
}

/* EVALOP - evaluate operators of type TKTY_BINOP and TKTY_BOOLOP
**	with the exception of the logical operators (&& and ||).
**	All operands are known to be constants; "good" constants
**	are N_ICONST, N_PCONST, N_FCONST.
**
**	Relational/Equality ops:
**		== != < > <= >=
**	Arithmetic & Bitwise ops:
**		* / % + - << >> & ^ |
**
** Note that the comparison ops can have scalar arguments,
** as can the additive (+ -).
** Also, four ops (+ - << >>) can have operands which differ in type; this
** needs to be checked for.
*/

#if SYS_CSI			/* FEW 2A(40) 29-Jul-92 */
static int
chkovf(int unsign, int subtra)	/* check for arithmetic overflow */
#else
static int
chkovf(void)			/* check for arithmetic overflow */
#endif
{		
#ifdef __COMPILER_KCC__
    /* On the PDP-6 JFCL 011 also tests the PC-change flag.  Normal
     * branches set that flag, so it is NOT a numeric overflow indicator.
     * AR overflow (JFCL 010) covers arithmetic including floating overflow.
     * Keep the test before SETZ so the flag is consumed exactly once. */
    asm("\tSETO	1,\n");		/* PREPARE TO RETURN TRUE (OVERFLOW) */
#if SYS_CSI			/* FEW 2A(40) 29-Jul-92 */
    if (unsign)
	{
	asm ("\tJFCL   4, .+2\n");	/* for unsigned overflow, check CARRY0 */

	if (subtra)
	    asm ("\tPOPJ 17,\n"); /* unsigned subtraction: true if clear */
	}
    else
	asm("\tJFCL   10, .+2\n");	/* Test AR overflow only; not PC-change flag */
#else
    asm("\tJFCL   10, .+2\n");	/* Test AR overflow only; not PC-change flag */
#endif
    asm("\tSETZ	1,\n");		/* IF NO OVERFLOW, RETURN FALSE      */
#else
#if SYS_CSI
    (void)unsign;
    (void)subtra;
#endif
    return 0;			/* assumes no overflow */
#endif
}

#if KCC_PHASE_PARSE
void
dimode_iconst_words_v66z(NODE *n, INT *hi, INT *lo)
{
    INT l = n->Niconst;
    INT h = (n->Nflag & NF_WIDE) ? n->n_var1.n_int :
        tisunsign(n->Ntype) ? 0 : dimode_sighi(l);
    *hi = h & dimode_hi36mask();
    *lo = l & dimode_lo35mask();
}
#endif

static void
dimode_iconst_put(NODE *e, INT hi, INT lo)
{
    hi &= dimode_hi36mask();
    e->Niconst = lo & dimode_lo35mask();
    e->n_var1.n_int = hi;
    e->Nflag |= NF_WIDE;
}

#ifdef __COMPILER_KCC__
/*
** Native KCC has a 71-bit unsigned long long DImode.  Keep this path
** scalar so KCC can compile itself without needing hosted helper types.
*/
typedef unsigned long long DIMODE_UACC;
#define DIMODE71ACC ((DIMODE_UACC)~(DIMODE_UACC)0)
#define DIMODE_SIGNACC (((DIMODE_UACC)0400000000000ULL) << 35)

static DIMODE_UACC
dimode_to_acc(INT hi, INT lo)
{
    lo = dimode_lo_expand(hi, lo);
    return ((((DIMODE_UACC)(hi & dimode_hi36mask())) << 35)
	    | ((DIMODE_UACC)(lo & dimode_lo35mask())))
	& DIMODE71ACC;
}

static long long
dimode_signed_acc(DIMODE_UACC acc)
{
    if (acc & DIMODE_SIGNACC)
	return (long long)(acc | ~DIMODE71ACC);
    return (long long)acc;
}

static DIMODE_UACC
dimode_from_signed(long long v)
{
    return ((DIMODE_UACC)v) & DIMODE71ACC;
}
#else
/*
** Hosted DImode folding must also work on ILP32 compilers that have no
** __int128.  Represent the 71 target bits exactly as KCC stores them:
** one 36-bit high word and one 35-bit low word.  INT is guaranteed by
** cc.h to be at least 36 bits on every hosted build.
*/
typedef struct dimode_hacc {
    unsigned INT hi;
    unsigned INT lo;
} DIMODE_HACC;

static unsigned INT
dimode_hmask36(void)
{
    return (unsigned INT)0777777777777ULL;
}

static unsigned INT
dimode_hmask35(void)
{
    return (unsigned INT)0377777777777ULL;
}

static unsigned INT
dimode_hsign36(void)
{
    return (unsigned INT)0400000000000ULL;
}

static void
dimode_hmake(DIMODE_HACC *a, INT hi, INT lo)
{
    lo = dimode_lo_expand(hi, lo);
    a->hi = ((unsigned INT)hi) & dimode_hmask36();
    a->lo = ((unsigned INT)lo) & dimode_hmask35();
}

static void
dimode_hput(NODE *e, const DIMODE_HACC *a)
{
    dimode_iconst_put(e, (INT)a->hi, (INT)a->lo);
}

static void
dimode_hadd(DIMODE_HACC *r, const DIMODE_HACC *a,
	    const DIMODE_HACC *b)
{
    unsigned INT lo;

    lo = a->lo + b->lo;
    r->lo = lo & dimode_hmask35();
    r->hi = (a->hi + b->hi + (lo >> 35)) & dimode_hmask36();
}

static void
dimode_hsub(DIMODE_HACC *r, const DIMODE_HACC *a,
	    const DIMODE_HACC *b)
{
    unsigned INT borrow;

    borrow = a->lo < b->lo;
    r->lo = (a->lo - b->lo) & dimode_hmask35();
    r->hi = (a->hi - b->hi - borrow) & dimode_hmask36();
}

static void
dimode_hand(DIMODE_HACC *r, const DIMODE_HACC *a,
	    const DIMODE_HACC *b)
{
    r->hi = a->hi & b->hi;
    r->lo = a->lo & b->lo;
}

static void
dimode_hor(DIMODE_HACC *r, const DIMODE_HACC *a,
	   const DIMODE_HACC *b)
{
    r->hi = a->hi | b->hi;
    r->lo = a->lo | b->lo;
}

static void
dimode_hxor(DIMODE_HACC *r, const DIMODE_HACC *a,
	    const DIMODE_HACC *b)
{
    r->hi = a->hi ^ b->hi;
    r->lo = a->lo ^ b->lo;
}

static void
dimode_hlsh(DIMODE_HACC *r, const DIMODE_HACC *a, int n)
{
    if (n <= 0) {
	*r = *a;
	return;
    }
    if (n >= 71) {
	r->hi = 0;
	r->lo = 0;
	return;
    }
    if (n < 35) {
	r->hi = ((a->hi << n) | (a->lo >> (35 - n)))
	    & dimode_hmask36();
	r->lo = (a->lo << n) & dimode_hmask35();
	return;
    }
    r->hi = ((a->lo << (n - 35))
             | (n == 35 ? (a->hi << 35) : 0)) & dimode_hmask36();
    r->lo = 0;
}

static void
dimode_hrsh(DIMODE_HACC *r, const DIMODE_HACC *a, int n, int signext)
{
    unsigned INT sign, fill36, fill35;
    int k;

    if (n <= 0) {
	*r = *a;
	return;
    }
    sign = signext && ((a->hi & dimode_hsign36()) != 0);
    if (n >= 71) {
	r->hi = sign ? dimode_hmask36() : 0;
	r->lo = sign ? dimode_hmask35() : 0;
	return;
    }
    if (n < 35) {
	r->lo = ((a->lo >> n) | (a->hi << (35 - n)))
	    & dimode_hmask35();
	r->hi = a->hi >> n;
	if (sign) {
	    fill36 = dimode_hmask36() ^ (dimode_hmask36() >> n);
	    r->hi |= fill36;
	}
	return;
    }
    k = n - 35;
    /* At exactly 35 bits the top bit of the 36-bit high word remains
     * as bit 35 of the shifted 71-bit value.  Preserve it in the high
     * result word; larger shifts move every source bit into low35. */
    if (sign)
	r->hi = dimode_hmask36();
    else if (k == 0)
	r->hi = (a->hi >> 35) & 1;
    else
	r->hi = 0;
    r->lo = (a->hi >> k) & dimode_hmask35();
    if (sign && k > 0) {
	fill35 = dimode_hmask35() ^ (dimode_hmask35() >> k);
	r->lo |= fill35;
    }
}

/* Fold a product modulo 2^71 without a host integer wider than 36
** bits. Shift the multiplier down until exhausted; the duplicated
** low-word sign bit is reconstructed only by dimode_hput. */
static void
dimode_hmul(DIMODE_HACC *r, const DIMODE_HACC *a, const DIMODE_HACC *b)
{
    DIMODE_HACC x = *a, y = *b, tmp;
    r->hi = r->lo = 0;
    while (y.hi || y.lo) {
        if (y.lo & 1) {
            dimode_hadd(&tmp, r, &x);
            *r = tmp;
        }
        dimode_hrsh(&tmp, &y, 1, 0);
        y = tmp;
        dimode_hlsh(&tmp, &x, 1);
        x = tmp;
    }
}

static void
dimode_hneg(DIMODE_HACC *r, const DIMODE_HACC *a)
{
    DIMODE_HACC z;

    z.hi = 0;
    z.lo = 0;
    dimode_hsub(r, &z, a);
}

static int
dimode_hucmp(const DIMODE_HACC *a, const DIMODE_HACC *b)
{
    if (a->hi != b->hi)
	return a->hi < b->hi ? -1 : 1;
    if (a->lo != b->lo)
	return a->lo < b->lo ? -1 : 1;
    return 0;
}

static int
dimode_hscmp(const DIMODE_HACC *a, const DIMODE_HACC *b)
{
    int aneg, bneg;

    aneg = (a->hi & dimode_hsign36()) != 0;
    bneg = (b->hi & dimode_hsign36()) != 0;
    if (aneg != bneg)
	return aneg ? -1 : 1;
    return dimode_hucmp(a, b);
}

static void
dimode_hfrom_int(DIMODE_HACC *a, INT v, int signext)
{
    unsigned INT uv;

    uv = (unsigned INT)v;
    a->lo = uv & dimode_hmask35();
    if (signext && v < 0)
	a->hi = dimode_hmask36();
    else
	a->hi = (uv >> 35) & 1;
}
#endif

/* Interpret a three-way comparison result. All callers have already
** classified the operation as a relational operator. */
static int
fold_relation_v67d(int op, int cmp)
{
    switch (op) {
    case Q_EQUAL: return cmp == 0;
    case Q_NEQ: return cmp != 0;
    case Q_LESS: return cmp < 0;
    case Q_GREAT: return cmp > 0;
    case Q_LEQ: return cmp <= 0;
    default: return cmp >= 0;
    }
}

static NODE *
evalbinop(NODE *e)
{
    INT	l, l2;
    unsigned INT ul, ul2;
    int log = -1;
    NODE *eleft = e->Nleft;
#if SYS_CSI			/* FEW 2A(40) 29-Jul-92 */
    int unsign = 0, subtra = 0;
#endif

#if SYS_CSI			/* FEW 2A(40) 29-Jul-92 */
    chkovf(unsign, subtra);		/* clear machine overflow flags */
#else
    chkovf();				/* clear machine overflow flags */
#endif    

    if (eleft->Nop == N_ACONST || e->Nright->Nop == N_ACONST)
        return e;
    switch (eleft->Ntype->Tspec) {
#if defined(__COMPILER_KCC__) && !SYS_CSI
    case TS_INT: case TS_LONG: case TS_UINT: case TS_ULONG:
        {
            int uns = tisunsign(eleft->Ntype);
            ul = (unsigned INT)eleft->Niconst;
            ul2 = (unsigned INT)e->Nright->Niconst;
            switch (e->Nop) {
            case Q_PLUS:
                if (eleft->Ntype != e->Nright->Ntype) return e;
                ul += ul2;
                break;
            case Q_MINUS: ul -= ul2; break;
            case Q_MPLY: ul *= ul2; break;
            case Q_ANDT: ul &= ul2; break;
            case Q_OR: ul |= ul2; break;
            case Q_XORT: ul ^= ul2; break;
            case Q_DIV: case Q_MOD:
                if (!ul2) error("divide by zero");
                else if (e->Nop == Q_DIV)
                    ul = uns ? ul / ul2 : (unsigned INT)((INT)ul / (INT)ul2);
                else
                    ul = uns ? ul % ul2 : (unsigned INT)((INT)ul % (INT)ul2);
                break;
            case Q_LSHFT: ul <<= e->Nright->Niconst; break;
            case Q_RSHFT:
                if (uns) ul >>= e->Nright->Niconst;
                else ul = (unsigned INT)((INT)ul >> e->Nright->Niconst);
                break;
            case Q_EQUAL: case Q_NEQ:
            case Q_LESS: case Q_GREAT: case Q_LEQ: case Q_GEQ:
                l = ul == ul2 ? 0 :
                    (uns ? ul < ul2 : (INT)ul < (INT)ul2) ? -1 : 1;
                return setlog(e, fold_relation_v67d(e->Nop, (int)l));
            default: return e;
            }
            eleft->Niconst = (INT)ul;
            break;
        }
#else
    case TS_INT:
    case TS_LONG:
	l = eleft->Niconst;
	l2 = e->Nright->Niconst;
	switch (e->Nop) {
	case Q_PLUS:	if (eleft->Ntype != e->Nright->Ntype)
			    return e;		/* Give up if int+ptr */
			l += l2;	break;
	case Q_MINUS:	l -= l2;	break;	/* l integ, so l2 is integ */
	case Q_MPLY:	l *= l2;	break;
	case Q_DIV:	if (l2 == 0)
			    error("divide by zero");
			else
			    l /= l2;
			break;
	case Q_MOD:	if (l2 == 0)
			    error("divide by zero");
			else
			    l %= l2;
			break;
	case Q_ANDT:	l &= l2;	break;
	case Q_OR:	l |= l2;	break;
	case Q_XORT:	l ^= l2;	break;
	case Q_LSHFT:	l <<= l2;	break;
	case Q_RSHFT:	l >>= l2;	break;

	case Q_EQUAL:	log = l == l2;	break;
	case Q_NEQ:	log = l != l2;	break;
	case Q_LESS:	log = l  < l2;	break;
	case Q_GREAT:	log = l  > l2;	break;
	case Q_LEQ:	log = l <= l2;	break;
	case Q_GEQ:	log = l >= l2;	break;
	default:
	    return e;
	}
	if (log >= 0) return setlog(e, log);
	eleft->Niconst = l;
	break;

    case TS_UINT:
    case TS_ULONG:
	/* INT may be wider than the PDP-10 target word on a Unix host.
	 * Mask BEFORE unsigned shifts/comparisons, not merely when emitting
	 * the folded constant, or (~0U >> 1) becomes all ones again. */
	ul = (unsigned INT)eleft->Niconst & (unsigned INT)0777777777777ULL;
	ul2 = (unsigned INT)e->Nright->Niconst & (unsigned INT)0777777777777ULL;
	switch (e->Nop) {
	case Q_PLUS:
#if SYS_CSI			/* FEW 2A(40) 29-Jul-92 */	    
			unsign = 1;
#endif	
			if (eleft->Ntype != e->Nright->Ntype)
			    return e;		/* Give up if int+ptr */
			ul += ul2;	break;
	case Q_MINUS:
#if SYS_CSI			/* FEW 2A(40) 29-Jul-92 */	    
			unsign = 1;
			subtra = 1;
#endif	
			ul -= ul2;	break;	/* ul integ, so ul2 is integ */
	case Q_MPLY:	ul *= ul2;	break;
	case Q_DIV:	if (ul2 == 0)
			    error("divide by zero");
			else
			    ul /= ul2;
			break;
	case Q_MOD:	if (ul2 == 0)
			    error("divide by zero");
			else
			    ul %= ul2;
			break;
	case Q_ANDT:	ul &= ul2;	break;
	case Q_OR:	ul |= ul2;	break;
	case Q_XORT:	ul ^= ul2;	break;
		/* For shifts, don't apply convs to right operand! */
	case Q_LSHFT:	ul <<= e->Nright->Niconst;	break;
	case Q_RSHFT:	ul >>= e->Nright->Niconst;	break;

	case Q_EQUAL:	log = ul == ul2;	break;
	case Q_NEQ:	log = ul != ul2;	break;
	case Q_LESS:	log = ul  < ul2;	break;
	case Q_GREAT:	log = ul  > ul2;	break;
	case Q_LEQ:	log = ul <= ul2;	break;
	case Q_GEQ:	log = ul >= ul2;	break;
	default:
	    return e;
	}
	if (log >= 0) return setlog(e, log);
	eleft->Niconst = (INT)(ul & (unsigned INT)0777777777777ULL);
	break;

#endif

    case TS_FLOAT:
    case TS_DOUBLE:
    case TS_LNGDBL:
        {
            int cmp = fp_cmp_v62c(eleft->Nfpwords,e->Nright->Nfpwords);
            int single = eleft->Ntype->Tspec == TS_FLOAT;
            /* Keep PDP-6 single arithmetic's positive-direction ties.
            ** The portable double helpers round to nearest/even;
            ** hardware double instructions round magnitude ties upward. */
            int mode = single ? tgcpu == TGCPU_PDP6 :
                       (tgcpu != TGCPU_PDP6 && tgcpu != TGCPU_KA ? 3 : 0);
            /* DEC Processor Reference Manual (1982), 2-23..2-25:
            ** KI10 DFDV has no rounding bit. */
            if (!single && tgcpu==TGCPU_KI && e->Nop==Q_DIV)
                mode=2;

            switch (e->Nop) {
            case Q_EQUAL: case Q_NEQ: case Q_LESS:
            case Q_GREAT: case Q_LEQ: case Q_GEQ:
                return setlog(e, fold_relation_v67d(e->Nop, cmp));
            case Q_PLUS: case Q_MINUS: case Q_MPLY: case Q_DIV:
                fp_bin_v62c(eleft->Nfpwords,e->Nright->Nfpwords,
                            e->Nop,single,mode);
                break;
            default: return e;
            }
            if (log>=0) return setlog(e,log);
        }
        break;

    case TS_PTR:
	/* Operations on constant pointers are tricky because the result
	** can depend on the runtime environment (whether running
	** with extended addressing or not, using OWGBPs or not).  However,
	** compile-time comparisons can be done in a way that
	** duplicates the machine-independent code generated for
	** runtime comparisons.
	*/
	ul = eleft->Niconst;
	ul2 = e->Nright->Niconst;
	l  = (ul  << 6) | (ul  >> (TGSIZ_WORD-6));	/* Set up L and L2 */
	l2 = (ul2 << 6) | (ul2 >> (TGSIZ_WORD-6));	/* for comparisons */
	if (l  & 040) l  ^= 077;
	if (l2 & 040) l2 ^= 077;
	switch (e->Nop) {
	case Q_PLUS:			/* Give up if pointer arith */
	case Q_MINUS:
	default:
	    return e;

	case Q_EQUAL:	log = l == l2;	break;
	case Q_NEQ:	log = l != l2;	break;
	case Q_LESS:	log = l  < l2;	break;
	case Q_GREAT:	log = l  > l2;	break;
	case Q_LEQ:	log = l <= l2;	break;
	case Q_GEQ:	log = l >= l2;	break;
	}
	return setlog(e, log);

#ifdef __COMPILER_KCC__
    case TS_LONGLONG:
    case TS_ULONGLONG:
        {
            INT hi1, lo1, hi2, lo2;
            DIMODE_UACC a, b, acc;
            int unsign = tisunsign(eleft->Ntype);
            int cmp;

            dimode_iconst_words(eleft, &hi1, &lo1);
            dimode_iconst_words(e->Nright, &hi2, &lo2);
            switch (e->Nop) {
            case Q_EQUAL: case Q_NEQ: case Q_LESS: case Q_GREAT:
            case Q_LEQ: case Q_GEQ:
                /* Compare the canonical halves directly. The low word
                ** contains only 35 bits, so signed comparison is safe. */
                if (hi1 != hi2)
                    cmp = (unsign ? (unsigned INT)hi1 < (unsigned INT)hi2 :
                           hi1 < hi2) ? -1 : 1;
                else
                    cmp = lo1 < lo2 ? -1 : lo1 != lo2;
                return setlog(e, fold_relation_v67d(e->Nop, cmp));
            default: break;
            }
            a = dimode_to_acc(hi1, lo1);
            b = dimode_to_acc(hi2, lo2);
            /* Addition/subtraction and bitwise operations have the same
            ** 71-bit modular representation for either signedness. */
            switch (e->Nop) {
            case Q_PLUS: acc = a + b; break;
            case Q_MINUS: acc = a - b; break;
            case Q_MPLY: acc = a * b; break;
            case Q_ANDT: acc = a & b; break;
            case Q_OR: acc = a | b; break;
            case Q_XORT: acc = a ^ b; break;
            case Q_LSHFT: acc = a << e->Nright->Niconst; break;
            case Q_RSHFT:
                if (unsign) acc = a >> e->Nright->Niconst;
                else acc = (DIMODE_UACC)(dimode_signed_acc(a) >> e->Nright->Niconst);
                break;
            default: return e;
            }
            dimode_iconst_put(eleft, (INT)(acc >> 35), (INT)acc);
            break;
        }

#else
    case TS_LONGLONG:
    case TS_ULONGLONG:
	{
	INT hi1, lo1, hi2, lo2;
	DIMODE_HACC a1, a2, acc;
	int cmp;
	int unsign = tisunsign(eleft->Ntype);
	int shft;

	dimode_iconst_words(eleft, &hi1, &lo1);
	dimode_iconst_words(e->Nright, &hi2, &lo2);
	dimode_hmake(&a1, hi1, lo1);
	dimode_hmake(&a2, hi2, lo2);
	switch (e->Nop) {
	case Q_PLUS:
	    dimode_hadd(&acc, &a1, &a2);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_MINUS:
	    dimode_hsub(&acc, &a1, &a2);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_MPLY:
	    dimode_hmul(&acc, &a1, &a2);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_ANDT:
	    dimode_hand(&acc, &a1, &a2);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_OR:
	    dimode_hor(&acc, &a1, &a2);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_XORT:
	    dimode_hxor(&acc, &a1, &a2);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_LSHFT:
	    shft = e->Nright->Niconst;
	    dimode_hlsh(&acc, &a1, shft);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_RSHFT:
	    shft = e->Nright->Niconst;
	    dimode_hrsh(&acc, &a1, shft, !unsign);
	    dimode_hput(eleft, &acc);
	    break;
	case Q_EQUAL:
	    return setlog(e, dimode_hucmp(&a1, &a2) == 0);
	case Q_NEQ:
	    return setlog(e, dimode_hucmp(&a1, &a2) != 0);
	case Q_LESS:
	case Q_GREAT:
	case Q_LEQ:
	case Q_GEQ:
	    cmp = unsign ? dimode_hucmp(&a1, &a2) : dimode_hscmp(&a1, &a2);
	    if (e->Nop == Q_LESS)
		return setlog(e, cmp < 0);
	    if (e->Nop == Q_GREAT)
		return setlog(e, cmp > 0);
	    if (e->Nop == Q_LEQ)
		return setlog(e, cmp <= 0);
	    return setlog(e, cmp >= 0);
	default:
	    return e;
	}
	break;
	}
#endif

    default:
	int_warn("evalbinop: bad type %N", e);
	return e;
    }

    /* 
     * Now check hardware flags for numeric overflow
     */

#if SYS_CSI
    if (chkovf(unsign, subtra))
#elif defined(__COMPILER_KCC__)
    /* AR overflow is signed and word-local. A carry between the
    ** two words of a wide constant is not a 71-bit overflow.
    ** Match the hosted wide folder's modular result semantics. */
    if (chkovf() && !tisunsign(eleft->Ntype) && !tisdimode(eleft->Ntype))
#else
    if (chkovf())
#endif
	error("constant expression overflow");

    return copyflag(eleft, e);
}

/* EVALUNOP - Evaluate operators of type TKTY_UNOP (unary operators),
**	where operand is a constant.
**	Unary ops:
**		(cast) ~ -
*/

/* Fold unary minus on a DImode integer constant (__negdi2). */
#ifdef __COMPILER_KCC__
static void
dimode_neg_iconst(NODE *e)
{
    INT hi, lo;
    DIMODE_UACC acc;
    long long sr;

    dimode_iconst_words(e, &hi, &lo);
    acc = dimode_to_acc(hi, lo);
    if (tisunsign(e->Ntype))
	sr = -(long long)acc;
    else
	sr = -dimode_signed_acc(acc);
    acc = dimode_from_signed(sr);
    dimode_iconst_put(e, (INT)(acc >> 35), (INT)acc);
}

#else
static void
dimode_neg_iconst(NODE *e)
{
    INT hi, lo;
    DIMODE_HACC a, acc;

    dimode_iconst_words(e, &hi, &lo);
    dimode_hmake(&a, hi, lo);
    dimode_hneg(&acc, &a);
    dimode_hput(e, &acc);
}
#endif

/* Fold ones-complement on a DImode integer constant (onecmpldi). */
static void
dimode_compl_iconst(NODE *e)
{
    INT hi, lo;

    lo = e->Niconst;
    if (e->Nflag & NF_WIDE)
	hi = e->n_var1.n_int;
    else if (tisunsign(e->Ntype))
	hi = 0;
    else
	hi = dimode_sighi(lo);
    dimode_iconst_put(e, ~hi, ~lo);
}

static NODE *
evalunop(NODE *e)
{
    switch (e->Nop) {
    case N_CAST:
	return evalcast(e);	/* Handles all types */

    case Q_COMPL:
	switch (e->Ntype->Tspec) {
	case TS_INT:
	case TS_LONG:
		e->Nleft->Niconst = ~ e->Nleft->Niconst;
		break;
	case TS_UINT:
	case TS_ULONG:
		e->Nleft->Niconst = ~ (unsigned INT)e->Nleft->Niconst;
		break;
	case TS_LONGLONG:
	case TS_ULONGLONG:
		dimode_compl_iconst(e->Nleft);
		break;
	default:
	    if (tisdimode(e->Ntype))
		dimode_compl_iconst(e->Nleft);
	    else
		int_warn("evalunop: bad ~ %N", e);
	}
	return copyflag(e->Nleft, e);

    case N_NEG:
	switch (e->Ntype->Tspec) {
	case TS_INT:
	case TS_LONG:
		e->Nleft->Niconst = -(e->Nleft->Niconst);
		break;
	case TS_UINT:
	case TS_ULONG:
		e->Nleft->Niconst = -(e->Nleft->Niconst); // FW KCC-NT
		break;
	case TS_LONGLONG:
	case TS_ULONGLONG:
		dimode_neg_iconst(e->Nleft);
		break;
        case TS_FLOAT:
        case TS_DOUBLE:
        case TS_LNGDBL:
            fp_neg_v62c(e->Nleft->Nfpwords,e->Ntype->Tspec==TS_FLOAT);
            break;
	default:
	    if (tisdimode(e->Ntype))
		dimode_neg_iconst(e->Nleft);
	    else
		{
		int_warn("evalunop: bad - %N", e);
		return e;
		}
	}
	return copyflag(e->Nleft, e);

    case N_PTR:
	break;			/* Don't try to hack pointer constants! */
    default:
	int_warn("evalunop: bad op %N", e);
    }
    return e;
}

/* EVALB1OP - Handle binary ops where one operand isn't a constant.
**	The operator will be one of * / % + - << >> & | ^.
**	Ops which are commutative & associative (+ * & | ^) can still be folded
**	with constants farther along.
**	The bitwise ops (&^|) are always OK for unsigned ops, and OK
**	for signed if twos-complement representation is used. (True for KCC)
**	It is only OK for signed/float + and * if there is no overflow.
**		This is hard to be sure of, though.
** WARNING: non-constant operands with side effects, like "volatile",
** require special handling!
** This is why anything that reduces to a constant value calls eseqdisc()
** to turn the expression into a comma-expr if the non-constant part has
** side effects.
**
** Special cases:
**		e = any valid type (pointer, float, integral)
**		fi = float or integral
**		i = integral type (signed or unsigned)
**		ui = unsigned integral
**		si = signed integral
** Zero		   One		~Zero (-1)		Power-of-2
** fi*0 => (fi,0)  fi*1 => fi	fi*(-1) => -fi		ui*log2(n) => ui<<n
** 0/fi => (fi,0)  fi/1 => fi	fi/(-1) => -fi		ui/log2(n) => ui>>n
** 0%i  => (i,0)   i%1  =>(i,0)	si%(-1) => (si,0)	ui%log2(n) => ui&(n-1)
** fi/0	fi Warning
** i%0	(i,0) Warning
** e+0  => e
** e-0  => e
** 0-fi  => -fi
** 0<<i => (i,0)
** 0>>i => (i,0)
** i<<0 => i
** i>>0 => i
** i&0  => (i,0)		i&-1	=> i
** i|0  => i			i|-1	=> (i,-1)
** i^0  => i			i^-1	=> ~i
*/	
#define ekeepright(e) eseqdisc((e)->Nleft, (e)->Nright)
#define ekeepleft(e)  eseqdisc((e)->Nright, (e)->Nleft)

/* Return -1/0/1 only for these exact floating constants, 2 otherwise.
** Ignore the copied low sign for doubles when testing integral units. */
static int
fp_unit_v62c(NODE *n)
{
    unsigned INT h;
    if (n->Nop!=N_FCONST ||
        ((unsigned INT)n->Nfpwords[1]&0377777777777ULL)) return 2;
    h=(unsigned INT)n->Nfpwords[0]&0777777777777ULL;
    if (!h) return 0;
    if (h==0201400000000ULL) return 1;
    if (h==0576400000000ULL) return -1;
    return 2;
}

static NODE *
evalb1op(NODE *e)
{
    NODE *eleft, *elast, *er, *elr;
    int assocf = 0;

    /* First see whether operator is commutative & associative,
    ** and if so we make sure the constant is on the right.  This both
    ** reduces complexity of the rest of the code and helps optimize the
    ** code generation as many PDP10 operators can take immediate
    ** constant values, which CCGEN2 tends to generate because it does the
    ** left-hand node first.
    */
    if ((e->Ntype->Tspec != TS_FLOAT
	  && e->Ntype->Tspec != TS_DOUBLE
	  && e->Ntype->Tspec != TS_LNGDBL)
	 && (e->Nop == Q_PLUS || e->Nop == Q_MPLY
	  || e->Nop == Q_OR || e->Nop == Q_ANDT || e->Nop == Q_XORT)) {
	assocf = 1;
	if (!eisconst(e->Nright)) {	/* Commute to get constant on right */
	    NODE *t;
	    t = e->Nleft;
	    e->Nleft = e->Nright;
	    e->Nright = t;
	}
    }

    /* At this point all we know is that the operator is a binary op and
    ** one of its operands is a constant.  If it is not an associative op, all
    ** we can do is check for special cases (see comments at start of page).
    */
#if NEW > 1
    if (tisinteg(e->Ntype)) {		/* Check integral types */
	INT icon;			/* Get normalized constant value */
	NODE *iconnode;

	iconnode = (e->Nleft->Nop == N_ICONST ? e->Nleft : e->Nright);
	if (tisdimode(e->Ntype)) {
	    INT hi, lo;

	    dimode_iconst_words(iconnode, &hi, &lo);
	    if (hi == 0)
		icon = lo;
	    else
		icon = 3;		/* Not an identity or low-word power. */
	} else
	    icon = iconnode->Niconst;
	if (icon >= -1 && icon <= 1)	/* Test for winning constant vals */
	switch (e->Nop) {
	case Q_MPLY:			/* Cuz commuted, const on right */
		if (icon == 0)
		    return ekeepright(e);	/* i*0 => (i,0) */
		if (icon == 1)
		    return e->Nleft;	/* i*1 => i */
		e->Nop = N_NEG;		/* i*(-1) => -i */
		return e;
	case Q_DIV:
		if (icon == 0) {
		    if (eisiconst(e->Nleft))
			return ekeepleft(e);	/* 0/i => (i,0)*/
		    advise("Division by zero ignored");
		    return e->Nleft;		/* i/0 => i */
		}
		if (eisiconst(e->Nright)) {
		    if (icon == 1)
			return e->Nleft;	/* i/1 => i */
		    if (tissigned(e->Ntype)) {
			e->Nop = N_NEG;		/* si/(-1) => -si */
			return e;
		    } else break;		/* Cannot do ui/(-1) */
		}
		break;
	case Q_MOD:
		if (icon == 0) {
		    if (eisiconst(e->Nright))
			advise("Division by zero");
		    return ekeepleft(e);	/* 0%i => (i,0)*/
		    				/* i%0 => (i,0) */
		}
		if (!eisiconst(e->Nright))	/* Ensure icon on right */
		    break;
		if (icon == 1 || tissigned(e->Ntype)) {
						/* i%1    => (i,0) */
		    e->Nright->Niconst = 0;	/* si%(-1) => (si,0) */
		    return ekeepright(e);
		}				/* Note ui%(-1) is variable! */
		break;
	case Q_PLUS:
		if (icon == 0)		/* Cuz commuted, const on rt */
		    return e->Nleft;	/* e+0 => e */
		break;
	case Q_MINUS:
		if (icon == 0 && e->Nleft->Nop==N_ICONST) {
		    e->Nop = N_NEG;	/* 0-e => -e */
		    e->Nleft = e->Nright;
		    return e;
		}
		break;
	case Q_LSHFT:			/* << same as >> here */
	case Q_RSHFT:			/* If either operand 0, */
		if (icon == 0)		/* always return left val! */
		    return ekeepleft(e);
		break;			/* Cuz 0<<i is (i,0), i<<0 is (0,i) */
	case Q_ANDT:
		if (icon == 0)		/* Cuz commuted, const on rt */
		    return ekeepright(e);	/* i&0 => (i,0) */
		if (icon == -1)
		    return e->Nleft;	/* i&(-1) => i */
		break;
	case Q_OR:
		if (icon == 0)		/* Cuz commuted, const on rt */
		    return e->Nleft;	/* i|0 => i */
		if (icon == -1)
		    return ekeepright(e);	/* i|(-1) => (i,-1)*/
		break;
	case Q_XORT:
		if (icon == 0)		/* Cuz commuted, const on rt */
		    return e->Nleft;	/* i^0 => i */
		if (icon == -1) {
		    e->Nop = Q_COMPL;	/* i^(-1) => ~i */
		    return e;
		}
		break;

	} else if (e->Nright->Nop == N_ICONST
		 && (icon&(icon-1))==0
		 && tisunsign(e->Ntype)) {
	    /* Last hope - if constant is right-hand and a power of 2,
	    ** (yes, that expression works as a test!) then
	    ** good optimizations are possible for unsigned *,/,%.
	    */
	    if (e->Nop == Q_MPLY) {	/* ui*log2(n) becomes ui<<n */
		e->Nop = Q_LSHFT;
		e->Nright->Niconst = binexp(icon);
		e->Nright->Ntype = inttype;	/* Be safe */
		return e;
	    } else if (e->Nop == Q_DIV) {	/* ui/log2(n) => ui>>n */
		e->Nop = Q_RSHFT;
		e->Nright->Niconst = binexp(icon);
		e->Nright->Ntype = inttype;
		return e;
	    } else if (e->Nop == Q_MOD) {	/* ui%log2(n) => ui&(n-1) */
		e->Nop = Q_ANDT;
		e->Nright->Niconst = icon-1;
		/* preserve prior type of constant */
		return e;
	    }
	}
    } else if (tisfloat(e->Ntype)) {	/* Check floating types */
	if (e->Ntype->Tspec != TS_LNGDBL)	/* Someday may be different */
	    switch (e->Nop) {
	    case Q_DIV:
		if (eisconst(e->Nleft) && fp_unit_v62c(e->Nleft)==0)
		    return ekeepleft(e);	/* 0/f => (f,0) */

		/* Drop thru to check for f/0, f/1 and f/(-1) */
	    /* FALLTHROUGH */
	    case Q_MPLY:
		if (!eisconst(e->Nright))
		    break;
		if (fp_unit_v62c(e->Nright)==0) {
		    if (e->Nop == Q_DIV) {
			advise("Division by zero ignored");
			return e->Nleft;
		    }
		    return ekeepright(e);	/* f*0 => (f,0) */
		}
		if (fp_unit_v62c(e->Nright)==1)
		    return e->Nleft;		/* f*1 or f/1 => f */
		if (fp_unit_v62c(e->Nright)==-1) {
		    e->Nop = N_NEG;		/* f*(-1) or f/(-1) => -f */
		    return e;
		}
		break;
	    case Q_PLUS:
		if (e->Nright->Nop == N_FCONST && fp_unit_v62c(e->Nright)==0)
		    return e->Nleft;		/* f+0 => f */
		break;
	    case Q_MINUS:
		if (eisconst(e->Nleft) && fp_unit_v62c(e->Nleft)==0) {
		    e->Nop = N_NEG;
		    e->Nleft = e->Nright;
		    return e;			/* 0-f => -f */
		}
		break;
	    }
    } else {				/* Assume pointer, check + and - */
	if (eisiconst(e->Nright)	/* 0 will be on right if at all */
	  && e->Nright->Niconst == 0) {	/* (because 0+e already commuted) */
	    /* Won, e+0 or e-0 !!  But beware of funny array type conversion
	    ** sometimes applied to plus/minus pointer arithmetic; result type
	    ** may not be same as operand type.  Keep result type.
	    */
	    e->Nleft->Ntype = e->Ntype;	/* Propagate result type */
	    return e->Nleft;
	}
    }
#endif


    /* See if we can do anything associative.
    ** Move down the left-hand side of expression as long as the operator
    ** is identical to current one, and check for constant on right-hand side.
    ** If one is found, merge it in to existing constant and flush that
    ** operator instance.
    */
    if (!assocf) return e;		/* If op not assoc, that's all */
    elast = e;
    eleft = e->Nleft;
    for (; eleft->Nop == e->Nop; elast = eleft, eleft = eleft->Nleft)
	if (eisconst(eleft->Nright)) {
	    assocf = 0;			/* Zap back */
	    break;
	}
    if (assocf) return e;		/* No further ops */

    /* Win, eleft->Nright and e->Nright can be merged!
    ** do the op on them, replace e->Nright with the new result, and
    ** replace eleft's op with just eleft.  eleft's parent is elast.
    */
    er = e->Nright;
    elr = eleft->Nright;
    switch (e->Ntype->Tspec) {
#ifdef __COMPILER_KCC__
    case TS_UINT:
    case TS_ULONG:
#else
    case TS_UINT:
    case TS_ULONG:
	switch (e->Nop) {
	case Q_PLUS:	er->Niconst += (unsigned INT) elr->Niconst;	break;
	case Q_MPLY:	er->Niconst *= (unsigned INT) elr->Niconst;	break;
	case Q_ANDT:	er->Niconst &= (unsigned INT) elr->Niconst;	break;
	case Q_OR:	er->Niconst |= (unsigned INT) elr->Niconst;	break;
	case Q_XORT:	er->Niconst ^= (unsigned INT) elr->Niconst;	break;
	default:	return e;
	}
	break;
#endif
    case TS_INT:
    case TS_LONG:
	switch (e->Nop) {
#ifdef __COMPILER_KCC__
	case Q_PLUS:	er->Niconst = (INT)((unsigned INT)er->Niconst + (unsigned INT)elr->Niconst);	break;
	case Q_MPLY:	er->Niconst = (INT)((unsigned INT)er->Niconst * (unsigned INT)elr->Niconst);	break;
#else
	case Q_PLUS:	er->Niconst += (INT)elr->Niconst; break;
	case Q_MPLY:	er->Niconst *= (INT)elr->Niconst; break;
#endif
	case Q_ANDT:	er->Niconst &= (INT) elr->Niconst;	break;
	case Q_OR:	er->Niconst |= (INT) elr->Niconst;	break;
	case Q_XORT:	er->Niconst ^= (INT) elr->Niconst;	break;
	default:	return e;
	}
	break;
    case TS_FLOAT:
    case TS_DOUBLE:
    case TS_LNGDBL:
	/* Floating-point addition/multiplication is not associative at
	** target precision.  Never combine constants across a variable:
	** (x+a)+b must not become x+(a+b).  Keep the source evaluation
	** order, even when all intermediate constants are representable.
	*/
	return e;

    default:
	return e;		/* Can't do operation?? Barf and return. */
    }
    /* Now take out the eleft op */
    elast->Nleft = eleft->Nleft;
    return e;
}

/* EVALASOP - Handle assignment ops where right-hand operand is a constant.
**	The operator will be one of = *= /= %= += -= <<= >>= &= |= ^=.
**	Assignment ops always have side effects and so cannot be eliminated
**	completely -- normally.  But when the right-hand operand is a
**	constant (notably 0 or 1), some improvement is sometimes possible.
**
**	The special cases and cautions here are similar to those for
**	EVALB1OP above.  If the left-hand operand has type "volatile"
**	then improvement is never attempted because it might not result
**	in the behavior the user wanted.
**
** Special cases:
**		e = any valid type (pointer, float, integral)
**		fi = float or integral
**		i = integral type (signed or unsigned)
**		ui = unsigned integral
**		si = signed integral
Zero		One		~Zero (-1)	     Power-of-2
fi*=0 => fi=0	fi*=1	=> fi	fi*=(-1) => fi= -fi  ui*=log2(n) => ui<<=n
fi/=0	fi Warn	fi/=1	=> fi	fi/=(-1) => fi= -fi  ui/=log2(n) => ui>>=n
i%=0   i=0 Warn	i%=1	=> i=0	si%=(-1) => si=0     ui%=log2(n) => ui&=(n-1)
e+=0  => e	e+=1 => ++e	e+=-1 => --e
e-=0  => e	e-=1 => --e	e-=-1 => ++e
i<<=0 => i
i>>=0 => i
i&=0  => i=0			i&=-1	=> i
i|=0  => i			i|=-1	=> i= -1
i^=0  => i			i^=-1	=> i= ~i

*/

static NODE *
evalasop(NODE *e)
{

#if NEW > 2
    if (tisvolatile(e->Nleft->Ntype))	/* If volatile dest expr, */
	return e;			/* leave whole thing alone, sigh. */
    if (tisbool(e->Ntype))
        return e;                       /* Assignment conversion is semantic. */

    if (tisinteg(e->Ntype)) {		/* Check integral types */
	INT icon;			/* Get value of the constant */
	if (e->Nright->Nop != N_ICONST)
	    return e;			/* May be an error */
	icon = e->Nright->Niconst;
	if (icon >= -1 && icon <= 1)	/* Test for winning constant vals */
	switch (e->Nop) {
	case Q_ASMPLY:			/* Check integral *= */
		if (icon == 0)
		    e->Nop = Q_ASGN;	/* i*=0 => i=0 */
		else if (icon == 1)
		    return e->Nleft;	/* i*=1 => i */
		/* i*=(-1) must still STORE the result in its lvalue.
		** N_NEG is only an rvalue operation, not an assignment.
		** Keep the compound operator so a side-effecting lvalue is
		** evaluated exactly once and its result is written back.
		*/
		break;

	case Q_ASDIV:			/* Check integral /= */
		if (icon == 0) {
		    advise("Division by zero ignored"); /* i/=0 => i */
		    return e->Nleft;
		} else if (icon == 1)
		    return e->Nleft;	/* i/=1 => i */
		/* si/=(-1) also updates its lvalue, unlike N_NEG. */
		break;			/*	(cannot do ui/(-1)) */

	case Q_ASMOD:			/* Check integral %= */
		if (!icon || icon == 1 || tissigned(e->Ntype)) {
		    if (icon == 0)		/* i%=0 => i=0 */
			advise("Division by zero");
		    e->Nright->Niconst = 0;	/* i%=1    => i=0   */
		    e->Nop = Q_ASGN;		/* si%=(-1) => si=0 */
		}				/* Note ui%(-1) is variable! */
		break;

	case Q_ASPLUS:			/* Check integral += */
		if (icon == 0)
		    return e->Nleft;	/* e+=0 => e */
		return evalincdec(e,
			(icon < 0)
			    ? N_PREDEC		/* e+=(-1) => --e */
			    : N_PREINC);	/* e-=1    => ++e */

	case Q_ASMINUS:			/* Check integral -= */
		if (icon == 0)
		    return e->Nleft;	/* e-=0 => e */
		return evalincdec(e,
			(icon < 0)
			    ? N_PREINC		/* e-=(-1) => ++e */
			    : N_PREDEC);	/* e-=1    => --e */

	case Q_ASLSH:			/* Check integral <<= and >>= */
	case Q_ASRSH:
		if (icon == 0)
		    return e->Nleft;	/* i<<=0 => i */
		break;
	case Q_ASAND:			/* Check integral &= */
		if (icon == 0)
		    e->Nop = Q_ASGN;	/* i&=0 => i=0 */
		else if (icon < 0)
		    return e->Nleft;	/* i&=(-1) => i */
		break;
	case Q_ASOR:			/* Check integral |= */
		if (icon == 0)
		    return e->Nleft;	/* i|=0 => i */
		if (icon < 0)
		    e->Nop = Q_ASGN;	/* i|=(-1) => i=(-1) */
		break;
	case Q_ASXOR:
		if (icon == 0)		/* Check integral ^= */
		    return e->Nleft;	/* i^=0 => i */
		/* A bare Q_COMPL would silently discard the assignment. */
		break;

	} else if ((icon&(icon-1))==0
		 && tisunsign(e->Ntype)) {
	    /* Last hope - if constant is right-hand and a power of 2,
	    ** (yes, that expression works as a test!) then
	    ** good optimizations are possible for unsigned *,/,%.
	    ** Don't do it for * because multiply-to-memory is easy,
	    ** and we have no shift-to-memory instruction.
	    ** But for division it's probably worthwhile.
	    */
#if 0 /* See above comment */
	    if (e->Nop == Q_ASMPLY) {	/* ui*=log2(n) becomes ui<<=n */
		e->Nop = Q_ASLSH;
		e->Nright->Niconst = binexp(icon);
		e->Nright->Ntype = inttype;	/* Be safe */
		return e;
	    }
#endif
	    if (e->Nop == Q_ASDIV) {	/* ui/=log2(n) => ui>>=n */
		e->Nop = Q_ASRSH;
		e->Nright->Niconst = binexp(icon);
		e->Nright->Ntype = inttype;
		return e;
	    }
	    if (e->Nop == Q_ASMOD) {	/* ui%=log2(n) => ui&=(n-1) */
		e->Nop = Q_ASAND;
		e->Nright->Niconst = icon-1;
		/* preserve prior type of constant */
		return e;
	    }
	}
    } else if (tisfloat(e->Ntype)) {	/* Check floating types */
	if (e->Ntype->Tspec != TS_LNGDBL) {	/* Someday may be different */
	    int fcon;
	    if (e->Nright->Nop != N_FCONST)
		return e;			/* Just in case */
	    fcon = fp_unit_v62c(e->Nright);
	    if (fcon != 2) switch (e->Nop) {
	    case Q_ASMPLY:
		if (fcon == 0) {
		    e->Nop = Q_ASGN;		/* f*=0 => f=0 */
		    break;
		}
		/* Drop thru to check for f/0, f/1 and f/(-1) */
	    /* FALLTHROUGH */
	    case Q_ASDIV:
		if (fcon == 0) {		/* f/=0 => f */
		    advise("Division by zero ignored");
		    return e->Nleft;
		} else if (fcon > 0)
		    return e->Nleft;		/* f*=1 or f/=1 => f */
		/* Negating an rvalue cannot replace the mandatory lvalue
		** store. Keep the original compound float assignment.
		*/
		break;
	    case Q_ASPLUS:
		if (fcon == 0)
		    return e->Nleft;		/* f+=0 => f */
		return evalincdec(e,
			(fcon > 0)
			    ? N_PREINC		/* f+=1    => ++f */
			    : N_PREDEC);	/* f+=(-1) => --f */
	    case Q_ASMINUS:
		if (fcon == 0)
		    return e->Nleft;		/* f-=0 => f */
		return evalincdec(e,
			(fcon > 0)
			    ? N_PREDEC		/* f-=1    => --f */
			    : N_PREINC);	/* f-=(-1) => ++f */
	    }
	}
    } else {	/* Not integral or float, must be pointer. */
	INT icon;
	if (e->Nright->Nop == N_ICONST	/* Ensure integer const op */
	  && (icon = e->Nright->Niconst) >= -1
	  && icon <= 1
	  && (e->Nop == Q_ASPLUS || e->Nop == Q_ASMINUS)) {
	    if (icon == 0) {		/* ptr += 0  => ptr  */
		/* Beware of funny array type conversion
		** sometimes applied to plus/minus pointer arithmetic;
		** result type may not be same as operand type.
		** Keep result type!!
		*/
		e->Nleft->Ntype = e->Ntype;	/* Propagate result type */
		return e->Nleft;
	    }
	    return evalincdec(e,
	    	(e->Nop==Q_ASPLUS)
		? (icon > 0 ? N_PREINC : N_PREDEC)	/* p+=1 => ++p */
		: (icon > 0 ? N_PREDEC : N_PREINC));	/* p-=1 => --p */
	}
    }

#endif
    return e;
}

/* EVALINCDEC - Optimize assign op to inc/dec.  Auxiliary for EVALASOP above.
**	Used when about to change an assignment operator (type TKTY_ASOP)
** into an increment/decrement operator, to check for and flush any
** internal casts inserted by the parser.  Although the code generator
** for assignment knows how to deal with these internal casts, the inc/dec
** part doesn't.  The reason for removing them here instead of in CCGEN2's
** gincdec() is just so that if there is a problem, we can still recover
** by not doing the optimization.
** See the info in INTERN.DOC for more details about TKTY_ASOP nodes.
*/
static NODE *
evalincdec(NODE *e, int op)  /* Expr node optimized and Desired inc/dec op */
{
    if (e->Nleft->Nop == N_CAST) {
	/* Internal cast, must remove it.  Do check to make sure it's
	** really a valid cast (paranoia dept).  Type of operand being
	** cast must be exactly the same as the asop result type.
	*/
	if (e->Ntype != e->Nleft->Nleft->Ntype) {
	    int_warn("evalincdec: bad cast");
	    return e;			/* Don't do it */
	}
	e->Nleft = e->Nleft->Nleft;	/* Snip out the cast */
    }
    e->Nop = op;
    return e;
}

/*
** Copy flags and such across from old top node
** Used when op has been folded out but we still want to keep its info
** Nflag is the per-node flag field; copying it preserves volatile,
** lvalue, and related expression state across the fold.
*/

static NODE *
copyflag (NODE *new, NODE *old)
{
    int wide = new->Nflag & NF_WIDE;

    new->Ntype = old->Ntype;
    new->Nflag = old->Nflag | wide;
    if (new->Nop == N_ICONST && tisnarrowpair(new->Ntype)) {
        INT hi, lo;
        dimode_iconst_words(new, &hi, &lo);
        dimode_iconst_put(new, targetint(tbitsize(new->Ntype) - 35,
                                        tisunsign(new->Ntype), hi), lo);
    }
    return new;
}

/* SETLOG - Sets and returns a logical operator result.
**	Node given as arg must be that of the operator (not an operand).
*/
static NODE *
setlog(NODE *e, int res) /* Operator node and Result (either 0 or 1) */
{
    if (e->Ntype != inttype) {
	int_error("setlog: bad type");
	e->Ntype = inttype;
    }
    e->Nop = N_ICONST;
    e->Niconst = res;
    return e;
}

/* EVALCAST - called to evaluate a constant cast expression
**	Arg is a N_CAST node; operand is one of N_ICONST, N_PCONST, N_FCONST.
** To minimize the number of conversion combinations, values are always stored
** in the constant node using the largest possible type.
** For integers this is "long":
**	If the type is unsigned, unused bits in Niconst will be 0.
**	If signed, then sign extension has been done in Niconst.
** Floating constants use canonical target words, rounded to their type.
**
*/

/* Recover the low physical word of a normalized 71-bit integer constant.
** Share the reconstruction between integer and pointer conversions.
*/
static INT
dimode_narrow_word_v61g(NODE *n)
{
    INT hi, lo;

    dimode_iconst_words(n, &hi, &lo);
    return (INT)(((unsigned INT)(hi & 1) << 35) | (unsigned INT)lo);
}

static NODE *
evalcast(NODE *e)
{
    NODE *cn = e->Nleft;	/* Get pointer to constant node */
    TYPE *tfrom = cn->Ntype;	/* Converting from this typespec */
    TYPE *tto = e->Ntype;	/* to this one */

    /* Label nodes hold symbol references, not encoded pointer integers. */
    if (cn->Nop == N_ACONST && e->Ncast != CAST_NONE
      && e->Ncast != CAST_BOOL && e->Ncast != CAST_VOID)
        return e;
    if (cn->Nop == N_ACONST && e->Ncast == CAST_BOOL) {
        e->Nop = N_ICONST;
        e->Niconst = 1;
        return e;
    }
    switch ((int) e->Ncast) {
	case CAST_ILL:		/* Illegal cast from error? */
	    return e;		/* Should already have complained */

	case CAST_NONE:		/* no actual conversion needed */
	    break;		/* Just copy flags and set new type */

	case CAST_VOID:		/* Any type to void type (discard constant) */
	    cn->Nop = N_VCONST;	/* Change node op to special value */
	    break;

	case CAST_BOOL:
	    if (cn->Nop == N_FCONST)
		cn->Niconst = (cn->Nfpwords[0] != 0 || cn->Nfpwords[1] != 0);
	    else if ((cn->Nflag & NF_WIDE) && tisdimode(tfrom))
		cn->Niconst = (cn->Niconst != 0 || cn->n_var1.n_int != 0);
	    else
		cn->Niconst = (cn->Niconst != 0);
	    cn->Nflag &= ~NF_WIDE;
	    cn->Nop = N_ICONST;
	    break;

	case CAST_IT_IT:	/* Integer type to integer type */
	    if (tisdimode(tto) && !tisdimode(tfrom))
		{
#ifdef __COMPILER_KCC__
                INT v = tolong(tfrom, cn->Niconst);
                /* Extension follows the source signedness, not the
                ** destination. Bit 35 belongs to the high word. */
                INT hi = !tisunsign(tfrom) && v < 0 ? -1 :
                    (INT)((unsigned INT)v >> 35);
                dimode_iconst_put(cn, hi, v);
#else
		DIMODE_HACC acc;
		INT v = tolong(tfrom, cn->Niconst);

		dimode_hfrom_int(&acc, v, !tisunsign(tfrom));
		dimode_hput(cn, &acc);
#endif
		}
	    else if (tisdimode(tfrom) && !tisdimode(tto))
		{
		cn->Niconst = tolong(tto, dimode_narrow_word_v61g(cn));
		cn->Nflag &= ~NF_WIDE;
		}
	    else if (tisdimode(tto))
		; /* Already a normalized arithmetic pair. */
	    else
		cn->Niconst = tolong(tto, cn->Niconst);
	    break;
        case CAST_FP_IT:
            {
                struct fp_parts_v62c p;
                unsigned INT v;
                if (tisdimode(tto)) return e;
                fp_unpack_v62c(cn->Nfpwords,&p);
                if (p.exp>164) return e; /* outside one-word range */
                v=p.exp<=128?0:(unsigned INT)(p.frac>>(190-p.exp));
                cn->Niconst=tolong(tto,(INT)(p.neg?-v:v));
                cn->Nop=N_ICONST;
            }
            break;
        case CAST_PT_IT:       /* Pointer type to integer type */
            if (tisdimode(tto)) {
                /* Match runtime conversion of the raw unsigned word. */
                if (cn->Nop != N_PCONST)
                    return e;
                dimode_iconst_put(cn,
                    ((unsigned INT)cn->Niconst >> 35) & 1, cn->Niconst);
                cn->Nop = N_ICONST;
                break;
            }
            /* FALLTHROUGH */
	case CAST_EN_IT:	/* Enumeration type to integer type */
	    cn->Niconst = tolong(tto, (INT) cn->Niconst);
	    cn->Nop = N_ICONST;
	    break;

        case CAST_FP_FP:
            if ((tfrom->Tspec==TS_FLOAT)!=(tto->Tspec==TS_FLOAT))
                fp_cast_v62c(cn->Nfpwords,tto->Tspec==TS_FLOAT);
            break;

        case CAST_IT_FP:
            {
                INT v;
                unsigned long long mag;
                int neg;
                if (tisdimode(tfrom)) return e;
                v=tolong(tfrom,cn->Niconst);
                neg=tissigned(tfrom)&&v<0;
                mag=neg?-(unsigned long long)v:(unsigned long long)(unsigned INT)v;
                fp_from_int_v62c(cn->Nfpwords,mag,neg,tto->Tspec==TS_FLOAT);
                cn->Nop=N_FCONST;
            }
            break;

	case CAST_EN_EN:	/* Enumeration type to enumeration type */
	case CAST_IT_EN:	/* Integer type to enumeration type */
	    break;

	/* The only pointer-pointer conversions we can guarantee are
	** those from byte ptrs to word ptrs.  Going the other way
	** depends on the type and the KCC runtime section and will
	** produce different results, so we have to do it at run time.
	*/
	case CAST_PT_PT:	/* Pointer type to pointer type */
            /* Top-level qualification alone never changes a raw pointer. */
            if (cn->Nop == N_PCONST && tfrom->Tsubt == tto->Tsubt
              && ((tfrom->Tflag ^ tto->Tflag) & ~TF_QUALS) == 0)
                break;
	    if (tisbytepointer(tfrom) && !tisbytepointer(tto)) {
#ifdef __COMPILER_KCC__
		    cn->Niconst = (INT)(INT *)(char *)(cn->Niconst);
		    break;
#else
		    /* Native KCC pointer casts encode the target PDP-10 address.
		    ** A hosted compiler's pointer representation is unrelated, so
		    ** leave this conversion for generated target code. */
		    return e;
#endif
	    }
	    return e;

	case CAST_IT_PT:	/* Integer type to pointer type */
            if (tisdimode(tfrom)) {
                cn->Niconst = dimode_narrow_word_v61g(cn);
                cn->Nflag &= ~NF_WIDE;
            }
	    cn->Nop = N_PCONST;
	    break;

	default:
	    int_warn("evalcast: bad cast: %d", (int) e->Ncast);
	    return e;
    }
    return copyflag(cn, e);
}

/* TOLONG - Convert a long integer value to some intermediate type and
**	then back to a long value.
**	Note special handling for chars, which KCC allows to
**	have varied byte sizes.
*/
static INT
targetint(int bits, int uns, INT val)
{
    unsigned INT mask, u;

    /* Do not cast through the host C integer types here.  KCC targets
    ** 18-bit short and 36-bit int/long even when the compiler itself is
    ** built on a machine with 16-bit short and 32-bit int.  TGSIZ_CHAR is
    ** a conservative storage-width estimate when KCC is self-hosted.
    */
    if (bits >= (int)(sizeof(unsigned INT) * TGSIZ_CHAR))
	mask = ~(unsigned INT)0;
    else
	mask = ((unsigned INT)1 << bits) - 1;
    u = (unsigned INT)val & mask;
    if (!uns && bits > 0 && (u & ((unsigned INT)1 << (bits - 1))))
	u |= ~mask;
    return (INT)u;
}

static INT
tolong(TYPE *t, INT val)
{
    switch(t->Tspec) {
	case TS_SHORT:	return targetint(TGSIZ_SHORT, 0, val);
	case TS_INT:	return targetint(tbitsize(t), 0, val);
	case TS_LONG:	return targetint(TGSIZ_LONG, 0, val);
	case TS_USHORT:	return targetint(TGSIZ_SHORT, 1, val);
	case TS_UINT:	return targetint(tbitsize(t), 1, val);
	case TS_ULONG:	return targetint(TGSIZ_LONG, 1, val);
	case TS_LONGLONG:	return (INT) val;
	case TS_ULONGLONG:	return (unsigned INT) val;

	case TS_BITF:
	case TS_CHAR:
	    return targetint(tbitsize(t), 0, val);
	case TS_UBITF:
	case TS_UCHAR:
	    return targetint(tbitsize(t), 1, val);

	default:
	    int_error("tolong: bad type");
	    return 0;
    }
}

#if 0
static NODE *
setnode(NODE *new, NODE *old,int nop)
{
    new->Ntype = old->Ntype;
    new->Nflag = old->Nflag;
    new->Nop = nop;
    return new;
}
#endif

/* ---------------------------------------- */
/*      commute tree to canonical form      */
/* ---------------------------------------- */

#define HBAR	64			/* basic unit of complexity */

#define IDMASK	    (HBAR-1)		/* mask for quantum fluctuations */
#define	IDWEIGHT(s) (hash(s->Sname)&IDMASK) /* to permute for common subs */

#define	BWEIGHT	(4*HBAR)		/* weight for binary operator */
#define	IWEIGHT	0			/* weight for integer */
#define	SWEIGHT	(2*HBAR)		/* weight for string const */
#define	MWEIGHT	HBAR			/* weight for struct member */
#define CWEIGHT	(2*HBAR)		/* weight for coercion, unary */
#define	FWEIGHT	(32*HBAR)		/* weight for fun call - v expensive */
#define	QWEIGHT	(2*HBAR)		/* weight for ternary */

static INT
ecanon(NODE *n)
{
    NODE *t;
    INT x, y;

    /*
    ** Return a weight for the tree, and commute subtrees.
    ** This function has two purposes:
    **   - To rearrange commutative expressions so that the more
    **     expensive operation is performed first, so that fewer
    **     registers need be allocated at once and so that moves
    **     from memory are more likely to be folded into the ops.
    **   - To permute equivalent expressions to the same canonical
    **     form, so that common subexpression elimination may be
    **     more likely to find them.
    */

    if (n) switch (n->Nop) {
    case N_ICONST:
	return IWEIGHT;
    case Q_IDENT:
	return IDWEIGHT(n->Nid)
		/* Hack so new array/funct conversion code
		** comes out looking the same as before --KLH
		*/
		+ (
		((n->Ntype != n->Nid->Stype) || n->Ntype->Tspec == TS_FUNCT)
			? CWEIGHT : 0);

    case N_SCONST:
	return SWEIGHT;
    case Q_DOT:
    case Q_MEMBER:
	return ecanon(n->Nleft) + MWEIGHT;
    case N_EXPRLIST:
	if (n->Nleft == NULL) return ecanon(n->Nright);
	return ecanon(n->Nleft) + ecanon(n->Nright);
    case N_CAST:
	return ecanon(n->Nleft) + CWEIGHT;
    case N_FNCALL:
	return (n->Nright == NULL) ? FWEIGHT : ecanon(n->Nright)+FWEIGHT;
    default:
	switch (TOKTYPE_V67C(n->Nop)) {
	case TKTY_BINOP:
	    x = ecanon(n->Nleft);
	    y = ecanon(n->Nright);
	    if (y > x && (n->Nop == Q_PLUS || n->Nop == Q_MPLY)) {
		t = n->Nleft;
		n->Nleft = n->Nright;
		n->Nright = t;
	    }
            return x + y + BWEIGHT;
	case TKTY_ASOP:
	case TKTY_BOOLOP:
	    return ecanon(n->Nleft) + ecanon(n->Nright) + BWEIGHT;
	case TKTY_UNOP:
	case TKTY_BOOLUN:
            return ecanon(n->Nleft)+CWEIGHT;
	case TKTY_TERNARY:
	    x = ecanon(n->Nright->Nleft);
	    y = ecanon(n->Nright->Nright);
	    if (y > x) x = y;
            return ecanon(n->Nleft) + x + QWEIGHT;
	default:
	    break;
	}
    }
    return 0;
}

#if 0	/* Comments about discarded values */
/*

	There are three ways used internally within KCC to indicate
to the code generator that an expression's value is to be discarded:

(1) Explicit top-level cast operation, specified by user.
	Expressions starting with a N_CAST of CAST_VOID.
(2) Flag set in top-level node by evaldiscard().
	If the NF_DISCARD flag is set, the result of that expression
	is to be thrown away.
(3) Implied by statement context, as per [H&S2 7.13]:
	An expression statement.
	The first operand of a comma expression.
	The initialization and incrementation expressions in a "for" statement.

In practice more than one method is used; for example the parser
checks the statement context cases and ensures that NF_DISCARD is set
for those expressions.  The code generator does a similar
context-dependent setting as a backup.

*/
#endif

/* EVALDISCARD - Used by CCSTMT parsing.
**	Sets flag for given expression to indicate value can be discarded,
** and propagates this flag downwards as far as possible,
** and attempts to reduce expression as much as possible, so as to
** avoid generating any code.
**
** Note: this function returns NULL if the expression was completely flushed.
**
**	A warning is printed only if two conditions hold:
** (1) the expression's type was not "void".  (If it was, then the programmer
**	has coded properly, perhaps with an explicit (void) cast.)
** (2) the top-level operator node is changed, OR the discard count has
**	been bumped.  If not then this top-level operator or its operands
**	had a side effect and thus was preserved.
**
** The sequential (,), conditional (?:), and binary logical (&&,||) operators
** are a little tricky; it is possible for these to have some of their
** sub-expressions discarded without affecting the top-level node.
** This is why the "discnt" variable exists, for an unambiguous indication
** that something was discarded.
**
** Yet another fuzzy situation exists for the cast operator, which can
** exist either due to an explicit user cast or an implicit type coercion.
** We have three choices when discarding a cast operator:
**	(1) always complain
**	(2) never complain
**	(3) complain if discarding an explicit cast; don't if discarding an
**		implicit cast.
** We implement (3) by using the NF_USERCAST flag to distinguish explicit
** from implicit casts, and only bumping the discard count for explicit
** casts.  Both are thrown away, however, which means that even an implicit
** cast will generate a warning if was the top-level node given to
** evaldiscard().  This should never happen, though, as there is no context
** in C for which a top-level implicit coercion is necessary.
*/

static int discnt;	/* Count of internal discards (see above comment) */

NODE *
evaldiscard(NODE *n)
{
    NODE *dn;

    if (!n) return n;			/* Check for NULL */
    if (n->Ntype == voidtype)		/* If type is explicitly void, */
	return edisc(n);		/* never give warning message. */

    /* Must check for discards... */
    discnt = 0;			/* Reset internal flush count */
    dn = edisc(n);		/* Run it through, see what we get */
    if (dn != n || discnt)	/* If anything munged, then barf. */
	note("Discarding %s without side effects",
		    dn	? "operator"	/* If still stuff, assume just oper */
			: "expression");	/* else flushed whole expr */
    
    return dn;			/* Note this may or may not be NULL. */
}


/* ESEQDISC - Auxiliary for evalb1op and evalasop, to take care of
**	flushing the non-constant parts of an expression.
** The left and right args should be put into a "(l, r)" sequential
** expression, if the left arg has a side-effect that prevents it
** from being completely flushed.
**	edisc() is called directly to avoid provoking warning messages.
*/
static NODE *
eseqdisc(NODE *l, NODE *r)
{
    if ((l = edisc(l)) == NULL)	/* If can completely flush left arg, */
	return r;		/* just return right arg. */
    return ndef(N_EXPRLIST, r->Ntype, 0, l, r);
}

/* EDISC - Evaluate node, discarding anything that doesn't have
**	side effects.  This is very similar to sideffp() in CCEVAL!
**
** Note that exprs which can be lvalues must be checked for the "volatile"
** type qualifier, which counts as a side-effect.  See comments in sideffp().
*/
static NODE *
edisc(NODE *n)
{
    NODE *ln, *rn;
    int savcnt;

    if (n == NULL) return n;
    n->Nflag |= NF_DISCARD;		/* Set flag for this node */

    switch(TOKTYPE_V67C(n->Nop)) {
	case TKTY_RWOP:		/* Reserved-word Op, similar to primary */
	    switch (n->Nop) {
		case Q_ASM:		/* asm() has side effects! */
		    return n;
	    }
	    return n;			/* Assume new ops have side effs too */

	case TKTY_PRIMARY:	/* Primary expression */
	    switch (n->Nop) {
		case N_FNCALL:			/* Funct call has side effs! */
		    return n;
		case Q_DOT:			/* May be lvalue, find out */
		    if (!(n->Nflag & NF_LVALUE))
			return edisc(n->Nleft);
		/* FALLTHROUGH */
		case Q_MEMBER:			/* Always an lvalue */
		    if (tisanyvolat(n->Ntype))
			return n;		/* Volatile, leave alone! */
		    ++discnt;
		    return edisc(n->Nleft);
		case Q_IDENT:
		    if (tisanyvolat(n->Ntype))
			return n;		/* Volatile, leave alone! */
		    break;
	    }
	    ++discnt;
	    return NULL;	/* All other primary exprs have no side-eff */

	case TKTY_UNOP:		/* Unary operator - check single operand */
	    switch (n->Nop) {
		case N_POSTINC: case N_PREINC:
		case N_POSTDEC: case N_PREDEC:
		    return n;		/* These four have side effects! */
		case N_CAST:		/* Cast is a bit special */
		    if ((n->Nflag & NF_USERCAST)==0)	/* If implicit cast, */
			return edisc(n->Nleft);		/* flush quietly, */
							/* without ++discnt! */
		    if (n->Ntype == voidtype) {	/* If explicit cast to void, */
			savcnt = discnt;	/* flush the rest quietly! */
			n = edisc(n->Nleft);
			discnt = savcnt;
			return n;
		    }
		    /* else drop thru to flush non-quietly! */
		    break;

		case N_PTR:			/* Always lvalue, so check */
		    /* A GNU void dereference has no object value to load,
		    ** even when qualified volatile. Keep pointer side effects. */
		    if (n->Ntype->Tspec == TS_VOID)
			return edisc(n->Nleft);
		    if (tisvolatile(n->Ntype))	/* Check, note type will  */
			return n;		/* never be struct/union */
		    break;		/* so needn't use tisanyvolat */

		case N_ADDR:		/* Special checks to bypass qualifs */
		    switch (n->Nleft->Nop) {
			case Q_IDENT: ++discnt;	/* OK to just flush this */
				return NULL;
			case Q_DOT:
			case Q_MEMBER:
			case N_PTR:
			    ++discnt;
			    return edisc(n->Nleft->Nleft);
		    }
		    break;
	    }
	    /* Drop through to flush unary operator */

	/* FALLTHROUGH */
	case TKTY_BOOLUN:	/* Unary boolean operator (only '!') */
	    ++discnt;		/* Say something flushed */
	    return edisc(n->Nleft);

	case TKTY_BOOLOP:	/* Binary boolean or logical operator */
	    if (n->Nop == Q_LAND || n->Nop == Q_LOR) {
		/* Binary logical op, right-hand operand may or may not be
		** evaluated.  If it has no side effect we can flush it
		** and check the left-hand operand, but if it does then
		** we have to leave the left-hand operand alone.
		*/
		if ((n->Nright = edisc(n->Nright)) != NULL)/* Check 2nd val */
		    return n;			/* Can't flush it */
		++discnt;			/* Aha, note flushed and */
		return edisc(n->Nleft);		/* can now check 1st val */
	    }
	    /* Not a logical boolean operator, drop thru to treat
	    ** like binary operator
	    */
	/* FALLTHROUGH */
	case TKTY_BINOP:	/* Binary operator - check both operands */
	    ++discnt;			/* Will always flush something. */
	    ln = edisc(n->Nleft);
	    rn = edisc(n->Nright);
	    if (!rn) return ln;
	    if (!ln) return rn;
	    /* Still have both operands, set up to execute in sequence
	    ** by converting into a comma expression (ln,rn).
	    ** Do left first, then right, just for consistency.
	    ** Note flags already have NF_DISCARD set in them.
	    */
	    return ndef(N_EXPRLIST, rn->Ntype, rn->Nflag,
			ndef(N_EXPRLIST, ln->Ntype, ln->Nflag,
				(NODE *)NULL, ln),
			rn);

	case TKTY_ASOP:		/* Binary assignment operator */
	    break;		/* Always a side-effect operation */

	case TKTY_TERNARY:	/* Ternary operator (only '?') - check 3 ops */
	    /* First check each of the 2 possible values.
	    ** Note either may be replaced by NULL or have their types
	    ** changed so they no longer match the overall result type!
	    ** The gternary() code in CCGEN2 needs to be aware of this.
	    */
	    savcnt = discnt;			/* Remember count */
	    ln = edisc(n->Nright->Nleft);
	    rn = edisc(n->Nright->Nright);
	    if (!ln && !rn) {			/* If both values went away */
		++discnt;
		return edisc(n->Nleft);		/* Then hack condition only! */
	    }
	    /* In an attempt to avoid complaining about cases such
	    ** as (cond ? foo() : 0) which occur in macros, we check to
	    ** see whether a discard was due to the complete flushage of
	    ** a single primary value.  In this case one pointer will have been
	    ** changed to NULL (make sure it wasn't already NULL!) and the
	    ** count of discards will be only 1 greater.  If so, undo the
	    ** count so we don't complain if that was the only problem.
	    */
	    if ((!ln && n->Nright->Nleft)	/* Left changed, now NULL? */
	     || (!rn && n->Nright->Nright))	/* or right? */
		if (discnt == savcnt+1)		/* Yes, flushed just one?*/
		    --discnt;			/* If so, ignore that flush */

	    n->Nright->Nleft  = ln;
	    n->Nright->Nright = rn;
	    break;		/* Still have side effects */

	case TKTY_SEQ:		/* Sequential evaluation operator (only ',') */
	    if ((n->Nright = edisc(n->Nright)) == NULL) { /* If zap top, */
		++discnt;
		return edisc(n->Nleft);			/* flush it. */
	    }

	    /* Keep but check the rest.  Actually it shouldn't be necessary
	    ** to check the rest, as the parser does this when it builds
	    ** the sequential expression.  But it doesn't hurt to do it again
	    ** (someday something else might build those expressions too).
	    */
	    n->Ntype = n->Nright->Ntype;	/* Update overall type */
	    n->Nleft = edisc(n->Nleft);		/* Do rest. */
	    break;

	default:
	    int_warn("edisc: non-expr %N", n);
	    break;
    }
    return n;
}

/* SIDEFFP - Returns TRUE if expression has side effects.
**	Has to trace entire expression tree, so needs to know about
** structure of parse trees.
**
**	Any read reference to a "volatile"-qualified object is also considered
** a side effect!  Read refs can only happen with lvalues, and lvalues are
** only produced by:
**	Q_IDENT (identifier)
**	N_PTR (*)
**	Q_DOT (.)
**	Q_MEMBER (->)
** Note that N_ADDR (&) is a special case because even though it takes an
** lvalue as its operand, the object is not actually referenced.  To avoid
** spuriously flagging these cases, we have to handle N_ADDR by checking
** its operand for the lvalue objects and bypassing the first level.
*/
/* Small evaluator shared with the native KGEN phase. */
#include "ccevalshared.h"
#include "ccloopproof-v64h.h"

/* Canonical target floating images. The normalized magnitude always has
** 62 bits (single precision has its low 35 bits zero). The low storage
** word repeats the sign only for doubles. Never use host FP arithmetic.
*/
#define FPBIT(n) (1ULL << (n))
#define FPM35 ((unsigned INT)0377777777777ULL)
#define FPSIGN ((unsigned INT)0400000000000ULL)
#define FPM36 ((unsigned INT)0777777777777ULL)

void
fp_unpack_v62c(const INT *w, struct fp_parts_v62c *p)
{
    unsigned INT h=(unsigned INT)w[0]&FPM36, l=(unsigned INT)w[1]&FPM35;
    p->neg=(h&FPSIGN)!=0;
    if (p->neg) {
        l=(-l)&FPM35;
        h=(~h+(l==0))&FPM36;
    }
    p->exp=(int)(h>>27);
    p->frac=((unsigned long long)(h&0777777777UL)<<35)|l;
}

/* Round a normalized 62-bit fraction and the exact relation of the
** discarded tail to half an ULP: -2 exact, -1 nonzero below,
** 0 equal, +1 above. Mode 0 ties-even; 1 positive-direction ties
** (PDP-6 rounded single); 2 truncation (KI10 DFDV); 3 magnitude
** ties-away (hardware D format). Negative biased exponents flush
** to zero; exponent zero is valid. High overflow is a diagnostic.
*/
#include "ccfppack-v63k.h"

void
fp_pack_v62c(INT *w, unsigned long long f, int e, int neg,
             int single, int tail, int mode)
{
    if (fp_pack_core_v63k(w,f,e,neg,single,tail,mode) != 0)
        error("Floating constant exponent exceeds PDP-10 %s format",
              single?"F":"D");
}

void
fp_neg_v62c(INT *w, int single)
{
    unsigned INT h=(unsigned INT)w[0]&FPM36, l=(unsigned INT)w[1]&FPM35;
    if (!h && !l) return;
    l=(-l)&FPM35;
    h=(~h+(l==0))&FPM36;
    w[0]=(INT)h;
    w[1]=(INT)(l|(!single?(h&FPSIGN):0));
}

int
fp_cmp_v62c(const INT *a, const INT *b)
{
    unsigned INT h=(unsigned INT)a[0]&FPM36, k=(unsigned INT)b[0]&FPM36;
    unsigned INT l=(unsigned INT)a[1]&FPM35, m=(unsigned INT)b[1]&FPM35;
    if ((h^k)&FPSIGN) return (h&FPSIGN)?-1:1;
    if (h!=k) return h<k?-1:1;
    return l<m?-1:l>m?1:0;
}

void
fp_from_int_v62c(INT *w, unsigned long long f, int neg, int single)
{
    int e=190, tail=-2;
    if (!f) { w[0]=w[1]=0; return; }
    if (f>=FPBIT(62)) {
        int sticky=0;
        while (f>=FPBIT(63)) { sticky|=(f&1)!=0; f>>=1; ++e; }
        tail=(f&1)?(sticky?1:0):(sticky?-1:-2);
        f>>=1; ++e;
    }
    while (f<FPBIT(61)) { f<<=1; --e; }
    fp_pack_v62c(w,f,e,neg,single,tail,0);
}

void
fp_cast_v62c(INT *w, int single)
{
    struct fp_parts_v62c p;
    fp_unpack_v62c(w,&p);
    fp_pack_v62c(w,p.frac,p.exp,p.neg,single,-2,0);
}

/* Alignment with guard/round/sticky in a pair of base-2^32 limbs.
** Each limb operation fits in a 36-bit native word. This also avoids
** requiring a host 65- or 66-bit integer for addition.
*/
#ifdef __COMPILER_KCC__
static unsigned long long
fp_align_native_v67d(unsigned long long f, unsigned d)
{
    unsigned long long v = f << 3;
    if (d >= 65) return f != 0;
    return (v >> d) | ((v & (FPBIT(d)-1)) != 0);
}
#else
#define FPLOW32 ((unsigned INT)0xffffffffUL)
static void
fp_align_v62c(unsigned long long f, unsigned d,
              unsigned INT *h, unsigned INT *l)
{
    unsigned long long q;
    unsigned g;
    if (d>=65) { *h=0; *l=f!=0; return; }
    q=d>=62?0:f>>d;
    if (d<3) g=(unsigned)((f<<(3-d))&7);
    else {
        g=(unsigned)((f>>(d-3))&7);
        if (d>3 && (f&(FPBIT(d-3)-1))) g|=1;
    }
    *h=(unsigned INT)(q>>29);
    *l=((unsigned INT)q<<3)&FPLOW32;
    *l|=g;
}

#endif

/* Return the exact remainder relation represented by guard/round/sticky. */
static int
fp_tail_v62c(unsigned g)
{
    return !g?-2:g<4?-1:g==4?0:1;
}

void
fp_bin_v62c(INT *w, const INT *rhs, int op, int single, int mode)
{
    struct fp_parts_v62c a,b,t;
    unsigned long long f,r,hi,lo,p0,p1,x0,x1,y0,y1;
#ifdef __COMPILER_KCC__
    unsigned long long av,bv;
#else
    unsigned INT ah,al,bh,bl;
#endif
    int e,neg,tail,i;
    fp_unpack_v62c(w,&a); fp_unpack_v62c(rhs,&b);
    if (op==Q_MINUS) b.neg=!b.neg;
    if (op==Q_PLUS || op==Q_MINUS) {
        if (!a.frac) { fp_pack_v62c(w,b.frac,b.exp,b.neg,single,-2,mode); return; }
        if (!b.frac) return;
        if (a.exp<b.exp || (a.exp==b.exp && a.frac<b.frac)) {
            t=a; a=b; b=t;
        }
#ifdef __COMPILER_KCC__
        av=a.frac<<3;
        bv=fp_align_native_v67d(b.frac,(unsigned)(a.exp-b.exp));
        e=a.exp; neg=a.neg;
        if (a.neg==b.neg) {
            av+=bv;
            if (av>=FPBIT(65)) {
                av=(av>>1)|(av&1);
                ++e;
            }
        } else {
            av-=bv;
            if (!av) { w[0]=w[1]=0; return; }
            while (av<FPBIT(64)) { av<<=1; --e; }
        }
        f=av>>3;
        tail=fp_tail_v62c((unsigned)(av&7));
#else
        fp_align_v62c(a.frac,0,&ah,&al);
        fp_align_v62c(b.frac,(unsigned)(a.exp-b.exp),&bh,&bl);
        e=a.exp; neg=a.neg;
        if (a.neg==b.neg) {
            al+=bl; ah+=bh+(al>>32); al&=FPLOW32;
            if (ah>=((unsigned INT)1<<33)) {
                al=(al>>1)|(al&1)|((ah&1)<<31);
                ah>>=1; ++e;
            }
        } else {
            ah-=bh+(al<bl); al=(al-bl)&FPLOW32;
            if (!ah && !al) { w[0]=w[1]=0; return; }
            while (ah<((unsigned INT)1<<32)) {
                ah=(ah<<1)|(al>>31); al=(al<<1)&FPLOW32; --e;
            }
        }
        f=((unsigned long long)ah<<29)|(al>>3);
        tail=fp_tail_v62c((unsigned)(al&7));
#endif
    } else if (op==Q_MPLY) {
        if (!a.frac || !b.frac) { w[0]=w[1]=0; return; }
        x0=a.frac&0x7fffffffUL; x1=a.frac>>31;
        y0=b.frac&0x7fffffffUL; y1=b.frac>>31;
        p0=x0*y0; p1=x0*y1+x1*y0+(p0>>31);
        hi=x1*y1+(p1>>31);
        lo=((p1&0x7fffffffUL)<<31)|(p0&0x7fffffffUL);
        e=a.exp+b.exp-128; neg=a.neg!=b.neg;
        if (hi<FPBIT(61)) {
            hi=(hi<<1)|(lo>>61); lo=(lo<<1)&(FPBIT(62)-1); --e;
        }
        f=hi;
        tail=!lo?-2:lo<FPBIT(61)?-1:lo==FPBIT(61)?0:1;
    } else {
        if (!b.frac) { error("divide by zero"); return; }
        if (!a.frac) return;
        r=a.frac; f=0; e=a.exp-b.exp+129; neg=a.neg!=b.neg;
        if (r<b.frac) { r<<=1; --e; }
        for (i=0;i<62;++i) {
            f<<=1;
            if (r>=b.frac) { r-=b.frac; f|=1; }
            r<<=1;
        }
        tail=!r?-2:r<b.frac?-1:r==b.frac?0:1;
    }
    fp_pack_v62c(w,f,e,neg,single,tail,mode);
}
