/*	CCDATA.C - KCC data allocations for vars and tables
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.166, 29-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.76, 8-Aug-1985
*/

#include "ccsite.h"	/* Get our site-dependent stuff */

/* Define various externals here */
#define EXT		/* Define various externals.  Note that this */
#include "cc.h"		/* also includes ccparm.h for our size parameters! */
#if KCC_NATIVE_GEN_V67C
#undef EXT
#define EXT extern
#endif
#include "cclex.h"	/* More externals */

/* Code-generator state with a single explicit storage owner. */
#if !KCC_PARSE_WORKER_V67F
char fnargregs;
#endif

/* Version numbers (not switches -- cannot change at runtime).
**    cverdist is incremented whenever cvercode or cverlib is, or when
**	a new major KCC distribution is made.
**    cverkcc ideally should be updated every time a new .EXE is made and
**	should match the file version number.  This may have to be patched in
**	after compilation.
*/
#if !KCC_PHASE_PARSE && !KCC_NATIVE_GEN_V67C
int cvercode = 2;		/* Current C code version (for $$CVER) */
int cverlib = 3;		/* Current C library version (for $$CVER) */
int cverdist = 6;		/* Major KCC distrib version (info only) */
int cverkcc = 620;		/* KCC.EXE file version (rev #) (info only) */
#endif
#if !KCC_NATIVE_GEN_V67C && !KCC_PARSE_WORKER_V67F
int stksz   = 010000;		/* Runtime Stack, default 4 K (8 pages) */
#endif

/*
** Switch-dependent variables - initial default values
*/

int clevel = SWI_CLEV;		/* Default C implementation level */
#if !KCC_NATIVE_GEN_V67C
int cstdmode = CSTD_LEGACY;	/* Legacy behavior unless explicit cXX/gnuXX */
int clevkcc = 1;		/* Always default to ask for KCC extensions */
int clevnocpp = 0;              /* FW 2A(45) default permit "//" comments */
#endif
int asmdialect = ASM_GAS;	/* Default assembler output dialect */

#if !KCC_PHASE_PARSE && !KCC_NATIVE_GEN_V67C
int tgsys = SWI_TGSYS;		/* Target System type (default to source) */
#endif
int tgcsize = TGSIZ_CHAR;		/* Target Char size in bits */
#if !KCC_NATIVE_GEN_V67C
int tgcpw = TGSIZ_WORD/TGSIZ_CHAR;	/* Target # Chars Per Word */
int tgcmask = (1<<TGSIZ_CHAR)-1;	/* Target Char Mask */
#endif
int tgcpu = TGCPU_KL0;		/* Target CPU capability class */
int tgarch = TGARCH_KL0;		/* Exact requested target profile */
int tgits = 0;			/* ITS target variant */

#if !KCC_PHASE_CORELIKE && !KCC_PHASE_OPT
int npredef = 0;		/* -Dmac=d # of -D macro predefinitions */
int npreundef = 0;		/* -Umac   # of -U macro pre-undefinitions */
int nincpaths = 0;		/* -Ipath  # of "" include-file directories */
int nhfpaths = 0;		/* -Hpath  # of <> include-file dirs */
int nhfsypaths = 0;		/* -hpath  # of <sys/> include-file dirs */

char *predefs[MAXPREDEF];	/* Pointers to -D macro predefs */
char *preundefs[MAXPREDEF];	/* Pointers to -U macro pre-undefs */
char *incpaths[MAXINCDIR];	/* Pointers to -I search paths ("") */
char *hfpaths[MAXINCDIR];	/* -H search paths (<>) */
char *hfsypaths[MAXINCDIR];	/* -h search paths (<sys/>) */
char *ihfpaths[] = { SWI_HFPATH };	/* Default -H search paths <> */
char *ihfsypaths[] = { SWI_HFSYPATH };	/* Default -h search paths <sys/> */
int nihfpaths = sizeof(ihfpaths)/sizeof(ihfpaths[0]);	/* # of deflt paths */
int nihfsypaths = sizeof(ihfsypaths)/sizeof(ihfsypaths[0]);
#endif

#if !KCC_NATIVE_GEN_V67C && !KCC_PARSE_WORKER_V67F
char *libpath = SWI_LIBPATH;	/* Where to find -l library files */
#if !KCC_PHASE_PARSE || DEBUG_KCC
char *asmhfile = SWI_ASMHFILE;	/* User-specified asm hdr file loc */
char *asmtfile = SWI_ASMTFILE;	/* Temp filename to use for #asm */
				/* (this should disappear someday!) */
#endif
#endif

#ifdef	MULTI_SECTION
/* Loader psect default specifications */
struct psect ldpsdata  = { PSDATA_BEG, PSCODE_BEG-PSDATA_BEG, PSCODE_BEG-1 };
struct psect ldpscode  = { PSCODE_BEG, PSCODE_END-PSCODE_BEG, PSCODE_END-1 };
struct psect ldpsstack = {       0, 0, 0 };	/* For now */
#endif
/* Table storage allocation and more definitions */

				/* Allocate storage for tables in cc.h */
#if !KCC_PHASE_CPP && !KCC_PHASE_OPT
NODE nodes[MAXNODE];		/* Allocate parse tree node table */
#endif
#if !KCC_GEN_HELPERS_V65A
SYMBOL *htable[MAXHSH];		/* Symbol hash table */
#endif
#if !KCC_PHASE_CPP
#if !KCC_GEN_HELPERS_V65A
TYPE *ttable[THASHSIZE];	/* hash table of types */
#endif
#if !KCC_NATIVE_GEN_V67C && !KCC_PARSE_WORKER_V67F
TYPE *types = NULL;	/* 2/92 non-NULL iff -g=debug */
#endif
#endif

#define CHARTABLE		/* Make ctftab[] table */
#include "ccchar.h"

#if !KCC_PHASE_CPP
#if !KCC_PHASE_PARSE && !KCC_PHASE_OPT
#define GEXT			/* Define generator state only in generator owners. */
#endif
#include "ccgen.h"		/* and make codes[MAXCODE] table */
#ifdef GEXT
#undef GEXT
#endif

/* KPARSE has no PCODE consumer; KOPT has no register allocator. */
#if !KCC_PHASE_PARSE
	/* Output string table of PDP-10 pseudo-ops, indexed by P_ vals */
#if !KCC_PHASE_GEN || DEBUG_KCC
char *popostr[] = {
#define opcode(iname,oname,f,a,b,c,d) oname,
#include "cccode.h"
#undef opcode
};
#endif
	/* Flag table for PDP-10 pseudo-ops, indexed by P_ vals */
char popflg[] = {
#define opcode(iname,oname,f,a,b,c,d) f,
#include "cccode.h"
#undef opcode
};
#if !KCC_PHASE_OPT
	/* Reg change table for PDP-10 pseudo-ops, indexed by P_ vals */
char popprc[] = {
#define opcode(iname,oname,f,prcf,b,c,d) prcf,
#include "cccode.h"
#undef opcode
};
#endif
#endif

/* Various tables for dealing with C data types */

/* Make tfltab[] table for parser/generator.
**	Note that this is where the TF_BYTE flag gets added in.
*/
INT tfltab[] = {			/* needs to be a long $$$ */
#define typespec(ts,str,bsiz,fl) \
    (fl) | ((bsiz && bsiz < TGSIZ_WORD) ? TF_BYTE : 0),
	alltypemacro	/* Expand list of types from CCSYM.H */
#undef typespec
	0,0,0		/* Permit lookup of flags (0) for param types */
};

#if !KCC_NATIVE_GEN_V67C
char *tsnames[] = {
#define typespec(ts,str,bsiz,fl) str,
	alltypemacro		/* Expand list of types from CCSYM.H */
#undef typespec
};
#endif

/* TYPSIZTAB - Type size tables.
**	This is somewhat machine-dependent and so may someday be moved
** to a CCTARG machine-specific file.  There is one entry for each basic type.
** Observe that (somewhat unfortunately) sizes here are expressed in
** terms of words, not bytes such as sizeof would return.
** The TYPBSIZTAB table is in terms of bits, not words or bytes.
**	These two tables should only be referenced by CCSYM.
*/
char typsiztab[TS_MAX] = {
#define typespec(ts,str,bsiz,fl) ((bsiz+TGSIZ_WORD-1) / TGSIZ_WORD),
	alltypemacro		/* Expand list of types from CCSYM.H */
#undef typespec
};
char typbsiztab[TS_MAX] = {
#define typespec(ts,str,bsiz,fl) bsiz,
	alltypemacro		/* Expand list of types from CCSYM.H */
#undef typespec
};

/* Table of pointers to oft-used basic types such as int, char, etc.
**	Initialized by CCSYM.  Some "variables" such as inttype are
** actually macros which point to entries in this table.  Not all types
** have their entries initialized.
*/
TYPE *typeptr[TS_MAX];
#endif /* !KCC_PHASE_CPP */

/*
** Tokens.
**
** This table is referenced by CCDECL, CCGEN, CCSTMT.
** It is indexed by the token/node-op value (T_,Q_,N_).
** See the included file for details on the values.
*/

/* Define a table of token/node types & precs */
#if !KCC_PHASE_CPP && !KCC_PHASE_OPT
#if KCC_PHASE_PARSE
/* Only binary precedence is consumed in the cooked parser. */
unsigned char parsetok_v67f[] = {
#define tokdef(name,str,type,prec) (type) | (((type)==TKTY_BINOP || (type)==TKTY_BOOLOP) ? ((prec)<<4) : 0),
#elif KCC_NATIVE_GEN_V67C
/* The generator needs the operator class, not parser precedence. */
unsigned char toktypes_v67c[] = {
#define tokdef(name,str,type,prec) type,
#else
TOKEN tok[] = {
#define tokdef(name,str,type,prec) {type,prec},
#endif
#include "cctoks.h"
#undef tokdef
};
#endif

/* Backward compatibility hack, see whether using old preprocessor (which
** allowed parameters within string & char constants) or new one (which
** doesn't, but does have the # stringize operator).
*/
#define testcat(a) 'a'
#define OLDPP ('X' == testcat(X))	/* TRUE if using old PP */

/* Only diagnostics need token names in non-debug split phases. Store
** them consecutively, avoiding a word-sized pointer per token and
** per-string alignment. The occasional diagnostic can walk the table. */
#if (KCC_PHASE_PARSE || KCC_PHASE_GEN || KCC_PHASE_OPT) && !DEBUG_KCC
char nopnames_v63v[] =
#define tokdef(n,s,t,p) #n "\0"
#include "cctoks.h"
#undef tokdef
    ;
#else
/* Define a table of token/node op names. */
char *nopname[] = {
#if OLDPP
#define tokdef(n,s,t,p) "n",		/* Old PP with param in string lit */
#else
#define tokdef(n,s,t,p) #n,		/* New ANSI PP with stringize op! */
#endif
#include "cctoks.h"			/* Get the data */
#undef tokdef
};

#endif

/* Split parser/backend phases never print raw preprocessor tokens. */
#if !KCC_PHASE_PARSE && !KCC_PHASE_GEN && !KCC_PHASE_OPT
/* Define a table of token strings. */
char *tokstr[] = {
#define tokdef(n,s,t,p) s,
#include "cctoks.h"
#undef tokdef
};
#endif
