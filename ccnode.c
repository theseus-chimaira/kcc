/*	CCNODE.C - Parse-tree node routines
**
**	(c) Copyright Ken Harrenstien 1989
**		Plus all CCDUMP changes after v.142, 8-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All CCDUMP changes after v.58, 8-Aug-1985
**
** Original CCDUMP (C) 1981  K. Chen
*/

#include "cc.h"
#include <string.h>	/* memcpy */
#include <stdlib.h>	/* calloc, free */

/* Exported functions */
NODE *ndef(int op, TYPE *t, int f, NODE *l, NODE *r); /* NODE defn routine */
NODE *ndefop(int op);				/* Auxiliary variations */
NODE *ndeft(int op, TYPE *t);
NODE *ndeftf(int op, TYPE *t, int f);
NODE *ndeftl(int op, TYPE *t, NODE *l);
NODE *ndeftr(int op, TYPE *t, NODE *r);
NODE *ndefl(int op, NODE *l);	
NODE *ndefr(int op, NODE *r);	
NODE *ndeflr(int op, NODE *l, NODE *r);
NODE *ndeficonst(INT val);
NODE *ndefident(SYMBOL *s);
int nodeidx(NODE *);		/* CCERR */
#if DEBUG_KCC		/* 5/91 KCC size */
  void nodedump(NODE *n);	/* CC */
#endif

/* Recognize a deferred difference in native C-byte units. Only narrowing
** integer conversions (or equal-width conversions) preserve its low bits
** without needing a separate signed intermediate expression. Keep the
** existing tree so KIR needs no new node kind or serialized metadata. */
NODE *
labeldiff_v61o(NODE *e)
{
    if (!e) return NULL;
    while (e->Nop == N_CAST) {
        if ((e->Ncast != CAST_NONE && e->Ncast != CAST_IT_IT)
          || !tisinteg(e->Ntype) || tisbool(e->Ntype)
          || tbitsize(e->Ntype) > TGSIZ_WORD
          || !tisinteg(e->Nleft->Ntype)
          || tbitsize(e->Ntype) > tbitsize(e->Nleft->Ntype))
            return NULL;
        e = e->Nleft;
    }
    if (e->Nop == Q_MINUS && e->Nleft->Nop == N_ACONST
      && e->Nright->Nop == N_ACONST && tisinteg(e->Ntype)
      && e->Nleft->Ntype->Tspec == TS_PTR
      && e->Nright->Ntype->Tspec == TS_PTR
      && e->Nleft->Ntype->Tsubt->Tspec == TS_VOID
      && e->Nright->Ntype->Tsubt->Tspec == TS_VOID)
        return e;
    return NULL;
}

/* GNU full-word integer initializer: one static symbol address converted
** to a word-sized integer, followed by word-sized +/- constant arithmetic.
** Retain the original tree and use the same classifier in parser and
** generator. No new AST node or KIR field is needed. */
NODE *
word36_init_v65h(NODE *e, unsigned INT *addend)
{
    unsigned INT a = 0;
    NODE *p, *c;
    int op;

    while (e && tisinteg(e->Ntype) && !tisbool(e->Ntype)
            && tbitsize(e->Ntype) == TGSIZ_WORD) {
        op = e->Nop;
        if (op == N_CAST) {
            if (e->Ncast == CAST_PT_IT) {
                p = e->Nleft;
                if (p->Ntype->Tspec != TS_PTR)
                    return NULL;
                /* Only direct, statically allocated symbol addresses.
                ** Do not mistake a pointer object's value for its address. */
                if (p->Nop == N_ADDR && p->Nleft->Nop == Q_IDENT)
                    c = p->Nleft;
                else if (p->Nop == Q_IDENT &&
                    (p->Nid->Stype->Tspec == TS_ARRAY ||
                     p->Nid->Stype->Tspec == TS_FUNCT))
                    c = p;
                else
                    return NULL;
                switch (c->Nid->Sclass) {
                case SC_XEXTREF: case SC_EXLINK:
                case SC_EXTDEF: case SC_EXTREF:
                case SC_INTDEF: case SC_INTREF:
                case SC_INLINK: case SC_ISTATIC:
                    *addend = a & (unsigned INT)0777777777777;
                    return p;
                default:
                    return NULL;
                }
            }
            if (e->Ncast != CAST_NONE && e->Ncast != CAST_IT_IT)
                return NULL;
            e = e->Nleft;
            continue;
        }
        if (op != Q_PLUS && op != Q_MINUS)
            return NULL;
        p = e->Nleft;
        c = e->Nright;
        if (op == Q_PLUS && p->Nop == N_ICONST) {
            c = p;
            p = e->Nright;
        }
        if (c->Nop != N_ICONST || !tisinteg(c->Ntype) ||
            tbitsize(c->Ntype) != TGSIZ_WORD)
            return NULL;
        if (op == Q_MINUS)
            a -= (unsigned INT)c->Niconst;
        else
            a += (unsigned INT)c->Niconst;
        e = p;
    }
    return NULL;
}

/* Internal functions */
static NODE *nget(void);
#if DEBUG_KCC		/* 5/91 KCC size */
  static int dmpnsum(NODE *);
  static void dumpnode(NODE *, char *, int);
  static void dmpntype(TYPE *);
  static void dmpcast(INT);
#endif

#if 0
static NODE *nget();
  #if DEBUG_KCC		/* 5/91 KCC size */
    static int dmpnsum();
    static void dumpnode(), dmpntype(), dmpcast();
  #endif
#endif

/* The parser uses compact blocks: derive diagnostic indices on demand
** instead of reserving an extra word for every dynamically allocated node. */
#define COMPACT_PARSE_NODES_V67F (HOST_DAIMOS && KCC_PHASE_PARSE && !DEBUG_KCC)

/* Internal data & defs */
#if HOST_DAIMOS && (KCC_PHASE_GEN || COMPACT_PARSE_NODES_V67F)
 #define NODEBLKSIZ 32		/* Keep KGEN overflow allocations bounded. */
#else
 #define NODEBLKSIZ 100
#endif

#if !COMPACT_PARSE_NODES_V67F
struct xnode {
	NODE xn;	/* only used indireclty, DO NOT REMOVE */
	int xn_idx;
};
#endif

struct nodeblk {		/* Dynamically allocated node blocks */
	struct nodeblk *nb_next;
#if COMPACT_PARSE_NODES_V67F
        NODE nb_nodes[NODEBLKSIZ];
#else
	char nb_check[4];	/* To hold "NODE" for possible debug check */
	struct xnode nb_nodes[NODEBLKSIZ];
#endif
};

static int maxnode = 0;			/* Total # nodes in use */
static struct nodeblk *nodehd = NULL;	/* Start of any allocated blks */
static int nodebcnt = 0;		/* # of nodes used in current blk */

/* NODEINIT - Initialize the static node table and free any dynamic nodes.
*/
void
nodeinit(void)
{
    struct nodeblk *this;

#if KCC_PHASE_GEN
    extern unsigned kir_static_nodes_v67c(void);
    maxnode = kir_static_nodes_v67c(); /* Imported prefix is still live. */
#else
    maxnode = 0;		/* Init static table */
#endif
    while ((this = nodehd) != NULL) {
	nodehd = this->nb_next;	/* Save ptr to next */
	free((char *)this);	/* Free up this one */
    }
    nodebcnt = 0;		/* Nothing in any blk */
}

/* NGET - Auxiliary to obtain a free node, without filling it in.
*/
static NODE *
nget(void)
{
    NODE *nd;

    #if COMPACT_PARSE_NODES_V67F
    if (++maxnode <= MAXNODE)
#else
    if (++maxnode < MAXNODE)
#endif		/* Normal case, use static array */
	nd = &nodes[maxnode-1];
    else {
	/* Static table full, try to get dynamic allocation */
	struct nodeblk *nb;

	#if COMPACT_PARSE_NODES_V67F
        if (!nodehd || nodebcnt >= NODEBLKSIZ)
#else
        if (!nodehd || nodebcnt >= NODEBLKSIZ-1)
#endif
        {
	    if ((nb = (struct nodeblk *) calloc
		    (1, sizeof(struct nodeblk)))==NULL)
		efatal("Out of memory, cannot allocate more nodes (%d used)", 
			maxnode);
#if !COMPACT_PARSE_NODES_V67F
	    memcpy(nb->nb_check, "NODE", 4);
#endif	/* Install check value */
	    nb->nb_next = nodehd;		/* Link into block list */
	    nodehd = nb;
	    nodebcnt = 0;			/* Initialize count */
	}
	nd = (NODE *) &(nodehd->nb_nodes[nodebcnt++]);
#if !COMPACT_PARSE_NODES_V67F
	((struct xnode *)nd)->xn_idx = maxnode;
#endif		/* Put in index # */
    }
    return nd;
}

/* NODEIDX - Return index for a node pointer.
**	Returns -1 if pointer seems bad.
*/
int
nodeidx(NODE *n)
{
    INT i;
#if KCC_PHASE_GEN
    /* Imported nodes may occupy the reserved prefix of the static pool. */
    extern int kir_nodeidx_v64u(NODE *);
    i = kir_nodeidx_v64u(n);
    if (i >= 0) return (int)i;
#endif

#if COMPACT_PARSE_NODES_V67F
    {
        struct nodeblk *b;
        int count = nodebcnt, base = maxnode - count;
        HOST_PTRINT addr = (HOST_PTRINT)n;
        if (addr >= (HOST_PTRINT)nodes &&
            addr < (HOST_PTRINT)(nodes + MAXNODE))
            return (int)(n - nodes);
        for (b = nodehd; b; b = b->nb_next) {
            if (addr >= (HOST_PTRINT)b->nb_nodes &&
                addr < (HOST_PTRINT)(b->nb_nodes + count))
                return base + (int)(n - b->nb_nodes) + 1;
            count = NODEBLKSIZ;
            base -= count;
        }
        return -1;
    }
#else
    i = n - &nodes[0];	/* First try to derive index into static array */
    if (i < 0 || i >= MAXNODE) {	/* If bad result, maybe dynamic */
	if (nodehd == NULL)		/* see if have any dynamic stuff */
	    return -1;			/* Nope, error */
	i = ((struct xnode *)n)->xn_idx;	/* Else assume dynamic */
    }
    return (int) i;
#endif
}

/* NDEF - Node DEFinition routines
*/

/* KPARSE never assigns backend labels or emission-chain links.
** Keep all semantic fields and KIR serialization unchanged. */
#if KCC_PHASE_PARSE
#define NODE_INIT_LABEL(n) ((void)0)
#else
#define NODE_INIT_LABEL(n) ((n)->Nendlab = 0)
#endif
#define NSET(op,t,f,l,r) NODE *n = nget(); \
	n->Nop = op, n->Ntype = t, n->Nflag = f, n->Nleft = l, n->Nright = r;\
	NODE_INIT_LABEL(n); n->Nxfint = 0; n->Nreg = 0; \
	return n;
NODE *
ndef(int op, TYPE *t, int f, NODE *l, NODE *r)
/* op Node token value (a N_ or Q_ token) */
/* t Node's C type */
/* f Flags */
/* l, r, Left and Right links */
{
    NSET(op,t,f,l,r)
}

#if KCC_PHASE_PARSE
/* Share node initialization in the parser; wrappers supply defaults. */
#define NSET_SMALL_V67D(op,t,f,l,r) return ndef(op,t,f,l,r);
#else
#define NSET_SMALL_V67D(op,t,f,l,r) NSET(op,t,f,l,r)
#endif
/* Handy variations for defining a node.  The op is always required.
**	NDEFOP	- Op
**	NDEFT	- Op, Type.
**	NDEFTF	- Op, Type, Flags.
**	NDEFTL	- Op, Type, Left.
**	NDEFTR	- Op, Type, Right.
**	NDEFL	- Op, Left.
**	NDEFR	- Op, Right.
**	NDEFLR	- Op, Left, Right.
*/
/* The non-debug split generator uses only the general constructor
** and three convenience forms; omit the parser-only wrappers. */
#if !KCC_PHASE_GEN || DEBUG_KCC
NODE *ndefop(int op)                     { NSET_SMALL_V67D(op,0,0,0,0) }
#endif
NODE *ndeft(int op, TYPE *t)              { NSET_SMALL_V67D(op,t,0,0,0) }
#if !KCC_PHASE_GEN || DEBUG_KCC
NODE *ndeftf(int op, TYPE *t, int f)      { NSET_SMALL_V67D(op,t,f,0,0) }
#endif
NODE *ndeftl(int op, TYPE *t, NODE *l)     { NSET_SMALL_V67D(op,t,0,l,0) }
#if !KCC_PHASE_GEN || DEBUG_KCC
#if !KCC_PHASE_PARSE
NODE *ndeftr(int op, TYPE *t, NODE *r)    { NSET_SMALL_V67D(op,t,0,0,r) }
#endif
NODE *ndefl(int op, NODE *l)              { NSET_SMALL_V67D(op,0,0,l,0) }
#if !KCC_PHASE_PARSE
NODE *ndefr(int op, NODE *r)              { NSET_SMALL_V67D(op,0,0,0,r) }
#endif
#endif
NODE *ndeflr(int op, NODE *l, NODE *r)	{ NSET_SMALL_V67D(op,0,0,l,r) }
#undef NSET_SMALL_V67D

#if !KCC_PHASE_PARSE
/* Decode literal storage independently of host byte size or endianness.
** Ordinary strings retain one host character per element. */
unsigned INT
strlit_get(NODE *n, int i)
{
    int k, stride = STRLIT_STRIDE(n->Nflag);
    unsigned INT v = 0;
    const unsigned char *p = (const unsigned char *)n->Nsconst + i * stride;
    for (k = 0; k < stride; ++k)
        v = (v << 8) | (p[k] & 0377);
    return v;
}

#endif

/* Auxiliaries for common kinds of node definitions */

/* NDEFICONST - Makes a N_ICONST node of type (int) and sets its value.
*/
NODE *
ndeficonst(INT val)
{
    NODE *n = ndeft(N_ICONST, inttype);
    n->Niconst = val;
    return n;
}


/* NDEFIDENT - Makes a Q_IDENT node and sets its symbol.
*/
NODE *
ndefident(SYMBOL *s)
{
    NODE *n = ndeft(Q_IDENT, s->Stype);
    n->Nid = s;
    return n;
}

#if DEBUG_KCC		/* 5/91 KCC size */
/* ---------------------------- */
/*	dump code 		*/
/* ---------------------------- */

static char dmphlp[] = "\
Each line represents one parse-tree node, in the format:\n\
 # <L/R>: <Nname> (N#), nflag: <#>, ntype: <desc>, <extra stuff>\n\
where\n\
   #	- Node index.  This is sometimes shown in internal error messages.\n\
  <L/R> - Left or Right.  Left nodes are considered inferior (child) nodes\n\
	and are indented.  Right nodes are considered successors and keep\n\
	the existing indentation.  L/R == Lisp CAR/CDR.\n\
  <Nname> - Node op name, as used in KCC, followed by actual decimal index.\n\
  <#> - octal value of nflag member, if non-zero.\n\
  <desc> - description of ntype member, if non-zero: #n -> ttype\n\
	where n is its index in the types table and ttype the type's type.\n\
  <extra> - node specific information, if any.\n\
";

void
nodedump(NODE *n)
{
    char *s;
    static int helpdone = 0;
    int ind = 0;

    if (n == NULL) return;
    if(!helpdone) {
	fputs(dmphlp,fdeb);
	helpdone++;
    }
    switch (n->Nop) {
    case N_DATA:
	s = "Data";
	break;
    case N_FUNCTION:
	s = "Function";
	break;
    default:
	s = "ILLEGAL toplevel node";
	ind++;		/* Don't process further */
	break;
    }
    fprintf(fdeb, "---- %s ----\nTop: ", s);
    dmpnsum(n);
    fprintf(fdeb, "\n");

    if(ind) return;		/* Hack to avoid unknown nodes */

    if (n->Nleft)
	dumpnode(n->Nleft, "L", 8);
    if (n->Nright)
	dumpnode(n->Nright, "R", 4);
}

static void
dumpnode(n, branch, ind)
NODE *n;
char *branch;
int ind;
{
    int size;

    /* First print node index as an identifier (helps relate to err msgs) */
    fprintf(fdeb,"%4d ", nodeidx(n));

    /* Do indentation.  Avoid using fancy printf features for now. */
    size = (ind - 1) - strlen(branch);
    while(--size >= 0)
	putc(' ', fdeb);

    /* Output same summary for all nodes */
    fprintf(fdeb, "%s: ", branch);	/* Do indentation */
    if(!dmpnsum(n)) return;

    /* Now do stuff specific to each node op.  In particular, every
     * op which does NOT have left+right pointers should be trapped.
     */
    switch (n->Nop) {

	/* Default is to assume that node has a link structure, since this
	 * is true for almost all node ops.  The exceptions should be
	 * handled as specific cases below.
	 */
    default: break;

    case Q_GOTO:
    case N_LABEL:
	fprintf(fdeb, " = label sym \"%s\"", n->Nxfsym->Sname);
	break;

    case Q_SWITCH:
	fprintf(fdeb, ", caselist %o", nodeidx(n->Nxswlist));
	break;		/* Now do normal linkages */

    case Q_DEFAULT:
	fprintf(fdeb, ", caseptr %o\n", nodeidx(n->Nright));
	if(n->Nleft)
	    dumpnode(n->Nleft, "L", ind+4);
	return;

    case Q_CASE:
	fprintf(fdeb, " = case value %d, caseptr %o\n",
		(int) n->Nxfint, nodeidx(n->Nright));
	if(n->Nleft)
	    dumpnode(n->Nleft, "L", ind+4);
	return;

    case Q_DOT:
    case Q_MEMBER:
	fprintf(fdeb, ", offset %ld\n", (INT) n->Nxoff);
	if(n->Nleft)
	    dumpnode(n->Nleft, "L", ind+4);
	return;

    case N_CAST:
	fprintf(fdeb, ", ");
	dmpcast(n->Ncast);
	putc('\n', fdeb);
	if(n->Nleft)
	    dumpnode(n->Nleft, "L", ind+4);
	return;

    /* Now handle special cases which never have links */
    case N_FCONST:
	fprintf(fdeb, ", target words = %" INT_OFMT ":%" INT_OFMT "\n",
            n->Nfpwords[0], n->Nfpwords[1]);
	return;
    case N_ICONST:
	fprintf(fdeb, ", val = %ld\n", (INT) n->Niconst);
	return;
    case N_SCONST:
	if (n->Nflag & (NF_STRWIDE | NF_STR9))
            fprintf(fdeb, ", encoded string (%d elements)\n", n->Nsclen);
        else
            fprintf(fdeb, ", val = \"%s\" (%d)\n", n->Nsconst, n->Nsclen);
	return;
    case Q_IDENT:
	fprintf(fdeb, ", name \"%s\"\n", n->Nid->Sname);
	return;

    }

    if (TOKTYPE_V67C(n->Nop) == TKTY_ASOP && (n->Nascast != CAST_NONE)) {
	fprintf(fdeb, ", ascast=");
	dmpcast(n->Nascast);
    }

    /* Do default */
    putc('\n', fdeb);
    if (n->Nleft)
	dumpnode(n->Nleft, "L", ind+4);
    if (n->Nright)
	dumpnode(n->Nright, "R", ind);
}

/* dmpnsum - dump a standard summary of the node's generic contents.
 *	Returns 0 if node address is suspected to be bad.
 */
static int
dmpnsum(n)
NODE *n;
{
    int i;

    i = nodeidx(n);		/* Attempt to derive index of node */
    if(i < 0) {
	fprintf(fdeb, "ERROR: bad node address %lo (= index %d)\n", 
		(INT) n, i);
	return(0);
    }
    fprintf(fdeb, "%s (%d)", ((n->Nop >= NTOKDEFS) ? "??" : nopname[n->Nop]),
		n->Nop);
    if(n->Nflag) fprintf(fdeb, ", nflag: 0%o", n->Nflag);
    if(n->Ntype) {
	fprintf(fdeb, ", ntype: ");
	dmpntype(n->Ntype);
    }
    return(1);
}

/* dmpntype - dump node's ntype value in readable form */
static void
dmpntype(typ)
TYPE *typ;
{   char *s;

    if(!typ) {
	fprintf(fdeb, "0");
	return;
    }
    fprintf(fdeb,"#%d ->", typ - types);
    while(typ) {
	if (0 <= typ->Tspec && typ->Tspec < TS_MAX) {
	    s = tsnames[typ->Tspec];
	    if (typ->Tspec == TS_STRUCT || typ->Tspec == TS_UNION)
		typ = 0;
	} else {
	    fprintf(fdeb, "ILLEGAL! %d=", typ->Tspec);
	    s = "?";
	    typ = 0;
	}
	fprintf(fdeb, " %s", s);
	if(typ) typ = typ->Tsubt;	/* Get next subtype */
    }
}

static char *castnames[] = {
#define castspec(op,str) str,
	allcastmacro		/* Expand */
#undef castspec
};

static void
dmpcast(castop)
INT castop;
{
    if (0 <= castop && castop < CAST_MAX)
	fprintf(fdeb, "%s", castnames[(int)castop]);
    else fprintf(fdeb, "ERROR: unknown cast-type = %d", castop);
}
#endif
