/*	CCSTMT.C - Statement and Expression Parsing
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.340, 4-Aug-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.101, 8-Aug-1985
**
**	Original version (C) 1981  K. Chen
*/

#include "cc.h"
#include "ccvla.h"
#include "cclex.h"	/* For reference to "constant" structure */
#include <string.h>
#include <stdlib.h>

/* Imported functions */
extern NODE *debug_node(NODE *, int, int, int);	/* CCDBUG */
extern TYPE *typename(void);	/* CCDECL */
extern NODE *vlaboundexpr_v11(TYPE *);	/* CCDECL */
extern SYMBOL *vlaboundsym_v11(TYPE *);	/* CCDECL */
extern SYMBOL *defauto(char *, TYPE *), *defstatic(char *, TYPE *); /* CCDECL */
extern NODE *pizer(SYMBOL *);		/* CCDECL */
extern SYMBOL *findlinksym(SYMBOL *); /* CCSYM */
extern SYMBOL *funchk(int, int, SYMBOL *, SYMBOL *);	/* CCDECL */
extern TYPE *findtype(int, TYPE *), *findftype(TYPE *, TYPE *),	/* CCSYM */
	*findptype(int, TYPE *, TYPE *), *findqtype(TYPE *, INT),
	*findutype(TYPE *),
	*findctype(int, INT, unsigned INT, TYPE *);
extern INT sizearray(TYPE *), sizeptobj(TYPE *);	/* CCSYM */
extern SYMBOL *newlabel(void);	/* CCSYM */
extern SYMBOL *symqcreat(SYMBOL *);	/* CCSYM */
extern SYMBOL *symflabel(SYMBOL *), *symfmember(SYMBOL *, SYMBOL *);/* CCSYM */
extern void freesym(SYMBOL *);			/* CCSYM */
extern INT sizetype(TYPE *), alignoftype_v1(TYPE *);
extern int cmptype(TYPE *, TYPE *), cmputype(TYPE *, TYPE *), mapextsym(SYMBOL *);	/* CCSYM */
extern NODE *evalexpr(NODE *), *evaldiscard(NODE *);		/* CCEVAL */
extern NODE *convcast(TYPE *, NODE *), *convarrfn(NODE *),
	*convbinary(NODE *),	/* CCTYPE */
	*convunary(NODE *), *convasgn(TYPE *, NODE *), *convfunarg(NODE *),
	*convnullcomb(NODE *), *convvoidptr(NODE *);
extern NODE *ndeficonst(INT); /* CCNODE */
extern TYPE *convternaryt(NODE *);
extern int nextoken(void);			/* CCLEX */
extern void tokpush(int, SYMBOL *);			/* CCLEX */
extern int expect (int);
extern SYMBOL *beglsym (void);
extern NODE *ldecllist (void);	/* from CCDECL */
extern int istypedef_v61n(void);
extern int isdecl (void);		/* from CCDECL */
extern void endlsym (SYMBOL *);
extern SYMBOL *lsymhead;		/* CCSYM block-scope marker */
extern SYMBOL *symfind(char *, int), *symfnext(SYMBOL *);
extern SYMBOL *symgcreat(char *), *shmacsym(SYMBOL *);

/* Exported functions */
INT pconst(void);			/* For CCDECL and CCINP */
NODE *funstmt(void), *asgnexpr(void);	/* For CCDECL */
NODE *exprconst(void);		/* For CCDECL */

/* Internal functions */
static NODE *statement(void),
	*whilestmt(void), *dostmt(void), *forstmt(void),
	*switchstmt(void), *casestmt(void), *defaultstmt(void),
	*returnstmt(void), *gotostmt(void), *ifstmt(void),
	*compoundstmt(int), *breakstmt(void), *continuestmt(void),
	*exprstmt(void), *stmtexpr(void);
static SYMBOL *plabel(SYMBOL *, int);
static NODE *exprcntrl(void);
static NODE *evalifok(NODE *), *ediscifok(NODE *);

static NODE *expression(void),
	*condexpr(void), *binary(int), *unary(void), *primary(void),
	*castexpr(void), *postexpr(void), *posttail(NODE *), *sizeexpr(void),
	*alignexpr_v1(void), *genericexpr_v4(void),
	*pincdec(NODE *, int);
static NODE *ptrapply(NODE *), *addrapply(NODE *), *querylvalue(NODE *),
            *chkadd(int, NODE *),
	    *parglist(SYMBOL *, TYPE *);
static NODE *bin_asm(void), *bin_offsetof(void), *bin_jffo(void);
#if SYS_CSI
static NODE *bin_muuo(void);
#endif
static int cmpatype(TYPE *, TYPE *);
static SYMBOL *gnu_builtin_memlib_v13(SYMBOL *);
static SYMBOL *gnu_builtin_alloca_v31(SYMBOL *);
static int gnu_alloca_decl_v59q(SYMBOL *);
extern void kcc_alloca_markfn_v31(void);
static int stmtpackedagg(INT);
static void stmtintname(char *, char *, unsigned int);
static INT stmtpackedbit(INT);
static INT stmtpackedencode(TYPE *, INT);
#if 0
static int cmpatype();
static NODE *statement(),
	*whilestmt(), *dostmt(), *forstmt(),
	*switchstmt(), *casestmt(), *defaultstmt(), *returnstmt(),
	*gotostmt(), *ifstmt(), *compoundstmt(), *breakstmt(),
	*continuestmt(), *exprstmt();
static SYMBOL *plabel();
static NODE *exprcntrl();
static NODE *evalifok(), *ediscifok();

static NODE *expression(),
	*condexpr(), *binary(), *unary(), *primary(),
	*castexpr(), *postexpr(), *sizeexpr(),
	*pincdec();
static NODE *ptrapply(), *chkadd(), *parglist();
static NODE *bin_asm(), *bin_offsetof(), *bin_muuo(), *bin_jffo();
#endif


/* Build a hidden compiler-generated identifier without stdio formatting.
** The destination buffers used below are large enough for their fixed stem
** plus every decimal value representable by unsigned int.
*/
static void
stmtintname(char *dst, char *stem, unsigned int value)
{
    char digits[3 * sizeof(unsigned int) + 1];
    int n;

    *dst++ = SPC_IAUTO;
    while (*stem != '\0')
	*dst++ = *stem++;

    n = 0;
    do {
	digits[n++] = (char)('0' + (value % 10));
	value /= 10;
    } while (value != 0);

    while (--n >= 0)
	*dst++ = digits[n];
    *dst = '\0';
}

/* STMT packed-member helpers.  P=074,S=0 marks a packed aggregate whose
** first bit is not necessarily on a 9-bit C address-unit boundary.  Such
** aggregates cannot themselves have a native PDP-10 byte pointer, but a
** following member selection can be flattened into the containing object.
*/
static int
stmtpackedagg(INT off)
{
    unsigned INT code;

    if (off >= 0) return 0;
    code = (unsigned INT)(-off);
    return (code & 07777) == 07400;
}

/* Return the exact bit offset represented by a packed member encoding. */
static INT
stmtpackedbit(INT off)
{
    unsigned INT code;
    INT word, bit;
    int pos, siz;

    if (off >= 0) return off * TGSIZ_WORD;
    code = (unsigned INT)(-off);
    if ((code & 07777) == 07300
      || (code & 07777) == 07400
      || (code & 07777) == 07500
      || (code & 07777) == 07600)
        return (INT)(code >> 12);
    if ((code & 07777) == 07700)
        return (INT)(code >> 12) * TGSIZ_CHAR;

    word = (INT)(code >> 12);
    pos = (int)((code >> 6) & 077);
    siz = (int)(code & 077);
    bit = word * TGSIZ_WORD + TGSIZ_WORD - pos - siz;
    return bit;
}

/* Encode a member at an exact bit offset after flattening a nested packed
** aggregate.  Scalar and bit-field encodings are already understood by
** code generation; P=074,S=0 keeps another nested aggregate flattenable.
*/
static INT
stmtpackedencode(TYPE *t, INT bit)
{
    if (tisbitf(t))
        return -((bit << 12) | 07600L);
    if (tisinteg(t) && !tisdimode(t))
        return -((bit << 12) | 07500L);
    if ((tispacked(t) && (t->Tspec == TS_STRUCT || t->Tspec == TS_UNION))
      || t->Tspec == TS_ARRAY)
        return -((bit << 12) | 07400L);
    return 0;
}

/* Variables global to statement parsing routines */
static int contlevel,		/* Current nesting depth for continue (loop) */
	caselevel,		/* Ditto for case (switch) */
	breaklevel,		/* Ditto for break (either loop or switch) */
	constexpr,		/* flag for parsing constant expression */
	stmt_number;		/* used by external debugger/profiler */

/* A constant query parses its operand for type checking, not execution. */
static int constprobe_depth;

/* VLA scope tracking.  Each storage-allocating VLA declaration owns a
** saved-SP mark so a backward jump can discard only later VLAs while keeping
** earlier declarations in the same block alive.  Region nodes also enforce
** the C constraint against entering a variably modified declaration scope.
*/
struct vlaregion_v12 {
    struct vlaregion_v12 *parent;
    struct vlaregion_v12 *allnext;
    SYMBOL *mark;
};
struct vlablock_v12 {
    struct vlablock_v12 *parent;
    struct vlaregion_v12 *entry;
    SYMBOL *mark;
};
struct vlactl_v12 {
    struct vlactl_v12 *prev;
    struct vlaregion_v12 *target;
};
struct vlagoto_v12 {
    struct vlagoto_v12 *next;
    NODE *restore;
    SYMBOL *label;
    struct vlaregion_v12 *source;
};
struct vlalabel_v12 {
    struct vlalabel_v12 *next;
    SYMBOL *label;
    struct vlaregion_v12 *region;
};

static struct vlaregion_v12 *vlaregion_cur_v12, *vlaallregions_v12;
static struct vlablock_v12 *vlablock_cur_v12;
static struct vlactl_v12 *vlabreak_v12, *vlacont_v12, *vlacase_v13;
static struct vlagoto_v12 *vlagotos_v12;
static struct vlalabel_v12 *vlalabels_v12;
static unsigned int vlamark_counter_v12;
static int vlacomputedgoto_v12;

static SYMBOL *vla_cleanupmark_v12(struct vlaregion_v12 *, struct vlaregion_v12 *, int *);
static void vla_resolve_goto_v12(struct vlagoto_v12 *, struct vlaregion_v12 *);

/* Variables pushed/restored by each switch, global during a switch level */
static struct sw		/* Structure for easier push/pop */
    {
    NODE    *swdefault,	/* Default stmt if any seen */
	    *swcases,	/* Head of list of case stmts seen */
	    *swtail;	/* Tail of list */
    int	    swcount;	/* # of case labels in list */
    unsigned INT swrange;	/* AND constant for case range check */
    }
sw;

extern char _ch_cpy;
extern char ra_expr;		/* KAR-11/91, usage before init. flag */
#define fline_off(c)	\
    (debcsi > 0 && (c) != '\n' && (c) != '\r' && (c) != '\v')

static SYMBOL *
vla_newmark_v12(void)
{
    char name[32];
    sprintf(name, "%cvlm%u", SPC_IAUTO, ++vlamark_counter_v12);
    return defauto(name, inttype);
}

/* Return the saved-SP mark needed when transferring from SRC to TARGET.
** If TARGET enters one or more VLA declaration regions, set *ILLEGAL.
*/
static SYMBOL *
vla_cleanupmark_v12(struct vlaregion_v12 *src,
                    struct vlaregion_v12 *target, int *illegal)
{
    struct vlaregion_v12 *a, *b, *lca;
    SYMBOL *mark = NULL;
    int da = 0, db = 0;

    *illegal = 0;
    for (a = src; a != NULL; a = a->parent) ++da;
    for (b = target; b != NULL; b = b->parent) ++db;
    a = src; b = target;
    while (da > db) { if (a->mark) mark = a->mark; a = a->parent; --da; }
    while (db > da) { b = b->parent; --db; }
    while (a != b) {
        if (a && a->mark) mark = a->mark;
        a = a ? a->parent : NULL;
        b = b ? b->parent : NULL;
    }
    lca = a;

    /* Any target-side declaration region below the common ancestor means
    ** the jump enters the scope of a VLA declaration and is forbidden. */
    for (b = target; b != lca; b = b->parent) {
        *illegal = 1;
        break;
    }
    return mark;
}

static struct vlalabel_v12 *
vla_findlabel_v12(SYMBOL *lab)
{
    struct vlalabel_v12 *p;
    for (p = vlalabels_v12; p != NULL; p = p->next)
        if (p->label == lab) return p;
    return NULL;
}

static void
vla_resolve_goto_v12(struct vlagoto_v12 *g, struct vlaregion_v12 *target)
{
    int illegal;
    SYMBOL *m = vla_cleanupmark_v12(g->source, target, &illegal);
    if (illegal)
        error("Goto enters scope of variable length array");
    else
        g->restore->Nid = m;
}

void
vla_labeldef_v12(SYMBOL *lab)
{
    struct vlalabel_v12 *l;
    struct vlagoto_v12 *g;

    l = vla_findlabel_v12(lab);
    if (l == NULL) {
        l = (struct vlalabel_v12 *)calloc(1, sizeof(*l));
        if (l == NULL) jerr("Out of memory for VLA label metadata\n");
        l->label = lab;
        l->next = vlalabels_v12;
        vlalabels_v12 = l;
    }
    l->region = vlaregion_cur_v12;
    for (g = vlagotos_v12; g != NULL; g = g->next)
        if (g->label == lab)
            vla_resolve_goto_v12(g, l->region);
}

void
vla_gotoref_v12(NODE *restore, SYMBOL *lab)
{
    struct vlagoto_v12 *g;
    struct vlalabel_v12 *l;

    g = (struct vlagoto_v12 *)calloc(1, sizeof(*g));
    if (g == NULL) jerr("Out of memory for VLA goto metadata\n");
    g->restore = restore;
    g->label = lab;
    g->source = vlaregion_cur_v12;
    g->next = vlagotos_v12;
    vlagotos_v12 = g;
    l = vla_findlabel_v12(lab);
    if (l != NULL && l->region != NULL)
        vla_resolve_goto_v12(g, l->region);
}

/* Called by CCDECL at each block-scope storage-allocating VLA declaration.
** Every declaration gets its own saved-SP slot and declaration region.  The
** block separately remembers its first mark for ordinary fall-through cleanup.
*/
static void
vla_regionpush_v12(SYMBOL *mark)
{
    struct vlaregion_v12 *r;

    r = (struct vlaregion_v12 *)calloc(1, sizeof(*r));
    if (r == NULL) jerr("Out of memory for VLA region metadata\n");
    r->parent = vlaregion_cur_v12;
    r->allnext = vlaallregions_v12;
    vlaallregions_v12 = r;
    r->mark = mark;
    vlaregion_cur_v12 = r;
}

SYMBOL *
vla_declscope_v12(void)
{
    SYMBOL *save;

    if (vlablock_cur_v12 == NULL) {
        int_error("vla_declscope_v12: no current block");
        return NULL;
    }
    save = vla_newmark_v12();
    if (vlablock_cur_v12->mark == NULL)
        vlablock_cur_v12->mark = save;
    vla_regionpush_v12(save);
    return save;
}

void
vla_declregion_v12(void)
{
    if (vlablock_cur_v12 == NULL) {
        int_error("vla_declregion_v12: no current block");
        return;
    }
    vla_regionpush_v12(NULL);
}

static void
vla_parseclear_v12(void)
{
    struct vlagoto_v12 *g, *gn;
    struct vlalabel_v12 *l, *ln;
    struct vlaregion_v12 *r, *rn;

    for (g = vlagotos_v12; g != NULL; g = gn) {
        gn = g->next;
        free(g);
    }
    for (l = vlalabels_v12; l != NULL; l = ln) {
        ln = l->next;
        free(l);
    }
    for (r = vlaallregions_v12; r != NULL; r = rn) {
        rn = r->allnext;
        free(r);
    }
    vlagotos_v12 = NULL;
    vlalabels_v12 = NULL;
    vlaallregions_v12 = vlaregion_cur_v12 = NULL;
}

/*
** FUNSTMT - Parse function statement.
**	Main entry to statement parser from CCDECL.
**	Returns a statement-list which ends with a Q_RETURN node.
** Entered with current token T_LBRACE ('{').
** Returns with current token T_RBRACE ('}'), unlike most other
** parsing routines.
** Originally this was so that the calling routine can fix up the symtab
** before attempting to read the next token.  See compoundstmt() for more
** explanation.
*/

NODE *
funstmt(void)
{
    NODE *f, *nreg;
    int offset = 0;


    /* Initialize local vars */
    contlevel = caselevel = breaklevel = 0;
    vlaregion_cur_v12 = NULL;
    vlaallregions_v12 = NULL;
    vlablock_cur_v12 = NULL;
    vlabreak_v12 = vlacont_v12 = NULL;
    vlagotos_v12 = NULL;
    vlalabels_v12 = NULL;
    vlacomputedgoto_v12 = 0;


    f = ndefl(N_STATEMENT, debug_node(compoundstmt(1),fline- 1, stmt_number++,
	    FN_ENTRY));
    if (fnvla_v11 && vlacomputedgoto_v12)
        error("Computed goto is not supported in a function containing VLAs");
    nreg = ndefop(Q_RETURN);
    nreg->Nreg = _reg_count;
    offset = !fline_off(_ch_cpy);
    f->Nright = ndefl(N_STATEMENT, debug_node(nreg, fline - offset,
		stmt_number++, FN_EXIT));

    if (vrbfun)
	fprintf(outmsgs,"Compiled function %s: ", curfn->Sname);

    vla_parseclear_v12();
    return f;
#if 0
    return ndeflr(N_STATEMENT,
		compoundstmt(1),		/* Parse top-level block */
		ndefl(N_STATEMENT,		/* with a RETURN at end */
			ndefop(Q_RETURN)));
#endif
}

/*
** Parse statement
** Ref. [1] A.9
*/

/* A C99 selection/iteration statement and each associated substatement
** introduce scopes even without braces.  Keep VLA lifetime tracking in
** step with the lexical scopes.  The parser has already read one token
** past an unbraced statement, so rebind an identifier whose old local
** symbol just became invisible.
*/
static NODE *
scopedstmt_v35(NODE *(*parse)(void))
{
    SYMBOL *prevlsym, *old;
    struct vlablock_v12 vb;
    NODE *n, *rst;

    if (!CSTD_HAS(CSTD_C99))
        return parse();
    prevlsym = beglsym();
    memset(&vb, 0, sizeof(vb));
    vb.parent = vlablock_cur_v12;
    vb.entry = vlaregion_cur_v12;
    vlablock_cur_v12 = &vb;
    n = parse();
    if (vb.mark != NULL) {
        rst = ndefop(N_VLARST);
        rst->Nid = vb.mark;
        n = ndeflr(N_STATEMENT, n, ndefl(N_STATEMENT, rst));
    }
    vlaregion_cur_v12 = vb.entry;
    vlablock_cur_v12 = vb.parent;
    old = (token == Q_IDENT) ? csymbol : NULL;
    endlsym(prevlsym);
    if (old != NULL && (old->Sflags & SF_XLOCAL)) {
        if (old->Srefs > 0)
            --old->Srefs;
        csymbol = symfind(old->Sname, 1);
        if (csymbol->Sclass == SC_MACRO) {
            SYMBOL *s = symfnext(csymbol);
            csymbol = s ? s : shmacsym(symgcreat(old->Sname));
        }
    }
    return n;
}

static NODE *
substatement_v35(void)
{
    if (token == T_LBRACE)
        return statement();  /* The compound parser owns this scope. */
    return scopedstmt_v35(statement);
}

/* GNU C permits a label at the end of a compound statement.  Use the
** existing empty-statement representation and leave the closing brace
** for the compound parser, including its scope and VLA cleanup.
*/
static NODE *
labelbody_v61e(void)
{
    if (clevkcc && token == T_RBRACE)
        return NULL;
    return statement();
}

static NODE *
statement(void)
{
    SYMBOL *sym, *nlabel;
    NODE *s;
    int tokn;
    int stmt_line = fline;
    int stmt_num = stmt_number++;

    switch (token)
	{
	case T_SCOLON:		/* Null statement */

	    if (fline_off(_ch_cpy))
		stmt_line++;

	    nextoken();
	    s = NULL;
	    stmt_line--;
	    break;
	case T_LBRACE:		/* Compound statement */
	    stmt_number--;
	    s = compoundstmt(0);	/* Parse inner block */
	    expect (T_RBRACE);	/* Doesn't set up new token, so do it now */
	    return s;

	case Q_SWITCH:
	    s = scopedstmt_v35(switchstmt);
	    break;
	case Q_CASE:
	    stmt_number--;
	    return casestmt();
	case Q_DEFAULT:
	    stmt_number--;
	    return defaultstmt();
	case Q_DO:
	    s = scopedstmt_v35(dostmt);
	    break;
	case Q_WHILE:
	    s = scopedstmt_v35(whilestmt);
	    break;
	case Q_FOR:
	    s = scopedstmt_v35(forstmt);
	    break;
	case Q_GOTO:
	    s = gotostmt();
	    break;
	case Q_IF:
	    s = scopedstmt_v35(ifstmt);
	    break;
	case Q_RETURN:
	    s = returnstmt();
	    break;
	case Q_BREAK:
	    s = breakstmt();
	    break;
	case Q_CONTINUE:
	    s = continuestmt();
	    break;

	case Q_IDENT:	/* Check for labeled statement [H&S 8.3] */
	    sym = csymbol;			/* get last symbol if any */
	    tokn = token;			/* and last token */
	    if (nextoken() == T_COLON)	/* it is if followed by colon */
		{
		stmt_number--;
		nextoken();			/* skip over lab: */
		nlabel = plabel(sym, 1);	/* get label symbol number */
                vla_labeldef_v12(nlabel);
		s = ndefl(N_LABEL, labelbody_v61e()); /* make label node */
		s->Nxfsym = nlabel;
		return(s);			/* make no stmt label! */
		}
	    tokpush (tokn, sym);		/* push back token */
					/* and fall through to try expr */
	/* FALLTHROUGH */
	default:
	    s = exprstmt();			/* Parse expression stmt */
	    break;

	case T_EOF:				/* catch premature EOF */
	    error("Unexpected EOF within function");
	    return NULL;
	}

    if (s == NULL)
	return NULL;
    if (s->Nop == Q_RETURN)
	s = debug_node(s, stmt_line, stmt_num, FN_EXIT);
    else
	s = debug_node(s, stmt_line, stmt_num, STMT);
    return s;
}

/* COMPOUNDSTMT - Parse compound statement
**	[K&R A.9.2]  [H&S 8.4]
**
** When called, current token is the left-brace opening the compound stmt.
** On return, the current token is either T_EOF or the closing right-brace.
** This is only called from funstmt() at top level, or statement() at
** any inner levels.
**
**	NOTE CAREFULLY: At the end of a compound statement (block)
** any local symbols which were defined within that
** block must be deactivated.  This must be done BEFORE the lexer looks
** at the next token, because the next token might be an identifier and this
** identifier might happen to correspond to a symbol which is about to
** be deactivated!  Typedef symbols are especially vulnerable to this.
**
** Note that this is unlike most other parsing routines which always set up the
** next token after gobbling everything pertinent to their parsing.
** Originally this was to permit CCDECL's funcdef() to properly reset
** the symbol table; this routine could not just call nextoken() after the
** endlsym() because if it was parsing a function body, the terminating
** '}' would end not only the current inner block but also a virtual block
** that enclosed the function parameter definitions.  Ending this virtual
** block at the right level required waiting until control returned to
** CCDECL's funcdef().  This is no longer necessary because ANSI C mandates
** that function parameters have the same scope as if declared at the
** start of the function body's block, and so funcdef() has already set up
** this local symbol block for us.  funstmt() passes the word by setting
** "toplev" TRUE.
*/

static NODE *
compoundstmt(int toplev)
{
    SYMBOL *prevlsym;
    NODE *u, *beg, *n, *nr = NULL;

    struct vlablock_v12 vb;
    struct vlaregion_v12 *saved_region;

    prevlsym = toplev ? NULL	/* At top level, block is already set up */
		: beglsym();	/* else start a new symbol block! */
    saved_region = vlaregion_cur_v12;
    memset(&vb, 0, sizeof(vb));
    vb.parent = vlablock_cur_v12;
    vb.entry = saved_region;
    vlablock_cur_v12 = &vb;

    expect(T_LBRACE);		/* Now get next token after left-brace */

    u = ldecllist();		/* Parse declarations, get list of inits */

    for (beg = n = NULL; token != T_RBRACE && token != T_EOF; n = nr)
	{
	if (isdecl()) {
	    if (!CSTD_HAS(CSTD_C99))
		error("Declarations after statements require C99");
	    nr = ndefl(N_STATEMENT, ldecllist());
	}
	else
	    nr = ndefl(N_STATEMENT, statement());
	if (n != NULL)
	    n->Nright = nr;
	else
	    beg = nr;
	}
    if (u)
	u = ndeflr(N_STATEMENT, u, beg);
    else
	u = beg;		/* No declarations, just code */

    if (vb.mark != NULL) {
        NODE *rst = ndefop(N_VLARST);
        NODE *tail = ndefl(N_STATEMENT, rst);
        rst->Nid = vb.mark;
        if (u == NULL)
            u = tail;
        else {
            NODE *q = u;
            while (q->Nright != NULL) q = q->Nright;
            q->Nright = tail;
        }
    }
    vlaregion_cur_v12 = saved_region;
    vlablock_cur_v12 = vb.parent;

    endlsym(prevlsym);		/* End local sym block - deactivate syms */
				/* Important that this be done BEFORE reading
				** the next token after the right brace!
				*/
    return u;	/* Return result, with right-brace still current token */
}

/* DOSTMT - Parse DO iterative statement
**	[K&R A.9.5]  [H&S 8.6.2]
*/

static NODE *
dostmt(void)
{
    NODE *cond, *stmt;

    nextoken();
    {
    struct vlactl_v12 bc, cc;
    bc.prev = vlabreak_v12; bc.target = vlaregion_cur_v12; vlabreak_v12 = &bc;
    cc.prev = vlacont_v12; cc.target = vlaregion_cur_v12; vlacont_v12 = &cc;
    contlevel++;
    breaklevel++;
    stmt = substatement_v35();
    breaklevel--;
    contlevel--;
    vlabreak_v12 = bc.prev; vlacont_v12 = cc.prev;
    }
    expect(Q_WHILE);
    expect(T_LPAREN);
    cond = exprcntrl();
    expect(T_RPAREN);
    expect(T_SCOLON);
    return ndeflr(Q_DO, cond, stmt);
}

/* WHILESTMT - Parse WHILE iterative statement
**	[K&R A.9.4] [H&S 8.6.1]
*/

static NODE *
whilestmt(void)
{
    NODE *cond, *stmt;

    nextoken();
    expect(T_LPAREN);
    cond = exprcntrl();
    expect(T_RPAREN);
    {
    struct vlactl_v12 bc, cc;
    bc.prev = vlabreak_v12; bc.target = vlaregion_cur_v12; vlabreak_v12 = &bc;
    cc.prev = vlacont_v12; cc.target = vlaregion_cur_v12; vlacont_v12 = &cc;
    breaklevel++;
    contlevel++;
    stmt = substatement_v35();
    breaklevel--;
    contlevel--;
    vlabreak_v12 = bc.prev; vlacont_v12 = cc.prev;
    }
    return ndeflr(Q_WHILE, cond, stmt);
}

static NODE *
vla_transfer_v12(NODE *xfer, SYMBOL *mark, NODE **restorep)
{
    NODE *rst, *tail;
    rst = ndefop(N_VLARST);
    rst->Nid = mark;
    if (restorep != NULL) *restorep = rst;
    tail = ndefl(N_STATEMENT, xfer);
    return ndeflr(N_STATEMENT, rst, tail);
}

/* CONTINUESTMT - Parse CONTINUE statement
**	[H&S 8.8]
*/

static NODE *
continuestmt(void)
{
    if (contlevel == 0)
	error("Continue must be within loop");
    nextoken();
    expect(T_SCOLON);		/* it's followed by a semicolon */
    {
    NODE *n = ndefop(Q_CONTINUE);
    int illegal;
    SYMBOL *m = NULL;
    if (vlacont_v12 != NULL)
        m = vla_cleanupmark_v12(vlaregion_cur_v12, vlacont_v12->target, &illegal);
    return m ? vla_transfer_v12(n, m, NULL) : n;
    }
}

/* BREAKSTMT - Parse BREAK statement
**	[H&S 8.8]
*/

static NODE *
breakstmt(void)
{
    if (breaklevel == 0)
	error("Break must be within loop or switch");
    nextoken();
    expect(T_SCOLON);		/* it's followed by a semicolon */
    {
    NODE *n = ndefop(Q_BREAK);
    int illegal;
    SYMBOL *m = NULL;
    if (vlabreak_v12 != NULL)
        m = vla_cleanupmark_v12(vlaregion_cur_v12, vlabreak_v12->target, &illegal);
    return m ? vla_transfer_v12(n, m, NULL) : n;
    }
}

/* FORSTMT - Parse FOR iterative statement
**	[K&R A.9.6]  [H&S 8.6.3]
*/

static NODE *
forstmt(void)
{
    NODE *preamble, *e1, *e2, *e3, *s;

    nextoken();
    e1 = e2 = e3 = NULL;
    expect(T_LPAREN);
    if (token != T_SCOLON)		/* Get initialization expr if one */
	{
	if (isdecl()) {
	    if (!CSTD_HAS(CSTD_C99))
		error("Declaration in for initializer requires C99");
	    e1 = ldecllist();
	}
	else
	    {
	    e1 = ediscifok(evalifok(expression()));
	    expect(T_SCOLON);
	    }
	}
    else
	expect(T_SCOLON);
    if (token != T_SCOLON)		/* Get control expr if one */
	e2 = exprcntrl();
    expect(T_SCOLON);
    if (token != T_RPAREN)		/* Get incrementation expr if one */
	e3 = ediscifok(evalifok(expression()));
    expect(T_RPAREN);
    {
    struct vlactl_v12 bc, cc;
    bc.prev = vlabreak_v12; bc.target = vlaregion_cur_v12; vlabreak_v12 = &bc;
    cc.prev = vlacont_v12; cc.target = vlaregion_cur_v12; vlacont_v12 = &cc;
    contlevel++;
    breaklevel++;
    s = substatement_v35();
    breaklevel--;
    contlevel--;
    vlabreak_v12 = bc.prev; vlacont_v12 = cc.prev;
    }
    preamble = ndeflr(N_NODE, e1, e2);
    preamble = ndeflr(N_NODE, preamble, ndefl(N_NODE, e3));
    return ndeflr(Q_FOR, preamble, s);
}

/* IFSTMT - Parse IF conditional statement
**	[K&R A.9.3] [H&S 8.5]
*/
static NODE *
ifstmt(void)
{
    NODE *cond, *then, *elsec;

    nextoken();
    expect(T_LPAREN);
    cond = exprcntrl();
    expect(T_RPAREN);
    then = substatement_v35();
    if (token == T_ELSE)
	{
	nextoken();
	elsec = substatement_v35();
	}
    else
	elsec = NULL;

    return ndeflr(Q_IF, cond, ndeflr(N_NODE, then, elsec));
}

/* ----------------------------------------- */
/*	goto statement  Ref.[1]  A.9.11      */
/* ----------------------------------------- */

static NODE *
gotostmt(void)
{
    NODE *n;
    SYMBOL *s;

    nextoken();
    if (token == Q_MPLY)		/* goto *expr; (computed goto) */
	{
	nextoken();
	n = ndefop(Q_GOTO);
	n->Nleft = convcast(voidptrtype, expression());
	expect(T_SCOLON);
        vlacomputedgoto_v12 = 1;
	return n;
	}
    s = csymbol;
    expect(Q_IDENT);			/* goto lab */
    n = ndefop(Q_GOTO);
    n->Nxfsym = plabel(s, 0);
    {
    NODE *rst, *wrap;
    wrap = vla_transfer_v12(n, NULL, &rst);
    vla_gotoref_v12(rst, n->Nxfsym);
    expect(T_SCOLON);			/* goto lab; */
    return wrap;
    }
}


/* PLABEL - Handle label identifier
*/
static SYMBOL *
plabel(struct symbol * osym, int defp)
{
    SYMBOL *sym;

    if (osym == NULL)
	return 0;		/* already lost, don't barf twice */

    if ((sym = symflabel(osym)) != NULL) /* See if this is a label sym */
	{
	if (osym->Sclass == SC_UNDEF)	/* Yes!  If original was undefined */
	    freesym(osym);		/* then flush it */
	}
    else				/* No existing label sym, make one */
	{
	sym = symqcreat(osym);		/* Make new local sym from this one */
	sym->Sflags |= SF_LABEL;	/* Now mark as a label sym! */
	sym->Sclass = SC_ULABEL;
	sym->Ssym = newlabel();		/* give it a real label number */
	if (!defp)			/* If not defining the label, */
	    sym->Srefs++;		/* then this is a reference */
	}

    if (defp)
	{
	if (sym->Sclass == SC_LABEL)	/* previously defined? */
	    error("Label %S already defined", sym);
	else
	    sym->Sclass = SC_LABEL;	/* if being defined, remember so */
	}
    return sym->Ssym;			/* return the label symbol */
}

/* SWITCHSTMT - Parse SWITCH statement
**	[K&R A.9.7]  [H&S 8.7]
*/

static NODE *
switchstmt(void)
{
    NODE *cond, *stmt, *n;
    struct sw savesw;		/* Saved state of case stmt collection */

    nextoken();
    expect(T_LPAREN);
    cond = expression();
    expect(T_RPAREN);

    /* Must fix up this check to reflect what we are capable of compiling.
    ** Aggregate, pointer and floating-point types are not allowed.
    ** Perhaps this could be set in the runtime table.
    */
    if (!tisinteg(cond->Ntype))
	{
	error("Switch expression must be of integral type");
	cond = ndeficonst(0);
	}
    else				/* Apply usual unary conversions */
	cond = evalifok(convunary(cond));

    {
    struct vlactl_v12 bc, cc;
    bc.prev = vlabreak_v12;
    bc.target = vlaregion_cur_v12;
    vlabreak_v12 = &bc;
    cc.prev = vlacase_v13;
    cc.target = vlaregion_cur_v12;
    vlacase_v13 = &cc;
    caselevel++;
    breaklevel++;
    savesw = sw;			/* Save current level's variables */
    sw.swdefault = sw.swcases = sw.swtail = NULL;
    sw.swcount = 0;			/* No case stmts seen yet */
    sw.swrange = (unsigned INT) ~0;			/* Range is all bits for now */ // FW KCC-NT
    if (cond->Nop == Q_ANDT)		/* but check for const AND */
	{
	if (cond->Nleft->Nop == N_ICONST)
	    sw.swrange &= cond->Nleft->Niconst;
	if (cond->Nright->Nop == N_ICONST)
	    sw.swrange &= cond->Nright->Niconst;
	}

    stmt = substatement_v35();

    caselevel--;
    breaklevel--;
    vlacase_v13 = cc.prev;
    vlabreak_v12 = bc.prev;
    }

    n = ndeflr(Q_SWITCH, cond, stmt);
    if (sw.swdefault)		/* Put default at start of list, */
	{
	sw.swdefault->Nright = sw.swcases;
	n->Nxswlist = sw.swdefault;
	}
    else
	n->Nxswlist = sw.swcases;	/* and point to head of result */
    sw = savesw;		/* Restore vars for previous level */
    return n;
}

/* VLA_CASECHECK_V13 - A switch dispatch reaches a case/default label
** directly from the switch entry.  Reject labels that would therefore enter
** the lifetime of a VLA declaration skipped by that dispatch.
*/
static void
vla_casecheck_v13(void)
{
    int illegal;

    if (vlacase_v13 == NULL)
        return;
    (void)vla_cleanupmark_v12(vlacase_v13->target,
                              vlaregion_cur_v12, &illegal);
    if (illegal)
        error("Switch label enters scope of variable length array");
}

/* CASESTMT - Parse CASE labeled statement
**	[K&R A.9.7]  [H&S 8.7]
*/

static NODE *
casestmt(void)
{
    NODE *n, *this, *old;

    nextoken();
    n = exprconst();		/* parse constant expr for this case */
    if (caselevel == 0)	/* make sure in switch stmt */
	{
	error("Case label outside switch statement");	/* nope */
	n = NULL;			/* disable further checks */
	}
    else
        vla_casecheck_v13();
    this = ndefop(Q_CASE);

    /* Need to fix up the case constant-expression value further.
    ** It must be a constant expression and of the same type as the
    ** switch control-expression.  We fold in case convunary produces a cast.
    */
    if (n != NULL)
	n = evalexpr(convunary(n));

    /*
    ** Perform various checks on the new case value.
    **
    ** If it's NULL, then there was some error that's already been reported.
    ** Otherwise, it must be a constant, and one that hasn't been seen before
    ** in this switch().  We also make sure that, if the value being tested
    ** is a bitwise AND with a constant, the case value can happen as a result.
    */
    if (n == NULL)
	;			/* already complained, don't redo */
    else if (n->Nop != N_ICONST)
	error("Case label must be integral constant expr");
    else				/* Yes, can perform further checks */
	{
	for (old = sw.swcases; old != NULL; old = old->Nright) /* go through */
	    if (old->Nxfint == n->Niconst)	/* checking for same value */
		{
		error("Switch statement has duplicate case labels: %ld",
			(INT) n->Niconst);	/* complain if duplicate */
		break;			/* but only complain once */
		}
	if (old == NULL)		/* do this unless it was a dup */
	    {
	    if ((n->Niconst & (INT) sw.swrange) != n->Niconst) /* check range */
		advise("Case label outside range of AND in switch -- %ld",
			(INT) n->Niconst);
	    this->Nxfint = n->Niconst;	/* now safe to set case value */
	    if (sw.swtail)		/* add to list of known cases */
		sw.swtail->Nright = this;
	    else
		sw.swcases = this;
	    sw.swtail = this;

	    if (++sw.swcount > MAXCASE)	/* Bump count of known cases */
		error("Too many case statements (%d; max is %d)",
			sw.swcount, MAXCASE);
	    }
	}

    /* checked value and set in list of cases, parse rest of case statement */
    expect (T_COLON);			/* colon comes after expression */
    this->Nleft = labelbody_v61e();	/* only parse after setting swcases */
    return this;			/* return with whole of case stmt */
}

/* DEFAULTSTMT - Parse DEFAULT labeled statement
**	[K&R A.9.7] [H&S 8.7]
*/

static NODE *
defaultstmt(void)
{
    NODE *n;

    nextoken();
    if (caselevel == 0)
	error("Case label outside switch statement");
    else {
        vla_casecheck_v13();
        if (sw.swdefault != NULL)	/* Err if already have default stmt */
            error("Switch statement has multiple \"default\" labels");
    }

    expect(T_COLON);
    sw.swdefault = n = ndefop(Q_DEFAULT);
    n->Nleft = labelbody_v61e();
    return n;
}

/* RETURNSTMT - Parse RETURN statement
**	[K&R A.9.10]  [H&S 8.9 and 9.8]
*/

static NODE *
returnstmt(void)
{
    NODE *e, *nreg;
    TYPE *t;

    if (curfn->Sflags & SF_NORETURN)
        warn("return statement in noreturn function");

    t = curfn->Stype->Tsubt;		/* Get type of function return val */
    if (nextoken() == T_SCOLON)
	{
	/* No return value.  Should check to see whether return type is
	** specified for function and give warning if so.
	** Not error, for backwards compatibility.  See H&S 9.8.
	*/
	e = NULL;
	if (t->Tspec != TS_VOID && t->Tspec != TS_INT)
	    warn("No return value for value-returning function");
	}
    else
	{
	/* Parse expression, apply assignment conversions, and optimize */
	if (t->Tspec != TS_VOID)
	    e = evalifok(convasgn(t, expression()));
	else
	    {
	    NODE *side = expression();
	    if (!clevkcc)
	        error("Return expression illegal in function returning void");
	    else {
	        /* GNU compatibility: a value expression in a void return
	        ** is diagnosed but evaluated only for its side effects. */
	        if (side->Ntype->Tspec != TS_VOID)
	            warn("Return value discarded in void function");
	        e = ediscifok(evalifok(convcast(voidtype, side)));
	        expect(T_SCOLON);
	        nreg = ndefop(Q_RETURN);
	        nreg->Nreg = _reg_count;
	        return ndeflr(N_STATEMENT, e, ndefl(N_STATEMENT, nreg));
	    }
	    e = NULL;
	    }
	}
    expect(T_SCOLON);

    nreg = ndeflr(Q_RETURN, (NODE *)NULL, e);
    nreg->Nreg = _reg_count;
    return nreg;
}

/* EXPRSTMT - Expression statement
**	[H&S 8.2]
**	The result value of the expression will be thrown away, so
** some optimization can be attempted by flushing anything that has no
** side effects.  This is performed by evaldiscard().
*/
static NODE *
exprstmt(void)
{
    NODE *n;
    n = ediscifok(evalifok(expression()));	/* Parse expr list */
    expect(T_SCOLON);				/* followed by semicolon */
    return n;
}

#if 0
/*
			EXPRESSION PARSER

Here is some information about how the expression parser works.  It is
not complete nor guaranteed to be correct.  See the INTERN.DOC file for
a better overview.

About NF_STKREF and
stackrefs:
The global "stackrefs" is used only to decide whether some
optimizations (in CCCSE and CCOPT) should be attempted.  If non-zero,
they aren't.  The flag NF_STKREF is only used here in CCSTMT for
the sole purpose of incrementing or decrementing "stackrefs".
The meaning of this variable appears to be "number of stack-address
values floating around the function".  If an expression such as
"&foo" is used in the function, and foo is an auto var, then the
code generator/optimizer has to be avoid doing things which would
wipe out the part of the stack that the address references, since
there is no way to tell what parts of the local-variable stack area are
actually being used once such an address value is created.
	The NF_STKREF flag appears to only be set (and stackrefs bumped)
    for N_ADDR nodes (i.e. the & address operator)
	.  Thus stackrefs would
	simply amount to a count of the number of N_ADDRs in the function which
	have an auto operand.  However, there are a few situations where an
	& address value is used immediately and then thrown away.  These places
	test their operands for the NF_STKREF flag, and if it exists then they
	decrement stackrefs.  These places appear to
be:
	(1) operands to && and ||
	(2) The * indirection operator eg "*(&foo)"
	(3) Some kinds of array refs (where the * op is implicitly used)
	(4) The -> struct member operator, eg "(&foo)->"

There is probably no reason why the stackrefs variable could not be computed
after the parse tree was finished, rather than doing it during parsing.
It is better to err on the side of bumping it up than down since the worst
that will happen if the count is too high is that some optimizations will
not be done.

*/
#endif

/* This page contains functions which provide an interface between
** the statement parsing routines and the expression parsing routines.
*/

/* EXPRCNTRL - Parse a statement control expression
**	(for IF, WHILE, DO, FOR) [H&S 8.1.2]
**	Checks the parsed <expr> for validity as a logical or control expr
**	and returns a node pointer.
*/
static NODE *
exprcntrl(void)
{
		NODE *e;
		e = expression();			/* Parse expression */


		switch (e->Nop)
		    {
		    case Q_ASGN:
		    case Q_ASPLUS:
		    case Q_ASMINUS:
		    case Q_ASMPLY:
		    case Q_ASDIV:
		    case Q_ASMOD:
		    case Q_ASRSH:
		    case Q_ASLSH:
		    case Q_ASAND:
		    case Q_ASXOR:
		    case Q_ASOR:
			warn("Assignment in control expression instead of equality");
		    default:
			break;
		    }

		if (!tisscalar(e->Ntype))
		    {
		    error("Control expression must be scalar type");
		    return ndeficonst(0);
		    }
		return evalifok(e);
}

/* PCONST - parse for a constant integral expression
**
** Optimization is always enabled for constant parsing, since we
** need to be able to fully resolve all constant arithmetic ops and
** the like.
*/
INT
pconst(void)
{
    NODE *e;

    e = exprconst();		/* Get fully optimized expression */
    if (e->Nop != N_ICONST)
	{
	error("Integral constant expected");
	return 0;
	}
    return e->Niconst;
}

/* EXPRCONST - Parse for a "constant" expression.
**	This basically just means always evaluating the parse result.
**	This also enforces the restriction that comma and assignment ops
**	are not parsed.
*/
NODE *
exprconst(void)
{
    NODE *e;
    int saved = constexpr;

    constexpr = 1;
    e = evalexpr(condexpr());	/* Get fully optimized expression */
    constexpr = saved;
    return e;
}


/* EVALIFOK(e) - Optimize and evaluate an expression if OK.
**	Unless optimization is turned off, this should be called
**	to crunch a parsed expression.
*/
static NODE *
evalifok(struct node * e)
{
    return (optpar ? evalexpr(e) : e);
}
static NODE *
ediscifok(struct node * e)
{
    if (optpar)
	return evaldiscard(e);
    if (e)
	e->Nflag |= NF_DISCARD;		/* just set flag for top-level node */
    return e;
}

/*
** EXPRESSION - Parse expression.
**	[H&S 7.2.1, 7.9]
**
**	<expr> ::= <comma-expr>		(lowest precedence = 1)
**		| <no-comma-expr>	(higher precedence)
**
**	<comma-expr> ::= <expr> ',' <expr>
**
**	<no-comma-expr> ::= <assignment-expr>	(precedence = 2)
**			| <conditional-expr>	(ternary, prec = 3)
**			| <logical-expr>
**			| <binary-expr>
**			| <unary-expr>
**			| <primary-expr>
*/

/*
** Parse <expr> - either a <no-comma-expr> or a <comma-expr> (expression list)
** Ref. [1] A.7.1
*/

static NODE *
expression(void)
{
    NODE *s, *e;

    e = asgnexpr();			/* Get first expression */
    if (token != T_COMMA)
	return e;	/* if no comma, that's it */

    /*
    ** We have an expression followed by a comma, parse the whole list.
    ** Note array/function conversions are applied in this context.
    **
    ** We terminate it with a NULL (as with LISP lists) to distinguish
    ** ((1, 2), 3) from (1, 2, 3).
    ** The type of the last expression becomes the result type.
    */

    if (constexpr)
	error("Comma operator in constant expression");

    s = NULL;				/* start with chain empty, expr in t */
    while (1)				/* until we break out with return */
	{
	e = convarrfn(e);
	s = ndef(N_EXPRLIST, e->Ntype, 0, s, e); /* chain expr */
	if (token != T_COMMA)		/* If no comma, that's it */
	    break;	/* return s */
	/* Set flag to indicate that 1st operand of comma expression can
	** have its value discarded.  This gets set for both the list
	** structure node (N_EXPRLIST) and the expression itself.
	*/
	if ((s->Nright = ediscifok(e)) == NULL)	/* If expr flushed, */
	    {
	    s = s->Nleft;			/* forget structure too. */
	    }
	else
	    s->Nflag |= NF_DISCARD;		/* Else just add flag */

	nextoken();			/* pass over comma */
	e = asgnexpr();			/* parse another expression */
	}
    return s;
}

/*
** ASGNEXPR - Parse assignment expression
** Ref. [1] A.9.1
**	[H&S 7.2.1]
**
**	<assignment-expr> ::= <conditional-expr>
**			  ::= <unary-expr> <asop> <assignment-expr>
**
**	<asop> ::= one of:
**			= += -= *= /= %= <<= >>= &= ^= |=
*/

NODE *
asgnexpr(void)
{
    NODE *l, *r, *b;
    TYPE *restype;
    int op;

    b = condexpr();			/* parse lower priority part of expr */
    if (tok[token].tktype == TKTY_ASOP) /* if we now have an assignment op */
	{
	if (constexpr)
	    error("Assignment op in constant expression");

        if (clevkcc && (b->Nop != Q_QUERY || (b->Nflag & NF_INPARENS)))
            b = querylvalue(b);
	/* See if left operand is a modifiable lvalue */
	if (!(b->Nflag & NF_LVALUE))	/* make sure can asgn to left side */
	    /* Nope, check for common mistake of (c ? t : f = x) */
	    {
	    if (b->Nop == Q_QUERY && !(b->Nflag & NF_INPARENS))
		advise("= in 3rd operand of (?:) has lower precedence -- use parentheses");
	    error("Lvalue required as left operand of assignment");
	    }
	else if (tisconst(b->Ntype) || tisstructiconst(b->Ntype))
	    error("Left operand of assignment must be modifiable");
	else if (b->Ntype->Tspec == TS_ARRAY)
	    error("Left operand of assignment cannot be array");
	else if (sizetype(b->Ntype) == 0)
	    error("Left operand of assignment cannot be incomplete type");

	op = token;			/* get the assignment op */
	nextoken();			/* and move on in the token world */
	r = asgnexpr();			/* parse right side of assignment */

	l = b;				/* Save ptr to left-hand side */

        if (op == Q_ASGN && l->Ntype->Tspec == TS_PTR
          && r->Ntype->Tspec == TS_ARRAY)
            r = convarrfn(r);

	if (l->Nop == Q_IDENT)
	    l->Nid->Sinit = 1;		/* Set flag to show initialization */

        /* Preserve a representation-polymorphic function-boundary pointer
        ** in an automatic local without changing its raw pointer word.
        */
        if (op == Q_ASGN && tismaybitptr(r->Ntype)
          && !tismaybitptr(l->Ntype))
            {
            if (l->Nop == Q_IDENT && l->Ntype->Tspec == TS_PTR
              && l->Ntype->Tsubt != NULL && r->Ntype->Tsubt != NULL
              && cmputype(l->Ntype->Tsubt, r->Ntype->Tsubt)
              && (l->Nid->Sclass == SC_AUTO || l->Nid->Sclass == SC_RAUTO
                  || l->Nid->Sclass == SC_ISTATIC
                  || l->Nid->Sclass == SC_INTDEF
                  || l->Nid->Sclass == SC_INLINK))
                {
                TYPE *mt = findctype(TS_PTR,
                                     l->Ntype->Tflag | TF_MAYBITPTR,
                                     l->Ntype->Tsize, l->Ntype->Tsubt);
                l->Ntype = mt;
                l->Nid->Stype = mt;
                }
            }

        /* A known S=1 logical pointer can safely be stored in a local
        ** void pointer without changing its raw pointer word.  Preserve the
        ** representation flag so a later explicit cast can recover it.
        ** TF_MAYBITPTR is deliberately excluded: a native runtime value
        ** would lose the element-width information required to reinterpret
        ** the pointer safely after passing through void *.
        */
        if (op == Q_ASGN && l->Nop == Q_IDENT
          && tisbitptr(r->Ntype) && !tisbitptr(l->Ntype)
          && l->Ntype->Tspec == TS_PTR
          && l->Ntype->Tsubt != NULL && r->Ntype->Tsubt != NULL
          && l->Ntype->Tsubt->Tspec == TS_VOID
          && (l->Nid->Sclass == SC_AUTO || l->Nid->Sclass == SC_RAUTO
              || l->Nid->Sclass == SC_ISTATIC
              || l->Nid->Sclass == SC_INTDEF
              || l->Nid->Sclass == SC_INLINK))
            {
            TYPE *bt = findctype(TS_PTR,
                                 l->Ntype->Tflag | TF_PACKEDPTR | TF_BITPTR,
                                 l->Ntype->Tsize, l->Ntype->Tsubt);
            l->Ntype = bt;
            l->Nid->Stype = bt;
            }

        /* Keep an S=1 logical packed pointer through assignment to an
        ** automatic local pointer.  The symbol type is promoted so later
        ** references in this function retain the representation.
        */
        if (op == Q_ASGN && l->Nop == Q_IDENT
          && tisbitptr(r->Ntype) && !tisbitptr(l->Ntype)
          && l->Ntype->Tspec == TS_PTR
          && l->Ntype->Tsubt != NULL && r->Ntype->Tsubt != NULL
          && cmputype(l->Ntype->Tsubt, r->Ntype->Tsubt)
          && (l->Nid->Sclass == SC_AUTO || l->Nid->Sclass == SC_RAUTO
              || l->Nid->Sclass == SC_ISTATIC
              || l->Nid->Sclass == SC_INTDEF
              || l->Nid->Sclass == SC_INLINK))
            {
            TYPE *bt = findctype(TS_PTR,
                                 l->Ntype->Tflag | TF_PACKEDPTR | TF_BITPTR,
                                 l->Ntype->Tsize, l->Ntype->Tsubt);
            l->Ntype = bt;
            l->Nid->Stype = bt;
            }

	restype = l->Ntype;		/* Remember what result type shd be */
	b = ndef(op, restype, 0, l, r);	/* Set up operator node */

	switch (op)
	    {
	    case Q_ASPLUS:			/* +=	*/
	    case Q_ASMINUS:			/* -=	*/
	    /* Left op can be scalar type (arith, pointer, enum) but if
	    ** pointer or enum then right op must be integral.
	    */
		if (!tisscalar(l->Ntype))
		    {
		    error("Left operand must have scalar type");
		    return ndeficonst(0);
		    }
		if (!tisarith(l->Ntype))	/* Pointer or enum? */
		    {
		    if (!tisinteg(r->Ntype))
			{
			error("Right operand must have integral type");
			return ndeficonst(0);
			}
		    b = chkadd(op == Q_ASPLUS ? Q_PLUS : Q_MINUS, b);
		    }
		else if (!tisarith(r->Ntype))
		    {
		    error("Right operand must have arithmetic type");
		    return ndeficonst(0);
		    }
		else
		    b = convbinary(b);		/* Normal binary conversions */
		break;

	    case Q_ASMPLY:			/* *=	*/
	    case Q_ASDIV:			/* /=	*/
		if (!tisarith(l->Ntype) || !tisarith(r->Ntype))
		    {
		    error("Operands must have arithmetic type");
		    return ndeficonst(0);
		    }
		b = convbinary(b);		/* Apply binary convs */
		break;

	    case Q_ASMOD:			/* %=	*/
	    case Q_ASRSH:			/* >>=	*/
	    case Q_ASLSH:			/* <<=	*/
	    case Q_ASAND:			/* &=	*/
	    case Q_ASXOR:			/* ^=	*/
	    case Q_ASOR:			/* |=	*/
		if (!tisinteg(l->Ntype) || !tisinteg(r->Ntype))
		    {
		    error("Operands must have integral type");
		    return ndeficonst(0);
		    }
		b = convbinary(b);		/* Apply binary convs */
		break;

	    case Q_ASGN:			/* =  Simple assignment */
		b->Nright = convasgn(restype, r);
		break;

	    default:
		int_error("asgnexpr: bad asop %Q", op);
		return ndeficonst(0);
	    }

	/* Now see whether an additional type conversion needs to be
	** specified when assigning the result to the left operand.
	** This is a little bit inefficient but permits code sharing.
	*/
	b->Nascast = CAST_NONE;		/* Default is no conversion */
	if (b->Ntype != restype)	/* If type isn't what it should be, */
	    {
	    b = convasgn(restype, b);	/* then apply assignment convs */
	    if (b->Nop == N_CAST)		/* If a cast was done, */
		{
		b->Nleft->Nascast = b->Ncast;	/* remember cast op type */
		b = b->Nleft;		/* and remove the cast operator. */
		b->Ntype = restype;	/* and force type to that desired. */
		}
	    }
	}
    return b;
}

/* CONDEXPR - Parse conditional expression (ternary)
**	[H&S 7.7]
**		<cond-expr> ::= <binary-expr> '?' <expr> ':' <cond-expr>
**
** One of the following must apply:
**	Both operands have arithmetic type
**	Both have compatible struct or union type
**	Both have void type
**	Both are pointers to {un}qualified versions of compatible types
**	One is a pointer and the other is a null ptr constant
**	One is a pointer and the other is a ptr to {un}qualified (void).
*/

/* Parser-only marker on the N_NODE pair of an omitted conditional.
** The existing saved-value assignment retains the original operand. */
#define QUERY_OMITTED_V60U 0100

static NODE *
condexpr(void)
{
    NODE *c, *n;
    int omitted = 0;

    c = binary(1);		/* Should check out this precedence */
    if (token != Q_QUERY)
	return c;		/* Not a conditional expression */

    /* Conditional expression, have the conditional.  Check it. */
    nextoken();
    if (clevkcc && token == T_COLON)
        c = convunary(c);
    if (!tisscalar(c->Ntype))
	{
	error("First operand of (?:) must have scalar type");
	c = ndeficonst(0);
	}

    /* GNU a ?: b uses the value of a, evaluated just once. Reuse
    ** the ordinary conditional machinery; keep the saved value in an
    ** automatic object only when it is not already a literal constant.
    ** The assignment itself supplies the controlling expression. */
    if (clevkcc && token == T_COLON) {
        if (optpar || constexpr || constprobe_depth)
            c = evalexpr(c);
        if (c->Nop == N_ICONST || c->Nop == N_FCONST
          || c->Nop == N_PCONST || c->Nop == N_ACONST) {
            n = ndeft(c->Nop, c->Ntype);
            *n = *c;
        } else if (lsymhead != NULL) {
            static unsigned int serial;
            char name[24];
            SYMBOL *tmp;
            NODE *id;

            stmtintname(name, "query", ++serial);
            tmp = defauto(name, c->Ntype);
            id = ndefident(tmp);
            id->Nflag |= NF_LVALUE;
            c = ndef(Q_ASGN, c->Ntype, 0, id, c);
            n = ndefident(tmp);
            omitted = QUERY_OMITTED_V60U;
        } else {
            error("Nonconstant omitted conditional operand at file scope");
            n = ndeficonst(0);
        }
    } else {
        n = expression();
        if (n->Nop == N_EXPRLIST && !(n->Nflag & NF_INPARENS))
            advise("Comma inside (?:) has lower precedence -- use parentheses");
    }
    expect(T_COLON);

    /* Now get "false" expression, bind together */
    n = ndeflr(N_NODE, n, condexpr());
    n->Nflag |= omitted;

    /* Now fix up types.  Things are REAL hairy for this operator.
    */
    n = convbinary(n);		/* First apply binary conversions. */
    if (n->Nleft->Ntype == n->Nright->Ntype)	/* Types OK? */
	n->Ntype = n->Nleft->Ntype;		/* Yep, use that type */
    else
	{
	if ((n->Ntype = convternaryt(n)) == NULL) /* Try pointer hackery */
	    /* Failed.  Maybe later do more checking and just warn instead if
	    ** it is possible to do an implicit conversion -- but to
	    ** which type, left-hand or right-hand??
	    */
	    {
	    error("Operands of (?:) have incompatible types");
	    n->Ntype = n->Nleft->Ntype;		/* Use type of left */
	    n->Nleft = n->Nright = ndeficonst(0);
	    }
	}

    return ndef(Q_QUERY, n->Ntype, 0, c, n);
}

/* BINARY - Parse binary (or logical) expression
**	Ref.[1] A.18.1
**	[H&S 7.5, 7.6]
**
**		<binary-expr> ::=  <cast-expr> {<op> <binary-expr>}
**
** where <op> is one of:
**				Optypes	Convs	Result	Lvalue
**	Multiplicative:	* /	arith	bin	cvops	no
**			%	integ	bin	cvops	no
**	Additive:	+ -	*	bin	*	no
**	Shift:		<< >>	integ	un,sep	cvlftop	no
**	Inequality:  < <= > >=	*	bin	int(0/1) no
**	Equality:	== !=	*	bin	int(0/1) no
**	Bitwise:	& | ^	integ	bin	cvops	no
** and <logical-op> is:
**	Logical:	&& ||	scalar	*	int(0/1) no
*/

static NODE *
binary(int prec)
{
    int nprec, op, typ, function_eq;
    NODE *lx, *rx, *bx;	/* Left, right, and binary expressions */

    lx = castexpr();	/* First get a left-hand <cast-expr> expression */

    /* Then, if a binary operator follows it, handle the binary expression */
    while ((typ = tok[token].tktype) == TKTY_BINOP || typ == TKTY_BOOLOP)
	{
	if ((nprec = tok[token].tkprec) <= prec)
	    break;		/* New op has lower prec than current, stop */
	op = token;		/* Save op */
	function_eq = -1;
	nextoken();
	rx = binary(nprec);	/* Now get right-hand side of expression */

	bx = ndef(op, voidtype, 0, lx, rx);	/* No type, must set */
	switch (op)
	    {
	    default:
		int_error("binary: illegal op %Q", op);
		return ndeficonst(0);

	    case Q_LAND:	/* && Logical AND */
	    case Q_LOR:		/* || Logical OR */
		/* Check to ensure operands are scalar */
		lx = convarrfn(lx);	/* Apply array/funct convs */
		rx = convarrfn(rx);
		if (!tisscalar(lx->Ntype) || !tisscalar(rx->Ntype))
		    {
		    error("Operands of && or || must have scalar type");
		    lx = ndeficonst(0);
		    continue;	/* Skip rest of stuff, restart loop */
		    }
		/* Technically no further conversions are required.
		** However, it makes life easier for the code generation if
		** it only has to deal with full integers.
		** If the code generation is beefed up then these two calls
		** can be removed.
		*/
		bx->Nleft = convunary(lx);	/* Apply promotions if any */
		bx->Nright = convunary(rx);
		bx->Ntype = inttype;
		break;

	    case Q_EQUAL:
	    case Q_NEQ:
		/* Operands must have same type, and must be one of
		** arith, pointer, or enum (i.e. scalar)
		** EXCEPT for case where one is ptr and other is 0.
		** ANSI also allows comparing any ptr to a (void *) ptr.
		*/

	    case Q_LEQ:
	    case Q_GEQ:
	    case Q_LESS:
	    case Q_GREAT:
		/* Operands must have same type, and must be one of
		** arith, pointer, or enum (i.e. scalar)
		*/
		bx = convbinary(bx);		/* Apply binary convs */
		if (op == Q_EQUAL || op == Q_NEQ)
		    {
		    bx = convnullcomb(bx);	/* Also check ptr + null */
		    bx = convvoidptr(bx);	/* Also check ptr + void* */
		    }
		if (!tisscalar(bx->Ntype))
		    {
		    error("Operands of comparison must have scalar type");
		    lx = ndeficonst(0);
		    continue;
		    }
		/* If types not now same, this is only okay if both are
		** pointers to compatible unqualified types.
		*/
		if (bx->Nleft->Ntype != bx->Nright->Ntype	/* Not same? */
		  && ( bx->Nleft->Ntype->Tspec == TS_PTR	/* L ptr? */
		    && bx->Nright->Ntype->Tspec == TS_PTR	/* R ptr? */
		    && !cmputype(bx->Nleft->Ntype->Tsubt,	/* Compat? */
				bx->Nright->Ntype->Tsubt)))
		    {
		    error("Operands of comparison must have same type");
		    lx = ndeficonst(0);
		    continue;
		    }
		bx->Ntype = inttype;	/* OK, type of result is always int */
		/* Two occurrences of the same function designator name the
		** same function address.  The implicit function-to-pointer
		** conversion is value preserving, so no runtime comparison
		** (or reference to the function body) is required.  Evaluate
		** this identity even in -n mode: it is a language semantic,
		** not an optional optimizer heuristic.
		*/
		if ((op == Q_EQUAL || op == Q_NEQ)
		  && bx->Nleft->Nop == Q_IDENT
		  && bx->Nright->Nop == Q_IDENT
		  && bx->Nleft->Nid != NULL
		  && bx->Nleft->Nid == bx->Nright->Nid
		  && bx->Nleft->Nid->Stype->Tspec == TS_FUNCT)
		    function_eq = (op == Q_EQUAL);
		break;

	    case Q_MPLY:
	    case Q_DIV:
		bx = convbinary(bx);	/* Apply usual binary convs */
		if (!tisarith(bx->Ntype)
			|| bx->Nleft->Ntype != bx->Nright->Ntype)
		    {
		    error("Mult/div operands must have arithmetic type");
		    lx = ndeficonst(0);
		    continue;
		    }
		break;

	    case Q_MOD:
		bx = convbinary(bx);	/* Apply usual binary convs */
		if (!tisinteg(bx->Ntype)
			|| bx->Nleft->Ntype != bx->Nright->Ntype)
		    {
		    error("Remainder operands must have integral type");
		    lx = ndeficonst(0);
		    continue;
		    }
		break;

	    case Q_PLUS:
	    case Q_MINUS:
		bx = chkadd(op, bx);		/* Do heavy checking */
		break;

	    case Q_LSHFT:
	    case Q_RSHFT:
		/* Not the usual binary conversions!! */
		bx->Nleft = convunary(lx);
		bx->Nright = convunary(rx);
		if (!tisinteg(bx->Nleft->Ntype)
			|| !tisinteg(bx->Nright->Ntype))
		    {
		    error("Shift operands must have integral type");
		    lx = ndeficonst(0);
		    continue;
		    }
		bx->Ntype = bx->Nleft->Ntype;	/* Type is whatever left is */
		break;

	    case Q_ANDT:
	    case Q_XORT:
	    case Q_OR:
		bx = convbinary(bx);
		if (!tisinteg(bx->Ntype)
			|| bx->Nleft->Ntype != bx->Nright->Ntype)
		    {
		    error("Bitwise operands must have integral type");
		    lx = ndeficonst(0);
		    continue;
		    }
		break;		/* Type already set up OK */
	    }

	lx = bx->Nleft;		/* For more convenient checking below */
	rx = bx->Nright;
	if (lx->Ntype->Tspec == TS_VOID || rx->Ntype->Tspec == TS_VOID)
	    {
	    error("Binary operand cannot have void type");
	    lx->Ntype = rx->Ntype = bx->Ntype = inttype;
	    }
	if (typ == TKTY_BOOLOP)	/* stack is safe from comparisons */
	    {
	    if (lx->Nflag & NF_STKREF)
		stackrefs--;
	    if (rx->Nflag & NF_STKREF)
		stackrefs--;
	    bx->Nflag |= NF_WASCOMP;	/* remember comparison */
	    }
	if ((bx->Nop == Q_ANDT || bx->Nop == Q_OR) &&
	    (((lx->Nflag & NF_WASCOMP) && !(lx->Nflag & NF_INPARENS)) ||
	     ((rx->Nflag & NF_WASCOMP) && !(rx->Nflag & NF_INPARENS))))
			/* likely lossage with & precedence */
	    advise("Bitwise operation on result of comparison -- use parentheses");

	/* Perform semantic identity folding only *after* the generic binary
	** validation above has consumed both operands.  Replacing bx too
	** early would leave NULL children for its final type/flag checks.
	*/
	if (function_eq >= 0)
	    bx = ndeficonst(function_eq);
	lx = bx;		/* Binary expr becomes new left-hand operand */
	}
    return lx;
}

/* CASTEXPR and UNARY - Parse cast and unary expressions
**
**	[H&S 7.4]  Note that the BNF in the text of H&S 7.4 is faulty.
** The following revised BNF corresponds to the LALR(1) grammar in Appendix C,
** and should be correct.  Note in particular:
**	(1) All unary operators have equal precedence, except for the
** postfix operators (which have a special BNF definition).
**	(2) A special check is made in the code for the case of
** "sizeof(<type-name>)" in order to parse it on the spot and remove
** a possible ambiguity (referred to by H&S 7.4.2).  This is not reflected
** in the BNF, although H&S App. C deals with it by moving the syntax to
** primary-expression level.
**
**	<unary-expr> ::= <cast-expr>
**			| <prefix-expr>
**
**	<cast-expr> ::=  '(' <type-name> ')' <unary-expr>
**
**	<prefix-expr> ::= <postfix-expr>
**			| <sizeof-expr>
**			| '-' <unary-expr>	(unary minus)
**			| '!' <unary-expr>	(logical negation)
**			| '~' <unary-expr>	(bitwise negation)
**			| '&' <unary-expr>	(address operator)
**			| '*' <unary-expr>	(indirection)
**			| '++' <unary-expr>	(preincrement)
**			| '--' <unary-expr>	(predecrement)
**
**	<postfix-expr> ::= <postfix-expr> '++'	(postincrement operator)
**			| <postfix-expr> '--'	(postdecrement operator)
**			| <primary-expr>
**
**	<sizeof-expr> ::= 'sizeof' '(' <type-name> ')'
**			| 'sizeof' <prefix-expr>	(*)
**						
**	(*) = the reason this is <prefix-expr> instead of <unary-expr> is
** to reflect the fact that a cast expression cannot be used there since
** it would be interpreted as the other kind of sizeof expression.
**
** Notes on unary expr ops:
**				Operand	Convs	Result	Lvalue result
**	Cast			any	any	any	no
**	Sizeof			any	-	int	no
**	Unary minus: -()	arith	unary	=	no
**	Logical negate: !()	scalar	unary	int(0/1) no
**	Bitwise negate: ~()	integ	unary	=	no
**	Address: &()		lvalue	-	*()	no
**	Indirect: *()		ptr	unary	obj	yes
**	Prefix inc/dec:	++ --	scalar	bin	=	no
**	Postfix inc/dec: ++ --	scalar	bin	=	no
*/

/* Parse a compound literal after its type and closing parenthesis.
** Both cast-expr and sizeof's postfix-expression path use this parser. */
static NODE *
compoundliteral_v60g(TYPE *t)
{
    NODE *n;
    static int clcntr = 0;
    char temp[24];
    SYMBOL *s;
    NODE *iz, *id, *data;
    INT oldsz, newsz;

    /* C99 6.5.2.5: an object type, or array of unknown size, but
    ** not a variable length array. A pointer to VLA is permitted. */
    if (vla_array_v64y(t) || t->Tspec == TS_VOID || t->Tspec == TS_FUNCT) {
        int depth = 0;
        error("Compound literal requires an object type other than VLA");
        /* Consume the invalid initializer without allocating an object
        ** of the forbidden type. Leave the following postfix syntax to
        ** the ordinary parser, using a fixed-size recovery array. */
        do {
            if (token == T_LBRACE) ++depth;
            else if (token == T_RBRACE) --depth;
            nextoken();
        } while (depth && token != T_EOF);
        if (t->Tspec == TS_ARRAY)
            return posttail(ndeft(N_UNDEF, findctype(TS_ARRAY,
                                      typbsiztab[TS_ARRAY], 1, inttype)));
        return posttail(ndeft(N_UNDEF, inttype));
    }

    stmtintname(temp, "clit", (unsigned int)++clcntr);
    oldsz = sizetype(t);
    if (lsymhead == NULL)
	s = defstatic(temp, t);
    else
	s = defauto(temp, t);
    iz = pizer(s);
    newsz = sizetype(s->Stype);
    if (lsymhead != NULL && newsz > oldsz)
	maxauto += newsz - oldsz;
    id = ndefident(s);
    id->Nflag |= NF_LVALUE;
    if (lsymhead == NULL)
	data = iz;
    else
	data = ndeflr(N_DATA, ndeflr(N_IZ, ndefident(s), iz), NULL);
    n = ndef(N_COMPLIT, s->Stype, NF_LVALUE, data, id);
    return posttail(n);
}

/* GNU union casts select a compatible member without a conversion
** to an unrelated member type.  Use the ordinary aggregate initializer
** at file scope, and an assignment plus a comma expression in a function.
** In particular, discarding the cast must not discard operand effects. */
static NODE *
unioncast_v60t(TYPE *t, NODE *n)
{
    SYMBOL *m, *tmp;
    NODE *id, *iz, *seq;
    static unsigned int serial;
    char name[24];

    for (m = t->Tsmtag->Ssmnext; m; m = m->Ssmnext)
        if (cmputype(m->Stype, n->Ntype))
            break;
    if (m == NULL) {
        error("Union cast has no compatible member");
        return n;
    }
    t = findutype(t);
    stmtintname(name, "ucast", ++serial);
    if (lsymhead == NULL || constexpr) {
        tmp = defstatic(name, t);
        iz = ndeftl(N_IZLIST, m->Stype, evalexpr(n));
        iz->Nizmem = m;
        return ndef(N_COMPLIT, t, 0, iz, ndefident(tmp));
    }
    tmp = defauto(name, t);
    id = ndefident(tmp);
    id->Nflag |= NF_LVALUE;
    iz = ndef(Q_DOT, m->Stype, NF_LVALUE, id, NULL);
    iz->Nxoff = m->Ssmoff;
    iz = ndef(Q_ASGN, m->Stype, NF_DISCARD, iz, n);
    seq = ndef(N_EXPRLIST, m->Stype, NF_DISCARD, NULL, iz);
    return ndef(N_EXPRLIST, t, 0, seq, ndefident(tmp));
}

static NODE *
castexpr(void)
{
    NODE *n;
    TYPE *t;

    if (token != T_LPAREN)
	return unary();
    nextoken();			/* Peek at next token */
    if (token == T_LBRACE)
	return stmtexpr();	/* GNU statement expression */
    /* __extension__ may introduce an expression, not a type-name. */
    if (token != T_EXTENSION && (tok[token].tktype == TKTY_RWTYPE
			|| istypedef_v61n()))
	{
	t = typename();		/* Parse the type-name */
	expect(T_RPAREN);

	if (token == T_LBRACE)
	    return compoundliteral_v60g(t);

        n = convarrfn(castexpr());
        if (clevkcc && t->Tspec == TS_UNION && tisscalar(n->Ntype))
            n = unioncast_v60t(t, n);
        else
            n = convcast(t, n);
	n->Nflag |= NF_USERCAST;	/* Say this was explicit user cast */
	return n;
	}
    tokpush(T_LPAREN, (SYMBOL *)NULL);	/* Not a cast, push token back */
    return unary();			/* and parse unary-expr instead! */
}

/* STMTEXPR - Parse GNU ({ statements; expression; }).
**
** This reuses KCC's normal local-symbol scope and N_STATEMENT list.  The
** final expression statement is retained as the value while earlier
** expression statements are discarded normally.  The representation costs
** one extra NODE and does not enlarge NODE, TYPE, SYMBOL, or any other
** persistent compiler structure.
**
** Current token is the '{' following the already-consumed '('.
*/
static NODE *
stmtexpr(void)
{
    SYMBOL *prevlsym;
    NODE *decls, *beg, *tail, *sn, *st, *e, *value;
    TYPE *t;
    int exprstart;

    if (lsymhead == NULL)
	error("Statement expressions are only allowed inside functions");
    prevlsym = beglsym();
    expect(T_LBRACE);
    decls = ldecllist();
    beg = tail = NULL;
    value = NULL;

    while (token != T_RBRACE && token != T_EOF) {
	if (isdecl()) {
	    st = ldecllist();
	    exprstart = 0;
	} else {
	    switch (token) {
	    case T_SCOLON:
	    case T_LBRACE:
	    case Q_SWITCH:
	    case Q_CASE:
	    case Q_DEFAULT:
	    case Q_DO:
	    case Q_WHILE:
	    case Q_FOR:
	    case Q_GOTO:
	    case Q_IF:
	    case Q_CONTINUE:
	    case Q_BREAK:
	    case Q_RETURN:
		exprstart = 0;
		break;
	    default:
		exprstart = 1;
		break;
	    }

	    if (exprstart) {
		e = evalifok(expression());
		expect(T_SCOLON);
		if (token == T_RBRACE) {
		    value = e;
		    break;
		}
		st = ediscifok(e);
	    } else
		st = statement();
	}

	sn = ndefl(N_STATEMENT, st);
	if (tail != NULL)
	    tail->Nright = sn;
	else
	    beg = sn;
	tail = sn;
    }

    if (decls != NULL)
	beg = ndeflr(N_STATEMENT, decls, beg);

    endlsym(prevlsym);
    expect(T_RBRACE);
    expect(T_RPAREN);

    t = (value != NULL) ? value->Ntype : voidtype;
    return posttail(ndef(N_STMTEXPR, t, 0, beg, value));
}

static NODE *
unary(void)
{
    NODE *n;
    int op;

    switch (token)
	{
	default:
	    return postexpr();	/* Parse <postfix-expr> */
	case T_SIZEOF:
	    return sizeexpr();	/* Parse <sizeof-expr> */
	case T_ALIGNOF:
	case T_GNU_ALIGNOF:
	case T_GNU_ALIGNOF2:
	    return alignexpr_v1();	/* Parse C11 <_Alignof-expr> */

	case T_EXTENSION:
	    nextoken();
	    return castexpr();

	case T_INC:
	    nextoken();		/* ++() Prefix increment */
	    return pincdec(unary(), N_PREINC);
	case T_DEC:
	    nextoken();		/* --() Prefix decrement */
	    return pincdec(unary(), N_PREDEC);

	case Q_COMPL:
	    op = Q_COMPL;
	    break;	/* ~()  Bitwise not */
	case Q_NOT:
	    op = Q_NOT;
	    break;	/* !()  Logical not */
	case Q_PLUS:
	    op = Q_PLUS;
	    break;	/* +() Unary plus */
	case Q_MINUS:
	    op = N_NEG;
	    break;	/* -() Arithmetic negation */
    
	    /* KAR-11/91, changed value of ra_expr for this case  */
            /* to 20 if ra_expr is 0 and 21 if ra_expr is 1       */
	case Q_ANDT:
	    op = N_ADDR;		/* &() Address of */
	    if (ra_expr)
		ra_expr = 21;
	    else
		ra_expr = 20;
	    break;

	case Q_MPLY:
	    op = N_PTR;
	    break;	/* *() Indirection */

	case Q_LAND:		/* &&label (GNU label address) */
	    {
	    SYMBOL *lab;

	    nextoken();
	    if (token != Q_IDENT)
		{
		error("Label expected after &&");
		return ndeficonst(0);
		}
	    lab = csymbol;
	    nextoken();
        if (!curfn || !clevkcc) {
            error("GNU label address requires a function in GNU mode");
            return ndeficonst(0);
        }
	    n = ndeft(N_ACONST, voidptrtype);
	    n->Nxfsym = plabel(lab, 0);
	    return n;
	    }
	}
    nextoken();			/* Have a prefix op, move on to next token */
    n = castexpr();		/* and parse cast-expr following the op */
    if (n->Ntype->Tspec == TS_VOID
      && !(op == N_ADDR && (n->Nop == N_PTR
                           || (clevkcc && n->Nop == Q_IDENT))))
	error("Unary operand cannot have void type");

    switch (op)
	{
	case N_PREINC:		/* ++() Prefix increment */
	case N_PREDEC:		/* --() Prefix decrement */
	    n = pincdec(n, op);
	    break;

	case Q_COMPL:		/* ~()  Bitwise not */
	    if (!tisinteg(n->Ntype))	/* Check for integral type */
		{
		error("Operand of ~ must have integral type");
		return ndeficonst(0);
		}
	    n = convunary(n);			/* Convert if needed */
	    return ndef(op, n->Ntype, 0, n, (NODE*)NULL);	/* Result has converted type */

	case Q_NOT:			/* !()  Logical not */
	    n = convunary(n);		/* Apply conversions */
	    if (!tisscalar(n->Ntype))	/* Check for scalar type */
		{
		error("Operand of ! must have scalar type");
		return ndeficonst(0);
		}
					/* Note result type is always int! */
	    return ndef(op, inttype, 0, n, (NODE*)NULL);

	case Q_PLUS:		/* +() Unary plus */
	    if (!tisarith(n->Ntype))	/* Check for arithmetic type */
		{
		error("Operand of + must have arithmetic type");
		return ndeficonst(0);
		}
	    return convunary(n);		/* Apply integral promotions */

	case N_NEG:			/* -() Arithmetic negation */
	    if (!tisarith(n->Ntype))	/* Check for arithmetic type */
		{
		error("Operand of - must have arithmetic type");
		return ndeficonst(0);
		}
				/* Apply the usual unary conversions */
	    n = convunary(n);			/* Convert if needed */
	    return ndef(op, n->Ntype, 0, n, (NODE*)NULL);	/* Result has cvted type */


	case N_ADDR:
            return addrapply(clevkcc ? querylvalue(n) : n);

	case N_PTR:			/* *() Indirection */
	    return ptrapply(n);	/* Use common routine */
	default:
	    ;	/* do nothing */
	}
    return n;
}

/* Form the address of an already parsed lvalue. */
static NODE *
addrapply(NODE *n)
{
	/* No unary conversions apply here.  Only check for lvalue.
	** Application to functions and arrays is tricky.
	**	Level	&(fun of T)		&(array of T)
	**	-----	-----------		-------------
	**	base:	error			error
	**	carm:	warn (ptr to fun of T)	warn (ptr to T)
	**	ansi:	OK   (ptr to fun of T)	OK   (ptr to array of T)
	*/

	    if (n->Ntype->Tspec == TS_FUNCT || n->Ntype->Tspec == TS_ARRAY)
		{
		switch (clevel)
		    {
		    default:
		    case CLEV_BASE:
			error("& applied to array or function");
			return convarrfn(n);
		    case CLEV_CARM:
		    case CLEV_ANSI:
			warn("& applied to array or function");
			return convarrfn(n);	/* Let this convert to addr */
		    case CLEV_STDC:
                    case CLEV_STRICT: /* ANSI C permits &array and &function. */
			if (n->Ntype->Tspec == TS_FUNCT)
			    return convarrfn(n);
			break;			/* For array, drop thru. */
		    }
		}
	    if (!(n->Nflag & NF_LVALUE))	/* Operand must be lvalue */
		error("Operand of & must be lvalue");
	    if (n->Nop == Q_IDENT)
		n->Nid->Sflags |= SF_ADDRTAKEN;
	    if (n->Nop == Q_IDENT)
		if (n->Nid->Sclass == SC_RAUTO || n->Nid->Sclass == SC_RARG)
#if 0
		    if (clevel < CLEV_STRICT)
			warn("& applied to register variable: non-portable!");
		    else
#endif
			error("& applied to register variable");

	    if (tisbitf(n->Ntype))
#if 0
		if (clevel < CLEV_STRICT)
		    warn("& applied to bitfield: non-portable!");
		else
#endif
		    error("& applied to bitfield");

            /* An array-valued subscript is already pointer addition in
            ** KCC's tree representation, with an array result type.
            ** Restore the original pointer type before optimization.
            ** Otherwise folding a zero index can leave N_ADDR wrapped
            ** around an address value rather than an addressable object. */
            if (n->Ntype->Tspec == TS_ARRAY && n->Nop == Q_PLUS) {
                n->Ntype = n->Nleft->Ntype->Tspec == TS_PTR
                    ? n->Nleft->Ntype : n->Nright->Ntype;
                n->Nflag &= ~NF_LVALUE;
                if (!(n->Nflag & NF_GLOBAL)) {
                    stackrefs++;
                    n->Nflag |= NF_STKREF;
                }
                return n;
            }
            {
            TYPE *at = n->Ntype;
            TYPE *pt = n->Nop == N_PTR ? n->Nleft->Ntype : NULL;
            int bitaddr = (n->Nop == Q_MEMBER || n->Nop == Q_DOT)
                       && stmtpackedagg(n->Nxoff)
                       && (stmtpackedbit(n->Nxoff) % TGSIZ_CHAR) != 0;

            n = ndef(N_ADDR, at, 0, n, (NODE*)NULL);
            /* &*p preserves p's representation as well as its address.
            ** Rebuilding an ordinary pointer type loses packed stride. */
            n->Ntype = pt ? pt : bitaddr
                ? findctype(TS_PTR, typbsiztab[TS_PTR] | TF_PACKEDPTR | TF_BITPTR,
                            typsiztab[TS_PTR], at)
                : findtype(TS_PTR, at);
            }
	    if (!(n->Nleft->Nflag & NF_GLOBAL)) /* If object has local extent */
		{
		stackrefs++;		/* then count it as a */
		n->Nflag |= NF_STKREF;	/* stack reference */
		}
    return n;
}

/* Recover a potential GNU conditional lvalue only when an enclosing
** operator actually requires one. Ordinary conditional reads retain
** their usual promotions and do not force variables onto the stack. */
static NODE *
querylvalue(NODE *n)
{
    NODE *p, *l, *r, *c;
    TYPE *t;
    int omitted;

    if (n->Nflag & NF_LVALUE)
        return n;
    if (n->Nop == Q_DOT) {
        l = querylvalue(n->Nleft);
        if (l->Nflag & NF_LVALUE) {
            n->Nleft = l;
            n->Nflag |= NF_LVALUE;
            if (tisqualif(l->Ntype))
                n->Ntype = findqtype(n->Ntype, l->Ntype->Tflag & TF_QUALS);
        }
        return n;
    }
    if (n->Nop != Q_QUERY || (n->Nflag & NF_USERCAST))
        return n;
    p = n->Nright;
    c = n->Nleft;
    omitted = p->Nflag & QUERY_OMITTED_V60U;
    l = omitted ? c->Nright : p->Nleft;
    r = p->Nright;

    /* Undo only implicit value conversions. The selected object must
    ** have the same type in both branches, not merely a common promoted
    ** arithmetic type. Explicit casts are never lvalues here. */
    while (l->Nop == N_CAST && !(l->Nflag & NF_USERCAST))
        l = l->Nleft;
    while (r->Nop == N_CAST && !(r->Nflag & NF_USERCAST))
        r = r->Nleft;
    l = querylvalue(l);
    r = querylvalue(r);
    t = l->Ntype;
    if (!(l->Nflag & r->Nflag & NF_LVALUE)
      || ((l->Nflag | r->Nflag) & NF_USERCAST)
      || t != r->Ntype || t->Tspec == TS_ARRAY || tisbitf(t))
        return n;

    l = addrapply(l);
    r = addrapply(r);
    if (l->Ntype != r->Ntype) {
        error("Conditional lvalue addresses have incompatible representations");
        return n;
    }

    /* Omitted middle operand: retain the original object's address,
    ** then test its value. Reuse the saved-value slot from condexpr;
    ** every scalar object occupies at least one word of frame space. */
    if (omitted) {
        NODE *id = c->Nleft;
        id->Nid->Stype = id->Ntype = c->Ntype = l->Ntype;
        c->Nright = l;
        l = ndefident(id->Nid);
        c = ptrapply(c);
    }
    p->Nleft = l;
    p->Nright = r;
    p->Ntype = n->Ntype = l->Ntype;
    p->Nflag = 0;
    n->Nleft = c;
    n->Nflag &= ~NF_LVALUE;
    return ptrapply(n);
}

/* PTRAPPLY - Apply "*" operator to an expression.
**	This is a common subroutine rather than part of unary() because
** array subscripting wants to invoke "*" as well.
*/
static NODE *
ptrapply(struct node * n)
{
    n = convunary(n);			/* Apply usual unary conversions */
    if (n->Ntype->Tspec != TS_PTR)
	{
	error("Operand of * must have pointer type");
	n->Ntype = findtype(TS_PTR, n->Ntype);	/* patch up */
	}
    if (!clevkcc && n->Ntype->Tsubt->Tspec == TS_VOID)
        /* Preserve the typed lvalue after diagnosis. In particular,
        ** &*p must not feed an integer dummy into address folding. */
	error("Operand of * cannot be ptr to void");
    n = ndef(N_PTR, n->Ntype->Tsubt, 0, n, (NODE*)NULL);

    if (debcsi == KCC_DBG_NULL)
	{
	n->sfline = fline;
	n->Nflag |= NF_USENPD;
	}

    if (n->Nleft->Nflag & NF_STKREF)	/* If addr was on stack, */
	stackrefs--;			/* "*" cancels existence of addr. */
    else
	n->Nflag |= NF_GLOBAL;		/* Not stack addr so must be global */

    if (n->Ntype->Tspec != TS_FUNCT)
	n->Nflag |= NF_LVALUE;		/* Result is lvalue unless function */
    return n;
}

/* PACKEDARRAYBYTES - Exact C-byte extent for an array whose base
** element is a supported packed aggregate.  Zero means not such an array.
*/
static INT
packedarraybytes(TYPE *t)
{
    INT n = 1;

    while (t != NULL && t->Tspec == TS_ARRAY)
        {
        n *= t->Tsize;
        t = t->Tsubt;
        }
    return (t != NULL && tispacked(t)) ? n * t->Tbytes : 0;
}


/* ALIGNEXPR_V1 - Handle the C11 "_Alignof ( type-name )" operator.
**
** _Alignof is an integer constant expression of type size_t.  KCC reports
** the alignment required by its existing target ABI in 9-bit C address
** units.  Unlike GNU __alignof__, C11 _Alignof accepts a type-name only.
*/
static NODE *
alignexpr_v1(void)
{
    TYPE *t;
    NODE *n, *e;
    INT a;
    int gnu = token != T_ALIGNOF;
    int saveconst = constexpr;

    n = ndeft(N_ICONST, siztype);
    n->Niconst = 0;

    nextoken();
    constexpr = 0;
    if (token != T_LPAREN)
        {
        if (gnu) {
            e = unary();
            t = e->Ntype;
            goto expression_alignment;
        }
        error("Expected '(' after _Alignof");
        constexpr = saveconst;
        return n;
        }
    nextoken();
    if (!((tok[token].tktype == TKTY_RWTYPE || istypedef_v61n())))
        {
        if (gnu) {
            tokpush(T_LPAREN, (SYMBOL *)NULL);
            e = unary();
            t = e->Ntype;
            goto expression_alignment;
        }
        error("Type name expected in _Alignof");
        while (token != T_EOF && token != T_RPAREN)
            nextoken();
        if (token == T_RPAREN)
            nextoken();
        constexpr = saveconst;
        return n;
        }

    t = typename();
    expect(T_RPAREN);
    goto type_alignment;

expression_alignment:
    if (tisbitf(t)) {
        error("Alignment of bit-field is invalid");
        constexpr = saveconst;
        return n;
    }
type_alignment:
    constexpr = saveconst;

    if (t->Tspec == TS_VOID)
        {
        if (gnu) {
            n->Niconst = 1;
            return n;
        }
        error("Operand of _Alignof has void type");
        return n;
        }
    if (t->Tspec == TS_FUNCT)
        {
        if (gnu) {
            n->Niconst = TGSIZ_WORD / TGSIZ_CHAR;
            return n;
        }
        error("Operand of _Alignof has function type");
        return n;
        }
    if (t->Tspec == TS_ARRAY && t->Tsize == 0)
        {
        error("Operand of _Alignof has incomplete array type");
        return n;
        }
    if ((t->Tspec == TS_STRUCT || t->Tspec == TS_UNION)
      && (t->Tsmtag == NULL || t->Tsmtag->Sclass != SC_TAG))
        {
        error("Operand of _Alignof has incomplete aggregate type");
        return n;
        }

    a = alignoftype_v1(t);
    if (a <= 0)
        {
        error("Invalid type for _Alignof");
        return n;
        }
    n->Niconst = a;
    return n;
}

/* SIZEEXPR - Handle "sizeof" operator.
**	Note that the size is always in terms of TGSIZ_CHAR size bytes,
** rather than the actual # bits used by a "char" type; the latter can vary
** (mainly if -x=ch7 was specified), but by fiat we always measure objects
** in terms of 9-bit bytes so that everything will divide evenly and not
** confuse library routines and so forth.
**	The exception is arrays; char arrays always return the number of
** elements (chars) in the array, regardless of the size of a char.
** Similarly, the size of a char is always 1, regardless of the actual # of
** bits it uses.
*/
static NODE *
sizeexpr(void)
{
    TYPE *t;
    NODE *n, *e;
    int saveconst = constexpr;		/* save state of constexpr flag */

    /*
     * Suspend restrictions on parsing of constant expressions 
     */

    constexpr = 0;

    n = ndeft(N_ICONST, siztype);	/* Get node for integer constant */
					/* Use special type for "sizeof" */
    t = NULL;
    if (nextoken() == T_LPAREN)	/* Check for possible type-name */
	{
	nextoken();
	if(token != T_EXTENSION && (tok[token].tktype == TKTY_RWTYPE
		|| istypedef_v61n()))
	    {
	    t = typename();
	    expect(T_RPAREN);
            /* sizeof (T){...} is sizeof of a postfix expression.
            ** Its initializer is parsed but never executed. */
            if (token == T_LBRACE)
                {
                e = compoundliteral_v60g(t);
                t = e->Ntype;
                }
	    }
	else	/* Not a reserved-word type or typedef, push paren back. */
	    tokpush(T_LPAREN, (SYMBOL *)NULL);
	}

    if (t == NULL)	/* If no type-name seen, get a prefix-expression. */
	{
	e = unary();		/* Get expr, without fun/arr convs */
	t = e->Ntype;		/* and use type of the expression */

	/* Special check for string constant, which normally doesn't
	** have the size set in its type.
	*/
	if (e->Nop == N_SCONST)	/* Is it string constant? */
	    {
	    n->Niconst = e->Nsclen * ((e->Nflag & NF_STRWIDE)
                    ? TGSIZ_WORD / TGSIZ_CHAR : 1);
	    constexpr = saveconst;	/* restore state of flag */
	    return n;
	    }
	}

    /* Have type, now determine its size */
    n->Niconst = 0;			/* Clear in case of error */
    if (tisbitf(t) && tisdimode(t)) {
        error("Operand of sizeof has bitfield type");
        constexpr = saveconst;
        return n;
    }
    switch (t->Tspec)
	{
	case TS_VOID:
	    if (clevkcc)
		n->Niconst = 1; /* GNU void size is one C address unit. */
	    else
		warn("Operand of sizeof has void type");
	    break;

	case TS_FUNCT:
	    error("Operand of sizeof has function type");
	    break;

	case TS_ARRAY:
	    {
	    INT pbytes;
            if (vla_array_v64y(t))
                {
                NODE *vn = vla_bytes_v64y(t,0);
                constexpr = saveconst;
                return convcast(siztype, vn);
                }
	    if (t->Tsize == 0)
		{
		error("Size of array not known");
		n->Niconst = 0;
		break;
		}
            if ((pbytes = packedarraybytes(t)) != 0)
                {
                n->Niconst = pbytes;
                break;
                }
	    if (tischararray(t))		/* If char array, */
		{
		n->Niconst = sizearray(t);	/* size is # of elements */
		break;
		}
	    if (tisbytearray(t))
		{
		TYPE *bt = t;
		while (bt->Tspec == TS_ARRAY) bt = bt->Tsubt;
		n->Niconst = sizearray(t)
		    * ((tbitsize(bt) + TGSIZ_CHAR - 1) / TGSIZ_CHAR);
		break;
		}
		/* 8/91 ensure short s[1] is size 2 NOT 4 (SPR 9578) */
	    if (t->Tsubt->Tspec == TS_SHORT ||
		    t->Tsubt->Tspec == TS_USHORT)
		{
		n->Niconst = sizearray(t)*2;
		break;
		}
		/* Drop through */
            }
	/* FALLTHROUGH */
	case TS_STRUCT:
	case TS_UNION:	/* packed extent or (size in wds)*(chars per word) */
	    n->Niconst = tispacked(t) ? t->Tbytes
		: sizetype(t) * (TGSIZ_WORD/TGSIZ_CHAR);
	    break;

	case TS_CHAR:
	case TS_UCHAR:
	    n->Niconst = 1; /* char always takes one byte */
	    break;

	case TS_BITF:
	case TS_UBITF:
	    error("Operand of sizeof has bitfield type");
		/* Drop through */

		/* Anything left had better be a scalar type! */
	/* FALLTHROUGH */
	default:
	    if (!tisscalar(t))
		int_error("sizeexpr: invalid type: %d", t->Tspec);
	    n->Niconst = (tbitsize(t) + TGSIZ_CHAR-1) / TGSIZ_CHAR;
	    break;
	}
    constexpr = saveconst;	/* restore state of constexpr flag */
    return n;			/* return the filled in const node */
}


/* POSTEXPR - Parse postfix expression
**	[dpANS 3.3.2]
**
**	<postfix-expr> ::= <primary-expr>
**		| <postfix-expr> '[' <expr> ']'		Array subscript
**		| <postfix-expr> '(' {arg-expr-list} ')'	Function call
**		| <postfix-expr> '.' <ident>		Direct component sel
**		| <postfix-expr> "->" <ident>		Indirect component sel
**		| <postfix-expr> "++"			Post-increment
**		| <postfix-expr> "--"			Post-decrement
**
** Current token is 1st token of a postfix expression.
** On return, current token is the next one after the expression.
*/

static NODE *
postexpr(void)
{
    return posttail(primary());
}

/* Only direct function calls may inherit a declared noreturn property.
** In GNU mode, recognize the standard library prototypes as well.
** Do not infer this property for a source-local function of the same
** name, an indirect call, or an incompatible prototype. */
static int
noreturn_call_v65v(SYMBOL *s, TYPE *t)
{
    TYPE *p;

    if (!s || !s->Stype || s->Stype->Tspec != TS_FUNCT)
        return 0;
    if (s->Sflags & SF_NORETURN)
        return 1;
    if (!clevkcc || (s->Sclass != SC_EXTREF && s->Sclass != SC_XEXTREF)
        || t->Tsubt != voidtype || !(p = t->Tproto))
        return 0;
    if (!strcmp(s->Sname, "abort"))
        return p->Tspec == TS_PARVOID;
    if (!strcmp(s->Sname, "exit") || !strcmp(s->Sname, "_exit") ||
        !strcmp(s->Sname, "_Exit"))
        return p->Tspec == TS_PARAM && p->Tsubt == inttype && !p->Tproto;
    return 0;
}

static NODE *
posttail(NODE *n)
{
    int op;
    INT off;
    TYPE *tp, *mt;
    SYMBOL *sy;

    for (;;)
	switch (token)	/* Loop to handle all postfixes */
	    {
	    case T_LPAREN:
	    /* Parse function call ::=	<postfix-expr> '(' {arg-expr-list} ')'
	    ** [dpANS 3.3.2.2]
	    */
		tp = n->Ntype;		/* Remember function type */
		sy = n->Nop == Q_IDENT ? n->Nid : NULL;	/* Get ident if one */
		switch (tp->Tspec)
		    {
		    case TS_FUNCT:
			/* (*function_name)(...) is the same direct call as
			** function_name(...).  Canonicalize it here, before
			** leaf/call analysis decides whether a scratch-register
			** save or ordinary call frame is required.  Do not fold
			** actual function-pointer variables.
			*/
			if (n->Nop == N_PTR && n->Nleft != NULL
			  && n->Nleft->Nop == Q_IDENT
			  && n->Nleft->Nid->Stype->Tspec == TS_FUNCT)
			    {
			    n = n->Nleft;
			    n->Ntype = tp;
			    sy = n->Nid;
			    }
			break;	/* Should be this */
		    case TS_PTR:		/* OK to be this */
			sy = NULL;
			if (tp->Tsubt->Tspec == TS_FUNCT)
			    {
			    if (clevel < CLEV_ANSI)
				warn("Assuming ptr to function is function");
			    tp = tp->Tsubt;
			    if (n->Nop == N_ADDR)	/* Simplify &f() to f() */
				{
				n = n->Nleft;
				sy = n->Nop == Q_IDENT ? n->Nid : NULL;
				}
			    else			/* Use addr */
				{
				n = ndef(N_PTR, tp, 0, n, (NODE*)NULL);

				if (debcsi == KCC_DBG_NULL)
				    {
				    n->sfline = fline;
				    n->Nflag |= NF_USENPD;
				    }
				}
			    break;
			    }
		    /* Else fall thru to fail */
		    /* FALLTHROUGH */
		    default:
			error("Call to non-function");
			n = ndeft(N_UNDEF, tp = findftype(tp, (TYPE *)NULL));
		    }

		n = ndef(N_FNCALL, tp->Tsubt, noreturn_call_v65v(sy, tp)
                    ? NF_NORETURN_V65V : 0, n, (NODE*)NULL);

	    /* Hack for returning structures -- see if internal auto
	    ** struct is needed to hold return value, and allocate if so.
	    ** KCC represents aggregates larger than two words by address even
	    ** when the GCC ABI returns three or four words in AC1..AC4.
	    */
		if (sizetype(n->Ntype) > 2)
		    {
		    static int cntr = 0;
		    char temp[20];
		    if (n->Ntype->Tspec != TS_STRUCT && n->Ntype->Tspec != TS_UNION)
			int_error("postexpr: Fn retval too large");
		    stmtintname(temp, "struct", (unsigned int)++cntr);
		    n->Nretstruct = defauto(temp, n->Ntype);
		    }
		else
		    n->Nretstruct = NULL;

		ra_expr = 1;		/* Turn on checking mechanism for */
					/* usage before init.             */

	    /* Parse argument list if any */
		n->Nright = parglist(sy, tp);	/* Get arglist (may be NULL) */
		if (sy != NULL && gnu_alloca_decl_v59q(sy)) {
		    sy->Sflags |= SF_ALLOCA;
		    if (!constprobe_depth)
		        kcc_alloca_markfn_v31();
		}
		break;			/* Results aren't checked further. */

	    case T_LBRACK:
	    /*
	    ** Parse array subscript ::= <postfix-expr> '[' <expr> ']'
	    **
	    ** Normally this becomes *(<postfix-expr> + <expr>).  A GNU
	    ** packed array member can begin between 9-bit C address units,
	    ** however, and ordinary array decay would lose that phase.  For
	    ** direct p->a[i] indexing, keep the native 9-bit base pointer and
	    ** advance it by i*element_bytes while retaining the fixed phase.
	    */
		if (n->Nop == Q_MEMBER && n->Ntype->Tspec == TS_ARRAY
		  && stmtpackedagg(n->Nxoff)
		  && tisinteg(n->Ntype->Tsubt)
		  && !tisdimode(n->Ntype->Tsubt))
		    {
		    NODE *idx, *step, *base, *addr;
		    TYPE *et = n->Ntype->Tsubt;
		    INT startbit = stmtpackedbit(n->Nxoff);
		    INT firstbyte = startbit / TGSIZ_CHAR;
		    INT phase = startbit % TGSIZ_CHAR;
		    int ebits = tbitsize(et);
		    int ebytes = (ebits + TGSIZ_CHAR - 1) / TGSIZ_CHAR;

		    nextoken();
		    idx = expression();
		    expect(T_RBRACK);
		    if (!tisinteg(idx->Ntype))
			error("Array subscript must have integral type");
		    idx = convunary(idx);
		    if (ebytes != 1)
			{
			step = ndeflr(Q_MPLY, ndeficonst(ebytes), idx);
			step = convbinary(step);
			}
		    else
			step = idx;
		    if (firstbyte != 0)
			{
			step = ndeflr(Q_PLUS, ndeficonst(firstbyte), step);
			step = convbinary(step);
			}

		    base = convcast(findtype(TS_PTR, chartype), n->Nleft);
		    addr = ndeflr(Q_PLUS, step, base);
		    addr = chkadd(Q_PLUS, addr);
		    n = ndef(Q_MEMBER, et, n->Nflag | NF_LVALUE, addr, (NODE *)NULL);
		    n->Nxoff = stmtpackedencode(et, phase);
		    break;
		    }

		nextoken();			/* Move on to expr */
		n = ndeflr(Q_PLUS, expression(), n);
		n = chkadd(Q_PLUS, n);	/* Do type checking etc */
		tp = n->Ntype;		/* get type back, make sure ptr */
		if (tp == NULL || tp->Tspec != TS_PTR)
		    {
		    error("Array or pointer type required");
		    expect(T_RBRACK);
		    break;		/* Do not dereference an invalid result type. */
		    }
		expect(T_RBRACK);

	    /* Propagate flags (global & stkref only) */
		n->Nflag = (n->Nleft->Nflag | n->Nright->Nflag)
			     & (NF_STKREF | NF_GLOBAL);


	    /* Now apply *() to the result, unless it will be an array.
	    ** If the result of the * is going to be an array (ie it will
	    ** remain a pointer) then skip this step to save the overhead
	    ** of a pointless pair of "*" and "&" nodes, and put the result
	    ** type directly into the Q_PLUS node.
	    */
		if (tp->Tsubt->Tspec == TS_ARRAY)
		    {
		    n->Ntype = tp->Tsubt;		/* Make result be that array */
#if 0
		    n->Nflag &= ~NF_LVALUE;		/* Make sure not an lvalue */
#else
		    n->Nflag |= NF_LVALUE;		/* Make sure not an lvalue */
#endif
		    }
		else
		    n = ptrapply(n);	/* Not array, apply * to result */
		break;

	    case Q_DOT:
	    case Q_MEMBER:
	/* Parse struct/union component selection
	**			::= <postfix-expr> '.'  <ident>
	**			  | <postfix-expr> "->" <ident>
	**
	** For ".", the first operand must be a qualified
	** or unqualified struct/union type, and the second operand
	** must name a member of that type.
	** The result is an lvalue if the first expression is, and has
	** the type of the member with the struct's qualifiers added.
	**
	** For "->", the first operand must be a pointer (quals are flushed
	** by standard lvalue mungage, [dpANS 3.2.2.1]) to the same thing
	** as ".", ditto second operand.
	** The result is always an lvalue, and the type is as for ".".
	*/
		op = token;		/* Remember which kind of selection it is */

	/* Check that type of preceding expr is correct */
		n = convarrfn(n);		/* Apply array/funct convs if any */
		tp = n->Ntype;			/* (if no conv, qualifiers intact!) */
		if (op == Q_MEMBER)
		    {
		    if (tp->Tspec != TS_PTR || (tp=tp->Tsubt) == NULL
			 || (tp->Tspec != TS_STRUCT && tp->Tspec != TS_UNION))
			{
			error("Left operand of -> must be pointer to struct or union");
			if ((tp=n->Ntype)->Tspec == TS_STRUCT || tp->Tspec == TS_UNION)
			    {
			    op = Q_DOT;	/* Pretend "." seen instead */
			    }
			else
			    tp = NULL;
			}
		    }
		else if (tp->Tspec != TS_STRUCT && tp->Tspec != TS_UNION)
		    {
		    error("Left operand of . must be struct or union");
		    if (tp->Tspec == TS_PTR && (tp=tp->Tsubt) == NULL
		      && (tp->Tspec == TS_STRUCT || tp->Tspec == TS_UNION))
			{
			op = Q_MEMBER;	/* Pretend "->" seen instead */
			}
		    else
			tp = NULL;
		    }
		if (nextoken() != Q_IDENT)
		    {
		    error("Struct or union member expected");
		    break;			/* Give up now, leave expr as is */
		    }

	/* Check that component name is OK */
	/* look up member name in symbol table */
	/* Get right name for a member identifier by adding prefix */
		sy = symfmember(csymbol, (tp ? tp->Tsmtag : NULL));
		if (sy == NULL)		/* Not a known member? */
		    {
		    error("Unknown struct/union component %S", csymbol);
		    off = 0;			/* No offset for missing symbol */
		    mt = deftype;		/* Use default (int) type of result */
		    }
		else
		    {
		    off = sy->Ssmoff;
		    mt = sy->Stype;
		    }
		if (csymbol->Sclass == SC_UNDEF)
		    freesym(csymbol);

	/* A packed nested aggregate may begin at an arbitrary bit offset.
	** It has no directly representable PDP-10 byte pointer, so flatten a
	** following member selection into the containing aggregate instead.
	** This preserves exact bit layout for expressions such as o.in.x and
	** p->in.x without introducing a software bit-pointer ABI.
	*/
	if (tp != NULL && (n->Nop == Q_DOT || n->Nop == Q_MEMBER)
	  && stmtpackedagg(n->Nxoff))
	    {
	    INT combit = stmtpackedbit(n->Nxoff) + stmtpackedbit(off);
	    INT comboff = stmtpackedencode(mt, combit);
	    NODE *base = n->Nleft;
	    int baseop = n->Nop;

	    if (comboff == 0)
		error("GNU packed nested member has unsupported type");
	    else
		off = comboff;
	    n = base;
	    op = baseop;
	    }

	/* Now ensure that any type qualifiers for the struct are also
	** applied to the type of the member we just selected.
	** If the struct/union was not an lvalue (as can happen for Q_DOT)
	** then all qualifiers will be flushed by whatever uses this
	** expression farther on.
	*/
		if (tp && tisqualif(tp))	/* Add any type qualifiers needed */
		    mt = findqtype(mt, tp->Tflag & TF_QUALS);

	/* The flags remain the same for Q_DOT - this is how lvalueness is
	** passed on.
	** Q_MEMBER, however, involves
	** a deferencing and so can undo a stackref or make a
	** non-stackref safe from future address-taking.
	*/
		n = ndef(op, mt, n->Nflag, n, (NODE*)NULL);
		n->Nxoff = off;
		if (op == Q_MEMBER)
		    {
		    n->Nflag |= NF_LVALUE;	/* addr of a->b can be taken */
		    if (n->Nflag & NF_STKREF)
			{
			stackrefs--;	/* (&x)->y  for x on stack */
			n->Nflag &=~ NF_STKREF; /* dereferences address op */
			}
		    else
			n->Nflag |= NF_GLOBAL; /* otherwise not on stack */

		    if (debcsi == KCC_DBG_NULL)
			{
			n->sfline = fline;
			n->Nflag |= NF_USENPD;
			}
		    }

#if 0
	/*
	** Do special handling for member type == TS_ARRAY
	**
	** If the struct was returned from some function,
	** we can't take the addresses of parts of it.
	** It should be legal to do  foo().x[i]  even
	** though we can't do  foo().x,  but it's too hard
	** to do right, so we don't do it at all.
	** Hopefully the ANSI C standard will clarify this.
	**
	** If the struct is local, we have to adjust stackrefs.
	*/
		if (tp->Tspec == TS_ARRAY)
		    {
		    if (!(n->Nflag & NF_LVALUE))
			{
			error("Lvalue required as array ref in struct");
			}
		    n->Nflag &= ~NF_LVALUE;	/* Array is never lvalue */
		    }
#endif
		nextoken();		/* Done, now safe to skip over token! */
		break;

	    case T_INC:
	    case T_DEC:
	/*
	** Parse post(inc/dec)rement ::= <postfix-expr> ["++" | "--"]
	**	The operand must have qualified or unqualified scalar type
	**	and must be a modifiable lvalue.
	*/
		n = pincdec(n, token == T_INC ? N_POSTINC : N_POSTDEC);
		nextoken();
		break;

	    default:			/* If token not a postfix operator, */
		return n;		/* just return what we have so far. */
	    }		/* End of switch and suffix loop */
}

/* PINCDEC - common auxiliary to handle postfix/prefix increment/decrement.
**
**	The operand must have qualified or unqualified scalar type
**	and must be a modifiable lvalue.
**
** Conversions are tricky here, since result value may not be
** of right type.  See H&S 7.4.8.
** "the type of the result is that of the operand before conversion".
** This is one of the rare instances where we let the code generation
** worry about conversions rather than telling it what to do.
*/
static NODE *
pincdec(struct node * n, int op)
{
    if (constexpr)
	error("++ or -- in constant expression");

    if (clevkcc)
        n = querylvalue(n);
    if (!(n->Nflag&NF_LVALUE))
	error("Operand of ++ or -- must be lvalue");
    else if (!tisscalar(n->Ntype))
	error("Operand of ++ or -- must have scalar type");
    else if (tisconst(n->Ntype))
	error("Operand of ++ or -- cannot be const-qualified");
    else if (!clevkcc && n->Ntype->Tspec == TS_PTR && n->Ntype->Tsubt->Tspec == TS_VOID)
	error("Operand of ++ or -- cannot be ptr to void");
    else if (n->Ntype->Tspec == TS_PTR && sizeptobj(n->Ntype) == 0
          && !vla_array_v64y(n->Ntype->Tsubt))
	error("Pointer operand of ++ or -- must point to object of known size");
    else
	{
	if ((n->Nop == Q_IDENT) && !(n->Nid->Sinit))
	    switch (n->Nid->Sclass)
		{
		case SC_AUTO:
		case SC_RAUTO:
		case SC_ISTATIC:
		    warn("Possible usage before initialization: %s", n->Nid->Sname);
		    n->Nid->Sinit = 1;
		    break;

		default:
		    break;
		}
/*	n->Nid->Sused = 1;	*/
	return ndef(op, n->Ntype, 0, n, (NODE*)NULL); /* Success! */
	}

    /* Failure, return a suitable placeholder */
    return ndeficonst(0);	/* For now, later match type better? */
}

/* PRIMARY - Parse primary expression
**	[dpANS 3.3.1]
**
**	<primary-expr> ::= <ident>
**			| <constant>
**			| <string-literal>
**			| '(' <expr> ')'
** KCC EXTENSION:	| <asm-expr>
**			| <muuo-expr>		- KAR 1/91
**
** A <ident> must be either an object (of some type) or a function.
**	The former is an lvalue, the latter a function designator.
**	Note special case of enum constant, which is also an <ident>.
** A <constant> has a type and value as per syntax (CCLEX, [dpANS 3.1.3])
**	It is not an lvalue.
** A <string-literal> is an lvalue, normally with type "array of char",
**	per [dpANS 3.1.4].
**
** Current token must be the first token of a valid primary expression.
** On return, current token is the next one after the expression.
*/

/* Type the GNU builtins for the standard freestanding memory operations.
** Keep their __builtin_* symbol identity distinct from an ordinary libc
** identifier; a translation unit can define a static function named
** strcmp, for example, without changing what __builtin_strcmp means.
** CCOUT maps the builtin's external reference to the real libc entry.
** Explicit parameters convert object pointers to the byte-pointer ABI.
** Recognize otherwise undeclared builtins and, in GNU/KCC mode,
** their standard library spellings.  Explicit declarations always win.
*/
static SYMBOL *
gnu_builtin_memlib_v13(SYMBOL *s)
{
    int is_set, is_compare;
    TYPE *result, *params;
    TYPE *byteptr;
    SYMBOL d;

    if (strcmp(s->Sname, "__builtin_memcpy") == 0
      || (clevkcc && strcmp(s->Sname, "memcpy") == 0))
        is_set = is_compare = 0;
    else if (strcmp(s->Sname, "__builtin_memset") == 0
      || (clevkcc && strcmp(s->Sname, "memset") == 0))
        is_set = 1, is_compare = 0;
    else if (strcmp(s->Sname, "__builtin_strcmp") == 0)
        is_set = 0, is_compare = 1;
    else
        return s;

    byteptr = findtype(TS_PTR, chartype);
    if (is_compare) {
        result = inttype;
        params = findptype(TS_PARAM,
                           findptype(TS_PARAM, NULL, byteptr), byteptr);
    } else {
        result = voidptrtype;
        params = findptype(TS_PARAM,
                           findptype(TS_PARAM,
                                     findptype(TS_PARAM, NULL, siztype),
                                     is_set ? inttype : voidptrtype),
                           voidptrtype);
    }

    memset(&d, 0, sizeof(d));
    d.Sclass = SC_EXTREF;
    d.Stype = findftype(result, params);
    s = funchk(0, SC_EXTREF, &d, s);
    ++s->Srefs;
    return s;
}

/* GNU stdio builtins use real library prototypes, including the
** variadic ABI. FILE in the KCC target headers is a native-word
** handle (int), not a byte pointer. Keep the builtin symbol distinct
** from a source-local definition of the ordinary library name. */
static SYMBOL *
gnu_builtin_stdio_v65s(SYMBOL *s)
{
    const char *name = s->Sname;
    TYPE *params, *str, *stream, *result = inttype;
    SYMBOL d;
    int op;

    if (strncmp(name, "__builtin_", 10)) return s;
    name += 10;
    if (!strcmp(name, "printf")) op = 0;
    else if (!strcmp(name, "fprintf")) op = 1;
    else if (!strcmp(name, "puts")) op = 2;
    else if (!strcmp(name, "putchar")) op = 3;
    else if (!strcmp(name, "fputs")) op = 4;
    else if (!strcmp(name, "fputc")) op = 5;
    else if (!strcmp(name, "fwrite")) op = 6;
    else return s;

    str = findtype(TS_PTR, findqtype(chartype, TF_CONST));
    stream = findtype(TS_PTR, inttype);
    params = NULL;
    switch (op) {
    case 0: case 1:
        params = findptype(TS_PARINF, NULL, NULL);
        params = findptype(TS_PARAM, params, str);
        if (op == 1) params = findptype(TS_PARAM, params, stream);
        break;
    case 2:
        params = findptype(TS_PARAM, NULL, str);
        break;
    case 3:
        params = findptype(TS_PARAM, NULL, inttype);
        break;
    case 4: case 5:
        params = findptype(TS_PARAM,
                   findptype(TS_PARAM, NULL, stream),
                   op == 4 ? str : inttype);
        break;
    case 6:
        result = siztype;
        params = findptype(TS_PARAM, NULL, stream);
        params = findptype(TS_PARAM, params, siztype);
        params = findptype(TS_PARAM, params, siztype);
        params = findptype(TS_PARAM, params,
                    findtype(TS_PTR, findqtype(voidtype, TF_CONST)));
        break;
    }
    memset(&d, 0, sizeof(d));
    d.Sclass = SC_EXTREF;
    d.Stype = findftype(result, params);
    s = funchk(0, SC_EXTREF, &d, s);
    ++s->Srefs;
    return s;
}

/* Alloca is a caller-frame allocation expression, not an external
** function.  Introduce its real pointer/size prototype only for an
** undeclared direct call; explicitly defined user functions retain
** their ordinary C symbol identity.  Code generation uses the VLA
** frame anchor and emits no unresolved alloca relocation.
*/
static SYMBOL *
gnu_builtin_alloca_v31(SYMBOL *s)
{
    SYMBOL d;

    if (strcmp(s->Sname, "alloca") != 0
      && strcmp(s->Sname, "__builtin_alloca") != 0)
        return s;

    memset(&d, 0, sizeof(d));
    d.Sclass = SC_EXTREF;
    d.Stype = findftype(voidptrtype,
                        findptype(TS_PARAM, NULL, siztype));
    s = funchk(0, SC_EXTREF, &d, s);
    s->Sflags |= SF_ALLOCA;
    ++s->Srefs;
    return s;
}

/* A compatible external declaration is the standard GNU alloca
** interface. A static or already defined user function is not a builtin.
*/
static int
gnu_alloca_decl_v59q(SYMBOL *s)
{
    TYPE *p;
    if (s->Sclass != SC_EXTREF && s->Sclass != SC_XEXTREF)
        return 0;
    if (s->Sflags & SF_ALLOCA)
        return 1;
    if (strcmp(s->Sname, "alloca") && strcmp(s->Sname, "__builtin_alloca"))
        return 0;
    if (s->Stype->Tspec != TS_FUNCT || !cmputype(s->Stype->Tsubt, voidptrtype))
        return 0;
    p = s->Stype->Tproto;
    return p && p->Tspec == TS_PARAM && !p->Tproto
        && cmputype(p->Tsubt, siztype);
}

/* The ABI has no caller-frame chain. As with GCC's unsupported-frame
** contract, a nonzero level is diagnosed and produces a null pointer.
** Level zero always reads the actual return PC, including dynamic frames.
*/
static NODE *
gnu_return_address_v59q(void)
{
    NODE *level;
    nextoken();
    if (token == T_RPAREN) {
        error("__builtin_return_address requires a frame level");
        level = ndeficonst(0);
    } else
        level = evalexpr(asgnexpr());
    expect(T_RPAREN);
    if (level->Nop != N_ICONST || !tisinteg(level->Ntype)
      || (level->Nflag & NF_WIDE) || level->Niconst < 0) {
        error("__builtin_return_address requires a nonnegative integer constant");
        return convcast(voidptrtype, ndeficonst(0));
    }
    if (level->Niconst != 0) {
        warn("Unsupported __builtin_return_address frame level");
        return convcast(voidptrtype, ndeficonst(0));
    }
    if (!curfn) {
        error("__builtin_return_address outside function");
        return convcast(voidptrtype, ndeficonst(0));
    }
    return ndeft(N_RETADDR, voidptrtype);
}

/* GNU prefetch is an address hint, not an external function.  The
** supported PDP-10 CPUs have no data-prefetch instruction.  Retain
** evaluation of the address expression (including volatile accesses
** and calls), but never access the memory denoted by its value.
** The two optional control operands must be integral constants.
*/
static NODE *
gnu_prefetch_v59p(void)
{
    NODE *addr, *arg;
    int i;

    ra_expr = 1;
    nextoken();                 /* opening parenthesis */
    if (token == T_RPAREN) {
        error("__builtin_prefetch requires an address");
        addr = ndeficonst(0);
    } else {
        addr = convarrfn(asgnexpr());
        if (addr->Ntype->Tspec != TS_PTR)
            error("__builtin_prefetch requires a pointer");
        for (i = 1; token == T_COMMA; ++i) {
            nextoken();
            arg = evalexpr(asgnexpr());
            if (i > 2)
                error("Too many arguments to __builtin_prefetch");
            else if (arg->Nop != N_ICONST || !tisinteg(arg->Ntype))
                error("__builtin_prefetch control must be an integral constant");
            else if (arg->Niconst < 0 || arg->Niconst > (i == 1 ? 1 : 3))
                warn("Invalid __builtin_prefetch control value");
        }
    }
    expect(T_RPAREN);
    /* A void cast is exactly the required discarded-value expression.
    ** The usual discard analysis preserves effects and removes only
    ** computations whose value and effects are both unneeded. */
    addr = convcast(voidtype, addr);
    addr->Nflag |= NF_USERCAST;
    return addr;
}

/* GNU constant query: always fold the operand, even at -n, and return
** an int literal. A relocatable object address is not a numeric constant.
** A result of zero is conservative when the front end cannot prove
** constancy; no operand code or reference is emitted. */
static NODE *
gnu_constant_p_v59t(void)
{
    NODE *arg;
    int saved_const = constexpr, saved_refs = stackrefs;
    char saved_ra = ra_expr;
    int known = 0;

    ++constprobe_depth;
    constexpr = 0;
    nextoken();
    if (token == T_RPAREN) {
        error("__builtin_constant_p requires one operand");
    } else {
        arg = evalexpr(convarrfn(asgnexpr()));
        known = arg->Nop == N_ICONST || arg->Nop == N_FCONST
             || arg->Nop == N_PCONST || arg->Nop == N_SCONST;
        if (token == T_COMMA) {
            error("__builtin_constant_p requires one operand");
            while (token == T_COMMA) {
                nextoken();
                (void)asgnexpr();
            }
        }
    }
    expect(T_RPAREN);
    --constprobe_depth;
    constexpr = saved_const;
    stackrefs = saved_refs;
    ra_expr = saved_ra;
    return ndeficonst(known);
}

/* GNU variadic builtins share the native descending stack cursor used
** by stdarg.h. Lower directly to existing typed expression nodes; no
** new runtime helper, IR opcode or calling convention is needed. */
static NODE *
gnu_va_v61j(SYMBOL *s)
{
    NODE *ap, *arg, *n;
    TYPE *t;
    INT words;
    enum { VA_ARG, VA_START, VA_COPY, VA_END } op;
    int valid;

    if (!strcmp(s->Sname, "__builtin_va_arg")) op = VA_ARG;
    else if (!strcmp(s->Sname, "__builtin_va_start")) op = VA_START;
    else if (!strcmp(s->Sname, "__builtin_va_copy")) op = VA_COPY;
    else if (!strcmp(s->Sname, "__builtin_va_end")) op = VA_END;
    else return NULL;
    freesym(s);
    nextoken();
    if (constexpr) error("Variadic builtin in constant expression");
    ap = asgnexpr();
    valid = cmputype(ap->Ntype, strcontype)
      && !tismaybitptr(ap->Ntype)
      && (op == VA_END || ((ap->Nflag & NF_LVALUE) && !tisconst(ap->Ntype)));
    if (!valid)
        error("Invalid variadic cursor");
    if (op == VA_END) {
        expect(T_RPAREN);
        return valid ? convcast(voidtype, ap) : ndeficonst(0);
    }
    if (!expect(T_COMMA)) return ndeficonst(0);
    if (op == VA_ARG) {
        t = typename();
        expect(T_RPAREN);
        if (!valid) return ndeficonst(0);
        if (t->Tspec == TS_VOID || t->Tspec == TS_FUNCT
          || t->Tspec == TS_ARRAY || tisbitf(t)
          || (tisarith(t) && (t->Tspec == TS_FLOAT
                              || tbitsize(t) < TGSIZ_WORD))) {
            error("Invalid or unpromoted va_arg type");
            return ndeficonst(0);
        }
        words = sizetype(t);
        if (words <= 0 || words > 0777777L) {
            error("Invalid va_arg size");
            return ndeficonst(0);
        }
        /* Arguments occupy complete physical words, even for packed
        ** aggregates. The cursor is a C byte pointer, not a word address. */
        n = ndef(Q_ASMINUS, ap->Ntype, 0, ap,
                 ndeficonst(words * (TGSIZ_WORD / tgcsize)));
        n->Nascast = CAST_NONE;
        if (tispacked(t)) {
            /* The ABI slot is word-aligned, irrespective of the C
            ** aggregate's byte alignment. Load its raw word image,
            ** retaining the aggregate type on the value node. */
            n = ptrapply(convcast(findtype(TS_PTR, uinttype), n));
            n->Ntype = t;
        } else
            n = ptrapply(convcast(findtype(TS_PTR, t), n));
        n->Nflag &= ~NF_LVALUE;
        return n;
    }
    arg = asgnexpr();
    expect(T_RPAREN);
    if (!valid) return ndeficonst(0);
    if (op == VA_START) {
        t = curfn ? curfn->Stype->Tproto : NULL;
        while (t && t->Tspec == TS_PARAM) t = t->Tproto;
        if (!t || t->Tspec != TS_PARINF || arg->Nop != Q_IDENT
          || (arg->Nid->Sclass != SC_ARG && arg->Nid->Sclass != SC_RARG)
          || arg->Nid->Spmnext) {
            error("va_start requires the last named parameter of a variadic function");
            return ndeficonst(0);
        }
        arg = convcast(strcontype, addrapply(arg));
    } else if (!cmputype(arg->Ntype, strcontype) || tismaybitptr(arg->Ntype)) {
        error("Invalid va_copy source");
        return ndeficonst(0);
    }
    n = ndef(Q_ASGN, ap->Ntype, 0, ap, convasgn(ap->Ntype, arg));
    n->Nascast = CAST_NONE;
    return convcast(voidtype, n);
}

/* The legacy GNU implicit _exit declaration is a known library
** prototype, not an arbitrary unprototyped int function. Preserve
** its provisional identity until an explicit declaration resolves it.
** GAS/DOBJ can keep a plain-spelled definition local without export. */
static SYMBOL *
implicit_exit_v65v(SYMBOL *s)
{
    SYMBOL d, *prior;

    if (!clevkcc || asmdialect != ASM_GAS || !longidents ||
        strcmp(s->Sname, "_exit"))
        return s;
    prior = findlinksym(s);
    if (prior && !(prior->Sflags & SF_EXIT_BIND_V65V))
        return s;
    memset(&d, 0, sizeof(d));
    d.Sclass = SC_EXTREF;
    d.Sflags = SF_NORETURN | SF_EXIT_BIND_V65V;
    d.Stype = findftype(voidtype, findptype(TS_PARAM, NULL, inttype));
    s = funchk(0, SC_EXTREF, &d, s);
    ++s->Srefs;
    return s;
}

static NODE *
primary(void)
{
    NODE *n;
    SYMBOL *s, d;
    TYPE *declared = NULL;

    switch (token)
	{
	case T_GENERIC:
	    return genericexpr_v4();

	case Q_IDENT:
	/*
	** Parse <ident>
	**	This may be an enum constant as well as an object or function.
	**	This is where we check for handling calls to undeclared functs.
	*/
	    s = csymbol;		/* Remember pointer to identifier symbol */
            if (s->Sflags & SF_SCOPEALIAS) {
                declared = s->Stype;
                s = s->Ssym;
                ++s->Srefs;    /* Real linkage identity owns the reference */
            }
            if (cstdmode >= CSTD_C99) {
                extern void inline_internal_ref_v66m(SYMBOL *);
                inline_internal_ref_v66m(s);
            }
	    nextoken();		/* then flush token, set up next */
	    switch (s->Sclass)
		{
		case SC_ENUM:		/* If <ident> is Enumeration constant */
				/* it evaluates into an integer constant */
		    return ndeficonst(s->Svalue);	/* Note not lvalue! */

		case SC_UNDEF:		/* Undefined identifier may be function call */
		    if (token != T_LPAREN)	/* Check for function-call case */
			{			/* Undefined, complain */
			    error("Undefined identifier: %S", s);
			    freesym(s);		/* Flush losing symbol */
			    return ndeft(N_UNDEF, deftype);
			    /* Return special undef node to continue parsing. */
		    }
	    if (strcmp(s->Sname, "__builtin_constant_p") == 0) {
	        freesym(s);
	        return gnu_constant_p_v59t();
	    }
            if (clevkcc && !strncmp(s->Sname, "__builtin_va_", 13)
              && (n = gnu_va_v61j(s)) != NULL)
                return n;
	    if (strcmp(s->Sname, "__builtin_return_address") == 0) {
		        freesym(s);
		        return gnu_return_address_v59q();
		    }
		    if (strcmp(s->Sname, "__builtin_prefetch") == 0) {
		        freesym(s);
		        return gnu_prefetch_v59p();
		    }
		    s = gnu_builtin_memlib_v13(s);
		    if (s->Sclass == SC_UNDEF)
		        s = gnu_builtin_stdio_v65s(s);
		    if (s->Sclass == SC_UNDEF)
		        s = gnu_builtin_alloca_v31(s);
                    if (s->Sclass == SC_UNDEF)
                        s = implicit_exit_v65v(s);
		    if (s->Sclass == SC_UNDEF)
			{
			/* Pretend we declared this identifier as
			** "extern int ident();" in the current block.
			*/
			    note("Call to undeclared function %S", s);
			    d.Sclass = SC_EXTREF;
			    d.Sflags = 0; /* No explicit function attributes. */
			    d.Stype = findftype(inttype, (TYPE *)NULL);
			    s = funchk(0, SC_EXTREF, &d, s);
                            declared = d.Stype;
			    s->Srefs++;	/* Referenced by call */
			}

	    /* Now can drop through to handle normally */

		/* FALLTHROUGH */
		default:
	    /* Normal variable or function name */
		    n = ndefident(s);		/* Make Q_IDENT node */
            if (declared != NULL)
                n->Ntype = declared;

	    /* Now set appropriate flags for this node.  Note Nflag
	    ** was initialized to 0 by the ndefident() above.
	    */
		    if ( s->Sclass != SC_AUTO && s->Sclass != SC_RAUTO
		      && s->Sclass != SC_ARG  && s->Sclass != SC_RARG)
			n->Nflag |= NF_GLOBAL;		/* Var has static extent */

		    if (n->Ntype->Tspec != TS_FUNCT)	/* If not a function, */
			n->Nflag |= NF_LVALUE;		/* then is an lvalue! */
		}
	    break;

    /* Constants and literals [H&S 2.7] [dpANS 3.1.3]
    ** The lexer has already parsed the constant into a T_*CONST token,
    ** and left information about the constant type and value in the
    ** global struct "constant".
    */
	case T_ICONST:		/* Handle integer constant */
	case T_CCONST:		/* Handle character constant */
	    n = ndeft(N_ICONST, constant.ctype);
	    n->Niconst = constant.cvalue;
	    if (constant.cwide)
		{
		n->Nflag |= NF_WIDE;
		n->n_var1.n_int = constant.chi;
		}
	    nextoken();
	    break;

	case T_FCONST:		/* Handle floating-point constant */
	    n = ndeft(N_FCONST, constant.ctype);
	    n->Nfpwords[0] = constant.Cfpwords[0];
	    n->Nfpwords[1] = constant.Cfpwords[1];
	    nextoken();
	    break;

	case T_SCONST:		/* Handle <string-literal> */
	    n = ndeftf(N_SCONST, constant.ctype, constant.cwide
                | ((constant.cwide & NF_STRWIDE) ? NF_LVALUE | NF_GLOBAL : 0));
	    n->Nsconst = constant.csptr; /* get pointer */
	    n->Nsclen = constant.cslen;	/* and num chars including null */
	    nextoken();
	    break;

	case T_LPAREN:
	/*
	** Parse parenthesized expression ::= '(' <expr> ')'
	*/
	    nextoken();			/* Advance past left-paren */
	    n = expression();		/* Get expr list in parens */
	    n->Nflag |= NF_INPARENS;	/* Remember it was paren-enclosed */
	    expect(T_RPAREN);		/* followed by close paren */
	    break;

#if SYS_CSI
	case Q_MUUO:
	    return bin_muuo();	/* Handle "muuo" built-in, KAR 1/91 */
#endif

	case Q_ASM:			/* Handle "asm" built-in */
	    return bin_asm();

	case T_OFFSET:		/* Handle "_KCC_offsetof" built-in */
	    return bin_offsetof();

	case T_JFFO:		/* Handle "_KCC_jffo" built-in */
	    return bin_jffo();

	case T_ELSE:
	    advise("Orphan 'else'");

	/* FALLTHROUGH */
	default:				/* Bad token... */
	    error("Primary expr expected");	/* Complain and return dummy */
	    return ndeft(N_UNDEF, deftype);
	}
    return n;
}


/* GENERICEXPR_V4 - Parse a C11 generic selection.
**
** The controlling expression and unselected associations are parsed for
** diagnostics but are deliberately not linked into the returned tree, so
** they cannot be evaluated by code generation.  Matching uses the C11
** controlling-expression conversions relevant here: arrays/functions decay
** to pointers and top-level qualifiers on scalar/object expressions are
** removed, but integer promotions are not performed.
*/
static NODE *
genericexpr_v4(void)
{
    NODE *control, *assoclist, *a, *q, *selected, *defexpr;
    TYPE *ct, *at;
    int have_default, matches, duplicate;

    if (nextoken() != T_LPAREN)
        {
        error("Expected '(' after _Generic");
        return ndeft(N_UNDEF, deftype);
        }

    nextoken();
    control = asgnexpr();
    ct = control->Ntype;
    if (ct->Tspec == TS_ARRAY)
        ct = findtype(TS_PTR, ct->Tsubt);
    else if (ct->Tspec == TS_FUNCT)
        ct = findtype(TS_PTR, ct);
    else if (tisqualif(ct))
        ct = findutype(ct);

    if (token != T_COMMA)
        {
        error("Expected ',' after _Generic controlling expression");
        return ndeft(N_UNDEF, deftype);
        }
    nextoken();

    assoclist = NULL;
    selected = NULL;
    defexpr = NULL;
    have_default = 0;
    matches = 0;

    for (;;)
        {
        at = NULL;
        duplicate = 0;
        if (token == Q_DEFAULT)
            {
            if (have_default)
                error("Duplicate default association in _Generic");
            have_default = 1;
            nextoken();
            }
        else
            {
            if (!((tok[token].tktype == TKTY_RWTYPE || istypedef_v61n())))
                {
                error("Type name or default expected in _Generic");
                return ndeft(N_UNDEF, deftype);
                }
            at = typename();

            if (at->Tspec == TS_VOID || at->Tspec == TS_FUNCT
              || (at->Tspec == TS_ARRAY && at->Tsize == 0)
              || ((at->Tspec == TS_STRUCT || at->Tspec == TS_UNION)
                  && (at->Tsmtag == NULL || at->Tsmtag->Sclass != SC_TAG)))
                error("Generic association requires a complete object type");

            for (q = assoclist; q != NULL; q = q->Nleft)
                if (cmptype(at, q->Ntype))
                    {
                    error("Duplicate compatible type in _Generic association list");
                    duplicate = 1;
                    break;
                    }
            }

        if (token != T_COLON)
            {
            error("Expected ':' in _Generic association");
            return ndeft(N_UNDEF, deftype);
            }
        nextoken();
        a = asgnexpr();

        if (at == NULL)
            defexpr = a;
        else if (!duplicate)
            {
            assoclist = ndef(N_EXPRLIST, at, 0, assoclist, a);
            if (cmptype(ct, at))
                {
                ++matches;
                if (selected == NULL)
                    selected = a;
                }
            }

        if (token != T_COMMA)
            break;
        nextoken();
        }

    expect(T_RPAREN);

    if (matches > 1)
        error("Controlling type matches multiple _Generic associations");
    if (selected != NULL)
        return selected;
    if (defexpr != NULL)
        return defexpr;

    error("No matching association in _Generic selection");
    return ndeft(N_UNDEF, deftype);
}

/* Parsing for various built-in expressions */

/* "asm" - handle built-in for assembly code inclusion
**
**	<asm-expr> ::= "asm" '(' <exprlist> ')'
**
** This is a KCC-specific feature and can only happen if
** "asm" was initialized as a keyword by CCSYM on startup.
*/
static NODE *
bin_asm(void)
{
    NODE *n;

    if (nextoken() != T_LPAREN)
	{
	error("Bad syntax for \"asm\" - no left paren");
	return primary();		/* Try again on this token */
	}
    n = parglist(NULL, NULL);		/* Parse args as if function call */

    /* Check out against currently supported syntax.
    ** This must be a single string literal after constant optimization.
    */
    if (!n || n->Nleft || (n = evalexpr(n->Nright)) ==NULL
	    || n->Nop != N_SCONST || (n->Nflag & (NF_STRWIDE | NF_STR9)))
	error("Arg to \"asm\" must be a single string literal");

    return ndef(Q_ASM, voidtype, 0, n, (NODE*)NULL);
}

/* "_KCC_jffo" - handle JFFO-to-label extension
**
**	<jffo-expr> ::= "_KCC_jffo" '(' <expr> ',' <label-ident> ')'
**
** This is a statement-like expression that emits a JFFO instruction.  The
** label argument deliberately uses a plain label identifier instead of GCC's
** labels-as-values syntax.
*/
static NODE *
bin_jffo(void)
{
    NODE *value, *n;
    SYMBOL *s, *lab;

    if (nextoken() != T_LPAREN)
	{
	error("Bad syntax for \"_KCC_jffo\" - no left paren");
	return primary();
	}

    nextoken();
    value = asgnexpr();
    expect(T_COMMA);
    s = csymbol;
    expect(Q_IDENT);
    lab = plabel(s, 0);
    expect(T_RPAREN);

    n = ndef(T_JFFO, voidtype, 0, convunary(value), (NODE*)NULL);
    n->Nxfsym = lab;
    return n;
}

#if SYS_CSI
#define param1	temp->Nleft->Nleft->Nright
#define param2	temp->Nleft
#define param3  temp->Nright
#define param4  n->Nleft
/* "muuo" - handle built-in for in-line monitor calls
**
**	<muuo-expr> ::= "imuuo" '(' <exprlist> ')'
**
** This is a KCC-specific feature and can only happen if
** "muuo" was initialized as a keyword by CCSYM on startup.
*/
static NODE *
bin_muuo(void)
{
    NODE *n, *temp;

    if (nextoken() != T_LPAREN)
	{
	error("Bad syntax for \"imuuo\" - no left paren");
	return primary();		/* Try again on this token */
	}
    n = parglist(NULL, NULL);	/* Parse args as if function call */

    /* Check out against currently supported syntax.
    ** This must have four parameters (op, ac, av, eff_addr).
    */
    if (!n || !n->Nleft || !n->Nleft->Nleft)
	{
	error("Must be exactly five args to \"imuuo\"");
	return ndeficonst(0);
	}

    temp = n->Nleft->Nleft;
    if (!temp->Nleft || !temp->Nleft->Nleft
      || temp->Nleft->Nleft->Nleft != NULL)
	{
	error("Must be exactly five args to \"imuuo\"");
	return ndeficonst(0);
	}

    if (param1->Nop != N_SCONST || (param1->Nflag & (NF_STRWIDE | NF_STR9)))
	error("1st arg to \"imuuo\" must be a string literal");
    else if (!strcmp(param1->Nsconst, "CIRC"))
	{
	if (!tgits)
	    error("CIRC requires an ITS target variant");
	if (param2->Ntype->Tspec != TS_PTR)
	    error("2nd parameter to CIRC must point to two raw words");
	if (param3->Nop == N_ICONST && param3->Niconst == 0)
	    ;
	else if (param3->Ntype->Tspec != TS_PTR)
	    error("3rd parameter to CIRC must point to two writable raw words");
	if (!tisinteg(param4->Ntype))
	    error("4th parameter to CIRC must be an integer count");
	if (n->Nright->Nop != N_ICONST || n->Nright->Niconst != 0)
	    error("5th parameter to CIRC must be zero");
	return ndef(Q_MUUO, inttype, 0, n, (NODE*)NULL);
	}

    switch (param2->Ntype->Tspec)
	{
	case TS_INT:
	case TS_LONG:
	case TS_UINT:
	case TS_ULONG:
	    break;
	default:
	    error("2nd arg to \"imuuo\" must be integer");
	    break;
	} /* switch */

    switch (temp->Ntype->Tspec)
	{
	case TS_INT:
	case TS_LONG:
	case TS_UINT:
	case TS_ULONG:
	    if (((param3->Nop != Q_IDENT) ||
		(param3->Nid->Stype->Tflag == TF_CONST)) &&
		  ((param3->Nop != N_ICONST) && (param3->Niconst != 0)))
		error("3rd parameter to \"imuuo\" must be a modifyable integer identifier");
	    break;
	default:
	    error("3rd parameter to \"imuuo\" must be a modifyable integer identifier");
	    break;
	} /* switch */

    if ((param4->Ntype->Tspec != TS_PTR) && ((param4->Nright->Nop != N_ICONST)
	    && (param4->Nright->Niconst != 0)))
	error("4th parameter to \"imuuo\" must be a pointer type or an address");

    if ((n->Nright->Nop != N_ICONST) ||
	 ((n->Nright->Niconst > 1) || (n->Nright->Niconst < 0)))
	error("5th parameter to \"imuuo\" must be bit (1 or 0) value");
    else if ((n->Nright->Niconst == 1) && ((param2->Nright->Nop != N_ICONST)
	     || (param2->Nright->Niconst > 017)))
	error ("Channel number to \"imuuo\" must be integer literal (01-017)");

    return ndef(Q_MUUO, inttype, 0, n, (NODE*)NULL);
}
#undef param1
#undef param2
#undef param3
#undef param4
#endif /* SYS_CSI */

/* Accumulate a C-byte offset without first multiplying a large
** word offset by 36. On native KCC INT is only one 36-bit word.
** The standard result has size_t (unsigned 36-bit) type. */
static int
offset_add_v66c(unsigned INT *off, unsigned INT delta)
{
    if (delta > (unsigned INT)0777777777777 - *off) {
        error("Member offset exceeds size_t");
        return 0;
    }
    *off += delta;
    return 1;
}

/* Exact element stride in C bytes for an offsetof array designator.
** Do not round a char/short array up to a word boundary. */
static unsigned INT
offset_stride_v66c(TYPE *t)
{
    unsigned INT count = 1, bytes;
    const unsigned INT max = (unsigned INT)0777777777777;

    while (t->Tspec == TS_ARRAY) {
        if (!t->Tsize || count > max / t->Tsize)
            return 0;
        count *= t->Tsize;
        t = t->Tsubt;
    }
    if (tispacked(t))
        bytes = t->Tbytes;
    else if (!tisbyte(t)) {
        bytes = (unsigned INT)sizetype(t);
        if (bytes > max / (TGSIZ_WORD / TGSIZ_CHAR))
            return 0;
        bytes *= TGSIZ_WORD / TGSIZ_CHAR;
    } else {
        /* Reject non-C-byte-sized extension array strides. */
        bytes = tbitsize(t);
        if (!bytes || bytes % TGSIZ_CHAR)
            return 0;
        bytes /= TGSIZ_CHAR;
    }
    if (!bytes || count > max / bytes)
        return 0;
    return count * bytes;
}

/* _KCC_offsetof: parse a member designator, not a null-based pointer.
** Nested . members and constant array indices accumulate exact
** layout offsets. Packed aggregates can start at sub-byte positions;
** only the final addressable member must be on a C-byte boundary. */
static NODE *
bin_offsetof(void)
{
    SYMBOL *s;
    NODE *n, *idx;
    TYPE *t;
    unsigned INT off = 0, delta, stride, index;
    INT bit, hi, lo;
    int phase = 0;

    if (nextoken() != T_LPAREN) {
        error("Bad syntax for _KCC_offsetof");
        return primary();
    }
    nextoken();
    t = typename();
    if (token != T_COMMA) {
        error("Comma expected in _KCC_offsetof");
        goto done;
    }
    nextoken();
    for (;;) {
        if (token != Q_IDENT) {
            error("Member designator expected in _KCC_offsetof");
            break;
        }
        if (!t || (t->Tspec != TS_STRUCT && t->Tspec != TS_UNION)
          || t->Tsmtag->Sclass != SC_TAG) {
            error("Complete structure or union expected in _KCC_offsetof");
            break;
        }
        s = symfmember(csymbol, t->Tsmtag);
        if (csymbol->Sclass == SC_UNDEF)
            freesym(csymbol);
        nextoken();
        if (!s) {
            error("Unknown member in _KCC_offsetof");
            break;
        }
        s->Srefs--;
        t = s->Stype;
        if (tisbitf(t)) {
            error("Cannot use bitfield member in _KCC_offsetof");
            break;
        }
        bit = s->Ssmoff;
        if (bit >= 0) {
            delta = (unsigned INT)bit;
            if (delta > (unsigned INT)0777777777777 /
                       (TGSIZ_WORD / TGSIZ_CHAR)) {
                error("Member offset exceeds size_t");
                break;
            }
            delta *= TGSIZ_WORD / TGSIZ_CHAR;
        } else {
            bit = stmtpackedbit(bit);
            delta = (unsigned INT)bit / TGSIZ_CHAR;
            phase += (int)((unsigned INT)bit % TGSIZ_CHAR);
            delta += phase / TGSIZ_CHAR;
            phase %= TGSIZ_CHAR;
        }
        if (!offset_add_v66c(&off, delta))
            break;
        while (token == T_LBRACK) {
            nextoken();
            idx = exprconst();
            expect(T_RBRACK);
            if (!t || t->Tspec != TS_ARRAY) {
                error("Array member expected in _KCC_offsetof");
                goto done;
            }
            if (!idx || idx->Nop != N_ICONST || !tisinteg(idx->Ntype)) {
                error("Constant integer array index expected in _KCC_offsetof");
                goto done;
            }
            if (tisdimode(idx->Ntype)) {
                dimode_iconst_words(idx, &hi, &lo);
                if ((unsigned INT)hi > 1) {
                    error("Array index exceeds size_t in _KCC_offsetof");
                    goto done;
                }
                index = ((unsigned INT)hi << 35) | (unsigned INT)lo;
            } else {
                if (tissigned(idx->Ntype) && idx->Niconst < 0) {
                    error("Negative array index in _KCC_offsetof");
                    goto done;
                }
                index = (unsigned INT)idx->Niconst;
            }
            if (t->Tsize && index >= (unsigned INT)t->Tsize) {
                error("Array index outside member in _KCC_offsetof");
                goto done;
            }
            t = t->Tsubt;
            stride = offset_stride_v66c(t);
            if (!stride || index > (unsigned INT)0777777777777 / stride) {
                error("Invalid array member stride or offset in _KCC_offsetof");
                goto done;
            }
            if (!offset_add_v66c(&off, index * stride))
                goto done;
        }
        if (token != Q_DOT)
            break;
        nextoken();
    }
    if (phase)
        error("Member is not on a C-byte boundary in _KCC_offsetof");
done:
    expect(T_RPAREN);
    n = ndeft(N_ICONST, siztype);
    n->Niconst = (INT)off;
    return n;
}

/* PARGLIST - Parse an argument list for a function-type expression.
**	Should only be called if current token is T_LPAREN.
**	On return, token is first one after T_RPAREN.
** Returns:
**	N_EXPRLIST if at least one arg,
**	NULL if no args, N_ERROR if some error.
*/

static NODE *
parglist(struct symbol * s, struct type * ft)
{
    NODE *e, *n = NULL;		/* Start with no args */
    int warnf = 0;
    TYPE *proto;

    /* First get prototype, if any, to check */
    proto = (ft && ft->Tproto)		/* If fn type has proto, */
	? ft->Tproto			/* use that */
	: ((s && s->Shproto)		/* else, if have identifier with */
		? (warnf++, s->Shproto)	/* hidden proto, use w/warning. */
		: NULL);		/* No info, no checking */

    /* Skip over T_LPAREN, do startup checks */
    if (nextoken() == T_RPAREN)		/* No args? */
	{
	if (proto && proto->Tspec != TS_PARVOID)
	    {
	    if (warnf)
		advise("No args given to function defined with params");
	    else
		error("Number of args doesn't match function prototype");
	    }
	nextoken();
	return n;
	}
    if (proto && proto->Tspec == TS_PARVOID)
	{
	if (warnf)
	    advise("Args given to function defined without params");
	else
	    error("Number of args doesn't match function prototype");
	proto = NULL;
	}

    for(;;)		/* Enter arg parsing loop */
	{
	e = asgnexpr();			/* Parse an expression */
	if (!proto || warnf)		/* If no "real" prototype */
	    {
	    e = convfunarg(e);		/* Use default arg promotions */
	    if (proto && !cmpatype(proto->Tsubt, e->Ntype))
		advise("Type of arg doesn't match param in function def");
	    }
	else			/* Handling real prototype */
	    {
	    e = convasgn(proto->Tsubt, e);	/* Ensure arg converted */
	    }
	if (proto)
	    {
	    if (proto->Tproto == NULL && token == T_COMMA) {
		/* An old-style definition supplies only diagnostic type
		** information, not a prototype or an argument constraint. */
		if (warnf)
		    advise("Number of args doesn't match function def");
		else
		    error("Number of args doesn't match function prototype");
	    }

	    proto = proto->Tproto;
	    }
	if (proto && proto->Tspec == TS_PARINF)
	    proto = NULL;		/* Stop conversions at ",..." */

	n = ndef(N_EXPRLIST,		/* Add fun arg onto list */
		 e->Ntype, 0, n, e);
	if (token != T_COMMA)
	    break;	/* If no comma, that's it */
	nextoken();			/* pass over comma */
	}
    if (proto)
	{
	if (warnf)
	    advise("Number of args doesn't match function def");
	else
	    error("Number of args doesn't match function prototype");
	}
    expect(T_RPAREN);			/* Close with right paren */
    return n;
}

/* CMPATYPE - Auxiliary for PARGLIST.  Compares "hidden" prototype
**	parameter type (from an old-style function def) with an actual
**	argument type, and returns TRUE if types are OK.
**	Mainly exists because we want to permit signed and unsigned versions
**	of otherwise compatible types -- this is just (int) and (long)
**	since the default promotions have been done.
*/
static int
cmpatype(struct type * pt, struct type * at)
{
    TYPE *ps, *as;

    if (cmputype(pt, at))	/* If unqualifiedly compatible, win. */
	return 1;
    if (pt->Tspec == TS_PTR && at->Tspec == TS_PTR)
	{
	ps = pt->Tsubt;
	as = at->Tsubt;
	if ((((~ps->Tflag) & as->Tflag) & TF_QUALS) == 0
	  && (cmputype(ps, as)
	    || (ps->Tspec == TS_VOID && as->Tspec != TS_FUNCT)
	    || (as->Tspec == TS_VOID && ps->Tspec != TS_FUNCT)))
	    return 1;
	}
    switch (pt->Tspec)	/* Hmm, check for signedness */
	{
	case TS_INT:
	    return (at->Tspec == TS_UINT);
	case TS_UINT:
	    return (at->Tspec == TS_INT);
	case TS_LONG:
	    return (at->Tspec == TS_ULONG);
	case TS_ULONG:
	    return (at->Tspec == TS_LONG);

	default:
	    ;	/* do nothing */
	}
    return 0;			/* That's all we can check for, give up. */
}

static int
vla_object_v11(TYPE *t)
{
    if (t == NULL)
        return 0;
    /* GNU void-pointer arithmetic steps in C address units.  Keep the
    ** void type incomplete for declarations and strict ISO modes. */
    if (t->Tspec == TS_VOID)
        return clevkcc;
    if (t->Tspec != TS_ARRAY)
        return sizetype(t) != 0;
    while (t != NULL && t->Tspec == TS_ARRAY) {
        if (tisvla(t))
            return 1;
        t = t->Tsubt;
    }
    return t != NULL && sizetype(t) != 0;
}

/* CHKADD - Check an add/sub expression node for conversions and validity.
*/
static NODE *
chkadd(int op, struct node * n)
{
    TYPE *lt, *rt;

    n = convbinary(n);		/* First apply binary convs */
    if (tisarith(n->Nleft->Ntype) && tisarith(n->Nright->Ntype))
	return n;		/* If both are arithmetic, OK */

    /* Not both arith, check out pointer types */
    lt = n->Nleft->Ntype;
    rt = n->Nright->Ntype;
    if ( (lt->Tspec == TS_PTR && !vla_object_v11(lt->Tsubt))
      || (rt->Tspec == TS_PTR && !vla_object_v11(rt->Tsubt)))
	{
	error("Pointer operand for + or - must point to valid object");
	return n;
	}
    if (op == Q_PLUS)
	{
	/* Not both arith, only allow the 2 combinations
	** ptr+integ, integ+ptr
	*/
	if (lt->Tspec == TS_PTR && tisinteg(rt))    /* Handle ptr+int */
	    {
	    return n;		/* Type already properly set to left type */
	    }
	if (rt->Tspec == TS_PTR && tisinteg(lt))    /* Handle int+ptr */
	    {
	    n->Ntype = rt;
	    return n;
	    }
	error("Bad operand type combination for +");
	return ndeficonst(0);
	}
    else	/* Handle Q_MINUS */
	/* Not both arith, only allow the combinations
	** ptr-ptr (if point to same unqualified type), or ptr-integ.
	*/
	{
	if (lt->Tspec == TS_PTR)	/* Left op better be pointer! */
	    {
	    if (tisinteg(rt))		/* Handle ptr-int. */
		return n;		/* Type already set to left type */
	    if (rt->Tspec == TS_PTR	/* Only case left is ptr-ptr */
	      && cmputype(lt->Tsubt, rt->Tsubt)) /* Unqual-compatible? */
		{
		n->Ntype = ptrdifftype;	/* Win, result type is pointer diff */
		return n;
		}
	    }
	error("Bad operand type combination for -");
	return ndeficonst(0);
	}
}
