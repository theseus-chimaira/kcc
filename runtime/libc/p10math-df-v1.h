/* Internal operations on normalized finite 62-bit D-format values.
 * The low word's redundant sign bit is not part of the fraction. */
#define P10DF_SIGN_V1 0400000000000UL
#define P10DF_LOW_V1 0377777777777UL
#define P10DF_FRAC_V1 0777777777UL
#define P10DF_WORD_V1 0777777777777UL

typedef union {
    double d;
    unsigned long w[2];
} p10math_df_v1;

static int
p10math_magnitude_v1(double value, p10math_df_v1 *bits)
{
    int negative;

    bits->d = value;
    negative = (bits->w[0] & P10DF_SIGN_V1) != 0;
    bits->w[1] &= P10DF_LOW_V1;
    if (negative) {
        bits->w[1] = (0UL - bits->w[1]) & P10DF_LOW_V1;
        bits->w[0] = (~bits->w[0] + (bits->w[1] == 0)) & P10DF_WORD_V1;
    }
    return negative;
}

static int
p10math_exponent_v1(const p10math_df_v1 *bits)
{
    return (int)((bits->w[0] >> 27) & 255UL) - 128;
}
