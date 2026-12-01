/* Shared side-effect analysis for KPARSE/KGEN.
 * Keep one implementation without linking the full expression folder in KGEN.
 * Included by exactly one evaluator translation unit per phase.
 */
#ifndef CCEVAL_SHARED_H
#define CCEVAL_SHARED_H

int
sideffp(NODE *n)
{
    if (n == NULL)
        return 0;
    switch (TOKTYPE_V67C(n->Nop)) {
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
            switch (n->Nleft->Nop) {
            case Q_IDENT:
                return 0;
            case Q_DOT:
            case Q_MEMBER:
            case N_PTR:
                return sideffp(n->Nleft->Nleft);
            }
            break;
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
