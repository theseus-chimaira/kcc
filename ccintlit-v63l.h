/* Integer literal decoding at the cooked-token boundary.
** The accumulator has 71 value bits: high word 36, low word 35.
** All intermediate products fit in one native 36-bit word.
** The #if reader shares the arithmetic but retains its own grammar
** and preprocessing type rules.
*/
#ifndef CCINTLIT_V63L_H
#define CCINTLIT_V63L_H

static int
int_acc_v63l(unsigned INT *hip, unsigned INT *lop, int base, int digit)
{
    unsigned INT part, lo, hi, carry;

    /* Common small constants need just one multiply. */
    if (!*hip && *lop <= (PP_LO >> 4)) {
        *lop = *lop * base + digit;
        return 0;
    }
    part = (*lop & 0777777UL)*base + digit;
    lo = part & 0777777UL;
    part = (*lop >> 18)*base + (part >> 18);
    lo |= (part & 0377777UL) << 18;
    carry = part >> 17;
    part = (*hip & 0777777UL)*base + carry;
    hi = part & 0777777UL;
    part = (*hip >> 18)*base + (part >> 18);
    *hip = hi | ((part & 0777777UL) << 18);
    *lop = lo;
    return (part >> 18) != 0;
}

/* Return a pointer-free type descriptor, canonical words and deferred
** diagnostics. Explicit LL uses the actual wide sign bit, not the
** sign bit or overflow of an intermediate single-word conversion.
** Preserve KCC's historical int/long/unsigned narrow type policy.
*/
void
int_literal_v63l(char *spelling, struct kpt_int_v63l *lit)
{
    char buf[256], *p, *q;
    unsigned INT hi = 0, lo = 0, v;
    int base = 10, c, digit, any = 0, overflow = 0;
    int us = 0, ls = 0, wide;

    lit->kind = KPT_INT_SIGNED;
    lit->status = 0;
    lit->word[0] = lit->word[1] = 0;
    if (!spelling || !*spelling) {
        lit->status = KPT_INT_SUFFIX;
        return;
    }
    q = buf;
    for (p = spelling; *p && q < buf + sizeof(buf)-1; ++p)
        if (*p != '\'') *q++ = *p;
    *q = 0;
    if (*p) lit->status |= KPT_INT_TOOLONG;

    p = buf;
    if (*p == '0') {
        ++p;
        if (*p == 'x' || *p == 'X') { base = 16; ++p; }
        else if (*p == 'b' || *p == 'B') { base = 2; ++p; }
        else { base = 8; any = 1; }
    }
    while ((c = (unsigned char)*p) != 0) {
        if (c >= '0' && c <= '9') digit = c-'0';
        else if (c >= 'a' && c <= 'f') digit = c-'a'+10;
        else if (c >= 'A' && c <= 'F') digit = c-'A'+10;
        else break;
        if (digit >= base) break;
        overflow |= int_acc_v63l(&hi, &lo, base, digit);
        any = 1;
        ++p;
    }
    if (!any) {
        if (base == 16) lit->status |= KPT_INT_HEX;
        else if (base == 2) lit->status |= KPT_INT_BINARY;
        else lit->status |= KPT_INT_SUFFIX;
    }
    if (isdigit((unsigned char)*p)) {
        if (base == 2) {
            lit->status |= KPT_INT_BINDIGIT;
            return;
        }
        if (base == 8) {
            lit->status |= KPT_INT_OCTDIGIT;
            return;
        }
    }

    /* Accept U before or after a contiguous L/LL suffix, as before. */
    if (*p == 'u' || *p == 'U') { us = 1; ++p; }
    while (ls < 2 && (*p == 'l' || *p == 'L')) { ++ls; ++p; }
    if (!us && ls && (*p == 'u' || *p == 'U')) { us = 1; ++p; }
    if (*p) {
        lit->status |= !us && !ls && (*p == 'f' || *p == 'F')
            ? KPT_INT_FLOAT : KPT_INT_SUFFIX;
    }
    wide = ls == 2;
    if (wide) {
        lit->kind = us || (hi & PP_U) ? KPT_INT_ULL : KPT_INT_LL;
        /* Explicit nondecimal wide constants are bit patterns in the
        ** GNU compatibility dialect. Preserve the modulo-71-bit value
        ** but defer the dialect-specific diagnostic to the C lexer.
        ** Decimal and narrow overflow remain hard errors. */
        if (overflow) lit->status |= base != 10
            ? KPT_INT_WIDE_OVERFLOW_V65T : KPT_INT_OVERFLOW;
        lit->word[0] = (INT)lo;
        lit->word[1] = (INT)hi;
        return;
    }
    v = lo | ((hi & 1U) << 35);
    if (overflow || hi > 1) {
        lit->status |= KPT_INT_OVERFLOW;
        lit->kind = KPT_INT_ULONG;
    } else if (ls)
        lit->kind = us || (v & PP_U) ? KPT_INT_ULONG : KPT_INT_LONG;
    else if (us)
        lit->kind = KPT_INT_UNSIGNED;
    else if (v & PP_U)
        lit->kind = base == 10 ? KPT_INT_ULONG : KPT_INT_UNSIGNED;
    lit->word[0] = (INT)v;
}
/* Historical aligned() prefix parser. It intentionally differs
** from the integer suffix grammar. Values greater than four need
** only preserve the first value that exceeds four (at most 79). */
int
attralign_v63m(char *cp)
{
    int base, c, d, v;

    if (cp == NULL || *cp == '\0')
	return 0;
    base = 10;
    if (*cp == '0')
	{
	++cp;
	if (*cp == 'x' || *cp == 'X')
	    {
	    base = 16;
	    ++cp;
	    }
	else
	    base = 8;
	}
    v = 0;
    while ((c = (unsigned char)*cp) != '\0')
	{
	if (c >= '0' && c <= '9')
	    d = c - '0';
	else if (c >= 'a' && c <= 'f')
	    d = c - 'a' + 10;
	else if (c >= 'A' && c <= 'F')
	    d = c - 'A' + 10;
	else
	    break;
	if (d >= base)
	    break;
	v = v * base + d;
	if (v > 4)
	    return v;
	++cp;
	}
    return v;
}

#endif
