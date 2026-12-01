/*	CCGEN.C - Generate code for parse-tree data declarations
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.221, 25-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.84, 8-Aug-1985
**
**	Original version (C) 1981  K. Chen
*/

#include "cc.h"
#include "ccgen.h"
#include "ccchar.h"
#include "ccinitlayout-v64q.h"
#include "ccfnsummary-v63q.h"
#include <string.h>
#if HOST_UNIX
#include <stdlib.h>
#endif

/* Imported (external) functions used herein */
extern NODE *labeldiff_v61o(NODE *);
extern NODE *word36_init_v65h(NODE *, unsigned INT *);
extern int adjboffset(INT, INT *, int);
extern void ridlsym(SYMBOL *);
extern void vlaclear_v12(void);				/* CCSYM */
extern SYMBOL *newlabel(void);
extern void freelabel(SYMBOL *);
extern INT sizearray(TYPE *), sizetype(TYPE *), sizeptobj(TYPE *);	/* CCSYM */
extern int elembsize(TYPE *);
extern void code5(int, VREG *), 
	code6(int, VREG *, SYMBOL *), codemdx(int, int, SYMBOL *, INT, int), 
        code00 (int, int, int), code12 (int, VREG *, INT),
	code8(int, VREG *, INT), codestr(char *, int), flushcode(void),
	codefnreset(void);	/* CCCODE */
extern VREG *vrget(void);
extern void genstmt(NODE *), genretinit(NODE *), genretepilog(int);
extern void genxrelease(NODE *);
extern void				/* CCOUT */
	outmidef(SYMBOL *), outmiref(SYMBOL *), outid(char *), 
	outptr(SYMBOL *, int, INT), outscon(char *, int, int), 
	outlab(SYMBOL *), outnum(INT), outnl(void), 
	outstr(char *);
extern int				/* CCOUT */
	outflt(int, INT *, int), codeseg(void), dataseg(void), bssseg(void),
	prevseg(int);
extern void vrinit(void);			/* CCREG.C */
extern void vrendchk (void);
extern void vrfree (VREG *);
extern void gccabi_dimode_normalize_reg(int);
extern void gccabi_dimode_encode_regs(int, int);

#if SYS_CSI
extern
void	    outiprolog (void);		/* FW 2A(52) */
#endif

extern void outpghdr(void);				/* CCOUT */
#if SYS_CSI
extern void outprolog(SYMBOL *);			/* CCOUT */
#endif

/* Exported functions defined here */
void gencode(NODE *n);		/* Called by CC mainline */

/* Internal Functions */
static void inicode(void),
	    endcode(void), 
	    gccabi_arg_prologue(void),
	    gendata(NODE *), 
	    genfunct(NODE *), 
	    gliterals(void), 
	    giz(NODE *, TYPE *, SYMBOL *), 
	    gizword(NODE *, TYPE *, SYMBOL *), 
	    giznull(TYPE *), 
	    gizexpr(NODE *, TYPE *);
static int  gizptr(NODE *);
static INT  gizconst(NODE *);

static void gizlist(NODE *, TYPE *, SYMBOL *);
static int gizpackedtype(TYPE *);
static INT gizpackedbits(TYPE *);
static void gizpacked(NODE *, TYPE *, SYMBOL *);
static void gizpackedscalar(NODE *, TYPE *, SYMBOL *);
static void gizpackedputbits(unsigned INT, int);
static void gizfieldbits_v61i(NODE *, int);
static void outdiff_v61o(NODE *, int);
static void outbyteprefix_v61o(void);
static void outdiffbits_v61o(NODE *, int);
static void gizbytes(NODE *, TYPE *, SYMBOL *, int);
static void bytbeg(int), 
	    outval(INT),
	    outbyte(INT, int),
	    outzbs(INT), 
	    outzwds(INT);
static void bytend(void);
#if 0
static void inicode(), endcode(), gendata(), genfunct(), gliterals();
static void giz(), gizword(), giznull(), gizexpr();
static int gizptr(), gizconst();

static void gizlist();
static void gizbytes();
static void bytbeg(), wdalign(), outval(), outbyte(),
	outzbs(), outzwds();
static INT bytend();
#endif

/* Static layout is a streaming consumer operation. */
static void init_event_v64q(int, int, INT);

/* The return PC is at 0(SP) before the private argument shim on entry,
** and after fixed-frame teardown on exit. The GCC local instruction
** pointer representation of the caller uses LH 01100. Preserve the four ABI argument
** or result words across the ordinary two-argument profiling call.
** Raw physical instructions form a closed, balanced boundary; they do
** not alter the allocator's stackoffset or its register ownership. */
void
profilecall_v66f(int entering)
{
    extern SYMBOL *symfind(char *, int);
    SYMBOL *hook;
    flushcode();
    hook = symfind(entering ? "__cpfn" : "__cpfx", SYM_GENREF);
    outstr("\tPUSH 17,1\n\tPUSH 17,2\n\tPUSH 17,3\n\tPUSH 17,4\n"
           "\tMOVEI 1,");
    outmiref(curfn);
    outstr("\n\tHRRZ 2,-4(17)\n\tHRLI 2,01100\n\tPUSHJ 17,");
    outmiref(hook);
    outstr("\n\tPOP 17,4\n\tPOP 17,3\n\tPOP 17,2\n\tPOP 17,1\n");
}

/* Number of incoming GCC-ABI argument words reconstructed below the
** return PC for the current KCC-generated function.  The epilogue removes
** exactly these shim words before returning to the caller.
*/


/* Normalize GCC-ABI DImode argument pairs for KCC's internal
** high36:low35 representation.  GCC duplicates the sign into bit 35 of
** the low word; KCC arithmetic keeps that bit clear.  Stack-resident low
** words are normalized when loaded by gdimemload().
*/
static void
gccabi_normalize_dimode_regs(void)
{
    TYPE *p, *t;
    int cum, siz, lowreg;

    cum = (sizetype(curfn->Stype->Tsubt) > GCCABI_RET_REGS) ? 1 : 0;
    p = curfn->Stype->Tproto ? curfn->Stype->Tproto : curfn->Shproto;
    while (p && p->Tspec == TS_PARAM) {
        t = p->Tsubt;
        siz = sizetype(t);
        if (siz == 2 && tisdimode(t)) {
            lowreg = 0;
            if (cum < GCCABI_ARG_REGS - 1)
                lowreg = cum + 2;
            else if (cum == GCCABI_ARG_REGS - 1)
                lowreg = GCCABI_ARG_REGS;
            if (lowreg)
                gccabi_dimode_normalize_reg(lowreg);
        }
        cum += siz;
        p = p->Tproto;
    }
    flushcode();
}

/* GCCABI_ARG_PROLOGUE - Reconstruct KCC's internal parameter stack view.
**
** The external C ABI is the PDP-10 GCC ABI: the first four named scalar
** argument words arrive in AC1..AC4 and remaining words arrive on the
** stack.  KCC's existing expression generator still addresses parameters
** through its historical stack offsets.  Until that internal representation
** is removed, insert the register words below the return PC on entry.
**
** This is not an alternate ABI.  It is a private callee implementation
** detail; callers and externally visible functions use only the GCC ABI.
*/
static void
gccabi_arg_prologue(void)
{
    extern unsigned INT gccabi_entrymap_v64p(void);
    extern int gccabi_restack_v64n(int, unsigned INT, int);

    fnargregs = gccabi_restack_v64n(1, gccabi_entrymap_v64p(), 8);
}



/* Static inline bodies cannot be emitted eagerly: a function may never
** become reachable, and its calls or data references must not become
** link-time dependencies.  On hosted cross builds, spool each candidate's
** generated assembly to disk and keep only a small symbol-reference graph
** in RAM.  The graph contains references from ACTUALLY emitted machine
** operands, not the parser's pre-optimization Srefs counters.  This is
** particularly important for function-address comparisons and dead code.
** Native KGEN output remains unchanged until its own file-service spool
** integration is available; it must not gain an implicit hosted tmpfile.
*/
#if KCC_INLINE_SPOOL_V66M
struct inline_ref_v32 {
    struct inline_ref_v32 *next;
    SYMBOL *symbol;
};

struct inline_def_v32 {
    struct inline_def_v32 *next;
    struct inline_ref_v32 *refs;
    SYMBOL *symbol;
    long start;
    long length;
    int live;
};

static FILE *inline_spool_v32;
static FILE *inline_parent_v32;
static struct inline_def_v32 *inline_head_v32, *inline_tail_v32;
static struct inline_def_v32 *inline_active_v32;
static int inline_parent_segment_v32;

extern int kcc_inline_segment_v32(void);
extern void kcc_inline_set_segment_v32(int);

/* Called by CCOUT only for symbols appearing in actual assembly operands.
** References inside an inactive candidate must not mark global symbols
** live until that candidate itself becomes reachable.
*/
void
kcc_inline_ref_v32(SYMBOL *s)
{
    struct inline_ref_v32 *ref;

    if (s == NULL || (s->Sclass != SC_INTDEF && s->Sclass != SC_INTREF
      && s->Sclass != SC_EXTREF && s->Sclass != SC_XEXTREF
      && s->Sclass != SC_EXTDEF))
        return;

    if (inline_active_v32 == NULL) {
        s->Sflags |= SF_ASMREF;
        return;
    }
    if (s == inline_active_v32->symbol)
        return;
    for (ref = inline_active_v32->refs; ref; ref = ref->next)
        if (ref->symbol == s)
            return;
    ref = (struct inline_ref_v32 *)malloc(sizeof(*ref));
    if (ref == NULL) {
        int_error("KCC inline spool: cannot allocate dependency entry");
        return;
    }
    ref->symbol = s;
    ref->next = inline_active_v32->refs;
    inline_active_v32->refs = ref;
}

static int
kcc_inline_begin_v32(SYMBOL *s)
{
    struct inline_def_v32 *rec;

    if (inline_spool_v32 == NULL) {
        inline_spool_v32 = tmpfile();
        if (inline_spool_v32 == NULL) {
            int_error("KCC inline spool: cannot create temporary file");
            return 0;
        }
    }
    rec = (struct inline_def_v32 *)calloc(1, sizeof(*rec));
    if (rec == NULL || fseek(inline_spool_v32, 0L, SEEK_END) != 0) {
        free(rec);
        int_error("KCC inline spool: cannot append definition");
        return 0;
    }
    rec->start = ftell(inline_spool_v32);
    if (rec->start < 0) {
        free(rec);
        int_error("KCC inline spool: cannot determine output offset");
        return 0;
    }
    rec->symbol = s;
    if (inline_tail_v32)
        inline_tail_v32->next = rec;
    else
        inline_head_v32 = rec;
    inline_tail_v32 = rec;

    inline_parent_v32 = out;
    inline_parent_segment_v32 = kcc_inline_segment_v32();
    inline_active_v32 = rec;
    out = inline_spool_v32;
    kcc_inline_set_segment_v32(1);
    outstr("\n\t.text\n");
    return 1;
}

static void
kcc_inline_end_v32(void)
{
    long end;

    if (fflush(inline_spool_v32) != 0)
        int_error("KCC inline spool: failed writing definition");
    end = ftell(inline_spool_v32);
    if (end < inline_active_v32->start)
        int_error("KCC inline spool: invalid definition length");
    else
        inline_active_v32->length = end - inline_active_v32->start;
    out = inline_parent_v32;
    kcc_inline_set_segment_v32(inline_parent_segment_v32);
    inline_active_v32 = NULL;
}

/* Called just before OUTDONE: emit a closure of genuinely referenced
** candidate functions and their own references.  No AST is retained,
** and a recursive/cyclic static-inline call graph is handled by the
** monotone visited flag.  Replaying a definition is a raw disk copy;
** its reference edges were already recorded during code generation.
*/
void
kcc_inline_finish_v32(void)
{
    struct inline_def_v32 *rec, *next;
    struct inline_ref_v32 *ref, *rnext;
    int progress, emitted;
    char buf[1024];

    if (inline_spool_v32 == NULL)
        return;

    do {
        progress = 0;
        for (rec = inline_head_v32; rec; rec = rec->next) {
            if (rec->live ||
                (rec->symbol->Sflags & SF_INLINE_ONLY_V66M) ||
                (rec->symbol->Sclass != SC_EXTDEF &&
                 !(rec->symbol->Sflags & SF_ASMREF)))
                continue;
            rec->live = 1;
            ++progress;
            for (ref = rec->refs; ref; ref = ref->next)
                ref->symbol->Sflags |= SF_ASMREF;
        }
    } while (progress);

    emitted = 0;
    for (rec = inline_head_v32; rec; rec = rec->next) {
        long left;

        if (!rec->live)
            continue;
        if (fseek(inline_spool_v32, rec->start, SEEK_SET) != 0) {
            int_error("KCC inline spool: cannot read definition");
            break;
        }
        left = rec->length;
        while (left > 0) {
            size_t count = left > (long)sizeof(buf)
                ? sizeof(buf) : (size_t)left;
            if (fread(buf, 1, count, inline_spool_v32) != count
              || fwrite(buf, 1, count, out) != count) {
                int_error("KCC inline spool: failed replaying definition");
                left = 0;
                break;
            }
            left -= (long)count;
        }
        emitted = 1;
    }
    if (emitted) {
        outstr("\n\t.text\n");
        kcc_inline_set_segment_v32(1);
    }
    for (rec = inline_head_v32; rec; rec = next) {
        next = rec->next;
        for (ref = rec->refs; ref; ref = rnext) {
            rnext = ref->next;
            free(ref);
        }
        free(rec);
    }
    fclose(inline_spool_v32);
    inline_spool_v32 = NULL;
    inline_head_v32 = inline_tail_v32 = inline_active_v32 = NULL;
}
#endif /* KCC_INLINE_SPOOL_V66M */

/* GENCODE - Generate code/data from parse-tree node
*/
void
gencode(NODE *n)
{
    if (n)				/* Ignore null stmts/defs */
	switch (n->Nop) {
	    case N_DATA:
		if (!nerrors) gendata(n); 	/* Generate data definition */
		break;
	    case N_FUNCTION:
		if (!nerrors) {
#if KCC_INLINE_SPOOL_V66M
            SYMBOL *s = n->Nleft->Nleft->Nid;
            int deferred = ((HOST_UNIX && s->Sclass == SC_INTDEF &&
                             (s->Sflags & SF_INLINE)) ||
                            (cstdmode >= CSTD_C99 && ISO_INLINE_CANDIDATE_V66M(s)))
                ? kcc_inline_begin_v32(s) : 0;
#elif !KCC_PHASE_GEN
            if (cstdmode >= CSTD_C99 &&
                ISO_INLINE_CANDIDATE_V66M(n->Nleft->Nleft->Nid))
                error("ISO inline requires the KPARSE/KGEN pipeline on native KCC");
#endif
            if (!nerrors) genfunct(n);
#if KCC_INLINE_SPOOL_V66M
		    if (deferred)
		        kcc_inline_end_v32();
#endif
		}
                vlaclear_v12();          /* Release per-function VLA metadata */
#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
                ridlsym((SYMBOL *)NULL); /* Flush parser-owned local symbols */
#endif
                /* Split KGEN imports graph-owned symbols. The KIR reader
                ** releases them after gencode(), not the parser scope list. */
		break;
	    default:
		int_error("gencode: bad node %N", n);
 	}
}

/*
 * genfunct ()
 *
 * - Generate machine instruction code for function
 */

static
void
genfunct (NODE* n)
    {
    extern
    int		_word_cnt;	/* KAR-2/91, from CCOUT # wds in function */
    int		i;
    int		bltsave, nsave;
    VREG*	r;



    isr = 0;
    fninstrument_v66f = (n->Nflag & NF_INSTRUMENT_V66F) != 0;
    fnvla_v11 = (n->Nflag & NF_VLA) != 0;
#if !KCC_PHASE_GEN
    {
        INT summary = fn_summary_v63q(n);
        fndimodcalls = (int)(summary & FNSUM_COUNTS_V63Q);
        fnsavescr = (summary & (tgcpu <= TGCPU_KI ?
            FNSUM_EARLY_V63Q : FNSUM_LATE_V63Q)) != 0;
    }
#endif
    fnframesave = 0;
    /* Reserve one otherwise unused preserved AC for all eligible loops.
    ** It is not a VREG and never appears on the spill list. */
    fnindreg = 0;
    indptrreg = 0;
    indvarsym = indbasesym = NULL;
    if (_reg_count < R_PRESERVE_COUNT - (fnvla_v11 != 0)
      && fn_has_indloop(n->Nright)) {
        fnindreg = r_maxnopreserve + 1 + _reg_count;
    }
    nsave = n->Nreg + (fnindreg != 0);

    if (n->Nleft->Nright)		/* Any local-scope static data defs? */
	gendata(n->Nleft->Nright);	/* Yes, generate them first */

    codeseg ();				/* Ensure in code segment */
    inicode ();				/* Start making code */

    if (KCC_MLIST)
	{
	/* Emit definitions for register variables. */

	for (i = 0; i < _reg_count; i++)
	    {
	    outstr ("\t");
	    outid (Reg_Id[i]->Sname);
	    outstr ("=");
	    outnum (i + r_maxnopreserve + 1); /* FW 2A(47) */
	    outnl ();
	    }
	}

    outmidef(n->Nleft->Nleft->Nid);	/* Output function label */

    if (curfn != n->Nleft->Nleft->Nid)
	int_error("Bad funct Nid \"%S\"", n->Nleft->Nleft->Nid);

    if (fninstrument_v66f)
        profilecall_v66f(1);
    fnargregs = 0;
    bltsave = 0;
#if SYS_CSI
    if (n->Nleft->Nleft->Nid->Sflags & TF_INTERRUPT)
	{				/* FW 2A(52) */
	isr = 1;
	outiprolog ();
	}
    else
#endif
	{
	/* AC16 is KCC's reserved output scratch register and is call-preserved
	** by the external ABI.  Save only AC16 here.  Expansions that need AC15
	** preserve it locally, avoiding two extra prologue/epilogue words in the
	** common case on PDP-6, which has no native DMOVE/DMOVEM.
	*/
        if (fnabidirect)
            gccabi_normalize_dimode_regs();
        else
            gccabi_arg_prologue();
	if (fnsavescr)
	    {
	    code00(P_PUSH, R_SP, R_SCRREG);
	    flushcode();
	    ++stackoffset;
	    ++fnframesave;
	    }
	if (fnvla_v11)
	    {
	    code00(P_PUSH, R_SP, R_MAXREG);
	    flushcode();
	    ++stackoffset;
	    ++fnframesave;
	    }
	}

#if !HOST_DAIMOS
    if (profbliss)			/* for BLISS profiler */
	outprolog (curfn);		/* added 09/15/89 by MVS */
#endif

    if (nsave <= R_PRESERVE_COUNT)	/* Reg linkage */
	{
        /* If four consecutive preserved ACs are used and this
        ** function also has automatic storage, allocate both areas with
        ** one stack adjustment and save the AC block with BLT.  For four
        ** ACs without autos this would merely replace four PUSHes by four
        ** instructions, so keep the simpler/faster historical sequence.
        */
        bltsave = !isr && nsave == 4 && maxauto > 0;
	if (bltsave)
	    {
	    int first = 1 - nsave - maxauto;
	    int last = -maxauto;

	    code8(P_ADJSP, VR_SP, nsave + maxauto);
	    flushcode();
	    outstr("\tMOVEI\t0,");
	    outnum(first);
	    outstr("(17)\n\tHRLI\t0,");
	    outnum(r_maxnopreserve + 1);
	    outstr("\n\tBLT\t0,");
	    outnum(last);
	    outstr("(17)\n");
	    stackoffset += nsave + maxauto;
	    fnframesave += nsave;
	    }

        for (i = 0; i < nsave;  i++)
	    {
	    /* Preserve allocated AC10-AC14 for every normal C function.
	    ** Interrupt entry already saves the complete interrupted register
	    ** context in outiprolog().
	    */

	    if (!isr && !bltsave)
		{	
		code00 (P_PUSH, R_SP, i + r_maxnopreserve + 1); /* FW 2A(47) */
		flushcode();
	        ++stackoffset;
	        ++fnframesave;
	        oline++;
	        }
		
	    /* Initialize all reg parameters (often optimized away later) */

	    if (i < _reg_count && Reg_Id[i]->Sclass == SC_RARG)
	        {
		if (Reg_Id[i]->Sflags & SF_ABIREG)
		    code00(P_MOVE, Reg_Id[i]->Sreg, Reg_Id[i]->Svalue);
		else
		    {
		    r_preserve = i + r_maxnopreserve + 1; /* FW 2A(47) */
		    r = vrget();

		    /* ex:  MOVE argc,-1(SP) */

		    code12(P_MOVE, r, -(Reg_Id[i]->Svalue) - stackoffset);
		    vrfree(r);
		    }
	        }
	    }
	}
    
    if (maxauto && !bltsave)
	{				/* If any auto vars, */
	code8(P_ADJSP, VR_SP, maxauto);	/* make room for them on stack */
	stackoffset += maxauto;		/* and remember stack bumped */
        }

    if (fnvla_v11)
        {
        code00(P_MOVE, R_MAXREG, R_SP);
        flushcode();
        }

    genretinit(n->Nright);
    genstmt (n->Nright);		/* Generate code for body */
    if (!isr && !fnvla_v11 &&
        (maxauto > 0 || _reg_count > 0 || fnindreg || fnsavescr || fnargregs > 0))
	genretepilog(nsave);
    endcode ();				/* Wrap up code */

    if (vrbfun) 
	fprintf (outmsgs, "%d words\n", _word_cnt);

    _word_cnt = 0;

    if (KCC_MLIST && (oline > HDR_LINES))
	outpghdr();

}

/* INICODE - Common code generation inits
*/
static void
inicode(void)
{
    previous = NULL;
    codefnreset();
    litstrings = NULL;
    litnodes = NULL;
    looplabel = brklabel = NULL;
    stackoffset = maxcode = mincode = 0;
    vrinit();
}

/* ENDCODE - Common code generation wrap-ups
*/

static void
endcode(void)
{
    flushcode();	/* Flush out peephole buffer */
    gliterals();	/* Generate any accumulated literals */
    vrendchk();		/* Check to make sure no regs active */
}

/* GENDATA - Generate data definitions
**
** This routine is only called to process static-extent data definitions
** of global or local scope, as opposed to local-extent (automatic) defs
** which are generated by genadata() in CCGEN1.
** Note that the Ntype of the symbol's Q_IDENT node is never examined here;
** the symbol's Stype is used instead.  They are identical except for
** array and function names, when the Ntype is "pointer to <Stype>".
*/

static void
gendata(NODE *n)
{
    NODE *var;
    SYMBOL *s;

    for (; n != NULL; n = n->Nright) {
	if (n->Nop != N_DATA) {
	    int_error("gendata: bad N_DATA %N", n);
	    break;
	}
	if ((var = n->Nleft) != NULL) {	/* For each item on N_DATA list */
	    TYPE *t;
	    if (var->Nop != N_IZ) {
		int_error("gendata: bad datum %N", n);
		break;
	    }
	    s = var->Nleft->Nid;		/* get symbol */
	    for (t = s->Stype; t->Tspec == TS_ARRAY; t = t->Tsubt)
		 ; /* Get to bottom of array */
	    if (asmdialect == ASM_GAS && var->Nright == NULL)
		bssseg();			/* zero-filled data */
	    else if (!tisanyvolat(t) && tisconst(t))	/* If obj can be pure, */
		codeseg();			/* put it in pure code seg */
	    else dataseg();			/* Else ensure in data seg */
	    outmidef(s);			/* make label for variable */
	    giz(var->Nright, s->Stype, s);	/* do the initialization */
	}
    }
    gliterals();		/* Put literals into code (pure) segment */
}

/* GLITERALS - Emit all accumulated literals
**	Forces use of code segment as literals are expected to be pure,
**	although this is not mandatory.
*/
static void
gliterals(void)
{
    if (litstrings || litnodes) {		
	codeseg();
	flushcode();			/* Make sure all code forced out */
    }
    /* Do node literals first since they may generate more string literals! */
    while (litnodes != NULL) {
	outlab(litnodes->Nendlab);	/* Emit internal label */
	giz(litnodes->Nleft, litnodes->Nleft->Ntype, litnodes->Nendlab);
	if (!(litnodes->Nflag & NF_GLOBAL))
	    freelabel(litnodes->Nendlab);
	litnodes = litnodes->Nright;
    }
    while (litstrings != NULL) {	/* Output literal strings */
	outlab(litstrings->Nsclab);	/* Emit generated label */
	freelabel(litstrings->Nsclab);	/* and then can free it. */
	outstr("\t");			/* spaced out from string. */
        if (litstrings->Nflag & NF_STRWIDE) {
            int i;
            for (i = 0; i < litstrings->Nsclen; ++i)
                outval((INT)strlit_get(litstrings, i));
        } else {
            int i, width = elembsize(litstrings->Ntype);
            bytbeg(width);
            for (i = 0; i < litstrings->Nsclen; ++i) {
                unsigned INT v = strlit_get(litstrings, i);
                if (width == 6) v = tosixbit((int)v);
                outval((INT)v);
            }
            bytend();
        }
	outnl();				/* End with final newline */
	litstrings = litstrings->Nscnext;	/* chain through list */
    }
}

/* GIZ - Generate initialization value for an object
*/
static void
giz(NODE *n, TYPE *t, SYMBOL *s)
{
    if (n == NULL) {
	giznull(t);	/* nothing there, just make block */
	return;
    }

    switch (t->Tspec) {
    case TS_ARRAY:
    case TS_STRUCT:
    case TS_UNION:
	gizlist(n, t, s);
	return;

    default:				/* initializing simple object */
	gizword(n, t, s);		/* make just one or two words */
	return;
    }
}

/* GIZWORD - emit initialization for a simple var (not array or structure)
**	This closely follows the nisconst() routine in CCDECL which
**	checked for legality while parsing.
*/
static void
gizword(NODE *n, TYPE *t, SYMBOL *s)
{
    if (n->Nop == N_IZLIST) {		/* something in brackets? */
	if (n->Nright != NULL)		/* no more than one allowed */
	    int_error("gizword: izer mismatch for %S %N", s, n);
	gizword(n->Nleft, t, s);	/* Just use inner part */
    } else
	if (!gizconst(n))		/* Try new stuff.  If not constant, */
	    gizexpr(n, t);		/* sigh, make at runtime. */
}

/* GIZCONST - Returns true if expression is an allowable initializer constant,
**	with appropriate code generated.  Otherwise, caller must generate.
*/
/* Return value indicates something about the type of constant: */
#define CT_NOTCON 0	/* not a constant, caller must generate. */
#define CT_CON	1	/* definitely a constant (arith, or a cast pointer) */
#define CT_ADDR	2	/* address of some kind */
#define CT_FUNC	3	/* function address (cannot add or sub from this) */

static struct pointerval {
	SYMBOL *pv_id;		/* Identifier (if any) */
	INT pv_off;		/* Offset from identifier (words or bytes) */
	int pv_bsize;		/* Byte size of pointer (0 = word) */
} pv;


static INT
gizconst(NODE *e)
{
    INT res;
    NODE *diff = labeldiff_v61o(e);

    if (diff) {
        SYMBOL *left=diff->Nleft->Nxfsym;
        SYMBOL *right=diff->Nright->Nxfsym;
        int bits=tbitsize(e->Ntype);
        int flags=(tisbyte(e->Ntype)?1:0) | (tisunsign(e->Ntype)?2:0);
#if KCC_PHASE_GEN
        extern void kpcode_scalar_diff_v64w(SYMBOL *, SYMBOL *, int, int);
        kpcode_scalar_diff_v64w(left,right,bits,flags);
#else
        if (init_scalar_diff_v64w(left,right,bits,flags)!=0)
            jerr("Cannot emit initializer scalar difference");
#endif
        return CT_CON;
    }

    if (asmdialect == ASM_GAS) {
        unsigned INT addend;
        NODE *ptr = word36_init_v65h(e, &addend);
        if (ptr) {
            INT woff;
            pv.pv_id = NULL;
            pv.pv_off = pv.pv_bsize = 0;
            if (!gizptr(ptr) || !pv.pv_id) {
                jerr("Cannot resolve WORD36 initializer anchor");
                return CT_CON;
            }
            woff = pv.pv_off;
            if (pv.pv_bsize) {
                int slot = adjboffset(pv.pv_off, &woff,
                    TGSIZ_WORD / pv.pv_bsize);
                unsigned INT lh = ((TGSIZ_WORD - (slot+1)*pv.pv_bsize)
                    << 12) | (pv.pv_bsize << 6);
                addend += lh << 18;
            }
            addend = (addend + (unsigned INT)woff)
                & (unsigned INT)0777777777777;
#if KCC_PHASE_GEN
            {
                extern void kpcode_word36_v65h(SYMBOL *, INT);
                kpcode_word36_v65h(pv.pv_id, (INT)addend);
            }
#else
            if (init_word36_v65h(pv.pv_id, (INT)addend)!=0)
                jerr("Cannot emit WORD36 initializer");
#endif
            return CT_CON;
        }
    }

    switch(e->Nop) {

	case N_ICONST:
            if (tisbyte(e->Ntype)) {
                init_event_v64q(INIT_LAYOUT_SCALAR_V64W,
                    tbitsize(e->Ntype),e->Niconst);
                return CT_CON;
            }
	    if (tisdimode(e->Ntype))
		{
		INT hi, lo;

		dimode_iconst_words(e, &hi, &lo);
		outval(hi);
		outval(dimode_lo_abi(hi, lo));
		return CT_CON;
		}
	    /* Normal word value, drop through */
	/* FALLTHROUGH */
	case N_PCONST:
#if __MSDOS__
	    if (e->Ntype->Tflag & TF_UNSIGN)
		unsign_int = 1;	   /* used in outnum() called by outval() */
	    outval(e->Niconst);		/* Just emit integer constant */
	    unsign_int = 0;
#else    
	    outval(e->Niconst);		/* Just emit integer constant */
#endif
	    return CT_CON;		/* Say simple constant generated */

	case N_FCONST:			/* Invoke rtn from CCOUT */
            init_event_v64q(INIT_LAYOUT_ADVANCE_V64Q, 0,
                outflt(e->Ntype->Tspec, e->Nfpwords, 0));
	    return CT_CON;		/* Say simple constant generated */


	/* Only the most likely cast conversions are supported here,
	** the others aren't common enough to be worth the
	** extra trouble.
	*/
	case N_CAST:
	    if (e->Ncast == CAST_NONE)
		return gizconst(e->Nleft); /*Most trivial cast just pass on */
	    /* Qualification of an absolute word pointer does not change its
	    ** representation. Preserve the constant instead of generating a
	    ** .LINK constructor (not supported by the GAS/DAS startup ABI).
	    ** Do not fold byte, packed or representation-polymorphic casts.
	    */
	    if (e->Ncast == CAST_PT_PT && e->Nleft->Nop == N_PCONST
	      && !tisbytepointer(e->Ntype) && !tisbytepointer(e->Nleft->Ntype)
	      && !tispackedptr(e->Ntype) && !tispackedptr(e->Nleft->Ntype)
	      && !tismaybitptr(e->Ntype) && !tismaybitptr(e->Nleft->Ntype)
	      && !tisbitptr(e->Ntype) && !tisbitptr(e->Nleft->Ntype)
	      && e->Ntype->Tsubt->Tspec != TS_VOID
	      && e->Nleft->Ntype->Tsubt->Tspec != TS_VOID)
		return gizconst(e->Nleft);
	    else if (e->Ncast != CAST_PT_PT && e->Ncast != CAST_IT_PT)
		return CT_NOTCON;	/* Not a constant */
	    /* Drop through to check for ptr (most likely cast) */

	/* FALLTHROUGH */
	default:
	    if (e->Ntype->Tspec == TS_PTR) {	/* Is this a pointer? */
		pv.pv_id = NULL;		/* Initialize arg struct */
		pv.pv_off = pv.pv_bsize = 0;
		if ((res = gizptr(e)) != 0) {	/* Fill in the struct */
#if KCC_PHASE_GEN
                    outptr(pv.pv_id, pv.pv_bsize, pv.pv_off);
#else
                    if (init_pointer_v64w(pv.pv_id,pv.pv_bsize,pv.pv_off)!=0)
                        jerr("Cannot emit initializer pointer");
#endif
		    return res;
		}
	    }
    }
    return CT_NOTCON;		/* Must generate instructions */
}

/* Only external/static objects have a link-time address. */
static int
gizstatic_v64w(SYMBOL *s)
{
    switch (s->Sclass) {
    case SC_XEXTREF: case SC_EXLINK:
    case SC_EXTDEF: case SC_EXTREF:
    case SC_INTDEF: case SC_INTREF:
    case SC_INLINK: case SC_ISTATIC:
        return 1;
    default:
        return 0;
    }
}

/* GIZPTR - auxiliary for GIZCONST */
static int
gizptr(NODE *n)
{
    INT addoff, off;
    int i;
    TYPE *t;

	switch (n->Nop) {
	case N_PCONST:
	    /* The parser folds an explicit (void *)0 null pointer constant
	    ** into N_PCONST before an assignment conversion may wrap it in a
	    ** CAST_PT_PT node.  Preserve zero as a link-time constant instead
	    ** of falling back to a runtime initializer.
	    */
	    if (n->Niconst == 0) {
		pv.pv_id = NULL;
		pv.pv_off = 0;
		pv.pv_bsize = 0;
		return CT_ADDR;
	    }
	    return CT_NOTCON;

	case N_COMPLIT:
	    /* A file-scope compound literal is a static unnamed object.
	    ** Queue its initializer on the existing literal list the first
	    ** time its address is needed, using the symbol's internal label.
	    */
	    if (n->Nleft == NULL || n->Nleft->Nop == N_DATA
	      || n->Nright == NULL || n->Nright->Nop != Q_IDENT)
		return CT_NOTCON;
	    pv.pv_id = n->Nright->Nid;
	    if (!pv.pv_id->Sinit) {
		litnodes = ndeflr(N_LITIZ, n->Nleft, litnodes);
		litnodes->Nendlab = pv.pv_id->Ssym;
		litnodes->Nflag |= NF_GLOBAL;
		pv.pv_id->Sinit = 1;
	    }
	    if (tisbytearray(pv.pv_id->Stype))
		pv.pv_bsize = elembsize(pv.pv_id->Stype);
	    return CT_ADDR;

	case N_CAST:
	    switch ((int) n->Ncast) {
		case CAST_IT_PT:
		    /* A null pointer constant remains the all-zero pointer in
		    ** every KCC pointer representation.  This case matters for
		    ** hosted bootstrap builds because the self-host <stddef.h>
		    ** spells NULL as (void *)0.  Treating that as non-constant
		    ** forced GIZEXPR to emit a historical .LINK constructor.
		    */
		    if (n->Nleft != NULL
		      && (n->Nleft->Nop == N_ICONST || n->Nleft->Nop == N_PCONST)
		      && n->Nleft->Niconst == 0) {
			pv.pv_id = NULL;
			pv.pv_off = 0;
			pv.pv_bsize = 0;
			return CT_ADDR;
		    }
		    return CT_NOTCON;

		case CAST_PT_PT:	/* Only ptr-ptr supported */
		    i = gizptr(n->Nleft);	/* Get values for operand */
		    if (i == CT_FUNC		/* Function addr?  If so, */
		      && n->Ntype->Tspec == TS_PTR	/* and converting to */
		      && n->Ntype->Tsubt->Tspec == TS_FUNCT)	/* same, */
			return CT_FUNC;		/* No further conv needed! */

		    if (i != 2)		/* Only normal addrs allowed now */
			return CT_NOTCON;

		    /* A packed pointer entering a representation-polymorphic
		    ** object uses the existing S=1 logical address, not the
		    ** native element-size byte pointer.  Its offset is in bits.
		    */
		    if (tispackedptr(n->Nleft->Ntype) && tismaybitptr(n->Ntype)) {
			if (pv.pv_bsize == TGSIZ_CHAR) {
			    pv.pv_off *= TGSIZ_CHAR;
			    pv.pv_bsize = 1;
			}
			return CT_ADDR;
		    }
		    if (tismaybitptr(n->Ntype) && pv.pv_bsize == 1)
			return CT_ADDR;

		    /* First see whether a conversion is actually needed */
		    i = elembsize(n->Ntype);	/* Desired bytesize of ptr */
		    if (i == 0) {		/* Casting to (void *)? */
			if (tischarpointer(n->Nleft->Ntype)) /* from (char*)?*/
			    return CT_ADDR;	/* Yes, no change */
			i = TGSIZ_CHAR;		/* Else cvt to this bsize */
		    } else if (!elembsize(n->Nleft->Ntype)) { /* fm (void*)? */
			if (tischarpointer(n->Ntype))	      /* to (char*)?*/
			    return CT_ADDR;	/* Yes, no change */
		    }
		    if (i >= TGSIZ_WORD || (n->Ntype->Tsubt->Tspec != TS_VOID
		      && !tisbytepointer(n->Ntype))) i = 0;
		    if (i == pv.pv_bsize)	/* If already OK, */
			return CT_ADDR;		/* just return success */

		    /* Different sizes.  Check to see if boundaries match.
		    ** This takes care of 9<->18 bit conversions
		    ** (as well as any others)
		    */
		    if (i && pv.pv_bsize) {	/* Both are byte ptrs? */
			if (pv.pv_bsize < i && (i%pv.pv_bsize == 0)) {
			    pv.pv_off /= (i/pv.pv_bsize);
			    pv.pv_bsize = i;
			    return CT_ADDR;
			}
			if (i < pv.pv_bsize && (pv.pv_bsize%i == 0)) {
			    pv.pv_off *= (pv.pv_bsize/i);
			    pv.pv_bsize = i;
			    return CT_ADDR;
			}
		    }

		    /* Odd sizes.  First must always cvt to a word pointer */
		    if (pv.pv_bsize) {
			pv.pv_off /= (TGSIZ_WORD/pv.pv_bsize);
			pv.pv_bsize = 0;
		    }
		    /* Casting to byte ptr of some kind? */
		    if (i && (i < TGSIZ_WORD)) {
			pv.pv_off *= (TGSIZ_WORD/i);
			pv.pv_bsize = i;
		    }
		    return CT_ADDR;

		default:		/* Only ptr-to-ptr supported for now */
		    break;
	    }
	    return CT_NOTCON;


	case N_SCONST:
	    pv.pv_id = n->Nsclab = newlabel();	/* Get fwd lab for later use */
	    n->Nscnext = litstrings;	/* Link on string stack */
	    litstrings = n;		/* Now on stack */
	    pv.pv_bsize = (n->Nflag & NF_STRWIDE) ? 0 : elembsize(n->Ntype);
	    return CT_ADDR;			/* Say address generated */

	case N_ACONST:
	    pv.pv_id = n->Nxfsym;
	    /* GNU label values have type void *.  Use the same C-byte
	    ** coordinates as void-pointer arithmetic, also in static tables. */
	    pv.pv_off = 0;
	    pv.pv_bsize = TGSIZ_CHAR;
	    return CT_ADDR;

	case Q_IDENT:
		/* Identifier.  See documentation for Q_IDENT in cctoks.h
		** for explanation of this method of testing.
		*/
	    pv.pv_id = n->Nid;			/* Remember it */
	    switch (n->Nid->Stype->Tspec) {
		case TS_FUNCT:			/* Function address */
		    return CT_FUNC;		/* Say function address */
		case TS_ARRAY:			/* Array address */
		    if (tisbytearray(n->Nid->Stype))	/* If byte array, */
			pv.pv_bsize = elembsize(n->Nid->Stype);	/* set size */
		    return CT_ADDR;		/* Say array address */
	        default:
	            ;	/* do nothing */
	    }
	    return CT_NOTCON;			/* Barf */

	case N_ADDR:
	    switch (n->Nleft->Nop) {
		case N_SCONST:
        case N_COMPLIT:		/* address of static compound literal */
		    return gizptr(n->Nleft);

		case N_PTR:			/* &(*()) is no-op */
		    return gizptr(n->Nleft->Nleft);

#if 0
		/* Allow for conversion of arrays generated by subscripting */
		case Q_PLUS:
		    if (n->Nleft->Ntype->Tspec == TS_ARRAY)
			return gizptr(n->Nleft);	/* OK, continue */
		    return CT_NOTCON;			/* Not array, fail */
#endif

		/* Structure hair.
		** For MEMBER (->) the Nleft must be a constant address.
		**	Can just apply nisconst to this.
		** For DOT (.) the Nleft can be anything that evaluates into
		**	a static structure.  We assume this is only possible
		**	with either Q_IDENT, or N_PTR of a struct addr.
		*/
		case Q_DOT:
		    if (tisbitf(n->Nleft->Ntype))	/* No bitfield ptrs */
			return CT_NOTCON;
		    switch (n->Nleft->Nleft->Nop) {
			case Q_IDENT:
                            if (gizstatic_v64w(n->Nleft->Nleft->Nid)) {
                                pv.pv_id = n->Nleft->Nleft->Nid;
                                goto dostruct;
                            }
			    break;
			case N_PTR:
			    if (gizptr(n->Nleft->Nleft->Nleft) == CT_ADDR)
				goto dostruct;
			    break;
			default:
			    ;	/* do nothing */
		    }
		    return CT_NOTCON;			/* Otherwise fail. */

		case Q_MEMBER:
		    if (tisbitf(n->Nleft->Ntype)	/* No bitfield ptrs */
		      || gizptr(n->Nleft->Nleft) != CT_ADDR)
			return CT_NOTCON;
		dostruct:
		    /* Decode packed layout markers before ordinary hardware P/S
		    ** fields.  074/075 encode bit offsets, while 077 encodes
		    ** C-byte offsets.  Their zero S field is not a byte size.
		    */
		    off = n->Nleft->Nxoff;
		    if (off < 0) {
			unsigned INT code = (unsigned INT)(-off);
			int marker = (int)(code & 07777L);
			if (marker == 07400L || marker == 07500L || marker == 07700L) {
			    INT bit = (INT)(code >> 12);
			    if (marker == 07700L)
				bit *= TGSIZ_CHAR;
			    /* A packed aggregate base is either a word address,
			    ** a native 9-bit address or an exact S=1 address.
			    */
			    if (pv.pv_bsize != 0 && pv.pv_bsize != TGSIZ_CHAR
			      && pv.pv_bsize != 1)
				return CT_NOTCON;
			    bit += pv.pv_off * (pv.pv_bsize ? pv.pv_bsize : TGSIZ_WORD);
			    if (marker == 07400L || tisbitptr(n->Ntype)
			      || tismaybitptr(n->Ntype) || bit % TGSIZ_CHAR) {
				pv.pv_bsize = 1;
				pv.pv_off = bit;
			    } else {
				pv.pv_bsize = TGSIZ_CHAR;
				pv.pv_off = bit / TGSIZ_CHAR;
			    }
			    return CT_ADDR;
			}
		    }
		    if (pv.pv_bsize)	/* Structaddr never a byteptr */
			return CT_NOTCON;
		    if (off < 0) {	/* Byte object? */
    /* Bug fix 'off' to '-off' by TEA, KAR 12/90 see fldsize() in ccdecl.c */
			pv.pv_bsize = (int) -off & 077;	/* Get byte size */
			pv.pv_off += (-off >> 12);	/* Add wd offset */
			pv.pv_off *= TGSIZ_WORD/pv.pv_bsize;
			pv.pv_off += (((-off)>>6)&077) / pv.pv_bsize;
		    } else if (tisbytearray(n->Nleft->Ntype)) {
			pv.pv_bsize = elembsize(n->Nleft->Ntype);
			pv.pv_off += off;	/* # of words offset */
			pv.pv_off *= TGSIZ_WORD/pv.pv_bsize;

		    } else {
			pv.pv_off += off;	/* # of words offset */
		    }
		    return CT_ADDR;

		case Q_IDENT:	/* Addr OK if of external or static */
			/* Needn't test type since parser checks it while
			** parsing "&" to verify not function or array.
			*/
                    if (gizstatic_v64w(n->Nleft->Nid)) {
                        pv.pv_id = n->Nleft->Nid;	/* Remember ident */
                            if (n->Nleft->Ntype->Tspec == TS_VOID) {
                                /* External linker symbol: first C byte. */
                                pv.pv_bsize = TGSIZ_CHAR;
                                pv.pv_off = 0;
                            } else if (tisbytearray(n->Nleft->Ntype)) {
                                /* Array base, unlike a scalar byte object,
                                ** starts at the first packed element. */
                                pv.pv_bsize = elembsize(n->Nleft->Ntype);
                                pv.pv_off = 0;
                            } else if (tisbyte(n->Nleft->Ntype)) {
				/* Single bytes are right-justified */
				pv.pv_bsize = (int) tbitsize(n->Nleft->Ntype);
				pv.pv_off = (TGSIZ_WORD/pv.pv_bsize) - 1;
			    }
			    return CT_ADDR;
                    }
		    return CT_NOTCON;		/* Bad storage class */
	    default:
	        ;	/* do nothing */
	    }
	    return CT_NOTCON;			/* Bad use of & */

	/* Non-atomic expression checks, for plus and minus. */
	case Q_PLUS:
	    if (n->Nleft->Nop == N_ICONST		/* Integ constant */
		&& gizptr(n->Nright) == CT_ADDR) {	/* + address */
		    addoff = n->Nleft->Niconst;
		    t = n->Nright->Ntype;		/* Ptr has this type */
	     } else if (n->Nright->Nop == N_ICONST	/* Integ constant */
		&& gizptr(n->Nleft) == CT_ADDR) {	/* Address */
		    addoff = n->Nright->Niconst;
		    t = n->Nleft->Ntype;
	    } else return CT_NOTCON;

	    /* Use the same element stride as runtime pointer arithmetic.
	    ** A polymorphic constant already has a known representation.
	    */
	doadd:
	    if (pv.pv_bsize == 1 && (tisbitptr(t) || tismaybitptr(t))) {
		if (tispacked(t->Tsubt))
		    addoff *= t->Tsubt->Tbytes * TGSIZ_CHAR;
		else
		    addoff *= ((tbitsize(t->Tsubt) + TGSIZ_CHAR - 1)
			       / TGSIZ_CHAR) * TGSIZ_CHAR;
	    } else
		addoff *= sizeptobj(t);
	    pv.pv_off += addoff;
	    return CT_ADDR;

	case Q_MINUS:
	    if (n->Nright->Nop == N_ICONST	/* minus integ constant */
		&& gizptr(n->Nleft) == CT_ADDR) {	/* Address */
		addoff = - n->Nright->Niconst;
		t = n->Nleft->Ntype;
		goto doadd;
	    }
	    break;

	default:		/* Anything else just fails */
	    break;
    }
    return CT_NOTCON;
}

/* GIZNULL - Initialize an object to nothing.
*/
static void
giznull(TYPE *t)
{
    INT i;

    if ((i = sizetype(t)) <= 0)
#if SYS_CSI		/* 9/91, detect int a[]; that's never completed */
        if (i == 0)
            error("Missing size for definition of global non-external array");
        else
#endif
	    int_error("giznull: Bad BLOCK: %ld", (INT) i);
    else outzwds(i);
}

/* GIZEXPR - Generate code to initialize a static object at runtime.
**	Normally this should never be needed, but the capability is
**	kept here in case the need for cross-compiling ever comes up.
** Note: This will not work for initializing code-segment objects
** that are part of a larger object.  To work right, the init code gen
** needs to be deferred until the top-level object is done.  Don't bother
** fixing this unless it turns out we someday need it.
*/
static void
gizexpr(NODE *n, TYPE *t)
{
    static SYMBOL s;			/* Static to avoid re-initialization */
    SYMBOL *lnk;
    int oseg;

    s.Sclass = SC_ISTATIC;		/* Set up temp sym for loc to init */
    s.Stype = t;			/* Type for gaddress() & ndefident() */
    s.Ssym = newlabel();		/* Get an internal sym */
    outlab(s.Ssym);			/* and emit it directly */
    memcpy(s.Sname, s.Ssym->Sname, strlen(s.Ssym->Sname) + 1);	/* In case of debugging, copy name */
    giznull(t);				/* Emit space for the stuff to init */

    oseg = codeseg();			/* Switch to code segment */
    inicode();				/* Initialize for code generation */
    lnk = newlabel();			/* Get a label for linkage */
    outlab(lnk);			/* and emit it directly */
    if (asmdialect == ASM_GAS)
	outstr("\t.space 4\n");
    else
	outstr("\tBLOCK\t1\n");		/* Make space for linkage */

    /* Fake up an assignment expression setting this symbol */
    n = ndef(Q_ASGN, t, 0, ndefident(&s), n);	/* Use temp for Q_IDENT sym */
    genxrelease(n);			/* Generate code for assignment */

    code6(P_SKIP+POF_ISSKIP+POS_SKPE, VR_RETVAL, lnk); /* see if more inits */
    codemdx(P_JRST, 0, NULL, 1, R_RETVAL);	/* yes, chain to the next */
    code5(P_POPJ, VR_SP);			/* no, back to runtime init */
    endcode();				/* emit literals if any */

    outstr("\t.LINK\t1,");		/* start making link pseudo-op */
    outmiref(lnk);			/* linking through top of routine */
    outnl();				/* finish it off */
    prevseg(oseg);			/* back to previous segment */

    freelabel(s.Ssym);			/* no longer need labels */
    freelabel(lnk);			/* so give them back to freelist */
}

/* GIZLIST - initialize static (not auto) array/struct/union from list
*/
static void
gizlist(NODE *n, TYPE *t, SYMBOL *s)	/* N_IZLIST to initialize from */
{
    SYMBOL *sm;
    INT nelts, elwds;
    INT wdsleft;

    /* GNU packed aggregates have an exact C-byte extent that may not be a
    ** whole 36-bit word.  Emit arrays of them as one continuous 9-bit byte
    ** stream; otherwise the ordinary recursive initializer would word-align
    ** every element and destroy the packed array stride.
    */
    if ((tispacked(t) && (t->Tspec == TS_STRUCT || t->Tspec == TS_UNION))
      || (t->Tspec == TS_ARRAY && gizpackedtype(t->Tsubt))) {
        init_event_v64q(INIT_LAYOUT_SCOPE_V64Q, TGSIZ_CHAR, 1);
        gizpacked(n, t, s);
        init_event_v64q(INIT_LAYOUT_UNSCOPE_V64Q, 0, 0);
        return;
    }

    /* KCC does not have a distinct complete zero-length array type:
    ** Tsize == 0 also denotes an incomplete array.  Reject an empty
    ** initializer that cannot determine its bound, rather than silently
    ** emitting a zero-sized object or reporting an internal error. */
    if (t->Tspec == TS_ARRAY && t->Tsize == 0 && n != NULL
      && n->Nop == N_IZLIST && n->Nleft == NULL
      && n->Nright == NULL) {
	error("Empty array initializer cannot determine array size");
	return;
    }

    if ((wdsleft = sizetype(t)) <= 0) {		/* Paranoia */
	int_error("gizlist: bad size: %ld %N", (INT) wdsleft, n);
	return;					/* Don't try to fill out */
    }
    if (n->Nop != N_IZLIST) {			/* More paranoia */
	int_error("gizlist: not N_IZLIST %N", n);
	gizword(n, t, s);			/* Emit object expr anyway */
	return;					/* Nothing left on list */
    }

    switch (t->Tspec) {
    case TS_ARRAY:
	if (tisbytearray(t)) {		/* Array of bytes? */
	    gizbytes(n, t, s, 0);	/* Yep, go handle top-lev bytearray */
	    return;			/* Nothing left */
	}
        /* Only a wide character array consumes the literal's contents.
        ** A pointer array instead needs relocatable literal addresses. */
        if (t->Tsubt->Tspec == TS_INT && n->Nleft
          && n->Nleft->Nop == N_SCONST && (n->Nleft->Nflag & NF_STRWIDE)) {
            INT i;
            NODE *str = n->Nleft;
            for (i = 0; i < (INT)t->Tsize && i < str->Nsclen; ++i)
                outval((INT)strlit_get(str, (int)i));
            outzwds(wdsleft - i);
            return;
        }
	nelts = t->Tsize;		/* Get # elements in array */
	t = t->Tsubt;			/* Use member type from now on */
	elwds = sizetype(t);		/* Find # wds per element */
	for (; n && --nelts >= 0; n = n->Nright, wdsleft -= elwds)
	    giz(n->Nleft, t, s);	/* Initialize the element */
	break;

    case TS_UNION:
	if (n->Nright) {	/* Union izer should have only 1 element! */
	    int_error("gizlist: > 1 union izer %N", n);
	    n->Nright = NULL;	/* Merciless clobberage to recover */
	}
	sm = n->Nizmem ? n->Nizmem : t->Tsmtag->Ssmnext;
	goto gizstruct;

    case TS_STRUCT:
	sm = t->Tsmtag->Ssmnext;	/* Struct has tag */
    gizstruct:
        init_event_v64q(INIT_LAYOUT_STRUCT_V64Q, 0, wdsleft);
        for (; n && sm; n = n->Nright, sm = sm->Ssmnext) {
            INT o = sm->Ssmoff;
            int bits = 0;

            if (o < 0 && ((-o)&07777L) == 07300L)
                bits = tbitsize(sm->Stype);
            init_event_v64q(INIT_LAYOUT_MEMBER_V64Q, bits, o);
            if (bits) {
                gizfieldbits_v61i(n->Nleft, bits);
                continue;
            }
            if (o >= 0) {
                giz(n->Nleft, sm->Stype, sm);
                continue;
            }
            bits = (int)((-o)&077);

	    if (tisbytearray(sm->Stype))
		gizbytes(n->Nleft, sm->Stype, sm, 1);
	    else if (n->Nleft == NULL)
		outbyte(0L, bits);
	    else {
                NODE *diff = labeldiff_v61o(n->Nleft);
                if (diff) outdiffbits_v61o(diff, bits);
                else {
                    if (n->Nleft->Nop != N_ICONST)
                        int_error("gizlist: bitf izer not iconst %N", n);
                    outbyte(n->Nleft->Niconst, bits);
                }
	    }
	}
        if (n)
            int_error("gizlist: too many struct initializers %N", n);
        init_event_v64q(INIT_LAYOUT_FINISH_V64Q, 0, 0);
        return;

    default:
	int_error("gizlist: bad izer type: %d %N", t->Tspec, n);
	return;
    }

    /*
    ** Fill out remains of initializer.
    **
    ** We might have run off the end of our initializer before coming to
    ** the end of the array or structure we were initializing.  In that
    ** case, we are supposed to fill the rest with zeros; this is done
    ** by counting how much space we have and making a BLOCK that long.
    */
    if (n || wdsleft < 0) {
	int_error("gizlist: too many izers (wlft: %ld) %N", (INT) wdsleft, n);
	return;
    }
    if (wdsleft)
	outzwds(wdsleft);
}

/* GIZPACKEDTYPE - true if a static initializer can be emitted as one exact
** 9-bit byte stream.  The current packed layout accepts integral scalar
** members; arrays of such packed structs inherit the same representation.
*/
static int
gizpackedtype(TYPE *t)
{
    if (t == NULL) return 0;
    if (tispacked(t)) return 1;
    if (t->Tspec == TS_ARRAY)
        return tisinteg(t->Tsubt) || gizpackedtype(t->Tsubt);
    return 0;
}

/* GIZPACKEDBITS - exact number of bits emitted for one packed object.
** Bit-fields consume exactly their declared width.  Ordinary scalar values
** retain their ceil(width/9) storage extent.  Packed aggregates include
** their trailing padding up to Tbytes so arrays preserve their C stride.
*/
static INT
gizpackedbits(TYPE *t)
{
    INT bits;

    if (t == NULL) return 0;
    if (tisbitf(t)) return tbitsize(t);
    if (tispacked(t)) return t->Tbytes * TGSIZ_CHAR;
    if (t->Tspec == TS_ARRAY)
        return t->Tsize * gizpackedbits(t->Tsubt);
    bits = tbitsize(t);
    return ((bits + TGSIZ_CHAR - 1) / TGSIZ_CHAR) * TGSIZ_CHAR;
}

/* Emit a resolved bit run; KOPT owns its physical cursor. */
static void
gizpackedputbits(unsigned INT v, int bits)
{
    if (bits > 0)
        init_event_v64q(INIT_LAYOUT_BITS_V64Q, bits, (INT)v);
}

/* A wide field is a contiguous physical stream, not the two-word
** arithmetic ABI representation. Emit high payload then low35,
** omitting the duplicated ABI sign bit entirely. */
static void
gizfieldbits_v61i(NODE *n, int bits)
{
    INT hi = 0, lo = 0;

    if (n != NULL) {
        NODE *diff = labeldiff_v61o(n);
        if (diff && bits <= TGSIZ_WORD) {
            outdiffbits_v61o(diff, bits);
            return;
        }
        if (n->Nop != N_ICONST) {
            int_error("bitfield initializer not integer constant %N", n);
        } else if (bits > TGSIZ_WORD) {
            dimode_iconst_words(n, &hi, &lo);
        } else
            lo = n->Niconst;
    }
    if (bits > TGSIZ_WORD) {
        gizpackedputbits((unsigned INT)hi, bits - 35);
        bits = 35;
    }
    gizpackedputbits((unsigned INT)lo, bits);
}

/* GIZPACKEDSCALAR - emit one integral packed member in the exact bit stream.
** Bit-fields occupy exactly their declared width.  Ordinary scalar members
** occupy ceil(width/9) C address units, so any spare low bits in the last
** unit are emitted as zero padding.  This also works when the member itself
** starts at a non-byte-aligned position.
*/
static void
gizpackedscalar(NODE *n, TYPE *t, SYMBOL *s)
{
    unsigned INT v;
    int bits, storebits;

    if (n != NULL && n->Nop == N_IZLIST) {
        if (n->Nright != NULL)
            int_error("gizpackedscalar: izer mismatch for %S %N", s, n);
        n = n->Nleft;
    }

    bits = tbitsize(t);
    if (tisbitf(t)) {
        gizfieldbits_v61i(n, bits);
        return;
    }
    storebits = tisbitf(t) ? bits
                           : ((bits + TGSIZ_CHAR - 1) / TGSIZ_CHAR) * TGSIZ_CHAR;
    if (n == NULL) {
        gizpackedputbits(0, storebits);
        return;
    }
    {
        NODE *diff = labeldiff_v61o(n);
        if (diff) {
            outdiffbits_v61o(diff, bits);
            if (storebits > bits) gizpackedputbits(0, storebits - bits);
            return;
        }
    }
    if (n->Nop != N_ICONST && n->Nop != N_PCONST) {
        error("GNU packed static scalar initializer must be an integer constant");
        gizpackedputbits(0, storebits);
        return;
    }

    v = (unsigned INT)n->Niconst;
    gizpackedputbits(v, bits);
    if (storebits > bits)
        gizpackedputbits(0, storebits - bits);
}

/* GIZPACKED - emit a packed struct, or an array of packed structs, without
** inserting word alignment between members/elements.
*/
static void
gizpacked(NODE *n, TYPE *t, SYMBOL *s)
{
    SYMBOL *sm;
    INT leftbits;

    if (t->Tspec == TS_ARRAY) {
        INT i, nelts = t->Tsize;
        TYPE *et = t->Tsubt;
        NODE *q = n;

        if (q != NULL && q->Nop != N_IZLIST) {
            int_error("gizpacked: array izer not list %N", q);
            gizpackedputbits(0, (int)gizpackedbits(t));
            return;
        }
        if (q && q->Nleft && q->Nleft->Nop == N_SCONST) {
            NODE *str = q->Nleft;

            if ((tischar(et) && !(str->Nflag & NF_STRWIDE))
              || (et->Tspec == TS_INT && (str->Nflag & NF_STRWIDE))) {
                int bits = tbitsize(et);
                int pad = (int)gizpackedbits(et) - bits;

                /* A string initializes array elements, not one scalar.
                ** Keep the packed stride and include the terminator only
                ** when it fits. Zero-fill the remaining elements. */
                for (i = 0; i < nelts; ++i) {
                    unsigned INT v = 0;
                    if (i < str->Nsclen) {
                        v = strlit_get(str, (int)i);
                        if (bits == 6) v = tosixbit((int)v);
                    }
                    gizpackedputbits(v, bits);
                    if (pad) gizpackedputbits(0, pad);
                }
                return;
            }
        }
        for (i = 0; i < nelts; ++i) {
            if (q != NULL) {
                gizpacked(q->Nleft, et, s);
                q = q->Nright;
            } else
                gizpackedputbits(0, (int)gizpackedbits(et));
        }
        if (q != NULL)
            int_error("gizpacked: too many array initializers %N", q);
        return;
    }

    if (!tispacked(t) || (t->Tspec != TS_STRUCT && t->Tspec != TS_UNION)) {
        gizpackedscalar(n, t, s);
        return;
    }
    if (n != NULL && n->Nop != N_IZLIST) {
        int_error("gizpacked: struct izer not list %N", n);
        gizpackedputbits(0, t->Tbytes * TGSIZ_CHAR);
        return;
    }

    if (t->Tspec == TS_UNION) {
        NODE *q = n;
        sm = (q != NULL && q->Nizmem != NULL)
             ? q->Nizmem : t->Tsmtag->Ssmnext;
        if (sm == NULL) {
            gizpackedputbits(0, t->Tbytes * TGSIZ_CHAR);
            return;
        }
        if (q != NULL)
            q = q->Nleft;
        if (gizpackedtype(sm->Stype))
            gizpacked(q, sm->Stype, sm);
        else
            gizpackedscalar(q, sm->Stype, sm);
        leftbits = t->Tbytes * TGSIZ_CHAR - gizpackedbits(sm->Stype);
        if (leftbits > 0)
            gizpackedputbits(0, (int)leftbits);
        return;
    }

    leftbits = t->Tbytes * TGSIZ_CHAR;
    sm = t->Tsmtag->Ssmnext;
    for (; sm != NULL; sm = sm->Ssmnext) {
        INT mbits = gizpackedbits(sm->Stype);
        if (n != NULL) {
            if (gizpackedtype(sm->Stype))
                gizpacked(n->Nleft, sm->Stype, sm);
            else
                gizpackedscalar(n->Nleft, sm->Stype, sm);
            n = n->Nright;
        } else
            gizpackedputbits(0, (int)mbits);
        leftbits -= mbits;
    }
    if (n != NULL)
        int_error("gizpacked: too many struct initializers %N", n);
    if (leftbits > 0) gizpackedputbits(0, (int)leftbits);
}

/* GIZBYTES - Initialize byte array
**	May already be in byte mode.
*/
static void
gizbytes(NODE *izl, TYPE *t, SYMBOL *s, int lev) /* Level (0 is top level) */
{
    register NODE *n = izl;
    INT nbs = sizearray(t);	/* # of bottom elements (bytes) in array */
    INT i;

    /* A missing designated slot means zero-initialize the complete byte
    ** object at this level.  Sparse designated arrays deliberately carry
    ** such NULL slots in their normalized N_IZLIST representation.
    */
    if (n == NULL) {
	if (lev == 0) init_event_v64q(INIT_LAYOUT_SCOPE_V64Q, elembsize(t), 0);
	outzbs(nbs);
	if (lev == 0) init_event_v64q(INIT_LAYOUT_UNSCOPE_V64Q, 0, 0);
	return;
    }

    if (n->Nop != N_IZLIST) {
	int_error("gizbytes: izer not list %N", n);
	return;
    }
    if (lev == 0)
	init_event_v64q(INIT_LAYOUT_SCOPE_V64Q, elembsize(t), 0);
    for (n = izl; n; n = n->Nright) {
	if (n->Nleft == NULL) {
	    i = sizearray(t->Tsubt);
	    outzbs(i);
	    nbs -= i;
	    continue;
	}
	switch (n->Nleft->Nop) {
	    case N_ICONST:		/* Single byte */
		outval(n->Nleft->Niconst);
		nbs--;			/* count off */
		break;
	    case N_SCONST:		/* String literal */
		if (izl != n || n->Nright) {	/* Must be only thing! */
		    int_error("gizbytes: str not sole node %N", n);
		}
                i = nbs > n->Nleft->Nsclen ? n->Nleft->Nsclen : nbs;
                nbs -= i;
                {
                    int j;
                    for (j = 0; j < i; ++j) {
                        unsigned INT v = strlit_get(n->Nleft, j);
                        init_event_v64q(INIT_LAYOUT_STRING_V64Q, 0, (INT)v);
                    }
                }
		break;
	    case N_IZLIST:		/* Subarray */
		gizbytes(n->Nleft, t->Tsubt,s, lev+1);	/* Do recursively */
		nbs -= sizearray(t->Tsubt);	/* Done with subarray bytes */
		break;
	    default:
                {
                    NODE *diff = labeldiff_v61o(n->Nleft);
                    if (diff) {
                        outbyteprefix_v61o();
                        outdiff_v61o(diff, 0);
                        nbs--;
                    } else int_error("gizbytes: bad izer for %S %N", s, n);
                }
	}
    }

    /*
    ** Initialization done, fill out rest of array.
    ** Our array might be a subarray of some other char array,
    ** so we must be prepared to leave a ragged end.
    */
    if (nbs > 0)		/* Not enough elements? */
	outzbs(nbs);		/* Fill up this many zero bytes */
    else if (nbs < 0)
	int_error("gizbytes: too many izers, %S", s);

    if (lev == 0)
        init_event_v64q(INIT_LAYOUT_UNSCOPE_V64Q, 0, 0);
    return;
}

#if !KCC_PHASE_GEN
/* Release consumer layout storage at the end of an integrated module. */
void
ginitdone_v64q(void)
{
    if (init_layout_done_v64q() != 0 && !nerrors)
        jerr("Unfinished initializer layout");
}
#endif

/* The producer emits semantic layout events; the integrated compiler
** dispatches them directly and split KGEN writes the same events. */
static void
init_event_v64q(int kind, int size, INT value)
{
#if KCC_PHASE_GEN
    extern void kpcode_init_v63c(int, int, int, INT);
    kpcode_init_v63c(kind, 0, size, value);
#else
    if (init_layout_v64q(kind, 0, size, value) != 0)
        jerr("Invalid initializer layout");
#endif
}

static void bytbeg(int size)
{
    init_event_v64q(INIT_LAYOUT_BEGIN_V64Q, size, 0);
}

static void bytend(void)
{
    init_event_v64q(INIT_LAYOUT_END_V64Q, 0, 0);
}

static void outval(INT value)
{
    init_event_v64q(INIT_LAYOUT_VALUE_V64Q, 0, value);
}

static void outbyte(INT value, int size)
{
    init_event_v64q(INIT_LAYOUT_BYTE_V64Q, size, value);
}

static void outbyteprefix_v61o(void)
{
    init_event_v64q(INIT_LAYOUT_PREFIX_V64Q, 0, 0);
}

static void outdiff_v61o(NODE *n, int shift)
{
    SYMBOL *left = n->Nleft->Nxfsym;
    SYMBOL *right = n->Nright->Nxfsym;
#if KCC_PHASE_GEN
    extern void kpcode_initdiff_v63c(SYMBOL *, SYMBOL *, int);
    kpcode_initdiff_v63c(left, right, shift);
#else
    if (init_diff_v63c(left, right, shift) != 0)
        jerr("Cannot emit initializer label difference");
#endif
}

static void outdiffbits_v61o(NODE *n, int bits)
{
    SYMBOL *left = n->Nleft->Nxfsym;
    SYMBOL *right = n->Nright->Nxfsym;

    if (bits <= 0) return;
#if KCC_PHASE_GEN
    {
        extern void kpcode_initdiff_run_v63g(SYMBOL *, SYMBOL *, int, int);
        kpcode_initdiff_run_v63g(left, right, 0, bits);
    }
#else
    if (init_run_v64q(bits, 0, left, right) != 0)
        jerr("Cannot emit initializer label difference run");
#endif
}

static void outzbs(INT zeros)
{
    if (zeros > 0)
        init_event_v64q(INIT_LAYOUT_ZERO_BYTES_V64Q, 0, zeros);
}

static void outzwds(INT words)
{
    if (words > 0)
        init_event_v64q(INIT_ZERO_WORDS_V63C, 0, words);
}
