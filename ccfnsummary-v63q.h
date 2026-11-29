/* Function-level semantic summary. No machine-code state is needed.
** Shared by the integrated compiler and KPARSE, never compiled into
** split KGEN. Bits 0..15 are saturating divide counts; bits 16 and 17
** request AC16 preservation on <=KI and later CPUs respectively.
*/
#ifndef CC_FNSUMMARY_V63Q_H
#define CC_FNSUMMARY_V63Q_H

#define FNSUM_COUNTS_V63Q 0177777
#define FNSUM_EARLY_V63Q 0200000
#define FNSUM_LATE_V63Q 0400000
#define FNSUM_MASK_V63Q 0777777

#if !KCC_PHASE_GEN && !defined(FNSUM_CONSTANTS_ONLY_V63Q)
extern INT sizetype(TYPE *), sizeptobj(TYPE *);
/* FN_DIRECT_CALL_NO_SCRREG - True when direct call setup cannot use AC16.
** The direct GCC ABI path handles up to four one-word arguments entirely in
** AC1..AC4.  Register-copy cycles use a normal KCC virtual register, so the
** call setup itself no longer needs the dedicated AC16 output scratch.
** Argument expressions are still traversed by fn_needs_scrreg().
*/
static int
fn_direct_call_no_scrreg(NODE *n)
{
    NODE *a, *work[16];
    TYPE *p;
    int sp, nargs;

    if (n == NULL || n->Nleft == NULL || n->Nleft->Ntype == NULL)
	return 0;
    /* Indirect calls pin their target in AC16 while AC1..AC4 are loaded.
    ** The containing function must therefore preserve the ABI scratch AC.
    */
    if (n->Nleft->Nop != Q_IDENT)
	return 0;
    if (n->Nleft->Nop == Q_IDENT
      && (n->Nleft->Nid->Sflags & (TF_BLISS | TF_FORTRAN | TF_INTERRUPT)))
	return 0;

    p = n->Nleft->Ntype->Tproto;
    while (p && p->Tspec == TS_PARAM)
	p = p->Tproto;
    if (p && p->Tspec == TS_PARINF)
	return 0;

    a = n->Nright;
    if (a == NULL)
	return 1;

    sp = 0;
    nargs = 0;
    work[sp++] = a;
    while (sp > 0)
	{
	a = work[--sp];
	if (a == NULL)
	    continue;
	if (a->Nop == N_EXPRLIST)
	    {
	    if (sp + 2 > (int)(sizeof(work) / sizeof(work[0])))
		return 0;
	    work[sp++] = a->Nright;
	    work[sp++] = a->Nleft;
	    continue;
	    }
	if (++nargs > 12 || a->Ntype == NULL
	  || sizetype(a->Ntype) != 1)
	    return 0;
	}
    return 1;
}

/* FN_ADDR_INPUT - Find the expression gaddress() actually evaluates.
**
** Address formation for an aggregate does not evaluate the aggregate value.
** Return the one scalar expression that gaddress() feeds to genexpr(), or
** NULL when a plain identifier supplies the address directly.  Unknown forms
** stay conservative.
*/
static int
fn_addr_input(NODE *n, NODE **expr)
{
    while (n)
	{
	switch (n->Nop)
	    {
	    case Q_IDENT:
		*expr = NULL;
		return 1;

	    case Q_DOT:
		n = n->Nleft;
		continue;

	    case Q_MEMBER:
	    case N_PTR:
	    case Q_ASPLUS:
	    case Q_PLUS:
	    case Q_ASMINUS:
	    case Q_MINUS:
		*expr = n->Nleft;
		return 1;

	    default:
		return 0;
	    }
	}
    return 0;
}

/* FN_DIMODE_DIRECT_EXPR - Classify one AC16-free direct DImode tree.
** Return 1 when the tree is composed only of a consumed ABI pair, constants,
** and overlap-safe binary operations.  Return 0 for a constant-only tree and
** -1 for every other form.  The caller skips an accepted tree atomically.
*/
static int
fn_dimode_direct_expr(NODE *n)
{
    int l, r;

    if (n == NULL || n->Ntype == NULL || sizetype(n->Ntype) != 2)
	return -1;
    switch (n->Nop)
	{
	case Q_IDENT:
	    return (n->Nid && (n->Nid->Sflags & SF_ABICONSUME)) ? 1 : -1;
	case N_ICONST:
	    return 0;
	case Q_LSHFT:
	case Q_RSHFT:
	    l = fn_dimode_direct_expr(n->Nleft);
	    if (l <= 0 || n->Nright == NULL
	      || (n->Nright->Nop != Q_IDENT && n->Nright->Nop != N_ICONST))
		return -1;
	    return l;
	case Q_PLUS:
	case Q_MINUS:
	case Q_MPLY:
	case Q_ANDT:
	case Q_XORT:
	case Q_OR:
	    l = fn_dimode_direct_expr(n->Nleft);
	    r = fn_dimode_direct_expr(n->Nright);
	    if (l < 0 || r < 0)
		return -1;
	    return l || r;
	default:
	    return -1;
	}
}


/* Return nonzero when a DImode constant divisor is handled without the
** general restoring divider. */
static int
fn_dimode_simple_divisor(NODE *n)
{
    unsigned INT hi, lo;
    const unsigned INT himask = (unsigned INT)0777777777777ULL;
    const unsigned INT lomask = (unsigned INT)0377777777777ULL;

    if (n == NULL || n->Nop != N_ICONST)
        return 0;
    lo = (unsigned INT)n->Niconst;
    hi = n->Nflag & NF_WIDE ? (unsigned INT)n->n_var1.n_int :
        (!tisunsign(n->Ntype) && (lo & (lomask+1)) ? himask : 0);
    hi &= himask;
    lo &= lomask;

    /* Work in unsigned target limbs, not native long long arithmetic.
    ** The low limb is 35 bits, the high limb 36. */
    if (hi == himask && lo == lomask) return 1;
    if (hi & (lomask+1)) {
        hi = (-hi - (lo != 0)) & himask;
        lo = -lo & lomask;
    }
    return hi == 0 ? lo && !(lo & (lo-1)) :
        lo == 0 && !(hi & (hi-1));
}

/* Count general DImode divide/remainder nodes in one function.  This bounded
** tree walk is only a size-selection prepass; it creates no persistent
** dataflow or liveness state. */
static int
fn_dimode_divmod_count(NODE *root)
{
    NODE *work[128], *n;
    int sp, visits, counts, op, kind, shift, value;

    if (root == NULL)
        return 0;
    sp = 0;
    visits = 0;
    counts = 0;
    work[sp++] = root;
    while (sp > 0)
        {
        n = work[--sp];
        if (n == NULL)
            continue;
        if (++visits > 4096)
            return 0;       /* Stay conservative: keep dividers inline. */
        op = n->Nop;
        if ((op == Q_DIV || op == Q_MOD || op == Q_ASDIV || op == Q_ASMOD)
          && n->Ntype && tisdimode(n->Ntype)
          && !fn_dimode_simple_divisor(n->Nright))
            {
            kind = ((op == Q_MOD || op == Q_ASMOD) ? 1 : 0)
                 + (tspisunsigned(n->Ntype->Tspec) ? 2 : 0);
            shift = kind * 4;
            value = (counts >> shift) & 017;
            if (value < 017)
                counts += 1 << shift;
            }

        switch (op)
            {
            case Q_IDENT:
            case N_ICONST:
            case N_PCONST:
            case N_ECONST:
            case N_VCONST:
            case N_VLA:
            case N_VLARST:
            case N_RETADDR:
            case N_FCONST:
            case N_SCONST:
            case Q_BREAK:
            case Q_CONTINUE:
            case Q_GOTO:
                continue;
            default:
                break;
            }
        if (n->Nleft)
            {
            if (sp >= (int)(sizeof(work) / sizeof(work[0])))
                return 0;
            work[sp++] = n->Nleft;
            }
        if (n->Nright)
            {
            if (sp >= (int)(sizeof(work) / sizeof(work[0])))
                return 0;
            work[sp++] = n->Nright;
            }
        }
    return counts;
}

/* FN_NEEDS_SCRREG - Conservatively decide whether a function may use AC16.
**
** This is deliberately not a data-flow pass.  It uses a fixed work stack and
** a hard visit budget, so both host memory and compile time stay bounded when
** KCC self-hosts.  Any uncertain construct simply keeps the normal AC16 save.
*/
static int
fn_scrmask_v63q(NODE *root)
{
    NODE *work[128], *n;
    int sp, visits, op, mask;

    if (root == NULL)
	return 0;
    sp = 0;
    visits = 0;
    mask = 0;
    work[sp++] = root;
    while (sp > 0)
	{
	n = work[--sp];
	if (n == NULL)
	    continue;
	if (++visits > 4096)
	    return 3;

        /* Finalized polymorphic pointer operations use AC16 for the
        ** representation test, including on CPUs with hardware ADJBP.
        ** A void-to-byte cast can also select the encoded size at runtime.
        ** Be conservative for any self-describing pointer in the tree. */
        if (tismaybitptr(n->Ntype))
            return 3;
        if (n->Nop == N_CAST && n->Ntype &&
            tisbytepointer(n->Ntype) && n->Nleft &&
            n->Nleft->Ntype && n->Nleft->Ntype->Tspec == TS_PTR &&
            n->Nleft->Ntype->Tsubt &&
            n->Nleft->Ntype->Tsubt->Tspec == TS_VOID)
            return 3;

	/* N_DATA nodes inside a function describe automatic initializers.
	** The declaration wrapper itself emits no expression code and may carry
	** an aggregate type that would otherwise look like a multiword operation.
	** Scan only ordinary scalar initializer expressions.  Brace-enclosed or
	** multiword initializers stay conservative because genadata() uses bulk
	** load/store machinery for them.
	*/
	if (n->Nop == N_DATA)
	    {
	    NODE *d, *iz;

	    for (d = n; d && d->Nop == N_DATA; d = d->Nright)
		{
		if (d->Nleft == NULL || d->Nleft->Nright == NULL)
		    continue;
		iz = d->Nleft->Nright;
		if (iz->Nop == N_IZLIST || d->Nleft->Nleft == NULL
		  || d->Nleft->Nleft->Ntype == NULL
		  || sizetype(d->Nleft->Nleft->Ntype) != 1)
		    return 3;
		if (sp >= (int)(sizeof(work) / sizeof(work[0])))
		    return 3;
		work[sp++] = iz;
		}
	    continue;
	    }

	/* Address formation does not evaluate an aggregate value.  Follow the
	** same base-address cases as gaddress() so &array[i] and scalar members
	** reached through aggregate lvalues do not force an AC16 save merely
	** because their addressable object spans several words.
	*/
	if (n->Nop == N_ADDR ||
	    (n->Nop == Q_DOT && n->Nleft
	     && (n->Nleft->Nflag & NF_LVALUE) && n->Ntype
	     && sizetype(n->Ntype) == 1))
	    {
	    NODE *a = NULL;
	    NODE *addr = (n->Nop == N_ADDR) ? n->Nleft : n;

	    if (!fn_addr_input(addr, &a))
		return 3;
	    if (a)
		{
		if (sp >= (int)(sizeof(work) / sizeof(work[0])))
		    return 3;
		work[sp++] = a;
		}
	    if (n->Nop == Q_DOT && n->Nright)
		{
		if (sp >= (int)(sizeof(work) / sizeof(work[0])))
		    return 3;
		work[sp++] = n->Nright;
		}
	    continue;
	    }

	op = n->Nop;
	if (n->Ntype && sizetype(n->Ntype) > 1)
	    {
	    /* Accepted direct-pair expressions cannot reach an AC16-using
	    ** expansion.  Skip the complete tree so its constant children are
	    ** not mistaken for unrelated multiword operations.
	    */
	    if (fnabidirect && fn_dimode_direct_expr(n) > 0)
		continue;
	    return 3;
	    }

	if (op == N_FNCALL)
	    {
	    if (!fn_direct_call_no_scrreg(n))
		return 3;
	    /* A direct function identifier itself generates no code.  An
	    ** indirect target does, so scan that expression as well as the
	    ** argument tree for real AC16 users.
	    */
	    if (n->Nright)
		{
		if (sp >= (int)(sizeof(work) / sizeof(work[0])))
		    return 3;
		work[sp++] = n->Nright;
		}
	    if (n->Nleft->Nop != Q_IDENT)
		{
		NODE *a = NULL;

		if (!fn_addr_input(n->Nleft, &a))
		    return 3;
		if (a)
		    {
		    if (sp >= (int)(sizeof(work) / sizeof(work[0])))
			return 3;
		    work[sp++] = a;
		    }
		}
	    continue;
	    }
	switch (op)
	    {
	    case Q_IDENT:
	    case N_ICONST:
	    case N_PCONST:
	    case N_ECONST:
	    case N_VCONST:
	    case N_RETADDR:
                /* Scalar constants and identifiers are leaves. In
                ** particular a narrowed wide literal can retain its
                ** original high limb in the Nleft union slot. */
                continue;
	    case N_NODE:
	    case N_STATEMENT:
	    case Q_RETURN:
	    case Q_BREAK:
	    case Q_CONTINUE:
	    case Q_GOTO:
	    case Q_IF:
	    case Q_FOR:
	    case Q_DO:
	    case Q_WHILE:
	    case Q_CASE:
	    case Q_DEFAULT:
	    case N_LABEL:
	    case N_EXPRLIST:
	    case N_CAST:
	    case N_ADDR:
	    case N_PREINC:
	    case N_PREDEC:
	    case N_POSTINC:
	    case N_POSTDEC:
	    case Q_COMPL:
	    case Q_NOT:
	    case N_NEG:
	    case N_PTR:
	    case Q_DOT:
	    case Q_MEMBER:
	    case Q_PLUS:
	    case Q_MINUS:
	    case Q_LESS:
	    case Q_GREAT:
	    case Q_LEQ:
	    case Q_GEQ:
	    case Q_EQUAL:
	    case Q_NEQ:
	    case Q_ANDT:
	    case Q_XORT:
	    case Q_OR:
	    case Q_LAND:
	    case Q_LOR:
	    case Q_QUERY:
	    case Q_ASGN:
	    case Q_ASPLUS:
	    case Q_ASMINUS:
	    case Q_ASAND:
	    case Q_ASXOR:
	    case Q_ASOR:
	    case Q_LSHFT:
	    case Q_RSHFT:
	    case Q_ASLSH:
	    case Q_ASRSH:
	    case Q_MPLY:
	    case Q_ASMPLY:
	    case Q_DIV:
	    case Q_ASDIV:
	    case Q_MOD:
	    case Q_ASMOD:
	    case Q_SWITCH:
		if ((op == Q_DIV || op == Q_ASDIV
		  || op == Q_MOD || op == Q_ASMOD)
		  && n->Ntype && tspisunsigned(n->Ntype->Tspec))
		    return 3;
		break;
	    default:
		return 3;
	    }

	if ((op == N_PREINC || op == N_PREDEC ||
	     op == N_POSTINC || op == N_POSTDEC) &&
	    n->Ntype && tisbytepointer(n->Ntype) &&
	    n->Nleft && Register_Id(n->Nleft))
	    {
	    int steps = (int)sizeptobj(n->Ntype);

	    /* gincdec() emits small positive register byte-pointer steps as
	    ** IBP directly, so those trees do not touch the reserved AC16.
	    ** Negative and larger adjustments still use ADJBP and remain
	    ** conservative here.
	    */
            if ((op != N_PREINC && op != N_POSTINC) ||
                steps <= 0 || steps > 3)
                return 3;
            if (steps > 1)
                mask = 2;  /* Post-KI targets use ADJBP. */
	    }

	if ((op == Q_PLUS || op == Q_MINUS ||
	     op == Q_ASPLUS || op == Q_ASMINUS) &&
	    ((n->Nleft && n->Nleft->Ntype &&
	      tisbytepointer(n->Nleft->Ntype)) ||
	     (n->Nright && n->Nright->Ntype &&
	      tisbytepointer(n->Nright->Ntype))))
	    return 3;

	if (n->Nleft)
	    {
	    if (sp >= (int)(sizeof(work) / sizeof(work[0])))
		return 3;
	    work[sp++] = n->Nleft;
	    }
	if (n->Nright)
	    {
	    if (sp >= (int)(sizeof(work) / sizeof(work[0])))
		return 3;
	    work[sp++] = n->Nright;
	    }
	}
    return mask;
}

/* The bounded walkers preserve their separate conservative fallbacks.
** No new tree nodes, heap allocation, or persistent analysis tables. */
static INT
fn_summary_v63q(NODE *n)
{
    if (!n || n->Nop != N_FUNCTION) return 0;
    if (nerrors) return FNSUM_EARLY_V63Q | FNSUM_LATE_V63Q;
    return (INT)fn_dimode_divmod_count(n->Nright) |
        ((INT)fn_scrmask_v63q(n->Nright) << 16);
}
#endif
#endif
