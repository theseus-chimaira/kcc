/* Context-independent GNU attribute spelling classification.  Only
** KCPP and the integrated lexer need this table. The split parser
** receives a hint; ordinary identifier lookup and declaration
** attachment remain unchanged. No diagnostics are emitted here. */
#ifndef CCATTR_V63R_H
#define CCATTR_V63R_H
static int
attrclass_v63r(const char *s, unsigned int n)
{
    static const struct {
        const char *name;
        int kind;
    } names[] = {
        {"alias", KPT_ATTR_UNSUPPORTED},
        {"aligned", KPT_ATTR_ALIGNED},
        {"always_inline", KPT_ATTR_IGNORED},
        {"cold", KPT_ATTR_IGNORED},
        {"common", KPT_ATTR_UNSUPPORTED},
        {"const", KPT_ATTR_IGNORED},
        {"constructor", KPT_ATTR_UNSUPPORTED},
        {"deprecated", KPT_ATTR_IGNORED},
        {"destructor", KPT_ATTR_UNSUPPORTED},
        {"dllexport", KPT_ATTR_UNSUPPORTED},
        {"dllimport", KPT_ATTR_UNSUPPORTED},
        {"format", KPT_ATTR_IGNORED},
        {"format_arg", KPT_ATTR_IGNORED},
        {"hot", KPT_ATTR_IGNORED},
        {"malloc", KPT_ATTR_IGNORED},
        {"mode", KPT_ATTR_UNSUPPORTED},
        {"no_instrument_function", KPT_ATTR_NOINSTR_V66F},
        {"nocommon", KPT_ATTR_UNSUPPORTED},
        {"noinline", KPT_ATTR_NOINLINE},
        {"noreturn", KPT_ATTR_NORETURN},
        {"packed", KPT_ATTR_PACKED},
        {"pure", KPT_ATTR_IGNORED},
        {"section", KPT_ATTR_UNSUPPORTED},
        {"size", KPT_ATTR_SIZE},
        {"unused", KPT_ATTR_IGNORED},
        {"used", KPT_ATTR_UNSUPPORTED},
        {"visibility", KPT_ATTR_UNSUPPORTED},
        {"warn_unused_result", KPT_ATTR_IGNORED},
        {"weak", KPT_ATTR_UNSUPPORTED},
    };
    int lo = 0, hi = sizeof(names)/sizeof(names[0]), mid, cmp;

    /* Strip the GNU double-underscore spelling without copying it. */
    if (n >= 4 && s[0]=='_' && s[1]=='_' &&
        s[n-2]=='_' && s[n-1]=='_') {
        s += 2;
        n -= 4;
    }
    if (!n || n > sizeof("no_instrument_function")-1)
        return KPT_ATTR_UNKNOWN;
    while (lo < hi) {
        mid = lo + (hi-lo)/2;
        cmp = strncmp(s,names[mid].name,n);
        if (!cmp) {
            if (!names[mid].name[n]) return names[mid].kind;
            cmp = -1;
        }
        if (cmp < 0) hi = mid;
        else lo = mid+1;
    }
    return KPT_ATTR_UNKNOWN;
}
#endif
