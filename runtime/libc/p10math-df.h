/* Internal operations on normalized finite 62-bit D-format values.
 * The low word's redundant sign bit is not part of the fraction. */
#define P10DF_SIGN 0400000000000UL
#define P10DF_LOW 0377777777777UL
#define P10DF_FRAC 0777777777UL
#define P10DF_WORD 0777777777777UL

typedef union {
    double d;
    unsigned long w[2];
} p10math_df;

static int
p10math_magnitude(double value, p10math_df *bits)
{
    int negative;

    bits->d = value;
    negative = (bits->w[0] & P10DF_SIGN) != 0;
    bits->w[1] &= P10DF_LOW;
    if (negative) {
        bits->w[1] = (0UL - bits->w[1]) & P10DF_LOW;
        bits->w[0] = (~bits->w[0] + (bits->w[1] == 0)) & P10DF_WORD;
    }
    return negative;
}

static int
p10math_exponent(const p10math_df *bits)
{
    return (int)((bits->w[0] >> 27) & 255UL) - 128;
}
