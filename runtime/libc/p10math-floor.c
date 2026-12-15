/* Exact floor for finite PDP-10 D-format values.  Truncate fraction bits
 * directly, so even values beyond the range of a native integer work. */
#include <math.h>
#include "p10math-df.h"

double
floor(double value)
{
    p10math_df bits;
    unsigned long mask, lost;
    int negative, exponent, fraction;

    negative = p10math_magnitude(value, &bits);
    if (!(bits.w[0] & P10DF_FRAC) && !bits.w[1])
        return 0.0;
    exponent = p10math_exponent(&bits);
    if (exponent <= 0)
        return negative ? -1.0 : 0.0;
    if (exponent >= 62)
        return value;
    fraction = 62 - exponent;
    if (fraction >= 35) {
        mask = (1UL << (fraction - 35)) - 1UL;
        lost = (bits.w[0] & mask) | bits.w[1];
        bits.w[0] &= ~mask;
        bits.w[1] = 0;
    } else {
        mask = (1UL << fraction) - 1UL;
        lost = bits.w[1] & mask;
        bits.w[1] &= ~mask;
    }
    if (!lost)
        return value;
    /* A fractional negative value rounds to the next lower integer.
     * The truncated magnitude plus one is exactly representable. */
    return negative ? -bits.d - 1.0 : bits.d;
}
