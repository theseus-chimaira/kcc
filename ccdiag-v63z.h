/* Streaming compiler-phase diagnostics: emit directly, without a message-sized buffer.
 * Included by CCERR only. Preserve the historical compiler format
 * extensions and the standard integer/string subset of EDEFARG.
 */
static void
diagpad_v63z(FILE *fp, int ch, int n)
{
    while (n-- > 0) fputc(ch, fp);
}

static void
diagstr_v63z(FILE *fp, char *s, int width, int prec, int left)
{
    int len, pad;
    if (!s) s = "(null)";
    len = strlen(s);
    if (prec >= 0 && len > prec) len = prec;
    pad = width - len;
    if (!left) diagpad_v63z(fp, ' ', pad);
    while (len-- > 0) fputc((unsigned char)*s++, fp);
    if (left) diagpad_v63z(fp, ' ', pad);
}

static void
diagnum_v63z(FILE *fp, unsigned long val, int sign, int base, int upper,
             int width, int prec, int left, int alt, int zero)
{
    char num[32], *digits;
    int n = 0, zeros, pad, pfx = 0;
    unsigned long v = val;
    digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    do {
        num[n++] = digits[v % (unsigned long)base];
        v /= (unsigned long)base;
    } while (v);
    if (prec == 0 && !val) n = 0;
    if (alt && base == 8 && (!n || num[n-1] != '0')) pfx = 1;
    else if (alt && base == 16 && val) pfx = 2;
    zeros = prec > n ? prec - n : 0;
    pad = width - n - zeros - (sign != 0) - pfx;
    if (zero && !left && prec < 0 && pad > 0) {
        zeros += pad;
        pad = 0;
    }
    if (!left) diagpad_v63z(fp, ' ', pad);
    if (sign) fputc(sign, fp);
    if (pfx) fputc('0', fp);
    if (pfx == 2) fputc(upper ? 'X' : 'x', fp);
    diagpad_v63z(fp, '0', zeros);
    while (n) fputc(num[--n], fp);
    if (left) diagpad_v63z(fp, ' ', pad);
}

/* Read one format field. The pointer advances past the conversion. */
static char *
diagfield_v63z(FILE *fp, char *fmt, va_list *ap)
{
    int left = 0, sign = 0, alt = 0, zero = 0, width = 0;
    int prec = -1, typ = 0, c, base;
    unsigned long v;
    long sv;
    char tmp[2];
    for (;;) {
        switch (*fmt) {
        case '-': left = 1; break;
        case '+': sign = '+'; break;
        case ' ': if (sign != '+') sign = ' '; break;
        case '#': alt = 1; break;
        case '0': zero = 1; break;
        default: goto flags_done;
        }
        ++fmt;
    }
flags_done:
    while (*fmt >= '0' && *fmt <= '9')
        width = width * 10 + *fmt++ - '0';
    if (*fmt == '.') {
        ++fmt;
        prec = 0;
        while (*fmt >= '0' && *fmt <= '9')
            prec = prec * 10 + *fmt++ - '0';
    }
    if (*fmt == 'h' || *fmt == 'l' || *fmt == 'L') typ = *fmt++;
    c = *fmt;
    if (c) ++fmt;
    switch (c) {
    case 's':
        diagstr_v63z(fp, va_arg(*ap, char *), width, prec, left);
        break;
    case 'c':
        tmp[0] = (char)va_arg(*ap, int);
        tmp[1] = 0;
        diagstr_v63z(fp, tmp, width, prec, left);
        break;
    case 'i': case 'd':
        sv = typ == 'l' ? va_arg(*ap, long) : (long)va_arg(*ap, int);
        if (sv < 0) {
            sign = '-';
            v = (unsigned long)(-(sv + 1)) + 1;
        } else v = (unsigned long)sv;
        diagnum_v63z(fp, v, sign, 10, 0, width, prec, left, alt, zero);
        break;
    case 'u': case 'o': case 'x': case 'X':
        v = typ == 'l' ? va_arg(*ap, unsigned long) :
            (unsigned long)va_arg(*ap, unsigned int);
        base = c == 'o' ? 8 : c == 'u' ? 10 : 16;
        diagnum_v63z(fp, v, 0, base, c == 'X', width, prec, left, alt, zero);
        break;
    case 'f': case 'e': case 'E': case 'g': case 'G':
        if (typ == 'L') (void)va_arg(*ap, long double);
        else (void)va_arg(*ap, double);
        diagstr_v63z(fp, "<float>", width, prec, left);
        break;
    default:
        fputc('%', fp);
        if (c) fputc(c, fp);
        break;
    }
    return fmt;
}

static void
diag_v63z(FILE *fp, char *fmt, va_list ap)
{
    va_list aq;
    NODE *n;
    SYMBOL *s;
    char *str;
    int c, max;
    va_copy(aq, ap);
    while (*fmt) {
        c = (unsigned char)*fmt++;
        if (c != '%') {
            fputc(c, fp);
            continue;
        }
        switch (*fmt) {
        case '%':
            fputc('%', fp);
            ++fmt;
            break;
        case 'E':
            fmt = va_arg(aq, char *);
            break;
        case 'N':
            ++fmt;
            n = va_arg(aq, NODE *);
#if KCC_PHASE_OPT
            (void)n;
            fputs("(node unavailable in this phase)", fp);
#else
            fprintf(fp, "(node %d: %d=%s)", nodeidx(n),
                    (int)n->Nop, tokname(n->Nop));
#endif
            break;
        case 'Q':
            ++fmt;
            c = va_arg(aq, int);
            fprintf(fp, "(token %d=%s)", c, tokname(c));
            break;
        case 'S':
            ++fmt;
            s = va_arg(aq, SYMBOL *);
            str = s->Sname;
            c = '"';
            max = IDENTSIZE-1;
            switch (*str) {
            case SPC_IDQUOT:
                c = '`';
                /* FALLTHROUGH */
            case SPC_SMEM: case SPC_TAG: case SPC_LABEL:
                ++str;
                --max;
                break;
            }
            fputc(c, fp);
            while (max-- > 0 && *str) fputc((unsigned char)*str++, fp);
            fputc(c, fp);
            break;
        default:
            fmt = diagfield_v63z(fp, fmt, &aq);
            break;
        }
    }
    va_end(aq);
}

/* Keep job prefixes and message newline identical to the buffered path. */
static void
diagjob_v63z(FILE *fp, char *prefix, char *fmt, va_list ap)
{
    fputs(prefix, fp);
    diag_v63z(fp, fmt, ap);
    fputc('\n', fp);
}
