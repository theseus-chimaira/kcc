#ifndef KCC_CCPHASE_H
#define KCC_CCPHASE_H

/*
 * Compact KCC preprocessor phase stream.
 *
 * The stream is byte-oriented.  Native KCC chars are 9 bits, so every
 * format byte (0..255) fits without translation while token spellings
 * remain ordinary source characters.
 *
 * Header: 'K' 'P' 'T' 'B'
 *
 * Token record:
 *   token byte, 16-bit big-endian payload length, payload bytes.
 *
 * T_FCONST payload is 13 octets: type, deferred diagnostic, hex flag,
 * then two unsigned 36-bit words, five octets each, most significant
 * first. No TYPE pointers or host floating values cross this boundary.
 * T_ICONST payload: kind, five octets of value,
 * five further octets of high word for LL/ULL.
 * Narrow values use 36 bits; the wide low limb uses only 35.
 * Deferred integer errors precede the token as lexical events.
 * Keyword record (253): one reserved-word token code. Original
 * spelling is consumed by the producer's attribute scanner.
 * Attribute events (252): event code followed by a bounded operand.
 * Lexical error events carry text, or the spelling for bad hex/binary.
 * Events are applied only by the C lexer, at their source location.
 * Location record:
 *   byte 255, 18-bit file line, 18-bit total line, 18-bit page,
 *   18-bit page line, 16-bit filename length, filename bytes.
 *
 * T_EOF is a normal zero-payload token and terminates the stream.
 */
#define KCC_PHASE_MAGIC_0 'K'
#define KCC_PHASE_MAGIC_1 'P'
#define KCC_PHASE_MAGIC_2 'T'
#define KCC_PHASE_MAGIC_3 'B'
#define KCC_PHASE_LOCATION 255
#define KPT_KEYWORD_V63S 253
#define KPT_ATTR_EVENT_V63T 252
enum {
    ATTR_BARRIER_V63T, ATTR_NORETURN_V63T, ATTR_NOINLINE_V63T,
    ATTR_PACKED_V63T, ATTR_ALIGN_V63T, ATTR_WIDTH_V63T,
    ATTR_BAD_SYNTAX_V63T, ATTR_BAD_WIDTH_V63T, ATTR_BAD_ARG_V63T,
    ATTR_UNKNOWN_V63T, ATTR_UNSUPPORTED_V63T,
    ATTR_LEX_ERROR_V64G, ATTR_LEX_HEX_V64G, ATTR_LEX_BINARY_V64G,
    ATTR_LEX_WIDE_OVERFLOW_V65T, ATTR_NOINSTR_V66F
};
enum {
    KPT_ATTR_UNKNOWN, KPT_ATTR_NORETURN, KPT_ATTR_NOINLINE,
    KPT_ATTR_PACKED, KPT_ATTR_SIZE, KPT_ATTR_ALIGNED,
    KPT_ATTR_IGNORED, KPT_ATTR_UNSUPPORTED, KPT_ATTR_NOINSTR_V66F
};
#define KCC_PHASE_MAX_PAYLOAD 65535U

enum { KPT_FP_DOUBLE, KPT_FP_FLOAT, KPT_FP_LONGDOUBLE };
enum { KPT_FP_OK, KPT_FP_BAD, KPT_FP_OVERFLOW_F, KPT_FP_OVERFLOW_D };
#define KPT_FP_BYTES 13
struct kpt_float_v63k {
    int kind, status, hex;
    INT word[2];
};

enum {
    KPT_INT_SIGNED, KPT_INT_UNSIGNED, KPT_INT_LONG, KPT_INT_ULONG,
    KPT_INT_LL, KPT_INT_ULL
};
#define KPT_INT_TOOLONG 1
#define KPT_INT_HEX 2
#define KPT_INT_BINARY 4
#define KPT_INT_BINDIGIT 8
#define KPT_INT_OCTDIGIT 16
#define KPT_INT_SUFFIX 32
#define KPT_INT_FLOAT 64
#define KPT_INT_OVERFLOW 128
#define KPT_INT_WIDE_OVERFLOW_V65T 256 /* Explicit nondecimal LL bit pattern */
#define KPT_INT_PREFIX(kind) ((kind) >= KPT_INT_LL ? 11U : 6U)
struct kpt_int_v63l {
    int kind, status;
    INT word[2];
};
extern int attralign_v63m(char *);
extern void int_literal_v63l(char *, struct kpt_int_v63l *);

#endif
