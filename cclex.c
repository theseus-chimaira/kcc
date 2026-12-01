/*	CCLEX.C - New KCC Lexer - Token input
**
**	(c) Copyright Ken Harrenstien 1989
**		All changes after v.150, 8-Apr-1988
**	(c) Copyright Ken Harrenstien, SRI International 1985, 1986
**		All changes after v.43, 8-Aug-1985
**
**	Original version (C) 1981  K. Chen
*/

#include "cc.h"
#include "ccchar.h"
#include "ccescape-v64b.h"
#include "ccescape-v64e.h"
#include "ccucnid-v66t.h"
#include "ccphase.h"
#if !KCC_PHASE_CORELIKE
#include "ccfloatlit-v63k.h"
#endif
#include "cclex.h"	/* Get stuff shared with CCINP */
#include <stddef.h>
#include <stdlib.h>
int strcmp (const char *, const char *);
int strncmp (const char *, const char *, size_t);
size_t strlen (const char *);
void *memcpy(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);

/* Imported functions */
extern TYPE *findctype(int, INT, unsigned INT, TYPE *);
extern SYMBOL *symfind(char *, int);	/* CCSYM */
extern int nextpp(void);		/* CCPP */
extern void pushpp(void);		/* CCPP */

/* Exported functions defined in CCLEX: */
void lexinit(void);		/* Initializes the lexer (CC) */
int nextoken(void);	/* Reads and parses next token(CCDECL,CCERR,CCSTMT) */
void tokpush(int t, SYMBOL *s);	/*Pushes back a token (like ungetc) (",",") */
long lex_take_gnuattrs(void);

/* Internal functions */
static int trident(void), trintcon(void), trfltcon(void),
	trstrcon(void), trchrcon(void);
static int spcident(char *, char *, int);
static INT cchar(char **, int);
static int zerotok(void), dzerotok(void), szerotok(void);
static int strctok(char *), skipcxxattr(void);
#if KCC_PHASE_CORELIKE
static void attr_apply_v63t(void);
#else
extern int nextpp_rawident_v63t(void);
static int skipgnuattr(void);
#endif
static long gnuattr_pending;
static int gnusize_pending;
char ra_expr;

/* Globals used */
extern int savelits;	/* Set 0 by CC main parsing loop for each toplevel
			** declaration parse, to indicate that string literal
			** space is free and can be re-used again.
			*/
#if SYS_CSI /* KAR-11/91, usage before initializtion, used to signal if
	     * parsing the right hand side of an assignment expr.
	     */
extern char ra_expr;
#endif

/* See also stuff in "cclex.h" */

/* Globals set:
 *	int token	Current token code.
 *   If token==T_ICONST, T_CCONST, T_FCONST, T_SCONST
 *	struct {} constant	contains type+value of constant (CCINP,CCSTMT)
 *   If token==Q_IDENT (or an integrated-lexer reserved word),
 *	SYMBOL *csymbol		contains pointer to SYMBOL for this identifier.
**				If it hasn't yet been defined, it will be a
**				global symbol with class SC_UNDEF.
 *					(CCDECL,CCERR,CCSTMT)
 *
 * Note: the "constant" structure is not correct after nextoken() returns
 * a token which was pushed back by tokpush().
 *
 * Note that most routines operate, or begin to operate, on the current
 * token in "token", rather than immediately reading the next token.  When
 * a token is completely processed and is not needed any more, nextoken()
 * must be called in order to get rid of it and set up a new token for
 * whatever will be next looking at the input.  Occasionally "token" is
 * set directly for proper "priming".
 */	

/* Token stack - entries added by tokpush(), removed by nextok() */
static int tokstack;
static struct
    {
    int      ttoken;
    SYMBOL  *tsym;
    }
tstack[MAXTSTACK];

/* Literal arena: only the unfinished literal may move. Completed
** literals remain addressable until the next declaration reset. */
struct slcblock_v66u {
    struct slcblock_v66u *prev;
    size_t capacity, used;
    char data[1];
};
static struct slcblock_v66u *slcblock;
static char *slcptr;
static size_t slcleft;

static void
slcreset(void)
{
    while (slcblock) {
        struct slcblock_v66u *p = slcblock->prev;
        free(slcblock);
        slcblock = p;
    }
    slcptr = NULL;
    slcleft = 0;
}

/* Each block has a spare leading byte, so slcptr is always valid.
** Retain old blocks only when they contain committed literals. */
static void
slcensure(char **start, size_t extra)
{
    struct slcblock_v66u *p;
    size_t len = slcblock ? slcptr + 1 - *start : 0;
    size_t committed = slcblock ? *start - (slcblock->data + 1) : 0;
    size_t cap = slcblock && !committed ? slcblock->capacity : 512;
    if (slcblock && extra <= slcleft) return;
    if (extra > (size_t)-1 - len - sizeof(*p))
        efatal("String literal size overflow");
    while (cap < len + extra) {
        if (cap > ((size_t)-1 - sizeof(*p))/2)
            cap = len + extra;
        else cap *= 2;
    }
    if (slcblock && !committed) {
        p = realloc(slcblock, sizeof(*p) + cap);
        if (!p) efatal("Out of memory for string literal");
    } else {
        p = malloc(sizeof(*p) + cap);
        if (!p) efatal("Out of memory for string literal");
        p->prev = slcblock;
        if (slcblock) {
            slcblock->used = committed;
            memcpy(p->data + 1, *start, len);
        }
    }
    slcblock = p;
    p->capacity = cap;
    *start = p->data + 1;
    slcptr = p->data + len;
    slcleft = cap - len;
}

static char *
slcbeg(void)
{
    char *start = slcblock ? slcptr + 1 : NULL;
    slcensure(&start, 1);
    return start;
}

/* LEXINIT() - Initialize the lexer
**	The symbol table must have already been set up (by initsym)
**	and the preprocessor initialized (by initinp)
**	otherwise the initial nextoken() will not work properly.
*/
void
lexinit(void)
{
    gnuattr_pending = 0;
    gnusize_pending = 0;
    tokstack = 0;
    ra_expr = 0;
    slcreset();
    savelits = 0;
    if (!prepf)
	nextoken();	/* Prime with 1st token */
}

/* TOKPUSH(tok, sym) - Push a token
**	Note that the "constant" structure is not pushed or changed.
** It is OK for the current token to be a constant, if the token pushed
** (arg to tokpush) is not a constant.  In fact, no constants can be
** pushed.  The code for unary() in CCSTMT is the only place where this
** sort of thing has to be taken into account.
*/
void
tokpush(int t, SYMBOL *s)
{
    if(++tokstack >= MAXTSTACK)		/* Token stack depth exceeded? */
	--tokstack, int_error("tokpush: tokstack overflow");
    else
	{
	tstack[tokstack].ttoken = token;
	tstack[tokstack].tsym = csymbol;
	token = t;
	csymbol = s;
	}
}

/* NEXTOKEN() - Get next C language token, by transforming one or more
**	PP-tokens from CCPP.
*/

int
nextoken (void)
{
    /* A declaration must consume the size annotation before advancing
    ** past its associated token. Do not let an attribute on an expression
    ** or an invalid declarator silently resize the next declaration. */
    if (gnusize_pending) {
        error("Misplaced PDP-10 size attribute");
        gnusize_pending = 0;
    }
    if (tokstack)		/* Pop token from push-back stack */
	{
	csymbol = tstack[tokstack].tsym;
	token = tstack[tokstack--].ttoken;
	}
    else
        {
	csymbol = NULL;			/* Clear sym associated with token */

	for (;;)
	    {
	    switch (token = nextpp ())	/* Get next preproc token */
	        {
		case T_WSP:		/* Just skip whitespace */
		case T_EOL:
		    continue;		/* for */
		
		default:		/* Most returned directly! */
		    break;		/* switch */

		/* Transform things that need transforming */
		
		case T_IDENT:
		    token = trident();	/* Identifier */
#if !KCC_PHASE_CORELIKE
		    if (token == T_ATTRIBUTE || token == T_ATTRIBUTE2)
			{
			if (!skipgnuattr())
			    error("Bad __attribute__ syntax");
			continue;
			}
#endif
		    break;		/* switch */
	

#if KCC_PHASE_CORELIKE
                case KPT_ATTR_EVENT_V63T:
                    attr_apply_v63t();
                    continue;
#endif
                case T_ICONST:
		    token = trintcon();	/* Integer constant */
		    break;		/* switch */
		    

		case T_FCONST:
		    token = trfltcon();	/* Floating constant */
		    break;		/* switch */
		    

		case T_CCONST:
		    token = trchrcon();	/* Char constant */
		    break;		/* switch */
		    

		case T_SCONST:
		    token = trstrcon();	/* String constant */
		    break;		/* switch */

		case T_LBRACK:
		    if (skipcxxattr())
			continue;
		    break;		/* switch */
		    
		/*
		 * Do debug checking to catch PP-only stuff.  This would be
		 * caught later on by higher levels, but most responsible
		 * to screen them here.
		 */
		
		case T_MACRO:
		case T_MACARG:
		case T_MACINS:
		case T_MACSTR:
		case T_MACCAT:
		    int_error ("nextoken: PP-only token %Q", token);
		    continue;		/* for */


		case T_SHARP:
		case T_SHARP2:
		    error ("# or ## can only appear in directives or macros");
		    continue;		/* for */
		

		case T_UNKNWN:
		    error ("Unknown token: \"%s\"", curval.cp);
		    continue;		/* for */
		}

	    break;
	    }
	}

    /*
     * A lexing pre-compilation scheme will break the input stream
     * at this point.  Tokens will be diverted to a file, along with
     * their associated string literals and constant values, if any;
     * the symbol and type tables will also be dumped.
     */

    /*
     * Usage-before-initialization tracking belongs to the lexer/parser
     * boundary, not the raw preprocessor.  This keeps the cooked-token
     * interface complete when CCPP and the compiler run in separate
     * processes.
     */
    switch (token) {
    case Q_ASGN:
	ra_expr = 1;
	break;
    case T_COMMA:
    case T_SCOLON:
    case T_LBRACE:
	ra_expr = 0;
	break;
    default:
	break;
    }
    if (token == T_EOF && gnusize_pending) {
        error("Misplaced PDP-10 size attribute");
        gnusize_pending = 0;
    }
    return token;
}

/* TRIDENT() - Transform identifer token
**
** Sets "csymbol" to point to the resulting symbol, and then returns the token
** corresponding to the given identifier (i.e. reserved word or Q_IDENT).
*/

static int
trident(void)
{
    char ident[IDENTSIZE+4];	/* Identifier big enuf to trigger trunc */
    char *cp;

#if SYS_CSI /* KAR-11/91, needed temp storages for v1=v2=v3...; check */
    int t;
    SYMBOL *s;
#endif

    if ((cp = curval.cp) == 0)
	{
	int_error("trident: no string");	/* No string for T_IDENT */
	return zerotok();
	}
    if ((!strcmp(cp, "__func__") || !strcmp(cp, "__FUNCTION__")
      || !strcmp(cp, "__PRETTY_FUNCTION__")) && curfn != NULL)
	return strctok(curfn->Sname);

    /* The native variadic cursor has the same type as stdarg.h's
    ** va_list. Create its typedef only when the spelling is used. */
    if (clevkcc && cursym && cursym->Sclass == SC_UNDEF
      && !strcmp(cp, "__builtin_va_list")) {
        cursym->Sclass = SC_TYPEDEF;
        cursym->Stype = strcontype;
    }

    if ((csymbol = cursym) != 0)
	switch (csymbol->Sclass)
	    {
	    case SC_RW:		/* Reserved word, use its token */
		return token = (int) csymbol->Stoken;
	    case SC_MACRO:		/* Paranoia check on CCPP */
		int_error("trident: Escaped macro %S", csymbol);
	    /* FALLTHROUGH */
	    default:		/* Normal symbol, just return identifier */
#if SYS_CSI /* KAR-11/91, usage bef. init. code */
	    /* KAR-11/91, added check for v1=v2=v3...; code */
		if (ra_expr == 1)	/* if parsing right side of asgn. expr */
		    switch (csymbol->Sclass)
			{
			case SC_AUTO:
			case SC_RAUTO:
			case SC_ISTATIC:
			    t = token;
			    s = csymbol;
			    if (nextoken() != Q_ASGN)	/* check for v1=v2=v3...; */
				if ((!s->Sinit) && (s->Stype->Tspec != TS_ARRAY))
				    {
				    warn("Possible usage before initialization: %s",
					    s->Sname);
				    s->Sinit = 1;
				    }
			    tokpush (t, s);	/* push back last token */
			    break;
			default:
			    break;
			}
		else			/* & address op seen before ident */
		/*
		 * KAR-11/91, changed value of ra_expr if an & is seen
		 * to 20, if ra_expr was 0 and 21 if ra_expr was 1 to be
		 * able to restore the old value of ra_expr
		 */
		    {
		    if (ra_expr == 21)
			ra_expr = 1;
		    else if (ra_expr == 20)
			ra_expr = 0;

		    csymbol->Sinit = 1;
		    }
#endif
		return token = Q_IDENT;
	    }

    if (*cp == SPC_IDQUOT && clevkcc)
	{
	if (!spcident(ident, cp, sizeof(ident)-1))
	    return zerotok();
	cp = ident;
	}
    else
	int_error("trident: cursym 0 for \"%s\"", cp);

    /* If no symbol already exists for identifier, find or get one.
    ** This will only happen when creating a symbol for a quoted identifier
    ** (which cannot be a macro), or recovering from an internal error.
    ** If a symbol is made, it will have class SC_UNDEF.
    ** symfind() will complain if the identifier was truncated.
    */
    csymbol = symfind(cp, 1);	/* Find sym or make one */
    return token = Q_IDENT;
}

/* SPCIDENT(to, frm, cnt) - Get quoted identifier; special KCC extension.
**	First char of "frm" string is '`'.
*/
static int
spcident(char * to, char * frm, int cnt)
{
    register int c;
    register char *s = to;

    *s = SPC_IDQUOT;		/* Start sym with special char */
    for(;;)
	{
	switch (c = *++frm)	/* Loop over input chars */
	    {
	    case '`':		/* Terminator? */
		if (!*++frm)	/* Yes, string must stop now! */
		    break;	/* Won! */
		/* Drop thru to flag as error */
	    /* FALLTHROUGH */
	    case 0:
		int_error("spcident: Bad string for %s %Q", to, token);
		return 0;		/* Leave loop */

	    case '\\':
		c = (int)cchar(&frm, 0);	/* Get escaped char */
		--frm;			/* Back up so ++ gets next */
					/* and drop thru to default */
	    /* FALLTHROUGH */
	    default:
		if (c == UNDERSCORE_MAPCHR) /* Check symbol chars */
		    c = '_';
		if (!iscsym(c) && (c != '$') && (c != '%') && (c != '.'))
		    warn("Bad PDP10 symbol char: '%c'", c);
		if (--cnt > 0)
		    *++s = c;		/* add to ident. */
		continue;		/* and continue loop */
	    }
	break;				/* Leave loop */
	}

    *++s = '\0';			/* null terminate */
    if (!to[1])
	{
	error("Quoted identifier is null");
	return 0;		/* Say no token */
	}
    return 1;
}



#if !KCC_PHASE_CORELIKE
#include "ccattr-v63r.h"

static int
skipgnuattr(void)
{
    int t, depth, inaligned, insize = 0, width = 0;
    int align;
    char *name;

    do
	t = nextpp_rawident_v63t();
    while (t == T_WSP || t == T_EOL);

    if (t != T_LPAREN)
	{
	pushpp();
	return 0;
	}

    depth = 1;
    inaligned = 0;
    while (depth > 0)
	{
	t = nextpp_rawident_v63t();
	if (t == T_EOF)
	    return 0;
        /* A size attribute has exactly one integer literal argument.
        ** Decode it with the normal target constant reader, not host int
        ** arithmetic. Never accept a prefix of an invalid argument. */
        if (insize && t != T_WSP && t != T_EOL) {
            if (insize == 1 && depth == 2 && t == T_LPAREN)
                insize = 2;
            else if (insize == 2 && depth == 3 && t == T_ICONST) {
                INT v;
                trintcon();
                v = constant.cvalue;
                if ((constant.cwide && constant.chi != 0)
                  || (v != 6 && v != 7 && v != 8 && v != 9
                    && v != 16 && v != 18 && v != 32 && v != 36)) {
                    error("Invalid PDP-10 size attribute width");
                    width = 0;
                } else width = (int)v;
                insize = 3;
            } else if (insize == 3 && depth == 3 && t == T_RPAREN) {
                if (width && gnusize_pending && width != gnusize_pending)
                    error("Conflicting PDP-10 size attributes");
                if (width) gnusize_pending = width;
                insize = 0;
            } else {
                error("PDP-10 size attribute requires one integer literal");
                insize = 0;
            }
        }
	if (t == T_LPAREN)
	    ++depth;
	else if (t == T_RPAREN)
	    {
	    --depth;
	    if (depth < 3)
		inaligned = 0;
	    }
	else if (t == T_COMMA && depth == 2)
	    inaligned = 0;
	else if (t == T_IDENT && depth == 2 && (name = curval.cp) != NULL)
	    {
	    inaligned = 0;
            switch (attrclass_v63r(name,strlen(name))) {
            case KPT_ATTR_NORETURN: gnuattr_pending |= SF_NORETURN; break;
            case KPT_ATTR_NOINSTR_V66F: gnuattr_pending |= SF_NOINSTR_V66F; break;
            case KPT_ATTR_NOINLINE: gnuattr_pending |= SF_NOINLINE; break;
            case KPT_ATTR_PACKED: gnuattr_pending |= SF_PACKED; break;
            case KPT_ATTR_SIZE: insize = 1; break;
            case KPT_ATTR_ALIGNED:
                /* Omitted argument selects maximum useful alignment. */
                gnuattr_pending &= ~SF_ALIGN2;
                gnuattr_pending |= SF_ALIGN4;
                inaligned = 1;
                break;
            case KPT_ATTR_IGNORED: break;
            case KPT_ATTR_UNSUPPORTED:
                error("GNU attribute %s is not supported", name);
                break;
            default:
                warn("Unknown GNU attribute %s ignored", name);
                break;
            }
	    }
	else if (t == T_ICONST && depth == 3 && inaligned
	      && curval.cp != NULL)
	    {
            align = attralign_v63m(curval.cp);
	    if (align > 0)
		{
		gnuattr_pending &= ~(SF_ALIGN2 | SF_ALIGN4);
		if (align == 2)
		    gnuattr_pending |= SF_ALIGN2;
		else if (align > 2)
		    gnuattr_pending |= SF_ALIGN4;
		}
	    }
	}
    return 1;
}

#else
/* The producer owns balanced syntax and literal classification. The
** parser still owns pending declaration state and diagnostic timing. */
static void
attr_apply_v63t(void)
{
    unsigned int v=(unsigned char)curval.cp[1];
    switch ((unsigned char)curval.cp[0]) {
    case ATTR_BARRIER_V63T: break;
    case ATTR_NORETURN_V63T: gnuattr_pending |= SF_NORETURN; break;
    case ATTR_NOINSTR_V66F: gnuattr_pending |= SF_NOINSTR_V66F; break;
    case ATTR_NOINLINE_V63T: gnuattr_pending |= SF_NOINLINE; break;
    case ATTR_PACKED_V63T: gnuattr_pending |= SF_PACKED; break;
    case ATTR_ALIGN_V63T:
        gnuattr_pending &= ~(SF_ALIGN2|SF_ALIGN4);
        if (v==2) gnuattr_pending |= SF_ALIGN2;
        else if (v==4) gnuattr_pending |= SF_ALIGN4;
        break;
    case ATTR_WIDTH_V63T:
        if (gnusize_pending && v!=gnusize_pending)
            error("Conflicting PDP-10 size attributes");
        gnusize_pending=v;
        break;
    case ATTR_BAD_SYNTAX_V63T: error("Bad __attribute__ syntax"); break;
    case ATTR_BAD_WIDTH_V63T: error("Invalid PDP-10 size attribute width"); break;
    case ATTR_BAD_ARG_V63T: error("PDP-10 size attribute requires one integer literal"); break;
    case ATTR_UNKNOWN_V63T: warn("Unknown GNU attribute %s ignored",curval.cp+1); break;
    case ATTR_UNSUPPORTED_V63T: error("GNU attribute %s is not supported",curval.cp+1); break;
    case ATTR_LEX_ERROR_V64G: error("%s",curval.cp+1); break;
    case ATTR_LEX_HEX_V64G: error("Illegal hex const %s",curval.cp+1); break;
    case ATTR_LEX_BINARY_V64G: error("Illegal binary const %s",curval.cp+1); break;
    case ATTR_LEX_WIDE_OVERFLOW_V65T:
        if (clevkcc) warn("Wide integer constant truncated to 71 bits");
        else error("Integer constant overflow");
        break;
    }
}
#endif

long
lex_take_gnuattrs(void)
{
    long flags = gnuattr_pending;
    gnuattr_pending = 0;
    return flags;
}

/* Width belongs to the type, not to the symbol's declaration flags. */
int
lex_take_gnusize_v61n(void)
{
    int size = gnusize_pending;
    gnusize_pending = 0;
    return size;
}

/* Consume a tag's packed attribute before parsing member declarations;
** leave unrelated declaration attributes pending. */
int
lex_take_tagpacked_v61j(void)
{
    int packed = (gnuattr_pending & SF_PACKED) != 0;
    gnuattr_pending &= ~SF_PACKED;
    return packed;
}

static int
skipcxxattr(void)
{
    int t, last;

    t = nextpp();
    if (t != T_LBRACK)
	{
	pushpp();
	return 0;
	}

    last = 0;
    for (;;)
	{
	t = nextpp();
	if (t == T_EOF)
	    {
	    error("Unterminated [[attribute]]");
	    return 1;
	    }
	if (last == T_RBRACK && t == T_RBRACK)
	    return 1;
	last = t;
	}
}

static int
zerotok(void)
{
    constant.ctype = inttype;
    constant.cvalue = 0;
    constant.cwide = 0;
    constant.chi = 0;
    return token = T_ICONST;
}

/* Keep literal encodings immutable until the next pool reset.
** An equal byte sequence can share storage even across encoding kinds:
** the consuming node retains its own length and encoding flags.
** Search only committed bytes, not the current literal. No index
** table, larger pool, or per-literal metadata is needed. */
static char *
slcshare(char *start)
{
    struct slcblock_v66u *b;
    size_t len = slcptr + 1 - start;
    for (b = slcblock; b; b = b->prev) {
        size_t used = b == slcblock ? start - (b->data + 1) : b->used;
        size_t i;
        if (used < len) continue;
        for (i = 0; i <= used - len; ++i) {
            char *p = b->data + 1 + i;
            if (!memcmp(p, start, len)) {
                slcptr = start - 1;
                slcleft += len;
                return p;
            }
        }
    }
    return start;
}


static int
dzerotok(void)
{
    constant.ctype = dbltype;
    constant.Cfpwords[0] = constant.Cfpwords[1] = 0;
    return token = T_FCONST;
}

/* Read a canonical target word from the octet-oriented stream. */
#if KCC_PHASE_CORELIKE
static INT
lex_word_v63l(const unsigned char *p)
{
    unsigned INT v = 0;
    int i;
    for (i=0;i<5;++i) v=(v<<8)|*p++;
    return (INT)v;
}
#endif

/* Bind the pointer-free descriptor. Split lexical diagnostics have
** already been replayed by nextoken; integrated lexing reports them
** here, using the original spelling. */
static int
trintcon(void)
{
    struct kpt_int_v63l lit;
#if KCC_PHASE_CORELIKE
    const unsigned char *p=(const unsigned char *)curval.cp;
    lit.kind=p[0];
    lit.word[0]=lex_word_v63l(p+1);
    lit.word[1]=lit.kind>=KPT_INT_LL ? lex_word_v63l(p+6) : 0;
#else
    char *spelling=curval.cp;
    int flags;
    int_literal_v63l(spelling,&lit);
    flags = lit.status;
    if (flags & KPT_INT_TOOLONG) error("Integer constant too long");
    if (flags & KPT_INT_HEX) error("Illegal hex const %s", spelling);
    if (flags & KPT_INT_BINARY) error("Illegal binary const %s", spelling);
    if (flags & KPT_INT_BINDIGIT)
        error("Binary constant cannot have digits other than 0 or 1");
    if (flags & KPT_INT_OCTDIGIT)
        error("Octal constant cannot have '8' or '9'");
    if (flags & KPT_INT_SUFFIX) error("Bad integer constant suffix");
    if (flags & KPT_INT_FLOAT) error("Invalid floating point constant");
    if (flags & KPT_INT_OVERFLOW) error("Integer constant overflow");
    if (flags & KPT_INT_WIDE_OVERFLOW_V65T) {
        if (clevkcc) warn("Wide integer constant truncated to 71 bits");
        else error("Integer constant overflow");
    }
#endif
    switch (lit.kind) {
    case KPT_INT_UNSIGNED: constant.ctype = uinttype; break;
    case KPT_INT_LONG: constant.ctype = longtype; break;
    case KPT_INT_ULONG: constant.ctype = ulongtype; break;
    case KPT_INT_LL: constant.ctype = longlongtype; break;
    case KPT_INT_ULL: constant.ctype = ulonglongtype; break;
    default: constant.ctype = inttype; break;
    }
    constant.cwide = lit.kind >= KPT_INT_LL;
    constant.chi = lit.word[1];
    constant.cvalue = lit.word[0];
    return token = T_ICONST;
}

/* TRFLTCON() - Transform floating-point PP-number constant
*/
/* Split lexing consumes the canonical KPT5 target image. Integrated
** lexing uses the same conversion code on the original spelling. */
static int
trfltcon(void)
{
    struct kpt_float_v63k lit;
#if KCC_PHASE_CORELIKE
    const unsigned char *p = (const unsigned char *)curval.cp;
    lit.kind = p[0];
    lit.status = p[1];
    lit.hex = p[2];
    lit.word[0] = lex_word_v63l(p+3);
    lit.word[1] = lex_word_v63l(p+8);
#else
    fp_literal_v63k(curval.cp, &lit);
#endif
    if (lit.hex && !CSTD_HAS(CSTD_C99)) {
        error("Hexadecimal floating constants require C99");
        return dzerotok();
    }
    if (lit.status == KPT_FP_BAD) {
        error("Bad floating constant or suffix");
        return dzerotok();
    }
    if (lit.status == KPT_FP_OVERFLOW_F ||
        lit.status == KPT_FP_OVERFLOW_D)
        error("Floating constant exponent exceeds PDP-10 %s format",
              lit.status == KPT_FP_OVERFLOW_F ? "F" : "D");
    constant.ctype = lit.kind == KPT_FP_FLOAT ? flttype :
        lit.kind == KPT_FP_LONGDOUBLE ? lngdbltype : dbltype;
    constant.Cfpwords[0]=lit.word[0];
    constant.Cfpwords[1]=lit.word[1];
    return token=T_FCONST;
}


/* TRSTRCON() - Transform string constant
**	The only chars not allowed in a string constant are
**	newline, double-quote, and backslash.  They must be
**	entered as a character escape code.
**
**	If using ANSI parsing, two successive string constants are
**	merged into one!
*/

/* Store octets most significant first.  Do not allocate a second literal
** pool or expand ordinary strings unless a wide prefix (or ninth bit)
** actually requires it.  Only the current, last pool object is promoted. */
static void
slcencode(char *p, int stride, unsigned INT value)
{
    while (stride) {
        p[--stride] = (char)(value & 0377);
        value >>= 8;
    }
}

static int
slcpromote(char **startp, int count, int oldstride, int stride)
{
    int i, k;
    size_t extra = (size_t)count * (stride - oldstride);
    unsigned INT v;
    char *start;
    slcensure(startp, extra);
    start = *startp;
    for (i = count; i > 0; --i) {
        v = 0;
        for (k = 0; k < oldstride; ++k)
            v = (v << 8) | ((unsigned char)start[(i-1)*oldstride+k] & 0377);
        slcencode(start + (i-1)*stride, stride, v);
    }
    slcptr += extra;
    slcleft -= extra;
    return 1;
}

static int
strctok(char * s)
{
    if (UCN_NAME_V66T(s)) {
        char *start;
        int count=0, stride=1, n;
        unsigned INT value;
        s=ucn_fullname_v66t(s)+3;
        if (savelits++ == 0) slcreset();
        start=slcbeg();
        do {
            if (*s=='$') {
                ++s;
                value=0;
                for (n=0;n<4;++n) value=(value<<4)+toint(*s++);
                value=ucn_exec_v66s(value,0);
            } else value=(unsigned char)*s++;
            if (stride==1 && value>0377) {
                if (!slcpromote(&start,count,1,2)) goto overflow;
                stride=2;
            }
            slcensure(&start, stride);
            slcencode(slcptr+1,stride,value);
            slcptr+=stride;
            slcleft-=stride;
            ++count;
        } while (value);
        constant.ctype=strcontype;
        constant.cwide=stride==2 ? NF_STR9 : 0;
        constant.cslen=count;
        constant.csptr=slcshare(start);
        return token=T_SCONST;
    }
    if (savelits++ == 0)
	slcreset();
    constant.ctype = strcontype;
    constant.cwide = 0;
    {
        size_t len = strlen(s) + 1;
        char *start = slcbeg();
        slcensure(&start, len);
        memcpy(start, s, len);
        slcptr += len;
        slcleft -= len;
        constant.cslen = len;
        constant.csptr = slcshare(start);
    }
    return token = T_SCONST;
overflow:
    error("Too many string literal chars, internal overflow");
    return szerotok();
}

static int
trstrcon(void)
{
    char *cp, *start;
    int flags = 0, stride = 1, count = 0, wide, k;
    unsigned INT value;

    if (savelits++ == 0)
        slcreset();
    start = slcbeg();
    cp = curval.cp;
    for (;;) {
        if (cp == NULL) {
            int_error("trstrcon: no str");
            return szerotok();
        }
        wide = (*cp == 'L');
        if (wide) {
            ++cp;
            if (!(flags & NF_STRWIDE)) {
                if (!slcpromote(&start, count, stride, 5))
                    goto overflow;
                stride = 5;
                flags = NF_STRWIDE;
            }
        }
        if (*cp++ != '"') {
            int_error("trstrcon: no quote");
            return szerotok();
        }
        while (*cp && *cp != '"') {
            value = (unsigned INT)cchar(&cp, wide);
            if (!wide && (value & ~(unsigned INT)tgcmask)) {
                error("Escape-seq value too large for char");
                value &= tgcmask;
            }
            if (stride == 1 && value > 0377) {
                if (!slcpromote(&start, count, stride, 2))
                    goto overflow;
                stride = 2;
                flags = NF_STR9;
            }
            slcensure(&start, stride);
            slcencode(slcptr + 1, stride, value);
            slcptr += stride;
            slcleft -= stride;
            ++count;
        }
        if (*cp != '"' || cp[1]) {
            int_error("trstrcon: bad delimiter");
            return szerotok();
        }
        if (clevel < CLEV_ANSI)
            break;
        do {
            k = nextpp();
        } while (k == T_WSP || k == T_EOL);
        if (k != T_SCONST) {
            pushpp();
            break;
        }
        cp = curval.cp;
    }
    slcensure(&start, stride);
    slcencode(slcptr + 1, stride, 0);
    slcptr += stride;
    slcleft -= stride;
    constant.cslen = count + 1;
    constant.csptr = slcshare(start);
    constant.cwide = flags;
    constant.ctype = (flags & NF_STRWIDE)
        ? findctype(TS_ARRAY, typbsiztab[TS_ARRAY], count + 1, inttype)
        : strcontype;
    return token = T_SCONST;

overflow:
    error("Too many string literal chars, internal overflow");
    return szerotok();
}

static int
szerotok(void)
{
#if 0	/* 5/91 Dynamic tables */
    constant.csptr = 0;		/* Set constant string ptr */
#else
    constant.csptr = "";		/* Set constant string ptr */
#endif
    constant.cslen = 1;
    constant.cwide = 0;
    constant.ctype = strcontype;
    return token = T_SCONST;
}

/* TRCHRCON() - Transform character constant.
*/

static int
trchrcon (void)
{
    char *cp;
    int wideflg;
    unsigned INT val;

    /* Internal checks to verify token is correct */
    if ((cp = curval.cp) == 0)
	{
	int_error("trchrcon: No str");
	return zerotok();
	}
    if ((wideflg = *cp) == 'L')
	++cp;	/* Get wchar_t indicator if any */
    if (*cp != '\'' || !*++cp || *cp == '\'')
	{
	int_error("trchrcon: Bad fmt");
	return zerotok();
	}

    constant.cwide = 0;
    if (wideflg == 'L') {
        val = (unsigned INT)cchar(&cp, 1);
        if (*cp != '\'') {
            error("Wide character constant must contain one character");
            return zerotok();
        }
        constant.ctype = inttype;
        val &= 0777777777777L;
        if (val & 0400000000000L)
            val |= ~(unsigned INT)0777777777777L;
        constant.cvalue = (INT)val;
        return T_CCONST;
    }
    val = 0;
    for (;;)
	{
	if (val & ~(((unsigned long)1 << (TGSIZ_INT-tgcsize)) - 1))
	    error("Character constant overflow");
	val <<= tgcsize;
	val |= cchar(&cp, 0) & tgcmask;	/* Put into word */
	if (*cp == '\'')		/* Most common case, just one char */
	    break;
	if (!*cp)
	    {
	    int_error("trchrcon: Bad fmt");
	    return zerotok();
	    }
	}

    constant.ctype = inttype;

    constant.cvalue = val;
    return T_CCONST;
}

/* CCHAR(&cp) - parse a character from a string literal, char constant,
**	or quoted identifier.
**	Handles escape sequences, and converts values into target char set.
**	Input starts at 1st char of pointer, leaves pointer at first char
**	not translated into resulting value.
*/

static INT
cchar(char **acp, int wide)
{
    char *cp = *acp;
    unsigned INT c = (unsigned char)*cp;
    int status;

    if (c != '\\') {
        *acp = cp + 1;
        return c;
    }
    status = simple_escape_v64b(*++cp);
    if (status >= 0)
        c = status;
    else if (*cp >= '0' && *cp <= '7') {
        int n;
        OCT_ESCAPE_V64E(cp,c,n);
        if (!wide && c > 255) {
            if (!clevkcc) error("Char const exceeds 8 bits");
            else warn("Non-portable: char const exceeds 8 bits");
        }
        *acp = cp;
        return c;
    } else if (*cp=='u' || *cp=='U') {
        if (!ucn_decode_v66s(&cp, &c)) {
            error("Invalid universal character name");
            c = '?';
        } else if (!CSTD_HAS(CSTD_C99))
            error("Universal character name requires C99");
        *acp = cp;
        return ucn_exec_v66s(c, wide);
    } else if (*cp=='x') {
        int n = -1, d, overflow=0;
        char *first = ++cp;
        HEX_ESCAPE_V64E(cp,c,n,d,overflow,1);
        if (cp==first) {
            error("Need hex digit after \\x");
            c='\\';
        } else if (overflow)
            error("Hex constant overflow");
        *acp = cp;
        return c;
    }
    else if (*cp=='`' && clevkcc)
        c='`';
    else
        error("Unknown escape char (ignoring backslash): '\\%c'",*cp);
    *acp = cp+1;
    return c;
}
