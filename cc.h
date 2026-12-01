/*	CC.H - Declarations for KCC data structures
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.199, 16-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.84, 8-Aug-1985
**
** Original version merged with cc.s / David Eppstein / 13 Mar 85
*/

/* Note: EXT must be used to declare anything which is not explicitly declared
 * in CCDATA.  All others are "extern".
 */

#ifndef EXT
#define EXT extern
#endif

#include "c-env.h"

#ifdef __COMPILER_KCC__

 #define _char7	   _KCCtype_char7
 #define HOST_PTRINT unsigned int
 #define INT	   int
 #define INT_DFMT  "d"
 #define INT_OFMT  "o"
 #define INT_UFMT  "u"
#else
 #include <limits.h>
 #include <stdint.h>
 #define HOST_PTRINT uintptr_t
 #define _char7     char
 /*
  * INT is KCC's representation of one PDP-10 word while KCC itself is
  * running.  Native KCC uses its 36-bit int; do not substitute native
  * long long here -- KCC deliberately implements that as a 71-bit
  * double-word type.  Hosted builds only need a type at least 36 bits
  * wide: long on LP64 hosts, long long on ILP32 hosts.  No hosted code
  * assumes long long is exactly 64 bits.  KCC_HOST_LONG32 forces the
  * ILP32 choice on a wider host for bootstrap regression testing.
  */
 #if defined(KCC_HOST_LONG32)
  #define INT       long long
  #define INT_DFMT  "lld"
  #define INT_OFMT  "llo"
  #define INT_UFMT  "llu"
 #elif LONG_MAX > 2147483647L
  #define INT       long
  #define INT_DFMT  "ld"
  #define INT_OFMT  "lo"
  #define INT_UFMT  "lu"
 #else
  #define INT       long long
  #define INT_DFMT  "lld"
  #define INT_OFMT  "llo"
  #define INT_UFMT  "llu"
 #endif
 #define _ERRNO_LASTSYSERR (-1)
#endif


#ifndef DEBUG_KCC		/* 5/91 KCC size */
 #define DEBUG_KCC	0	/* always zero for production KCC */
#endif

#ifndef	REGISTER_VARIABLES
#define	REGISTER_VARIABLES	0
#endif

/* The standalone native generator has no frontend, driver or mixed
** listing storage owner. Keep declarations for source compatibility;
** an accidental new reference is a link error, not a hidden allocation. */
#if defined(__COMPILER_KCC__) && HOST_DAIMOS && KCC_PHASE_GEN && !DEBUG_KCC
#define KCC_NATIVE_GEN_V67C 1
#define GEN_UNUSED_EXT_V67C extern
#else
#define KCC_NATIVE_GEN_V67C 0
#define GEN_UNUSED_EXT_V67C EXT
#endif

/* The native parser receives a completed configuration from KCC.
** Do not allocate driver-only or backend-only state in this image. */
#include "ccparsecfg-v67f.h"
#if KCC_PARSE_WORKER_V67F
#define PARSE_UNUSED_EXT_V67F extern
#define GENPARSE_UNUSED_EXT_V67F extern
#else
#define PARSE_UNUSED_EXT_V67F EXT
#define GENPARSE_UNUSED_EXT_V67F GEN_UNUSED_EXT_V67C
#endif

#include <stdio.h>
#include "ccparm.h"	/* First come the various KCC parameters */
#include "ccsym.h"	/* SYMBOL and TYPE definitions */
#include "ccnode.h"	/* NODE definitions */
#include "ccerr.h"	/* Error reporting routine declarations */

/* KAR-4/92, for collision between sixbit() in KCC and typdef in comdef */
#ifndef sixbit
#define sixbit _sixbit
#endif

typedef char filename[FNAMESIZE];

extern int cvercode, cverlib;	/* $$CVER version numbers (no switches) */
extern int cverdist, cverkcc;	/* Info-only version numbers (no switches) */

/* KCC switch flags.  These are set when KCC is first invoked and remain
**	constant over all files processed.
*/

/* Simple switches and flags */
PARSE_UNUSED_EXT_V67F int
    assemble,			/*      1 Assemble after compile */
				/*	  (set/cleared by other switches) */
    delete,			/*      1 Delete assembler file when done */
				/* -S = 0 Don't (don't run anything either) */
    link;			/*      1 run link after assembling */
				/* -c = 0 Compile only, don't run link */
GENPARSE_UNUSED_EXT_V67F int
    condccf;			/* -q = 1 Compile files conditionally */
GEN_UNUSED_EXT_V67C int prepf;	/* -E = 1 Run through preprocessor only */
GENPARSE_UNUSED_EXT_V67F int keepcmts;			/* -C = 1 For -E, leave comments in output */

/*
 * Register-allocation macros.  These set up the default boundary
 * between preserved and non-preserved registers.
 *
 * The canonical PDP-10 GCC C ABI clobbers AC0-AC7 across calls and
 * preserves AC10-AC16.  KCC allocates expression temporaries only in
 * AC1-AC7; AC10-AC14 remain available for preserved register variables.
 * AC15-AC16 are reserved as KCC's internal scratch pair and are saved at
 * every normal C function boundary.
 */

#define R_MIN_NOPRESERVE	1
#define R_MAX_NOPRESERVE	7
#define GCCABI_ARG_REGS	4
#define GCCABI_RET_REGS	4
#define	R_MAXREG		014	/* highest allocatable expression register */
#define R_PRESERVE_COUNT	(R_MAXREG - r_maxnopreserve) /* FW 2A(52) */

EXT
SYMBOL*	    Reg_Id[R_MAXREG - R_MAX_NOPRESERVE]; /* Can't possibly need more */

EXT int _reg_count;		/* count of regs in a function */

EXT
FILE*	    outmsgs;			/* -s redirect errors to stdout */

GEN_UNUSED_EXT_V67C
char	    _ch_cpy,	/* 12/90 set in ccpp.c and used in CCSTMT */
	    title[TITLE_SIZE], /* title #pragma module(title) */
	    module_pragma;	/* flags if #pragma module(title) */
GENPARSE_UNUSED_EXT_V67F char insert_all_files;	/* -i which #includes files only once each */

EXT char



#if REGISTER_VARIABLES    
	    use_registers,
#endif

	    r_minnopreserve,	/* FW 2A(52) replaces R_MIN_NOPRESERVE macro */
	    r_maxnopreserve;	/* FW 2A(47) replaces R_MAX_NOPRESERVE macro */
PARSE_UNUSED_EXT_V67F char r_preserve,		/* flags vrget() with preserved reg#, else 0 */
	    XF4_call_spill;	/* spill preserved regs if XF4 */
EXT char fn_main,		/* set in ccdecl, used in ccgen and ccgen1 */
	    fnabidirect,	/* current function uses direct ABI register params */
	    fnargkeepmask,	/* selected ABI args stay in volatile AC1..AC4 */
	    fnargdropmask,	/* direct ABI args dead after first bare call */
	    fnargpredropmask;	/* direct ABI args dead before first bare call */
PARSE_UNUSED_EXT_V67F char fnsavescr,		/* current function must preserve scratch AC16 */
	    fnframesave;	/* fixed save words below local autos */
EXT char longidents;	/* FW 2A(51) */
PARSE_UNUSED_EXT_V67F char isr;	/* FW 2A(52) compiling an ISR */
EXT char err_waiting;	/* signals if error is waiting to be printed*/

EXT int fnvla_v11;             /* current function contains a VLA */
PARSE_UNUSED_EXT_V67F int fndimodcalls;		/* general DImode div/mod operations in current fn */
GENPARSE_UNUSED_EXT_V67F int
    profbliss;		/* -p = 1 Include BLISS profiling stuff */
PARSE_UNUSED_EXT_V67F int mlist;			/* -d=list Generate mixed listing KAR 8/90 */
GENPARSE_UNUSED_EXT_V67F int stksz;			/* -Nxxxx User selectable run time stack
				   	  size (default 4K or 8 pages)  */

/* Mixed listings consume source/preprocessor state and are therefore a
 * KCPP/integrated-compiler facility.  KCC1 consumes KPTB and never accepts
 * the listing switch, so make those paths compile-time dead in the core
 * phase rather than carrying runtime tests and formatting code.
 */
#if KCC_PHASE_CORE
# define KCC_MLIST 0
#else
# define KCC_MLIST mlist
#endif

#if !KCC_PHASE_CORE && !KCC_PHASE_PARSE
GEN_UNUSED_EXT_V67C char creatime[30], comptime[30];   /* Time variables for mixed listing */
GEN_UNUSED_EXT_V67C filename dspfname;	/* Mixed listing input file name -- KAR 8/90	   */
GEN_UNUSED_EXT_V67C char *errbuf;		/* contains buffered err msgs (mlist)
					-KAR 8/90 */
#endif
GENPARSE_UNUSED_EXT_V67F char *ver_str;		/* ptr for version string--KAR 11/90 */

#define FN_ENTRY 0
#define FN_EXIT  1
#define STMT	 2
#define MAX_OLINE 56
#define HDR_LINES 3

/* String switches */
extern char *asmhfile;		/* -Afile = name of assembler preamble file */
extern char *asmtfile;		/* -afile = name of #asm temporary file */
extern int
	npredef,		/* -Dmac=d # of -D macro predefinitions */
	npreundef,		/* -Umac   # of -U macro pre-undefinitions */
	nincpaths,		/* -Ipath  # of "" include-file directories */
	nhfpaths,		/* -Hpath  # of <> include-file dirs */
	nhfsypaths,		/* -hpath  # of <sys/> include-file dirs */
	nihfpaths,		/* # of default -H and -h paths */
	nihfsypaths;
extern char *predefs[];		/*	Pointers to -D args */
extern char *preundefs[];	/*	Pointers to -U args */
extern char *incpaths[];	/*	Pointers to -I args */
extern char *hfpaths[];		/*	Pointers to -H args */
extern char *hfsypaths[];	/*	Pointers to -h args */
extern char *ihfpaths[];	/*	Pointers to default -H paths */
extern char *ihfsypaths[];	/*	Pointers to default -h paths */
extern char *libpath;		/* -Lpath  for -l library files */

/* General "extended syntax" switches */
GEN_UNUSED_EXT_V67C int optinstrument_v66f; /* Parser-owned opt-in GNU instrumentation */
EXT int
				/* -O or -O=all	All optimizer flags */
    optpar,			/* -O=parse	Parse tree optimizations */
    optgen,			/* -O=gen	Code generator " */
    optobj;			/* -O=object	Obj code (peephole) " */
GENPARSE_UNUSED_EXT_V67F int
				/* -n = 0 Don't optimize anything */
				/* -d or -d=all All debug flags */
    debpar,			/* -d=parse	Parse tree debug output */
    debgen,			/* -d=gen	Code generator "   "    */
    debpho,			/* -d=pho	Peephole optim "   "    */
    debsym;			/* -d=sym	Symbol table   "   "    */
EXT int debcsi,			/* -g=*		CSI Source Lang. Debug  */
				/* -v or -v=all	  All verboseness flags */
    vrbfun;			/* -v=fundef	Print function names */
GEN_UNUSED_EXT_V67C int vrbsta;			/* -v=stats	Print stats at end */
GENPARSE_UNUSED_EXT_V67F int vrbld;			/* -v=load	Print linking loader cmds */
GENPARSE_UNUSED_EXT_V67F int
    ldddtf;
#ifdef	MULTI_SECTION /* FW 2A(51) */
EXT int
    ldextf,			/* -i or -i=extend */
    ldddtf,			/* -i=ddt */
    ldpsectf;			/* -i=psect */
extern struct psect {		/*	Structure for psect specifications */
    INT ps_beg, ps_len, ps_lim;	/*	Psect start, max length, max addr */
}	ldpsdata,		/* -i=data:<beg>:<len>	Data segment */
	ldpscode,		/* -i=code:<beg>:<len>	Code segment */
	ldpsstack;		/* -i=stack:<beg>:<len>	Stack segment */
#endif
GEN_UNUSED_EXT_V67C int wrnlev;			/* -w=	Specifies warning level, one of: */
#define WLEV_NONE 0		/* Show all warnings */
#define WLEV_NOTE 1
#define WLEV_ADVISE 2
#define WLEV_WARN 3
#define WLEV_ALL 4		/* -w=all or -w	Suppress all warnings */

/*
 * Debugging/profiling mnemonics  FW 2A(42)
 *
 * The following are the permissible values of "debcsi".
 */

#define KCC_DBG_SDBG	(1)		    /* statement debugging */
#define	KCC_DBG_SPRF	(2)		    /* statement profiling */
#define KCC_DBG_FPRF	(3)		    /* function profiling */
#define KCC_DBG_NULL	(4)		    /* NULL pointer detection */
#define KCC_DBG_FDBG	(5)		    /* function debugging */

extern int clevkcc;		/* -P=KCC Asks for KCC extensions */
extern int clevnocpp;           /* -P=nocpp asks to forbid "//" comments */
extern int clevel;		/* -P=    Specifies historical C implem level */
extern int cstdmode;		/* Explicit standard profile, if selected */
#define CSTD_LEGACY 0
#define CSTD_C89 89
#define CSTD_C99 99
#define CSTD_HAS(v) (cstdmode == CSTD_LEGACY || cstdmode >= (v) || clevkcc)
#define CLEV_BASE 0		/* Base (default) should always be 0 */
#define CLEV_CARM 1
#define CLEV_ANSI 2
#define CLEV_STDC 3
#define CLEV_STRICT 4		/* "pedantic" interpretation of STDC */
				/* (some warnings become errors) */

extern int asmdialect;		/* -m=    Specifies assembler output dialect */
#define ASM_MACRO 0		/* DEC MACRO/FAIL-style PDP-10 assembly */
#define ASM_GAS   1		/* GNU as-style PDP-10 assembly */

/* -x= Cross-compiling switch variables (target environment settings) */
extern int tgsys;		/* Target System type */
				/*      0 (default) same as source system */
				/*	n different, some TGSYS_ value */
extern int tgcsize;		/* Target Char Size, in bits */
extern int tgcpw;		/* Target # Chars Per Word */
extern int tgcmask;		/* Target Char Mask */

extern int tgcpu;		/* Target CPU capability class */
extern int tgarch;		/* Exact requested target profile */
extern int tgits;		/* ITS instruction/environment variant */
#define TGCPU_PDP6 1		/* DEC PDP-6 */
#define TGCPU_KA   2		/* DEC KA-10 */
#define TGCPU_KI   3		/* DEC KI-10 */
#define TGCPU_KS   4		/* DEC KS-10 or KL-10A */
#define TGCPU_KL0  5		/* DEC KL-10B, section 0 */
#define TGCPU_KLX  6		/* DEC KL-10B, non-zero section */

#define TGARCH_BASE  1		/* DAIMOS portable base */
#define TGARCH_PDP10 2		/* DAIMOS portable PDP-10 */
#define TGARCH_PDP6  3		/* Exact PDP-6 */
#define TGARCH_KA    4		/* Exact KA-10 */
#define TGARCH_KI    5		/* Exact KI-10 */
#define TGARCH_KS    6		/* Exact KS-10 */
#define TGARCH_KL0   7		/* Exact KL-10B, section 0 */
#define TGARCH_KLX   8		/* Exact KL-10B, non-zero section */

#if !KCC_PHASE_PARSE
EXT struct {			/* Target CPU/SYS use-feature flags */
	int mapdbl;		/*	Mach: Must map double format */
	int dmovx;		/*	Mach: Has DMOVE/DMOVEM/DMOVN */
	int adjsp;		/*	Mach: Has ADJSP */
	int adjbp;		/*	Mach: Has ADJBP */
	int fltr;		/*	Mach: Has FLTR */
	int fpimm;		/*	Mach: Has FP immediate mode */
} tgmachuse;
#endif

/* Constant variables and tables - not changed at any time */

#if KCC_PHASE_PARSE
extern unsigned char parsetok_v67f[];
#define TOKTYPE_V67C(op) (parsetok_v67f[(op)] & 017)
#define TOKPREC_V67F(op) (parsetok_v67f[(op)] >> 4)
#elif KCC_NATIVE_GEN_V67C
extern unsigned char toktypes_v67c[];
#define TOKTYPE_V67C(op) (toktypes_v67c[(op)])
#else
#define TOKTYPE_V67C(op) (tok[(op)].tktype)
#define TOKPREC_V67F(op) (tok[(op)].tkprec)
#endif
extern TOKEN tok[];		/* Token/Node-Op attributes */
extern char *nopname[];		/* Token/Node-Op names */
extern char *tokstr[];		/* Token literal strings */

/* Pointers to basic data types supported */
#define deftype	inttype		/* Default type - set to (int) */
#define voidtype	typeptr[TS_VOID]	/* (void)	*/
#define flttype		typeptr[TS_FLOAT]	/* (float)	*/
#define dbltype		typeptr[TS_DOUBLE]	/* (double)	*/
#define lngdbltype	typeptr[TS_LNGDBL]	/* (long double)	*/
#define schartype	typeptr[TS_CHAR]	/* (signed char)	*/
#define shrttype	typeptr[TS_SHORT]	/* (short)	*/
#define inttype		typeptr[TS_INT]		/* (int)	*/
#define longtype	typeptr[TS_LONG]	/* (long)	*/
#define uinttype	typeptr[TS_UINT]	/* (unsigned int) */
#define ulongtype	typeptr[TS_ULONG]	/* (unsigned long) */
#define longlongtype	typeptr[TS_LONGLONG]	/* (long long) */
#define ulonglongtype	typeptr[TS_ULONGLONG]	/* (unsigned long long) */
#define ushrttype	typeptr[TS_USHORT]	/* (unsigned short) */
#define uchartype	typeptr[TS_UCHAR]	/* (unsigned char) */
extern TYPE *booltype;                 /* C99 _Bool */
EXT TYPE *chartype;		/* (char) - set to schartype or uchartype */
EXT TYPE *strcontype;		/* (char *) - type for string constants */
EXT TYPE *voidptrtype;		/* (void *) - to help check for NULL */
EXT TYPE *siztype;		/* Type for "sizeof" operator */
EXT TYPE *ptrdifftype;		/* Type for ptrdiff_t (ptr - ptr) */

extern TYPE *typeptr[];		/* Type pointers */
/* 9/91  typsiztab[], typbsiztab[] were int */
extern char typsiztab[];	/* Type sizes in words */
extern char typbsiztab[];	/* Type sizes in bits */
extern char *tsnames[];		/* Type names */


/* Per-file variables.  These are reset for each file being processed. */
EXT filename
	inpfname;	/* Current input file arg (may have .C inserted) */
GENPARSE_UNUSED_EXT_V67F filename inpfdir, inpfsuf;
GEN_UNUSED_EXT_V67C filename inpfmodule, outfname;	/* Assembler main output file:	module.FAI/MAC/MID */
#if !KCC_PHASE_PARSE || DEBUG_KCC
GEN_UNUSED_EXT_V67C filename debfname, phofname, symfname; /* Debug output files */
#endif

EXT FILE *in, *out;
GENPARSE_UNUSED_EXT_V67F FILE *fdeb, *fpho, *fsym;	/* STDIO file I/O pointers */

/* Variables used during input file processing */
GEN_UNUSED_EXT_V67C int page,		/* position in input file */
    line;		/* ditto - line # on current page */
GENPARSE_UNUSED_EXT_V67F int opage;
PARSE_UNUSED_EXT_V67F int oline;
EXT int fline;		/* ditto - line # in current file */
GEN_UNUSED_EXT_V67C int tline,		/* total # of lines (including includes) */
    eof,		/* end of file flag */
    token;		/* current input token from lexer */
EXT int nerrors,	/* # errors in current file being compiled */
    nwarns;		/* # warnings in current file being compiled */

/* Per-declaration variables.  These are reset for each top-level
** declaration or function.
*/
extern NODE nodes[];	/* Parse tree node table (CCSTMT, CCDATA) */
GEN_UNUSED_EXT_V67C int savelits;	/* 0 when OK to reset string literal pool */
EXT SYMBOL *curfn;	/* Name of current function */
GEN_UNUSED_EXT_V67C int curfnloc, curfnnew;	/* where in file it started (CCERR, CCDECL) */
EXT INT maxauto;	/* Current fn: size of auto vars (CCGEN, CCDECL) */
EXT int stackrefs;	/* Current fn: Whether it addresses locals */
EXT int stkgoto;	/* Current fn: Whether it contains a non-local goto */
