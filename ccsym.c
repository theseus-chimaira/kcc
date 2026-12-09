/*	CCSYM.C - Symbol table management (type table too)
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.165, 9-Mar-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.39, 8-Aug-1985
**
**	Original version (C) 1981  K. Chen
*/

#include "cc.h"
#include "ccvla.h"
#include "ccchar.h"
#include <stdlib.h>	/* calloc, realloc, free */
#include <string.h>
#include "ccucnid-v66t.h"

#if !KCC_PHASE_GEN && !KCC_PHASE_OPT
#include "ccescape-v64e.h"
#include "ccucn-ranges-v66t.h"

/* Extended names alone have auxiliary storage. Full canonical keys are
** interned, not hashed into an identity. The serial is local to this
** translation and is never permitted to escape as external linkage. */
struct ucn_name_v66t {
    struct ucn_name_v66t *next;
    char key[16];
    char full[1];
};
static struct ucn_name_v66t *ucn_names_v66t;
static unsigned int ucn_serial_v66t;

int
ucn_ident_allowed_v66t(unsigned INT v, int initial)
{
    int lo = 0, hi = sizeof(ucn_ranges_v66t)/sizeof(ucn_ranges_v66t[0]);
    unsigned long r;
    while (lo < hi) {
        int mid = lo + (hi-lo)/2;
        r = ucn_ranges_v66t[mid];
        if (v < ((r >> 16) & 0xffffUL)) hi = mid;
        else if (v > (r & 0xffffUL)) lo = mid+1;
        else return !initial || !(r & 0x100000000UL);
    }
    return 0;
}

static void
ucn_reset_v66t(void)
{
    while (ucn_names_v66t) {
        struct ucn_name_v66t *n = ucn_names_v66t;
        ucn_names_v66t = n->next;
        free(n);
    }
    ucn_serial_v66t = 0;
}

static char *
ucn_intern_v66t(char *raw)
{
    char full[3+5*(IDENTSIZE-1)+1], *out = full+3;
    static const char hex[] = "0123456789abcdef";
    struct ucn_name_v66t *n;
    int count = 0, shift;
    unsigned INT v;
    unsigned int serial;
    strcpy(full, "$$U");
    while (*raw) {
        if (++count >= IDENTSIZE)
            efatal("Identifier exceeds 63 characters");
        if (*raw != '\\') *out++ = *raw++;
        else {
            ++raw;
            if ((*raw!='u' && *raw!='U') || !ucn_decode_v66s(&raw,&v) ||
                !ucn_ident_allowed_v66t(v,count==1))
                efatal("Invalid universal character name in identifier");
            *out++ = '$';
            for (shift=12; shift>=0; shift-=4) *out++ = hex[(v>>shift)&15];
        }
    }
    *out = 0;
    for (n=ucn_names_v66t; n; n=n->next)
        if (!strcmp(n->full,full)) return n->key[0] ? n->key : n->full;
    n = calloc(1,sizeof(*n)+(out-full));
    if (!n) efatal("Out of memory for UCN identifier");
    strcpy(n->full,full);
    if (out-full >= IDENTSIZE) {
        /* 36-bit serial fits 9 hex digits plus prefix and NUL. */
        serial = ++ucn_serial_v66t;
        if (!serial) efatal("UCN identifier serial overflow");
        strcpy(n->key,"$$J");
        for (shift=0; shift<9; ++shift) {
            n->key[11-shift] = hex[serial & 15];
            serial >>= 4;
        }
        n->key[12]=0;
    }
    n->next=ucn_names_v66t;
    ucn_names_v66t=n;
    return n->key[0] ? n->key : n->full;
}

char *
ucn_key_v66t(char *name)
{
    if (*name!=SPC_IDQUOT && strchr(name,'\\')) return ucn_intern_v66t(name);
    return name;
}

char *
ucn_fullname_v66t(char *name)
{
    struct ucn_name_v66t *n;
    if (!UCN_INTERNAL_V66T(name)) return name;
    for (n=ucn_names_v66t; n; n=n->next)
        if (!strcmp(name,n->key)) return n->full;
    efatal("Missing UCN identifier spelling");
    return name;
}
#endif

#if KCC_PHASE_CPP

/*
 * KCPP symbol table.
 *
 * The preprocessor needs only global identifiers and macro-shadow ordering.
 * C types, labels, local scopes, external-name mapping, and assembler symbol
 * output belong to KCC1 and are intentionally absent from this phase.
 */
SYMBOL *lsymhead;

static SYMBOL *pp_symtail;
static SYMBOL *pp_freelist;
SYMBOL *symfnext(SYMBOL *);

static int
pp_idcpy(SYMBOL *s, char *cp)
{
    int left = IDENTSIZE;
    char *to = s->Sname;
    unsigned int h = 0;

    cp = ucn_key_v66t(cp);
    if ((h = (unsigned char)(*to = *cp)) != 0) {
	--left;
	while ((*++to = *++cp) != '\0') {
	    if (--left > 0)
		h += h + (unsigned char)*cp;
	    else {
		*to = '\0';
		s->Svalue = h & (MAXHSH - 1);
		return 1;
	    }
	}
    }
    while (--left > 0)
	*++to = '\0';
    s->Svalue = h & (MAXHSH - 1);
    return 0;
}

static int
pp_symcmp(SYMBOL *a, SYMBOL *b)
{
    return strcmp(a->Sname, b->Sname) == 0;
}

static int
pp_symhash(SYMBOL *s)
{
    char *cp = s->Sname;
    unsigned int h;

    if ((h = (unsigned char)*cp) != 0)
	while (*++cp)
	    h += h + (unsigned char)*cp;
    return h & (MAXHSH - 1);
}

static SYMBOL *
pp_getsym(void)
{
    SYMBOL *s;

    if ((s = pp_freelist) != NULL)
	pp_freelist = s->Snext;
    else if ((s = (SYMBOL *)calloc(1, sizeof(SYMBOL))) == NULL)
	efatal("Out of memory for preprocessor symbols");

    s->Sprev = pp_symtail;
    s->Snext = NULL;
    pp_symtail->Snext = s;
    pp_symtail = s;
    return s;
}

static void
pp_retsym(SYMBOL *s)
{
    if (s == pp_symtail)
	pp_symtail = s->Sprev;
    if (s->Sprev)
	s->Sprev->Snext = s->Snext;
    if (s->Snext)
	s->Snext->Sprev = s->Sprev;
    s->Snext = pp_freelist;
    pp_freelist = s;
}

static SYMBOL *
pp_mksym(char *id)
{
    SYMBOL *s = pp_getsym();
    int h;

    (void)pp_idcpy(s, id);
    h = (int)s->Svalue;
    s->Snhash = htable[h];
    htable[h] = s;
    s->Sclass = SC_UNDEF;
    s->Sflags = 0;
    s->Stype = NULL;
    s->Svalue = 0;
    s->Srefs = 0;
    return s;
}

static SYMBOL *
pp_symmk(SYMBOL *src, int h)
{
    SYMBOL *s = pp_getsym();

    s->Snhash = htable[h];
    htable[h] = s;
    s->Scontents.Sid = src->Scontents.Sid;
    s->Sclass = SC_UNDEF;
    s->Sflags = 0;
    s->Stype = NULL;
    s->Svalue = 0;
    s->Srefs = 0;
    return s;
}

void
syminit(void)
{
    SYMBOL *s;
    SYMBOL *next;
    int i;

    ucn_reset_v66t();
    if (symbol == NULL) {
	if ((symbol = (SYMBOL *)calloc(1, sizeof(SYMBOL))) == NULL)
	    efatal("No memory for preprocessor symbols");
    } else {
	for (s = symbol->Snext; s != NULL; s = next) {
	    next = s->Snext;
	    if (s->Sclass == SC_MACRO && s->Smacptr != NULL)
		free(s->Smacptr);
	    s->Snext = pp_freelist;
	    pp_freelist = s;
	}
    }
    symbol->Snext = symbol->Sprev = NULL;
    symbol->Sclass = SC_UNDEF;
    pp_symtail = symbol;
    lsymhead = NULL;
    for (i = 0; i < MAXHSH; ++i)
	htable[i] = NULL;
    minsym = symbol;
}

static SYMBOL *
pp_lookup_v1(char *str, int creatf, int diagnose)
{
    SYMBOL tmp;
    SYMBOL *s;
    int trunc;
    int h;

    trunc = pp_idcpy(&tmp, str);
    h = (int)tmp.Svalue;
    for (s = htable[h]; s != NULL; s = s->Snhash)
	if ((s->Sflags & (SF_XLOCAL | (SF_OVCLS & ~SF_MACRO))) == 0 &&
	    pp_symcmp(s, &tmp) && s->Sclass != SC_UNDEF) {
	    ++s->Srefs;
	    break;
	}
    if (s == NULL) {
	if (creatf)
	    s = pp_symmk(&tmp, h);
    }
    if (trunc && (s || diagnose)) {
        SYMBOL *name = s ? s : &tmp;
        if (cstdmode >= CSTD_C99) error("Identifier exceeds 63 characters: %S", name);
        else note("Identifer truncated: %S", name);
    }
    return s;
}

SYMBOL *
symfind(char *str, int creatf)
{
    return pp_lookup_v1(str, creatf, 0);
}

/* Lookup without allocating a C symbol, but preserve the normal identifier
** length diagnostic even when no macro definition matches. */
SYMBOL *
pp_findident_v1(char *str)
{
    SYMBOL *s = pp_lookup_v1(str, 0, 1);
    return s && s->Sclass == SC_MACRO ? s : NULL;
}

SYMBOL *
symfidstr(char *str)
{
    SYMBOL *s = symfind(str, 0);

    if (s != NULL && s->Sclass == SC_MACRO)
	s = symfnext(s);
    return s;
}

SYMBOL *
symfnext(SYMBOL *old)
{
    SYMBOL *s = old;

    while ((s = s->Snhash) != NULL)
	if ((s->Sflags & (SF_XLOCAL | SF_OVCLS)) == 0 &&
	    pp_symcmp(s, old)) {
	    ++s->Srefs;
	    break;
	}
    return s;
}

SYMBOL *
symgcreat(char *id)
{
    return pp_mksym(id);
}

SYMBOL *
shmacsym(SYMBOL *sym)
{
    SYMBOL *s;
    SYMBOL *prev = NULL;
    int h;

    sym->Sflags |= SF_MACSHADOW;
    h = pp_symhash(sym);
    for (s = htable[h]; s != NULL; prev = s, s = s->Snhash)
	if (s->Sclass == SC_MACRO && pp_symcmp(sym, s)) {
	    if (prev == NULL)
		break;
	    prev->Snhash = s->Snhash;
	    s->Snhash = htable[h];
	    htable[h] = s;
	    break;
	}
    return sym;
}

void
freesym(SYMBOL *s)
{
    SYMBOL *p;
    int h = pp_symhash(s);

    p = htable[h];
    if (p == s)
	htable[h] = s->Snhash;
    else {
	while (p != NULL && p->Snhash != s)
	    p = p->Snhash;
	if (p == NULL) {
	    int_error("freesym: symbol not on preprocessor hash list");
	    return;
	}
	p->Snhash = s->Snhash;
    }
    pp_retsym(s);
}

#else /* !KCC_PHASE_CPP */

/* Internal Data:
 *
 * Mapping function between SC_xxx and SCDB_xxx values
 */

#if !HOST_DAIMOS
static char scmap[] = {
	0
#define scdef(a,b) ,b
	scdefs
#undef  scdef
};
#endif

/* Exported functions - Symbol stuff */
void savesymtab(SYMBOL *);		/* CC */
void syminit(void);
SYMBOL *symfind(char *, int);
SYMBOL *symftag(SYMBOL *), *symfmember(SYMBOL *, SYMBOL *),
	*symflabel(SYMBOL *);
SYMBOL *symfidstr(char *), *symfnext(SYMBOL *);
SYMBOL *symqcreat(SYMBOL *);
SYMBOL *creatsym(char *), *symgcreat(char *), *uniqsym(SYMBOL *),
	*shmacsym(SYMBOL *);
void freesym(SYMBOL *), copysym(SYMBOL *, SYMBOL *);
SYMBOL *isdupsym(SYMBOL *);
int hash(char *);		/* Crock for CCEVAL's ecanon() */
SYMBOL *beglsym(void);
void endlsym(SYMBOL *), ridlsym(SYMBOL *);

/* Exported functions - Label stuff */
SYMBOL *newlabel(void);			/* Label functions */
void reflabel(SYMBOL *, int), freelabel(SYMBOL *), cleanlabs(void);

/* Exported functions - Mapping stuff */
int mapextsym(SYMBOL *);
void mapintsym(SYMBOL *);

/* Exported functions - Type stuff */
TYPE *findtype(int, TYPE *), *findctype(int, INT, unsigned INT, TYPE *),
	*findftype(TYPE *, TYPE *), *findutype(TYPE *),
	*findqtype(TYPE *, INT), *findptype(int, TYPE *, TYPE *);
#if !KCC_GEN_HELPERS_V65A
static TYPE *findctypeproto(int, TYPE *, TYPE *);
#endif
#if !KCC_GEN_HELPERS_V65A
static TYPE *findctype1(int, INT, unsigned INT, TYPE *, TYPE *, int);
#endif
TYPE *tcomposite(TYPE *, TYPE *);
INT sizetype(TYPE *);		/* For CCDECL, CCSTMT, CCGEN* */
INT alignoftype_v1(TYPE *);	/* For C11 _Alignof */
INT sizeptobj(TYPE *);	/* For CCGEN2 */
INT sizearray(TYPE *);	/* For CCGEN, CCSTMT */
int elembsize(TYPE *);	/* ditto */
int tischarpointer(TYPE *), tischararray(TYPE *);
int tisbytepointer(TYPE *), tisbytearray(TYPE *);
#if DEBUG_KCC	/* 5/91 KCC size */
void symdump(SYMBOL *, char *);
void typedump(void);
#endif

/* Imported functions */
extern INT sixbit(char *);		/* CCASMB */
extern int codeseg(void);		/* CCOUT  */
extern void outsix(INT);		/* CCOUT  */
extern void savesymtab (SYMBOL *);
/* Local functions */
static void typeinit(void), labinit(void);
#if !KCC_GEN_HELPERS_V65A
static TYPE *tcomproto(TYPE *, TYPE *);
#endif
/* The compact native generator consumes KIR symbols, not source scopes.
** Keep parser-only routines for integrated/CORE and historical debug builds.
** Common type interning, label allocation, and backend symbol creation remain. */
#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
static void inisymlist(SYMBOL **, SYMBOL **);
static SYMBOL *symfflag(SYMBOL *, int);
static void makelsym(SYMBOL *), makegsym(SYMBOL *);
static SYMBOL *mksym(char *, SYMBOL **);
#endif
static SYMBOL *getsym(SYMBOL **);
static void retsym(SYMBOL *);
#if !KCC_GEN_HELPERS_V65A
static SYMBOL *symmk(SYMBOL *, int, SYMBOL **);
static int symhash(SYMBOL *), symcmp(SYMBOL *, SYMBOL *);
static int idcpy(SYMBOL *, char *);
#endif
#if !HOST_DAIMOS
static void smapinit(void);
static int smapmatch(INT);
#endif
static void aryerr(char *);
static void realfreelabel(SYMBOL *);
static void labname(char *, unsigned int);

extern	char	mainname[];

#if 0	/* For debugging */
#define BUGMSG(a) if(symdeb) printf a;
static int symdeb = 0;
#else
#define BUGMSG(a) ;	/* Null stmt */
#endif

#if 0
/*
		SYMBOL TABLE STRUCTURE

The "symbol table" is implemented as a collection of dynamically allocated
symbol entries.  A symbol is always linked either to the global symbol
list, or the local symbol list.  In addition to this linkage, all symbols
also belong to some hash chain list.

The hash table is used to look up symbols.  The identifier is hashed
to produce a index into the hash table, which contains pointers to all
of the hash chains;
a given chain consists of all symbols whose
identifiers produce that specific hash value.  This chain is then
searched sequentially, doing full string comparison on the identifiers,
until the matching symbol (if any) is found.

Symbols on a hash chain are linked MOST-RECENT-FIRST, and the first
matching symbol is considered to hide or shadow all other instances of
that identifier (unless it is flagged as no longer active).  This is how
the scope and visibility of symbols are implemented for symbol lookup.
Some special checking is done for macro symbols; see further comments at
end of this page.

Symbols must also be linked into either the global or local symbol
list.  These lists are doubly linked and new entries are added
MOST-RECENT-LAST (as opposed to the hash chain lists).  All symbols on
the global list have the same scope, and no duplicate identifiers
should exist on that list.  Symbols may initially be linked onto the
global list for a short time before being flushed or re-linked onto
the global list, but in general nothing is deleted from the global
symbol list unless re-initializing to compile a new file.

The local symbol list, however, is more dynamic.  During the parsing,
local symbols are added on the end of this list as they are
encountered;  once their scope has expired (the end of a block was
reached), they are marked inactive but remain on the list for the
benefit of the code generation routines.  Once the entire function
has been generated, all local symbols are flushed and the list
re-initialized.

The tricky part of the local symbol list has to do with how the block
structure of a C function is represented so that local symbols have
only their proper scope.  At any given moment, the pointer "lsymhead"
points to the symbol preceding the first symbol of the innermost active
block; if there is no active block (i.e.  parsing at top level), this
pointer is NULL.  The symbols belonging to this active block consist of
this first symbol and all succeeding symbols on the list, except for
those which are marked inactive (by setting the SF_XLOCAL flag).

Inactive symbols, if they exist, will be those belonging to inner
blocks (inside the current block) that have been exited.

When a block is first entered (via beglsym()) the old value is saved,
and lsymhead is set to the current tail of the local symbol list.  Now,
whenever a local symbol is defined in this block, it will be added to
the end of the list; to see whether a duplicate definition of the
symbol already exists, it suffices to scan the list starting at the
lsymhead pointer (the first symbol is lsymhead->Snext; see isdupsym()).
When the block is finally ended (via endlsym()), all symbols belonging
to this block will be marked inactive, and the old value of lsymhead
restored so that it now points to the next outer block.

The hash chain lists and the global/local lists are completely independent
of each other.

Note that the global and local lists are doubly linked and each has a "dummy"
initial symbol entry to render checks for NULL unnecessary.  These are the
only two "symbols" not also on a hash chain.  The hash chain lists are singly
linked and end in NULL.  Unused symbol entries are kept around on a freelist
to avoid the overhead of calls to calloc/free; they are never given to free(),
even at the start of a new file compilation, under the assumption that the
efficiency improvement is worth the (very slight) risk that storage will
become excessively fragmented over many compilations.

MACRO SYMBOLS:
Although normally macro symbols are unique, and thus shadowing is
never an issue, ANSI makes it possible for macro self-references to generate
non-macro symbols that are identical to macro names.  In other words, macro
symbols can also be shadowed.  But because this should only happen in
special circumstances, special checking is needed.
There are only two places where a macro symbol is looked for, both in CCPP:

findident() to handle an identifier token, and
findmacsym() to explicitly look for a macro name.

These two places both invoke symfind(), which finds the first hashed
symbol (whether macro or not).  All other symbol lookups can safely
assume that any identifiers they deal with have already been expanded
if necessary, and so they all use other routines like symfidstr() or
symftag(), etc., which ignore any macro symbols they encounter and will
thus find any shadowed symbols.  In order to ensure that symfind() finds
the macro symbol first if one exists, that symbol always has to come
BEFORE the shadowed symbol on the hash chain.  This ordering is ensured
by the shmacsym() function, which findident() invokes whenever a new
symbol is being shadowed by a macro.  uniqsym() also invokes this routine
if it is about to create a duplicate of a macro-shadowed symbol.

Handling of SC_XEXTREF:  There is a special category of block-scope
symbols which must actually become global symbols.  Declarations within
a block that have storage class "extern" must not be forgotten when
the block ends, because appropriate linkage commands must be generated
for the assembler, and multiple references to the same symbol must not
generate multiple linkage commands.  When a SC_EXTREF symbol is about
to be flushed by endlsym(), it is instead (1) given the type SC_XEXTREF
to distinguish it from SC_EXTREF, (2) moved from the local list to the
global list so it will stay around for the duration of the file
compilation, and (3) flagged with SF_XLOCAL to put it out-of-scope,
i.e. so it will not be found by any normal symbol-finder routine.  
Another external declaration of the same identifier needs to refer to
the same symbol, which is why symfxext() exists to find it.  External
declarations are handled in two places: CCDECL's funchk() and dodecl().

*/
#endif

SYMBOL *lsymhead;	/* NULL at top level, else points to head of
			** current local symbol block.  The first sym
			** on the list is lsymhead->Snext.
			** Only reason this isn't static is cuz CCDECL
			** wants to know if we're in a local block.
			*/
#if !KCC_GEN_HELPERS_V65A
/* File-scope long internal names use a separate assembler namespace. */
static unsigned int longstatic_serial_v66n;
#endif
static SYMBOL *symflist = NULL;	/* Symbol entry freelist, for efficiency */

static SYMBOL
/*  *symbol,	*/	/* Global symbol list head (CCDECL, CCOUT) */
    *symtail,		/* ptr to tail of global list */
    *locsymbol,		/* Local symbol list head */
    *loctail;		/* ptr to tail of local list */
#if DEBUG_KCC	/* 8/91 shrink KCC */
static int nsymbols = 0;	/* # of symbols allocated (except dummies) */
#endif

/* Semi-portable char masks for ident strings.
** chmask[n] has mask for N bytes in word, to quickly clear rest of word.
** lastwd has mask for last byte in word, to check for end of string.
*/
#if !KCC_GEN_HELPERS_V65A
static INT chmask[sizeof(INT)+1];	/* Char mask table for ident strings */
static INT lastwd;			/* Mask for last byte in word */
#endif

/* SYMINIT - Initialize symbol table stuff.
*/
void
syminit(void)
{
#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
    register int f;
#endif
#if !KCC_GEN_HELPERS_V65A
    size_t i;
    union
	{
	INT wd;
	char ch[sizeof(INT)];
	}
    mask;
#if !KCC_PHASE_CPP && !KCC_PHASE_CORELIKE
    SYMBOL *s;
#endif

#if !KCC_PHASE_GEN && !KCC_PHASE_OPT
    ucn_reset_v66t();
#endif

    /* Initialize char mask table used by identifier handling stuff */
    chmask[0] = 0;
    for (mask.wd = 0, i = 0; i < sizeof(INT); ++i)
	{
	mask.ch[i] = (char) ~0;				/* FW KCC-NT */
	chmask[i+1] = mask.wd;
	}
    lastwd = ~chmask[sizeof(INT)-1];

#endif
    /* KCPP needs only the global identifier/macro hash table. */
#if KCC_PHASE_CPP
    inisymlist(&symbol, &symtail);
    lsymhead = NULL;
    for (i = 0; i < MAXHSH; ++i)
	htable[i] = NULL;
    minsym = symtail;
    return;
#else
    /* Initialize labels, symbols, and types */
    labinit();				/* Initialize internal label stuff */
#if !KCC_GEN_HELPERS_V65A
    longstatic_serial_v66n = 0;
#endif
#if !HOST_DAIMOS
    smapinit();				/* Init symbol map stuff */
#endif

#if KCC_PHASE_GEN
    /* KIR6 owns the module symbol root and KGEN never enters parser scopes.
    ** Avoid allocating two parser-only dummy SYMBOL nodes; kir_read_header()
    ** installs its static root before any graph or global symbols are read. */
    symbol = symtail = locsymbol = loctail = NULL;
    lsymhead = NULL;
#else
    inisymlist(&symbol, &symtail);	/* Initialize global symbol list */
    inisymlist(&locsymbol, &loctail);	/* Initialize local symbol list */
    lsymhead = NULL;			/* Currently at top level */
#endif

    /* Clear out symbol hash table.  Split KGEN never lexes C source, so
    ** pre-creating every language keyword is pure heap pressure there; KIR6
    ** supplies the real module symbols explicitly.  Split lexers receive keyword codes without symbol allocation. */
#if !KCC_GEN_HELPERS_V65A
    for (i = 0 ; i < MAXHSH ; i++)
	htable[i] = NULL;
#endif
#if !KCC_PHASE_CORELIKE
    for (i = 0; ++i < NTOKDEFS;)
	{
	switch (tok[i].tktype)
	    {
	    default:
		continue;
	    case TKTY_RWTYPE:
	    case TKTY_RWSC:
	    case TKTY_RWCOMP:
	    case TKTY_RWOP:
		break;
	    }
	if ((f = tok[i].tkprec)&(RWF_ANSI+RWF_KCC+RWF_C99+RWF_C11))
	    {
	    if ((f & RWF_ANSI) && clevel < CLEV_ANSI)
		continue;
	    if ((f & RWF_KCC) && !clevkcc)
		continue;
	    if ((f & RWF_C99) && !CSTD_HAS(CSTD_C99))
		continue;
	    if ((f & RWF_C11) && cstdmode != CSTD_LEGACY && !clevkcc)
		continue;
	    }
	s = symgcreat(tokstr[i]);
	s->Sclass = SC_RW;
	s->Stoken = i;
	s->Skey = tok[i].tktype;
	}
    /* GNU qualifier spellings are reserved aliases of the same tokens.
    ** No new token numbers or split-phase representation are needed. */
    if (clevkcc) {
        static struct { char *name; int token; } aliases[] = {
            { "__const", T_CONST }, { "__const__", T_CONST },
            { "__volatile", T_VOLATILE }, { "__volatile__", T_VOLATILE },
            { "__signed", T_SIGNED }, { "__signed__", T_SIGNED }
        };
        for (i = 0; i < sizeof(aliases) / sizeof(aliases[0]); ++i) {
            s = symgcreat(aliases[i].name);
            s->Sclass = SC_RW;
            s->Stoken = aliases[i].token;
            s->Skey = tok[s->Stoken].tktype;
        }
    }
#endif
    minsym = symtail;

    typeinit();		/* KGEN still needs canonical basic type objects. */
#endif /* !KCC_PHASE_CPP */
}

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
static void
inisymlist(struct symbol ** ahead, struct symbol ** atail)
{
    SYMBOL *s, *head;

    if (*ahead == NULL)	/* Initialize for first time only */
	/* KAR-8/91, Changed to calloc() call to ensure memory is zeroed */
	{
	s = (SYMBOL *) calloc(1, sizeof(SYMBOL)); /* Allocate a sym entry */
	if (s == NULL)
	    efatal("No memory for symbols");
	}
    else			/* Symbols already exist, free them. */
	{
	for (head = (*ahead)->Snext; (s = head) != NULL;)	/* For all but 1st */
	    {
	    if (s->Sclass == SC_MACRO && s->Smacptr)
		free(s->Smacptr);	/* If macro body exists, free it */
	    head = s->Snext;
	    retsym(s);			/* Free up the symbol */
	    }
	s = *ahead;			/* Done, re-use 1st sym */
	}

    /* Initialize the 1st sym on list, which is just a dummy that
    ** is never used for anything.  Its existence allows the list routines
    ** to skip some checks for NULL-ness of pointers.
    */
    *ahead = *atail = s;		/* Head and tail point to dummy sym */
    s->Snext = s->Sprev = NULL;		/* Nothing else on list */
    s->Sclass = SC_UNDEF;		/* Just in case... */
}

/* Symbol lookup routines */

#endif

/* SYMFIND - Given string, finds or makes symbol for it.
**	This is the main symbol find/create routine.
**	It is used primarily by CCPP and sometimes by CCLEX.
**	Only searches for macros and ordinary identifiers (not tags,
**	labels, members, or out-of-scope local symbols).
**	If "creatf" is true and no symbol was found, makes a global symbol
**	with class SC_UNDEF.
** Subtle point: if the found symbol already has SC_UNDEF, then don't
** use it -- leave it alone because some other part of the parser is
** almost certainly hanging on to it while doing token read-ahead!
** This can happen for "struct foo foo".
**	Issues a warning [Note] if symbol is being returned for
**	an identifier string that was truncated.
*/
#if KCC_GEN_HELPERS_V65A
/* All generator-created references are runtime helper names. Imported
** source symbols belong to KIR and are appended to the module list only
** after generation. Search the small allocator-owned prefix from its tail,
** preserving insertion order, identity and the final reference counts. */
SYMBOL *
symfind(char *name, int creatf)
{
    SYMBOL *s;

    if (creatf != SYM_GENREF || !symbol || strlen(name) >= IDENTSIZE)
        efatal("KGEN: invalid runtime helper reference");
    for (s = symtail; s != symbol; s = s->Sprev)
        if (!strcmp(s->Sname,name)) {
            ++s->Srefs;
            return s;
        }
    s = getsym(&symtail);
    strcpy(s->Sname,name);
    s->Sclass = SC_EXTREF;
    s->Sflags = SF_GENREF;
    s->Srefs = 1;
    return s;
}
#else
SYMBOL *
symfind(char * str, int creatf)
{
    register SYMBOL *sym;
    int trunc;
    SYMBOL stmp;
    INT match = creatf == SYM_GENREF ? SF_GENREF : 0;

    BUGMSG(("symfind \"%s\" %d\n", str, creatf))
	trunc = idcpy(&stmp, str);		/* Set up, puts hash value in Svalue */
    for (sym = htable[(int) stmp.Svalue]; sym != NULL; sym = sym->Snhash)
	if (((sym->Sflags&(SF_XLOCAL|(SF_OVCLS&~SF_MACRO))) == match)
	  && symcmp(sym, &stmp)
	  && sym->Sclass != SC_UNDEF)
	    {
	    sym->Srefs++;
	    break;
	    }

    /* Symbol not found, so make it if OK to do so */
    if (!sym)
	{
	if (!creatf)
	    return NULL;
	sym = symmk(&stmp, (int) stmp.Svalue, &symtail);/* Put on global list */
        if (match) {
            sym->Sclass = SC_EXTREF;
            sym->Sflags = SF_GENREF;
            sym->Srefs = 1;
        }
	}
    if (trunc) {
        if (cstdmode >= CSTD_C99) error("Identifier exceeds 63 characters: %S", sym);
        else note("Identifer truncated: %S", sym);
    }
    return sym;
}

#endif

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* SYMFIDSTR - Given string, finds symbol for an ordinary identifier.
**	Similar to symfind() but never creates a symbol and ignores macros.
**	This is only used for easy lookup of certain literal identifiers:
**		CC: "main"
**		CCDECL: "setjmp"
**		CCOUT: "`$$$CRT" and "`$$$CPU"
*/
SYMBOL *
symfidstr(char * str)
{
    register SYMBOL *sym;

    BUGMSG(("symfidstr \"%s\"\n", str))
	if ((sym = symfind(str, 0)) != NULL)
	{
	if (sym->Sclass == SC_MACRO)	/* If got macro, */
	    sym = symfnext(sym);	/* get non-macro instead if any */
	}
    return sym;
}

/* SYMFNEXT - Finds Next Symbol.
**	Used only by CCPP (and symfidstr() above) to find non-macro
** instance of a symbol when the macro instance is being suppressed.
** Note that the argument is a symbol pointer to the macro instance,
** not an identifier string.
*/
SYMBOL *
symfnext(struct symbol * osym)
{
    register SYMBOL *sym = osym;
    BUGMSG(("symfnext \"%s\"\n", sym->Sname))
	while ((sym = sym->Snhash) != NULL)		/* Scan hash list */
	if (((sym->Sflags&(SF_XLOCAL|SF_OVCLS)) == 0)
	 && symcmp(sym, osym))
	    {
	    sym->Srefs++;
	    break;
	    }
    return sym;
}

/* Find the linkage identity, even behind a no-linkage declaration.
** An expired external is still a linkage identity, but an expired
** lexical alias must never take part in name lookup.
** The caller accounts for references and creates the local binding.
*/
SYMBOL *
findlinksym(SYMBOL *s)
{
    SYMBOL *p;
    for (p = s; p != NULL; p = p->Snhash) {
        if ((p->Sflags & SF_OVCLS) || !symcmp(p, s))
            continue;
        if (p->Sflags & SF_SCOPEALIAS) {
            if (!(p->Sflags & SF_XLOCAL))
                return p->Ssym;
            continue;
        }
        /* An unused external in a closed block may still be on the
        ** local list; it is not a surviving linkage identity. */
        if ((p->Sflags & (SF_LOCAL | SF_XLOCAL)) == (SF_LOCAL | SF_XLOCAL))
            continue;
        switch (p->Sclass) {
        case SC_EXTREF: case SC_XEXTREF: case SC_EXTDEF: case SC_EXLINK:
        case SC_INTREF: case SC_INTDEF: case SC_INLINK:
            return p;
        }
    }
    return NULL;
}

/*
** SYMFLABEL - Find a label symbol.
** SYMFTAG - Find a struct/union/enum tag symbol.
** SYMFMEMBER - Find a structure member symbol.  Takes tag arg also.
*/
SYMBOL *symflabel(struct symbol * sym)
{
    return symfflag(sym, SF_LABEL);
}

SYMBOL *symftag(struct symbol * sym)
{
    return symfflag(sym, SF_TAG);
}

/* SYMFFLAG - Auxiliary to find a non-ordinary symbol
**	(special overloading class) matching the given flag.
**	Starts with given symbol (NOTE: not a string and not next sym!).
**	If symbol provided is at start of hash list (is undefined) then
**	we can skip the initial hash!
*/
SYMBOL *
symfflag(struct symbol * sym, int flag)
{
    register SYMBOL *s = sym;
    BUGMSG(("symfflag \"%s\"\n", s->Sname))

	if (s->Sclass != SC_UNDEF)	/* Hack: see if at start of hash */
	{
	s->Srefs--;			/* Undo ref to original sym */
	s = htable[symhash(s)];		/* No, must find start.  Bleah. */
	}
    do
	{
	if (((s->Sflags&(SF_XLOCAL|SF_OVCLS)) == flag)
	  && (s == sym || symcmp(sym, s)))
	    {
	    s->Srefs++;
	    break;
	    }
	}
    while ((s = s->Snhash) != NULL)
	;
    return s;
}

SYMBOL *
symfmember(struct symbol * sym, struct symbol * tag)
{
    register SYMBOL *s = sym;
    BUGMSG(("symfmember \"%s\"\n", s->Sname))

	if (s->Sclass != SC_UNDEF)	/* Hack: see if at start of hash */
	{
	s->Srefs--;			/* Undo ref to original sym */
	s = htable[symhash(s)];		/* No, must find start.  Bleah. */
	}
    do
	{
	if (((s->Sflags&(SF_XLOCAL|SF_OVCLS)) == SF_MEMBER)
	  && s->Ssmtag == tag
	  && (s == sym || symcmp(sym, s)))
	    {
	    s->Srefs++;
	    break;
	    }
	}
    while ((s = s->Snhash) != NULL)
	;
    return s;
}


/* SYMFXEXT - Find an SC_XEXTREF (out-of-scope external reference) symbol,
**	if any exists.
**	Argument is a SC_UNDEF symbol (thus at the start of hash chain).
**	Returns a pointer either to the same symbol, if no SC_XEXTREF exists,
**	or to the SC_XEXTREF symbol.  In the latter case, the SC_UNDEF
**	symbol is flushed!  This is unlike the other symbol finding routines.
**
** Only invoked by CCDECL's funchk() and dodecl().
*/
SYMBOL *
symfxext(struct symbol * sym)
{
    register SYMBOL *s = sym;
    BUGMSG(("symfxext \"%s\"\n", s->Sname))

	if (sym->Sclass != SC_UNDEF)
	return sym;
    while ((s = s->Snhash) != NULL)	/* Get next sym on hash chain */
	if (s->Sclass == SC_XEXTREF && symcmp(sym, s))
	    {
	    freesym(sym);		/* It's a winner!  Flush undef sym */
	    s->Sflags &= ~SF_XLOCAL;	/* bring old back into scope */
	    s->Srefs++;			/* and bump ref count */
	    return s;
	    }
    return sym;
}

#endif

/* -------------------------------------- */
/*	free a symbol table location      */
/* -------------------------------------- */
#if !KCC_GEN_HELPERS_V65A
void
freesym(struct symbol * s)
{
    register SYMBOL *sym;
    int h;

    BUGMSG(("freesym \"%s\"\n", s->Sname))
	sym = htable[h = symhash(s)];	/* Find head of hash chain */
    if (sym == s)
	htable[h] = s->Snhash;
    else
	{
	for (;; sym = sym->Snhash)
	    {
	    if (!sym)
		{
		int_error("freesym: sym not on hash list");
		return;
		}
	    if (sym->Snhash == s)
		break;
	    }
	sym->Snhash = s->Snhash;	/* Found, take off hash list */
	}
    retsym(s);				/* give sym back to mem allocator */
}
#endif

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* CREATSYM - Create a symbol table entry.
**	Symbol will be local or global depending on current context,
** i.e. the setting of lsymhead.  If NULL, current "block" is top level
** and symbol will be put on the global list.  Otherwise, it is put on
** the local list.
*/

SYMBOL *
creatsym(char * id)
{
    SYMBOL *s;
    BUGMSG(("creatsym %s \"%s\"", (lsymhead?"local":"global"), id))
    if (!lsymhead)
	return symgcreat(id);	/* Create and return global symbol */
    s = mksym(id, &loctail);	/* Nope, do local symbol */
    s->Sflags |= SF_LOCAL;
    return s;
}

#endif

#if KCC_PHASE_GEN
/* KIR owns the dummy root and imported symbols. The ordinary allocator
** owns backend-generated symbols, such as floating conversion helpers.
** KIR globals are appended only at module end, after code generation.
** Keep symtail at the last allocator-owned entry for precise cleanup. */
void
kir_backend_root_v62c(SYMBOL *root)
{
    symbol = symtail = root;
}

void
kir_backend_release_v62c(SYMBOL *root)
{
    if (symbol != root) return;
    while (symtail != root)
#if KCC_GEN_HELPERS_V65A
        retsym(symtail);
#else
        freesym(symtail);
#endif
    symbol = symtail = NULL;
}
#endif

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* SYMGCREAT - create a global symbol table entry
*/
SYMBOL *
symgcreat(char * id)
{
    BUGMSG(("symgcreat \"%s\"", id))
    return mksym(id, &symtail);
}

/* MAKELSYM - Make global symbol a local one.
**	Sometimes needed when lexer creates a global entry for
** a new identifier, and it later needs to be made local instead.
*/
static void
makelsym(struct symbol * s)
{
    /* Remove from global list */
    if (s == symtail)		/* If sym is most recent one on global list, */
	symtail = s->Sprev;	/* must update the tail pointer. */
    if (s->Sprev)
	s->Sprev->Snext = s->Snext;
    if (s->Snext)
	s->Snext->Sprev = s->Sprev;

    /* Add to local list */
    s->Sprev = loctail;
    s->Snext = (SYMBOL *) NULL;
    loctail->Snext = s;
    loctail = s;
    s->Sflags |= SF_LOCAL;
}

/* MAKEGSYM - Make local symbol a global one.
**	Used by ridlsym() when preserving tags defined within a
**	function prototype.
*/
static void
makegsym(struct symbol * s)
{
    /* Remove from local list */
    if (s == loctail)		/* If sym is most recent one on global list, */
	loctail = s->Sprev;	/* must update the tail pointer. */
    if (s->Sprev)
	s->Sprev->Snext = s->Snext;
    if (s->Snext)
	s->Snext->Sprev = s->Sprev;

    /* Add to global list */
    s->Sprev = symtail;
    s->Snext = (SYMBOL *) NULL;
    symtail->Snext = s;
    symtail = s;
    s->Sflags &= ~SF_LOCAL;
}

/* SYMQCREATE - Quick symbol creation.  Given a symbol pointer, returns
**	a pointer to an unique symbol table entry with the same name.  This
**	will either re-use the current entry (if it is undefined)
**	or will create a new duplicate symbol of the appropriate scope.
**	No reference counts are adjusted by this routine.  CCDECL and
**	CCSTMT rely on this for creating new tag/label/member symbols since
**	the symftag() routines etc have already done the mistaken-reference
**	correction.
**
** UNIQSYM - Just like SYMQCREATE, except that
**	if a new duplicate symbol is made, the reference count of the
**	original symbol is decremented to compensate for what was a mistaken
**	reference.  This is commonly used in CCDECL.
**
** Any checks for duplicate definition errors should be made before
** these routines are called!
*/
SYMBOL *
uniqsym(struct symbol * s)
{
    if (s->Sclass != SC_UNDEF)	/* If sym is already defined, */
	s->Srefs--;		/* correct its ref count. */
    return symqcreat(s);	/* Now create it quickly */
}
SYMBOL *
symqcreat(struct symbol * s)
{
    if (s->Sclass != SC_UNDEF)	/* If sym already exists, */

	/* If this symbol has same identifier as a macro symbol, then
	** after creating it, the shadow flag needs to be propagated, and
	** the macro sym entry needs to be moved up.  shmacsym() does this.
	*/
	{
	if (s->Sflags & SF_MACSHADOW)	/* Shadowing a macro def? */
	    return shmacsym(creatsym(s->Sname));	/* Yes, shadow after create! */
	return creatsym(s->Sname);	/* No, just return a duplicate. */
	}

    /* Can use this symtab entry, just make sure it has right scope. */
    if (lsymhead && !(s->Sflags & SF_LOCAL))	/* If current scope is local */
	makelsym(s);			/* change sym from global to local */
    return s;
}

/* ISDUPSYM - Returns NULL/FALSE if symbol not yet defined in current block:
 *	      if symbol is already defined, returns its address (ie. TRUE).
 */
SYMBOL *
isdupsym(struct symbol * sym)
{
    SYMBOL *ls;

    if (sym->Sclass == SC_UNDEF)	/* If it has this class */
	return NULL;		/* then it was never defined before */
    if (lsymhead == NULL)	/* Symbol is defined.  If now at top level, */
	return (SYMBOL *) 1;	/* the symbol is always top-level also. */
/* here we'd need to use symfidstr() ****************************************/
    /* We are in a local block.  To see whether the symbol is defined
    ** within this block, we start scanning the local symbol list beginning
    ** with the current local block head.  If we encounter the symbol then
    ** it is defined in the current block.
    ** Symbols from inner blocks will never be given as args since symfidstr
    ** never returns inactivated symbols.
    ** Symbols from outer blocks will never be scanned because all symbols
    ** for outer blocks precede those of the current block in the local
    ** symbol list.
    */
    for (ls = lsymhead; (ls = ls->Snext) != NULL;)
	if (ls == sym)
	    return ls;
    return NULL;
}

/* MKSYM - Create a symbol table entry - internal workhorse auxiliary.
**	Symbol will be added to whatever list is provided (locsym or symtail).
*/
static SYMBOL *
mksym(char * id, struct symbol ** tailptr)
{
    register SYMBOL *sym;

    sym = getsym(tailptr);	/* Get a free symbol struct */
    (void) idcpy(sym, id);	/* Copy ident, get hash, ignore any trunc */

    sym->Snhash = htable[(int) sym->Svalue];
    htable[(int) sym->Svalue] = sym;

    BUGMSG((" = %lo, hash %lo\n", (INT) sym, (INT) sym->Svalue)) /* Finish bug msg if one */

    sym->Sclass = SC_UNDEF;	/* Set common initial values */
    sym->Sflags = 0;
    sym->Stype = NULL;
    sym->Svalue = 0;		/* This clobbers hash, oh well */
    sym->Srefs = 0;
    return sym;
}

#endif

/* SYMMK - Create a symbol table entry - internal workhorse auxiliary.
**	Symbol will be added to whatever list is provided (locsym or symtail).
*/
#if !KCC_GEN_HELPERS_V65A
static SYMBOL *
symmk(SYMBOL *s, int hval, SYMBOL **tailptr) /* Pre-computed hash value */
{
    register SYMBOL *sym;

    sym = getsym(tailptr);
    BUGMSG((" = %lo, hash %o\n", (INT) sym, (int) hval))  /* Finish off bug msg if one */

    sym->Snhash = htable[hval];
    htable[hval] = sym;
    sym->Scontents.Sid = s->Scontents.Sid;	/* Copy symbol identifier */
    sym->Sclass = SC_UNDEF;
    sym->Sflags = 0;
    sym->Stype = NULL;
    sym->Svalue = 0;
    sym->Srefs = 0;
    return sym;
}
#endif

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* SHMACSYM - Say this symbol shadows a macro symbol.
**	Sets flag and moves macro symbol matching this one to top of hash list.
**	This is used by uniqsym() and CCPP's findident() whenever they
**	create a new symbol which shadows an existing macro symbol; the
**	macro symbol needs to be moved up to the head of the hash list
**	to ensure that it is always found by symfind() before the new symbol.
** Always returns its arg, for convenience.
*/
SYMBOL *
shmacsym(struct symbol * sym)
{
    register SYMBOL *s, *prev = NULL;
    int n;

    sym->Sflags |= SF_MACSHADOW;		/* Set flag in this symbol */
    for (s = htable[n = symhash(sym)]; s != NULL; prev = s, s = s->Snhash)
	if (s->Sclass == SC_MACRO && symcmp(sym, s))
	    {
	    /* Found the matching macro symbol!  Unlink from hash chain */
	    if (!prev)			/* If already at start of chain, */
		break;			/* nothing to do, just return */
	    prev->Snhash = s->Snhash;	/* Unlink */
	    s->Snhash = htable[n];	/* Then put at start */
	    htable[n] = s;
	    break;
	    }
    return sym;
}

#endif

/* GETSYM - allocate a symbol entry.
*/
static SYMBOL *
getsym(struct symbol ** tailptr)
{
    SYMBOL *newptr;

    if ((newptr = symflist) != NULL) {
        symflist = newptr->Snext;
        /* Recycled entries must be initialized exactly like calloc entries.
         * Otherwise stale Ssmnext/Spmnext links enter a new KIR graph. */
        memset(newptr, 0, sizeof(*newptr));
    }
    /* KAR-8/91, Changed to calloc() call to ensure memory is zeroed */
    else if ((newptr = (SYMBOL *) calloc(1, sizeof(SYMBOL))) == NULL)
	efatal("Out of memory for symbols");
#if DEBUG_KCC		/* 8/91 shrink KCC */
    else
	nsymbols++;		/* Bump # of symbols allocated */
#endif
    newptr->Sprev = *tailptr;
    newptr->Snext = (SYMBOL *) NULL;
    (*tailptr)->Snext = newptr;
    *tailptr = newptr;
    return newptr;
}

/* RETSYM - De-allocate a symbol entry.
*/
static void
retsym(struct symbol * syment)
{
    if (syment == symtail)
	symtail = syment->Sprev;
    else if (syment == loctail)
	loctail = syment->Sprev;
    if (syment->Sprev)
	syment->Sprev->Snext = syment->Snext;
    if (syment->Snext)
	syment->Snext->Sprev = syment->Sprev;
/*    free((char *)syment); */
    syment->Snext = symflist;		/* Put entry on freelist */
    symflist = syment;
}
	
#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* COPYSYM - Copy basic parts of symbol struct.
**	Does not copy Snhash, Sprev, Snext, or Srefs.
*/
void
copysym(struct symbol * s, struct symbol * t)
{			/* Use struct assignment since have unions inside */
    s->Scontents = t->Scontents;
}

#endif

#if 0
/* IDCMP - Compare symbol identifiers for equality
**	Can do without count since existing symbol string is null-terminated
*/
static int
idcmp(s,t)
char *s, *t;
{
    if (*s == *t)
	while (*++s == *++t)
	    if (*s == '\0')
		return 1;
    return 0;
}
#endif

/* SYMCMP - Compare symbol identifiers for equality
**	Can do without count since symbol strings are null-terminated
*/
#if !KCC_GEN_HELPERS_V65A
static int
symcmp(struct symbol * s1, struct symbol * s2)
{
    return strcmp(s1->Sname, s2->Sname) == 0;
}


/* IDCPY - Copy string into a symbol structure, ensuring that remainder of
**	last word of string is zeroed out.
**	Returns non-zero if identifier was truncated.
**	Bonus points: puts hash value in Svalue!
*/
static int
idcpy(struct symbol * s, char * cp)
{
    register int i = IDENTSIZE;
    register char *to = s->Sname;
    register unsigned int hash;
#if !KCC_PHASE_GEN && !KCC_PHASE_OPT
    cp = ucn_key_v66t(cp);
#endif

    if ((hash = *to = *cp) != 0)
	{
	--i;
	while ((*++to = *++cp) != '\0')
	    if (--i > 0)
		hash += hash + *cp;
	    else		/* Stop if written into last char */
		{
		*to = '\0';	/* Change last char to a null */
		s->Svalue = hash & (MAXHSH-1);	/* Return hash value */
		return 1;	/* And say truncated */
		}
	}

    while (--i > 0)
	*++to = '\0';
    s->Svalue = hash & (MAXHSH-1);	/* Return hash value */
    return 0;				/* And say identifier length was OK */
}


/* HASH - Compute symbol hash for a string.
**	The MAXHSH macro must have a value of 2^N.
*/
int
hash(char * s)
{
    register unsigned int i;
    register int count;

    if ((i = (unsigned char)*s) != 0)
	{
	count = IDENTSIZE-1;
	while (--count > 0 && *++s)
	    i += i + *s;
	}
    return (i & (MAXHSH-1));
}

/* SYMHASH - Compute hash value for a symbol.
*/
int
symhash(struct symbol * s)
{
    register char *cp = s->Sname;
    register unsigned int i;

    if ((i = (unsigned char)*cp) != '\0')
	while (*++cp)
	    i += i + *cp;
    return (i & (MAXHSH-1));
}
#endif

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* BEGLSYM - Begin a local symbol block.
**	Called when a block (compound statement or function) is entered.
** Sets up a new block pointer, a global variable which points to the start of
** the local symbol list for this block.
** Returns the PREVIOUS value of this pointer (the parent block).  This
** should be saved by the caller and given back to endlsym() when the
** new block is finished.
**	Only called by CCSTMT's compound() and CCDECL's funcdef().
*/
SYMBOL *
beglsym(void)
{
    SYMBOL *retsym;
    BUGMSG(("beglsym %lo => %lo\n", (INT) lsymhead, (INT) loctail))
    retsym = lsymhead;		/* Remember current block head */
    lsymhead = loctail;		/* Set new head */
    return retsym;		/* Return what is now previous block head */
}

/* ENDLSYM - End a local symbol block.
**	Deactivates all symbols in the current block, and restores the
** previous block head pointer (which must be furnished by caller).
** As part of the cleanup, we check for local symbols created with
** linkage elsewhere -- these should always be SC_EXTREF.  They are
** moved onto the global list and changed to SC_XEXTREF.
**	Only called by CCSTMT's compound().
*/
void
endlsym(struct symbol * prevptr)
{
    register SYMBOL *sym, *s;

    BUGMSG(("endlsym %lo => %lo\n", (INT) lsymhead, (INT) prevptr))
    if ((sym = lsymhead) == NULL)
	int_error("endlsym: treating top level as block");
    else
	while ((sym = sym->Snext) != NULL)
	    {
	    switch (sym->Sclass)
		{
		default:			/* Zap everything except labels */
		    break;			/* Zap the sym */

		case SC_RAUTO:
		    if (sym->Srefs == 0
		      && !(sym->Sflags&SF_XLOCAL))	/* Only barf first time */
			note("Register %S not used", sym);

#if 0 /* KAR-11/92, removed for now; will finish later */
		/*
		 * KAR-9/92, added check to advise when an RAUTO's value
		 * is set but the RAUTO isn't used.
		 */
		    if ((sym->Sinit) && !(sym->Sused))
			note("Register %S is given a value but not used", sym);
#endif

		    break;

		case SC_AUTO:
		    if (sym->Srefs == 0
		      && !(sym->Sflags&SF_XLOCAL))	/* Only barf first time */
			note("Auto %S not used", sym);

#if 0 /* KAR-11/92, removed for now; will finish later */
		/*
		 * KAR-9/92, added check to advise when an RAUTO's value
		 * is set but the RAUTO isn't used.
		 */
		    if ((sym->Sinit) && !(sym->Sused))
			note("Auto %S is given a value but not used", sym);
#endif

		    break;

		case SC_RARG:		/* flushing final function block. */
		    if (prevptr == NULL && sym->Srefs == 0)
			note("Register parameter %S not used", sym);
		    break;

		case SC_ARG:		/* Only complain about params if */
		    if (prevptr == NULL && sym->Srefs == 0)
			note("Parameter %S not used", sym);
		    break;

		case SC_ISTATIC:
		    if (sym->Srefs == 0
		      && !(sym->Sflags&SF_XLOCAL))	/* Only barf first time */
			note("Internal static %S not used", sym);
		    break;

		case SC_LABEL:	/* Labels are active throughout function */
		case SC_ULABEL:
		    continue;
		case SC_EXTREF:
                    /* Aliases are lexical only; their target owns linkage
                    ** and all emitted references. Leave them to ridlsym. */
                    if (sym->Sflags & SF_SCOPEALIAS)
                        break;
		    s = sym->Sprev;		/* Remember previous */
		    if (sym->Srefs == 0)
			{
			note("External %S not used", sym);
			break;		/* No special handling, just flush */
			}
		/* Turn a block-scope external into a global. */
		    sym->Sclass = SC_XEXTREF;
		    sym->Sflags |= SF_XLOCAL;	/* Render sym invisible */
		    makegsym(sym);		/* Put it on global list */
		    sym = s;		/* Set up to get next local sym */
		    continue;
		}
	    sym->Sflags |= SF_XLOCAL;	/* Zap the sym, get next */
	    }
    lsymhead = prevptr;		/* Then restore ptr to parent block */
}

/* RIDLSYM - Flush local symbols in current and inner blocks.
**	Harsher than endlsym() because the symbols are actually freed.
**	See ccsym.h for explanation of SF_PROTOTAG checking.
**	If arg is NULL, flushes all local symbols.  This is normally
**	only done after the code generation for a function is completely
**	finished, by CCGEN's gencode(),
**	but the top level parser in CCDECL also uses it for error recovery.
*/
void
ridlsym(struct symbol * prevptr)
{
    SYMBOL *beg;

    BUGMSG(("ridlsym %lo => %lo\n-----", (INT) lsymhead, (INT) prevptr))
    if (prevptr == NULL)
	beg = locsymbol;	/* NULL means flush all */
    else if ((beg = lsymhead) == 0)
	{
	int_error("ridlsym: treating top level as block");
	return;
	}

    switch (abs (debcsi))
	{
#if !HOST_DAIMOS
	case KCC_DBG_SDBG:
	case KCC_DBG_FDBG:		    /* FW 2A(42) PPS4575 */

	    if (curfn && beg->Snext)
		savesymtab(beg->Snext);		/* save local symbol table */
	    break;
#endif


	default:
	    break;
	}

#if DEBUG_KCC		/* 5/91 KCC size */
    if (debsym && beg->Snext)
	symdump(beg->Snext, curfn->Sname);
#endif

    while (loctail != beg)
	{
	switch (loctail->Sclass)
	    {
	    case SC_TAG:
	    case SC_UTAG:
		if (loctail->Sflags & SF_PROTOTAG)
		    {
		    loctail->Sflags |= SF_XLOCAL;	/* Ensure sym never found */
		    loctail->Ssmnext = NULL;	/* Forget any members */
		    makegsym(loctail);		/* and move to global list */
		    continue;
		    }
		break;
	    case SC_ULABEL:			 /* Undefined label? (fall through) */
		error("Goto label %S never defined", loctail);
	    /* FALLTHROUGH */
	    case SC_ISTATIC:
		freelabel(loctail->Ssym);	/* Flush no longer useful label */
		break;
	    case SC_LABEL:
		if (loctail->Srefs == 0)
		    if (loctail->Sname[0] != '%'
	     || !isdigit(loctail->Sname[1])
			    )
			note("Label %S never used", loctail);

		if (loctail->Ssym != NULL)
		    freelabel(loctail->Ssym);	/* Flush no longer useful label */
		break;
	    default:
		;	/* do nothing */
	    }
	freesym(loctail);
	}
    lsymhead = prevptr;		/* Then restore ptr to parent block */
    BUGMSG(("ridlsym done---"))
}
#endif

/*
 * Identifier mangling
 *
 * Because traditional PDP-10 utilities (in particular, MACRO, LINK and
 * DDT) are limited to 6-character monocase external symbols, C identifiers
 * must be mapped into these limitations.
 *
 * For identifiers with external linkage (class SC_EX*):
 *	The identifier is passed through mapextsym (), which translates
 *	its first six (at most) characters.  It is then passed through
 *	smapmatch (), a collision detector, which maintains a list of
 *	all mangled identifiers that have been seen hitherto, and
 *	reports if a collision occurs.
 *
 * For identifiers with internal linkage (class SC_IN*):
 *	The resulting mapped name must always be unique, but since these
 *	identifiers are internal, we are at liberty to do anything
 *	necessary to ensure this uniqueness.  The current algorithm is
 *
 *	[0] Always prefix with '$' - this avoids conflicts with
 *		external linkage symbols as well as the C runtime syms.
 *	[1] Add the first 5 monocase identifier chars.  If unique, win.
 *	[2] Else, remove vowels (a,e,i,o,u) and underscores from the
 *		identifier (except for its first char), and try the
 *		first 5 chars of the result, as before.
 *	[3] Else, begin adding digits to the result of [2].  The sequence
 *		produced is: x0 ... x9, x10 ... x99, etc.
 *		This will ultimately succeed.
 */

#if HOST_DAIMOS

/*
 * DAS/GAS accepts the original long C identifiers.  There is no six-character
 * linker namespace to collide in, so do not build mapped names or maintain
 * the historical collision table in the native compiler.
 */
#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN || DEBUG_KCC
int
mapextsym(SYMBOL *s)
{
    if (UCN_INTERNAL_V66T(s->Sname)) {
        error("UCN external identifier exceeds assembler name limit");
        return 0;
    }
    return 1;
}

void
mapintsym(SYMBOL *s)
{
    /* The ordinary '$' prefix would exceed the 63-byte DOBJ limit.
    ** Allocate a stable module-local ID; KIR carries Smaplab to KGEN. */
    if (UCN_MAPPED_INTERNAL_V66T(s->Sname))
        s->Smaplab = ++longstatic_serial_v66n;
}

#endif

#else /* !HOST_DAIMOS */

typedef
INT	    mpdsym;

static
mpdsym*	    maptab;	/* Pointer to table of maps thus far */
static
int	    maptlen;	/* # elements in map table */
static
int	    maptused;	/* # elements actually used */

#define MAPTINC 50	/* # elements to ask for each time we realloc */

/*
 * smapinit
 *
 * Initialize symbol mapping tables.
 */

static
void
smapinit (void)
{
    if (maptab)
	free ((char *)maptab);

    maptab = NULL;
    maptlen = maptused = 0;
    }

/*
 * smapmatch
 *
 * Returns TRUE if the given symbol was found in the table;
 * otherwise, adds the given symbol to the table and returns 0.
 */

static
int
smapmatch (mpdsym ms)
    {
    mpdsym*	p = maptab;
    int		i = maptused;


    /* Simple-minded table search */

    while (--i >= 0)
	{
	if (*p++ == ms)
	    return 1;
	}

    /* Not in table, add it. */

    if (maptused >= maptlen)		/* Get larger table if needed */
	{
	char*	    nptr;

	if ((nptr = realloc ((char *)maptab,
			     (maptlen + MAPTINC)*sizeof(mpdsym))) == 0)
	    {
	    error ("Out of memory for symbol linkage map");
	    return 0;
	    }
	else
	    {
	    maptab = (mpdsym *) nptr;
	    maptlen += MAPTINC;
	    }
	}

    maptab[maptused++] = ms;
    return 0;
    }

/*
 * mapextsym
 *
 * Map a symbol with external linkage.  Returns 0 if a conflict exists.
 * 
 */

#define UNDERSCORE_MAPCHR '%'
#define STATIC_PREFIXCHAR '$'

int
mapextsym (SYMBOL* s)
    {
    int		i = 6*6;
    int		c;
    unsigned
    INT		val = 0;
    char*	str;


    str = s->Sname;
    if (UCN_INTERNAL_V66T(str) || (UCN_EXTERNAL_V66T(str) &&
        (!longidents || asmdialect != ASM_GAS))) {
        error("UCN external identifier requires long GAS name within assembler limit");
        return 0;
    }

    if (*str != SPC_IDQUOT)
	--str;				/* Skip 1st char if backquoted. */

    while (i > 0 && (c = *(++str)) != '\0')
	{
	if (c == SPC_IDQUOT)
	    break;

	if (c == '_')
	    c = UNDERSCORE_MAPCHR;

	/* Accumulate translated characters in val */

#ifdef __COMPILER_KCC__
	val |= (INT) tosixbit (c) << (i -= 6);
#else
	val = (val * 050) + torad50((char) c); /* FW KCC-NT */
	i -= 6;
#endif
	}

    /* Update the symbol. */

    s->Smaplab = val;

    /*
     * In GNU-as style output, KCC is already in "long identifier" mode and
     * outmiref() emits the original C identifier rather than this six-character
     * mapped name.  Do not reject perfectly distinct external symbols just
     * because their old MACRO/LINK-compatible six-character maps collide.
     */
    if (longidents)
        return 1;

    /*
     * Pass the mangled identifier through the collision detector, and
     * report success or failure.
     */

    return !(smapmatch ((mpdsym) val));	/* Succeed if no existing match */
    }




/*
 * mapintsym
 *
 * Map a symbol with internal linkage.  Always wins.
 */

void
mapintsym (SYMBOL* s)
    {
    char	sym6[6+1];
    mpdsym	ms;
    int		i = 6;
    char*	cp = sym6;
    char*	sp = s->Sname;

    if (longidents && asmdialect == ASM_GAS &&
        UCN_MAPPED_INTERNAL_V66T(s->Sname)) {
        s->Smaplab = ++longstatic_serial_v66n;
        return;
    }

    if (*sp == SPC_IDQUOT)	/* Treat `ident` specially */
	{
	i = 6;
	--cp;
	}
    else
	{
	i = 5;
	--sp;				/* Normal sym */
	*cp = STATIC_PREFIXCHAR;	/* Always starts with this prefix */
	}

    while (--i >= 0)
	{
	if ((*++cp = (*++sp == '_' ? UNDERSCORE_MAPCHR : *sp)) == 0)
	    break;
	}

    if (i < 0)
	*++cp = 0;	/* Tie off */

    /* Now have mapped ident in temp buff */

    if (!smapmatch(ms = sixbit(sym6)))		/* Won right off? */
	{
	s->Smaplab = ms;
	return;
	}

    /* Sigh, try step 2 -- flush vowels and underscores after 1st char. */

    for (i = 4, cp = sym6+1, sp = s->Sname; *++sp && i;)
	{
	if (!isvowel(*sp) && *sp != '_')
	    --i, *++cp = *sp;
	}

    *++cp = 0;

    if (!smapmatch(ms = sixbit(sym6)))
	{
	s->Smaplab = ms;
	return;
	}

    /* Sigh sigh, fall into step 3 -- add digits on end */

    if (i > 0)		/* Fill out rest of name with '0's */
	{
	/*
	 * cp is currently pointing at the NUL terminator installed above.
	 * Fill the remaining sixbit name slots in place, then reinstall the
	 * terminator.  The old code preincremented cp for both the fill and
	 * the final NUL; when exactly one slot remained that wrote sym6[7],
	 * one byte past the seven-byte buffer.  Android's hardened allocator
	 * reliably trips over the resulting corruption.
	 */
	while (i-- > 0)
	    *cp++ = '0';

	*cp = 0;
	}

    for (;;)
	{
	if (!smapmatch(ms = sixbit(sym6)))
	    {
	    s->Smaplab = ms;
	    return;
	    }

	/* Increment number again */

	cp = &sym6[5];

	for (;;)
	    {
	    if (!isdigit(*cp))
		{
		*cp = '1';
		break;
		}
	    else if (*cp != '9')
		{
		++(*cp);
		break;
		}

	    *cp = '0';		/* Wrap from 9 to 0 */
	    --cp;		/* and carry to prev digit */
	    }
	}
    }

#endif /* !HOST_DAIMOS */

/* LABEL MANAGEMENT CODE */

static int maxlabel;		/* Current highest-numbered label */
static SYMBOL *fllist = NULL;	/* Free label list */
static SYMBOL *flprev = NULL;	/* queue of almost-free labels */
#if DEBUG_KCC	/* 8/91 shrink KCC */
static int nlabels = 0;		/* # labels allocated */
#endif

/* LABINIT - Initialize label stuff.
**	Called by SYMINIT at start of compilation for each file.
*/
static void
labinit(void)
{
    maxlabel = 0;		/* Reset internal label numbering to 0 */
    cleanlabs();		/* Ensure no queued labels */
	/* Note that "fllist" is left alone in case it contains free labels,
	** which will save us the bother of allocating them.
	*/
}

/* LABNAME - Build an internal label name without stdio formatting.
** Internal labels are a dollar sign followed by an unsigned decimal number.
** IDENTSIZE is fixed and comfortably larger than any unsigned int spelling,
** but keep the bound explicit so a future type-size change cannot overflow it.
*/
static void
labname(char *dst, unsigned int value)
{
    char digits[3 * sizeof(unsigned int) + 1];
    int n, pos;

    n = 0;
    do {
	digits[n++] = (char)('0' + (value % 10));
	value /= 10;
    } while (value != 0);

    if (n + 1 >= IDENTSIZE)
	efatal("Internal label number too large");

    pos = 0;
    dst[pos++] = '$';
    while (--n >= 0)
	dst[pos++] = digits[n];
    dst[pos] = '\0';
}

/*
** Get a new label to play with.
**
** The argument should be nonzero if the label will be emitted after all
** uses of it, rather than before.  If it is zero, the label is emitted.
*/

SYMBOL *
newlabel(void)
{
    SYMBOL *lab;

    /* find a free label */
    if ((lab = fllist) != NULL)		/* If have one already free, */
	fllist = fllist->Snext;		/* remove it from freelist */
    /* KAR-8/91, Changed to calloc() call to ensure memory is zeroed */
    else if ((lab = (SYMBOL *) calloc(1, sizeof (*lab))) == NULL)/*make new */
	efatal("Out of memory for labels");
#if DEBUG_KCC	/* 8/91 shrink KCC */
    else
	nlabels++;			/* Bump # of labels allocated */
#endif

    /* fill it out */
    lab->Sclass = SC_ILABEL;		/* this is an internal label */
    labname(lab->Sname, (unsigned int)++maxlabel); /* give it a name */
    lab->Svalue = 0;			/* no uses yet */
    return lab;
}

/* LABMAX/LABSET/LABRENAME - Expose only the serial state needed by the
** native KPARSE/KGEN split.  KPARSE records parser-side label intervals;
** KGEN rebases labels from each interval onto the live backend sequence so
** split compilation preserves the integrated compiler's exact label names.
*/
int
labmax(void)
{
    return maxlabel;
}

/* Label rebasing and PCODE reference counts belong to the backend. */
#if !KCC_PHASE_PARSE
void
labset(int n)
{
    maxlabel = n;
}

void
labrename(SYMBOL *lab, unsigned int n)
{
    if (lab != NULL && lab->Sclass == SC_ILABEL)
        labname(lab->Sname, n);
}

/* REFLABEL - Reference or dereference a label.
**
** The second argument is how much to add to the reference count.
** The label may be NULL or not a SC_ILABEL; in that case nothing happens.
*/
void
reflabel(struct symbol * lab, int count)
{
    if (lab != NULL && lab->Sclass == SC_ILABEL)
	lab->Svalue += count;
}

#endif

/* FREELABEL - release a label
**
** Unfortunately we can't know when the last instance in the peephole
** buffer has been emitted, at least until we flush the whole thing out.
** So we keep explicitly freed labels on another list and only transfer
** them after we have emitted a new label (and thus called flushcode()).
**
** This list chains through sprev rather than snext to keep things simple.
*/
void
freelabel(struct symbol * lab)
{
    lab->Sprev = flprev;		/* chain old freelist onto it */
    flprev = lab;			/* it is now head of freelist */
}

/* CLEANLABS() - actually free up all "almost-free" labels.
*/

void
cleanlabs(void)
{
    while (flprev != NULL)	/* peephole buffer is now empty */
	{
	realfreelabel(flprev);	/* so free the list of labels queued */
	flprev = flprev->Sprev;	/* by freelabel() */
	}				/* (nb sprev unchanged by realfree) */
}

/* REALFREELABEL - Really free a label.
**
** This should be called after the last possible reference to the label.
** It will be called automatically on emission of forward labels.
** Note sprev must not be changed (see cleanlabs()).
*/
static void
realfreelabel(struct symbol * lab)
{
    lab->Snext = fllist;		/* chain old freelist onto it */
    fllist = lab;			/* it is now head of freelist */
}

#if DEBUG_KCC		/* 5/91 KCC size */
/* SYMDUMP - Dump symbol table info to debugging output.
*/
#if __STDC__
static void shoffset(INT);
#else
static void shoffset();
#endif

extern FILE *fsym;
void
symdump(table, name)
SYMBOL *table;
char *name;
{
    int u;
    char *str, *c;
    SYMBOL *s;

    fprintf(fsym, "\n-- Symbols for %s --\n\n", name);
    for (s = table; s != NULL; s = s->Snext)
	{
	switch (u=s->Sclass)
	    {
	    case SC_UNDEF:
		str = "undefined";
		break;
	    case SC_RW:
		str = "reserved word";
		break;
	    case SC_MACRO:
		str = "macro";
		break;
	    case SC_TAG:
		str = "structure tag";
		break;
	    case SC_UTAG:
		str = "undef structure tag";
		break;
	    case SC_TYPEDEF:
		str = "typedef";
		break;
	    case SC_XEXTREF:
		str = "ex-extern-ref";
		break;
	    case SC_EXTREF:
		str = "extern-ref";
		break;
	    case SC_EXTDEF:
		str = "extern-def";
		break;
	    case SC_EXLINK:
		str = "extern-tntdef";
		break;
	    case SC_INTREF:
		str = "intern-ref";
		break;
	    case SC_INTDEF:
		str = "intern-def";
		break;
	    case SC_INLINK:
		str = "intern-tntdef";
		break;
	    case SC_ISTATIC:
		str = "local-static";
		break;
	    case SC_ARG:
		str = "argument";
		break;
	    case SC_RARG:
		str = "register-arg";
		break;
	    case SC_REGISTER:
		str = "register";
		break;
	    case SC_MEMBER:
		str = "struct member";
		break;
	    case SC_AUTO:
		str = "auto";
		break;
	    case SC_RAUTO:
		str = "register-auto";
		break;
	    case SC_LABEL:
		str = "goto label";
		break;
	    case SC_ENUM:
		str = "enumerated type";
		break;
	    case SC_ULABEL:
		str = "undefined goto label";
		break;
	    default:
		str = NULL;
	    }
	c = s->Sname;
	if (str != NULL)
	    fprintf(fsym, "%-10s: %s", c, str);
	else
	    fprintf(fsym, "%-10s: ILLEGAL symbol class %d", c, u);
	if (s->Sflags)
	    fprintf(fsym," (%lo)", (INT) s->Sflags);
	fprintf(fsym,", refs %d", (int) s->Srefs);
	if (u != SC_MACRO && u != SC_TAG && s->Stype)
	    {
	    fprintf(fsym, ", type %d", s->Stype-types);
	    if (s->Stype->Tspec == TS_STRUCT
		|| s->Stype->Tspec == TS_UNION)	/* struct or union? */
		fprintf(fsym, ", struct %s", s->Stype->Tsmtag->Sname+1);
	    fprintf(fsym, ", tsize %ld", (INT) sizetype(s->Stype));
	    }
	switch (u)
	    {
	    case SC_RAUTO:
		fprintf (fsym, ", register %d", s->Sreg);
		break;

	    case SC_AUTO:
		fprintf (fsym, ", offset %ld", (INT) s->Svalue + 1);
		break;

	    case SC_RARG:
		fprintf (fsym, ", register %d", s->Sreg);
		break;
	    case SC_ARG:
		fprintf (fsym, ", offset %ld", (INT) - s->Svalue);
		break;

	    case SC_ENUM:
	    case SC_TAG:
		fprintf(fsym, ", value %ld", (INT) s->Svalue);
		break;

	    case SC_EXTDEF:
	    case SC_INTDEF:
		if (s->Stype->Tspec == TS_FUNCT && s->Shproto)
		    fprintf(fsym, ", Shproto %d", s->Shproto - types);
		break;

	    case SC_MEMBER:
		shoffset(s->Svalue);
		break;

	    case SC_MACRO:
		fprintf(fsym, ", nargs %d, parlen %d, len %d=",
			    (int) s->Smacnpar, (int) (s->Smacnpar > 0 && s->Smacptr ? strlen(s->Smacptr)+1 : 0), (int) s->Smaclen);
		if (!s->Smacptr)
		    fputs("NULL", fsym);
		else
		    {
		    int i = s->Smaclen;
		    char *cp = s->Smacptr;
		    putc('"', fsym);
		    while (--i >= 0)
			putc(*cp++, fsym);
		    putc('"', fsym);
		    }
		break;
	    }
	putc ('\n', fsym);
	}
}

static void
shoffset(off)
INT off;
{
    if (off >= 0)
	fprintf(fsym, ", offset %ld", (INT) off);
    else
	{
	unsigned INT o = -off;			/* negate */
	fprintf(fsym, ", offset %lu, width %lu, bit offset %lu",
		      o >> 12, o & 077, 36 - ((o & 07700) >> 6) - (o & 077));
	}
}
#endif

#if 0	/* debug stuff */
shohash()
{
    int n;
    SYMBOL *s;
    for(n=0; n < MAXHSH; n++)
	if(s = htable[n])
	    {
	    printf("Hash %o:", n);
	    do
		printf(" %o=%s", s, s->Sname);
	    while (s = s->Snhash)
		;
	    printf("\n");
	    }
}
#endif

#if KCC_GEN_HELPERS_V65A
/* Builtin types last for the module. All other synthesized types are
** owned by one definition and may reference imported graph types. */
static TYPE *gen_types_v65a, *gen_builtins_v65a;

void
kir_graph_types_release_v65a(void)
{
    while (gen_types_v65a != gen_builtins_v65a) {
        TYPE *t = gen_types_v65a;
        gen_types_v65a = t->Tnhash;
        free(t);
    }
}
#else
static int maxtype = 0;  /* maximum types used */
#endif
TYPE *booltype = NULL;

/* TYPEINIT - Initialize things for support of C types.
** Mainly initializes the type table with the supported basic types.
*/
static void
typeinit(void)
{
    int i;

    /* First a crock to ensure "char" byte size selection has effect */
    typbsiztab[TS_CHAR] = typbsiztab[TS_UCHAR] = tgcsize;

#if KCC_GEN_HELPERS_V65A
    gen_types_v65a = gen_builtins_v65a = NULL;
#else
    maxtype = 0;
    for (i = 0 ; i < THASHSIZE ; i++)
	ttable[i] = NULL;	/* Clear hash table */
#endif
    for (i = 0; i < TS_MAX; i++)
	if (i == TS_VOID || typsiztab[i] != 0)
	    typeptr[i] = findtype(i, (TYPE *)NULL);
	else
	    typeptr[i] = NULL;

    /* Machine-dependent... clobber table so some types are equivalent */
    /* Someday clean this up and make it table-driven also */
    chartype = uchartype;	/* Say plain "char" is "unsigned char" */
    booltype = findctype(TS_UINT, TF_BOOL | TF_BYTE | tgcsize, 1, (TYPE *)NULL);
    deftype = inttype;		/* Default type is "int" */
    strcontype = findtype(TS_PTR, chartype);	/* Type of string constant */
    voidptrtype = findtype(TS_PTR, voidtype);	/* (void *) */
    siztype = (clevel >= CLEV_ANSI) ? uinttype	/* Std C wants unsigned, ugh */
				: inttype;
    ptrdifftype = inttype;			/* What ptrdiff_t is */
#if KCC_GEN_HELPERS_V65A
    gen_builtins_v65a = gen_types_v65a;
#endif
}


/* NOTE on the various "type finding" routines below:
**	Much of KCC relies on being able to compare types simply by
** comparing the pointers to TYPE nodes.  This, and the desire to share
** type definitions, means that all type declarations must first look for
** an identical existing type, and only create a new type if no existing
** definition matches.
**	In order to do this most efficiently, we indulge in non-portable
** type punning for the arguments to these routines.  Specifically, the
** values of the two unions in the TYPE structure are declared below as
** being (int) and (TYPE *) but may in fact contain other things.
**	This is a deliberate but reasonable sacrifice of clumsy theoretical
** portability in return for speed.
*/

/* FINDTYPE - Find or create an unqualified type.
**	Note CCDECL's tagspec() calls this with a symbol (tag) pointer instead
**	of a type pointer.
*/
TYPE *
findtype(int tsp, struct type * subt)
{
    return findctype(tsp,
		    typbsiztab[tsp],	/* Use default flags and  # bits */
		    typsiztab[tsp],		/* Use default size in words */
		    subt);
}

#if 0	/* 5/91 KCC size */
/* FINDSZTYPE - Same, but use specified Tsize instead of default.
*/
TYPE *
findsztype(tsp, siz, subt)
int tsp;
INT siz;
TYPE *subt;
{
    return findctype(tsp,
		    typbsiztab[tsp],	/* Use default flags and  # bits */
		    siz,			/* Use specified size in words */
		    subt);
}
#endif

/* FINDUTYPE - Find or create the unqualified version of a given type.
*/
#if !KCC_GEN_HELPERS_V65A
TYPE *
findutype(struct type * t)
{
    return !(t->Tflag&(TF_QUALS|TF_SIQUALS)) ? t /* No prob if no quals */
	: findctype(t->Tspec, t->Tflag&(~(TF_QUALS|TF_SIQUALS)),
					t->Tsize, t->Tsubt);
}

/* FINDQTYPE - Find or create the qualified version of a given type.
**	The given qualifier flags are added into any that already exist.
*/
#if !defined(__COMPILER_KCC__) || !KCC_PHASE_GEN || DEBUG_KCC
TYPE *
findqtype(struct type * t, INT quals)
{
    return findctype(t->Tspec, t->Tflag|(quals & TF_QUALS),
			t->Tsize, t->Tsubt);
}
#endif

/* FINDFTYPE - Find or create a function type.
**	Tspec is always set to TS_FUNCT and flags to 0.
**	The two arguments are the return type and prototype list pointer.
*/
TYPE *
findftype(struct type * rtyp, struct type * plist)
{
    return findctypeproto(TS_FUNCT, plist, rtyp);
}

/* FINDPTYPE - Find or create a prototype-list "type".
**	Important thing to note is that only the unqualified version of
**	the original type is used.
*/
TYPE *
findptype(int tsp, struct type * plist, struct type * t)
{
    return findctypeproto(tsp, plist,
	((!t || !(t->Tflag&TF_QUALS))	/* Parameter type */
		? t			/* Type is OK as is */
		: findctype(t->Tspec,	/* Ugh, use unqualified version */
			(t->Tflag & (~TF_QUALS)),
			t->Tsize,
			t->Tsubt)));
}

#endif
/* FINDCTYPE - Main routine to find or create a type.
**	Permits full specification of all type info; this is the only
**	routine that allows setting the type-qualifier flags.
*/
#if KCC_GEN_HELPERS_V65A
/* No source type declarations reach this profile. Apart from initializing
** the canonical builtin types, the generator only interns pointers to
** already typed objects for synthesized initializer addressing. */
TYPE *
findctype(int tsp, INT flags, unsigned INT siz, TYPE *subt)
{
    TYPE *t;
    flags |= tfltab[tsp];
    for (t = gen_types_v65a; t; t = t->Tnhash)
        if (t->Tspec == tsp && t->Tflag == flags &&
            t->Tsize == siz && t->Tsubt == subt)
            return t;
    t = (TYPE *)calloc(1,sizeof(TYPE));
    if (!t) efatal("Out of memory for generator types");
    t->Tspec = tsp;
    t->Tflag = flags;
    t->Tsize = siz;
    t->Tsubt = subt;
    t->Tnhash = gen_types_v65a;
    gen_types_v65a = t;
    return t;
}
#else
TYPE *
findctype(int tsp, INT flags, unsigned INT siz, struct type * subt)
{
    return findctype1(tsp, flags, siz, NULL, subt, 0);
}

#if !KCC_GEN_HELPERS_V65A
static TYPE *
findctypeproto(int tsp, struct type *proto, struct type *subt)
{
    return findctype1(tsp, 0, 0, proto, subt, 1);
}

#endif
static TYPE *
findctype1(int tsp, INT flags, unsigned INT siz, struct type *proto,
    struct type *subt, int isproto)
{
    TYPE *t, *layout = NULL;
    int hash, aggregate = tsp == TS_STRUCT || tsp == TS_UNION;

    flags |= tfltab[tsp];	/* Ensure usual flags are added in */

    /* Aggregate identity is its tag, not its mutable layout. A forward
    ** declaration and all qualified variants must stay in the same
    ** bucket when the definition supplies their size and packed extent. */
    if (aggregate && subt && ((SYMBOL *)subt)->Sclass == SC_TAG)
        layout = ((SYMBOL *)subt)->Stype;
    hash = (int) ((((HOST_PTRINT)subt) + (tsp * 43)
	    + ((isproto ? (HOST_PTRINT)proto : aggregate ? 0 : siz) * 101)) %
	    THASHSIZE);
    for (t = ttable[hash]; t != NULL; t = t->Tnhash)
	if (t->Tspec == tsp && t->Tflag == flags
		&& (isproto ? t->Tproto == proto : aggregate || t->Tsize == siz)
		&& t->Tsubt == subt)
	    return t;		/* Found identical existing type! */

    /* Not found, have to make up a new one */
#if HOST_DAIMOS
    {
	t = (TYPE *) calloc (1, sizeof(TYPE));
	if (t == NULL)
	    jerr("Out of memory for types table\n");
    }
#else
#if !DEBUG_KCC	/* 9/91 shrink KCC */
    if (abs (debcsi) == KCC_DBG_SDBG || abs (debcsi) == KCC_DBG_FDBG)
#endif		/* 2/92 fixes KCCDBG */
	{
	if (!maxtype)
	    {
	    types = (TYPE *) calloc (MAXTYPE, sizeof(TYPE));
	    if (types == NULL)
		jerr("Out of memory for types table\n");
	    }
	t = &types[maxtype];
	}
#if !DEBUG_KCC
    else
	{
	t = (TYPE *) calloc (1, sizeof(TYPE));
	if (t == NULL)
	    jerr("Out of memory for types table\n");
	}
#endif
#endif

    if (++maxtype >= MAXTYPE)
	efatal("Type table overflow");
    t->Tspec = tsp;			/* Store type specifications */
    t->Tflag = flags;
    if (isproto)
	t->Tproto = proto;
    else
	t->Tsize = siz;
    t->Tsubt = subt;
    if (layout) {
        t->Tsize = layout->Tsize;
        t->Tbytes = layout->Tbytes;
    }
    t->Tnhash = ttable[hash];		/* link old types with same hash */
    ttable[hash] = t;			/* add this one in to hash table */
    return t;
}

#endif

/* Update existing qualified references when their tag becomes complete.
** No extra list or metadata is required: the stable tag hash is shared. */
#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
void
taglayout_v61j(TYPE *t)
{
    TYPE *p;
    int hash = (int)((((HOST_PTRINT)t->Tsubt) + t->Tspec * 43) % THASHSIZE);

    for (p = ttable[hash]; p != NULL; p = p->Tnhash)
        if (p->Tspec == t->Tspec && p->Tsubt == t->Tsubt) {
            p->Tsize = t->Tsize;
            p->Tbytes = t->Tbytes;
        }
}
#endif


#if !KCC_GEN_HELPERS_V65A
/* NEWVLATYPE_V11 - Create a non-interned variable-length array type.
**
** Runtime array bounds are declaration-specific and therefore must not be
** canonicalized with another VLA merely because the element type matches.
** Keep the ordinary TYPE layout unchanged and allocate from the same type
** pool used by findctype(), but deliberately do not insert this object in
** the type hash table.  Runtime bound metadata is kept by CCDECL.
*/
TYPE *
newvlatype_v11(INT flags, TYPE *subt)
{
    TYPE *t;

#if HOST_DAIMOS
    t = (TYPE *) calloc(1, sizeof(TYPE));
    if (t == NULL)
        jerr("Out of memory for types table\n");
#else
#if !DEBUG_KCC
    if (abs(debcsi) == KCC_DBG_SDBG || abs(debcsi) == KCC_DBG_FDBG)
#endif
        {
        if (!maxtype)
            {
            types = (TYPE *) calloc(MAXTYPE, sizeof(TYPE));
            if (types == NULL)
                jerr("Out of memory for types table\n");
            }
        t = &types[maxtype];
        }
#if !DEBUG_KCC
    else
        {
        t = (TYPE *) calloc(1, sizeof(TYPE));
        if (t == NULL)
            jerr("Out of memory for types table\n");
        }
#endif
#endif

    if (++maxtype >= MAXTYPE)
        efatal("Type table overflow");
    t->Tspec = TS_ARRAY;
    t->Tflag = flags | TF_VLA;
    t->Tsize = 0;
    t->Tsubt = subt;
    t->Tnhash = NULL;
    return t;
}

#endif

/* CMPTYPE - Compare two types for compatibility
*/
#if KCC_GEN_HELPERS_V65A
/* The backend only needs a predicate for tail-call ABI decisions. Match
** the existing composite-type rules without constructing or interning
** a composite type. In particular retain identity for leaf types and
** prototype terminators, and compare the exact original qualifiers. */
int
cmptype(TYPE *a, TYPE *b)
{
    while (a != b) {
        if (!a || !b || a->Tspec != b->Tspec ||
            ((a->Tflag ^ b->Tflag) &
             ~(a->Tspec == TS_ARRAY ? (TF_VLA | TF_VLA_STAR) : 0L)))
            return 0;
        switch (a->Tspec) {
        case TS_ARRAY:
            if (a->Tsize && b->Tsize && a->Tsize != b->Tsize)
                return 0;
            /* FALLTHROUGH */
        case TS_PTR:
            a = a->Tsubt;
            b = b->Tsubt;
            break;
        case TS_FUNCT:
            if (!cmptype(a->Tsubt,b->Tsubt))
                return 0;
            a = a->Tproto;
            b = b->Tproto;
            if (!a || !b) return 1;
            /* Unlike ordinary types, tcomproto compares parameter
            ** types and list shape, but not the parameter flags. */
            while (a != b) {
                if (!a || !b || a->Tspec != TS_PARAM ||
                    b->Tspec != TS_PARAM || !cmptype(a->Tsubt,b->Tsubt))
                    return 0;
                a = a->Tproto;
                b = b->Tproto;
            }
            return 1;
        default:
            return 0;
        }
    }
    return 1;
}
#else
int
cmptype(struct type * t1, struct type * t2)
{
    return (t1 == t2 || tcomposite(t1, t2));
}

/* CMPUTYPE - Compare two types "unqualifiedly", i.e. ignore const/volatile.
**	This is different from normal type compat checking because the
**	top type's qualifiers must be ignored.
*/
int
cmputype(struct type * t, struct type * u)
{
    if (t == u)
	return 1;
    if (t->Tspec == u->Tspec
      && !((t->Tflag ^ u->Tflag) & ~(TF_QUALS | TF_MAYBITPTR |
          (t->Tspec == TS_ARRAY ? (TF_VLA | TF_VLA_STAR) : 0L))))
	{
	switch (t->Tspec)
	    {
	    case TS_FUNCT:
		return tcomposite(t, u) != NULL;
	    case TS_ARRAY:
	    /* If both arrays have sizes, the size must be identical.
	    ** The element types must be compatible.
	    */
		if (t->Tsize && u->Tsize && (t->Tsize != u->Tsize))
		    break;
	    /* Sizes OK, fall thru to check element type */
	    /* FALLTHROUGH */
	    case TS_PTR:
		return (t->Tsubt == u->Tsubt || tcomposite(t->Tsubt, u->Tsubt));

	    case TS_STRUCT:
	    case TS_UNION:
		return t->Tsmtag == u->Tsmtag;

	    default:
		return 1;
	    }
	}
    return 0;
}


/* TCOMPOSITE - Return the composite type for two types, or NULL if
**	they are not compatible types.
**	Whenever possible, just the "best" of the two is returned, rather
**	than constructing a new type.
*/
TYPE *
tcomposite(struct type * t1, struct type * t2)
{
    TYPE *t;

    if (t1 == t2)
	return t1;		/* Quick check */
    if (((t1->Tflag ^ t2->Tflag) &
         ~(t1->Tspec == TS_ARRAY ? (TF_VLA | TF_VLA_STAR) : 0L))
      || t1->Tspec != t2->Tspec)	/* and same top-level type */
	return NULL;

    /* Types have same qualifiers and same top-level type, so their
    ** size or subtype must be different.  For some things, that's OK.
    */
    switch (t1->Tspec)
	{

    case TS_ARRAY:
        if (t1->Tsize && t2->Tsize && t1->Tsize != t2->Tsize)
            break;
        t = tcomposite(t1->Tsubt, t2->Tsubt);
        if (!t) break;
        /* A constant extent wins; otherwise keep an actual runtime
        ** extent in preference to prototype-only or incomplete types. */
        if (t2->Tsize || (!t1->Tsize && !tisvla(t1) &&
            (tisvla(t2) || (t2->Tflag & TF_VLA_STAR))))
            t1 = t2;
        if (t1->Tsubt == t) return t1;
        if (tisvla(t1)) {
            TYPE *v = newvlatype_v11(t1->Tflag, t);
            if (vlainfoadd_v12(v, vlaboundexpr_v11(t1),
                              vlaboundsym_v11(t1),
                              vlaboundcaptured_v12(t1)) != 0)
                jerr("Out of memory for composite VLA type");
            return v;
        }
        return findctype(TS_ARRAY, t1->Tflag, t1->Tsize, t);

	case TS_PTR:		/* For pointer, subtypes must be compatible */
	    if ((t = tcomposite(t1->Tsubt, t2->Tsubt)) != NULL)
		return findctype(TS_PTR, t1->Tflag, t1->Tsize, t);
	    break;

	case TS_FUNCT:		/* For function, hairier */
	    if (t1->Tsubt == t2->Tsubt)		/* Check for quick win */
		{
		if (!t1->Tproto)
		    return t2;		/* Same return type, so use */
		if (!t2->Tproto)
		    return t1;		/* whichever has a proto */
		t = t1->Tsubt;			/* Diff protos, sigh */
		}
	    else if ((t = tcomposite(t1->Tsubt, t2->Tsubt)) == NULL)
		break;			/* Return types not compatible */

	/* Have new return type in t, now determine new prototype in t2 */
	    if      (!t1->Tproto)
		t2 = t2->Tproto;
	    else if (!t2->Tproto)
		t2 = t1->Tproto;
	    else if ((t2 = tcomproto(t1->Tproto, t2->Tproto)) == NULL)
		break;			/* Prototypes not compatible */
	    return findftype(t, t2);	/* Win! */
	default:
	    ;	/* do nothing */
	}
    return NULL;
}

/* TCOMPROTO - Build composite prototype
**	Returns NULL if couldn't.
*/
static TYPE *
tcomproto(struct type * t1, struct type * t2)
{
    TYPE *t;

    if (t1 == t2)
	return t1;	/* Win if same -- TS_PARVOID, TS_PARINF */
    if (t1->Tspec != t2->Tspec || t1->Tspec != TS_PARAM)
	return NULL;			/* Mismatch of (void) or ,...) */

    /* OK, have real parameter, build composite type for it */
    if ((t = tcomposite(t1->Tsubt, t2->Tsubt)) == NULL)
	return NULL;			/* Param types not compatible */
    if (t1->Tproto && t2->Tproto)	/* More params? */
	{
	if ((t2 = tcomproto(t1->Tproto, t2->Tproto)) == NULL)
	    return NULL;		/* Remaining params not compatible */
	}
    else if (!t1->Tproto && !t2->Tproto)	/* No more params? */
	{
	t2 = NULL;			/* Terminated OK! */
	}
    else
	return NULL;			/* Mismatch of # params! */

    /* Here, have all the parts needed for new composite prototype. */
    return findptype(TS_PARAM, t2, t);
}

#endif

#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
/* ALIGNOFTYPE_V1 - Return KCC object alignment in C address units.
**
** This reports the alignment already imposed by KCC's object/member layout;
** it does not alter that historical ABI.  One C address unit is 9 bits.
** Ordinary arrays and aggregates are word aligned by KCC.  GNU packed
** aggregates are byte aligned.  Scalars smaller than a word use the natural
** byte/halfword boundary, while word-sized and larger scalars are word
** aligned.
*/
INT
alignoftype_v1(TYPE *t)
{
    INT bits;

    if (t == NULL)
        {
        int_error("alignoftype_v1: null type");
        return 0;
        }

    if (t->Tspec == TS_ARRAY)
        return 4;

    if (t->Tspec == TS_STRUCT || t->Tspec == TS_UNION)
        {
        if (t->Tsmtag == NULL || t->Tsmtag->Sclass != SC_TAG)
            return 0;
        return tispacked(t) ? 1 : 4;
        }

    if (t->Tspec == TS_VOID || t->Tspec == TS_FUNCT)
        return 0;

    if (!tisscalar(t))
        return 0;

    bits = tbitsize(t);
    if (bits <= 0)
        return 0;
    if (bits <= TGSIZ_CHAR)
        return 1;
    if (bits <= TGSIZ_HALFWD)
        return 2;
    return 4;
}

#endif

/* SIZETYPE - Find size of type, in words.
**	Note this is words, not bytes such as "sizeof" evaluates to!
** The only "funny" value is that for "char" which is simply 1 (no smaller
** value can be represented).  This requires interpreting the size specially
** when the type is char (see sizeptobj below for an example).
*/
INT
sizetype(TYPE *t)
{
    INT s;

    if (t == NULL)			/* izlist => izer0/1 does this, why? */
	{
	int_error("sizetype: null type");	/* Flush later if never hit */
	return 0;
	}

    /* calculate factor for array dimensions */
    s = 1;				/* nothing multiplied in yet */
    while (t->Tspec == TS_ARRAY)	/* array has to multiply out ranges */
	{
	s *= t->Tsize;	/* so multiply it in with rest */
	t = t->Tsubt;	/* and go to next in chain */
	}

    /* Packed aggregates are measured exactly in C address units. */
    if (tispacked(t))
        {
        INT bperw = TGSIZ_WORD/TGSIZ_CHAR;
        INT bytes = s * t->Tbytes;
        return (bytes + bperw - 1) / bperw;
        }

    /* Multiply that by size of base type */
    if (tisbyte(t))		/* Bytes are special case, round up. */
	{
	if (!tbitsize(t))
	    return 0;	/* Check for TS_VOID (0-size byte) */
	return (s + (TGSIZ_WORD/tbitsize(t)) - 1) / (TGSIZ_WORD/tbitsize(t));
	}

    switch (t->Tspec)
	{
	case TS_STRUCT:
	case TS_UNION:				/* If structure or union, */
	    if (t->Tsmtag->Sclass != SC_TAG)	/* make sure it's defined */
		/* Otherwise must be SC_UTAG (undefined) and size is unknown */
		error("Structure %S undefined, size unknown",
			t->Tsmtag);	/* Complain */
	    break;

	case TS_PTR:
	    /* Pointer objects are expected to use the target pointer size.
	    ** If a malformed type carries a different size, report it and
	    ** recover with the target default rather than propagating it.
	    */
	    if (t->Tsize != (unsigned int) typsiztab[TS_PTR])
		{
		int_error("bad pointer size: %d", (int) t->Tsize);
		return s * typsiztab[TS_PTR];
		}			/* Drop thru to normal case */
	    break;
	default:
	    ;	/* do nothing */
	}
    return s * t->Tsize;	/* return final number of words */
}

#if KCC_PHASE_GEN || KCC_PHASE_PARSE
int
tisptrflags_v66z(TYPE *t, INT flags)
{
    return t && t->Tspec == TS_PTR && (t->Tflag & flags);
}

int
tispacked_v66z(TYPE *t)
{
    return t && (t->Tspec == TS_STRUCT || t->Tspec == TS_UNION)
        && t->Tbytes != 0;
}

int
tisvla_v66z(TYPE *t)
{
    return t && t->Tspec == TS_ARRAY && (t->Tflag & TF_VLA);
}
#endif

#if KCC_PHASE_GEN || KCC_PHASE_PARSE
/* Preserve the full type predicate, including its null guard. */
int
tisdimode_v66y(TYPE *t)
{
    return t && tisinteg(t) && sizetype(t) == 2 && !tisfloat(t);
}
#endif

/* SIZEPTOBJ - Find size of object that a pointer points to.
**	This helps determine how much to increment/decrement pointers by.
** The return value is funny, however.  If the pointer is a normal word
** pointer then the "size" is size in words.  If the pointer is a byte
** pointer then its "size" is expressed in terms of bytes.
*/
INT
sizeptobj(struct type * t)
{
    TYPE *p;

    /* Packed records and arrays of packed records use a continuous
    ** byte stream.  Count the full extent of all fixed dimensions, in
    ** native pointer units (bits for an S=1 logical pointer). */
    if (t->Tspec == TS_PTR && (p = t->Tsubt) != NULL)
        {
        INT count = 1;
        while (p->Tspec == TS_ARRAY && p->Tsubt != NULL)
            {
            count *= p->Tsize;
            p = p->Tsubt;
            }
        if (tispacked(p))
            return count * p->Tbytes * (tisbitptr(t) ? TGSIZ_CHAR : 1);
        }

    if (tisbitptr(t) && (p = t->Tsubt) != NULL)
        {
        INT bits;
        bits = tbitsize(p);
        if (bits > 0 && bits <= TGSIZ_WORD)
            return ((bits + TGSIZ_CHAR - 1) / TGSIZ_CHAR) * TGSIZ_CHAR;
        }
    if (tispackedptr(t) && (p = t->Tsubt) != NULL)
        {
        INT bits = tbitsize(p);
        if (bits > 0 && bits <= TGSIZ_WORD)
            return (bits + TGSIZ_CHAR - 1) / TGSIZ_CHAR;
        }
    return (tisbytepointer(t)		/* If byte pointer, handle specially */
	? sizearray(t->Tsubt)		/* Bytes: either 1 or # elements */
	: sizetype(t->Tsubt));		/* Words: use # words */
}

/* SIZEARRAY - returns number of elements in array (1 if not an array).
**	This has nothing to do with the size or type of the elements.
**	This is used to find the # of bytes in a byte array.
*/
INT
sizearray(struct type * t)
{
    register INT s = 1;

    while (t->Tspec == TS_ARRAY)
	{
	s *= t->Tsize;			/* Multiply size for each index */
	t = t->Tsubt;			/* of the array structure. */
	}
    return s;
}

/* ARYERR - Auxiliary for errors invoked by several following rtns */
static void
aryerr(char * s)
{
    int_error("%s: array of null", s);
}

/* ELEMBSIZE - Returns size in bits of an element (in an array, or pointed to)
**	Value is zero if element is not a scalar object.
**	In particular, TS_VOID is zero even though it pretends to be a "byte".
*/
int
elembsize(struct type * t)
{
    if (t->Tspec != TS_PTR && t->Tspec != TS_ARRAY)
	return 0;
    while ((t = t->Tsubt) != NULL)
	if (t->Tspec != TS_ARRAY)
	    {
	    if (tisstruct(t))
		return tispacked(t) ? TGSIZ_CHAR : TGSIZ_WORD;

	    return (tisscalar(t) ? (int)tbitsize(t) : 0);
	    }
    aryerr("elembsize");
    return 0;
}


#if 0	/* 5/91 KCC size */
/* TISPURE - Return true if type can be considered completely "pure";
**	that is, it is completely const-qualified and there are no
**	volatile qualifiers.
*/
int
tispure(t)
TYPE *t;
{
    while (t->Tspec == TS_ARRAY)
	t = t->Tsubt;	/* Get to bottom of array */
    return (!tisanyvolat(t) && tisconst(t));
}
#endif

/* TISCHARPOINTER - Return true if pointer representation for this type
**	is a pointer to some kind of char.
** TISBYTEPOINTER - Likewise for bytes.
*/
#if !KCC_PHASE_PARSE
int
tischarpointer(TYPE *t)
{
    if (t->Tspec != TS_PTR && t->Tspec != TS_ARRAY)
	return 0;
    while ((t = t->Tsubt) != NULL)
	if (t->Tspec != TS_ARRAY)
	    return(tischar(t));
    aryerr("tischarpointer");
    return 0;
}

#endif

int
tisbytepointer(TYPE *t)
{
    if (tispackedptr(t))
        return 1;
    if (t->Tspec != TS_PTR && t->Tspec != TS_ARRAY)
	return 0;
    while ((t = t->Tsubt) != NULL)
	if (t->Tspec != TS_ARRAY)
	    return(tisbyte(t) || tispacked(t));
    aryerr("tisbytepointer");
    return 0;
}

/* TISCHARARRAY - Return true if type is "array of char".
**	This works for either signed or unsigned chars.
** TISBYTEARRAY - Similar, true if elements are "bytes" (smaller than words).
*/
#if !KCC_PHASE_GEN || !HOST_DAIMOS || DEBUG_KCC
int
tischararray(TYPE *t)
{
    if (t->Tspec != TS_ARRAY)
	return 0;
    while ((t = t->Tsubt) != NULL)
	if (t->Tspec != TS_ARRAY)
	    return(tischar(t));
    aryerr("tischararray");
    return 0;
}

#endif

int
tisbytearray(TYPE *t)
{
    if (t->Tspec != TS_ARRAY)
	return 0;
    while ((t = t->Tsubt) != NULL)
	if (t->Tspec != TS_ARRAY)
	    return tisbyte(t) || tispacked(t);
    aryerr("tisbytearray");
    return 0;
}

#if DEBUG_KCC		/* 5/91 KCC size */
/* TYPEDUMP - Dump type table info to debugging file
*/

static struct typflg
    {
    INT flag;
    int flchar;
    char *flstr;
    }
tflagtb[] = {
	TF_CONST,	'C', "Const-qualified",
	TF_VOLATILE,	'V', "Volatile-qualified",
	TF_INTEG,	'i', "Integral",
	TF_FLOAT,	'f', "Floating-point",
	TF_SCALAR,	's', "Scalar",
	TF_UNSIGN,	'u', "Unsigned",
	TF_CHAR,	'c', "Char",
	TF_BITF,	'b', "Bitfield",
	TF_BYTE,	'B', "Byte (non-word)",
	TF_STRUCT,	'S', "Struct or Union",
	TF_SICONST,	'n', "S/U contains a const",
	TF_SIVOLAT,	'v', "S/U contains a volatile",
	0, 0, 0,
};

void
typedump()
{
    int u, size, idx;
    char *str;
    TYPE *t;
    SYMBOL *sm;
    char flagstr[30], *cp;
    struct typflg
    *fp;

    fprintf(fsym,"\n\n-- Types --\n\n\tType flags:\n");
    for (fp = tflagtb; fp->flag; ++fp)
	fprintf(fsym,"\t  %c - %s type\n", fp->flchar, fp->flstr);
    fprintf(fsym, " Idx Flags  Bits Type\n");

    for(idx = 0; idx < maxtype; idx++)
	{
	/* 9/91 shrink KCC, now types array is dynamic except in DEBUG_KCC */
	t = &types[idx];		/* Get pointer to a type */
	cp = flagstr;
	size = 0;
	str = NULL;
	if (0 <= (u = t->Tspec) && u < TS_MAX)
	    {
	    str = tsnames[u];		/* Get name of basic type */
	    if (u != TS_FUNCT)
		size = tbitsize(t);
	    }
	else
	    switch (u)
		{
		case TS_PARVOID:
		    str = "param \"void\"";
		    break;
		case TS_PARINF:
		    str = "param \"...\"";
		    break;
		case TS_PARAM:
		    str = "param";
		    break;
		}
	/* Get string representation for type flags */
	for (fp = tflagtb; fp->flag; ++fp)
	    if (t->Tflag & fp->flag)
		*cp++ = fp->flchar;
	*cp = 0;

	/* Now print basic information about type */
	if (str)
	    fprintf(fsym, "%4d %-7s %3d %s", idx, flagstr, size, str);
	else
	    fprintf(fsym, "%4d %-7s ??? BAD - unknown Tspec %#o, Tflag %#lo, Tsize%#lo, Tsubt %#lo (%d)",
		idx, flagstr,
		t->Tspec, (INT) t->Tflag, (INT) t->Tsize, (INT) t->Tsubt,
		t->Tsubt - types);

	str = NULL;
	switch (u)
	    {
	    case TS_PTR:
		str = "to";
		break;

	    case TS_ARRAY:
		fprintf(fsym, ", size %ld", (INT) t->Tsize);
		str = "of";
		break;

	    case TS_PARVOID:
	    case TS_PARINF:
		if (t->Tsubt)
		    fprintf(fsym, ", BAD type: %d", t->Tsubt-types);
		if (t->Tproto)
		    fprintf(fsym, ", BAD next: %d", t->Tproto-types);
		break;

	    case TS_PARAM:
		if (t->Tsubt)
		    fprintf(fsym, ", of %d", t->Tsubt - types);
		else
		    fprintf(fsym, ", BAD type: NULL");
		if (t->Tproto)
		    fprintf(fsym, ", next: %d", t->Tproto - types);
		break;

	    case TS_FUNCT:
		if (t->Tproto)
		    fprintf(fsym, ", proto %d", t->Tproto - types);
		else
		    fprintf(fsym, ", no proto");
		str = "returns";
		break;

	    case TS_STRUCT:
	    case TS_UNION:
		fprintf (fsym, ", tag %s", t->Tsmtag->Sname);
		if (t->Tsmtag->Sclass != SC_TAG)
		    fprintf (fsym, " (not defined)");
		else			/* defined, show tags and size */
		    {
		    fprintf (fsym, ", size %ld", (INT) sizetype(t));
		    sm = t->Tsmtag->Ssmnext;	/* get struct mem list */
		    while (sm != NULL)
			{
			fprintf (fsym, "\n      %s: type %d",
				sm->Sname, sm->Stype - types);
			shoffset (sm->Ssmoff); /* display offset of member */
			sm = sm->Ssmnext;
			}
		    }
		break;
	    }
	if (str && t->Tsubt)
	    fprintf(fsym, ", %s %d", str, t->Tsubt - types);

	putc('\n', fsym);
	}
}
#endif

#if !HOST_DAIMOS
static
int	    nchars = 0;
static
char*	    snames = NULL;
static
int	    snamesize = 1024;
static
FILE*	    fsyms = NULL;
extern
FILE*	    out;
static
int	    symindex = 0;

static
void
writesym (FILE *f, SYMBOL *s)		/* auxiliary for savesymtab */
    {
    char*	name;

    /* 
     * Write shortened version of symtab entry to temp file
     * (later to be copied into .MAC file), consisting of:
     *   nchars: will be used at runtime to locate identifier name
     *   Sclass: distinguishes symbol's storage class / location
     *   Svalue: either stack offset or sixbit name (which leads to location)
     *   Sflags: info about class and type
     *   Stype:  pointer into data type table
     */

    if (s->Sclass == SC_LABEL || s->Sclass == SC_ISTATIC)
    /*  don't have mapped (sixbit) symbol: must create one  */
	{
	mapextsym(s->Ssym);
	fprintf(f, "%d %d %" INT_DFMT " %d %" INT_DFMT " ", nchars, s->Sclass,
		s->Ssym->Svalue, (int) s->Sflags,
		(INT)(HOST_PTRINT)s->Stype);
	}
    else if (s->Sclass == SC_AUTO || s->Sclass == SC_RAUTO)
    /*  compute (positive) runtime stack offset  */
	fprintf(f, "%d %d %" INT_DFMT " %d %" INT_DFMT " ", nchars, s->Sclass,
		(s->Svalue + 1) - maxauto, (int) s->Sflags,
		(INT)(HOST_PTRINT)s->Stype);
    else if (s->Sclass == SC_ARG || s->Sclass == SC_RARG)
    /*  compute (negative) runtime stack offset  */
	fprintf(f, "%d %d %" INT_DFMT " %d %" INT_DFMT " ", nchars, s->Sclass,
		- s->Svalue - maxauto, (int) s->Sflags,
		(INT)(HOST_PTRINT)s->Stype);
    else 
    /*  normal global or static variable  */
	fprintf(f, "%d %d %" INT_DFMT " %d %" INT_DFMT " ", nchars, s->Sclass,
		s->Svalue, (int) s->Sflags, (INT)(HOST_PTRINT)s->Stype);
	
    /*
     * Now copy symbol name into temp buffer;
     * (later to be written to .MAC file)
     */

    name = s->Sname;

    if (nchars + 32 > snamesize)
	{
	snames = (char *) realloc (snames, snamesize *= 2);

	if (snames == NULL)
	    jerr ("Out of memory for .MAC symbol names\n");
	}

    while (*name)
	snames[nchars++] = *name++;

    snames[nchars++] = '\0';

    if (s->Sclass == SC_TAG)
	s->Svalue = symindex;

    symindex++;
    }



void
savesymtab (SYMBOL* table)	/* save copy of symtab for source debugger */
    {
    
    /*
     * Scans current symbol table and copies out selected info for
     * use at runtime by the source debugger.  This routine called
     * once for each function's symtab, then once at the end of a 
     * module's compilation to process the global symbols.  Writes 
     * the info out to a temp file, which is finally copied into 
     * the module's .MAC file.
     */

    SYMBOL*	s;


    if (snames == NULL)		/* first call for a module */
	{
	/* KAR-8/91, Changed to calloc() call to ensure memory is zeroed */

	if ((snames = (char *) calloc (1, snamesize)) == NULL)
	    efatal ("out of heap space");	/* claim heap for symnames */

	fsyms = tmpfile();			/* create file for symbols */
	if (fsyms == NULL)
	    efatal ("could not create temporary symbol file");
	}

    if (curfn == NULL)			/* global external symtab call */
	fprintf (fsyms, "-1 -1 -1 -1 -1 ");		/* marker */
    else
	writesym (fsyms, curfn);	/* fn symtab call: write fn sym */

    for (s = table; s != NULL; s = s->Snext)	/* scan symtab */
	{
	switch (s->Sclass)
	    {
	    case SC_UNDEF:
	    case SC_RW:
	    case SC_MACRO:
	    case SC_MEMBER:
	    case SC_ENUM:
	    case SC_EXTREF:

		continue;	/* skip these */

	    case SC_EXTDEF:
	    case SC_INTDEF:

		if (s->Stype->Tspec == TS_FUNCT)
		    continue;			/* skip fn (already done) */
		else
		    break;			/* dont skip */

	    case SC_LABEL:

		if (s->Sname[0] == '%' && isdigit(s->Sname[1]))
		    continue;	/* skip labels created for the debugger */
		else
		    break;	/* dont skip */

	    default:

		break;
	    }

	writesym (fsyms, s);		/* emit symbol */

	if (s->Sclass == SC_TAG)	/* if a struct or union or enum, */
	    {
	    SYMBOL *ms = s;		/* --chase down and emit members */

	    while ((ms = ms->Ssmnext) != NULL)
		writesym (fsyms, ms);
	    }
	}
    }



void
outsymtab (void)
{
    /*
     * Called at end of module compilation, assembles saved symtab info,
     * formats, and adds to .MAC file as data.  In each .MAC file (module),
     * the beginning of this data will be marked by a label "$$$$$$".  
     * At runtime the debugger will know how to find this label.
     * First will be a char7 string containing all the identifier names.
     * Then another label, "$$$$$1", followed by an array of 2-word entries,
     * one for each symbol.  The symbol entries will each have a pointer 
     * into the string of names.  They will be grouped by symbols local to
     * each function, followed by global symbols.  After that comes another
     * label, "$$$$$2", followed by another array of 2-word entries, one for
     * each data type.  Each symbol entry will have a pointer to the 
     * appropriate type entry.  If the type is a pointer or array, it will
     * have a pointer to the appropriate subtype.  If the type is a struct
     * or union, it will have a pointer to a tag symbol, which will lead to
     * symbols for all the members.  Symbol entries will also exist for all
     * enum symbols.
     */

    int		idx;
    TYPE*	t;
    int		typindex = 0;
    char*	str;
    int		globals = 0;		/* FW 2A(41) SPR 9977 */


    codeseg ();
    fprintf (out, "\tBYTE\t(18) $$$$$1, $$$$$2\n");
    fprintf (out, "\tRADIX\t10\n");
    fprintf (out, "$$$$$$:\t\t\t; symbol names:\n");

    /* write out all symbol names as 7-bit string data */

    for (idx = 0; idx < nchars; idx++)
	{
	if (idx % 15 == 0)
	    fprintf (out, "\n\tBYTE (7) ");	/* start new line */
	else
	    fputc (',', out);

	if (snames[idx] == '\0')		/* terminate a name */
	    fprintf (out, " 0 ");
	else
	    fprintf (out, "\"%c\"", snames[idx]);
	}

    fputc('\n', out);
    fputc('\n', out);

    for (idx = 0; idx < maxtype; idx++)		/* index the type table */
	{
	t = &types[idx];			/* 2/92 fixes KCCDBG */

	switch (t->Tspec)
	    {
	    case TS_ARRAY:
		if (t->Tsubt)
		    break;


	    case TS_FUNCT:
	    case TS_PARAM:
	    case TS_PARINF:
	    case TS_PARVOID:
		continue;


	    case TS_VOID:
	    case TS_STRUCT:
	    case TS_UNION:
	    case TS_PTR:
	    case TS_ENUM:
	    case TS_DOUBLE:
	    case TS_FLOAT:
	    case TS_BITF:
	    case TS_CHAR:
	    case TS_SHORT:
	    case TS_INT:
	    case TS_LONG:
	    case TS_UBITF:
	    case TS_USHORT:
	    case TS_UCHAR:
	    case TS_UINT:
	    case TS_ULONG:
	    case TS_LONGLONG:
	    case TS_ULONGLONG:
	    case TS_LNGDBL:
		break;


	    default:
		continue;
	    }

	t->Tsize = t->Tsize | ((INT) (typindex++) << 18);
	}

    typindex = 0;

    rewind(fsyms);			/* rewind symbol temp file */
    fprintf (out, "$$$$$1==.\t\t; function local symbols\n\n");

    for (idx = 0; !feof(fsyms);)	/* scan the symbol temp file */
	{
	int  sname, sclass, sflags;
	INT svalue;
	INT stype;


	fscanf (fsyms, "%d %d %" INT_DFMT " %d %" INT_DFMT " ",		/* read a symbol */
		&sname, &sclass, &svalue, &sflags, &stype);

	if (sname == -1)			/* mark: globals begin here */
	    {
	    fprintf (out, "$$$$$2==.\t\t; global symbols\n\n");
	    globals = 1;		/* FW 2A(41) SPR 9977 */
	    continue;
	    }

	switch (sclass)	/* mainly for .MAC file decoration */
	    {
	    case SC_UNDEF:
	    case SC_RW:
	    case SC_MACRO:
	    case SC_EXTREF:
		continue;


	    case SC_TAG:
		str = "structag";
		break;


	    case SC_UTAG:
		str = "undef structag";
		break;


	    case SC_TYPEDEF:
		str = "typedef";
		break;


	    case SC_XEXTREF:
		str = "ex-extern-ref";
		break;


	    case SC_EXTDEF:
		str = "extdef";
		break;


	    case SC_EXLINK:
		str = "extern-tntdef";
		break;


	    case SC_INTREF:
		str = "intern-ref";
		break;


	    case SC_INTDEF:
		str = "intdef";
		break;


	    case SC_INLINK:
		str = "intern-tntdef";
		break;


	    case SC_ISTATIC:
		str = "local-static";
		break;


	    case SC_ARG:
		str = "arg";
		break;


	    case SC_RARG:
		str = "regarg";
		break;


	    case SC_REGISTER:
		str = "register";
		break;


	    case SC_MEMBER:
		str = "structmem";
		break;


	    case SC_AUTO:
		str = "auto";
		break;


	    case SC_RAUTO:
		str = "regauto";
		break;


	    case SC_LABEL:
		str = "gotolab";
		break;


	    case SC_ENUM:
		str = "enumtype";
		break;


	    case SC_ULABEL:
		str = "undef gotolab";
		break;


	    default:
		str = "NO CLASS!";
		break;
	    }   /* switch */

	/*
	 * Now write symbol table entry to .MAC file
	 */
	
	/* ptr to id string; symbol class */

	fprintf(out, "\tBYTE (14) %d (4) %d", sname, scmap[sclass]);

	switch (((TYPE *)(HOST_PTRINT)stype)->Tspec) /* ptr into type table */
	    {
	    case TS_FUNCT:
	    case TS_PARAM:
	    case TS_PARINF:
	    case TS_PARVOID:
		fprintf(out, "\t\t");		/* no type */
		break;


	    default:
		fprintf(out, " (18) $$$$$3 + "); /* ptr to type entry */
		fprintf(out, "%ld ",
			(long)((((TYPE *)(HOST_PTRINT)stype)->Tsize >> 18) * 2));
		break;
	    }

	fprintf(out, "; (%d) %s (%s)\n",	/* decorate the .MAC file */
		idx++, &snames[sname], str);

	switch (sclass)	/* emit location: RADIX50 sym or offset */
	    {
	    case SC_ARG:
	    case SC_RARG:
	    case SC_REGISTER:	/* negative  offset */
		fprintf(out, "\tBYTE  (4) %d (32)", sflags & SF_LOCAL);
		fprintf(out, " %" INT_DFMT "\t\t; stack offset\n", svalue);
		break;


	    case SC_TAG:
	    case SC_TYPEDEF:	/* no location */
		fprintf(out, "\tBYTE  (4) %d\t\t\t; no location\n",
			sflags & SF_LOCAL);
		break;


	    case SC_AUTO:
	    case SC_RAUTO:
	    case SC_MEMBER:
	    case SC_ENUM:	/* positive offset */
		fprintf(out, "\tBYTE  (4) %d (32)", sflags & SF_LOCAL);
		fprintf(out, " %" INT_DFMT "\t\t; offset/value\n", svalue);
		break;


	    default:		/* low seg absolute, see DDT symtab */
		fprintf(out, "\tRADIX50 %3d, ",		/* localhood flag */
			(sflags & SF_LOCAL) * 4);
		outsix(svalue);
		fprintf(out, "\t\t; link name\n");
	    }
	}

    fputc ('\n', out);
    fclose (fsyms);		/* dispose of temp symbol file */

    if (!globals)			/* FW 2A(41) SPR 9977 */
	fprintf (out, "$$$$$2==.\n");	/* FW 2A(41) SPR 9977 */

    fprintf (out, "\t-1\t\t; END OF SYMBOLS\n");
    fprintf (out, "$$$$$3==.\t\t; type table\n\n");

    for (idx = 0; idx < maxtype; idx++)		/* write type table */
	{
	t = &types[idx];			/* 2/92 fixes KCCDBG */

	switch (t->Tspec)		/* again, for decorating .MAC */
	    {
	    case TS_VOID:
		str = "void";
		break;


	    case TS_FUNCT:
		str = "func";
		continue;	/* skip */


	    case TS_ARRAY:
		str = "array";

		if (t->Tsubt)
		    break;
		else
		    continue;	/* skip */


	    case TS_STRUCT:
		str = "struct";
		break;


	    case TS_UNION:
		str = "union";
		break;


	    case TS_PTR:
		str = "ptr";
		break;


	    case TS_ENUM:
		str = "enum";
		break;


	    case TS_FLOAT:
		str = "float";
		break;


	    case TS_DOUBLE:
		str = "double";
		break;


	    case TS_LNGDBL:
		str = "lngdbl";
		break;


	    case TS_BITF:
		str = "bitf";
		break;


	    case TS_CHAR:
		str = "char";
		break;


	    case TS_SHORT:
		str = "short";
		break;


	    case TS_INT:
		str = "int";
		break;


	    case TS_LONG:
		str = "long";
		break;


	    case TS_UBITF:
		str = "ubitf";
		break;


	    case TS_UCHAR:
		str = "uchar";
		break;


	    case TS_USHORT:
		str = "ushort";
		break;


	    case TS_UINT:
		str = "uint";
		break;


	    case TS_ULONG:
		str = "ulong";
		break;


	    case TS_LONGLONG:
		str = "longlong";
		break;


	    case TS_ULONGLONG:
		str = "ulonglong";
		break;


	    case TS_PARAM:
	    case TS_PARINF:
	    case TS_PARVOID:
		continue;			/* skip */


	    default:
		str = "bad type";
		break;
	    }

	/*
	 * Output an entry to the source debugger type table
	 */

	fprintf (out, "\tBYTE  (5) 0 (7) %3d",		/* # of bits */
		(int) (t->Tflag & 0177));
	fprintf (out, " (12) %2d, ^O%o\t",		/* type spec, flags */
		t->Tspec, (int) (t->Tflag >> 9) & 07777);
	fprintf (out, "; (%d) %s: bits,Tspec,fl\n",
		typindex++, str);
	fprintf (out, "\tBYTE (18) %ld, ",		/* words or elements*/
		(long) (t->Tsize & 0777777L));

	if (t->Tsubt == 0)
	    fprintf(out, "0\t\t\t\t; size\n");
	else
	    switch (t->Tspec)
		{
		case TS_STRUCT:
		case TS_UNION:
		case TS_ENUM:
		    fprintf(out, "$$$$$1 + %ld", (long) (t->Tsmtag->Svalue * 2));
		    fprintf(out, "\t\t; size, tagsym\n");	/* ptr to tag sym */
		    break;


		default:
		    fprintf(out, "$$$$$3 + %ld", (long) ((t->Tsubt->Tsize >> 18) * 2));
		    fprintf(out, "\t\t; size, subtype\n");	/* ptr to subtype */
		    break;
		}
	}

    fputc ('\n', out);
    free (snames);
    snames = NULL;
    nchars = 0;
    symindex = 0;
}
#endif /* !HOST_DAIMOS */

#endif /* !KCC_PHASE_CPP */
