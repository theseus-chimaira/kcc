/*
 * Native KCC/KCPP front end. Preprocess in the current image, then
 * replace it with KPARSE. KCPP (or KCC -KPT) selects standalone
 * token output without entering the continuation chain.
 */
#include <stdio.h>
#include <string.h>

#include "u.h"

#define KDRV_REC_WORDS      18U
#define KDRV_ARG_MAX        SYS_RUN_ARG_MAX
#define KDRV_BLOCK_WORDS \
    (SYS_EXEC_V1_FIXED_WORDS + KDRV_REC_WORDS + \
     KDRV_ARG_MAX * KDRV_REC_WORDS)

/* Keep the launch block off the small native stack. */
static kword_t kdrv_launch_block[KDRV_BLOCK_WORDS];
static char kparse_path[] = "/OPTION/BASE/LIBEXEC/KCC/KPARSE";
static char kpt[40], kir[40], kp2[40];
int daimos_driver_active_v64j;
FILE *daimos_driver_stream_v64j;
extern int kcpp_main_v64j(int, char **);

static int
pack_record(kword_t *dst, unsigned int *used, char *text)
{
    kword_t rec[KDRV_REC_WORDS];
    unsigned int words;
    unsigned int i;

    if (u_s6_pack(rec, KDRV_REC_WORDS, text) != 0)
        return -1;
    words = 1U + ((unsigned int)rec[0] + 5U) / 6U;
    if (*used > KDRV_BLOCK_WORDS - words)
        return -1;
    for (i = 0U; i < words; ++i)
        dst[(*used)++] = rec[i];
    return 0;
}

static int
exec_child(char *path, char **argv, unsigned int argc)
{
    kword_t *block = kdrv_launch_block;
    struct sys_exec_v1 *exec;
    unsigned int used;
    unsigned int i;

    if (argc == 0U || argc > KDRV_ARG_MAX)
        return 126;
    used = SYS_EXEC_V1_FIXED_WORDS;
    if (pack_record(block, &used, path) != 0)
        return 126;
    for (i = 0U; i < argc; ++i)
        if (pack_record(block, &used, argv[i]) != 0)
            return 126;
    exec = (struct sys_exec_v1 *)block;
    exec->version_words = SYS_RUN_HEADER(SYS_EXEC_VERSION_1, used);
    exec->argc = (kword_t)argc;
    exec->envc = 0UL;
    i = (unsigned int)dsys_exec(exec);
    return 126;
}

static void
append_octal(char *dst, unsigned int *pos, unsigned int value)
{
    unsigned int shift;
    unsigned int digit;

    for (shift = 15U; ; shift -= 3U) {
        digit = (value >> shift) & 07U;
        dst[(*pos)++] = (char)('0' + digit);
        if (shift == 0U)
            break;
    }
}

static void
temp_name(char *dst, char *suffix)
{
    unsigned int pos;
    unsigned int i;

    /* Compiler IR is cold serialized data, often several thousand words.
     * Keep it on the secondary D6FS drum scratch set instead of charging
     * scarce physical core to MEMFS or churning the root filesystem.  Each
     * consumed phase file is unlinked by the continuation chain. */
    strcpy(dst, "/SCRATCH/KCC");
    pos = (unsigned int)strlen(dst);
    append_octal(dst, &pos, (unsigned int)dsys_getpid() & 077777U);
    for (i = 0U; suffix[i] != 0; ++i)
        dst[pos++] = suffix[i];
    dst[pos] = 0;
}

static int
phase_arg(char *dst, unsigned int cap, int option, char *path)
{
    unsigned int n;

    n = (unsigned int)strlen(path);
    if (cap < n + 4U)
        return -1;
    dst[0] = '-';
    dst[1] = (char)option;
    dst[2] = '=';
    strcpy(dst + 3, path);
    return 0;
}

static void
remove_file(char *name)
{
    kword_t path[U_PATH_WORDS];

    if (u_s6_pack(path, U_PATH_WORDS, name) == 0)
        (void)dsys_unlink(path);
}

/* Fatal lexer exits also use this cleanup hook. Standalone KCPP
 * never owns temporary paths, and its requested output is untouched. */
void
daimos_driver_cleanup_v64j(void)
{
    if (!daimos_driver_active_v64j) return;
    if (daimos_driver_stream_v64j) {
        fclose(daimos_driver_stream_v64j);
        daimos_driver_stream_v64j = NULL;
    }
    remove_file(kpt);
    remove_file(kir);
    remove_file(kp2);
    daimos_driver_active_v64j = 0;
}

static int
compile_one(char *source, char *output, int optimize,
    char **cpp_options, unsigned int cpp_option_count)
{
    char kptarg[44], kirarg[44], kp2chain[44];
    char outchain[SYS_RUN_ARG_MAX_CHARS + 1U];
    char target[] = "-X=PDP6";
    char *av[KDRV_ARG_MAX + 1U];
    unsigned int i, n, shared = 0;
    int rc;

    /* Only these preprocessor switches also affect the typed parser.
     * Reserve argv space before touching any scratch files. */
    for (i=0;i<cpp_option_count;++i)
        if (strchr("PxXmMfF",cpp_options[i][1])) ++shared;
    if (cpp_option_count+4U>KDRV_ARG_MAX ||
        shared+6U+(optimize ? 0U : 1U)>KDRV_ARG_MAX)
        return 2;

    temp_name(kpt, ".KPT");
    temp_name(kir, ".KIR");
    temp_name(kp2, ".KP2");
    if (phase_arg(kptarg, sizeof(kptarg), 'R', kpt) ||
        phase_arg(kirarg, sizeof(kirarg), 'R', kir) ||
        phase_arg(kp2chain, sizeof(kp2chain), 'X', kp2) ||
        phase_arg(outchain, sizeof(outchain), 'Y', output))
        return 126;

    daimos_driver_active_v64j=1;
    remove_file(kpt);
    remove_file(kir);
    remove_file(kp2);
    av[0]="KCPP";
    av[1]=kptarg;
    av[2]=target;
    for (i=0;i<cpp_option_count;++i) av[i+3U]=cpp_options[i];
    av[cpp_option_count+3U]=source;
    av[cpp_option_count+4U]=NULL;
#ifdef KCC_NATIVE_PHASE_TRACE
    fprintf(stderr,"kcc-phase: enter in-process KCPP\n");
#endif
    rc=kcpp_main_v64j((int)(cpp_option_count+4U),av);
    if (rc) goto done;

    /* KCPP can rewrite its argv vector and normalize the switch text.
     * The original option pointers remain valid. KPARSE's private -T
     * denotes a target switch; -X remains the continuation pathname. */
    n=0;
    av[n++]="KPARSE";
    av[n++]=kirarg;
    av[n++]=kp2chain;
    av[n++]=outchain;
    av[n++]="-T=PDP6";
    for (i=0;i<cpp_option_count;++i) {
        char *p=cpp_options[i];
        if (p[1]=='x' || p[1]=='X') p[1]='T';
        if (strchr("PTmMfF",p[1])) av[n++]=p;
    }
    if (!optimize) av[n++]="-Z";
    av[n++]=kpt;
    rc=exec_child(kparse_path,av,n);
done:
    daimos_driver_cleanup_v64j();
    return rc;
}

int
main(int argc, char **argv)
{
    char *source;
    char *output;
    char *cpp_options[KDRV_ARG_MAX - 3U];
    unsigned int cpp_option_count;
    int optimize;
    int i;

    /* DAIMOS supplies the invocation name as argv[0]. Also expose
     * an explicit mode for callers using the public executable path. */
    if (argc>0 && argv[0]) {
        char *name=strrchr(argv[0],'/');
        name=name ? name+1 : argv[0];
        if (!strcmp(name,"KCPP") || !strcmp(name,"kcpp"))
            return kcpp_main_v64j(argc,argv);
    }
    if (argc>1 && !strcmp(argv[1],"-KPT"))
        return kcpp_main_v64j(argc-1,argv+1);

    source = 0;
    output = 0;
    optimize = 1;
    cpp_option_count = 0U;
    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-N") || !strcmp(argv[i], "-n")) {
            optimize = 0;
        } else if (!strcmp(argv[i], "-S")) {
            /* Compile-to-assembly is the native bootstrap's first complete
             * contract.  It is also the path used to rebuild KCC itself. */
        } else if ((!strcmp(argv[i], "-o") || !strcmp(argv[i], "-O") ||
            !strcmp(argv[i], "-R")) &&
            i + 1 < argc) {
            output = argv[++i];
        } else if (!strncmp(argv[i], "-D", 2) ||
            !strncmp(argv[i], "-I", 2) ||
            !strncmp(argv[i], "-H", 2) ||
            !strncmp(argv[i], "-P", 2) ||
            !strncmp(argv[i], "-x", 2) ||
            !strncmp(argv[i], "-X", 2) ||
            !strncmp(argv[i], "-m", 2) ||
            !strncmp(argv[i], "-M", 2) ||
            !strcmp(argv[i], "-finstrument-functions") ||
            !strcmp(argv[i], "-fno-instrument-functions") ||
            !strcmp(argv[i], "-FINSTRUMENT-FUNCTIONS") ||
            !strcmp(argv[i], "-FNO-INSTRUMENT-FUNCTIONS")) {
            if (cpp_option_count >= KDRV_ARG_MAX - 3U) {
                fprintf(stderr, "kcc: too many preprocessor options\n");
                return 2;
            }
            cpp_options[cpp_option_count++] = argv[i];
        } else if (source == 0) {
            source = argv[i];
        } else {
            fprintf(stderr, "usage: kcc [-N] -S [-o output.s] source.c\n");
            return 2;
        }
    }
    if (source == 0) {
        fprintf(stderr, "usage: kcc [-N] -S [-o output.s] source.c\n");
        return 2;
    }
    if (output == 0)
        output = "/TEMP/KCCOUT.S";
    return compile_one(source, output, optimize,
        cpp_options, cpp_option_count);
}
