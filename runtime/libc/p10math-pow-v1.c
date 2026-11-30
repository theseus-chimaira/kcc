/* Power for finite PDP-10 D-format.  Keep the binary exponent separate
 * from the significand so intermediate powers cannot wrap its exponent
 * field.  No heap or writable tables; only the optional errno object. */
#include <math.h>
#include <errno.h>
#include "p10math-df-v1.h"

/* 0 = noninteger, 1 = odd integer, 2 = even integer.  Input is positive. */
static int
integer_kind(const p10math_df_v1 *bits)
{
    int e, n;
    unsigned long lane, mask;

    e = p10math_exponent_v1(bits);
    if (e <= 0)
        return 0;
    if (e > 62)
        return 2;
    n = 62 - e;
    if (n >= 35) {
        if (bits->w[1])
            return 0;
        n -= 35;
        lane = bits->w[0] & P10DF_FRAC_V1;
    } else
        lane = bits->w[1];
    mask = (1UL << n) - 1UL;
    if (lane & mask)
        return 0;
    return ((lane >> n) & 1UL) ? 1 : 2;
}

/* Return a positive mantissa in [1/2,1) and accumulate its exponent. */
static double
normalize(double value, int *exponent)
{
    p10math_df_v1 bits;

    bits.d = value;
    *exponent += p10math_exponent_v1(&bits);
    bits.w[0] = (bits.w[0] & P10DF_FRAC_V1) | (128UL << 27);
    bits.w[1] &= P10DF_LOW_V1;
    return bits.d;
}

static double
range_result(int overflow, int negative)
{
    errno = ERANGE;
    if (!overflow)
        return 0.0;
    return negative ? -HUGE_VAL : HUGE_VAL;
}

/* Apply an exponent without doing arithmetic outside the finite range. */
static double
pack_result(double value, int exponent, int negative)
{
    p10math_df_v1 bits;

    bits.d = normalize(value, &exponent);
    if (exponent > 127 || exponent < -128)
        return range_result(exponent > 127, negative);
    bits.w[0] = (bits.w[0] & P10DF_FRAC_V1) |
                ((unsigned long)(exponent + 128) << 27);
    return negative ? -bits.d : bits.d;
}

/* Exact powers of two and small integral powers avoid log/exp entirely.
 * The bound on n also bounds the separately accumulated exponents. */
static double
integer_power(double value, unsigned int n, int inverse, int negative)
{
    double base, result;
    int be = 0, re = 1;

    base = normalize(value, &be);
    result = 0.5;
    if (inverse) {
        be = -be;
        base = normalize(1.0 / base, &be);
    }
    while (n) {
        if (n & 1U) {
            re += be;
            result = normalize(result * base, &re);
        }
        n >>= 1;
        if (n) {
            be *= 2;
            base = normalize(base * base, &be);
        }
    }
    return pack_result(result, re, negative);
}

/* log2(x) = e + 2/ln(2) * atanh((m-1)/(m+1)).  Reduction to
 * [sqrt(1/2),sqrt(2)] bounds |t| by 0.172.  The 17-term series
 * has relative truncation error below 2^-80 in exact arithmetic.
 * Horner evaluation avoids tiny intermediate powers. */
static double
log2_positive(double value)
{
    double m, t, q, p;
    int e = 0, i;

    m = normalize(value, &e);
    if (m < 0.7071067811865475244008443621) {
        m *= 2.0;
        --e;
    }
    t = (m - 1.0) / (m + 1.0);
    if (t > -0x1p-32 && t < 0x1p-32)
        return (double)e + 2.885390081777926814719849362 * t;
    q = t * t;
    p = 1.0 / 33.0;
    for (i = 15; i >= 1; --i)
        p = 1.0 / (double)(2 * i + 1) + q * p;
    return (double)e + (2.885390081777926814719849362 * t) * (1.0 + q * p);
}

/* Reduce to a fractional binary exponent in [-1/2,1/2].  Twenty
 * terms of exp(f*ln(2)) give an absolute truncation error below
 * 2^-90; the result is then scaled by editing the exponent field. */
static double
exp2_bounded(double value, int negative)
{
    double f, a, p;
    int k, i;

    if (value >= 127.0 || value < -129.0)
        return range_result(value >= 127.0, negative);
    k = (int)value;
    f = value - (double)k;
    if (f > 0.5) {
        ++k;
        f -= 1.0;
    } else if (f < -0.5) {
        --k;
        f += 1.0;
    }
    p = 1.0;
    if (f <= -0x1p-64 || f >= 0x1p-64) {
        a = f * 0.6931471805599453094172321215;
        for (i = 20; i > 0; --i)
            p = 1.0 + a * p / (double)i;
    }
    return pack_result(p, k, negative);
}

double
pow(double base, double exponent)
{
    p10math_df_v1 x, y;
    int base_negative, inverse, kind, negative, down;
    double l, z;

    base_negative = p10math_magnitude_v1(base, &x);
    inverse = p10math_magnitude_v1(exponent, &y);
    if (y.d == 0.0)
        return 1.0;
    if (x.d == 0.0)
        return inverse ? range_result(1, 0) : 0.0;
    kind = integer_kind(&y);
    if (base_negative && !kind) {
        errno = EDOM;
        return 0.0;
    }
    negative = base_negative && kind == 1;
    if (x.d == 1.0)
        return negative ? -1.0 : 1.0;
    if (kind && y.d <= 1024.0)
        return integer_power(x.d, (unsigned int)y.d, inverse, negative);

    l = log2_positive(x.d);
    down = (l < 0.0) != inverse;
    if (l < 0.0)
        l = -l;
    /* Check before multiplying: a huge y must not overflow the
     * intermediate, and a tiny product rounds pow to one. */
    if (y.d > 130.0 / l)
        return range_result(!down, negative);
    if (y.d < 0x1p-66 / l)
        return negative ? -1.0 : 1.0;
    z = y.d * l;
    return exp2_bounded(down ? -z : z, negative);
}
