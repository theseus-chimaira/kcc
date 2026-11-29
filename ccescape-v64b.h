/* Common simple C escapes. Both the #if character evaluator and
** ordinary literal lexer use the same mapping. Numeric escapes and
** dialect-dependent recovery remain the responsibility of the caller.
** The small packed table avoids a sparse instruction switch. */
#ifndef CCESCAPE_V64B_H
#define CCESCAPE_V64B_H
static int
simple_escape_v64b(int c)
{
    static const char pairs[] = {
        'a', 07, 'b', '\b', 'f', '\f', 'n', '\n',
        'r', '\r', 't', '\t', 'v', '\v',
        '"', '"', '\\', '\\', '\'', '\'', '?', '?', 0
    };
    const char *p;
    for (p=pairs; *p; p+=2)
        if (*p==c) return (unsigned char)p[1];
    return -1;
}
#endif
