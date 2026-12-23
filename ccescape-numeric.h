/* Numeric escape loops shared by the lexer and #if evaluator.
** Expand in place on the small native machine: passing several
** pointers to an out-of-line scanner costs more than the loop.
** All arguments must be local variables without side effects.
** A negative count permits an unbounded hexadecimal escape.
** The #if evaluator needs only the low nine bits and does not
** diagnose overflow; its caller passes check=0.
*/
#ifndef CCESCAPE_NUMERIC_H
#define CCESCAPE_NUMERIC_H
#define OCT_ESCAPE(p,v,n) do { \
    (v) = 0; \
    (n) = 3; \
    while ((n)-- && *(p)>='0' && *(p)<='7') \
        (v) = ((v)<<3) + *(p)++ - '0'; \
} while (0)

#if defined(__COMPILER_KCC__)
#define ESC_WORD(v) (v)
#else
#define ESC_WORD(v) ((v) & 0777777777777ULL)
#endif

#define HEX_ESCAPE(p,v,n,d,overflow,check) do { \
    (v) = 0; \
    while ((n) && (unsigned char)*(p)<=0177 && \
           ((d)=toint(*(p)))>=0) { \
        if ((check) && ((v)&((unsigned INT)017<<(TGSIZ_INT-4)))) \
            (overflow)=1; \
        (v)=ESC_WORD(((unsigned INT)(v)<<4)+(d)); \
        ++(p); \
        --(n); \
    } \
} while (0)
/* UCN syntax is shared by ordinary literals and preprocessor character
** constants. Consume exactly four/eight hexadecimal digits, never an
** adjacent literal character. Keep the decoded value in a target word.
** Invalid source escapes are diagnosed by the caller. */
static int
ucn_decode(char **text, unsigned INT *value)
{
    char *p = *text;
    int n = *p++ == 'u' ? 4 : 8;
    int d;
    unsigned INT v = 0;
    while (n && (unsigned char)*p <= 0177 && (d = toint(*p)) >= 0) {
        v = (v << 4) + d;
        ++p;
        --n;
    }
    *text = p;
    *value = v;
    return !n && v <= 0x10ffffL && (v < 0xd800L || v > 0xdfffL)
        && (v >= 0xa0 || v == 0x24 || v == 0x40 || v == 0x60);
}

/* Only literal consumers need execution character mapping. */
#ifdef CCESCAPE_LITERAL_EXEC
/* The single-byte execution set uses the code point where representable.
** C99 translation phase 5 permits a nonzero implementation-defined
** replacement for unrepresentable source characters. Do not truncate. */
static unsigned INT
ucn_exec(unsigned INT value, int wide)
{
    return wide || value <= (unsigned INT)tgcmask ? value : '?';
}
#endif
#endif
