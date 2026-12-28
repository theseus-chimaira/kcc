/* Shared side-effect analysis for KPARSE/KGEN.
 * Keep one implementation without linking the full expression folder in KGEN.
 * Included by exactly one evaluator translation unit per phase.
 */
#ifndef CCEVAL_SHARED_H
#define CCEVAL_SHARED_H

/* Address formation does not read the designated object. Walk through
 * direct aggregate members until the address actually needs a value
 * (e.g. the pointer in p->field or *p). Unknown lvalue extensions retain
 * their original evaluation.
 */
static NODE *
addr_effect_input(NODE *n)
{
    while (n && n->Nop == Q_DOT && (n->Nflag & NF_LVALUE))
        n = n->Nleft;
    if (n) {
        if (n->Nop == Q_IDENT)
            return NULL;
        if (n->Nop == Q_MEMBER || n->Nop == N_PTR)
            return n->Nleft;
    }
    return n;
}

int
sideffp(NODE *n)
{
    if (n == NULL)
        return 0;
    switch (TOKTYPE(n->Nop)) {
    case TKTY_RWOP:
        return 1;
    case TKTY_PRIMARY:
        switch (n->Nop) {
        case N_FNCALL:
            return 1;
        case Q_DOT:
            if (!(n->Nflag & NF_LVALUE))
                return sideffp(n->Nleft);
            /* FALLTHROUGH */
        case Q_MEMBER:
            if (tisanyvolat(n->Ntype))
                return 1;
            return sideffp(n->Nleft);
        case Q_IDENT:
            return tisanyvolat(n->Ntype);
        default:
            return 0;
        }
    case TKTY_UNOP:
        switch (n->Nop) {
        case N_POSTINC:
        case N_POSTDEC:
        case N_PREINC:
        case N_PREDEC:
            return 1;
        case N_PTR:
            if (tisvolatile(n->Ntype))
                return 1;
            break;
        case N_ADDR:
            return sideffp(addr_effect_input(n->Nleft));
        }
        return sideffp(n->Nleft);
    case TKTY_BOOLUN:
        return sideffp(n->Nleft);
    case TKTY_BINOP:
    case TKTY_BOOLOP:
        return sideffp(n->Nright) || sideffp(n->Nleft);
    case TKTY_ASOP:
        return 1;
    case TKTY_TERNARY:
        if (sideffp(n->Nleft))
            return 1;
        n = n->Nright;
        return (n->Nright != NULL && sideffp(n->Nright)) ||
            (n->Nleft != NULL && sideffp(n->Nleft));
    case TKTY_SEQ:
        do {
            if (sideffp(n->Nright))
                return 1;
        } while ((n = n->Nleft) != NULL);
        return 0;
    default:
        int_warn("sideffp: bad op %N", n);
        return 1;
    }
}

#endif
