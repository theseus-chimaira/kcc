/*	CCOUT.C - Output pseudo-code to assembler file
**
**	 (c) Copyright Ken Harrenstien 1989
**		All changes after v.259, 11-Aug-1988
**	 (c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.77, 8-Aug-1985
**
**	Original version (C) 1981  K. Chen
*/

#include "cc.h"
#include "ccucnid.h"
#if KCC_PHASE_CPP

/*
 * KCPP needs only the low-level text emitters used by preprocessing and
 * mixed-listing diagnostics.  Keeping the assembler/backend emitter out of
 * the preprocessor phase prevents one tiny output dependency from pulling in
 * the optimizer and code generator.
 */
void
outstr(char *s)
{
    while (*s != '\0')
	putc(*s++, out);
}

void
outpghdr(void)
{
    ++opage;
    if (opage > 1)
	putc('\f', out);
    fprintf(out, "; %-26s\t\tCompuServe Incorporated\t\t%s\t  Page %d\n",
	    dspfname, creatime, opage);
    fprintf(out, "; KCC: %-20s\t\t\t\t\t\t%s\t\n\n",
	    ver_str, comptime);
    oline = 3;
}

void
outnl(void)
{
    putc('\n', out);
    if (KCC_MLIST && ++oline > MAX_OLINE)
	outpghdr();
}

#else /* !KCC_PHASE_CPP */
#include "ccgen.h"
#include "ccchar.h"
#include <string.h>
#include <stdlib.h>	/* calloc () */

#if KCC_INLINE_SPOOL
extern void kcc_inline_ref(SYMBOL *);
#endif

/*
 * DAIMOS native output is always DAS/GAS syntax.  Keep the historical
 * runtime dialect switch for hosted KCC, but make it a compile-time constant
 * for HOST_DAIMOS so unreachable MACRO/FAIL emitter branches disappear.
 */
#if HOST_DAIMOS
# define GAS_DIALECT 1
#else
# define GAS_DIALECT (asmdialect == ASM_GAS)
#endif

/* Imported functions */
extern char *estrcpy (char *, char *),
	*fstrcpy (char *, char *, char *);	/* CCASMB */
extern SYMBOL *symfidstr (char *);		/* CCSYM */
extern void errfopen (char *, char *);
extern void dmpmlbuf (void);

/* Exported functions (defined here and used externally) */
void outinit (void), outdone (int),
	outlab (SYMBOL *), outscon (char *, int, int),
	outid (char *), outmidef (SYMBOL *), outmiref (SYMBOL *),
	outptr (SYMBOL *, int, INT), outstr (char *), outnum (INT);
#if !HOST_DAIMOS
void outsix (unsigned INT);
#endif
void realcode (PCODE *);
int codeseg (void), dataseg (void), bssseg (void), prevseg (int);
int outflt (int, INT *, int);			/* CCGEN */
INT binexp (unsigned INT);			/* CCEVAL */
int adjboffset (INT, INT *, int);
void outnl (void);
void outpghdr (void); /* KAR, added for mixed listing page header output */
 /* profiler functions: 9/15/89 by MVS */
#if !HOST_DAIMOS
void outprolog (SYMBOL *), outepilog (SYMBOL *);
#endif
static int makprefile (void); /* KAR-2/92, create ENTRY list in side .MAC */

/* Internal Functions */
#if !HOST_DAIMOS
static void outrj6 (unsigned INT);
static char *ahmacs (void), *octcpy (char *, unsigned INT);
#endif
static void simptrcnv (PCODE *), simsmove (PCODE *),
	simufltr (PCODE *), simfltr (PCODE *), simfix (PCODE *),
	simdsngl (PCODE *),
	simuidiv (PCODE *), simsidiv (PCODE *), outsidiv_helpers (void), simsubbp (PCODE *), simdfix (PCODE *),
	simdmovx (PCODE *),
	simadjsp (PCODE *), simadjbp (PCODE *), simdfop (PCODE *),
	outadjsp (INT), outdmovn (int);
static void outadjbp_body (void);
#ifdef __COMPILER_KCC__
static void outmpdbl (INT *, int, int);
#endif
static void outpreamble (void), outinstr (PCODE *),
	outrawnum (unsigned INT), outpnum (unsigned INT), outop (int), outreg (int),
	outpti (int, INT), outaddress (PCODE *);
#if !HOST_DAIMOS
static void outasmh (void);
#endif
static int fltpow2 (PCODE *), outdecl (void),
	   obplh (INT, INT *, int), bumpaddr (PCODE *), gasbplhval (int);
static int directop (int);
static int bigfloat (PCODE *);
static void outfile (void); /* KAR-1/92, output of input filename (for NPD) */
static void outnpd (PCODE *); /* KAR-1/92, added for output of NPD code */

extern char *mlbptr;
extern char mainname[];
int	    _word_cnt;		/* KAR-2/91, function wd cnt stat */
static int whichseg;	/* 1 = code, -1 = data, 0 = unknown */

#if KCC_INLINE_SPOOL
/* Section state belongs to the active assembler output stream. */
int
kcc_inline_segment(void)
{
    return whichseg;
}

void
kcc_inline_set_segment(int seg)
{
    whichseg = seg;
}
#endif


/*
 * Tables to handle references to built-in C RunTime symbols without
 * going through the overhead of using the symbol table.
 * Currently this is only used to determine which CRT symbols need to
 * be declared EXTERN in the assembly-language output file.
 * Note that $$CVER is always defined and declared in every KCC module,
 * as are the appropriate $$CPxx symbols.
 */

#ifdef	MULTI_SECTION /* FW 2A (51) */
#define crtsyms \
	crtsym(CRT_,"")			/* avoid zero index */\
	crtsym(CRT_CRT, "$$$CRT")	/* CRT module "entry point" */\
	crtsym(CRT_CPU, "$$$CPU")	/* CPU module "entry point" */\
	crtsym(CRT_CVER,  "$$CVER")	/* KCC code & library version # */\
	crtsym(CRT_CPUKA, "$$CPKA")	/* KCC/CPU type KA-10 */\
	crtsym(CRT_CPUKI, "$$CPKI")	/* KCC/CPU type KI-10 */\
	crtsym(CRT_CPUKS, "$$CPKS")	/* KCC/CPU type KS-10 and KL-10A */\
	crtsym(CRT_CPUKL0,"$$CPKL")	/* KCC/CPU type KL-10B, section 0 */\
	crtsym(CRT_CPUKLX,"$$CPKX")	/* KCC/CPU type KL-10B, non-0 sect */\
	crtsym(CRT_SECT, "$$SECT")	/* CPU Section # being loaded into */\
	crtsym(CRT_BPH0, "$$BPH0")	/* CPU Byte ptr LHs for 18-bit bytes*/\
	crtsym(CRT_BPH1, "$$BPH1")	/* CPU */\
	crtsym(CRT_BP90, "$$BP90")	/* CPU Byte ptr LHs for 9-bit bytes */\
	crtsym(CRT_BP91, "$$BP91")	/* CPU */\
	crtsym(CRT_BP92, "$$BP92")	/* CPU */\
	crtsym(CRT_BP93, "$$BP93")	/* CPU */\
	crtsym(CRT_BP80, "$$BP80")	/* CPU Byte ptr LHs for 8-bit bytes */\
	crtsym(CRT_BP81, "$$BP81")	/* CPU */\
	crtsym(CRT_BP82, "$$BP82")	/* CPU */\
	crtsym(CRT_BP83, "$$BP83")	/* CPU */\
	crtsym(CRT_BP70, "$$BP70")	/* CPU Byte ptr LHs for 7-bit bytes */\
	crtsym(CRT_BP71, "$$BP71")	/* CPU */\
	crtsym(CRT_BP72, "$$BP72")	/* CPU */\
	crtsym(CRT_BP73, "$$BP73")	/* CPU */\
	crtsym(CRT_BP74, "$$BP74")	/* CPU */\
	crtsym(CRT_BP60, "$$BP60")	/* CPU Byte ptr LHs for 6-bit bytes */\
	crtsym(CRT_BP61, "$$BP61")	/* CPU */\
	crtsym(CRT_BP62, "$$BP62")	/* CPU */\
	crtsym(CRT_BP63, "$$BP63")	/* CPU */\
	crtsym(CRT_BP64, "$$BP64")	/* CPU */\
	crtsym(CRT_BP65, "$$BP65")	/* CPU */\
	crtsym(CRT_BPPS, "$$BPPS")	/* CPU Mask for BP P+S field */\
	crtsym(CRT_BPSZ, "$$BPSZ")	/* CPU BP LH to get BP size field */\
	crtsym(CRT_BSHF, "$$BSHF")	/* CPU # bits to shift in P_SUBBP */\
	crtsym(CRT_BMP6, "$$BMP6")	/* CPU val for 6bit MULI in P_SUBBP */\
	crtsym(CRT_BMP7, "$$BMP7")	/* CPU  "   "  7-bit " */\
	crtsym(CRT_BMP8, "$$BMP8")	/* CPU  "   "  8-bit " */\
	crtsym(CRT_BMP9, "$$BMP9")	/* CPU  "   "  9-bit " */\
	crtsym(CRT_BMPH, "$$BMPH")	/* CPU  "   "  18-bit " */\
	crtsym(CRT_PH90, "$$PH90")	/* CPU Instr #0 for 18->9 cnv */\
	crtsym(CRT_PH91, "$$PH91")	/* CPU Instr #1 for 18->9 cnv */\
	crtsym(CRT_P9H0, "$$P9H0")	/* CPU Instr #0 for 9->18 cnv */\
	crtsym(CRT_P9H1, "$$P9H1")	/* CPU Instr #1 for 9->18 cnv */\
	crtsym(CRT_P9H2, "$$P9H2")	/* CPU Instr #2 for 9->18 cnv */\
	crtsym(CRT_START,"$START")	/* CRT start location */\
	crtsym(CRT_RET,  "$RET")	/* CRT Convenient return label */\
	crtsym(CRT_RETZ, "$RETZ")	/* CRT    ditto, returns 0 */\
	crtsym(CRT_RETF, "$RETF")	/* CRT    ditto, returns 0 */\
	crtsym(CRT_RETP, "$RETP")	/* CRT    ditto, returns 1 */\
	crtsym(CRT_RETT, "$RETT")	/* CRT    ditto, returns 1 */\
	crtsym(CRT_RETN, "$RETN")	/* CRT    ditto, returns -1 */\
	crtsym(CRT_ZERO, "$ZERO")	/* CRT Double 0.0 constant */\
	crtsym(CRT_ADJBP, "$ADJBP")	/* CRT ADJBP simulation rtn */\
	crtsym(CRT_KDFAD, "__kcc_dfadd_rt")	/* KA10 double floating add */\
	crtsym(CRT_KDFSB, "__kcc_dfsub_rt")	/* KA10 double floating subtract */\
	crtsym(CRT_KDFMP, "__kcc_dfmul_rt")	/* KA10 double floating multiply */\
	crtsym(CRT_KDFDV, "__kcc_dfdiv_rt")	/* KA10 double floating divide */\
	crtsym(CRT_BPMUL, "$BPMUL")	/* CRT BP mul table (for P_SUBBP) */\
	crtsym(CRT_BPADT, "$BPADT")	/* CRT BP table of $BPADn (for ") */\
	crtsym(CRT_BPAD6, "$BPAD6")	/* CRT BP 6-bit add table (for ") */\
	crtsym(CRT_BPAD7, "$BPAD7")	/* CRT BP 7-bit add table (for ") */\
	crtsym(CRT_BPAD8, "$BPAD8")	/* CRT BP 8-bit add table (for ") */\
	crtsym(CRT_BPAD9, "$BPAD9")	/* CRT BP 9-bit add table (for ") */\
	crtsym(CRT_BPADH, "$BPADH")	/* CRT BP 18-bit add table (for ") */\
	crtsym(CRT_BPCNT, "$BPCNT")	/* CRT Byte ptr auxiliary */\
	crtsym(CRT_SUBBP, "$SUBBP")	/* CRT Byte ptr subtraction aux */\
	crtsym(CRT_DFIX,  "$DFIX")	/* CRT Aux for (int) (double) cast */\
	crtsym(CRT_DFIXS, "$DFIXS")	/* CRT Aux for (int) (double) cast */\
	crtsym(CRT_DFLTS, "$DFLTS")	/* CRT Aux for (double) (int) cast */\
	crtsym(CRT_SPUSH, "$NSPUSH")	/* CRT Aux to put struct on stack */\
	crtsym(CRT_SPOP,  "$NSPOP")	/* CRT Aux to get struct from stack */\
        /* KAR-1/92, added symbol for null pointer det. function */\
	crtsym(CRT_NPD,   "$CFNP")	/* Null pointer det. function */
#else
#define crtsyms \
	crtsym(CRT_,"")			/* avoid zero index */\
	crtsym(CRT_CRT, "$$$CRT")	/* CRT module "entry point" */\
	crtsym(CRT_CPU, "$$$CPU")	/* CPU module "entry point" */\
	crtsym(CRT_CVER,  "$$CVER")	/* KCC code & library version # */\
	crtsym(CRT_CPUKS, "$$CPKS")	/* KCC/CPU type KS-10 and KL-10A */\
	crtsym(CRT_BPH0, "$$BPH0")	/* CPU Byte ptr LHs for 18-bit bytes*/\
	crtsym(CRT_BPH1, "$$BPH1")	/* CPU */\
	crtsym(CRT_BP90, "$$BP90")	/* CPU Byte ptr LHs for 9-bit bytes */\
	crtsym(CRT_BP91, "$$BP91")	/* CPU */\
	crtsym(CRT_BP92, "$$BP92")	/* CPU */\
	crtsym(CRT_BP93, "$$BP93")	/* CPU */\
	crtsym(CRT_BP80, "$$BP80")	/* CPU Byte ptr LHs for 8-bit bytes */\
	crtsym(CRT_BP81, "$$BP81")	/* CPU */\
	crtsym(CRT_BP82, "$$BP82")	/* CPU */\
	crtsym(CRT_BP83, "$$BP83")	/* CPU */\
	crtsym(CRT_BP70, "$$BP70")	/* CPU Byte ptr LHs for 7-bit bytes */\
	crtsym(CRT_BP71, "$$BP71")	/* CPU */\
	crtsym(CRT_BP72, "$$BP72")	/* CPU */\
	crtsym(CRT_BP73, "$$BP73")	/* CPU */\
	crtsym(CRT_BP74, "$$BP74")	/* CPU */\
	crtsym(CRT_BP60, "$$BP60")	/* CPU Byte ptr LHs for 6-bit bytes */\
	crtsym(CRT_BP61, "$$BP61")	/* CPU */\
	crtsym(CRT_BP62, "$$BP62")	/* CPU */\
	crtsym(CRT_BP63, "$$BP63")	/* CPU */\
	crtsym(CRT_BP64, "$$BP64")	/* CPU */\
	crtsym(CRT_BP65, "$$BP65")	/* CPU */\
	crtsym(CRT_BPPS, "$$BPPS")	/* CPU Mask for BP P+S field */\
	crtsym(CRT_BPSZ, "$$BPSZ")	/* CPU BP LH to get BP size field */\
	crtsym(CRT_BSHF, "$$BSHF")	/* CPU # bits to shift in P_SUBBP */\
	crtsym(CRT_BMP6, "$$BMP6")	/* CPU val for 6bit MULI in P_SUBBP */\
	crtsym(CRT_BMP7, "$$BMP7")	/* CPU  "   "  7-bit " */\
	crtsym(CRT_BMP8, "$$BMP8")	/* CPU  "   "  8-bit " */\
	crtsym(CRT_BMP9, "$$BMP9")	/* CPU  "   "  9-bit " */\
	crtsym(CRT_BMPH, "$$BMPH")	/* CPU  "   "  18-bit " */\
	crtsym(CRT_PH90, "$$PH90")	/* CPU Instr #0 for 18->9 cnv */\
	crtsym(CRT_PH91, "$$PH91")	/* CPU Instr #1 for 18->9 cnv */\
	crtsym(CRT_P9H0, "$$P9H0")	/* CPU Instr #0 for 9->18 cnv */\
	crtsym(CRT_P9H1, "$$P9H1")	/* CPU Instr #1 for 9->18 cnv */\
	crtsym(CRT_P9H2, "$$P9H2")	/* CPU Instr #2 for 9->18 cnv */\
	crtsym(CRT_START,"$START")	/* CRT start location */\
	crtsym(CRT_RET,  "$RET")	/* CRT Convenient return label */\
	crtsym(CRT_RETZ, "$RETZ")	/* CRT    ditto, returns 0 */\
	crtsym(CRT_RETF, "$RETF")	/* CRT    ditto, returns 0 */\
	crtsym(CRT_RETP, "$RETP")	/* CRT    ditto, returns 1 */\
	crtsym(CRT_RETT, "$RETT")	/* CRT    ditto, returns 1 */\
	crtsym(CRT_RETN, "$RETN")	/* CRT    ditto, returns -1 */\
	crtsym(CRT_ZERO, "$ZERO")	/* CRT Double 0.0 constant */\
	crtsym(CRT_ADJBP, "$ADJBP")	/* CRT ADJBP simulation rtn */\
	crtsym(CRT_KDFAD, "__kcc_dfadd_rt")	/* KA10 double floating add */\
	crtsym(CRT_KDFSB, "__kcc_dfsub_rt")	/* KA10 double floating subtract */\
	crtsym(CRT_KDFMP, "__kcc_dfmul_rt")	/* KA10 double floating multiply */\
	crtsym(CRT_KDFDV, "__kcc_dfdiv_rt")	/* KA10 double floating divide */\
	crtsym(CRT_BPMUL, "$BPMUL")	/* CRT BP mul table (for P_SUBBP) */\
	crtsym(CRT_BPADT, "$BPADT")	/* CRT BP table of $BPADn (for ") */\
	crtsym(CRT_BPAD6, "$BPAD6")	/* CRT BP 6-bit add table (for ") */\
	crtsym(CRT_BPAD7, "$BPAD7")	/* CRT BP 7-bit add table (for ") */\
	crtsym(CRT_BPAD8, "$BPAD8")	/* CRT BP 8-bit add table (for ") */\
	crtsym(CRT_BPAD9, "$BPAD9")	/* CRT BP 9-bit add table (for ") */\
	crtsym(CRT_BPADH, "$BPADH")	/* CRT BP 18-bit add table (for ") */\
	crtsym(CRT_BPCNT, "$BPCNT")	/* CRT Byte ptr auxiliary */\
	crtsym(CRT_SUBBP, "$SUBBP")	/* CRT Byte ptr subtraction aux */\
	crtsym(CRT_DFIX,  "$DFIX")	/* CRT Aux for (int) (double) cast */\
	crtsym(CRT_DFIXS, "$DFIXS")	/* CRT Aux for (int) (double) cast */\
	crtsym(CRT_DFLTS, "$DFLTS")	/* CRT Aux for (double) (int) cast */\
	crtsym(CRT_SPUSH, "$NSPUSH")	/* CRT Aux to put struct on stack */\
	crtsym(CRT_SPOP,  "$NSPOP")	/* CRT Aux to get struct from stack */\
        /* KAR-1/92, added symbol for null pointer det. function */\
	crtsym(CRT_NPD,   "$CFNP")	/* Null pointer det. function */
#endif
			
#define crtsym(idx, sym) idx,
enum { crtsyms CRT_N };		/* Define the CRT_ indices plus count */
#undef crtsym

static int crtref[CRT_N];		/* Table of CRT sym reference counts */
static int simadjbp_ref;		/* Need one local GAS PDP-6 ADJBP helper */
static INT simsidiv_helper_mask;	/* Signed-IDIV edge helpers, one bit/register pair */
#define crtsym(idx, sym) sym,
static char *crtsnam[CRT_N] = { crtsyms };	/* Table of CRT symbol names */
#undef crtsym

/*
 * outinit
 *
 * Per-module initialization of MACRO output.
 */

void
outinit (void)
{
    int		i;


    for (i = CRT_N; --i >= 0;)	/* Reset reference counts */
	crtref[i] = 0;
    simadjbp_ref = 0;
    simsidiv_helper_mask = 0;

    /*
     * These two runtime symbols are ALWAYS implicitly referenced;
     * they refer to the CRT and CPU runtime modules.
     * See outdone () for a special reset check, though.
     */

    ++crtref[CRT_CRT];
    ++crtref[CRT_CPU];

    outpreamble ();		/* Output assembler preamble */
    whichseg = 1;		/* Now starting in code section */
    }

/*
 * outfile
 *
 * Output filename as data for null pointer detection
 */

static
void
outfile (void)
{
    int		i = 0;
    int		slen = strlen (inpfname);
    char	*tfname = inpfname;


    outstr ("\n$NPDFN:");

    do
	{
	if (! (i % 4))
	    outstr ("\n\tBYTE (9) ");
	else
	    outstr (", ");

	outnum ((unsigned char)*tfname);
	tfname++;
	i++;
	}
    while (i < slen);
    }

/*
 * outnpd
 *
 * Output code for Null Pointer Detection; added by KAR-1/92
 */

static
void
outnpd (PCODE *p)
    {
    int	label;
    static int	lbl_num = 0;


    label = lbl_num++;
    outstr ("SKIPE\t");
    outaddress (p);
    outnl ();
    outstr ("\t JRST\t$N");
    outrawnum ((unsigned INT)label);
    outnl ();
    outstr ("\tPUSH\t17,[");
    outnum (p->p_u.p_int);	/* source line saved by P_NULPTR */
    outstr ("]\n");

#ifdef	MULTI_SECTION /* FW 2A (51) */
    outstr ("\tPUSH\t17,[$$BP90+$$SECT,,$NPDFN]\n");
#else
    outstr ("\tPUSH\t17,[$$BP90,,$NPDFN]\n");
#endif

    outstr ("\tPUSHJ\t17,$CFNP\n");
    outadjsp (-2);
    outstr ("$N");
    outrawnum ((unsigned INT)label);
    outstr ("==.");

    if (KCC_MLIST)
	oline += 7;
    }

/*
 * outpreamble
 *
 * Emit the MACRO "preamble".
 */

static
void
outpreamble (void)
{
#if HOST_DAIMOS
    outstr ("\t.text\n");
#else
    if (GAS_DIALECT)
	{
	outstr ("\t.text\n");
	return;
	}

    outstr ("\tTITLE\t");		/* Make TITLE pseudo-op */

    if (module_pragma)
	outstr (title);
    else
	outstr (inpfmodule);		/* with name of input file as title */

    outnl ();

    /*
     * Output the assembler header, either by generating it
     * ourself or copying it from a user-specified file.
     */

    outasmh ();
#endif
    }

/*
 * outdone
 *
 * Per-module completion
 */

void
outdone (int mainf)
    {
#if !HOST_DAIMOS
    register int i;
    register SYMBOL *s;
    static char old_mainf = 0;


    if (old_mainf)
	mainf = 0;
    else
	old_mainf = mainf;
#else
    (void)mainf;
#endif

    
    /* KAR-1/92, output string for filename */
    /* Output filename string ($NPDFN) if null ptr detection active */

    if (debcsi == KCC_DBG_NULL)
	outfile ();

#if HOST_DAIMOS
    outnl ();
    codeseg ();
    if (simadjbp_ref) {
	outstr ("%ADJBPH:\n");
	outadjbp_body ();
	outstr ("\tPOPJ\t17,\n");
    }
    outsidiv_helpers ();
    makprefile ();
    outdecl ();
    outnl ();
    return;
#else
    if (GAS_DIALECT)
	{
	outnl ();
	codeseg ();
	if (simadjbp_ref) {
	    outstr ("%ADJBPH:\n");
	    outadjbp_body ();
	    outstr ("\tPOPJ\t17,\n");
	}
        outsidiv_helpers ();
	makprefile ();
	outdecl ();
	outnl ();
	return;
	}

    outnl ();
    codeseg ();				/* make sure in code segment */
    outsidiv_helpers ();

    outstr ("\n\tLIT\n");

    if (KCC_MLIST)
	oline += 2;

    /* "main" module needs entry vector set.  This crock is necessary
    ** because FAIL requires that the arg to END be defined in the current
    ** module!
    */

    if (mainf)
	{
	if (KCC_MLIST)
	    oline += 4;

	outstr ("$$STRT: JRST $START##\n");
	outstr ("\tJRST $START+1\n");
	outstr ("\t0\n");		/* 3rd wd for T20 ver info */
	++crtref[CRT_START];
	}

    switch (abs (debcsi))
	{
#if !HOST_DAIMOS
	void	    outsymtab (void);


	case KCC_DBG_SDBG:
	case KCC_DBG_FDBG:		    /* FW 2A (42) PPS4575 */
	    outsymtab ();
	    break;
#endif


	default:
	    break;
	}

    /* Output EXTERN declarations for any C runtime symbols we used */

    /* Normally the CPU and CRT modules are always reffed, but just
    ** to make life easier for us KCC implementors, we check here
    ** for compiling those modules themselves, and avoid sending out
    ** an EXTERN if so!
    */

    /* EXTERN for $$$CRT */

    if ((!mainf) ||
	 ((s = symfidstr ("`$$$CRT")) != NULL && s->Sclass == SC_EXTDEF))
	crtref[CRT_CRT] = 0;		/* Is defined, pretend not reffed */

    if ((s = symfidstr ("`$$$CPU")) != NULL && s->Sclass == SC_EXTDEF)
	crtref[CRT_CPU] = 0;		/* Is defined, pretend not reffed */

    if (debcsi == KCC_DBG_NULL)
	{
	crtref[CRT_BP90]++;
#ifdef	MULTI_SECTION /* FW 2A (51) */
	crtref[CRT_SECT]++;
#endif
	crtref[CRT_NPD]++;
	}

    /* Emit symbol requests for all referenced C runtime support stuff */

    for (i = CRT_N; --i >= 0; )
	{
	if (crtref[i] && i != CRT_START)
	    {
	    outstr ("\tEXTERN\t");
	    outstr (crtsnam[i]);
	    outnl ();
	    }
	}

    outdecl ();			/* Output user-defined INTERN and EXTERNs */

    /* Finally, output entry vector if any */

    makprefile ();	/* KAR-2/92, added to output entry pts in .MAC file */

    if (module_pragma)
	outstr ("\tPRGEND");
    else
	outstr ("\tEND");

    if (mainf)
	outstr ("\t<3,,$$STRT>");	/* 3 wds in entry vector */

    outnl ();
    outnl ();
#endif
    }

/* OUTDECL - Output assembler external & internal declarations at end
**	of compiling a module (translation unit).
*/
static int
outdecl (void)
{
    SYMBOL *s, *decl;
    int generated;
#if !HOST_UNIX
    int actual_refs = 0;
    for (s = symbol->Snext; s != NULL; s = s->Snext)
        if (s->Sclass == SC_EXTREF && (s->Sflags & SF_INLINE_ONLY)) {
            actual_refs = 1;
            break;
        }
#endif

    /* Backend runtime names are separate from parser scope. Merge their
    ** references into an explicit external declaration/definition, if any,
    ** before output. Internal-linkage names are distinct assembler names.
    ** Emit source declarations first, then remaining generated references
    ** in generation order, independent of the parser/backend phase split.
    ** No sorting array or additional per-symbol storage is needed.
    */
    for (s = symbol->Snext; s != NULL; s = s->Snext) {
        if (!(s->Sflags & SF_GENREF)) continue;
        for (decl = symbol->Snext; decl != NULL; decl = decl->Snext) {
            if (!(decl->Sflags & SF_GENREF)
              && (decl->Sclass == SC_EXTREF || decl->Sclass == SC_XEXTREF
                  || decl->Sclass == SC_EXTDEF)
              && !strcmp(decl->Sname, s->Sname)) {
                decl->Srefs += s->Srefs;
                decl->Sflags |= s->Sflags & SF_ASMREF;
                s->Srefs = 0;
                break;
            }
        }
    }
    for (generated = 0; generated <= 1; ++generated)
    for (s = symbol->Snext; s != NULL; s = s->Snext)
	{
        if (!!(s->Sflags & SF_GENREF) != generated
          || (generated && s->Srefs == 0))
            continue;
	switch (s->Sclass)
	    {
	    default:
		continue;

	    case SC_EXTDEF:		/* External linkage sym defined */
		continue;

	    case SC_EXTREF:		/* External linkage sym referenced */
	    case SC_XEXTREF:
#if HOST_UNIX
		/* Parser references from discarded inline functions are not
		** actual relocations.  Export only symbols present in emitted
		** code or in a reachable deferred function body.
		*/
		if (!(s->Sflags & SF_ASMREF))
		    continue;
#endif
#if !HOST_UNIX
                if (actual_refs && !(s->Sflags & SF_ASMREF)) continue;
		/* Native legacy output has no emitted-reference tracking.
		** Suppress its provisional alloca builtin declaration.
		** Host output above instead keeps actual relocations, such
		** as taking the address of an explicitly declared function. */
		if (s->Sflags & SF_ALLOCA)
		    continue;
#endif
	    /* Symbol not defined.  Ask for it if needed */
#if !HOST_UNIX
		if (s->Srefs == 0)	/* If never used, don't ask. */
		    {
		    if (!delete)		/* If keeping asm file, */
			outc (';');		/* output it as a comment. */
		    else
			continue;		/* Otherwise just ignore */
		    }
#endif
		outstr (GAS_DIALECT ? "\t.extern\t" : "\tEXTERN\t");
		break;
	    }
	outmiref (s);
	outnl ();
	}
    return 0;
}

/* MAKPREFILE - determines whether a prefix assembler file is needed
**	and creates it if so.  Returns non-zero if one was created.
*/
int
makprefile (void)
{
    SYMBOL *sym;

    int nexfs = 0;

    /* Scan symbol table to see if there are any names
    ** we should export as library entry points.
    */

    for (sym = symbol; (sym = sym->Snext) != NULL;)
	if (sym->Sclass == SC_EXTDEF)	/* An external definition? */
	    break;				/* Yup */

    if (sym == NULL)
	return 0;	/* If none, just return */

    /* OK, now output entry statements for the exportable symbols */
    do
	{
	if (sym->Sclass == SC_EXTDEF)	/* For each external def */
	    {
	    if (GAS_DIALECT)
		{
		outstr ("\n\t.globl ");
		outmiref (sym);
		++nexfs;
		sym = sym->Snext;
		continue;
		}
	    if ((nexfs % 5) == 0)
		outstr ("\n\tENTRY ");
	    else
		outc (',');
	    outmiref (sym);
	    ++nexfs;
	    }
	sym = sym->Snext;
	}
    while (sym)
	;

    outnl ();

    return (nexfs);
}

#if !HOST_DAIMOS
/*
** KCC Assembler Header output
**
** This section contains the code required to generate the assembler header
** text that KCC puts at the beginning of all its assembler
** output files, just after any ENTRY or TITLE statements, and before
** any generated code.
**
** The header for both FAIL and MACRO is identical.
** However, MIDAS requires a somewhat different syntax.
*/

/* OUTASMH -  Output assembler header file.
**
** Copy Assembler Header File from its default or user-specified location.
** This should end up in the code segment, and supply macros
** %%CODE and %%DATA for switching between the two.
*/

static
char*	    asmhdr = NULL;

static
void
outasmh (void)
{
    FILE*	hdrf;
    register
    int		c;


    /* If user explicitly specified an assembler header file, use it. */

    if (asmhfile)
	{
	if ((hdrf = fopen (asmhfile, "r")) == NULL) /* open file */
	    errfopen ("preamble", asmhfile);	/* no luck, give up */
	else
	    {
	    while ((c = getc (hdrf)) != EOF)
		outc (c); /* copy file */

	    if (ferror (hdrf) || !feof (hdrf))
		jerr ("I/O error while reading preamble \"%s\"", asmhfile);

	    fclose (hdrf);
	    return;
	    }
	}

    /* No file specified, or couldn't open.  Use self-generated header. */
    outstr (asmhdr ? asmhdr : ahmacs ());	/* Make or use existing */
    }

/* Segmentation macros.  See codeseg () and dataseg () for more comments. */

static char segfai[] = "\
	DEFINE %%CODE <RELOC>\n\
	DEFINE %%DATA <RELOC>\n\n\
	TWOSEG	400000	\n\
	RELOC	0	\n\
	RELOC	400000	\n";

#if !HOST_DAIMOS
static char segkdb[] = "\
	DEFINE %%CODE <RELOC>\n\
	DEFINE %%DATA <RELOC>\n\n\
	EXTERN	KD$DLD	\n\
	TWOSEG	400000	\n\
	LOC	041	\n\
	PUSHJ	17,KD$DLD\n\
	RELOC	0	\n\
	RELOC	400000	\n";

static char segfnp[] = "\
	DEFINE %%CODE <RELOC>\n\
	DEFINE %%DATA <RELOC>\n\n\
	EXTERN	KD$FPL	\n\
	TWOSEG	400000	\n\
	LOC	041	\n\
	PUSHJ	17,KD$FPL\n\
	RELOC	0	\n\
	RELOC	400000	\n";

static char segsp[] = "\
	DEFINE %%CODE <RELOC>\n\
	DEFINE %%DATA <RELOC>\n\n\
	EXTERN	KD$SPL	\n\
	TWOSEG	400000	\n\
	LOC	041	\n\
	PUSHJ	17,KD$SPL\n\
	RELOC	0	\n\
	RELOC	400000	\n";
#endif

/* OCTCPY - Append an unsigned octal constant to an in-memory string.
** Values larger than one octal digit get a leading zero so DAS, whose
** expression grammar defaults to decimal, interprets the value as octal.
*/
static char *
octcpy (char *cp, unsigned INT n)
{
    char buf[(sizeof (unsigned INT) * 3) + 2];
    char *bp = buf + sizeof (buf);

    *--bp = '\0';
    do
	{
	*--bp = (char)('0' + (n & 07));
	n >>= 3;
	}
    while (n != 0);

    if ((buf + sizeof (buf) - bp) > 2)
	*--bp = '0';

    return estrcpy (cp, bp);
}

static char *
ahmacs (void)
{
    register char *cp;
    char *beg;
    size_t size;

    /* To construct the possibly large header string, we steal space
    ** by re-using the pcode buffer temporarily.  Check when done to ensure
    ** it wasn't overflowed!
    */
    beg = cp = (char *)codes;

#if !HOST_DAIMOS
    if (profbliss)			/* profiling switch for CSI */
	cp = estrcpy (cp, "\t.REQUIRE BLI:PROFIL.REL\n");
    /*
     * KAR-1/92, advent of library version of KCCDBG.REL caused this code to
     * be changed so that any value of debcsi requests KCCDBG.REL.
     */
    else
	switch (abs (debcsi))		/* debugging switch for CSI */
	    {
	    case 0 :
		break;

	    case KCC_DBG_SDBG :
	    case KCC_DBG_FDBG :		    /* FW 2A (42) PPS4575 */
	    case KCC_DBG_SPRF :
	    case KCC_DBG_FPRF :
	    case KCC_DBG_NULL :
		cp = estrcpy (cp, "\t.REQUEST SYS:KCCDBG.REL\n");
		break;


	    default:
		int_error ("ahmacs: invalid debcsi %d", debcsi);
	    }
#else
    if (debcsi == KCC_DBG_NULL)
	cp = estrcpy (cp, "\t.REQUEST SYS:KCCDBG.REL\n");
#endif

    /*
     * Make request for standard C library.
     * Eventually flush this request and rely on KCC linker invocation.
     */

    cp = estrcpy (fstrcpy (estrcpy (cp, "\t.REQUEST "), libpath, "c"), "\n");

    cp = estrcpy (cp, "\t$$CVER==:<");
    cp = octcpy (cp, (unsigned INT)cvercode);
    cp = estrcpy (cp, ",,");
    cp = octcpy (cp, (unsigned INT)cverlib);
    cp = estrcpy (cp, ">\n");

    /* Add machine-dependent macro definitions */

#if !HOST_DAIMOS
    if (profbliss)			    /* added 09/15/89 by MVS */
	cp = estrcpy (cp, "\tOPDEF\tPROF. [37B8]\n");
#endif

#if !HOST_DAIMOS
    if (debcsi)				    /* source debugger UUO's */
	{
	cp = estrcpy (cp, "\tOPDEF\tDEBUGP [37B8]\n");
	cp = estrcpy (cp, "\tOPDEF\tDEBUGS [37B8]\n");
	cp = estrcpy (cp, "\tOPDEF\tDEBUGE [37B8]\n");
	}
#endif

    /*
     * Try to purge MACRO pseudo-ops that we'll never need and that
     * may conflict with user-defined syms.
     */

    cp = estrcpy (cp, "\
PURGE IFE,IFN,IFG,IFGE,IFL,IFLE,IFDEF,IFNDEF,IFIDN,IFDIF\n\n");

    /* Code and data segmentation setup and %%DATA/%%CODE macro definition */

#if !HOST_DAIMOS
    switch (debcsi)
	{
	case 0 :			/* no debugger or profiler */
	default :
	    cp = estrcpy (cp, segfai);
	    break;


	case KCC_DBG_SDBG :		/* source-level debugger */
	case KCC_DBG_FDBG :		    /* FW 2A (42) PPS4575 */
	    cp = estrcpy (cp, segkdb);
	    break;


	case KCC_DBG_SPRF :		/* statement profiler */
	    cp = estrcpy (cp, segsp);
	    break;


	case KCC_DBG_FPRF :		/* function profiler */
	    cp = estrcpy (cp, segfnp);
	    break;
	}
#else
    cp = estrcpy (cp, segfai);
#endif

    if (KCC_MLIST)
	cp = estrcpy (cp, "\n\tSP=17");

    if ((!delete) || KCC_MLIST)
	cp = estrcpy (cp, "\n;\t*** User code begins here ***\n");

    size = strlen (beg) + 1;		/* Find size of entire header */

    if (size > sizeof (codes))		/* Paranoia check */
	fatal ("Assembler header table overflow");

    if ((asmhdr = calloc (1, size)) != NULL)  /* Now try to relocate it */
	{
	memcpy (asmhdr, beg, size);	/* Copy complete NUL-terminated header. */
	return asmhdr;
	}

    return beg;			/* No luck, just re-generate each time */
}
#endif /* !HOST_DAIMOS */

/*
** Data segmentation.
**
** KCC emits code in two sections: code and data.  The header sets things up
** so that code and data are in the high and low segments, which typically
** correspond to the high and low halves of their section but which can be
** rearranged by the appropriate LINK directives.
**
** Code and data are separated in the assembly output by the %%CODE and %%DATA
** macros.  %%CODE will never be called from any context other than the data
** segment, and vice versa.  KCC expects the header to initially be in code.
**
** During code generation, codeseg () and dataseg () are used to switch
** between the two segments.
*/

/* CODESEG - Start using code (pure) segment
*/
int
codeseg (void)
{
    int oseg;
    if ((oseg = whichseg) < 0)	/* if in data */
	{
	outstr (GAS_DIALECT ? "\n\t.text\n" : "\n\t%%CODE\n");
#if SYS_CSI
	if (KCC_MLIST)
	    oline += 2;
#endif
	whichseg = 1;			/* and remember in code */
	}
    return oseg;
}

/* DATASEG - Start using data (impure) segment
*/
int
dataseg (void)
{
    int oseg;
    if ((oseg = whichseg) != -1)	/* if not in initialized data */
	{
	outstr (GAS_DIALECT ? "\n\t.data\n" : "\n\t%%DATA\n");
#if SYS_CSI
	if (KCC_MLIST)
	    oline += 2;
#endif
	whichseg = -1;			/* and remember in data */
	}
    return oseg;
}

/* BSSSEG - Start using zero-filled data segment.
*/
int
bssseg (void)
{
    int oseg;
    if (!GAS_DIALECT)
	return dataseg ();
    if ((oseg = whichseg) != -2)
	{
	outstr ("\n\t.bss\n");
#if SYS_CSI
	if (KCC_MLIST)
	    oline += 2;
#endif
	whichseg = -2;
	}
    return oseg;
}

/* PREVSEG - restore to previous segment
*/
int
prevseg (int seg)
{
    return (seg == -2) ? bssseg () : ((seg < 0) ? dataseg () : codeseg ());
}

/* REALCODE (p) - Generate real code for given pseudo-instruction.
**	This is the primary assembler output function.
*/
void
realcode (PCODE *p)
{
    int i, typ;

    typ = (p->Ptype &~ PTF_SKIPPED);	/* Get sanitized addressing type */

    /* v63f: final self-copy cleanup belongs to output, before DMOVE
    ** expansion.  Retain skipped slots and opcodes with side effects
    ** (in particular SKIP); -n must emit the original instructions.
    ** This consumes one PCODE only, including fixed-record expansions,
    ** and never joins instructions across a record or label boundary.
    */
    if (optobj && !prevskips(p) && typ == PTA_REGIS
      && (p->Pop == P_MOVE || p->Pop == P_DMOVE)
      && p->Preg == p->Pr2)
        return;

    switch (p->Pop & POF_OPCODE)
	{

	case P_NOP:			/* Ignore deleted pseudo-code */
	    return;

    /* Handle the various simulated ops, which do not correspond
    ** directly to a real PDP-10 instruction.
    */
	case P_PTRCNV:
	    simptrcnv (p);
	    return;	/* "Pointer Conversion"  */
	case P_SMOVE:
	    simsmove (p);
	    return;	/* "Structure Move" */
	case P_UFLTR:
	    simufltr (p);
	    return;	/* "Unsigned Float & Round" */
	case P_UIDIV:
	    simuidiv (p);
	    return;	/* "Unsigned Integer Divide" */
	case P_IDIV:
	    if (tgcpu == TGCPU_PDP6 || tgarch == TGARCH_BASE || tgarch == TGARCH_PDP10)
		{
		simsidiv (p);
		return;	/* Safe signed divide for PDP-6/common targets */
		}
	    break;
	case P_SUBBP:
	    simsubbp (p);
	    return;	/* "Subtract Byte Pointer" */
	case P_DFIX:
	    simdfix (p);
	    return;	/* "Double Fix" */
	case P_FLTR:
	    if (tgcpu == TGCPU_PDP6 || tgcpu == TGCPU_KA)
		{
		simfltr (p);
		return;	/* Simulated signed Float for PDP-6/KA10 */
		}
	    break;
	case P_FIX:
	    if (tgcpu == TGCPU_PDP6 || tgcpu == TGCPU_KA)
		{
		simfix (p);
		return;	/* Simulated single Fix for PDP-6/KA10 */
		}
	    break;
	case P_DSNGL:
	    simdsngl (p);
	    return;	/* "Double to Single" */

	case P_ADJSP:
	    if (!tgmachuse.adjsp) {
		simadjsp(p);
		return;
	    }
	    break;

	case P_ADJBP:
	    if (!tgmachuse.adjbp) {
		simadjbp(p);
		return;
	    }
	    break;

	case P_DMOVE:
	case P_DMOVEM:
	case P_DMOVN:
	    if (!tgmachuse.dmovx) {
		simdmovx(p);
		return;
	    }
	    break;

	case P_DFAD:
	case P_DFSB:
	case P_DFMP:
	case P_DFDV:
	    if (tgcpu == TGCPU_PDP6 || tgcpu == TGCPU_KA) {
		simdfop(p);
		return;
	    }
	    break;

	case P_SETZ:
	case P_SETO:
	    if (!(p->Pop & POF_BOTH)
	      && (p->Ptype & PTF_ADRMODE) != PTA_ONEREG
	      && (p->Ptype & PTF_ADRMODE) != PTA_REGIS)
		{
		outop (p->Pop);
		outreg (p->Preg);
		outnl ();
		return;
		}
	    break;

    /* End of simulated ops; switch continued on next page! */
	    
    /* Switch continued from previous page!  Start of "real" ops. */

    /*
    ** If we are doing a test or comparison with a number, and the number
    ** is larger than 18 bits, we have to use a literal.
    ** We also have to perform a similar transformation if we want
    ** to compare the register with an immediate address.
    ** This entails changing the opcode from TRN to TDN, CAI to CAM, etc.
    ** Note this is NOT an optimization -- it is needed to avoid generating
    ** impossible instructions.
    */
	case P_TRN:
	case P_TRC:
	case P_TRZ:
	case P_TRO:
	case P_CAI:
	    if (typ != PTA_RCONST || (p->Pvalue &~ 0777777L) == 0)
		break;
	    if ((p->Pvalue & 0777777L) == 0)
		{
		switch (p->Pop & POF_OPCODE)
		    {
		    case P_TRN:
			i = P_TRN ^ P_TLN;
			break;
		    case P_TRO:
			i = P_TRO ^ P_TLO;
			break;
		    case P_TRZ:
			i = P_TRZ ^ P_TLZ;
			break;
		    case P_TRC:
			i = P_TRC ^ P_TLC;
			break;
		    default:
			i = 0;
			break;
		    }
		if (i)
		    {
		    p->Pop ^= i;			/* Flip from RH to LH */
		    p->Pvalue = ((unsigned INT) p->Pvalue) >> 18;
		    break;
		    }
		}
	    if (! (p->Pvalue &~ 0777777L))
		break; /* still too big? */
	    p->Pop = directop (p->Pop);	/* Turn into memory version */
	    typ |= PTF_IMM;		/* Make PTV_IMMED so outinstr hacks bigness */
	    break;

    /* Optimization for non-test bitwise operations (IOR, AND, XOR).
    ** We try turning these into tests to avoid referencing memory
    ** for a literal constant.
    */
	case P_IOR:
	    if (!optobj || typ != PTV_IMMED || (p->Pvalue &~ 0777777L) == 0)
		break;			/* Can't or don't optimize */
	    if ((p->Pvalue & 0777777L) == 0) /* x,,0 */
		{
		p->Pop = P_TLO;
		typ = PTA_RCONST;
		p->Pvalue = ((unsigned INT) p->Pvalue) >> 18;
		}
	    else if (( (unsigned INT) p->Pvalue >> 18) == 0777777L) /* 777777,,x */
		{
		p->Pop = P_ORCM;
		p->Pvalue = (~p->Pvalue) & 0777777L;
		}
	    break;

	case P_XOR:
	    if (!optobj || typ != PTV_IMMED || (p->Pvalue &~ 0777777L) == 0)
		break;			/* Can't or don't optimize */
	    if ((p->Pvalue & 0777777L) == 0) /* x,,0 */
		{
		p->Pop = P_TLC;
		typ = PTA_RCONST;
		p->Pvalue = ((unsigned INT) p->Pvalue) >> 18;
		}
	    else if (( (unsigned INT) p->Pvalue >> 18) == 0777777L) /* 777777,,x */
		{
		p->Pop = P_EQV;
		p->Pvalue = (~p->Pvalue) & 0777777L;
		}
	    break;

	case P_AND:
	    if (!optobj || typ != PTV_IMMED || (p->Pvalue &~ 0777777L) == 0)
		break;			/* Can't or don't optimize */
	    if ((p->Pvalue & 0777777L) == 0777777L) /* x,,777777 */
		{
		p->Pop = P_TLZ;
		typ = PTA_RCONST;
		/* The host INT may be wider than a target word.
                 * Complement and extract only the target left half. */
                p->Pvalue = ((unsigned INT) (~p->Pvalue) >> 18)
                    & 0777777L;
		}
	    else if (( (unsigned INT)p->Pvalue >> 18) == 0777777L) /* 777777,,x */
		{
		p->Pop = P_TRZ;
		typ = PTA_RCONST;
		p->Pvalue = (~p->Pvalue) & 0777777L;
		}
	    break;
	    
    /*
    ** Signed integer multiplication by a power of two is better done as an ASH
    ** (arithmetic shift - not the same as LSH).  Don't try this
    ** for division, as the result is incorrect for negative numbers!
    ** Note that unsigned multiplication will use P_MUL, not P_IMUL.
    ** Note the subtle test for power-of-two-ness which relies on
    ** twos-complement arithmetic.
    **
    ** Similarly, floating multiply by two becomes FSC (floating scale).
    ** Division is OK, unlike the integer case.
    ** This can only work for single-precision floats (not doubles).
    ** Otherwise we fall through to the other floating code.
    */
	case P_IMUL:
	    if (optobj && typ == PTV_IMMED && (p->Pvalue & (p->Pvalue - 1)) == 0)
		{
		p->Pvalue = binexp (p->Pvalue);	/* get # of bits to shift */
		p->Pop = P_ASH;			/* and opcode */
		typ = PTA_RCONST;			/* and code type */
		}
	    break;

	case P_FMPR:		/* If doing single-precision mult or div */
	case P_FDVR:
	    if (optobj
	      && typ == PTA_FCONST		/* If operand is a float constant */
	      && (i = fltpow2 (p)) != 0)	/* and is a power of 2 */
		{
		p->Pvalue = (p->Pop == P_FDVR) ? -i : i;
		p->Pop = P_FSC;
		typ = PTA_RCONST;
		break;
		}

    /*
    ** Optimize moves of constants to use immediate form if possible.
    ** A check for "float" constants, which can be
    ** MOVSI'd into the LH if their RH is zero, is made in outinstr ().
    ** "double" constants
    ** normally do not come here as they use DMOVx, but it is possible
    ** as part of a code sequence that zeros the second AC separately.
    */
	/* FALLTHROUGH */
	case P_MOVN:
	    if (!optobj || typ != PTV_IMMED || (p->Pvalue &~ 0777777L) == 0)
		break;
	    if ((p->Pvalue & ((INT)0777777777777)) == ((INT)0400000000000))
		break;			/* avoid bad MOVSI form for INT_MIN */
	    p->Pop = P_MOVE;		/* re-invert P_MOVN */
	    p->Pvalue = - p->Pvalue;	/* for fixup into P_MOVSI */
	/* FALLTHROUGH */
	case P_MOVE:
	    if (!optobj || typ != PTV_IMMED)
		break;
	    if (p->Pvalue && (p->Pvalue & 0777777L) == 0)
		{
		p->Pop = P_MOVS;	/* MOVEI of left half quantity */
		p->Pvalue = (((unsigned INT) p->Pvalue) & 0777777777777L) >> 18;	/* becomes MOVSI */
		}
	    break;
	default:
	    ;	/* do nothing */
	}
    /* End of moby switch on instruction opcode! */

    typ |= p->Ptype & PTF_SKIPPED;
    p->Ptype = typ;	/* Put back type in case it was changed. */
    outinstr (p);	/* Output the instruction! */
}

/* OUTINSTR (p) - Output instruction.
**
** We give a skipped-over op an extra space of indentation, to make it look
** more like human code (big deal) and to make debugging KCC easier.
*/
static void
outinstr (PCODE *p)
{

    int big, i, opr;

    /* Some late rewrites represent a zero immediate as an immediate
    ** indexed address rather than PTV_IMMED, so the ordinary peephole
    ** no-op sweep cannot see it.  Drop exact unskipped identity operations
    ** here rather than adding another optimizer state or pass.
    */
    if (optobj && !(p->Ptype & PTF_SKIPPED)
      && (p->Pop == P_ADD || p->Pop == P_SUB
       || p->Pop == P_IOR || p->Pop == P_XOR)
      && (p->Ptype & PTF_IMM)) {
        if (((p->Ptype & PTF_ADRMODE) == PTA_RCONST && p->Pvalue == 0)
          || ((p->Ptype & PTF_ADRMODE) == PTA_MINDEXED
           && p->Pptr == NULL && p->Pindex == 0 && p->Poffset == 0))
            return;
    }

    outtab ();				/* Start instruction output w/ tab */
    if (p->Ptype & PTF_SKIPPED)		/* Indent skipped-over instr */
	outc (' ');

    switch (p->Ptype & PTF_ADRMODE)
	{

	case PTA_ONEREG:
#if SYS_CSI
	    if (p->Pop == P_MUUO)
		{
		outstr (p->p_im.mnemonic);
		if (p->p_im.p_chnl != -1)	/* KAR-6/91, chgd sentinal to -1 */
		    {
		    outtab ();	/* KAR-2/92, chgd outreg () to outnum () call */
		    outnum (p->p_im.p_chnl);
		    outc (',');
		    }
		else
		    outreg (p->Preg);
		}
	    else
#endif
		{
		outop (p->Pop);
		outreg (p->Preg);
		}

	    break;

	case PTA_REGIS:
	    outop (p->Pop);
	    outreg (p->Preg);

	    if (KCC_MLIST && Register_Preserve (p->Pr2))
		outid (Reg_Id[p->Pr2 -
		      (r_maxnopreserve + 1)]->Sname); /* FW 2A (47) */
	    else if (KCC_MLIST && p->Pr2 == R_SP)
		outid ("SP");
	    else
		outnum (p->Pr2);
	    break;

    /* PTA_MINDEXED operands require special hackery when the operand is
    ** being used in an immediate fashion, i.e. the address value itself
    ** is needed.  This can happen either if the operand is marked
    ** immediate (PTF_IMM set) or if the opcode is one that treats E as
    ** an immediate operand (only CAIx and TRx are checked).
    */
	case PTA_MINDEXED:
	    if (p->Pop == P_NULPTR)
		{
		outnpd (p);
		break;
		}

	    if (! (p->Ptype & PTF_IMM))
		{
	    /* Not using immediate address, only need to check for
	    ** instrs that are always immediate.
	    */
		if ((i = directop (p->Pop)) != 0) /* Convert CAIx to CAMx? */
		    {
		    p->Pop = i;		/* Ugh, convert to direct form */
		/* Fall past to do MOVEI */
		    }
		else
		    {
		/* Normal operand, easy! */

#if SYS_CSI
		    if (p->Pop == P_MUUO)
			{
			outstr (p->p_im.mnemonic);
		    /* KAR-6/91, changed sentinal value to -1 from 0 */
			if (p->p_im.p_chnl != -1)
			    outreg (p->p_im.p_chnl);
			else
			    outreg (p->Preg);
			}
		    else
#endif
			{
			outop (p->Pop);
			outreg (p->Preg);
			}

		    outaddress (p);		/* and address */
		    break;			/* Done! */
		    }
		}

	/* Instruction is using an immediate address.
	*/
	    if (p->Pop == P_MOVE || p->Pop == P_MOVEI)
		{
		outop (P_MOVEI);
		outreg (p->Preg);	/* Use given reg */
		outaddress (p);	/* and address */
		break;
		}
        /* A direct local symbol address is an 18-bit E operand.
        ** ADDI/SUBI and CAI use the very same value as MOVEI.  Avoid
        ** materializing it in the reserved, callee-preserved AC16:
        ** a late peephole may introduce this form after the prologue
        ** summary has proved that the function does not need AC16.
        */
        if (p->Pptr && !p->Pindex && !(p->Ptype & PTF_IND)) {
            if (p->Pop == P_ADD || p->Pop == P_SUB) {
                outop(p->Pop);
                outc(GAS_DIALECT ? 'i' : 'I');
                outreg(p->Preg);
                outaddress(p);
                break;
            }
            if ((p->Pop & POF_OPCODE) == P_CAM) {
                outop(immedop(p->Pop));
                outreg(p->Preg);
                outaddress(p);
                break;
            }
        }
	/* Instruction needs an MOVEI preceding it.  Barf if we
	** generated a skip over this instr in the mistaken belief it
	** only occupied 1 word, which means that oneinstr () was either
	** wrong or wasn't called.  In particular, this should never happen
	** for the second of a cascaded skip.
	*/
	    if (p->Ptype & PTF_SKIPPED)
		int_error ("outinstr: MOVEI skipped");
	    outop (P_MOVEI);
	    outreg (R_SCRREG);	/* simulate by MOVEI into scratch */
	    outaddress (p);		/* of desired address */
	    outnl ();
	    outtab ();
	    outop (p->Pop);		/* followed by real instruction */
	    outreg (p->Preg);	/* into desired reg */
	    outnum (R_SCRREG);	/* from scratch reg */
	    break;

    /* PTA_PCONST requires some special checks for immediate pointer
    ** operands, which are distinguished by the lack of a word address
    ** symbol (Pptr is NULL).
    ** These should only be seen for TDZ, TDO, and IOR.
    ** TDZ uses them to mask out the P+S fields of a ptr (converting to wd ptr)
    ** IOR uses them to generate a byte ptr from a word ptr.
    ** TDOx is sometimes seen due to conversion from an IOR.
    ** Not clear if anything else can ever have a null word address.
    */
	case PTA_PCONST:
	    i = 0;
	    if (p->Pptr == NULL)
		switch (p->Pop & POF_OPCODE)
		    {
		    case P_TDZ:
			i = P_TDZ ^ P_TLZ;
			break;	/* Change TDZ to TLZ */
		    case P_TDO:
			i = P_TDO ^ P_TLO;
			break;	/* Change TDO to TLO */
#if 0
		    case P_IOR:
			i = P_IOR ^ P_TLO;
			break;	/* Change IOR to TLO */
#else
		    case P_IOR:
			i = P_IOR ^ P_HRLI;
			break;	/* Change IOR to HRLI */
#endif
		    default:
			;	/* do nothing */
		    }
	    if (i)			/* If can use immediate form, */
		{
		outop (p->Pop ^ i);		/* change opcode and output it! */
		outreg (p->Preg);
		outpti ((int) p->Pbsize, p->Poffset); /* Output immediate P+S sym */
		}
	    else
		{
		outop (p->Pop);		/* Normal full-word pointer constant */
		outreg (p->Preg);
		outc ('[');
		outptr (p->Pptr, (int) p->Pbsize, p->Poffset);
		outc (']');
		}
	    break;

	case PTA_BYTEPOINT:
	    outop (p->Pop);
	    outreg (p->Preg);
	    outc ('[');
	    if (GAS_DIALECT)
		{
		int bppos;
		int bpsiz;
		bppos = (p->Pbsize >> 12) & 077;
		bpsiz = (p->Pbsize >> 6) & 077;
		fprintf (out, "POINT %d,", bpsiz);
		outaddress (p);
		fprintf (out, ",%d", 35 - bppos);
		}
	    else
		{
		outnum (p->Pbsize);	/* Output P+S field */
		outstr (",,");
		outaddress (p);		/* Now add right half addr+offset (index) */
		}
	    outc (']');
	    break;

	case PTA_RCONST:
	    outop (opr = p->Pop);
	    big = 1;		/* Assume full-word operand */
	    if ((popflg[opr&POF_OPCODE]&PF_EIMM)	/* If op takes E as immed op */
	      || ! (p->Ptype & PTF_IMM))		/* or optype not marked "imm"*/
		big = 0;				/* then just output OP R,val */
	    else
		{
	    /* Op is not an E-immediate type, but is marked as "immediate".
	    ** So either we generate an opI form,
	    ** or make the operand into a memory literal as in OP R,[val].
	    */
		if ((popflg[opr&POF_OPCODE] & PF_OPI)	/* If op can be opI,*/
		  && (p->Pvalue &~ 0777777L) == 0)	/* and operand has zero LH, */
		    {
		    outc (GAS_DIALECT ? 'i' : 'I'); /* make immediate op */
		    big = 0;			/* and say small operand */
		    }
		}
	    outreg (p->Preg);		/* Output reg and comma */
	    if (big)
		{
		outc ('[');
		outnum (p->Pvalue);
		outc (']');
		}
	    else
		outnum (p->Pvalue);
	    break;


	case PTA_FCONST:
	    switch (p->Pop & POF_OPCODE)
		{
		case P_FADR:
		case P_FSBR:	/* Single-precision operations */
		case P_FMPR:
		case P_FDVR:	/* can be optimized sometimes */
		case P_MOVS:
		    big = bigfloat (p);	/* Set flag 0 if small */
		    if (!tgmachuse.fpimm && (p->Pop & POF_OPCODE) != P_MOVS)
			big = 1;	/* PDP-6 has no FP immediate mode */
		    break;
		case P_MOVE:		/* Check for quick setup of float */
		    if ((big = bigfloat (p)) == 0)
			p->Pop = P_MOVS;	/* MOVE R,[flt] into MOVSI R, (flt) */
		    break;
		default:			/* Always big otherwise */
		    big = 1;
		    break;
		}
	    if (GAS_DIALECT && !big)
		{
		/* DEC MACRO accepts forms such as MOVSI R,(floatword)
		 * and FADRI R,(floatword).  The DAIMON/GAS-like
		 * dialect deliberately treats parentheses as normal
		 * expression grouping, so those forms either assemble
		 * as the wrong halfword or become dialect-specific.
		 * Emit an explicit literal instead.
		 */
		if ((p->Pop & POF_OPCODE) == P_MOVS)
		    outop (P_MOVE);
		else
		    outop (p->Pop);
		outreg (p->Preg);
		outc ('[');
#ifdef  __COMPILER_KCC__		/* native mode */
		outnum (* (INT *) (&p->Pfloat));
#else					/* host may not be PDP-10! */
		outnum (p->Pfloatword);
#endif
		outc (']');
		break;
		}

	    outop (p->Pop);
	    if (!big)
		outc (GAS_DIALECT ? 'i' : 'I');
	    outreg (p->Preg);
	    if (big)
		outc ('[');
	    else
		{
		outc (' ');
		outc ('(');
		}
#ifdef  __COMPILER_KCC__		/* native mode */
	    outnum (* (INT *) (&p->Pfloat));	/* Pass float as INT val */
#else					/* host may not be PDP-10! */
	    /* The hosted PCODE field is already an exact 36-bit target word. */
	    outnum (p->Pfloatword);
#endif
	    outc (big ? ']' : ')');

	/* Add a readable comment so humans can understand what the floating
	 * constant is.  However, because this is slow, only do it when
	 * we know the assembler output is going to stay around.
	 */
	    if (!delete) {		/* If keeping asm file around */
#ifdef __COMPILER_KCC__
		fprintf (out,"\t; %.20g",p->Pfloat);
#else
		outstr ("\t; exact PDP-10 single word");
#endif
	    }
	    break;

        case PTA_DCONST1:
        case PTA_DCONST2:
            i = (p->Ptype & PTF_ADRMODE) == PTA_DCONST1 ? 1 : 2;
            outop(p->Pop);
            outreg(p->Preg);
            outc('[');
#ifdef __COMPILER_KCC__
            if (tgmachuse.mapdbl)
                outmpdbl(p->p_u.p_di, i, 1);
            else
#endif
                outpnum((i == 1 ? p->Pdouble1 : p->Pdouble2) & (unsigned INT)0777777777777);
            outc(']');
            break;

        case PTA_DCONST:
            outop(p->Pop);
            outreg(p->Preg);
            if (!p->Pdouble1 && !p->Pdouble2) {
                outstr(crtsnam[CRT_ZERO]);
                crtref[CRT_ZERO]++;
            } else {
                outc('[');
#ifdef __COMPILER_KCC__
                if (tgmachuse.mapdbl)
                    outmpdbl(p->p_u.p_di, 3, 1);
                else
#endif
                {
                    outpnum(p->Pdouble1 & (unsigned INT)0777777777777);
                    if (GAS_DIALECT) outc(',');
                    else { outnl(); outtab(); outtab(); }
                    outpnum(p->Pdouble2 & (unsigned INT)0777777777777);
                }
                outc(']');
            }
            break;

	default:
	    int_error ("outinstr: bad adrmode %d", (p->Ptype & PTF_ADRMODE));
	}
    outnl ();			/* Done with instruction, finish off! */

    if (vrbfun)
	_word_cnt++;
}

static int
directop (int op)
{
    switch (op & POF_OPCODE)
	{
	case P_CAI:
	    return op ^ (P_CAI ^ P_CAM);
	case P_TRN:
	    return op ^ (P_TRN ^ P_TDN);
	case P_TRO:
	    return op ^ (P_TRO ^ P_TDO);
	case P_TRC:
	    return op ^ (P_TRC ^ P_TDC);
	case P_TRZ:
	    return op ^ (P_TRZ ^ P_TDZ);
	default:
	    return 0;
	}
}

/* SIMUFLTR - Output expansion of P_UFLTR unsigned float "instruction".
**	UFLTR R,M
**		R = register to leave single-precision float in.
**		M = any memory reference to single-word integer operand
**
** Note that for machines without the FLTR instruction, we don't even
** bother to get things right since the usual substitute (FSC R,233) won't
** work.  Need a fancy KA-10 float routine.
**
** Expands into:
**	if R == M	if R != M
**	SKIPGE 16,M	SKIPGE R,M	; Fetch or copy the float
**	 LSH R,-1	 LSH R,-1	; If sign bit set, shift down
**	FLTR R,R	FLTR R,R	; Float the positive integer!
**	CAIGE 16,	SKIPGE M	; If number was shifted,
**	 FSC R,1	 FSC R,1	; adjust exponent accordingly.
*/
static void
simufltr (PCODE *p)
{
    static int ufltr_label = 0;
    int lab = ++ufltr_label;
    int r = p->Preg;
    int mr = ((p->Ptype&PTF_ADRMODE) == PTA_REGIS) ? p->Pr2 : -1;

    if (mr != r)
	{
	p->Pop = P_MOVE;
	outinstr (p);
	}

    if (tgcpu == TGCPU_PDP6 || tgcpu == TGCPU_KA)
	{
	    fprintf (out,"\tTLNN\t%o,0777000\n", r);
	    fprintf (out,"\t JRST\t%%UFL%o\n", lab);
	    fprintf (out,"\tLSH\t%o,-011\n", r);
	    fprintf (out,"\tFSC\t%o,0233\n", r);
	fprintf (out,"\tFSC\t%o,011\n", r);
	fprintf (out,"\tJRST\t%%UFX%o\n", lab);
	fprintf (out,"%%UFL%o:\tFSC\t%o,0233\n", lab, r);
	fprintf (out,"%%UFX%o:\n", lab);
	return;
	}

    fprintf (out,"\tMOVE\t%o,0%o\n", R_SCRREG, r);
    fprintf (out,"\tJUMPGE\t%o,.+2\n", R_SCRREG);
    fprintf (out,"\t LSH\t%o,-1\n", r);
    fprintf (out,"\tFLTR\t%o,0%o\n", r, r);
    fprintf (out,"\tJUMPGE\t%o,.+2\n", R_SCRREG);
    fprintf (out,"\t FSC\t%o,1\n", r);
}

/* SIMFLTR - Output expansion of P_FLTR for PDP-6/KA10.
**	FLTR is not a PDP-6/KA10 hardware instruction.  FSC alone
**	creates an unnormalized floating word from an integer: e.g.
**	1024 becomes 233000002000 instead of canonical 213400000000.
**	Adding floating zero with rounding normalizes the fraction
**	and exponent; only then restore the floating sign.
*/
static void
simfltr (PCODE *p)
{
    int r = p->Preg;

    if ((p->Ptype&PTF_ADRMODE) != PTA_REGIS || r != p->Pr2)
	{
	p->Pop = P_MOVE;
	outinstr (p);
	}
    fprintf (out, "\tMOVE\t16,0%o\n", r);
    outstr ("\tJUMPGE\t16,.+2\n");
    fprintf (out, "\tMOVNS\t%o\n", r);
    fprintf (out, "\tFSC\t%o,0233\n", r);
    fprintf (out, "\tFADR\t%o,[0]\n", r);
    outstr ("\tCAIGE\t16,\n");
    fprintf (out, "\t MOVNS\t%o\n", r);
}

/* SIMFIX - Output expansion of P_FIX for PDP-6/KA10.
**	FIX is not a PDP-6/KA10 hardware instruction.  Convert a single
**	floating operand to a signed integer using the same exponent/fraction
**	shape as the double-fix expansion, but with a single ASH.
*/
static void
simfix (PCODE *p)
{
    int r = p->Preg;

    if ((p->Ptype&PTF_ADRMODE) != PTA_REGIS || r != p->Pr2)
	{
	p->Pop = P_MOVE;
	outinstr (p);
	}
    fprintf (out, "\tHLRE\t16,0%o\n\tASH\t16,-011\n", r);
    fprintf (out, "\tJUMPGE\t16,.+3\n");
    fprintf (out, "\tMOVNS\t%o\n", r);
    outstr ("\tTRC\t16,-01\n");
    fprintf (out, "\tTLZ\t%o,0777000\n", r);
    fprintf (out, "\tASH\t%o,-0233(16)\n", r);
    outstr ("\tCAIGE\t16,\n");
    fprintf (out, "\t MOVNS\t%o\n", r);
}

static void
outadjsp(INT n)
{
    if (tgmachuse.adjsp) {
	outstr ("\tADJSP\t17,");
	outnum (n);
	outnl ();
    }
    else if (n < 0) {
	/*
	** Do not emit ADD 17,[-N,,-N] here.  On real PDP-6/KA10
	** two's-complement ADD, carry out of the right half feeds the
	** left half, so ADD with a negative double-half literal only
	** accidentally behaved like stack decrement under old buggy SIMH
	** ADD semantics.  Use SUB with a positive [N,,N], matching the
	** GCC PDP-10 backend and the hardware pushdown-list intent.
	*/
	outstr ("\tSUB\t17,[");
	outnum (-n);
	outstr (",,");
	outnum (-n);
	outstr ("]\n");
    }
    else {
	outstr ("\tADD\t17,[");
	outnum (n);
	outstr (",,");
	outnum (n);
	outstr ("]\n");
    }
}

static void
simadjsp (PCODE *p)
{
    int mode;

    if (p->Preg != R_SP) {
	int_error ("simadjsp: bad form");
	outinstr (p);
	return;
    }
    mode = p->Ptype & PTF_ADRMODE;
    if (mode == PTA_RCONST) {
        outadjsp(p->Pvalue);
        return;
    }
    if (mode == PTA_MINDEXED && p->Pptr == NULL && p->Poffset == 0
      && p->Pindex != 0 && p->Pindex != R_SP) {
        /* PDP-6/KA10 have no ADJSP.  A runtime adjustment N must be
        ** added to both halves of the pushdown pointer.  AC0 is never
        ** allocated by KCC, so use it to form [N,,N] without consuming
        ** another virtual register. */
        fprintf(out, "\tMOVE\t0,%o\n", p->Pindex);
        fprintf(out, "\tHRL\t0,%o\n", p->Pindex);
        outstr("\tADD\t17,0\n");
        return;
    }
    int_error("simadjsp: unsupported runtime form");
    outinstr(p);
}

/* Common signed byte displacement calculation. The caller supplies real
** stack slots for pointer, count, and divisor (at 0(17)).  AC13/14 are
** scratch; AC13 can also form the address once its quotient is stored.
*/
static void
outadjbp_calculate (int n, int ptr, int count)
{
    fprintf(out, "\tHLRZ\t13,%d(17)\n", ptr);
    outstr("\tLSH\t13,-6\n");
    outstr("\tANDI\t13,077\n");
    fprintf(out, "\tJUMPE\t13,%%ADJR%o\n", n);
    outstr("\tMOVEM\t13,0(17)\n");
    /* Both divides must use the saved AC13:14 pair.  IDIV 14 would
    ** overwrite the caller's AC15 with the remainder. */
    outstr("\tMOVEI\t13,044\n");
    outstr("\tIDIV\t13,0(17)\n");
    fprintf(out, "\tJUMPE\t13,%%ADJR%o\n", n);

    /* IDIV truncates: adjust negative remainder to floor division. */
    outstr("\tMOVEM\t13,0(17)\n");
    fprintf(out, "\tMOVE\t13,%d(17)\n", count);
    outstr("\tIDIV\t13,0(17)\n");
    fprintf(out, "\tJUMPGE\t14,%%ADJA%o\n", n);
    outstr("\tSUBI\t13,1\n");
    outstr("\tADD\t14,0(17)\n");

    /* Change only the address half, preserving P/S/index fields. */
    fprintf(out, "%%ADJA%o:\tMOVEM\t13,0(17)\n", n);
    fprintf(out, "\tHRRZ\t13,%d(17)\n", ptr);
    outstr("\tADD\t13,0(17)\n");
    fprintf(out, "\tHRRM\t13,%d(17)\n", ptr);
    fprintf(out, "\tJUMPE\t14,%%ADJR%o\n", n);
    fprintf(out, "%%ADJP%o:\tIBP\t%d(17)\n", n, ptr);
    fprintf(out, "\tSOJG\t14,%%ADJP%o\n", n);
}

static void
outadjbp_body (void)
{
    static int adjbp_label = 0;
    int n = adjbp_label++;

    if (tgcpu == TGCPU_PDP6) {
        /* Private local helper ABI: caller owns count and pointer slots
        ** immediately beneath the return address. Update the pointer in
        ** place; preserve every AC except the stack pointer.  Do not
        ** duplicate operands or require the caller to save AC1.
        */
        outadjsp(3);
        outstr("\tMOVEM\t13,-2(17)\n");
        outstr("\tMOVEM\t14,-1(17)\n");
        outstr("\tMOVE\t13,-4(17)\n");
        fprintf(out, "\tJUMPE\t13,%%ADJR%o\n", n);
        outstr("\tMOVE\t13,-5(17)\n");
        fprintf(out, "\tJUMPE\t13,%%ADJR%o\n", n);
        outadjbp_calculate(n, -4, -5);
        fprintf(out, "%%ADJR%o:\tMOVE\t14,-1(17)\n", n);
        outstr("\tMOVE\t13,-2(17)\n");
        outadjsp(-3);
    } else {
        /* Register ABI for the local helper on later targets. */
        fprintf(out, "\tJUMPE\t1,%%ADJX%o\n", n);
        fprintf(out, "\tJUMPE\t16,%%ADJX%o\n", n);
        outadjsp(5);
        outstr("\tMOVEM\t13,-4(17)\n");
        outstr("\tMOVEM\t14,-3(17)\n");
        outstr("\tMOVEM\t1,-2(17)\n");
        outstr("\tMOVEM\t16,-1(17)\n");
        outadjbp_calculate(n, -2, -1);
        fprintf(out, "%%ADJR%o:\tMOVE\t1,-2(17)\n", n);
        outstr("\tMOVE\t14,-3(17)\n");
        outstr("\tMOVE\t13,-4(17)\n");
        outadjsp(-5);
    }
    fprintf(out, "%%ADJX%o:\n", n);
}

/* Marshal into the private PDP-6 helper's two actual memory operands.
** The result replaces the pointer slot and can be loaded straight into
** the destination without an AC1 save/restore or any low-core AC read.
*/
static void
simadjbp_stack (PCODE *p)
{
    PCODE q;

    outadjsp(2);
    if ((p->Ptype & ~PTF_SKIPPED) == PTV_IMMED) {
        fprintf(out, "\tMOVEM\t%o,0(17)\n", p->Preg);
        outstr("\tMOVE\t16,[");
        outnum(p->Pvalue);
        outstr("]\n\tMOVEM\t16,-1(17)\n");
    } else {
        fprintf(out, "\tMOVEM\t%o,-1(17)\n", p->Preg);
        if ((p->Ptype & PTF_ADRMODE) == PTA_REGIS) {
            fprintf(out, "\tMOVEM\t%o,0(17)\n", p->Pr2);
        } else {
            q = *p;
            q.Pop = P_MOVE;
            q.Preg = R_SCRREG;
            if ((q.Ptype & PTF_ADRMODE) == PTA_BYTEPOINT &&
                q.Pptr == NULL) {
                outstr("\tMOVEI\t16,");
                outnum(q.Poffset - (q.Pindex == R_SP ? 2 : 0));
                if (q.Pindex != 0)
                    fprintf(out, "(%o)", q.Pindex);
                outnl();
                outstr("\tHRLI\t16,");
                outnum(q.Pbsize);
                outnl();
            } else {
                if (q.Pindex == R_SP &&
                    (q.Ptype & PTF_ADRMODE) != PTA_BYTEPOINT &&
                    q.Pbsize == 0)
                    q.Poffset -= 2;
                outinstr(&q);
            }
            outstr("\tMOVEM\t16,0(17)\n");
        }
    }
    outstr("\tPUSHJ\t17,%ADJBPH\n");
    simadjbp_ref = 1;
    fprintf(out, "\tMOVE\t%o,0(17)\n", p->Preg);
    outadjsp(-2);
}

static void
simadjbp (PCODE *p)
{
    PCODE q;
    INT n;
    int npush, srcreg;

    if (GAS_DIALECT && tgcpu == TGCPU_PDP6 &&
        ((p->Ptype & ~PTF_SKIPPED) != PTV_IMMED ||
         p->Pvalue < 0 || p->Pvalue > 3)) {
        simadjbp_stack(p);
        return;
    }

    if ((p->Ptype & ~PTF_SKIPPED) != PTV_IMMED) {
        srcreg = (((p->Ptype & PTF_ADRMODE) == PTA_REGIS) ? p->Pr2 : -1);

        /* KA10 and later can read accumulators through ordinary effective
        ** addresses.  Only PDP-6 needs the conservative two-word stack
        ** marshal below.  Move the simulated ADJBP operands directly into
        ** the helper ABI registers when that cannot destroy an AC16-based
        ** pointer before it is read.
        */
        if (tgcpu != TGCPU_PDP6
          && !(p->Preg == 1 && (srcreg == R_SCRREG
            || p->Pindex == R_SCRREG))) {
            npush = 0;
            if (p->Preg != 1) {
                outstr("\tPUSH\t17,1\n");
                ++npush;
            }
            q = *p;
            q.Pop = P_MOVE;
            q.Preg = 1;
            if (p->Preg == 1)
                outstr("\tMOVE\t16,1\n");
            if ((q.Ptype & PTF_ADRMODE) == PTA_BYTEPOINT
              && q.Pptr == NULL) {
                outstr("\tMOVEI\t1,");
                outnum(q.Poffset - (q.Pindex == R_SP ? npush : 0));
                if (q.Pindex != 0)
                    fprintf(out, "(%o)", q.Pindex);
                outnl();
                outstr("\tHRLI\t1,");
                outnum(q.Pbsize);
                outnl();
            } else {
                if (q.Pindex == R_SP && q.Pbsize == 0)
                    q.Poffset -= npush;
                /* The helper ABI receives its pointer in AC1.  If the
                ** original pointer is already AC1, this marshaling MOVE is
                ** an exact no-op created below the peephole layer.
                */
                if ((q.Ptype & PTF_ADRMODE) != PTA_REGIS || q.Pr2 != 1)
                    outinstr(&q);
            }
            if (p->Preg != 1 && p->Preg != R_SCRREG)
                fprintf(out, "\tMOVE\t16,%o\n", p->Preg);
            if (GAS_DIALECT) {
                outstr("\tPUSHJ\t17,%ADJBPH\n");
                simadjbp_ref = 1;
            } else {
                fprintf(out, "\tPUSHJ\t17,%s\n", crtsnam[CRT_ADJBP]);
                ++crtref[CRT_ADJBP];
            }
            if (p->Preg != 1) {
                fprintf(out, "\tMOVE\t%o,1\n", p->Preg);
                outstr("\tPOP\t17,1\n");
            }
            return;
        }

	npush = 0;
	if (p->Preg != 1) {
	    outstr("\tPUSH\t17,1\n");
	    ++npush;
	}
	q = *p;
	q.Pop = P_MOVE;
	q.Preg = (p->Preg == R_SCRREG) ? 13 : R_SCRREG;
        if (srcreg >= 0)
            ;                           /* Marshal the source AC below. */
	else if ((q.Ptype & PTF_ADRMODE) == PTA_BYTEPOINT
	  && q.Pptr == NULL) {
	    fprintf(out, "\tMOVEI\t%o,", q.Preg);
	    outnum(q.Poffset - (q.Pindex == R_SP ? npush : 0));
	    if (q.Pindex != 0)
		fprintf(out, "(%o)", q.Pindex);
	    outnl();
	    fprintf(out, "\tHRLI\t%o,", q.Preg);
	    outnum(q.Pbsize);
	    outnl();
	} else {
	    if (q.Pindex == R_SP
	      && ((q.Ptype & PTF_ADRMODE) != PTA_BYTEPOINT)
	      && q.Pbsize == 0)
		q.Poffset -= npush;
	    outinstr(&q);
	}
	/* PDP-6 accumulators are not readable through low-core effective
	** addresses.  Marshal count and pointer through stack memory instead
	** of attempting register-to-register MOVE/SETM/EXCH transfers.
	** The helper receives AC1 = byte pointer and AC16 = signed byte count,
	** and returns the adjusted pointer in AC1.
	*/
	outadjsp(2);
	fprintf(out, "\tMOVEM\t%o,-1(17)\n", p->Preg);
        if (srcreg >= 0)
            fprintf(out, "\tMOVEM\t%o,0(17)\n", srcreg);
        else
            fprintf(out, "\tMOVEM\t%o,0(17)\n", q.Preg);
	outstr("\tMOVE\t1,0(17)\n");
	outstr("\tMOVE\t16,-1(17)\n");
	if (GAS_DIALECT) {
	    outstr("\tPUSHJ\t17,%ADJBPH\n");
	    simadjbp_ref = 1;
	} else {
	    fprintf(out, "\tPUSHJ\t17,%s\n", crtsnam[CRT_ADJBP]);
	    ++crtref[CRT_ADJBP];
	}
	if (p->Preg != 1) {
	    outstr("\tMOVEM\t1,0(17)\n");
	    fprintf(out, "\tMOVE\t%o,0(17)\n", p->Preg);
	}
	outadjsp(-2);
	if (p->Preg != 1)
	    outstr("\tPOP\t17,1\n");
	return;
    }

    n = p->Pvalue;
    /* Limit in-line IBP expansion to tiny positive offsets.  Large positive
    ** and negative counts use the shared word-stride pointer helper. */
    if (n < 0 || n > 3) {
	if (p->Preg != 1) {
	    outadjsp(1);
	    outstr("\tMOVEM\t1,0(17)\n");
	    /* PDP-6 accumulators are not ordinary low-core memory operands.
	    ** Transfer the pointer through a real stack slot, not SETM or
	    ** MOVE with a register number as the effective address. */
	    outadjsp(1);
	    fprintf(out, "\tMOVEM\t%o,0(17)\n", p->Preg);
	    outstr("\tMOVE\t1,0(17)\n");
	    outadjsp(-1);
	}
	fprintf(out, "\tMOVE\t%o,[", R_SCRREG);
	outnum(n);
	outstr("]\n");
	if (GAS_DIALECT) {
	    outstr("\tPUSHJ\t17,%ADJBPH\n");
	    simadjbp_ref = 1;
	} else {
	    fprintf(out, "\tPUSHJ\t17,%s\n", crtsnam[CRT_ADJBP]);
	    ++crtref[CRT_ADJBP];
	}
	if (p->Preg != 1) {
	    outadjsp(1);
	    outstr("\tMOVEM\t1,0(17)\n");
	    fprintf(out, "\tMOVE\t%o,0(17)\n", p->Preg);
	    outadjsp(-1);
	    outstr("\tMOVE\t1,0(17)\n");
	    outadjsp(-1);
	}
	return;
    }

    while (n-- > 0)
	fprintf(out, "\tIBP\t%o\n", p->Preg);
}

static int
bumpaddr (PCODE *p)
{
    switch (p->Ptype & PTF_ADRMODE) {
    case PTA_REGIS:
	++p->Pr2;
	return 1;
    case PTA_MINDEXED:
    case PTA_BYTEPOINT:
	++p->Poffset;
	return 1;
    default:
	return 0;
    }
}

static void
outdmovn (int r)
{
    if (tgmachuse.dmovx)
	fprintf(out, "\tDMOVN\t%o,%o\n", r, r);
    else {
	/* PDP-6 and KA10 lack DMOVN.  The historical KA10 DFN
	** operates on a different double-float representation.
	** The portable C D-format instead uses a
	** 35-bit continuation fraction whose high bit duplicates the
	** overall sign.  Two independent MOVNS instructions would drop
	** that sign bit and miss the borrow when low35 is nonzero.
	** Negate the complete 71-bit value and restore the low sign.
	** This clobbers no temporary AC and has no memory overhead.
	*/
	fprintf(out, "\tMOVNS\t%o\n", r);
	fprintf(out, "\tMOVNS\t%o\n", r + 1);
	fprintf(out, "\tAND\t%o,[0377777777777]\n", r + 1);
	fprintf(out, "\tSKIPE\t%o\n", r + 1);
	fprintf(out, "\t SUBI\t%o,1\n", r);
	fprintf(out, "\tTLNE\t%o,0400000\n", r);
	fprintf(out, "\t TLO\t%o,0400000\n", r + 1);
    }
}

static void
simdmovx (PCODE *p)
{
    PCODE q;
    int op = p->Pop & POF_OPCODE;
    int r = p->Preg;

    q = *p;
    if (op == P_DMOVE || op == P_DMOVN) {
	q.Pop = P_MOVE;
	if ((q.Ptype & PTF_ADRMODE) == PTA_DCONST) {
	    q.Ptype = PTA_DCONST1 | (p->Ptype & PTF_SKIPPED);
	    outinstr(&q);
	    q.Preg = r + 1;
	    q.Ptype = PTA_DCONST2 | (p->Ptype & PTF_SKIPPED);
	    outinstr(&q);
	} else if ((q.Ptype & PTF_ADRMODE) == PTA_REGIS
		&& r == q.Pr2 + 1) {
	    /*
	    ** Simulate an upward-overlapping register-pair move in reverse
	    ** order.  MOVE R+1,S after MOVE R,S would otherwise destroy the
	    ** original S+1 value when R == S+1.
	    */
	    q.Preg = r + 1;
	    q.Pr2++;
	    outinstr(&q);
	    q.Preg = r;
	    q.Pr2--;
	    outinstr(&q);
	} else if ((q.Ptype & PTF_ADRMODE) == PTA_MINDEXED
	        && !(q.Ptype & PTF_IND) && q.Pindex != 0 && q.Pindex == r) {
	    /* The peepholer can coalesce the address with the first
	    ** destination AC. Fetch the second word before overwriting
	    ** that address; the original DMOVE computes its EA once. */
	    q.Preg = r + 1;
	    ++q.Poffset;
	    outinstr(&q);
	    q.Preg = r;
	    --q.Poffset;
	    outinstr(&q);
	} else {
	    outinstr(&q);
	    q.Preg = r + 1;
	    if (!bumpaddr(&q)) {
		int_error ("simdmovx: bad DMOVE adrmode");
		return;
	    }
	    outinstr(&q);
	}
	if (op == P_DMOVN)
	    outdmovn(r);
	return;
    }

    if (op == P_DMOVEM) {
	q.Pop = P_MOVEM;
	outinstr(&q);
	q.Preg = r + 1;
	if (!bumpaddr(&q)) {
	    int_error ("simdmovx: bad DMOVEM adrmode");
	    return;
	}
	outinstr(&q);
	return;
    }

    int_error ("simdmovx: bad op");
}

static void
simdfop (PCODE *p)
{
    PCODE q, q2;
    int i, r, op, helper;

    op = p->Pop & POF_OPCODE;
    switch (op) {
    case P_DFAD:
	helper = CRT_KDFAD;
	break;
    case P_DFSB:
	helper = CRT_KDFSB;
	break;
    case P_DFMP:
	helper = CRT_KDFMP;
	break;
    case P_DFDV:
	helper = CRT_KDFDV;
	break;
    default:
	int_error("simdfop: bad op");
	return;
    }

    /* Save the private ABI scratch registers before either operand
    ** is moved. Their saved values also resolve source overlap. */
    for (i = 010; i <= 014; ++i)
        fprintf(out, "\tPUSH\t17,0%o\n", i);

    q = *p;
    q.Pop = P_MOVE;
    if ((q.Ptype & PTF_ADRMODE) == PTA_MINDEXED && q.Pindex == R_SP)
	q.Poffset -= 5;

    if (q.Ptype == PTA_DCONST) {
	q.Preg = 013;
	q.Ptype = PTA_DCONST1 | (p->Ptype & PTF_SKIPPED);
	outinstr(&q);
	q.Preg = 014;
	q.Ptype = PTA_DCONST2 | (p->Ptype & PTF_SKIPPED);
	outinstr(&q);
    } else {
	q2 = q;
	if (!bumpaddr(&q2)) {
	    int_error("simdfop: bad adrmode");
	    return;
	}
	if (((q.Ptype & PTF_ADRMODE) == PTA_MINDEXED && q.Pindex == 013)
	  || (q.Ptype == PTA_REGIS && q.Pr2 == 012)) {
	    q2.Preg = 014;
	    outinstr(&q2);
	    q.Preg = 013;
	    outinstr(&q);
	} else {
	    q.Preg = 013;
	    outinstr(&q);
	    q2.Preg = 014;
	    outinstr(&q2);
	}
    }

    for (i = 0; i < 2; ++i) {
        r = p->Preg + i;
        if (r >= 010 && r <= 014)
            fprintf(out, "\tMOVE\t%o,%d(17)\n", 010+i, r-014);
        else
            fprintf(out, "\tMOVE\t%o,0%o\n", 010+i, r);
    }
    fprintf(out, "\tPUSHJ\t17,%s\n", crtsnam[helper]);
    ++crtref[helper];
    /* If the destination overlaps upward with AC10:11, copy low first. */
    r = p->Preg;
    if (r == 011) {
        fprintf(out, "\tMOVE\t12,11\n\tMOVE\t11,10\n");
    } else if (r != 010) {
        fprintf(out, "\tMOVE\t%o,10\n", r);
        fprintf(out, "\tMOVE\t%o,11\n", r+1);
    }
    for (i = 010; i <= 014; ++i)
        if (i != r && i != r+1)
            fprintf(out, "\tMOVE\t%o,%d(17)\n", i, i-014);
    outadjsp(-5);
}


/* SIMDFIX - Output expansion of P_DFIX double-to-integer conversion "instr"
**	P_DFIX reg,M
**		reg = register pair, integer will be left in 1st reg.
**		M = any memory ref to double-word float operand.
**
** Note that reg+1 is clobbered!
** Expands into:
**	DMOVE	R,M
**	HLRE	16,R		;This mattered when shifts were bit-at-a-time
**	ASH	16,-11		;Get just exponent (9 bits)
**	JUMPGE	16,.+3		;Positive?
**	  DMOVN	R,R		;No, negate, orig sign still in 1B0[A]
**				; Expand portable D-format negation without DMOVN.
**	  TRC	16,777777	;Watch for diff between twos and ones comp
**	TLZ	R,777000	;Bash exponent and sign ... now positive
**	ASHC	R,-233(16)	;Make an integer (may overflow)
**	CAIGE	16,		;Original negative?  Check its sign.
**	 MOVN	R,R		;Yup, negate result.
*/
static void
simdfix (PCODE *p)
{
    int r = p->Preg;

    /* Check for DFIX R,R and skip the DMOVE if that's what we have */
    if ((p->Ptype&PTF_ADRMODE) != PTA_REGIS || r != p->Pr2)
	{
	p->Pop = P_DMOVE;		/* Make DMOVE R,M to get double */
	outinstr (p);
	}
    fprintf (out, "\tHLRE\t16,0%o\n\tASH\t16,-011\n", r);
    if (tgcpu == TGCPU_PDP6) {
	fprintf (out, "\tJUMPGE\t16,.+4\n");
	fprintf (out, "\tMOVNS\t%o\n", r);
	fprintf (out, "\tMOVNS\t%o\n", r + 1);
    } else {
	/* Skip the complete negate expansion and exponent complement. */
	fprintf (out, "\tJUMPGE\t16,.+%o\n", tgmachuse.dmovx ? 3 : 9);
	outdmovn(r);
    }
    outstr ("\tTRC\t16,-01\n");

    fprintf (out, "\tTLZ\t%o,0777000\n", r);
    fprintf (out, "\tASHC\t%o,-0233(16)\n", r);
    outstr ("\tCAIGE\t16,\n");		/* Check sign bit of original # */
    fprintf (out, "\t MOVNS\t%o\n", r);	/* Negate result */
}

/* SIMDSNGL - Round a canonical D-format pair to SF in its first AC.
** The source pair may be in memory or registers. Work on its magnitude,
** use guard/sticky bits for ties-to-even, normalize any rounding carry,
** and restore the sign. The second AC and scratch AC16 are clobbered.
*/
static void
simdsngl (PCODE *p)
{
    int r = p->Preg;
    /* Check for DSNGL R,R and skip the DMOVE if that's what we have */
    if ((p->Ptype&PTF_ADRMODE) != PTA_REGIS || r != p->Pr2)
	{
	p->Pop = P_DMOVE;		/* Make DMOVE R,M to get double */
	outinstr (p);
	}
    /* Round the magnitude to nearest, ties to even. Low bit 34 is
    ** the guard; bits 33..0 are sticky. All CPUs use the same portable
    ** D-format; only the full-pair negation instruction differs. */
    if (tgmachuse.dmovx) {
        fprintf (out, "\tSKIPGE\t16,0%o\n", r);
        outc (' ');
    } else {
        fprintf (out, "\tSKIPL\t16,0%o\n", r);
        outstr ("\t JRST\t.+010\n");
    }
    outdmovn(r);
    fprintf (out, "\tTLNN\t%o,0200000\n", r + 1);
    outstr ("\t JRST\t.+013\n");
    fprintf (out, "\tTRNE\t%o,01\n", r);
    outstr ("\t JRST\t.+06\n");
    fprintf (out, "\tTLNE\t%o,0177777\n", r + 1);
    outstr ("\t JRST\t.+04\n");
    fprintf (out, "\tTRNE\t%o,0777777\n", r + 1);
    outstr ("\t JRST\t.+02\n\t JRST\t.+04\n");
    fprintf (out, "\tADDI\t%o,01\n", r);
    fprintf (out, "\tTLNN\t%o,0400\n", r);
    fprintf (out, "\t TLO\t%o,0400\n", r);
    outstr ("\tCAIGE\t16,\n");
    fprintf (out, "\t MOVNS\t%o\n", r);
}

/* SIMSUBBP - Output expansion of P_SUBBP byte-pointer subtraction "instr".
**	P_SUBBP reg,M		[plus Pbsize set to bytesize if known]
**		reg = register pair, 1st reg contains minuend BP
**		M = any memory ref to subtrahend BP
**		Pbsize = bytesize of pointers (> 0 if known)
**			This is currently only used if M operand is P_CONST.
**	Leaves resulting # in 2nd reg!
**
**	This makes use of 2 special symbols from CPU.C and
** some tables in CRT.C, and expands into:
**	Known size		Unknown size
**				LDB 16,[$$BPSZ,,R]	; get PS from R
**	SUB R,M			SUB R,M
**	MULI R,$$BMPn		MUL R,$BPMUL (16)
**	ASH R+1,$$BSHF		ASH R+1,$$BSHF
**				ADD R,$BPADT (16)
**	ADD R+1,$BPADn (A)	ADD R+1, (A)
*/
static void
outsubbpindex (int siz, int bytes_per_word, int first_e, const char *addr)
{
    int mul;

    /* Valid E fields are first_e, first_e-S, ... .  Let
    ** d = first_e-E = index*S.  Since every valid d is below 36,
    ** floor(d*ceil(64/S)/64) is exactly index: rounding can add less
    ** than 36/64, so it can never reach the next integer.  This replaces
    ** the linear CAIN/MOVEI search for every known byte size 1..36.
    */
    fprintf(out, "\tHLRZ\t15,%s\n", addr);
    outstr("\tLSH\t15,-014\n");
    outstr("\tANDI\t15,077\n");
    if (bytes_per_word <= 1) {
        outstr("\tSETZ\t15,\n");
        return;
    }
    outstr("\tMOVN\t15,15\n");
    fprintf(out, "\tADDI\t15,0%o\n", first_e);
    mul = (64 + siz - 1) / siz;
    fprintf(out, "\tIMULI\t15,0%o\n", mul);
    outstr("\tLSH\t15,-06\n");
}

static void
simsubbp (PCODE *p)
{
    int siz, typ, bytes_per_word, first_e;
    int oldop, oldreg;
    const char *idxsep;

    idxsep = (GAS_DIALECT) ? "" : " ";
    typ = (p->Ptype&PTF_ADRMODE);

    /* P_SUBBP carries the byte size in Pbsize when the generator knows the
    ** pointed-to element type.  Older code only trusted Pbsize for literal
    ** byte-pointer operands, which left register-vs-register pointer
    ** subtraction on the historical CRT table fallback.
    */
    siz = (int) p->Pbsize;

    /* Simple check to verify addressing mode is OK */
    switch (typ)
	{
	case PTA_PCONST:
	case PTA_REGIS:
	case PTA_MINDEXED:
	case PTA_RCONST:
	    /* The peephole optimizer can fold a byte-pointer operand to a
	    ** numeric constant, including zero.  Preserve that operand and
	    ** let the ordinary P_MOVE output path load it into AC16. */
	    break;
	default:
	    int_error ("simsubbp: bad adrmode: %ld", (INT) typ);
	}

    if (siz > 0 && siz <= TGSIZ_WORD)
	{
	/*
	** Keep standalone-hosted KCC output self-contained.  The historical
	** expansion used CRT constants/tables ($$BMPn, $$BSHF, $BPADn) that are
	** not available in the bare DAIMON test runtime.  For a known byte size,
	** compute:
	**     word_delta * bytes_per_word + left_byte_index - right_byte_index
	** directly from the byte-pointer word address and encoded P field.
	**
	** The encoded field extracted by HLRZ/LSH/ANDI is E = 35 - P.  For the
	** first byte in a word E is 36 - size, then it decreases by size for
	** each following byte.
	**
	** Uses AC15 and AC16 as CCOUT scratch registers, as other CCOUT
	** pseudo-op expansions already do with R_SCRREG/AC16.  P_SUBBP destroys
	** the first register of its input pair and leaves the result in R+1.
	*/
	bytes_per_word = 36 / siz;
	first_e = 36 - siz;

	oldop = p->Pop;
	oldreg = p->Preg;
	p->Pop = P_MOVE;
	p->Preg = 016;
	outinstr (p);			/* MOVE 16,M ; right byte pointer */
	p->Pop = oldop;
	p->Preg = oldreg;

        /* Four 9-bit bytes fit a word.  The top three bits of each
        ** pointer are 3, 2, 1, 0 in byte order.  Subtract the word
        ** addresses first, then add right position minus left position.
        ** The input pair and AC16 suffice, without a stack frame.
        */
        if (siz == 9 && oldreg + 1 < 016) {
            fprintf(out, "\tHRRZ\t%o,%o\n", oldreg + 1, oldreg);
            fprintf(out, "\tSUBI\t%o,0(16)\n", oldreg + 1);
            fprintf(out, "\tLSH\t%o,2\n", oldreg + 1);
            fprintf(out, "\tLSH\t%o,-041\n", oldreg);
            outstr("\tLSH\t16,-041\n");
            fprintf(out, "\tSUB\t%o,%o\n", oldreg + 1, oldreg);
            fprintf(out, "\tADD\t%o,16\n", oldreg + 1);
            return;
        }

	/* Current DAS does not alias low-core effective addresses to PDP-6
	** accumulators.  Keep both byte pointers and the call-preserved AC15
	** in real stack memory while this expansion decomposes them.  This
	** also makes every numeric constant below explicitly octal for DAS.
	*/
	outadjsp (3);
	fprintf (out, "\tMOVEM\t%o,-02(17)\n", p->Preg);
	outstr ("\tMOVEM\t16,-01(17)\n");
	outstr ("\tMOVEM\t15,00(17)\n");

	fprintf (out, "\tMOVE\t%o,-02(17)\n", p->Preg + 1);
	fprintf (out, "\tANDI\t%o,0777777\n", p->Preg + 1);
	fprintf (out, "\tMOVE\t%o,-01(17)\n", p->Preg);
	fprintf (out, "\tANDI\t%o,0777777\n", p->Preg);
	fprintf (out, "\tSUB\t%o,%o\n", p->Preg + 1, p->Preg);
	if (bytes_per_word != 1)
	    fprintf (out, "\tIMULI\t%o,0%o\n", p->Preg + 1, bytes_per_word);

	outsubbpindex(siz, bytes_per_word, first_e, "-02(17)");
	fprintf (out, "\tADD\t%o,15\n", p->Preg + 1);

	outsubbpindex(siz, bytes_per_word, first_e, "-01(17)");
	fprintf (out, "\tSUB\t%o,15\n", p->Preg + 1);
	outstr ("\tMOVE\t15,00(17)\n");
	outadjsp (-3);
	return;
	}

    if (siz)
	{
	int_error ("simsubbp: bad Pbsize: %ld", (INT) siz);
	siz = 0;
	}

    /* Unknown byte-size fallback.  This still needs the historical CRT
    ** tables and is retained for non-constant/foreign byte pointers.
    */
    fprintf (out, "\tLDB\t16,[%s,,%o]\n", crtsnam[CRT_BPSZ], p->Preg);
    crtref[CRT_BPSZ]++;
    p->Pop = P_SUB;			/* Make SUB R,M */
    outinstr (p);
    fprintf (out, "\tMUL\t%o,%s%s(16)\n", p->Preg, crtsnam[CRT_BPMUL], idxsep);
    crtref[CRT_BPMUL]++;
    fprintf (out, "\tASH\t%o,-%s\n", p->Preg+1, crtsnam[CRT_BSHF]);
    crtref[CRT_BSHF]++;
    fprintf (out, "\tADD\t%o,%s%s(16)\n", p->Preg, crtsnam[CRT_BPADT], idxsep);
    crtref[CRT_BPADT]++;
    fprintf (out, "\tADD\t%o,%s(%o)\n", p->Preg+1, idxsep, p->Preg);
}

/*
** NOTE:
** Byte pointer comparison used to be simulated too but now is done
** with explicit instructions by CCGEN2.
*/
/* NOTE:
** Some PDP-10 architecture machines have no ADJBP instruction.
** We used to expand a sequence for P_ADJBP similar to that for
** P_SUBBP, but now we always just output P_ADJBP
** as ADJBP R,X and it is up to the C-HDR preamble file to redefine
** ADJBP as a macro (in a form similar to the above) if the machine
** does not support ADJBP.  This allows machine-language library routines
** to use ADJBP in their code.
*/

/* SIMPTRCNV - Output expansion of P_PTRCNV pointer conversion "instruction".
**	P_PTRCNV reg,offset	[plus Pbsize set to desired bytesize]
**		reg = register containing pointer to convert
**		offset = bytesize of old pointer
**		Pbsize = desired bytesize of new pointer
**
**	Currently this only supports 9<->18 bit conversions, and the
** code generator shouldn't give us anything else.
** The interaction between the special instruction symbols defined in the
** library $$$CPU module and the code here has been carefully arranged.
** In particular the instructions must take up the same amount of space
** whether being loaded for zero-section or multi-section operation, and
** they must NOT change the value of a NULL (zero) pointer.
**
** The conversions to and from word pointers are done by the code
** generator (with TDZ/TLZ or SKIPE+IOR/TLO) because it may be possible
** for the peephole optimizer to do something with those instructions.
*/
static void
simptrcnv (PCODE *p)
{
    int *ip;
#ifdef	MULTI_SECTION /* FW 2A (51) */
    static INT cvH_9[] = {CRT_PH90, CRT_PH91, 0};
    static INT cv9_H[] = {CRT_P9H0, CRT_P9H1, CRT_P9H2, 0};
#endif


    /* A negative source size is an internal packed-member conversion.
    ** The pointer is being dereferenced, so NULL preservation is not needed;
    ** preserve its exact starting bit while replacing the S field.
    */
    if (p->Poffset < 0)
        {
        int oldsiz = -(int)p->Poffset;
        int newsiz = (int)p->Pbsize;
        int delta = oldsiz - newsiz;

        if (oldsiz <= 0 || oldsiz > TGSIZ_WORD
          || newsiz <= 0 || newsiz > TGSIZ_WORD)
            {
            int_error ("simptrcnv: bad packed bsize: %ld", (INT)p->Pbsize);
            return;
            }
        fprintf(out, "\tTLZ\t%o,0007700\n", p->Preg);
        if (delta > 0)
            fprintf(out, "\tADD\t%o,[0%02o0000000000]\n",
                    p->Preg, delta & 077);
        else if (delta < 0)
            fprintf(out, "\tSUB\t%o,[0%02o0000000000]\n",
                    p->Preg, (-delta) & 077);
        fprintf(out, "\tTLO\t%o,0%06o\n", p->Preg,
                (newsiz & 077) << 6);
        return;
        }

    /* Switch depending on original size plus desired size */
    switch ((int) (TGSIZ_WORD* p->Poffset + p->Pbsize))
	{
	case TGSIZ_WORD* 9 + 18:	/* 9-bit to 18-bit */
		fprintf (out, "\tTLZE\t%o,0117700\n", p->Preg);
		fprintf (out, "\t TLO\t%o,0002200\n", p->Preg);
		return;

	case TGSIZ_WORD* 18 + 9:	/* 18-bit to 9-bit */
		fprintf (out, "\tTLZE\t%o,0007700\n", p->Preg);
		fprintf (out, "\t TLO\t%o,0111100\n", p->Preg);
		return;

	default:
	    int_error ("simptrcnv: bad bsize: %ld", (INT) p->Pbsize);
	    return;
	}

    /* Wrap up with special instructions the value of which depends
    ** on whether the code is being loaded for a zero-section or
    ** multi-section program.  The specified register is added into
    ** the symbols in such a way that it fits into the AC field.
    */
    for (; *ip; ++ip)
	{
	fprintf (out,"\t%s+<%" INT_OFMT ">\n", crtsnam[*ip], (unsigned INT)p->Preg<<23);
	++crtref[*ip];
	}
}

/* SIMSMOVE - Output expansion of P_SMOVE structure copy "instruction".
**	P_SMOVE reg,addr+offset (idx)  [plus Pbsize set to # words]
**		reg = register containing destination word address
**		addr+offset (idx) = source address
**		Pbsize = # words to copy
*/
static void
simsmove (PCODE *p)
{
    INT size;
    const char *idxsep;

    idxsep = (GAS_DIALECT) ? "" : " ";

    if ((p->Ptype&PTF_ADRMODE) != PTA_MINDEXED)
	{
	int_error ("simsmove: bad adrmode:\t%o", p->Ptype);
	return;
	}
    switch ((int) (size = p->Pbsize))
	{
	case 1:
	case 2:
	    fprintf (out,"\tMOVEI\t16,-1%s(%o)\n", idxsep, p->Preg); /* dest <addr-1> */
	    while (--size >= 0)
		{
		outstr ("\tPUSH\t16,");
		outaddress (p);
		outnl ();
		++ (p->Poffset);
		}
	    return;

	default:

	    /* GNU empty arrays and empty initializers have zero storage.
	    ** Their aggregate copy is an exact no-op, not an invalid BLT. */
	    if (size == 0)
		return;

	    if (size <= 0)
		{
		int_error ("simsmove: bad size %ld", (INT) size);
		return;
		}

	    fprintf (out,"\tMOVEI\t16,%s(%o)\n\tHRLI\t16,", idxsep, p->Preg);
	    outaddress (p);		/* for HRLI\t16,<source-addr> */
	    fprintf (out,"\n\tBLT\t16,%" INT_OFMT "%s(%o)\n", (unsigned INT)(size-1), idxsep, p->Preg);
	    return;
	}
    }

/* SIMSIDIV - Output portable signed division expansion for P_IDIV.
**
** PDP-6 and KA10/KI10 do not agree on the IDIV edge where the dividend is
** the signed 36-bit minimum value.  PDP-6 reports No Divide for that input,
** while later processors accept more cases.  For common/base code, and for
** exact PDP-6 C code, guard only that edge and otherwise retain the normal
** hardware IDIV fast path.
**
** On the edge path, divide abs(INT_MIN) as an unsigned value using the
** existing P_UIDIV expansion, then restore the C/PDP-10 signed quotient and
** remainder signs.  INT_MIN / -1 is C overflow/undefined, but this path still
** returns INT_MIN with zero remainder rather than depending on machine-specific
** No Divide behavior.
*/
static void
outsidiv_helper (int rq)
{
    PCODE q;
    int rr = rq + 1;
    int sav = (rq == 015 || rr == 015) ? 014 : 015;

    fprintf(out, "%%SIDH%o:\tPUSH\t17,0%o\n", rq, sav);
    fprintf(out, "\tPUSH\t17,0%o\n", R_SCRREG);
    fprintf(out, "\tMOVM\t%o,0%o\n", sav, R_SCRREG);
    fprintf(out, "\tMOVE\t%o,[0400000000000]\n", rq);
    fprintf(out, "\tMOVE\t%o,0%o\n", R_SCRREG, sav);

    memset(&q, 0, sizeof(q));
    q.Pop = P_UIDIV;
    q.Preg = rq;
    q.Ptype = PTA_REGIS;
    q.Pr2 = R_SCRREG;
    simuidiv(&q);

    outstr("\tSKIPL\t0(17)\n");
    fprintf(out, "\t MOVN\t%o,%o\n", rq, rq);
    fprintf(out, "\tSKIPE\t%o\n", rr);
    fprintf(out, "\t MOVN\t%o,%o\n", rr, rr);
    outadjsp(-1);
    fprintf(out, "\tPOP\t17,0%o\n", sav);
    outstr("\tPOPJ\t17,\n");
}

static void
outsidiv_helpers (void)
{
    int rq;

    for (rq = 1; rq < R_SCRREG - 1; ++rq)
        if (simsidiv_helper_mask & ((INT)1 << rq))
            outsidiv_helper(rq);
}

static void
simsidiv (PCODE *p)
{
    PCODE q;
    int rq = p->Preg;
    int rr = rq + 1;
    static int sidiv_label = 0;
    int lab = sidiv_label++;
    INT divisor;

    if ((p->Ptype & PTF_ADRMODE) == PTA_RCONST)
        {
        divisor = p->Pvalue;
        if (divisor > 1 && divisor <= 01000000L
          && (divisor & (divisor - 1)) == 0)
            {
            fprintf(out, "\tMOVE\t%o,%o\n", rr, rq);
            fprintf(out, "\tSKIPGE\t%o\n", rq);
            fprintf(out, "\t ADDI\t%o,%" INT_OFMT "\n",
                    rq, (unsigned INT)(divisor - 1));
            fprintf(out, "\tASH\t%o,-%" INT_OFMT "\n",
                    rq, (unsigned INT)binexp(divisor));
            fprintf(out, "\tMOVE\t%o,0%o\n", R_SCRREG, rq);
            fprintf(out, "\tLSH\t%o,%" INT_OFMT "\n",
                    R_SCRREG, (unsigned INT)binexp(divisor));
            fprintf(out, "\tSUB\t%o,0%o\n", rr, R_SCRREG);
            return;
            }
        }

    q = *p;
    q.Pop = P_MOVE;
    q.Preg = R_SCRREG;
    outinstr(&q);

    fprintf(out, "\tCAMN\t%o,[0400000000000]\n", rq);
    fprintf(out, "\t JRST\t%%SIDE%o\n", lab);
    if ((p->Ptype & PTF_ADRMODE) == PTA_RCONST) {
        fprintf(out, "\tIDIVI\t%o,", rq);
        outnum(p->Pvalue);
        outnl();
    } else
        fprintf(out, "\tIDIV\t%o,0%o\n", rq, R_SCRREG);
    fprintf(out, "\tJRST\t%%SIDD%o\n", lab);
    fprintf(out, "%%SIDE%o:\tPUSHJ\t17,%%SIDH%o\n", lab, rq);
    fprintf(out, "%%SIDD%o:\n", lab);
    if (rq > 0 && rq < R_SCRREG - 1)
        simsidiv_helper_mask |= ((INT)1 << rq);
    else
        int_error("simsidiv: unsupported quotient register");
}

/* SIMUIDIV - Output expansion of P_UIDIV unsigned division "instruction".
**	P_UIDIV reg,<addr>
**		reg = register containing dividend (two-word register)
**		addr = divisor
** This sequence was derived from one suggested by Peter Samson
** at Systems Concepts.
*/
static void
simuidiv (PCODE *p)
{
    register int rq = p->Preg;		/* RQ - Quotient register */
    register int rr = rq+1;		/* RR - Remainder register, RQ+1 */
    register INT divisor;
    static int uidiv_label = 0;
    int lab = uidiv_label++;

    /* First, try to use optimized sequences if the divisor is a constant. */
    if ((p->Ptype&PTF_ADRMODE) == PTA_RCONST)
	{
	divisor = p->Pvalue;
	if (divisor == 1 || divisor == 0)	/* Div by 1 (or 0??) */
	    {
	    fprintf (out,"\tSETZ\t%o,\n", rr);	/* just clears rem */
	    return;
	    }
	if ((divisor & (divisor-1)) == 0)	/* If divisor is power of 2 */
	    {
	    fprintf (out,"\tLSHC\t%o,-%" INT_OFMT "\n", rq, (unsigned INT)binexp(divisor));
	    fprintf (out,"\tLSH\t%o,-%" INT_OFMT "\n", rr, (unsigned INT)(TGSIZ_WORD - binexp(divisor)));
	    return;
	    }
	if (divisor > 0)		/* High bit not set? */
	    {
	    fprintf (out, "\tSKIPL\t%o,%o\n", rr, rq);
	    fprintf (out, "\t TDZA\t%o,%o\n", rq, rq);
	    fprintf (out, "\t  MOVEI\t%o,1\n", rq);
	    if (! (p->Pvalue & ~0777777L))	/* Constant fits in RH? */
		fprintf (out, "\tDIVI\t%o,%" INT_OFMT "\n", rq, (unsigned INT)divisor);
	    else
		fprintf (out, "\tDIV\t%o,[%" INT_OFMT "]\n", rq, (unsigned INT)divisor);
	    return;
	    }
	/* Constant divisor has high bit set, ugh!
	** This case is pretty unlikely so don't bother optimizing it.
	** Just drop through to general-purpose division algorithm.
	*/
	p->Ptype |= PTF_IMM;		/* Ensure outinstr checks bigness */
	}

    /* Sigh, cannot avoid doing full-fledged hairy unsigned division.
    ** Output entire algorithm -- see following comments for more explanation.
    ** Note that divisor is fetched into reg 16 immediately to avoid any
    ** addressing conflicts with regs RQ or RQ+1.  We temporarily set
    ** Preg to this scratch reg so that we can take advantage of outinstr ()
    ** and have it use the right register.
    **
    ** Older versions of this routine used hand-counted .+N jumps.  That is
    ** fragile when this sequence is changed: the DAIMON KCC runtime harness
    ** caught the positive-dividend path jumping out of udivsi_var into the
    ** next generated function after the high-numerator workaround grew the
    ** instruction stream.  Use generated local labels instead.
    */
    if ((p->Ptype & PTF_ADRMODE) == PTA_REGIS && p->Pr2 == R_SCRREG)
	{
	/* The divisor is already in AC16.  SKIPGE 16,16 followed by JRST
	** only tests its sign, so use the native one-instruction branch.
	*/
	fprintf (out,"\tJUMPL\t%o,%%UIDN%o\n", R_SCRREG, lab);
	}
    else
	{
	p->Pop = P_SKIP+POF_ISSKIP+POS_SKPGE; /* Fetch and test divisor */
	p->Preg = R_SCRREG;
	outinstr (p);
	fprintf (out,"\t JRST\t%%UIDN%o\n", lab); /* Divisor negative */
	}
    fprintf (out,"\tJUMPGE\t%o,%%UIDP%o\n", rq, lab); /* Both positive */

    /* Divisor is positive, but dividend isn't.
    ** Must check for special case of 1, which leaves high-order (sign) bit
    ** still set! (All other values zero it).  Might as well include 0 here.
    */
    fprintf (out,"\tCAIG\t%o,1\n", R_SCRREG);	/* CAIG 16,1 Check divisor */
    fprintf (out,"\t JRST\t%%UIDZ%o\n", lab);	/* Divisor 0 or 1 */

    /* Dividend is neg (has high bit set), divisor doesn't.
    **
    ** Original KCC used:
    **
    **	MOVE	RR,RQ
    **	MOVEI	RQ,1
    **	DIV	RQ,16
    **
    ** to synthesize a double-word unsigned dividend.  That depends on
    ** a fragile DIV corner for high-bit one-word dividends; the PDP-6/KA10
    ** SIMH path used by the DAIMON harness can wedge there.  Avoid that
    ** hardware DIV case by halving first and using a positive signed IDIV.
    ** IDIV uses the single-word dividend in RQ and leaves the remainder in
    ** RR, so it is safe after the shift has cleared the sign bit:
    **
    **	q0 = (u >> 1) / d
    **	r0 = (u >> 1) % d
    **	q  = 2*q0
    **	r  = 2*r0 + (u & 1)
    **	if (r >= d) { r -= d; ++q; }
    **
    ** RQ still receives the quotient and RR the remainder.
    */
    fprintf (out,"\tMOVE\t%o,%o\n", rr, rq);	/* RR = original dividend */
    fprintf (out,"\tANDI\t%o,1\n", rr);	/* RR = original low bit */
    fprintf (out,"\tPUSH\t17,0%o\n", rr);	/* save odd bit */
    fprintf (out,"\tLSH\t%o,-1\n", rq);	/* make dividend positive */
    fprintf (out,"\tIDIV\t%o,0%o\n", rq, R_SCRREG); /* q0/rem0 */
    fprintf (out,"\tLSH\t%o,1\n", rq);	/* q = 2*q0 */
    fprintf (out,"\tLSH\t%o,1\n", rr);	/* r = 2*r0 */
    fprintf (out,"\tADD\t%o,0(17)\n", rr);	/* add saved odd bit */
    outadjsp (-1);
    /* The reconstructed remainder is unsigned and can have its
    ** high bit set even though d is positive.  In that case r>=d. */
    fprintf (out,"\tJUMPL\t%o,%%UIDS%o\n", rr, lab);
    fprintf (out,"\tCAMGE\t%o,0%o\n", rr, R_SCRREG);
    fprintf (out,"\t JRST\t%%UIDD%o\n", lab);
    fprintf (out,"%%UIDS%o:\n", lab);
    fprintf (out,"\tSUB\t%o,0%o\n", rr, R_SCRREG);
    fprintf (out,"\tAOJA\t%o,%%UIDD%o\n", rq, lab);	/* ++quotient, done */

/* Label N: Divisor is negative (high bit is set) */
    /* Because divisor's high bit is set, there's no way the dividend
    ** can be more than twice the magnitude of the divisor.  So the
    ** quotient must be either 0 or 1, with the remainder being respectively
    ** either the dividend or the dividend less 1 times the divisor.
    */
    fprintf (out,"%%UIDN%o:\tMOVE\t%o,%o\n", lab, rr, rq);
    fprintf (out,"\tMOVEI\t%o,0\n", rq);
    fprintf (out,"\tJUMPGE\t%o,%%UIDD%o\n", rr, lab);
    fprintf (out,"\tCAMGE\t%o,0%o\n", rr, R_SCRREG);
    fprintf (out,"\t JRST\t%%UIDD%o\n", lab);
    fprintf (out,"\tSUB\t%o,0%o\n", rr, R_SCRREG);
    fprintf (out,"\tAOJA\t%o,%%UIDD%o\n", rq, lab);

/* Label Z: Divisor is 0 or 1, dividend is neg */
    fprintf (out,"%%UIDZ%o:\tTDZA\t%o,%o\n", lab, rr, rr);
						/* Clear rem and skip next instr */
/* Label P: Divisor and dividend both positive */
    fprintf (out,"%%UIDP%o:\tIDIV\t%o,0%o\n", lab, rq, R_SCRREG);
/* Label D: Done! */
    fprintf (out,"%%UIDD%o:\n", lab);
}


/* OUTOP - Emit opcode and condition-test fields
**
*/
static void
outop (int opr)
{
    char *mnemonic;

    if (opr == 0)
	int_error ("outop: null op");

    mnemonic = popostr[opr & POF_OPCODE];
    if (GAS_DIALECT)
	{
	while (*mnemonic)
	    {
	    char ch = *mnemonic++;
	    outc (ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
	    }
	}
    else
	outstr (mnemonic);	/* Output assembler opcode mnemonic */

    switch (opr & POF_OPSKIP)
	{
	case POS_SKPA:
	    outc (GAS_DIALECT ? 'a' : 'A');
	    break;
	case POS_SKPE:
	    outc (GAS_DIALECT ? 'e' : 'E');
	    break;
	case POS_SKPN:
	    outc (GAS_DIALECT ? 'n' : 'N');
	    break;
	case POS_SKPL:
	    outc (GAS_DIALECT ? 'l' : 'L');
	    break;
	case POS_SKPG:
	    outc (GAS_DIALECT ? 'g' : 'G');
	    break;
	case POS_SKPLE:
	    outstr (GAS_DIALECT ? "le" : "LE");
	    break;
	case POS_SKPGE:
	    outstr (GAS_DIALECT ? "ge" : "GE");
	    break;
	default:
	    ;	/* do nothing */
	}

    if (opr & POF_BOTH)
	switch (opr)
	    {
	    case P_MOVN+POF_BOTH:
	    case P_MOVM+POF_BOTH:
		outc (GAS_DIALECT ? 's' : 'S');
		break;
	    default:
		outc (GAS_DIALECT ? 'b' : 'B');
		break;
	    }
}

/* OUTREG - Output register field
*/
static void
outreg (int n)
{
    outtab ();

    if (n > 0)
	{
	if (KCC_MLIST && Register_Preserve (n))
	    outid (Reg_Id[n - (r_maxnopreserve + 1)]->Sname); /* FW 2A (47) */
	else if (KCC_MLIST && n == R_SP)
	    outid ("SP");
	else
	    outrawnum ((unsigned INT)n);
	outc (',');
	}
}

/* OUTADDRESS - Output address (E) field
*/
static void
outaddress (PCODE *p)
{
    if (p->Ptype & PTF_IND)
	outc ('@');	/* if indirect, say so with atsign */

    if (p->Pptr != NULL)		/* now right half: */
	{
	outmiref (p->Pptr);		/* symbol */
	if (p->Poffset)		/* with offset */
	    /* Do trick here of multiplying by 1.  This is only needed for
	    ** FAIL to force it into making Polish, to avoid wrong-seg
	    ** relocation bug (see FAIL manual doc for the TWOSEG pseudo).
	    ** MACRO and MIDAS aren't bothered by it.
	    */
	    {
	    if (p->Poffset > 0)
		outc ('+');
	    outnum (p->Poffset);
	    }
	}
    else
	outnum (p->Poffset);		/* no sym, just give offset */

    if (p->Pindex)			/* now output index register */
	{
	if (p->Poffset > 01000000L)	/* ensure valid 18 bit address */
	    int_error ("outaddress: bad stk offset 0%o", p->Poffset);
	if (!GAS_DIALECT)
	    outc (' ');
	outc ('(');

	if (KCC_MLIST && Register_Preserve (p->Pindex))
	    outid (Reg_Id[p->Pindex -
		   (r_maxnopreserve + 1)]->Sname); /* FW 2A (47) */
	else if (KCC_MLIST && p->Pindex == R_SP)
	    outid ("SP");
	else
	    outrawnum ((unsigned INT)p->Pindex);
	outc (')');
	}
}


/* GASBPLHVAL - Return a numeric PDP-10 byte-pointer left half.
**	KCC's traditional MACRO/FAIL output names constants such as $$BP90.
**	The GNU-as-style bare assembler used by the DAIMON/KCC harness does not
**	provide those KCC runtime CPU symbols, so emit the actual local byte
**	pointer P+S value when possible.
*/
static int
gasbplhval (int i)
{
    int size = 0;
    int slot = 0;
    int pos;

    if (i == CRT_BPPS)
	return 0777700;

    if (i >= CRT_BPH0 && i <= CRT_BPH1) {
	size = 18;
	slot = i - CRT_BPH0;
    } else if (i >= CRT_BP90 && i <= CRT_BP93) {
	size = 9;
	slot = i - CRT_BP90;
    } else if (i >= CRT_BP80 && i <= CRT_BP83) {
	size = 8;
	slot = i - CRT_BP80;
    } else if (i >= CRT_BP70 && i <= CRT_BP74) {
	size = 7;
	slot = i - CRT_BP70;
    } else if (i >= CRT_BP60 && i <= CRT_BP65) {
	size = 6;
	slot = i - CRT_BP60;
    } else {
	return -1;
    }

    pos = slot * size + size - 1;
    return ((35 - pos) << 12) | (size << 6);
}

/* OUTPTI - output immediate pointer operand.
**	This is used for TLZ and TLO.
**	We already know that the instruction's operand is a PTA_PCONST
** with no symbol, so the RH is zero and only the LH is needed.
** Note $$SECT should not be used as we are masking BP position bits rather
** than address bits.  Error if byte offset is so large that a word offset
** becomes necessary.
** Bytesize of pointer (0 for illegal word ptr) and # bytes offset from 
** start of word.
*/
static void
outpti (int bsize, INT offset)
{
    int i;
    INT woff = 0;

    /* DAS/GAS can express arbitrary PDP-10 byte sizes directly.  Avoid
    ** routing those through KCC's historical $$BPxx table, which only
    ** contains the traditional 6/7/8/9/18-bit byte sizes.
    */
    if (GAS_DIALECT && bsize > 0 && bsize < TGSIZ_WORD) {
	int bpw = TGSIZ_WORD / bsize;
	int boff = adjboffset(offset, &woff, bpw);
	int pos;

	if (woff) {
	    int_error("outpti: byte offset crosses word");
	    outnum(0777700);
	    return;
	}
	pos = boff * bsize + bsize - 1;
	outnum(((35 - pos) << 12) | (bsize << 6));
	return;
    }

    if ((i = obplh (offset, &woff, bsize)) == 0
      || woff)
	{
	int_error ("outpti: bad args");
	i = CRT_BPPS;
	}
    if (GAS_DIALECT) {
	int n = gasbplhval (i);
	if (n >= 0) {
	    outnum (n);
	    return;
	}
    }

    outstr (crtsnam[i]);		/* Output byte pointer bits */
    ++crtref[i];
}

/* OUTPTR - output pointer value, for word or byte pointer.
**	sym - address identifier (if non-NULL)
**	offset - offset in bytes from given address
**	bsize - size of bytes in bits.
**		0 = word pointer, no P+S in left half.
** If the address identifier is NULL, no $$SECT is output for the LH.
** This could be used to create absolute pointers.
** Identifier to point at and Bytesize of pointer (0 = word) and  # units 
** offset from identifier
*/

void
outptr (SYMBOL *sym, int bsize, INT offset)
    {
    register int i = 0;
    INT woff = 0;


    if (GAS_DIALECT && bsize)
	{
	int boff = adjboffset(offset, &woff, TGSIZ_WORD / bsize);
	fprintf (out, "POINT %d,", bsize);
	if (sym)
	    outmiref (sym);
	else
	    outstr ("0");
	if (woff)
	    {
	    if (woff > 0)
		outc ('+');
	    outnum (woff);
	    }
	fprintf (out, ",%d", boff * bsize + bsize - 1);
	return;
	}

    if (GAS_DIALECT && !bsize)
	{
	if (sym)
	    outmiref (sym);
	else
	    outstr ("0");
	if (offset)
	    {
	    if (offset > 0)
		outc ('+');
	    outnum (offset);
	    }
	return;
	}

    if (bsize && (i = obplh (offset, &offset, bsize)) != 0)
	{
	outstr (crtsnam[i]);		/* Output byte pointer bits */
	++crtref[i];
	}

    /* Now do rest of pointer (the word address) */

#ifdef	MULTI_SECTION /* FW 2A (51) */
    if (sym)
	{
	if (i)
	    outstr ("+");		/* Combine with P+S if any */
	outstr (crtsnam[CRT_SECT]);	/* Make global word address */
	++crtref[CRT_SECT];
	}
#endif
 
    outstr (",,");

    if (sym)
	outmiref (sym);		/* Either internal static, or normal extern */
    else
	outstr ("0");

    if (offset)		/* If non-zero word offset, */
	{
	outstr ("*1");		/* See outaddress () for crock explanation */

	if (offset > 0)
	    outc ('+');	/* Add or subtract it */

	outnum (offset);		/* note outnum prefixes '-' if negative */
	}
    }

/* OBPLH - Find BP left-half value
**	If bsize = -1, use P+S mask.  This is meaningless for most all
** ops except P_TDZ or P_TLZ, however.
*/
static int
obplh (INT boff, INT *awoff, int bsize)
/* Byte offset, Addr of place to return word-offset to, Byte size (0 if word)*/
{
    switch (bsize)
	{
	default:
	    int_error ("obplh: bad bsize: %d", bsize);
	/* FALLTHROUGH */
	case -1:		/* Return P+S mask */
	    return CRT_BPPS;
	case 0:			/* Word pointer */
	    return 0;
	case 6:
	    return CRT_BP60 + adjboffset (boff, awoff, 6);
	case 7:
	    return CRT_BP70 + adjboffset (boff, awoff, 5);
	case 8:
	    return CRT_BP80 + adjboffset (boff, awoff, 4);
	case 9:
	    return CRT_BP90 + adjboffset (boff, awoff, 4);
	case 18:
	    return CRT_BPH0 + adjboffset (boff, awoff, 2);
	}
}


/* ADJBOFFSET - Adjust byte offset.  Auxiliary for obplh () and foldadjbp ().
*/
/* Floating-point auxiliary functions */

/* OUTFLT - Output floating-point constant value.
**	Handles float, double, long double.
**	If no flags given, assumes outputting all of value as a static data
**	constant (used by CCGEN), else a code literal constant.
**	Returns the number of words emitted.
*/
#define OF_CONST 0100	/* Code literal constant */
#define OF_WD1 01	/* Emit word 1 only */
#define OF_WD2 02	/* Emit word 2 only */

int
outflt (int typ, INT *ptr, int flags)
/* Tspec of value, Generic pointer to object, and flags */
{
    if (!flags)
	flags = OF_WD1|OF_WD2;
    if (flags & OF_CONST)
	outc ('[');		/* Set up as literal constant ] */
    else
	{
	outtab ();
	if (GAS_DIALECT)
	    outstr (".word ");
	}
    if (typ == TS_FLOAT)
	{
	outpnum (*ptr & (unsigned INT)0777777777777);
	typ = 1;
	}
#ifdef __COMPILER_KCC__
    else if (tgmachuse.mapdbl)	/* If target mach fmt is different */
	{
	outmpdbl (ptr, 3, (flags & OF_CONST) != 0);
	typ = 2;
	}
#endif
    else {
        outpnum(ptr[0] & (unsigned INT)0777777777777);
        if (GAS_DIALECT && (flags & OF_CONST))
            outc(',');
        else {
            outnl();
            outtab();
            if (GAS_DIALECT) outstr(".word ");
            if (flags & OF_CONST) outtab();
        }
        outpnum(ptr[1] & (unsigned INT)0777777777777);
        typ = 2;
    }
    if (flags & OF_CONST)
	outc (']');

    if (! (flags & OF_CONST))
	outnl ();
    return typ;		/* Return # wds emitted */
}

/* OUTMPDBL - Output mapped double-format constant
**	This is also used by CCGEN for data.
*/
#ifdef __COMPILER_KCC__
static void
outmpdbl (INT *ip, int which, int literal)
/* 1 = first word, 2 = second word, 3 = both.
 * GAS code literals require a comma between words; static double data
 * still requires two separately emitted assembler data words.
 */
{
    INT second;		/* 2nd word is the different one */
    INT exp;		/* Gotta derive new exponent */

    if ((second = ip[1]) != 0)	/* Only if low order word is non-zero */
	switch (tgmachuse.mapdbl)
	    {
	    case 1:	/* Internal format is hardware, output in software format */
		exp = (*ip < 0 ? -*ip : *ip) & ~ ((1<<27)-1);	/* Mask off pos exp */
		second = (( (unsigned INT)second) >> 8) | (exp - (27<<27));
		break;
	    case -1:	/* Internal format is software, output in hardware format */
		second = (second << 8) & ~ (1<<35);	/* Just flush 2nd exp! */
		break;
	    default:
		int_error ("outmpdbl: bad map");
	    }
    if (which&01)
	outpnum (*ip);		/* 1st wd always output as is */
    if (which==03)
	outstr (GAS_DIALECT && literal ? "," : "\n\t\t");
    if (which&02)
	outpnum (second);	/* 2nd word has been mapped */
}
#endif

/* BINEXP - count zero bits to right of rightmost 1 in word.
**	Used for converting a power-of-2 value into a shift count.
**	Also called by CCEVAL for constant folding.
*/
/* FLTPOW2 (d) - See if arg is positive and a power of 2
 *	Returns zero if not, else non-zero integer exponent.
 * Very machine-dependent, only works for standard single-precision
 * PDP-10 floating point format, and assumes a normalized number.
 *	If the number is a power of 2, only bit 9 will be set in
 * the mantissa (the rest will be 0) and the exponent field (bits 1-8)
 * can tell us what we want to know - it is in excess 128 code, so
 * that an exponent X for the fractional mantissa is represented by X+128.  
 * Subtracting 129 then gives us the power of 2 for the integer.
 *	Minor screw: 1.0 (2 to the 0th) returns 0 which is the same as
 * an error return.  However, the two cases of using 0.0 or 1.0 as operand
 * should have been caught earlier in optimization.
 */
static int
fltpow2 (PCODE *p)
{
#ifdef __COMPILER_KCC__
    double d = p->Pfloat;
    unsigned INT u = (unsigned INT) (* (INT *) (&d));

    if ((d > 0.0 && u & 03777777777L) == 0)
	return (int) (u >> 27) - 129;
#else  /* Not KCC */
    unsigned INT w = (unsigned INT)p->Pfloatword;

    /* The hosted peephole buffer stores the FINAL 36-bit target word.
    ** The 27-bit normalized fraction of a positive power of two has
    ** exactly bit 26 set, with all remaining fraction bits zero.
    */
    if (w && !(w & 0400000000000ULL) &&
	(w & 0777777777ULL) == 0400000000ULL)
	return (int)((w >> 27) & 0377) - 129;
#endif
    return 0;
}

/* BIGFLOAT - See whether 1st word of a floating-point number is too big
**	to fit into a halfword (i.e. RH has some non-zero bits).  
**	Note this only checks floats, not doubles!
*/
static int
bigfloat (PCODE *p)
{
#ifdef __COMPILER_KCC__
    return (( (* (unsigned INT *) (&p->Pfloat))
		 & 0777777L) != 0);	/* If 1st wd RH has bits, big. */
#else
    return (((unsigned INT)p->Pfloatword & 0777777L) != 0);
#endif
}

/* OUTSCON - Output string constant.
**	Used to always produce an ASCIZ string, but now uses
** whatever bytesize is specified.
** The major hack to be noted here is that 6-bit characters are
** converted to PDP-10 SIXBIT!
*/
void
outscon (char *s, int l, int bsiz)
/* Char string,  Length (may include nulls!), and Byte size to use. */
{
    int i, sepchar = ',';
    char *opstr = GAS_DIALECT ? ".byte\t%d," : "BYTE\t (%d) ";

    --s;			/* Set up for preincrement */
    while (l > 0)			/* For each word */
	{
	fprintf (out, opstr, bsiz);	/* Start bytes of given size */
	for (i = (TGSIZ_WORD/bsiz);;)
	    {
	    if (bsiz == 6)
		outnum (*++s ? (toupper (*s)-040) : 0);
	    else
		outnum (*++s);		/* output char value */
	    if (--l <= 0)
		break;
	    if (--i <= 0)
		break;
	    outc (sepchar);
	    }
	outstr ("\n\t");

	if (KCC_MLIST)
	    oline++;
	}

    outnl ();
}

/*
 * outlab
 *
 * Output label.  Note that the identifier has already been mangled,
 * if we are not using long identifiers.
 */

void
outlab (SYMBOL *s)
    {
    outid (s->Sname);		/* Output the actual label name */

    if (GAS_DIALECT)
	outstr (":\n");
    else if (s->Sname[0] == '$')	/* Local label? */
	outstr ("==.\n");	/* Yes, define it as half-killed.  See note. */
    else
	outstr (":\n");		/* No, normal label. */

    if (KCC_MLIST)
	oline++;
    }

/*
 * outid
 *
 * Output ASCII identifier to assembler file.  Identifiers are
 * truncated here, and undergo some character-substitution
 * mangling: '_' becomes '%' .  "longidents" circumvents
 * truncation.
 */

void
outid (char *s)
    {
    int		n,
		ch;

    if (GAS_DIALECT && s[0] == '$' && s[1] >= '0' && s[1] <= '9')
	{
	putc ('%', out);
	putc ('L', out);
	++s;
	}

    if (!longidents)			/* FW 2A(51) */
	n = 6;				/* Max # chars to output */

    if ((ch = *s) == SPC_IDQUOT)	/* Handle quoted identifier syms */
	ch = *++s;

    while (ch)
	{
	if (ch == '_' && !GAS_DIALECT)
	    ch = UNDERSCORE_MAPCHR;

	putc (ch, out);

	if (!longidents && (--n <= 0))	/* FW 2A(51) */
	    break;

	ch = *++s;
	}
    }

/*
 * OUTPROLOG - Output Profiler call from Function Prolog
 *	       added 09/15/89 by MVS
 */

#if !HOST_DAIMOS
void
outprolog (SYMBOL *s)
    {
    fputs ("\tPROF.\t0,", out);
    outmiref (s);
    putc ('\n', out);	/* 10/91 BEN, fix -p */
    }

/*
 * OUTEPILOG - Output Profiler call from Function Epilog
 *	       added 09/15/89 by MVS
 */

void
outepilog (SYMBOL *s)
    {
    fputs ("\tPROF.\t1,", out);
    outmiref (s);
    putc ('\n', out);

    if (KCC_MLIST)
	oline++;
    }
#endif /* !HOST_DAIMOS */

/*
 * outmidef
 *
 * Output Mapped Identifier Definition
 */

void
outmidef (SYMBOL *s)
    {
    putc ('\n', out);

    if (KCC_MLIST)
	oline++;

    outmiref (s);

    if (!GAS_DIALECT && s->Sclass == SC_EXTDEF)
	putc (':', out);

    putc (':', out);
    if (GAS_DIALECT)
	putc ('\n', out);
    }

/*
 * outmiref
 *
 * Output Mapped Identifier Reference
 */

void
outmiref (SYMBOL *s)
    {
#if KCC_INLINE_SPOOL
    kcc_inline_ref(s);
#endif
    /* A GNU builtin has its own parser symbol, independent of a local
    ** function with the same ordinary library name.  Only an external
    ** builtin reference is lowered to the target's actual libc entry.
    ** A user-defined __builtin_* function is never silently renamed.
    */
    if ((s->Sclass == SC_EXTREF || s->Sclass == SC_XEXTREF)
	&& s->Sname[0] == '_' && s->Sname[1] == '_'
	&& s->Sname[2] == 'b')
        {
        if (!strcmp(s->Sname, "__builtin_memcpy"))
            { outid("memcpy"); return; }
        if (!strcmp(s->Sname, "__builtin_memset"))
            { outid("memset"); return; }
        if (!strcmp(s->Sname, "__builtin_strcmp"))
            { outid("strcmp"); return; }
        if (!strcmp(s->Sname, "__builtin_printf") ||
            !strcmp(s->Sname, "__builtin_fprintf") ||
            !strcmp(s->Sname, "__builtin_puts") ||
            !strcmp(s->Sname, "__builtin_putchar") ||
            !strcmp(s->Sname, "__builtin_fputs") ||
            !strcmp(s->Sname, "__builtin_fputc") ||
            !strcmp(s->Sname, "__builtin_fwrite"))
            { outid(s->Sname + 10); return; }
        }

    /* Late static resolution of a provisional library declaration:
    ** GAS local symbols need no prefix. Earlier references already
    ** used this spelling. Export selection still uses Sclass. */
    if ((s->Sflags & SF_EXIT_BIND) && GAS_DIALECT && longidents) {
        outid(s->Sname);
        return;
    }

    switch (s->Sclass)
	{
	case SC_INTREF:
	case SC_INTDEF:
	case SC_INLINK:
            if (GAS_DIALECT && longidents &&
                UCN_MAPPED_INTERNAL(s->Sname)) {
                /* '$$I' cannot be formed by prefixing a C identifier.
                ** Unlike a truncated spelling, this ID is collision-free
                ** within the module, including separate output phases. */
                if (!s->Smaplab) efatal("Missing long internal symbol ID");
                outstr("$$I");
                outnum(s->Smaplab);
                break;
            }
	    /* Internal linkage must not occupy a public assembler symbol.
	    ** In long-identifier mode, the historical SIXBIT map is not
	    ** otherwise emitted: prefix the complete name with '$', which
	    ** cannot begin an ordinary C identifier.  This keeps a static
	    ** strcmp separate from the compiler's libc strcmp reference.
	    ** Preserve the existing compact SIXBIT mapping in legacy mode.
	    */
#if HOST_DAIMOS
	    outc('$');
	    outid(s->Sname);
#else
	    if (longidents)
		{
		outc('$');
		outid(s->Sname);
		}
	    else if (s->Smaplab)
		outsix(s->Smaplab);
	    else
		int_error("outmiref: no internal map for \"%s\"", s->Sname);
#endif
	    break;

	case SC_ISTATIC:
	    outid (s->Ssym->Sname);
	    break;

	case SC_LABEL:
	case SC_ULABEL:
	case SC_ILABEL:
	    outid (s->Sname);
	    break;

	default:
#if HOST_DAIMOS
	    outid (s->Sname);
#else
	    if (longidents)		/* FW 2A(51) */
		outid (s->Sname);	/* FW 2A(51) */
	    else if (s->Smaplab)
		outsix (s->Smaplab);	/* Output SIXBIT */
	    else
		int_error ("outmiref: no map for \"%s\"", s->Sname);
#endif
	}
}

/* Low-level assembler file output functions */

/* OUTSTR - Output string
*/
void
outstr (char *s)
{
    if (*s)
	{
	do
	    putc (*s, out);
	while (*++s)
	    ;
	}
}

/* OUTNSTR - Output exactly LEN characters, including embedded nulls. */
void
outnstr(char *s, int len)
{
    while (--len >= 0)
	putc(*s++, out);
}

#if !KCC_PHASE_CORE
void outpghdr (void)
{
    opage++;
    if (opage > 1)
	putc ('\f', out);
    fprintf (out, "; %-26s\t\tCompuServe Incorporated\t\t%s\t  Page %d\n",
	dspfname, creatime, opage);

    /* KAR-3/91, took out one tab to re-align page header */
    fprintf (out, "; KCC: %-20s\t\t\t\t\t\t%s\t\n\n", ver_str, comptime);
    oline = 3;
}
#endif

void outnl (void)
{
    putc ('\n', out);

    if (KCC_MLIST)
	{
	oline++;
	if (oline > MAX_OLINE)
	    outpghdr ();
	} /* if KCC_MLIST */
}

/* OUTNUM - Output value as a signed octal number (with minus sign if negative)
*/
void
outnum (INT n)
{
	if (n < 0)
	    {
	    n = -n;
	    putc ('-', out);
	    }
    /* DAS follows C integer syntax: an unprefixed number is decimal.
    ** KCC's assembler output is traditionally octal, so make that radix
    ** explicit for every numeric operand, including accumulator numbers.
    ** DAS interprets an unprefixed token as decimal, whereas KCC's emitted
    ** assembler syntax is traditionally octal.
    */
    outpnum ((unsigned INT)n);
}

/* OUTRAWNUM - Output octal digits without a radix prefix.  Use only where
** DAS parses the field as octal by definition, such as an AC or index field.
*/
static void
outrawnum (unsigned INT n)
{
    if (n &~ 07)
	outrawnum (n >> 3);
    putc ((n & 07) + '0', out);
}

/* OUTPNUM - Output a positive unsigned octal constant with an explicit
** leading zero for DAS's decimal-default expression grammar.
*/
static void
outpnum (unsigned INT n)
{
    if (n &~ 07)
	putc ('0', out);
    outrawnum (n);
}

/* Canonical unsigned spelling for the complete target word. The
** KPCODE reader sign-extends transport words on hosted KOPT. */
void
outword36(INT n)
{
    outpnum((unsigned INT)n & (unsigned INT)0777777777777);
}

/* OUTSIX - Output SIXBIT word, ignoring trailing blanks
*/
#if !HOST_DAIMOS
void
outsix (unsigned INT wd)
{
#ifdef __COMPILER_KCC__			/* Got 36 bits?  then use sixbit */
    while (wd && ! (wd & 077))
	wd >>= 6;	/* Right-justify the sixbit */
#else					/* Got only 32?  then use rad 50 */
    while (wd && ! (wd % 050))
	wd /= 050;
#endif
    outrj6 (wd);
}

static void
outrj6 (unsigned INT ms)
{
    INT ch6;

#ifdef __COMPILER_KCC__			/* Got 36 bits: actually use sixbit */
    ch6 = (ms&077) + ' ';
    if ((ms >>= 6) != 0)
	outrj6 (ms);
    putc (ch6, out);
#else					/* Got 32 bits: use rad 50 */
    ch6 = ms %  050;
    if ((ms /= 050) != 0)
	outrj6 (ms);
    putc ((char) (fromrad50 ((char) ch6)), out);
#endif    
}
#endif /* !HOST_DAIMOS */

/*
 * outiprolog ()
 *
 * Emit prolog for an interrupt function.
 */

#if SYS_CSI
void
outiprolog (void)
{
    int nsave = r_maxnopreserve + 3;

    /* Save AC0..AC7 plus AC15/AC16.  Normal C functions preserve the
    ** latter pair at their boundary; an interrupt handler must preserve
    ** them itself because it can interrupt arbitrary code.
    */
    if (tgmachuse.adjsp)
	fprintf (out, "\tADJSP\t17,%o\n", nsave);
    else {
	outstr ("\tADD\t17,[");
	outnum (nsave);
	outstr (",,");
	outnum (nsave);
	outstr ("]\n");
    }
    fprintf (out, "\tMOVEM\t%o,(17)\n", R_SCRREG);
    fprintf (out, "\tMOVEM\t%o,-1(17)\n", R_SCRREG - 1);
    fprintf (out, "\tMOVEM\t%o,-2(17)\n", r_maxnopreserve);
    fprintf (out, "\tMOVEI\t%o,-%o(17)\n", r_maxnopreserve,
	     r_maxnopreserve + 2);
    fprintf (out, "\tBLT\t%o,-3(17)\n", r_maxnopreserve);
    }


/*
 * outiepilog ()
 *
 * Emit epilog for an interrupt function.
 */

void
outiepilog (void)
{
    int nsave = r_maxnopreserve + 3;

    fprintf (out, "\tMOVE\t%o,(17)\n", R_SCRREG);
    fprintf (out, "\tMOVE\t%o,-1(17)\n", R_SCRREG - 1);
    fprintf (out, "\tMOVSI\t%o,-%o(17)\n", r_maxnopreserve,
	     r_maxnopreserve + 2);
    fprintf (out, "\tBLT\t%o,%o\n", r_maxnopreserve, r_maxnopreserve);
    if (tgmachuse.adjsp)
	fprintf (out, "\tADJSP\t17,-%o\n", nsave);
    else {
	outstr ("\tSUB\t17,[");
	outnum (nsave);
	outstr (",,");
	outnum (nsave);
	outstr ("]\n");
    }
    fputs ("\tDEBRK$\n", out);
    }

#endif /* SYS_CSI */
#endif /* !KCC_PHASE_CPP */
