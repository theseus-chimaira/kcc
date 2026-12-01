/*	CCPARM.H - Global parameters for KCC
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.30, 8-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		Collected from various files, 15 Dec 85
*/
/*
** This file contains two conceptually distinct sets of parameters:
**	(1) Target Machine (System/CPU/ASM) definitions & parameters
**	(2) General KCC size parameters
** If the first category becomes much more complex it should be split
** off into its own file.
*/

/* Target machine definitions. */

/* Target System type.
**	The global "tgsys" is set to one of these values.
**	Note that for TGSYS_NULL, the source system can be found using c-env.h.
*/

enum systype {
	TGSYS_NULL,	/* Target system same as source system */
	TGSYS_TOPS20,	/* Target: DEC TOPS-20 system */
	TGSYS_WAITS,	/* Target: SU WAITS system */
	TGSYS_TENEX,	/* Target: BBN TENEX / TYMSHARE AUGUST system */
	TGSYS_TOPS10,	/* Target: DEC TOPS-10 system */
	TGSYS_ITS	/* Target: MIT ITS system */
};

/* Target Machine data type sizes.
**	These are universal for all PDP-10s.  KCC may never be set up to
** compile for anything else.
**
** Note that the sizes are in terms of bits, rather than "char" bytes.
*/

#define TGSIZ_WORD 36		/* Size of a PDP-10 word, in bits */
#define TGSIZ_HALFWD 18		/* Size of a PDP-10 halfword in bits */
				/* This is sometimes handled specially. */

#define TGSIZ_CHAR	(TGSIZ_WORD/4)	/* Default size of a char byte */
#define TGSIZ_SHORT	(TGSIZ_WORD/2)
#define TGSIZ_INT	TGSIZ_WORD
#define TGSIZ_LONG	TGSIZ_WORD
#define TGSIZ_LONGLONG	71		/* 71-bit hardware integer model */
#define TGSIZ_FLOAT	TGSIZ_WORD
#define TGSIZ_DOUBLE	(TGSIZ_WORD*2)
#define TGSIZ_LNGDBL	(TGSIZ_WORD*2)
#define TGSIZ_PTR	TGSIZ_WORD
#define TGSIZ_ENUM	TGSIZ_WORD

/* Parameter definitions, mostly to do with sizes */
#ifndef MAXPREDEF	/* CC: # of -D and -U predefs allowed  */
 #define MAXPREDEF 20
#endif
#ifndef MAXINCDIR	/* CC: # of -I include-file search paths allowed  */
 #define MAXINCDIR 24	/* 5/91 changed 10 to 20, see PPS 4206 */
			/* KAR-8/92, changed 20 to 24 to makeup for levels */
			/* see PPS 4516                                    */
#endif
#ifndef FNAMESIZE	/* CC, CCPP: Size of a filename string */
 #if HOST_DAIMOS
  /* DAIMOS SYS_RUN_PATH_MAX_CHARS is 102; include the terminating NUL. */
  #define FNAMESIZE 103
 #elif SYS_CSI && !HOST_UNIX
  #define FNAMESIZE (48) /*cstdio:[123456,123456]#123456789012.#123456<123> */
 #else
  #define FNAMESIZE (40*4+10)	/*	TOPS-20 has biggest possible names */
 #endif
#endif

#if !SYS_CSI	/* 5/91 Dynamic tables */
 #ifndef MAXPPTOKS	/* CCPP: # of Preprocessor tokens active */
  #define MAXPPTOKS 4000
 #endif
#endif

#ifndef MAXMARG		/* CCPP: Max # of macro args */
 #define MAXMARG 127	/* signed 8-bit macro count */
#endif
#ifndef MAXMACNEST	/* CCPP: Max depth of macro nesting */
 #define MAXMACNEST 40
#endif
#ifndef MAXINCLNEST	/* CCPP: Max depth of include file nesting */
 #define MAXINCLNEST 15 /* C99 included-file depth */
#endif
#ifndef MAXIFLEVEL	/* CCPP: Max depth of #if nesting */
 #define MAXIFLEVEL 64 /* slot zero plus 63 nested groups */
#endif
#ifndef MAXTSTACK	/* CCLEX: Size of C token stack */
 #define MAXTSTACK 16
#endif
#ifndef CPOOLSIZE	/* CCLEX: Size of string literal char pool */
/* 5/91 make dynamic later, see cclex if 0...endif */
 #if HOST_DAIMOS
  #define CPOOLSIZE 4096
 #else
  #define CPOOLSIZE 16000
 #endif
#endif
#ifndef THASHSIZE	/* CCSYM: Size of type hash table */
#if HOST_DAIMOS
# if KCC_PHASE_PARSE && !DEBUG_KCC
 #  define THASHSIZE 127 /* Chained parser type cache, not a type limit. */
# elif KCC_PHASE_GEN
 #  define THASHSIZE 251 /* Split parser/generator: types are dynamic; keep only cache buckets */
# else
 #  define THASHSIZE 509 /* Native bootstrap: buckets only, types are dynamic */
# endif
#else
 #define THASHSIZE 2557	/* primes for better hash */
#endif
#endif
#ifndef MAXTYPE	     /* CCSYM: # types possible if DEBUG_KCC, else calloced */
 #define MAXTYPE 2557	/* must be same as THASHSIZE if DEBUG_KCC */
#endif
#ifndef IDENTSIZE	/* CCSYM: Max ident length, including trailing NUL */
 #define IDENTSIZE 64 /* C99: 63 significant identifier characters */
#endif
#ifndef MAXHSH		/* CCSYM: Symbol hashtable size */
#if HOST_DAIMOS
# if KCC_PHASE_PARSE && !DEBUG_KCC
 #  define MAXHSH (1<<7) /* Chained parser symbol cache, not a symbol limit. */
# elif KCC_PHASE_GEN
 #  define MAXHSH (1<<8) /* Split parser/generator: symbols are dynamic; smaller hash cache */
# else
 #  define MAXHSH (1<<9) /* Native bootstrap: symbols themselves are dynamic */
# endif
#else
 #define MAXHSH (1<<12)	/*	(4096) Must be a power of 2! */
#endif
#endif
#ifndef MAXNODE		/* CCSTMT: # of nodes in initial static table */
#if HOST_DAIMOS && KCC_PHASE_PARSE && !DEBUG_KCC
 #define MAXNODE 16 /* Small declarations stay static; overflow uses compact blocks. */
#elif HOST_DAIMOS && KCC_PHASE_GEN
 #define MAXNODE 32	/* Split parser/generator spills excess nodes to dynamic blocks. */
#else
 #define MAXNODE 100	/* 5/91 changed 4000 to 100, see PPS 4232 */
#endif
#endif
#ifndef MAXCASE		/* CCGSWI: Max # of cases per switch (CCGSWI) */
 #define MAXCASE 1023 /* C99 minimum case labels per switch */
#endif
#ifndef MAXCODE		/* CCCODE: Size of peephole buffer */
#if HOST_DAIMOS
 /* Every DAIMOS compiler backend must use the same 64-entry peephole
 ** ring.  The register allocator consults the unflushed pseudo-code
 ** history before choosing an AC; mixing 256 entries in integrated
 ** KCC/KCC1 with 64 in KGEN changes code generation at ring overflow.
 ** Keeping all DAIMOS backends at 64 also minimizes resident RAM.
 */
 #define MAXCODE (1<<6)
#else
 #define MAXCODE (1<<8)	/*	(256) Must be a power of 2! */
#endif
#endif
#define KCC_FINAL_SLOTS_V65L 256 /* Independent finalized PCODE window. */
#ifndef ERRLSIZE        /* CCERR: Size of error context line */
 #define ERRLSIZE 256
#endif

#ifndef DYN_SIZE
 #define DYN_SIZE 128  /* Dynamic allocation quantum; multiple of 128. */
#endif

#if SYS_CSI
 #ifndef MAXMLBUF
  #define MAXMLBUF 512 /*CC: size of mixed listing's dynamic output buffer */
 #endif
 #define TITLE_SIZE 48	/* #pragma module(title) and request_library(title) */
#endif

#ifndef MAXMLBUF
 #define MAXMLBUF 512
#endif

#ifndef TITLE_SIZE
 #define TITLE_SIZE 48
#endif
