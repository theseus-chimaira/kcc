/*	CCNODE.H - Declarations for Parse Tree Nodes
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.25, 8-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		Created from cc.h 13-Jan-86.
*/

/* Parse tree node structure
 *	Input is parsed into a linked-list tree of these nodes, which is
 *	then given to the code generation routines.
 * NOTE: None of the "n_" members should ever be referenced directly;
 *	instead the "N" defines below should be used.  This allows
 *	distinguishing among all the various uses of a node's storage, and
 *	makes changes much easier.
 */
#define NODE struct node

/* First, an auxiliary union definition for certain variables */
union n_v {		/* Variable can be one of: */
	NODE *n_node;		/*   subtree or chain pointer */
	SYMBOL *n_sym;		/*   symbol pointer */
	INT n_int;		/*   integer value */
};

NODE {
    TYPE *Ntype;		/* C type of node */
    int Nflag;			/* Flags - NF_ bits, goto breaks if short */
    unsigned char Nop;		/* Node opcode - a N_ or Q_ value */
    char Nreg;			/* Count of regs 0 to R_PRESERVE_COUNT */
    short sfline;		/* KAR-1/92, storage for fline for NPD */

    /* Now for random variables that can have different usages. */
    /* var 0 and var 1 are sometimes combined. */
    union {
      struct {
	union n_v n_v0;		/* Ordinary var 0 */
	union n_v n_v1;		/* Ordinary var 1 */
      } n_v01;
      INT n_long;		/* or integer/pointer constant value */
      INT n_fpwords[2]; /* canonical target floating image */
      struct {			/* or string constant (2 wds) */
	char *n_sptr;		/*	(pointer to string in char pool) */
	int n_slen;		/*	(length of string including null) */
      } n_vs;
    } n_vu;
    union n_v n_var2;		/* Var 2 */
#if !KCC_PHASE_PARSE
    union n_v n_var3;		/* Var 3 - basically only used for Nendlab */
#endif
};
#define n_var0 n_vu.n_v01.n_v0	/* Shorthand to get at var 0 */
#define n_var1 n_vu.n_v01.n_v1	/* Shorthand to get at var 1 */

/* The most commonly used members.  Nleft, Nright, and Nendlab are the
** "normal" uses for var1/2/3.  Var0 is unused except for unusual nodes.
** Most node ops can use all of these; an effort has been made to
** document all exceptions on the rest of this page.
*/
#define Nleft   n_var1.n_node	/* Left subtree */
#define Nright  n_var2.n_node	/* Right subtree */
#if !KCC_PHASE_PARSE
#define Nendlab n_var3.n_sym	/* Label to be generated after node */
#endif
#define Nizmem  n_var0.n_sym	/* Selected union member for N_IZLIST */
	/* Note: Nendlab is never set in a parse-tree node returned
	** from the parser.  It is only used during the code generation
	** phase (CCGEN etc).
	*/

/* Alternate node uses */

/* N_FNCALL - Nretstruct
**	Nretstruct is only used for N_FNCALL nodes, to remember an
**	"auto" struct declaration which can be used to store the return
**	value of a function returning a structure larger than 2 words.
*/
#define Nretstruct n_var0.n_sym	/* Place to store returned structure */

/* Q_SWITCH - Nxswlist
**
**  Nxswlist is only used for Q_SWITCH nodes.  It is a pointer that
**	points to a list of Q_CASE nodes for this switch (chained together
**	through NRight).  If a Q_DEFAULT node exists it will be the first
**	thing on the list.
*/
#define Nxswlist n_var0.n_node	/* List of Q_CASE nodes */

/* Q_CASE - Nxfint, Nxfsym
** Q_GOTO, N_LABEL, Q_DEFAULT - Nxfsym
**  Nxfint is only used for Q_CASE nodes, to store the constant
**	value of the case statement.
**  Nxfsym is used for Q_CASE, Q_DEFAULT, Q_GOTO, and N_LABEL nodes.
**	The tree as it comes from the parser only uses this for N_LABEL and
**	Q_GOTO; Q_CASE does not use it until code generation, after the
**	need for Nxfint is gone (since these are the same location).
*/
#define Nxfint n_var0.n_int	/* Case constant value in var0 */
#define Nxfsym n_var0.n_sym	/* Same loc now used as sym pointer */


/* Q_DOT, Q_MEMBER - Nxoff
**  Nxoff - Stores the offset into a structure or union.  Has the same
**	format as the "Ssmoff" value of a structure member symbol.
*/
#define Nxoff n_var0.n_int	/* Offset for Q_DOT or Q_MEMBER */

/* N_CAST - Ncast
**	Contains a CAST_xxx value.
*/
#define Ncast n_var0.n_int	/* cast to apply to left node */

/* Nodes of type TKTY_ASOP - Nascast
**	Contains a CAST_xxx value which specifies the assignment conversion,
**	if any, to be applied to the resulting expression value.
**	Other vars are as for a normal expression operator.
*/
#define Nascast n_var0.n_int	/* Assignment conversion to apply */

/* Q_IDENT - Nid
**	Nid is a (SYMBOL *) pointer to the symbol for this identifier node.
*/
#define Nid n_var0.n_sym	/* Symbol for identifier node */

/* N_ICONST - Niconst
**	Niconst contains the target-word value for an integer constant node.
*/
#define Niconst n_vu.n_long	/* Integer constant value */

/* N_FCONST: exact target words, using the existing two-word union. */
#define Nfpwords n_vu.n_fpwords
struct fp_parts_v62c {
    unsigned long long frac;
    int exp, neg;
};
extern void fp_unpack_v62c(const INT *, struct fp_parts_v62c *);
extern void fp_pack_v62c(INT *, unsigned long long, int, int, int, int, int);
extern void fp_neg_v62c(INT *, int);
extern int fp_cmp_v62c(const INT *, const INT *);
extern void fp_from_int_v62c(INT *, unsigned long long, int, int);
extern void fp_cast_v62c(INT *, int);
extern void fp_bin_v62c(INT *, const INT *, int, int, int);

/* N_SCONST - Nsconst, Nsclen, Nsclab, Nscnext
**	Nsconst, Nsclen - Describe a string literal.
**	Nsclab and Nscnext are only set during code generation by
**		CCGEN1's gconst() for N_SCONST nodes, and read by
**		CCGEN2's gliterals() at end of function.
**	Would be nice if there was some way to flush this usage...
*/
#define Nsconst n_vu.n_vs.n_sptr	/* String constant pointer */
#define Nsclen  n_vu.n_vs.n_slen	/* String constant length */
#define Nsclab  n_var2.n_sym		/* String constant label */
#if !KCC_PHASE_PARSE
#define Nscnext n_var3.n_node		/* String constant emission chain */
#endif

#include "cctoks.h"		/* Include all codes for NODE.Nop */

/* Flag bits for NODE.Nflag */

#define	NF_LVALUE	01	/* Expr is an lvalue */
#define NF_RETEXPR	02	/* want result in RETVAL so can be returned */
#define NF_GLOBAL	04	/* unable to cause a stackref */
#define NF_STKREF	010	/* counted already as a stackref */
#define NF_INPARENS	020	/* op has been parenthesized */
#define NF_WASCOMP	040 	/* op was comparison */
/* #define NF_SIDEFF	0100 */	/* This expr has some side effect(s) */
#define NF_DISCARD	0200	/* This expr's value will be discarded */
#define NF_USERCAST	0400	/* This N_CAST was explicitly given by user */
#define NF_WIDE		01000	/* N_ICONST uses n_var1.n_int as high word */
#define NF_QUERYNORMAL	02000	/* Q_QUERY may merge outside ABI return ACs */
#define NF_STRWIDE      010000  /* N_SCONST: 36-bit elements, 5 octets each */
#define NF_STR9         020000  /* N_SCONST: 9-bit elements, 2 octets each */
#define STRLIT_STRIDE(f) (((f)&NF_STRWIDE) ? 5 : ((f)&NF_STR9) ? 2 : 1)
extern unsigned INT strlit_get(NODE *, int);
#define NF_FOR_ENTRY_V64H 040000 /* Q_FOR: first condition proven true */
#define NF_LABEL_V64I   0100000 /* Statement subtree/suffix has entry label */
#define NF_END_V64I     0200000 /* Statement cannot fall through */
#define NF_INSTRUMENT_V66F 01000000 /* Function entry/exit hooks */
#define NF_NORETURN_V65V 0400000 /* Direct call has a noreturn contract */
#define NF_VLA          04000   /* function contains variable length arrays */
/* Null-pointer detection flag; used in N_PTR and Q_MEMBER nodes. */
#define NF_USENPD  020000000000 /* Null pointer detection flag */

/* Node handling routines, defined in CCNODE */

extern NODE *ndef(int, TYPE *, int, NODE *, NODE *),
	    *ndefop(int),			/* Auxiliary variations */
	    *ndeft( int, TYPE *), 
	    *ndeftf(int, TYPE *, int), 
	    *ndeftl(int, TYPE *, NODE *), 
	    *ndeftr(int, TYPE *, NODE *),
	    *ndefl( int, NODE *), 
	    *ndefr( int, NODE *), 
	    *ndeflr(int, NODE *, NODE *),
	    *ndefident(SYMBOL *),
	    *ndeficonst(INT);		/* For CCSTMT, CCTYPE */
extern void nodedump(NODE *),		/* CC */
	    nodeinit(void);
extern int  nodeidx(NODE *);		/* CCERR */
#if 0
extern void nodeinit();		/* Initialize node stuff */
extern void nodedump();		/* Output dump of parse tree (debugging) */
extern int nodeidx();		/* Get index for a node pointer (debugging) */
extern NODE *ndef(),		/* General Node DEFinition routine */
	*ndefop(),		/* Auxiliary variations */
	*ndeft(), *ndeftf(), *ndeftl(), *ndeftr(),
	*ndefl(), *ndefr(), *ndeflr(),
	*ndeficonst(), *ndefident();
#endif
