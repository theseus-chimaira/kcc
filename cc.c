/*	CC.C - KCC Main program
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.187, 26-May-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.74, 8-Aug-1985
**
**	Original version (c) 1981 K. Chen
*/

#include "ccsite.h"
#include "cc.h"
#include "ccchar.h"
#include <string.h>
#include <stdlib.h>	/* calloc(), EXIT_SUCCESS, EXIT_FAILURE */
#if !KCC_PHASE_CORELIKE
#include <time.h>	/* For clock() to get runtime */
#endif
#if !KCC_PHASE_CORELIKE
#include <sys/types.h>
#include <sys/stat.h>
#endif

#if !HOST_UNIX && !HOST_DAIMOS			// FW KCC-NT
#include <muuo.h>	/* KAR-8/92, needed for set_level(); PPS 4516 */
#endif

/*
 * KAR-8/92, value sent to STLEV$ to return current running level and to
 * return a failure.
 */
#define RET_CUR_LEV	-2
#define STLEV_FAILURE	-2

typedef struct flagent	/* Structure of an entry in flag table */
    {
    char *name;		/* Flag name */
    int *fladdr;		/* Address of runtime flag value */
    INT flval;		/* Value to set it to if user gives flag */
    }
flagent_t;

/* KAR-3/92, took out sys/kccver.h because implemented new way to spec ver */
#include "ccparsecfg-v67f.h"
#include "kcchst.h"	/* For revision history */


/* Exported functions */
/* none */

/* Imported functions */

extern void dbginit(void);				/* CCDBUG */
extern void outpghdr(void);				/* CCOUT */
extern void outstr (char *);				/* CCOUT */
#if !HOST_DAIMOS
extern void savesymtab(SYMBOL *);			/* CCSYM */
#endif
extern SYMBOL *symfidstr(char *);			/* CCSYM */
#if !HOST_DAIMOS
extern int asmb(char *, char *, char *);		/* CCASMB */
extern void runlink(int, int, char **, char *, char *);	/* CCASMB */
#ifdef __COMPILER_KCC__
extern char *execargs(int *, char ***);			/* CCASMB */
#endif
#endif
extern char *fnparse(char *, char *, char *, char *, char *);  /* CCASMB */
extern char *estrcpy(char *, char *);			/* CCASMB */
#if !KCC_PHASE_CPP && !KCC_PHASE_GEN
extern NODE *extdef(void), *tntdef(void);		/* CCDECL */
#endif
#if KCC_PHASE_PARSE
extern void ridlsym(SYMBOL *), vlaclear_v12(void), cleanlabs(void);
extern int kir_write_header(FILE *), kir_write_extdef(FILE *, NODE *),
    kir_write_tentative(FILE *, NODE *), kir_write_globals(FILE *, SYMBOL *),
    kir_write_module_end(FILE *, int);
#endif
#if KCC_PHASE_GEN
extern int kir_prepare_inline_v66m(FILE **, char *), kir_read_next(FILE *, int *, NODE **),
    kir_read_mainflag(void);
extern void kir_free_graph(NODE *), kir_free_module(void);
#define KIR_REC_EXTDEF 1
#define KIR_REC_MODULE_END 7
#endif
extern void syminit(void), ppinit(void), lexinit(void), initpar(void),
	outinit(void), outdone(int),
	ppdefine(int, char **, int, char **), passthru(FILE *),
	gencode(NODE *);
#if KCC_INLINE_SPOOL_V66M
extern void kcc_inline_finish_v32(void);
#endif
#if KCC_PHASE_CPP
extern int ppstream_write(FILE *);
#if defined(KCC_NATIVE_MERGED_V64J)
extern int daimos_parse_relay_v67f;
extern char *daimos_parse_manifest_v67f(void);
extern int daimos_parse_launch_v67f(char *);
static int parse_relay_v67f(int, char **);
#define PARSE_RELAY_V67F daimos_parse_relay_v67f
extern int daimos_driver_active_v64j;
extern FILE *daimos_driver_stream_v64j;
#define main kcpp_main_v64j
#endif
#endif
#ifndef PARSE_RELAY_V67F
#define PARSE_RELAY_V67F 0
#endif
extern void errfopen (char *, char *);			/* CCERR */
extern int fclose (FILE *);
extern char *fnparse(char *, char *, char *, char *, char *);
extern int fnxisrel(char *);

#if DEBUG_KCC		/* 5/91 KCC size */
extern void symdump(SYMBOL *, char *), typedump(void), nodedump(NODE *);
#endif

/* Internal functions */
static void cindfiles(int *, char ***);
#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
static void showcpu(clock_t);
#endif
static void coptimize(char *), cdebug(char *), csidebug(char *),
	ctargmach(char *), ctargcpu(char *, int), cportlev(char *), cwarnlev(char *),
	casmdialect(char *), cverbose(char *), settgcpu(int);

static int cswitch(char *, int *, char ***), cfile(char *),
	files(char *), mainsymp(void);
#if !KCC_PHASE_CORELIKE
static int needcomp(char *, char *);
#endif
static int chkmacname(char *);
static void parcswi(char *, flagent_t *, int);
static char *cmpname(char *, char *);
#if !HOST_UNIX && !HOST_DAIMOS
static int set_level (int level); /* KAR-8/92, support leveled headers PPS 4516 */
#endif

extern char *mlbuf, *mlbptr;		/* mixed listing */
char *savofnam = NULL;			/* KAR-3/92, save -R= name */
#if HOST_DAIMOS && (KCC_PHASE_PARSE || defined(KCC_NATIVE_MERGED_V64J))
static char *daimos_chain_kp1 = NULL;
static char *daimos_chain_out = NULL;
static char *daimos_chain_input = NULL;
static int daimos_chain_noopt;
extern int daimos_exec_kgen(char *, char *, char *, int);
extern void daimos_unlink_path(char *);
#endif
#if !KCC_PHASE_CORELIKE
static void getimestr(char *src_fname);
#endif

#if !KCC_PHASE_CPP
static
char mainname[FNAMESIZE]
/* = {0} */
;	/* Name of module containing "main" */
#endif

static char *savname = NULL;		/* Pointer to desired linked output filename */
static char *drvoutname = NULL;		/* -o compiler-driver output */
static int exactasmout = 0;		/* -S output name is exact */
static int marchexplicit = 0;		/* -march given explicitly */
static int vrbarg = 0;			/* Patch 1 to show args on outmsgs */
#if !KCC_PHASE_CORELIKE
static int sourcebytewidth = 7;		/* FW 2A(47) */
#endif

#if !KCC_PARSE_WORKER_V67F
/*
 * Help Screen (displayed when KCC is invoked without parameters)
 *	- Michael Snyder, CSI, 6/3/90
 */

#if HOST_DAIMOS && KCC_PHASE_PARSE
/* KPARSE consumes a cooked stream, not source or linker arguments. */
static const _char7 *helpscreen =
    "KPARSE [switches] token-file(s)\n"
    "  -R=path  exact KIR output; default module.kir\n"
    "  -n       disable optimization; -O=flags selects optimizers\n"
    "  -P       language profile; -x=flags target; -m=gas dialect\n"
    "  -g=nullptr  null pointer checks; -Nwords stack setting\n"
    "  -w=level warnings; -s messages to stdout; -v=flags verbosity\n"
    "  @file    indirect arguments\n"
    "Use KCC for source compilation; -X=path -Y=path -Z are private chaining options.\n";
#else
static const _char7 *helpscreen = "\
			CompuServe Inc. Columbus, Ohio, 1991\n\n\
Syntax is: cc [switches] file[s]		  * indicates default.\n\
-b[789]   source-file byte width\n\
-c	  compile, assemble, no link	-C	    retain space in preprocess\n\
-Dident	  #define ident			-Dident=str #define ident str\n\
-d=list   mixed listing .mac		-E	    pre-process only, stdout\n\
-g	  link with DDT			-g=debug    source-level debugger\n\
-g=fnprof function profiler		-g=sprof    statement profiler\n\
-Hppn	  ppn for #include <...>	-hppn	    ppn for #include <sys/...>\n\
-Ippn	  ppn for #include \"...\"	-lname	    use library LIBname.REL\n\
-Lppn	  ppn for libraries		-L=option   relay option to LINK\n\
-n	  do no optimizations		-Nxxx	    set stack to xxx words\n\
-o=name   generate name.EXE		-P=kcc	  * allow KCC lang. extensions\n\
-P=base   Kernighan & Ritchie C		-P=carm     Harbison & Steele C\n\
-Pc89      strict ISO C89             -Pc99       strict ISO C99\n\
-Pgnu89     C89 plus GNU/KCC extensions -Pgnu99     C99 plus GNU/KCC extensions\n\
-Pstrict    alias for -Pc89\n\
-p	  link with Bliss profiler	-q	    compile only if changed\n\
-R=<fname> designate .REL, .MAC name    -s          redirect messages to stdout\n\
-S	  compile: don't asm or link	-m=macro    old MACRO-style asm\n\
-Uident     #undef ident\n\
-v	  dump all -v messgs & cmd args	-v=fundef   dump function names\n\
-v=load	  dump link loader commands	-v=nostats  suppress lines/minute\n\
-w=note   suppress [Note] messages	-w=advise   suppress [Advisory] also\n\
-w=warn   suppress [Warning] also	-w, -w=all  suppress all warnings\n\
-x=ch7	  default char size 7 bits	-x=base   portable base CPU.	-x=pdp10  target PDP-10 portable CPU.\n\
-x=pdp6   target PDP-6 CPU.	-x=ki10   target KI-10 CPU.\n\
-x=ka10+its target KA10 ITS variant.\n";
#endif

#if DEBUG_KCC	
static const _char7 *debugscreen = "\n\
-O=parse do parser optimizations	-O=all    * do all optimizations\n\
-O=gen   do code gen optimizations	-O=object   do peephole optimizations\n\
-d=parse dump parse tree file		-d=pho      dump peephole file\n\
-d=sym   dump symbol file		-d=all      dump diagnostic files.";
#endif


/* -r	  registers OFF, only uses 1-5\n\   ;add above for KCC2B(1)
 * -i     includes files only once (at CSI)\n\
 */


int
main (int argc, char **argv)
    {
#if HOST_DAIMOS && KCC_PHASE_CPP && defined(KCC_NATIVE_PHASE_TRACE)
    fprintf(stderr, "kcc-phase: KCPP main\n");
#endif
#if defined(__COMPILER_KCC__) && !HOST_DAIMOS
    extern int JOBERR;
#endif
    int ac;			/* temp copy of argc */
    char **av;			/* temp copy of argv */
    char *nextprog = NULL;	/* Set to program to chain through, if any */
    int toterrs = 0;		/* Total # errors for all files */
    int nfiles = 0;		/* # files to try compiling */
    int asmfiles = 0;		/* # files for which assembly was deferred */

    /* KAR-3/92, changed to use new version number specification */
    /* Set up CSI version number. See kcchst.h */
#if defined(__COMPILER_KCC__) && !HOST_DAIMOS
    _version(REV);
#endif
    ver_str = REV;

    #if defined (__COMPILER_KCC__) && !HOST_DAIMOS
        /* Clear out .JBERR */
    JOBERR = EXIT_SUCCESS;
    #endif

    /* Initialize KCC command switch values.
    ** All are either initially 0, or given default values in CCDATA.
    */
    link = assemble = delete = 1;
#if HOST_UNIX || HOST_DAIMOS
    link = assemble = delete = 0;
#endif
#if KCC_PHASE_CPP
    prepf = !PARSE_RELAY_V67F;
    link = assemble = delete = 0;
#endif

    module_pragma = XF4_call_spill = r_preserve = _reg_count = 0;

#if REGISTER_VARIABLES
    /* set this to "-1" when register variables are implemented */

    use_registers = 0;		/* '-r' switch zeros this */
#endif

    r_minnopreserve = R_MIN_NOPRESERVE;	/* FW 2A(52) default */
    r_maxnopreserve = R_MAX_NOPRESERVE;	/* FW 2A(47) default */

    outmsgs = stderr;		/* '-s' switch to stdout, PPS 4298 */
    insert_all_files = mlist = 0;
    longidents = (asmdialect == ASM_GAS); /* FW 2A(51) */
    settgcpu(tgcpu);
    
    coptimize("all");			/* Turn on all optimizer flags */

    /* Get command line arguments */

    if (argc <= 1)			/* No command line? */
	{
#if defined(__COMPILER_KCC__) && !HOST_DAIMOS
	nextprog = execargs(&argc, &argv);	/* Try getting from RPG/CCL */
#endif
	if (argc > 1)
	    link = 0;			/* Got stuff, so act as if -c given */
	else				/* Sigh, tell user where help lives */
	    {
	    fprintf(stderr, "KCC Version %s", ver_str);
	    fprintf(stderr, "%s", (char *)helpscreen);	/* MVS 9/8/90 */
#if DEBUG_KCC	
	    fprintf(stderr, (void *) debugscreen);
#endif
	    return EXIT_FAILURE;
	    }
	}


    /* Have initial command line; now scan for any indirect files (@file) */
    cindfiles(&argc, &argv);  
#if HOST_DAIMOS && KCC_PHASE_CPP && defined(KCC_NATIVE_PHASE_TRACE)
    fprintf(stderr, "kcc-phase: KCPP arguments ready\n");
#endif
    /* Now have complete command line, report it if desired.
    ** This debugging switch needs to be patched in by hand, because at this
    ** point it cannot have been set yet from the command line!
    */
    if (vrbarg)
	{
	fprintf(outmsgs, "KCC args (%d):", argc);
	for (ac = 0; ac < argc; ++ac)
	    fprintf(outmsgs, " %s", argv[ac] ? argv[ac] : "<null>");
	fprintf(outmsgs,"\n");
	}

    /* Now process command line.  First scan for all switches */
    for (av = argv+1, ac = argc; --ac > 0; ++av)
	if (**av == '-')
	    {
#if HOST_DAIMOS && (KCC_PHASE_CPP || KCC_PHASE_PARSE)
	    /* DAIMOS argv is SIXBIT: command arguments arrive uppercased.
	     * Restore the case-sensitive KCC -x/-m spellings and profile
	     * values before the existing switch parser sees them.  Do NOT
	     * lowercase -D macro names, include paths, or source filenames. */
	    char *sw = *av;
	    char *v;
	#if KCC_PHASE_PARSE
            if (sw[1]=='T') sw[1]='x';
            if (sw[1]=='M') sw[1]='m';
#else
    if (PARSE_RELAY_V67F) {
        if (sw[1]=='T') sw[1]='x';
        if (sw[1]=='M') sw[1]='m';
    } else if (sw[1] == 'X' || sw[1] == 'M')
        sw[1] = (char)(sw[1] + ('a' - 'A'));
#endif
	    if (sw[1] == 'x' || sw[1] == 'm' || sw[1] == 'P')
	        for (v = sw + 2; *v != 0; ++v)
	            if (*v >= 'A' && *v <= 'Z')
	                *v = (char)(*v + ('a' - 'A'));
#endif
	    if (cswitch(*av, &ac, &av))	/* Process a switch */
		*av = NULL;		/* OK to zap it now */
	    }
	else
	    ++nfiles;		/* Assume a filename spec */

#if !HOST_UNIX && !HOST_DAIMOS
		/* KAR-8/92, support for leveled header files; PPS 4516 */

    switch (set_level (RET_CUR_LEV))
	{
	case 5: /* level 5; fall through because we need lev 1 also */
	    if (nhfpaths < MAXINCDIR-1)
		hfpaths[nhfpaths++] = "SSL:[1,175]";
	    else
		jerr("More than %d -H paths", MAXINCDIR);

	    if (nhfpaths < MAXINCDIR-1)
		hfsypaths[nhfsypaths++] = "SSL:[1,165]";
	    else
		jerr("More than %d -h paths", MAXINCDIR);

	case 1: /* level 1 */
	    if (nhfpaths < MAXINCDIR-1)
		hfpaths[nhfpaths++] = "SSL:[1,171]";
	    else
		jerr("More than %d -H paths", MAXINCDIR);

	    if (nhfpaths < MAXINCDIR-1)
		hfsypaths[nhfsypaths++] = "SSL:[1,161]";
	    else
		jerr("More than %d -h paths", MAXINCDIR);

	    break;

	case 0:  /* level 0 system's default header file area */
	default: /* error assume level 0 */
	    break;
	}
#endif /* !HOST_UNIX && !HOST_DAIMOS */

    /* Get the string rep. of the version */
#if !KCC_PHASE_CORELIKE
    if (mlist)
	{
	mlbptr = mlbuf = (char *) calloc (1, MAXMLBUF * sizeof(char));
	mlbuf[0] = '\0';
	if (mlbuf == NULL)
	    {
	    warn("Out of memory for mixed listing");
	    mlist = 0;
	    }
	}
#endif /* !KCC_PHASE_CORELIKE */

    /* Now finalize after all switches scanned.  -o is the hosted spelling
    ** and -O is the native SIXBIT-safe spelling.  For -S the name is exact;
    ** for -c it names the assembler/object basename; while linking it names
    ** the final executable as before.
    */
    if (drvoutname != NULL) {
	if (link)
	    savname = drvoutname;
	else {
	    savofnam = drvoutname;
	    exactasmout = !assemble;
	}
    }

    settgcpu(tgcpu);

#if KCC_PHASE_CPP && defined(KCC_NATIVE_MERGED_V64J)
    if (daimos_driver_active_v64j &&
        (tgcpu!=TGCPU_PDP6 || tgits || asmdialect!=ASM_GAS))
        jerr("Native compilation requires PDP-6/GAS; use KCPP for other token targets");
#endif
    if (nfiles == 0)			/* This sometimes happens */
	jerr("No filenames specified");
	
#if KCC_PHASE_CPP && defined(KCC_NATIVE_MERGED_V64J)
    if (PARSE_RELAY_V67F)
        return nerrors ? EXIT_FAILURE : parse_relay_v67f(argc, argv);
#endif
    /* If no errors, now scan for all filenames, and process them. */
    if ((toterrs += nerrors) == 0)
	for (av = argv+1, ac = argc; --ac > 0; ++av)
	    if (*av && **av != '-')
		{
#if HOST_DAIMOS && KCC_PHASE_CPP && defined(KCC_NATIVE_PHASE_TRACE)
		fprintf(stderr, "kcc-phase: KCPP begin source %s\n", *av);
#endif
		if (cfile(*av) == 0)	/* Compile a file */
		    asmfiles++;		/* Count deferred assemblies */

		nfiles++;
		toterrs += nerrors;
		}

    /* Now see what to invoke next, if any.  Note runlink() never returns. */
    if (toterrs)			/* If any errors, */
	{
	link = 0;			/* never invoke loader. */
	nextprog = NULL;
	}

    if (asmfiles || link || nextprog)
#if !HOST_DAIMOS
	runlink(link,			/* Whether to invoke loader or not */
		argc-1, argv+1,		/* Loader args (.REL files) */
		(savname ? savname	/* Loader arg: output file name */
			 : mainname),
		nextprog);		/* Chained program to invoke next */
#else
	jerr("Native DAIMOS KCC currently supports compile-to-assembly only");
#endif

    return (toterrs ? EXIT_FAILURE : EXIT_SUCCESS);
}


/* CINDFILES() - Scan an argv array for indirect file specs and
**	expand them into a new argv array.
*/

static void
cindfiles (int *aac, char ***aav)
{
    static int dynarr = 0;		/* Set if array was calloced */
    register int i, cnt;
    register char *cp;
    FILE *f;
    char *buf;
    int bufsiz;
#define NINDARGS 500
    int locac;
    char *locav[NINDARGS];

    int ac = *aac;
    char **newav, **avp, **av = *aav;

    /* Scan current array and process any indirect files. */
    for (i = 0; i < ac; ++i)
	if (av[i] && av[i][0] == '@')
	    {
	    if ((f = fopen(&av[i][1], "r")) == NULL)
		{
		errfopen("indirect", av[i]);	/* Couldn't open, tell user */
		av[i] = NULL;
		continue;
		}
	/* Read all of file into a memory block */
	    bufsiz = cnt = 0;
	    buf = cp = NULL;
	    while (!feof(f))
		{
		if (++cnt >= bufsiz)	/* Ensure have room in buffer */
		    {
		    char *nbuf;
		    if ((nbuf = realloc(buf, bufsiz += 128)) == NULL)
			{
			jerr("Out of memory for indirect file \"%s\"", av[i]);
			--cnt;
			break;		/* Leave loop now */
			}
		    cp = (buf = nbuf) + (cnt-1);
		    }
		*cp++ = getc(f);
		}
	    fclose(f);
	    if (cp == NULL)	/* If got nothing, scan for next file */
		{
		av[i] = NULL;
		continue;
		}
	    cp[-1] = '\0';		/* Ensure buffer tied off with null */

	/* Now scan through the buffer to find arguments, dropping NULLs in
	** to split them up, and add pointers to our local array.
	** "cnt" has the # chars in the buffer, including a terminating null.
	*/
	    locac = 0;
	    cp = buf;
	    for (; --cnt > 0; ++cp)
		{
		if (!isgraph(*cp))
		    continue;		/* Ignore whitespace/cntrls */
		if (*cp == '-' && (cnt <= 0 || cp[1] == '\n'))
		    continue;		/* Ignore T20 "line continuation" */
		if (*cp == ';')
		    {
		    while (--cnt > 0 && *++cp != '\n')
			;
		    continue;		/* Ignore ;-commented lines */
		    }
		if (*cp == '!')
		    {
		    while (--cnt > 0 && *++cp != '!' && *cp != '\n')
			;
		    continue;		/* Ignore !-commented phrases/lines */
		    }

	    /* Start scanning over an argument */
		if (locac >= NINDARGS)
		    {
		    jerr("More than %d args in indirect file \"%s\"",
							    NINDARGS, av[i]);
		    break;
		    }
		locav[locac++] = cp;		/* Remember ptr to arg */
		while (--cnt >= 0 && isgraph(*++cp))
		    ;
		if (cnt >= 0)
		    *cp = '\0';			/* Terminate arg with null */
		}

	/* Now combine new args with old args.  New table size is
	** # old args (minus current arg),
	** plus # new args (plus ending null pointer).
	*/
	    if ((newav = (char **)calloc(1, (ac+locac)*sizeof(char *))) == NULL)
		{
		jerr("Out of memory for args of indirect file \"%s\"", av[i]);
		av[i] = NULL;
		continue;
		}
	    avp = newav;
	    for (cnt = 0; cnt < i; ++cnt)		/* Copy already checked args */
		*avp++ = av[cnt];
	    for (cnt = 0; cnt < locac; ++cnt)	/* Copy new args */
		*avp++ = locav[cnt];
	    for (cnt = i+1; cnt < ac; ++cnt)	/* Copy old unchecked args */
		*avp++ = av[cnt];
	    *avp = NULL;		/* Last one always null */
	    ac = (ac - 1) + locac;	/* Old args minus 1, plus new args */
	    if (!dynarr)
		++dynarr;	/* If old not dynamic, say new one is */
	    else
		free((char *)av);	/* else must free up old dynamic array */
	    av = newav;		/* Pointer to new array */
	    --i;			/* Compensate for loop increment */
	    }

    *aac = ac;		/* Return new values (normally the same) */
    *aav = av;
}

/* CSWITCH - Scan argv array for command line switches
**
** Returns 0 if should keep this switch spec around (used for -l).
** Otherwise, OK to zap switch spec, don't need to keep around.
*/

static
int
cswitch (char *s, int *aac, char ***aav)
    {
    char*	t;			/* KAR-3/91, fix bug in -L lib path */

    /* Conventional compiler-driver spellings used by simple Makefiles.
    ** Keep these as a thin interface layer; they map onto existing KCC
    ** semantics and do not imply GCC language or optimizer behavior.
    */
    if (!strcmp(s, "-finstrument-functions") ||
        !strcmp(s, "-FINSTRUMENT-FUNCTIONS")) {
        optinstrument_v66f = 1;
        return 1;
    }
    if (!strcmp(s, "-fno-instrument-functions") ||
        !strcmp(s, "-FNO-INSTRUMENT-FUNCTIONS")) {
        optinstrument_v66f = 0;
        return 1;
    }
    if (!strncmp(s, "-std=", 5)) {
	cportlev(s + 5);
	return 1;
    }
    if (!strncmp(s, "-march=", 7)) {
	ctargcpu(s + 7, 0);
	marchexplicit = 1;
	return 1;
    }
    if (!strncmp(s, "-mcpu=", 6)) {
	ctargcpu(s + 6, 1);
	return 1;
    }
    if (!strcmp(s, "-O0")) {
	coptimize("");
	return 1;
    }
    if (!strcmp(s, "-O1") || !strcmp(s, "-O2")
      || !strcmp(s, "-Os") || !strcmp(s, "-OS")) {
	coptimize("all");
	return 1;
    }
    if (!strcmp(s, "-O")) {
	coptimize("all");
	return 1;
    }
    if (!strncmp(s, "-O=", 3)) {
	coptimize(s + 3);
	return 1;
    }

    while (*++s)
	{
#if KCC_PHASE_CPP && defined(KCC_NATIVE_MERGED_V64J)
        if (PARSE_RELAY_V67F && strchr("bCDEHhiIqU", *s)) {
            jerr("-%c belongs to KCPP in split KCC mode", *s);
            return 1;
        }
#endif
	switch (*s)
	    {
#if DEBUG_KCC		/* 9/91 KCC size */ 
	    case 'a':			/* -a<file>  Set #asm tmp file name */
		asmtfile = ++s;		/*	rest of arg is filename */
		return 1;

	    case 'A':			/* -A<file>  Set asm hdr file name */
		asmhfile = ++s;		/*	rest of arg is filename */
		return 1;

	    case 'O':			/* -O	Optimize (same as -O=all) */

		if (s[1] == '=')	/* -O=<flags>	If extended syntax, */
		    {
		    ++s;
		    coptimize(++s);	/*	go hack rest of arg string. */
		    return 1;
		    }
		else
		    coptimize("all");	/*	Else just turn everything on */

		break;
#endif  /* DEBUG_KCC */

	    case 'b':			/* FW 2A(47) */

#if KCC_PHASE_CORELIKE
		jerr("-b belongs to KCPP in split KCC mode");
		return 1;
#else
		/*
		 * "-b[789]" specifies the desired byte width of source files.
		 */

		sourcebytewidth = atoi (++s);

		if ((sourcebytewidth < 7) || (sourcebytewidth > 9))
		    jwarn ("source-file byte width %d out of range, defaulting to 7 bits", sourcebytewidth);

		return 1;
#endif

	    case 'c':			/* -c	Compile only */
		link = 0;		/*	Don't run linking loader */
		break;

	    case 'C':			/* -C	Pass on comments during -E */
#if KCC_PHASE_CORELIKE
		jerr("-C belongs to KCPP in split KCC mode");
#else
		keepcmts = 1;		/*	pass comments thru to stdout */
#endif
		break;

	    case 'd':			/* -d	Debug (same as -d=all) */

		if (s[1] == '=')	/* -d=<flags>	If extended syntax, */
		    {
		    ++s;
		    cdebug(++s);	/*	go hack rest of arg string. */
		    return 1;
		    }
		else
		    cdebug("all");	/*	Else just turn everything on */

		break;

	    case 'D':			/* -D<ident>   Define a macro */

#if KCC_PHASE_CORELIKE
		jerr("-D belongs to KCPP in split KCC mode");
		return 1;
#else
		if (!chkmacname(s))	/* -D<ident>=<def> */
		    return 1;

		if (npredef < MAXPREDEF)
		    predefs[npredef++] = ++s;	/* rest of arg is def string */
		else
		    jerr("More than %d predefined macros", MAXPREDEF);

		return 1;			/* so don't use as switches */
#endif

	    case 'E':			/* -E	Run through preproc. only */
#if KCC_PHASE_CORELIKE
		jerr("-E belongs to KCPP in split KCC mode");
		return 1;
#else
		prepf = 1;
		delete = assemble = link = 0;

		break;
#endif

	    case 'g':			/* -g   Debugging:   */

		if (s[1] == '=')	/* -g=[ddt,debug,fnprof,sprof,bprof] */
		    {
		    ++s;
		    csidebug(++s);	/* go parse rest of arg string */
		    ldddtf = 1;		/* do load DDT in any case */
		    return 1;
		    }
		else			/* -g all by itself */
		    ldddtf = 1;		/* added 09/15/89 by MVS: link DDT */

		break;

	    case 'H':			/* -H<path> Specify #include <> path */

#if KCC_PHASE_CORELIKE
		jerr("-H belongs to KCPP in split KCC mode");
		return 1;
#else
		if (nhfpaths < MAXINCDIR-1)
		    hfpaths[nhfpaths++] = ++s;	/* Remember the search path */
		else
		    jerr("More than %d -H paths", MAXINCDIR);

		return 1;
#endif

	    case 'h':			/* -h<path> Specify <sys/ > path */

#if KCC_PHASE_CORELIKE
		jerr("-h belongs to KCPP in split KCC mode");
		return 1;
#else
		if (nhfsypaths < MAXINCDIR-1)
		    hfsypaths[nhfsypaths++] = ++s; /* Remember search path */
		else
		    jerr("More than %d -h paths", MAXINCDIR);

		return 1;
#endif

	    case 'i':			/* -i #incs all files only once each */
#if KCC_PHASE_CORELIKE
		jerr("-i belongs to KCPP in split KCC mode");
#else
		insert_all_files = (char) ~0; // FW KCC-NT
#endif
		return 1;

	    case 'I':			/* -I<path> or -I <path>: both include forms */

#if KCC_PHASE_CORELIKE
		jerr("-I belongs to KCPP in split KCC mode");
		return 1;
#else
		if (s[1] != '\0')
		    t = ++s;
		else {
		    **aav = NULL;
		    ++(*aav);
		    if (--(*aac) <= 0 || (t = **aav) == NULL) {
			jerr("No pathname arg for -I");
			return 1;
		    }
		}
		if (nincpaths < MAXINCDIR-1 && nhfpaths < MAXINCDIR-1) {
		    incpaths[nincpaths++] = t;
		    hfpaths[nhfpaths++] = t;
		} else
		    jerr("More than %d -I paths", MAXINCDIR);

		return 1;
#endif

	    case 'k':			/* FW 2A(51) */
		longidents = 1;
		break;

	    case 'l':			/* -lxxx Loader: Search library */
		return 0;		/* Just skip over this switch */

	    case 'L':			/* -L<path> Specify library path */
					/* -L=<string> Specify LINK cmds */
		if (s[1] == '=')
		    return 0;		/* Just skip over -L= for now */

		libpath = ++s;		/* Set library path */
		t = (char *) calloc(1, (strlen(libpath) + 9));

		if (t == NULL)
		    jerr("Out of memory for -L= library path\n");

		estrcpy(estrcpy(t, libpath), "LIB+.REL");
		libpath = t;
		return 1;

	    case 'm':			/* -m=<dialect> Assembler output dialect */
		if (s[1] == '=')
		    {
		    ++s;
		    casmdialect(++s);
		    return 1;
		    }
		else
		    jerr("No assembler dialect arg for -m");
		break;

	    case 'n':			/* -n	No optimize */
		coptimize("");		/*	Turn off all optimizations */
		break;			/*	just as if -O= given. */

	    case 'N':			/* -Nxx specify Runtime Stack Size */
		stksz = atoi(++s);
		return 1;

	    case 'o':			/* -o FILE: conventional driver output */
		if (s[1] == '=')
		    drvoutname = s + 2;
		else {
		    **aav = NULL;
		    ++(*aav);
		    if (--(*aac) <= 0 || (drvoutname = **aav) == NULL)
			jerr("No filename arg for -o");
		}
		return 1;

	    case 'P':			/* -Pfoo or -P=foo portability level */

		if (s[1] == '=')
		    cportlev(s + 2);
		else if (s[1] != '\0')
		    cportlev(s + 1);
		else
		    cportlev("");
		return 1;

	    case 'p':			/* -p   Bliss Profiler (link locals)*/
#if HOST_DAIMOS
		jerr("BLISS profiling is not available in native DAIMOS KCC");
#else
		csidebug("bprof");	/* changed 9/8/90 MVS */
#endif
		break;

	    case 'q':			/* -q	Conditional compilation */
#if KCC_PHASE_CORELIKE
		jerr("-q belongs to KCPP in split KCC mode");
#else
		condccf = 1;
#endif
		break;

	    case 'R':			/* -R=<filename> .REL file */

		if (s[1] == '=')
		    s += 2;		/* -R <filename> Permit old syntax */
		else
		    {
		    **aav = NULL;	/* Flush this arg */
		    ++(*aav);		/* Point to next one */

		    if ((--(*aac) <= 0) || ((s = **aav) == 0))
			jerr ("No filename arg for -R");
		    }

		savofnam = s;
		return 1;

	    case 'r':

#if REGISTER_VARIABLES
		use_registers = 0;
#else					/* Fixed GCC-compatible C ABI */
		{
		int n = atoi (++s);

		if (n != R_MAX_NOPRESERVE)
		    jerr ("-r%d changes the fixed GCC C ABI; only -r%d is supported",
			  n, R_MAX_NOPRESERVE);
		r_maxnopreserve = R_MAX_NOPRESERVE;
		}
#endif

		return 1;

	    case 's':
		outmsgs = stdout;
		break;

	    case 'S':			/* -S   Do not delete asm source */
		delete = 0;
		link = assemble = 0;	/* don't link or assemble either */
		break;

	    case 'U':			/* -U<ident>   Undefine macro */

#if KCC_PHASE_CORELIKE
		jerr("-U belongs to KCPP in split KCC mode");
		return 1;
#else
		if (!chkmacname(s))	/*	Check out identifier syntax */
		    return 1;

		if (npreundef < MAXPREDEF)
		    preundefs[npreundef++] = ++s;
		else
		    jerr("More than %d -U macro undefinitions", MAXPREDEF);

		return 1;
#endif

#if HOST_DAIMOS && (KCC_PHASE_PARSE || defined(KCC_NATIVE_MERGED_V64J))
	    case 'X':			/* internal: KGEN KPCODE output */
#if KCC_PHASE_CPP
        if (!PARSE_RELAY_V67F) {
            jerr("Unknown switch: -%c", *s);
            return 1;
        }
#endif
		if (s[1] == '=' && s[2] != '\0') {
		    daimos_chain_kp1 = s + 2;
		    return 1;
		}
		jerr("No KPCODE pathname for native KPARSE continuation");
		return 1;
	    case 'Y':			/* internal: final assembly output */
#if KCC_PHASE_CPP
        if (!PARSE_RELAY_V67F) {
            jerr("Unknown switch: -%c", *s);
            return 1;
        }
#endif
		if (s[1] == '=' && s[2] != '\0') {
		    daimos_chain_out = s + 2;
		    return 1;
		}
		jerr("No final pathname for native KPARSE continuation");
		return 1;
	    case 'Z':			/* internal: disable KGEN optimization */
#if KCC_PHASE_CPP
        if (!PARSE_RELAY_V67F) {
            jerr("Unknown switch: -%c", *s);
            return 1;
        }
#endif
		daimos_chain_noopt = 1;
                coptimize("");
		return 1;
#endif

	    case 'v':			/* -v  Verbosity level (same as -v=) */

		if (s[1] == '=')	/* -v=<flags>	If extended syntax, */
		    {
		    ++s;
		    cverbose(++s);	/*	go hack rest of arg string. */
		    return(1);
		    }
		else
		    cverbose("all");	/*	Else just use basic level */

		break;

	    case 'w':			/* -w   Suppress warning messages */

		if (s[1] == '=')	/* -w=<flags>	If extended syntax, */
		    {
		    ++s;
		    cwarnlev(++s);	/*	go hack rest of arg string. */
		    return(1);
		    }

		if (isdigit(s[1]))
		    wrnlev = toint(*++s);
		else
		    cwarnlev("all");	/*	Else just use basic level */

		break;

	    case 'x':			/* -x=<flags> Cross-compilation sws */

		if (s[1] == '=')	/*	If extended syntax, */
		    {
		    ++s;
		    ctargmach(++s);	/*	go hack rest of arg string. */
		    return 1;
		    }

		jerr("Syntax for -x is \"-x=flag\"");
		return 1;

	    default:
		jerr("Unknown switch: \"-%c\"", *s);
		return 1;
	    }
	}

    return 1;
    }

/*
 * Command switch auxiliary routines.
 *
 * The standard way for extending KCC switch capabilities is by using
 * parcswi() to implement the following keyword-based syntax, as exemplified by
 * the -O switch:
 *		-O=<flag>+<flag>+<flag>...
 *	The flags are handled in the order given; all are cleared
 * at the start.  Using a '-' instead of '+' as the separator will cause
 * the next flag to be turned OFF instead of ON.  Either the flag name
 * "all" or just the switch "-O" will cause all flags to be turned on.
 *	The handling of flag keywords is governed by a table of "flagent"
 * structures.
 */


/*
 * PARCSWI - Parse an extended-style command switch.
 *	A NULL name entry marks end of table.
 *	An entry with a NULL flag address is the special "all" indicator.
 *
 *	ftab points to array of flagents. 
 *	resetf is true if want all flags cleared initially.
 */

static
void
parcswi (char *s, flagent_t *ftab, int resetf)
    {
    int onoff, c, i;
    char *cp;


    /* First turn off all flags */
    if (resetf)
	for (i = 0; ftab[i].name; ++i)
	    if (ftab[i].fladdr)
		*(ftab[i].fladdr) = 0;

    while ((c = *s) != '\0')
	{
	onoff = 1;			/* First do separator */
	if (c == '-')
	    {
	    onoff = 0;
	    ++s;
	    }
	else if (c == '+')
	    ++s;

	/* Look up switch in table */
	for (i = 0; (cp = ftab[i].name) != NULL; i++)
	    {
	    cp = cmpname(s, cp);
	    if (*cp == '\0' || *cp == '+' || *cp == '-')
		break;
	    }
	if (cp)		/* Found one? */
	    {
	    s = cp;
	    if (ftab[i].fladdr)			/* Single flag */
		*(ftab[i].fladdr) = (onoff ? (int)ftab[i].flval : 0);
	    else
		for (i = 0; ftab[i].name; ++i)	/* Hack "all" */
		    if (ftab[i].fladdr)
			*(ftab[i].fladdr) = (onoff ? (int)ftab[i].flval : 0);
	    }
	else		/* Nope, error.  Find end of flag name */
	    {
	    for (cp = s; *cp && *cp != '+' && *cp != '-'; ++cp)
		;
	    c = *cp;			/* Remember last char */
	    *cp = '\0';			/* and temporarily zap it */
	    /* Give user error message */
		{
		flagent_t *ftab2 = ftab;
		char emsg[1000];	/* Lots of room for temp string */
		char *cp = emsg;

		for (; ftab2->name; ++ftab2) /* Build string of flag names */
		    *cp++ = ' ', cp = estrcpy(cp, ftab2->name);
		jerr("Unknown flag \"%s\" (choices are:%s)", s, emsg);
		}
	    s = cp;			/* Restore zapped char */
	    *s = c;			/* And carry on from that point */
	    }
	}
    }

/*
 * CMPNAME - String comparison, returns pointer to first non-matching char
 */

static
char *
cmpname (char* str, char* tst)
    {
    if (*str == *tst)
	{
	while (*++str == *++tst)
	    {
	    if (*str == 0)
		break;
	    }
	}

    return str;
    }

/*
 * CHKMACNAME - Verify syntax for -D and -U macro names.
 */

static
int
chkmacname (char* s)
    {
    char *cp = s;
    int typ = *s;	/* 'D' or 'U' */


    if (!iscsymf(*++cp))
	{
	jerr("Bad syntax for -%c macro name: \"%s\"", typ, cp);
	return 0;
	}
    while (iscsym(*++cp))
	;		/* Skip over ident name */
    if (*cp  && (typ == 'U' || (*cp != '=')))
	{
	jerr("Bad syntax for -%c macro name: \"%s\"", typ, s+1);
	return 0;
	}
    return 1;
}

/* COPTIMIZE - Set -O optimization switches
**	Flags are used to provide finer degrees of control over the
** optimization process instead of just turning everything on or
** off; this makes debugging easier.
*/
static flagent_t copttab[] = {
	{"all",	NULL,	   0},	/* First element is special */
	{"parse", &optpar,  1},	/* Parse tree optimization */
	{"gen",	&optgen,   1},	/* Code generator optimizations */
	{"object", &optobj, 1},	/* Object code (peephole) optimizations */
	{NULL,	NULL,	0}					// FW KCC-NT
};

static void
coptimize(char * s)
{
    parcswi(s, copttab, 1);	/* Reset switches and parse */
}

/* CDEBUG - Set -d debug switches.
**	This is exactly like COPTIMIZE only the switches here are for
** controlling what sorts of debug checks or output are produced.
**	The syntax is:
**		-d=<flag>+<flag>+<flag>...
**	The flags are handled in the order given; all are cleared
** at the start.  Using a '-' instead of '+' as the separator will cause
** the next flag to be turned OFF instead of ON.  Either the flag name
** "all" or just the switch "-d" will cause all flags to be turned on.
*/
static flagent_t cdebtab[] = {
/* FW 2A(42) SPR9986 07-Dec-92 moved "all" entry outside #if conditional */
	{"all",	NULL,     0},	/* First element is special */
#if DEBUG_KCC		/* 5/91 KCC size */
	"parse", &debpar, 1,	/* Parse tree output */
	"gen",	&debgen,  1,	/* Code generator output */
	"pho",	&debpho,  1,	/* Peephole optimizer output */
	"sym",	&debsym,  1,	/* Symbol table output */
#endif
#if !KCC_PHASE_CORELIKE
	{"list", &mlist,   1},    /* CSI Mixed Listing generation-KAR */
#endif
	{NULL,	NULL,	0}					// FW KCC-NT
};

static void
cdebug(char * s)
{
#if KCC_PHASE_CPP && defined(KCC_NATIVE_MERGED_V64J)
    if (PARSE_RELAY_V67F) {
        static flagent_t parse_debug[] = {{"all",NULL,0},{NULL,NULL,0}};
        parcswi(s, parse_debug, 1);
        return;
    }
#endif
    parcswi(s, cdebtab, 1);	/* Reset switches and parse */
}

/* CSIDEBUG - Set CSI -g runtime debugging switches
**	Similar to COPTIMIZE or CDEBUG; the switches here control
** runtime user code debugging (where CDEBUG is mainly for compiler
** debugging).  Although this function will handle the same syntax
** as COPTIMIZE or CDEBUG (-g=<flag>+<flag>+...), the currently
** implemented options would not make sense in combinations.  No
** "all" option is provided.  The options are:
**	-g		same as -g=ddt 
**	-g=ddt		link in the DDT object level debugger 
**	-g=debug	create code for and link in source debugger
**	-g=bprof	create code for and link in bliss profiler
**	-g=sprof	create code for and link in statement profiler
**	-g=fnprof	create code for and link in function profiler
**	-g=nullptr	add hooks for NULL poionter detection
**	-g=fndbg	add hooks for function-level debugging only
**
** -- added 9/8/90, MVS at CompuServe, for source debugging
*/
/* FW 2A(42) PPS4575 09-Dec-92 added "fndbg" keyword */

static
flagent_t csidebtab[] =
    {
#if !HOST_DAIMOS
    {"ddt",	&ldddtf,    1},	/* link in DDT object debugger */
    {"debug", 	&debcsi,    KCC_DBG_SDBG}, /* use KCC Source Level Debugger */
    {"bprof",  	&profbliss, 1},	/* use Benny Jones' Bliss Profiler */
    {"sprof",  	&debcsi,    KCC_DBG_SPRF}, /* use KCC Statement Profiler */
    {"fnprof", 	&debcsi,    KCC_DBG_FPRF}, /* use KCC Function Profiler */
#endif
    {"nullptr",	&debcsi,    KCC_DBG_NULL}, /* use null pointer detection */
#if !HOST_DAIMOS
    {"fndbg",  	&debcsi,    KCC_DBG_FDBG}, /* KCCDBG function-level only */
#endif
    {NULL, 	NULL,	    0}				// FW KCC-NT
    };

static void
csidebug (char *s)
    {
    parcswi (s, csidebtab, 1);	/* reset switches and parse */
    }

/* CWARNLEV - Set -w warning message suppression switches.
**	Same syntax as for -O and -d.  -w alone is same as "all".
*/
static flagent_t cwlevtab[] = {
	{"all",	&wrnlev, WLEV_ALL},	/* Suppress everything */
	{"note",	&wrnlev, WLEV_NOTE},	/* Suppress notes */
	{"advise", &wrnlev, WLEV_ADVISE},	/* Suppress notes & advice */
	{"warn",	&wrnlev, WLEV_WARN},	/* Suppress n & a & warnings */
	{NULL,	NULL,	0}					// FW KCC-NT
};

static void
cwarnlev(char * s)
{
    parcswi(s, cwlevtab, 1);	/* Reset switches and parse */
}

/* CTARGMACH - Set -x cross-compilation switches.
**	Same syntax as for -O and -d.
**	There is no "all" and no flags are reset.  -x alone does nothing.
** Note that the value for the CPU type switches is not 1, so that
** we can distinguish between a default setting (1) and a switch setting (2).
*/
static int tgarch_dummy;

static flagent_t ctgmtab[] = {
	{"ch7",	&tgcsize, 7},		/* Size of chars, in bits */
	{"base",	&tgcpu, TGCPU_PDP6},	/* DAIMOS portable base: PDP-6-safe code */
	{"pdp10",&tgcpu, TGCPU_KA},	/* DAIMOS PDP-10 portable: KA-safe code */
	{"pdp6",	&tgcpu, TGCPU_PDP6},	/* DEC PDP-6 */
	{"166",	&tgcpu, TGCPU_PDP6},
	{"ka",	&tgcpu, TGCPU_KA},	/* DEC KA-10 */
	{"ka10",	&tgcpu, TGCPU_KA},
	{"ki",	&tgcpu, TGCPU_KI},	/* DEC KI-10 */
	{"ki10",	&tgcpu, TGCPU_KI},
	{"ks",	&tgcpu, TGCPU_KS},	/* DEC KS-10 / KL-10A */
	{"ks10",	&tgcpu, TGCPU_KS},
	{"kl",	&tgcpu, TGCPU_KL0},	/* DEC KL-10B section 0 */
	{"kl0",	&tgcpu, TGCPU_KL0},
	{"kl10",	&tgcpu, TGCPU_KL0},
	{"klx",	&tgcpu, TGCPU_KLX},	/* DEC KL-10B non-zero section */
	{"its",	&tgits, 1},		/* ITS CPU/environment variant */
	{NULL,	NULL,	0}					// FW KCC-NT
};

static flagent_t ctgarchtab[] = {
	{"ch7",	&tgarch_dummy, 1},
	{"base",	&tgarch, TGARCH_BASE},
	{"pdp10",&tgarch, TGARCH_PDP10},
	{"pdp6",	&tgarch, TGARCH_PDP6},
	{"166",	&tgarch, TGARCH_PDP6},
	{"ka",	&tgarch, TGARCH_KA},
	{"ka10",	&tgarch, TGARCH_KA},
	{"ki",	&tgarch, TGARCH_KI},
	{"ki10",	&tgarch, TGARCH_KI},
	{"ks",	&tgarch, TGARCH_KS},
	{"ks10",	&tgarch, TGARCH_KS},
	{"kl",	&tgarch, TGARCH_KL0},
	{"kl0",	&tgarch, TGARCH_KL0},
	{"kl10",	&tgarch, TGARCH_KL0},
	{"klx",	&tgarch, TGARCH_KLX},
	{"its",	&tgarch_dummy, 1},
	{NULL,	NULL,	0}
};

static void
ctargmach(char * s)
{
    parcswi(s, ctgmtab, 0);		/* Don't reset switches; parse */
    parcswi(s, ctgarchtab, 0);	/* Record exact requested profile. */
    tgcpw = TGSIZ_WORD/tgcsize;		/* Ensure right vars set if charsize */
    tgcmask = (1<<tgcsize)-1;		/* was specified. */

    if (tgits && !(tgcpu == TGCPU_KA || tgcpu == TGCPU_KS
		    || tgcpu == TGCPU_KL0 || tgcpu == TGCPU_KLX))
	jerr("ITS target variant requires KA10, KS10, or KL10");
#ifndef MULTI_SECTION
    if (tgarch == TGARCH_KLX || tgcpu == TGCPU_KLX)
	jerr("KL10 non-zero-section target requires MULTI_SECTION compiler build");
#endif
    settgcpu(tgcpu);
}

/* CTARGCPU - Parse -march= and -mcpu= CPU names.
** -march selects the permitted instruction-set profile.  -mcpu is a tuning
** hint; until KCC has a distinct tuning model it affects code generation only
** when no explicit -march was supplied.
*/
static void
ctargcpu(char *s, int tune)
{
    int i, cpu = 0, arch = 0;

    for (i = 0; ctgmtab[i].name != NULL; ++i)
	if (ctgmtab[i].fladdr == &tgcpu && !strcmp(s, ctgmtab[i].name)) {
	    cpu = (int)ctgmtab[i].flval;
	    break;
	}
    for (i = 0; ctgarchtab[i].name != NULL; ++i)
	if (ctgarchtab[i].fladdr == &tgarch && !strcmp(s, ctgarchtab[i].name)) {
	    arch = (int)ctgarchtab[i].flval;
	    break;
	}
    if (cpu == 0 || arch == 0) {
	jerr("Unknown CPU target \"%s\"", s);
	return;
    }
    if (!tune || !marchexplicit) {
	tgcpu = cpu;
	tgarch = arch;
	settgcpu(tgcpu);
	}
}

static void
settgcpu(int cpu)
{
#if KCC_PHASE_PARSE
    /* KIR carries the CPU selection, not backend instruction flags. */
    if (cpu <= 0)
        tgcpu = TGCPU_KL0;
#else
    tgmachuse.fltr = 1;		/* KA floating hardware is assumed present. */
    tgmachuse.fpimm = 1;	/* KA and later have FP immediate mode. */
    switch (cpu) {
    case TGCPU_PDP6:
	tgmachuse.dmovx = 0;
	tgmachuse.adjsp = 0;
	tgmachuse.adjbp = 0;
	tgmachuse.fltr = 0;
	tgmachuse.fpimm = 0;
#if defined(__COMPILER_KCC__) && HOST_DAIMOS
        tgmachuse.mapdbl = 0;   /* Native compiler uses canonical D format. */
#else
        tgmachuse.mapdbl = -1;
#endif
	break;

    case TGCPU_KA:
	tgmachuse.dmovx = 0;
	tgmachuse.adjsp = 0;
	tgmachuse.adjbp = 0;
	tgmachuse.fltr = 0;
#if defined(__COMPILER_KCC__) && HOST_DAIMOS
        tgmachuse.mapdbl = 0;   /* Portable D format, not KA long float. */
#elif defined(__COMPILER_KCC__)
	tgmachuse.mapdbl = 1;	/* Historical native KCC format. */
#else
	tgmachuse.mapdbl = -1;	/* Host constants still need PDP-10 mapping. */
#endif
	break;

    case TGCPU_KI:
	tgmachuse.dmovx = 1;
	tgmachuse.adjsp = 0;
	tgmachuse.adjbp = 0;
#ifndef __COMPILER_KCC__
	tgmachuse.mapdbl = -1;
#else
	tgmachuse.mapdbl = 0;
#endif
	break;

    case TGCPU_KS:
    case TGCPU_KL0:
    case TGCPU_KLX:
    default:
	if (cpu <= 0)
	    tgcpu = TGCPU_KL0;
	tgmachuse.dmovx = 1;
	tgmachuse.adjsp = 1;
	tgmachuse.adjbp = 1;
#ifndef __COMPILER_KCC__
	tgmachuse.mapdbl = -1;
#else
	tgmachuse.mapdbl = 0;
#endif
	break;
    }
#endif
}

/* CASMDIALECT - Set assembler output dialect.
**	Same keyword syntax as for -O and -d.
*/
static flagent_t casmtab[] = {
	{"gas",	&asmdialect, ASM_GAS},	/* GNU as style */
#if !HOST_DAIMOS
	{"macro", &asmdialect, ASM_MACRO}, /* DEC MACRO/FAIL style */
#endif
	{NULL,	NULL,	0}
};

static void
casmdialect(char *s)
{
    parcswi(s, casmtab, 1);
    longidents = (asmdialect == ASM_GAS);
}

/* CPORTLEV - Set -P portability level switches.
**	Same syntax as for -O and -d.
**	There is no "all".  -P alone resets everything.
*/
static flagent_t cplevtab[] = {
	{"kcc",	&clevkcc, 1},		/* Enable KCC extensions to C     */
	{"base",	&clevel, CLEV_BASE},	/* Allow only very portable code  */
	{"carm",	&clevel, CLEV_CARM},	/* Allow full CARM implementation */
	{"ansi",	&clevel, CLEV_ANSI},	/* Parse CARM+ANSI implementation */
	{"stdc",	&clevel, CLEV_STDC},	/* Parse full ANSI implementation */
	{"strict", &clevel, CLEV_STRICT}, /* Unforgiving ANSI ("pedantic")  */
	{"nocpp", &clevnocpp, 1},         /* FW 2A(45) defeat C++ comments  */
	{NULL,	NULL,	0}					// FW KCC-NT
};

static void
cportlev(char *s)
{
    /* The explicit standard profiles are two-dimensional: standard version
    ** and extension policy.  Keep the historical flag parser intact for old
    ** command lines such as -P=stdc+kcc. */
    if (!strcmp(s, "c89") || !strcmp(s, "strict")) {
	clevel = CLEV_STRICT;
	clevkcc = 0;
	clevnocpp = 1;
	cstdmode = CSTD_C89;
	return;
    }
    if (!strcmp(s, "c99")) {
	clevel = CLEV_STRICT;
	clevkcc = 0;
	clevnocpp = 0;
	cstdmode = CSTD_C99;
	return;
    }
    if (!strcmp(s, "gnu89")) {
	clevel = CLEV_STDC;
	clevkcc = 1;
	clevnocpp = 0;
	cstdmode = CSTD_C89;
	return;
    }
    if (!strcmp(s, "gnu99")) {
	clevel = CLEV_STDC;
	clevkcc = 1;
	clevnocpp = 0;
	cstdmode = CSTD_C99;
	return;
    }
    cstdmode = CSTD_LEGACY;
    parcswi(s, cplevtab, 1);
}

/* CVERBOSE - Set -v verboseness switches.
**	Same syntax as for -O etc.
**	-v alone is same as "all".
*/
static flagent_t cverbtab[] = {
	{"all",	NULL,     0},	/* First element is special */
	{"fundef", &vrbfun, 1},		/* Print function names as we go */
	{"nostats", &vrbsta, 1},		/* Don't print statistics at end */
	{"args", &vrbarg,   1},		/* Print KCC command line args */
	{"load",	&vrbld,    1},		/* Print linking loader commands */
	{NULL,	NULL,0}						// FW KCC-NT
};

static void
cverbose(char * s)
{
    parcswi(s, cverbtab, 1);	/* Reset switches and parse */
}

#endif /* !KCC_PARSE_WORKER_V67F */

/* CFILE(filename) - Compile or otherwise process a file.
**   Return value indicates whether file was assembled:
**	-2 No assembly attempted (may or may not be error).
**	-1 Assembly failed.
**	 0 Assembly deferred, must call runasmlnk() later.
**	+1 Assembled into .REL file.
*/

static
int
cfile (char *arg)
    {
#if !KCC_PHASE_CPP
    int		mainflg;		/* Set if module contains "main" */
#endif
    int		asmdflg = -2;		/* Set to result of assembly attempt */
#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
    clock_t	startime = (clock_t)0;
#endif
#if !KCC_PHASE_CPP
    int		save_fline;
    int		save_tline;
#endif


#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
    if (!vrbsta)
	startime = clock();		/* Mark cpu time */
#endif

    /* 11/91 added nwarns */

    nerrors = nwarns = err_waiting = 0;	/* KAR  added err_waiting init */

    if (!files(arg))			/* If couldn't open or file is .REL, */
	return asmdflg;			/* just return. */

#if !KCC_PHASE_CORELIKE
    if (mlist)				/* set up output file with page hdr */
	{
	opage = 0;
	outpghdr();
	}
#endif

#if !KCC_PHASE_CPP
module_loop:
    save_fline = fline;
    save_tline = tline;
#endif

    if (!prepf && !vrbsta)
	{
	fprintf (outmsgs, "KCC: %s\n", (module_pragma) ? title : inpfmodule);

	if (outmsgs == stdout)
	    fprintf (stderr, "KCC: %s\n",
	    	    (module_pragma) ? title : inpfmodule);
	}

    syminit ();				/* Set up symbol tables */
#if KCC_PHASE_GEN
    {
    NODE *n;
    int kind;

    if (kir_prepare_inline_v66m(&in, inpfname) != 0)
	{
	jerr("Invalid KIR input stream");
        kir_free_module();
	if (in) fclose(in);
	fclose(out);
	return asmdflg;
	}
    outinit();
    for (;;) {
	if (kir_read_next(in, &kind, &n) != 0) {
	    jerr("Invalid or truncated KIR input stream");
	    break;
	}
	if (kind == KIR_REC_EXTDEF) {
	    nodeinit();
	    gencode(n);
	    {
	        extern void kpcode_scope_end_v64s(void);
	        kpcode_scope_end_v64s();
	    }
	    kir_free_graph(n);
	    continue;
	}
	if (kind == KIR_REC_MODULE_END) {
	    mainflg = kir_read_mainflag();

	    outdone(mainflg);
	    break;
	}
	jerr("Unexpected KIR record kind %d", kind);
	break;
    }
    kir_free_module();
    fclose(in);
    fclose(out);
    return asmdflg;
    }
#else
    ppinit ();				/* Initialize the input preprocessor */
#if !KCC_PHASE_CORELIKE
    ppdefine (npreundef,preundefs,	/*  then can do initial -U undefs */
	     npredef, predefs);		/*   and initial -D definitions */
#endif

#if KCC_PHASE_CPP
    /*
     * Split native KCPP stops at the cooked preprocessor-token boundary.
     * Diagnostics stay on stderr/outmsgs.  An explicit -o names the binary
     * KPTB stream directly; stdout remains the hosted/test fallback.
     */
    {
    FILE *ppout = stdout;
    char *ppname = drvoutname != NULL ? drvoutname : savofnam;
    if (ppname != NULL) {
        ppout = fopen(ppname, "wb");
        if (ppout == NULL)
            jerr("Could not create KCC preprocessor token stream %s",
                ppname);
    }
#if defined(KCC_NATIVE_MERGED_V64J)
    if (daimos_driver_active_v64j && ppout!=stdout)
        daimos_driver_stream_v64j=ppout;
#endif
    if (ppout && ppstream_write(ppout) != 0)
        jerr("Could not write KCC preprocessor token stream");
    if (ppout && ppout != stdout) {
        if (fclose(ppout)==EOF)
            jerr("Could not flush KCC preprocessor token stream");
    }
#if defined(KCC_NATIVE_MERGED_V64J)
    daimos_driver_stream_v64j=NULL;
#endif
    }
    fclose(in);
    return -2;
#else
    if (module_pragma)
	{
	fline = save_fline;		/* ppinit() reset fline */
	tline = save_tline;
	module_pragma = 0;
	lexinit ();
	module_pragma = 1;
	}
    else
	lexinit ();			/* Initialize the input lexer */

    initpar ();				/* Initialize the input parser */

    dbginit ();				/* Initialize src debugger output */

#if !KCC_PHASE_CORELIKE
    if (prepf)				/* If only preprocessor output (-E) */
	{
	passthru (stdout);		/*   send it through specially */
	fclose (in);			/*   and then close input */

#if DEBUG_KCC				/* 5/91 KCC size */
	if (debsym)
	    {
	    symdump (minsym->Snext, "external"); /* symbol table dump */
	    typedump ();
	    fclose (fsym);
	    }
#endif
    }
    else
#endif
					/* Normal compilation processing */
	{
	NODE*	    n;

#if KCC_PHASE_PARSE
	extern void bindopt(NODE *);
	if (kir_write_header(out) != 0)
	    {
	    jerr("Could not write KIR header");
	    fclose(in);
	    fclose(out);
	    return asmdflg;
	    }

	if (eof)
	    {
	    if (clevel >= CLEV_STRICT)
		error("File must contain at least one external definition");
	    else
		warn("Null source file");
	    }

    while (!eof && token != T_EOF)
	    {
	    savelits = 0;
	    nodeinit();
	    curfn = NULL;
	    n = extdef();
	    if (optgen)
		bindopt(n);
	    if (kir_write_extdef(out, n) != 0)
		{
		jerr("Could not write KIR external definition");
		break;
		}
            /* Serialization ends the function's ownership of local
            ** symbols and VLA metadata, just as integrated gencode does.
            ** All parser label references have now been written. */
            if (n && n->Nop == N_FUNCTION) {
                vlaclear_v12();
                ridlsym((SYMBOL *)NULL);
                cleanlabs();
            }
	    }

	if (!module_pragma)
	    {
	    fclose(in);
	    curfn = NULL;
	    fline = 0;
	    }

	while ((n = tntdef()) != NULL)
	    {
	    if (kir_write_tentative(out, n) != 0)
		{
		jerr("Could not write KIR tentative definition");
		break;
		}
	    nodeinit();
	    }

	mainflg = mainsymp();
	if (kir_write_globals(out, symbol) != 0
	  || kir_write_module_end(out, mainflg) != 0)
	    jerr("Could not finish KIR module");
	if (fclose(out) == EOF)
	    jerr("Could not flush KIR output");
#if HOST_DAIMOS
	if (daimos_chain_kp1 != NULL && daimos_chain_out != NULL &&
	    savofnam != NULL) {
	    int chainrc;

	    if (daimos_chain_input != NULL)
		daimos_unlink_path(daimos_chain_input);
	    if (nerrors == 0) {
		chainrc = daimos_exec_kgen(savofnam, daimos_chain_kp1,
		    daimos_chain_out, !daimos_chain_noopt);
		daimos_unlink_path(savofnam);
		daimos_unlink_path(daimos_chain_kp1);
		exit(chainrc);
	    }
	    daimos_unlink_path(savofnam);
	    daimos_unlink_path(daimos_chain_kp1);
	}
#endif
	return asmdflg;
#else

	/* if (module_pragma) outinit() puts title in *.mac outpreamble()*/

	outinit ();			/* Initialize assembler code output */
	module_pragma = 0;

	if (eof)
	    {
	    if (clevel >= CLEV_STRICT)
		error ("File must contain at least one external definition");
	    else
		warn ("Null source file");
	    }

	while (!eof && token != T_EOF)	/* Process each external definition */
	    {
	    savelits = 0;		/* Reset string literal pool */
	    nodeinit ();		/* Reset parse-tree node table */
	    curfn = NULL;		/* Not in any function */
	    n = extdef ();		/* parse one external definition */
					/* 2/92 may turn on module_pragma */
#if DEBUG_KCC				/* 5/91 KCC size */
	    if (debpar)
		nodedump (n);		/* Dump parse tree if debugging */
#endif

	    gencode (n);		/* Call code generator on parse tree */
	    }

	if (!module_pragma)
	    {
	    fclose (in);		/* Done with input stream, close it. */
	    curfn = NULL;		/* Not in any function */
	    fline = 0;			/* Avoid context on errs after this */
	    }

	while ((n = tntdef ()) != NULL)	/* Output remaining tentative defs */
	    {
#if DEBUG_KCC				/* 5/91 KCC size */
	    if (debpar)
		nodedump (n);
#endif

	    gencode (n);
	    nodeinit ();		/* Reset node table after each */
	    }

	if ((mainflg = mainsymp ()) != 0) /* Is "main" defined in module? */
	    estrcpy (mainname, inpfmodule); /* Yes, save module name! */

	switch (abs (debcsi))
	    {
#if !HOST_DAIMOS
	    case KCC_DBG_SDBG :
	    case KCC_DBG_FDBG :
		savesymtab (minsym->Snext); /* generate debug symtab */
		break;
#endif


	    default:
		break;
	    }

#if KCC_INLINE_SPOOL_V66M
	kcc_inline_finish_v32();
#endif
        {
            extern void ginitdone_v64q(void);
            ginitdone_v64q();
        }
	outdone (mainflg);		/* Output assembler postamble stuff */

	if (module_pragma)
	    goto module_loop;

	fclose (out);			/* and close assembler output file. */

#if DEBUG_KCC				/* 5/91 KCC size */
	if (debsym)
	    {
	    symdump (minsym->Snext, "external"); /* symbol table dump */
	    typedump ();
	    fclose (fsym);
	    }

	if (debpar)
	    fclose (fdeb);		/* Close parse tree debug file */

	if (debpho)
	    fclose (fpho);		/* Close peephole debug file */
#endif

	if (!nerrors && assemble)
#if !HOST_DAIMOS
	    asmdflg = asmb ((savofnam ? savofnam : inpfmodule),
		(char *) NULL, outfname); /* and this. */
#else
	    jerr("Native DAIMOS KCC cannot invoke DAS yet");
#endif

	if ((delete && asmdflg != 0) && (!mlist))
	    remove (outfname);

#endif /* !KCC_PHASE_PARSE */
	}

    if (outmsgs == stdout)
	fprintf (outmsgs, "%% KCC - %d warning%s detected\n", nwarns,
		 nwarns == 1 ? "" : "s" );

    if (nwarns)				/* Report warnings */
	fprintf (stderr, "%% KCC - %d warning%s detected\n", nwarns,
		 nwarns == 1 ? "" : "s" );

    if (nerrors)			/* Report errors */
	jmsg ("%d error%s detected", nerrors, nerrors == 1 ? "" : "s" );
    else
#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
    if (!vrbsta)
	showcpu (startime);		/* or say how much cpu we used */
#endif

    return asmdflg;			/* Return assembly result */
#endif /* !KCC_PHASE_CPP */
#endif /* !KCC_PHASE_GEN */
    }

/* Auxiliary - returns true if main() was defined in this module */

static
int
mainsymp (void)
{
    SYMBOL*	s;


    return ((s = symfidstr ("main")) != NULL && s->Sclass == SC_EXTDEF);
    }

/*
 * FILES - parse a filename argument and set up I/O streams.
 *
 *	Note that "prefname" is set up here, but not opened.
 * This is because we may not need to use it; the call to
 * "makprefile()" will do so if necessary.
 */

static
int
files (char *fname)
    {
#if KCC_PARSE_WORKER_V67F
    daimos_chain_input = fname;
    strcpy(inpfname, fname);
    in = fopen(fname, "rb");
    if (!in) { errfopen("token input", fname); return 0; }
    out = fopen(outfname, "wb");
    if (!out) { errfopen("output", outfname); fclose(in); return 0; }
    return 1;
#else
    char*	cp;
#if !KCC_PHASE_PARSE
    int		cextf;
    char	cname[FNAMESIZE];	/* Name of .C source file */
#if !KCC_PHASE_CORELIKE
    char	rname[FNAMESIZE];	/* Name of .REL binary file */
#endif
#endif
    char	ext[FNAMESIZE];		/* Temp to hold parsed extension */

#if HOST_DAIMOS && KCC_PHASE_PARSE
    daimos_chain_input = fname;
#endif

    /*
     * All filename components and the reconstructed source name use the
     * historical fixed FNAMESIZE representation.  Reject an unrepresentable
     * path before fnparse()/estrcpy() can overrun those buffers.
     */
    if (strlen(fname) >= FNAMESIZE)
	{
	jerr("Filename too long (maximum %d characters): %s",
		FNAMESIZE - 1, fname);
	return 0;
	}

    /*
    ** Parse filename into its various pieces, mainly to get module name.
    ** As a special case, it will work to specify a device (logical) name
    ** with no filename, e.g. you can say
    **        @CC FOO:
    ** where FOO: => <DIR>NAME.C, and the module name will be FOO.
    */

#if HOST_DAIMOS && KCC_PHASE_CPP && defined(KCC_NATIVE_PHASE_TRACE)
    fprintf(stderr, "kcc-phase: KCPP before fnparse\n");
#endif
    if ((cp = fnparse (fname, inpfdir, inpfmodule, ext, inpfsuf)) != NULL)
	{
	jerr ("Bad filename arg (%s): \"%s\"", cp, fname);	/* Ugh */
	return 0;			/* and don't try to compile */
	}
#if HOST_DAIMOS && KCC_PHASE_CPP && defined(KCC_NATIVE_PHASE_TRACE)
    fprintf(stderr, "kcc-phase: KCPP after fnparse\n");
#endif

    if (fnxisrel(ext))	/* .obj for DOS */
	return 0;

#if !KCC_PHASE_PARSE
    /* Check for .C or .H extensions.  "cextf" is set if we have it. */

    cextf = (ext[0] == '.'
	     && (toupper(ext[1]) == 'C' || toupper(ext[1]) == 'H') && !ext[2]);

    /* Now compose source filename with ".C" appended if necessary */

    if (cextf)
	estrcpy (cname, fname);	/* Found .C, just copy filename */
    else
	{
	if (strlen(inpfdir) + strlen(inpfmodule) + strlen(inpfsuf) + 2
	    >= FNAMESIZE)
	    {
	    jerr("Source filename too long after adding .c: %s", fname);
	    return 0;
	    }
	estrcpy (estrcpy (estrcpy (estrcpy (cname,	/* Rebuild filename */
		inpfdir), inpfmodule), ".c"), inpfsuf);
	}
#endif

#if !KCC_PHASE_CORELIKE
    if (mlist)
	{
	int	    i;


	for (i = 0; cname[i] != '\0'; i++)
	    dspfname[i] = toupper(cname[i]);

	dspfname[i] = '\0';
	getimestr(cname);
	}
#endif

    /*
     * If the -q conditional compile flag was
     * set, we assume that we are to check the .C and .REL extensions of
     * this file to determine whether compilation is necessary.
     */

#if !KCC_PHASE_CORELIKE
    if (condccf)
	{
	estrcpy (estrcpy (rname, inpfmodule), ".rel");	/* Make the .REL filename */

	if (!needcomp (cname, rname))
	    return 0;		/* Doesn't need to be compiled! */
	}
#endif

    /*
     * Now that we've figured out what the name of the file is, we can try
     * to open it.  First we try the filename as given, and if that doesn't
     * work (most likely because no .C was specified) then we try the
     * one we constructed by adding .C.
     */

    estrcpy (inpfname, fname);		/* Try filename as given */

#if KCC_PHASE_CORELIKE
    in = fopen(inpfname, "rb");
#elif HOST_UNIX || HOST_DAIMOS	/* native/host ANSI fopen */
    in = fopen (inpfname, "rb");
#else
    switch (sourcebytewidth)		/* FW 2A(47) */
	{
	case 8 :
	    in = fopen (inpfname, "r8");
	    break;

	case 9 :
	    in = fopen (inpfname, "r9");
	    break;

	default :
	    in = fopen (inpfname, "r");
	    break;
	}
#endif
    
#if HOST_DAIMOS && KCC_PHASE_CPP && defined(KCC_NATIVE_PHASE_TRACE)
    fprintf(stderr, "kcc-phase: KCPP first fopen returned\n");
#endif
    if (in == NULL)
	{
#if KCC_PHASE_CORELIKE
	errfopen("token input", inpfname);
	return 0;
#else
	estrcpy (inpfname, cname);	/* then constructed filename */

#if HOST_UNIX || HOST_DAIMOS	/* native/host ANSI fopen */
	in = fopen (inpfname, "rb");
#else
	switch (sourcebytewidth)	/* FW 2A(47) */
	    {
	    case 8 :
		in = fopen (inpfname, "r8");
		break;

	    case 9 :
		in = fopen (inpfname, "r9");
		break;

	    default :
		in = fopen (inpfname, "r");
		break;
	    }
#endif

	if (in == NULL)
	    {
	    errfopen("input", inpfname);
	    return 0;
	    }
#endif
	}

#if DEBUG_KCC		/* 5/91 KCC size */
    /* Compose symbol table dump output filename, if desired */

    if (debsym)
	{
	estrcpy (estrcpy (symfname, inpfmodule), ".cym");

	if ((fsym = fopen(symfname, "w")) == NULL)
	    {
	    errfopen("symbol table", symfname);
	    return 0;
	    }
	}
#endif

    /* If we are only doing pre-processing, then no other filenames are
    ** needed, and we can return now.
    */
    if (prepf)
	return 1;

    /*
    ** The output file is merely ".mac" etc concatenated to the stripped
    ** filename we calculated above, in the current directory.
    */

#if KCC_PHASE_PARSE
    cp = ".kir";
#elif KCC_PHASE_GEN
    cp = ".kp1";
#else
    cp = (asmdialect == ASM_GAS) ? ".s" : ".mac";
#endif

#if KCC_PHASE_PARSE
    /* Split KPARSE uses -R= as an exact KIR path.  The native phase driver
    ** owns temporary-name construction; appending another .kir here both
    ** disagrees with the next phase and needlessly allocates heap. */
    if (savofnam != NULL)
	estrcpy(outfname, savofnam);
    else
	estrcpy(estrcpy(outfname, inpfmodule), cp);
#else
    if (savofnam != NULL && exactasmout)
	estrcpy(outfname, savofnam);
    else if (savofnam != NULL)
	{
	char *tfnam, *ptr;

	tfnam = (char *) calloc (strlen (savofnam) + 1, sizeof(char));
	if (tfnam == NULL)
	    jerr("Out of memory for .REL filenames\n");
	estrcpy (tfnam, savofnam);
	/* Only a dot in the final pathname component denotes an extension.
	** The historical strchr() spelling treated the dot in a Unix ../
	** prefix (or a dotted directory) as the output extension and could
	** therefore collapse -R=../dir/name to the file ".s".  Use the
	** last dot, and ignore it when it precedes the last path separator.
	*/
	{
	char *sep = strrchr(tfnam, '/');
	ptr = strrchr(tfnam, '.');
	if (ptr != NULL && sep != NULL && ptr < sep)
	    ptr = NULL;
	}

	if (ptr == NULL)
	    estrcpy (estrcpy (outfname, savofnam), cp);
	else
	    {
	    *ptr = '\0';
	    estrcpy (estrcpy (outfname, tfnam), cp);
	    }

	free (tfnam);
	}
    else
	estrcpy (estrcpy (outfname, inpfmodule), cp); /* Compose output filename */
#endif

    if ((out = fopen(outfname,
#if KCC_PHASE_PARSE || KCC_PHASE_GEN
                     "wb"
#else
                     "w"
#endif
                     )) == NULL)
	{
	errfopen("output", outfname);
	return 0;
	}

    /* Now open various other debugging output files */

#if !KCC_PHASE_PARSE || DEBUG_KCC
    if (debpar)		/* debugging output goes here */
	{
	estrcpy (estrcpy (debfname, inpfmodule), ".deb");
	if ((fdeb = fopen(debfname, "w")) == NULL)
	    {
	    errfopen("parser debugging output", debfname);
	    return 0;
	    }
	}

#endif

#if DEBUG_KCC		/* 5/91 KCC size */
    if (debpho)		/* Peephole debugging output goes here */
	{
	estrcpy (estrcpy (phofname, inpfmodule), ".pho");
	if ((fpho = fopen(phofname, "w")) == NULL)
	    {
	    errfopen("peephole debugging output", phofname);
	    return 0;
	    }
	}
#endif

    return 1;
#endif
}

/*
 * NEEDCOMP - Auxiliary for above.
 *	Takes source and binary filenames, returns TRUE if
 *	source needs compiling (is newer than binary).
 */

#if !KCC_PHASE_CORELIKE
#if HOST_UNIX || HOST_DAIMOS	/* use ANSI stat() */
#define stats stat	/* just use stat() */
#else
extern
int	    stats (char *source_fname, struct stat* statb);
#endif



static
int
needcomp (char* src, char* rel)
    {
    struct
    stat	sbuf,
		rbuf;


    if (stats(src, &sbuf) < 0)
	return 1;
			/* No source?? Try compiling anyway */
    if (stats(rel, &rbuf) < 0)
	return 1;			/* No .REL, so must compile */

    return (sbuf.st_mtime > rbuf.st_mtime);	/* Compare last mod times */
    }

/*
 * GETIMESTR - Builds time strings for mixed listing --KAR 8/90
 */

static
void
getimestr (char* src_fname)
    {
    time_t	curtime;
    time_t*	ctptr = &curtime;
    char*	tptr;
    struct
    stat	sbuf;


    stats (src_fname, &sbuf);
    curtime = time (NULL);
    tptr = ctime (ctptr);
    estrcpy (comptime, tptr);

#if 0
    tptr = ctime(&sbuf.st_mtime);
    estrcpy (creatime, tptr);
#endif

    comptime[strcspn(comptime, "\n")] = '\0';
    creatime[strcspn(creatime, "\n")] = '\0';
    }
#endif /* !KCC_PHASE_CORELIKE */

/*
 *      show how much cpu we used
 */

#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
static
void
showcpu (clock_t otim)
    {
    float	secs;


    secs = (float) (clock() - otim) / CLOCKS_PER_SEC;	/* Find # secs used */

    if (outmsgs == stdout)	/* 8/91 -s  PPS 4298 */
	fprintf (outmsgs, "Processed %d lines in %.2f CPU seconds "
		 "(%" INT_DFMT " lines/min)\n", (int) tline, secs,
		 (INT)((tline*60.0)/secs));

    fprintf (stderr,"Processed %d lines in %.2f CPU seconds (%" INT_DFMT " lines/min)\n",
	     (int) tline, secs, (INT)((tline*60.0)/secs));
    }
#endif

#if !HOST_UNIX && !HOST_DAIMOS
/*
 * KAR-8/92, added to check the current level KCC is running on
 * and use the leveled header file directories. (PPS 4516)
 */

static
int
set_level (int level)
    {
    long    ac = level;
    long    ret_val;


    asm("\tSEARCH CSISYM\n");

    if (ICSIUUO_ACVAL("STLEV$", ac, ret_val))
	return (int) ret_val;
    else
	return STLEV_FAILURE;
    }
#endif

#if KCC_PHASE_CPP && defined(KCC_NATIVE_MERGED_V64J)
static int
config_path_v67f(FILE *fp, const char *path)
{
    unsigned n = path ? strlen(path) : 0;
    if (n >= FNAMESIZE || fputc(n, fp) == EOF) return -1;
    while (n--)
        if (fputc((unsigned char)*path++, fp) == EOF) return -1;
    return 0;
}

static int
config_begin_v67f(FILE *fp)
{
    if (fputs(PARSE_CONFIG_MAGIC_V67F, fp) == EOF) return -1;
#define CFG_WRITE(v, max) if (fputc(v, fp) == EOF) return -1;
    PARSE_CONFIG_FIELDS_V67F(CFG_WRITE)
#undef CFG_WRITE
    return fputc(outmsgs == stdout, fp) == EOF ||
        fputc(daimos_chain_noopt, fp) == EOF ||
        config_path_v67f(fp, daimos_chain_kp1) ||
        config_path_v67f(fp, daimos_chain_out) ? -1 : 0;
}

static int
config_record_v67f(FILE *fp, char *source, char *output)
{
    char ext[FNAMESIZE];
    char *why;
    if (strlen(source) >= FNAMESIZE) return -1;
    why = fnparse(source, inpfdir, inpfmodule, ext, inpfsuf);
    if (why) { jerr("Bad filename arg (%s): %s", why, source); return -1; }
    if (fnxisrel(ext)) return 0;
    if (!output) {
        if (strlen(inpfmodule)+4 >= FNAMESIZE) return -1;
        estrcpy(estrcpy(outfname, inpfmodule), ".kir");
        output = outfname;
    }
    return config_path_v67f(fp, source) || config_path_v67f(fp, inpfmodule)
        || config_path_v67f(fp, output) ? -1 : 0;
}

static int
config_finish_v67f(FILE *fp, char *name, int failed)
{
    if (fputc(0, fp) == EOF) failed = 1;
    if (fclose(fp) == EOF) failed = 1;
    if (failed) { jerr("Could not write parser launch configuration"); return 1; }
    return daimos_parse_launch_v67f(name);
}

static int
parse_relay_v67f(int argc, char **argv)
{
    char *name = daimos_parse_manifest_v67f();
    FILE *fp = fopen(name, "wb");
    int i, failed;
    if (!fp) { errfopen("parser launch configuration", name); return 1; }
    failed = config_begin_v67f(fp);
    for (i=1; !failed && i<argc; ++i)
        if (argv[i] && *argv[i] != '-') {
            failed = config_record_v67f(fp, argv[i], savofnam);
            if (daimos_chain_kp1 && daimos_chain_out && !failed)
                break;
        }
    return config_finish_v67f(fp, name, failed);
}

/* The frontend has already normalized the source's options. */
int
kcc_parse_one_v67f(char *source, char *output, char *kp, char *final, int optimize)
{
    char *name = daimos_parse_manifest_v67f();
    FILE *fp = fopen(name, "wb");
    int failed;
    if (!fp) { errfopen("parser launch configuration", name); return 1; }
    daimos_chain_kp1 = kp;
    daimos_chain_out = final;
    daimos_chain_noopt = !optimize;
    optpar = optgen = optobj = optimize;
    failed = config_begin_v67f(fp) || config_record_v67f(fp, source, output);
    return config_finish_v67f(fp, name, failed);
}
#endif

#if KCC_PARSE_WORKER_V67F
extern int daimos_exec_image(char *, char **, unsigned);
static FILE *parse_manifest_v67f;
static char *parse_manifest_name_v67f;

void
kparse_cleanup_v67f(void)
{
    if (parse_manifest_v67f) fclose(parse_manifest_v67f);
    parse_manifest_v67f = NULL;
    if (parse_manifest_name_v67f) daimos_unlink_path(parse_manifest_name_v67f);
    parse_manifest_name_v67f = NULL;
}

static int
config_read_path_v67f(FILE *fp, char *dst)
{
    int n = getc(fp), i, c;
    if (n < 0 || n >= FNAMESIZE) return -1;
    for (i=0; i<n; ++i) {
        c = getc(fp);
        if (c <= 0 || c > 0377) return -1;
        dst[i] = c;
    }
    dst[n] = 0;
    return n;
}

static int
config_read_v67f(FILE *fp)
{
    const char *p;
    int v;
    for (p=PARSE_CONFIG_MAGIC_V67F; *p; ++p)
        if (getc(fp) != *p) return -1;
#define CFG_READ(f, max) v=getc(fp); if(v<0 || v>(max)) return -1; f=v;
    PARSE_CONFIG_FIELDS_V67F(CFG_READ)
#undef CFG_READ
    if ((cstdmode!=0 && cstdmode!=CSTD_C89 && cstdmode!=CSTD_C99)
        || (tgcsize!=7 && tgcsize!=9) || !tgcpu) return -1;
    v=getc(fp); if(v<0 || v>1) return -1;
    outmsgs = v ? stdout : stderr;
    v=getc(fp); if(v<0 || v>1) return -1;
    daimos_chain_noopt = v;
    tgcpw = TGSIZ_WORD/tgcsize;
    tgcmask = (1<<tgcsize)-1;
    return 0;
}

int
main(int argc, char **argv)
{
    filename source, kp, final;
    int n, errors = 0, chained;
    outmsgs = stderr;
    if (argc != 2 || strncmp(argv[1], "-J=", 3)) {
        /* argv[0] identifies relay mode without consuming an argument. */
        argv[0] = "KPARSE";
        return daimos_exec_image("/OPTION/BASE/EXEC/KCC", argv, argc);
    }
    /* Only the private scratch namespace may be consumed and unlinked. */
#ifdef __COMPILER_KCC__
    {
        const char *p = argv[1]+3;
        int i;
        if (strncmp(p, "/SCRATCH/KCC", 12) || strlen(p) != 22)
            return 126;
        for (i=12; i<18; ++i)
            if (p[i]<'0' || p[i]>'7') return 126;
        if (strcmp(p+18, ".CFG")) return 126;
    }
#endif
    parse_manifest_name_v67f = argv[1]+3;
    parse_manifest_v67f = fopen(parse_manifest_name_v67f, "rb");
    if (!parse_manifest_v67f) {
        errfopen("parser launch configuration", parse_manifest_name_v67f);
        return 1;
    }
    if (config_read_v67f(parse_manifest_v67f) ||
        config_read_path_v67f(parse_manifest_v67f,kp)<0 ||
        config_read_path_v67f(parse_manifest_v67f,final)<0)
        goto corrupt;
    if (*kp) daimos_chain_kp1 = kp;
    if (*final) daimos_chain_out = final;
    chained = *kp && *final;
    r_minnopreserve = R_MIN_NOPRESERVE;
    r_maxnopreserve = R_MAX_NOPRESERVE;
    while ((n=config_read_path_v67f(parse_manifest_v67f, source))>0) {
        if (config_read_path_v67f(parse_manifest_v67f,inpfmodule)<=0 ||
            config_read_path_v67f(parse_manifest_v67f,outfname)<=0)
            goto corrupt;
        if (chained) {
            if (getc(parse_manifest_v67f)!=0) goto corrupt;
            kparse_cleanup_v67f();
            savofnam=outfname;
        }
        cfile(source);
        errors += nerrors;
        if (chained) return errors != 0;
    }
    if (n<0) goto corrupt;
    kparse_cleanup_v67f();
    return errors != 0;
corrupt:
    kparse_cleanup_v67f();
    jerr("Invalid parser launch configuration");
    return 1;
}
#endif
