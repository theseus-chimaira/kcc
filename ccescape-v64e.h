/* Numeric escape loops shared by the lexer and #if evaluator.
** Expand in place on the small native machine: passing several
** pointers to an out-of-line scanner costs more than the loop.
** All arguments must be local variables without side effects.
** A negative count permits an unbounded hexadecimal escape.
** The #if evaluator needs only the low nine bits and does not
** diagnose overflow; its caller passes check=0.
*/
#ifndef CCESCAPE_V64E_H
#define CCESCAPE_V64E_H
#define OCT_ESCAPE_V64E(p,v,n) do { \
    (v) = 0; \
    (n) = 3; \
    while ((n)-- && *(p)>='0' && *(p)<='7') \
        (v) = ((v)<<3) + *(p)++ - '0'; \
} while (0)

#if defined(__COMPILER_KCC__)
#define ESC_WORD_V64E(v) (v)
#else
#define ESC_WORD_V64E(v) ((v) & 0777777777777ULL)
#endif

#define HEX_ESCAPE_V64E(p,v,n,d,overflow,check) do { \
    (v) = 0; \
    while ((n) && (unsigned char)*(p)<=0177 && \
           ((d)=toint(*(p)))>=0) { \
        if ((check) && ((v)&((unsigned INT)017<<(TGSIZ_INT-4)))) \
            (overflow)=1; \
        (v)=ESC_WORD_V64E(((unsigned INT)(v)<<4)+(d)); \
        ++(p); \
        --(n); \
    } \
} while (0)
#endif
