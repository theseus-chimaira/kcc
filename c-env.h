/* <C-ENV.H> - KCC C Environment definitions
**
**      (c) Copyright Ken Harrenstien 1989
**
*************************************************************
**      ALL C library routines include this file
**      for any system/configuration definitions.
**
**      For portability, user programs should ideally never need this,
**      but when dependencies are unavoidable they are encouraged to
**      include this file.
***************************************************************
*/

/*** BEG of site-specific definitions ***/
        /* Any site-specific defs should be inserted here, so as to avoid
        ** messing with the default definition code on the following pages.
        ** They should always be enclosed in ifndefs so users can override
        ** the site defaults if they know what they're doing.
        */
#ifndef HOST_DAIMOS
# define HOST_DAIMOS 0
#endif
#ifndef KCC_PHASE_CPP
# define KCC_PHASE_CPP 0
#endif
#ifndef KCC_PHASE_CORE
# define KCC_PHASE_CORE 0
#endif
#ifndef KCC_PHASE_GEN
# define KCC_PHASE_GEN 0
#endif
#ifndef KCC_PHASE_OPT
# define KCC_PHASE_OPT 0
#endif
#ifndef KCC_PHASE_PARSE
# define KCC_PHASE_PARSE 0
#endif
#if (KCC_PHASE_CPP + KCC_PHASE_CORE + KCC_PHASE_GEN + KCC_PHASE_OPT \
     + KCC_PHASE_PARSE) > 1
# error "KCC phase selectors are mutually exclusive"
#endif
/* Actual split KGEN has no source symbol lookups. Keep the historical
** hosted GEN driver compatible with the full evaluator. */
#ifndef KCC_GEN_HELPERS_V65A
# define KCC_GEN_HELPERS_V65A 0
#endif
#if KCC_GEN_HELPERS_V65A && (!KCC_PHASE_GEN || !HOST_DAIMOS)
# error "Helper-only symbols require the DAIMOS split generator"
#endif
#define KCC_PHASE_CORELIKE \
    (KCC_PHASE_CORE || KCC_PHASE_GEN || KCC_PHASE_PARSE)
#if HOST_DAIMOS
/* DAIMOS has its own runtime and file services. Host simulation on a
** Unix machine must select the same personality as native KCC. */
# if defined(HOST_UNIX) && HOST_UNIX
#  error "HOST_DAIMOS and HOST_UNIX are mutually exclusive"
# endif
# ifndef HOST_UNIX
#  define HOST_UNIX 0
# endif
#elif !defined(HOST_UNIX)
# if defined(__linux__) || defined(__unix__)
#  define HOST_UNIX 1
# else
#  define HOST_UNIX 0
# endif
#endif
/* The integrated hosted compiler can defer assembly to a scratch file.
** KGEN instead uses final KIR linkage, before producing KPCODE. */
#if !KCC_PHASE_CPP && !KCC_PHASE_PARSE && !KCC_PHASE_GEN && !KCC_PHASE_OPT && \
    (HOST_UNIX || (HOST_DAIMOS && !defined(__COMPILER_KCC__)))
# define KCC_INLINE_SPOOL_V66M 1
#else
# define KCC_INLINE_SPOOL_V66M 0
#endif


#ifndef SYS_CSI
# if HOST_DAIMOS
#  define SYS_CSI 0
# else
#  define SYS_CSI 1
# endif
#endif
#ifndef CPU_KL0
#define CPU_KL0 1
#endif
/*** END of site-specific definitions ***/








/* SYSTEM specification: (prefix with SYS_)
 *      Define only one of the following to be 1.
 */
#ifndef SYS_T20
#define SYS_T20 0       /* DEC TOPS-20 system */
#endif
#ifndef SYS_10X
#define SYS_10X 0       /* BBN TENEX system */
#endif
#ifndef SYS_T10
#define SYS_T10 0       /* DEC TOPS-10 system */
#endif
#ifndef SYS_CSI
#define SYS_CSI 0       /* CompuServe Inc. T10-based system */
#endif
#ifndef SYS_WTS
#define SYS_WTS 0       /* Stanford WAITS T10-based system */
#endif
#ifndef SYS_ITS
#define SYS_ITS 0       /* MIT ITS system */
#endif
#ifndef SYS_BSD         /* BSD Unix system */
#define SYS_BSD 0
#endif
#ifndef SYS_SUN         /* SUN Unix system */
#define SYS_SUN 0
#endif
#ifndef SYS_SYSV        /* System V Unix */
#define SYS_SYSV 0
#endif
#ifndef SYS_V7          /* Another Unix thing */
#define SYS_V7 0
#endif


/* Assign default if none of the above were furnished */
#if !HOST_DAIMOS && (SYS_T20+SYS_10X+SYS_T10+SYS_CSI+SYS_WTS+SYS_ITS \
        +SYS_BSD+SYS_SUN+SYS_SYSV+SYS_V7)==0
#undef SYS_T20
#define SYS_T20 1       /* Default is T20 */
#endif

#define SYS_UNIX        (SYS_BSD+SYS_SUN+SYS_SYSV+SYS_V7)








/* PROCESSOR specification: (prefix with CPU_)
 *      Define only one of the following to be 1.
 */

#ifndef CPU_PDP6
#define CPU_PDP6 0      /* DEC PDP-6 */
#endif
#ifndef CPU_KA
#define CPU_KA 0        /* DEC KA-10 */
#endif
#ifndef CPU_KI
#define CPU_KI 0        /* DEC KI-10 */
#endif
#ifndef CPU_KS
#define CPU_KS 0        /* DEC KS-10 (2020) or KL-10 (single section) */
#endif
#ifndef CPU_KL0
#define CPU_KL0 0       /* DEC KL-10 (extended, section 0) */
#endif
#ifndef CPU_KLX
#define CPU_KLX 0       /* DEC KL-10 (extended, non-zero section) */
#endif
#ifndef CPU_PDP11
#define CPU_PDP11 0     /* DEC PDP-11 series */
#endif
#ifndef CPU_VAX
#define CPU_VAX 0       /* VAX-11 series */
#endif
#ifndef CPU_M68
#define CPU_M68 0       /* MC68000 series */
#endif


/* Assign default if none of above are specified */
#if (CPU_PDP6+CPU_KA+CPU_KI+CPU_KS+CPU_KL0+CPU_KLX \
        +CPU_PDP11+CPU_VAX+CPU_M68)==0
#undef CPU_KL0
#define CPU_KL0 1       /* Default is section 0 of extended KL-10 */
#endif

/* CPU_KL is true if processor is some kind of DEC PDP-10 KL */
#define CPU_KL (CPU_KS|CPU_KL0|CPU_KLX)

/* CPU_PDP10 is true if processor is any kind of DEC PDP-10 */
#define CPU_PDP10 (CPU_KA+CPU_KI+CPU_KL)

/* CPU_DEC36 is true for DEC 36-bit machines in this family. */
#define CPU_DEC36 (CPU_PDP6+CPU_PDP10)









/* COMPILER specification: (prefix with COMPILER_)
 *      Define only one of the following to be 1.
 */

#ifdef __COMPILER_KCC__
#define COMPILER_KCC 1  /* KCC - PDP-10 only, Stanford/SRI */
#else
#define COMPILER_KCC 0
#endif

/* Assign default if none of above are specified */
        /* Nothing here at moment -- anything else is unspecified. */








/* Data Type parameters: (prefix with CENV_)
**      These should eventually be superseded by the new ANSI
**      header files <limits.h> and <float.h>.
*/
#define CENV_MAXCHAR (0777)             /* Max char value */








/* Other parameters: (prefix with CENV_) */

/* PDP-10 Hardware defs (used with #asm) */
#ifndef CENV_DMOVX
#define CENV_DMOVX (CPU_KI+CPU_KL)      /* Has DMOVx instructions */
#endif
#ifndef CENV_ADJSP
#define CENV_ADJSP (CPU_KL)             /* Has ADJSP instruction */
#endif
#ifndef CENV_ADJBP
#define CENV_ADJBP (CPU_KL)             /* Has ADJBP instruction */
#endif
#ifndef CENV_FPIMM
#define CENV_FPIMM (CPU_KA+CPU_KI+CPU_KL) /* Has FP immediate mode */
#endif
#ifndef CENV_DFL_PDP6
#define CENV_DFL_PDP6 (CPU_PDP6)        /* Use PDP-6 long FP format */
#endif
#ifndef CENV_DFL_S
#define CENV_DFL_S (CPU_KA)             /* Use Software double prec fmt */
#endif
#ifndef CENV_DFL_H
#define CENV_DFL_H (CPU_KI+CPU_KL)      /* Use KA10+ hardware double fmt */
#endif
#ifndef CENV_DFL_G
#define CENV_DFL_G 0                    /* Use "G" extended double prec fmt */
#endif
#ifndef CENV_EXADR
#define CENV_EXADR (CPU_KLX)            /* Has extended addressing */
#endif
