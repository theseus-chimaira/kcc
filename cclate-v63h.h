/* Final local peepholes. No virtual registers, label reference counts,
** or cross-block state. Keep physical skip slots and NOP holes.
** The producer supplies semantic flush boundaries. Capacity drains may
** join the same bounded window; fixed expansions remain outside it.
*/
#ifndef CCLATE_V63H_H
#define CCLATE_V63H_H
#define CCLATE_PAIR_EA_V66D 1
/* Native double transfers read the pair and compute the EA before
** updating it. Sequential scalar transfers need not do so. An
** arbitrary index can reach AC memory, where the first transfer can
** change a later source or the second effective address.
** Direct object symbols and valid SP-relative stack slots refer to
** ordinary storage by the producer ABI. An absolute pair must not
** wrap at the end of the local address space. */
static int
late_pair_mem_v66d(PCODE *p)
{
    if (p->Pindex == R_SP && !p->Pptr)
        return p->Poffset >= -0400000L && p->Poffset < 0377777L;
    if (p->Pindex)
        return 0;
    if (p->Pptr)
        return 1;
    return p->Poffset >= NREGS && p->Poffset < 0777777L;
}

/* Return 1 when both slots are final. Otherwise the second slot
** remains the first candidate for the next pair. */
static int
late_pair_v63h(PCODE *p, PCODE *q)
{
		/* Idempotent bit clearing is sometimes requested independently by
		** two DImode normalization paths.  An immediately repeated TLZ on
		** the same AC with the same mask cannot change the value again.
		*/
		if (p->Pop == P_TLZ && q->Pop == P_TLZ
		  && (p->Ptype & ~PTF_SKIPPED) == PTA_RCONST
		  && (q->Ptype & ~PTF_SKIPPED) == PTA_RCONST
		  && p->Preg == q->Preg && p->Pvalue == q->Pvalue
		  && !prevskips(p) && !prevskips(q))
		    {
		    q->Pop = P_NOP;
		    return 1;
		    }

		if (p->Pop == P_MOVE && q->Pop == P_AND
		  && p->Preg == q->Preg && !prevskips(p) && !prevskips(q)
		  && q->Ptype == (PTA_RCONST+PTF_IMM)
		  && q->Pvalue == ((INT)0777777000000))
		    {
		    p->Pop = P_HLLZ;
		    q->Pop = P_NOP;
		    return 1;
		    }


        /* Adjacent register copies form a double-word copy only when
        ** the first destination does not overwrite the second source. */
        if (tgmachuse.dmovx
          && p->Pop == P_MOVE && q->Pop == P_MOVE
          && !prevskips(p) && !prevskips(q)
          && p->Ptype == PTA_REGIS && q->Ptype == PTA_REGIS
          && q->Preg == p->Preg + 1 && q->Pr2 == p->Pr2 + 1
          && p->Preg != q->Pr2) {
            p->Pop = P_DMOVE;
            q->Pop = P_NOP;
            return 1;
        }

        /* A reverse-ordered adjacent load can also use native DMOVE.
        ** Keep this target-specific: on PDP-6/KA10, preserving the scalar
        ** order gives the older peephole passes more useful opportunities.
        */
        if (tgmachuse.dmovx
          && p->Pop == P_MOVE && q->Pop == P_MOVE
          && !prevskips(p) && !prevskips(q)
          && p->Ptype == PTA_MINDEXED && q->Ptype == PTA_MINDEXED
          && p->Preg == q->Preg + 1 && p->Pptr == q->Pptr
          && p->Pindex == q->Pindex && p->Poffset == q->Poffset + 1
          && q->Pindex != q->Preg && q->Pindex != p->Preg
          && late_pair_mem_v66d(q)) {
            q->Pop = P_DMOVE;
            p->Pop = P_NOP;
            return 1;
        }

		/* Adjacent full-word pairs are native double-word transfers.
		** On PDP-6/KA10 CCOUT expands these back into two ordered MOVEs;
		** KI10 and later can use DMOVE/DMOVEM directly.
		*/
		if ((p->Pop == P_MOVE || p->Pop == P_MOVEM)
		  && q->Pop == p->Pop && !prevskips(p) && !prevskips(q)
		  && p->Ptype == PTA_MINDEXED && q->Ptype == PTA_MINDEXED
		  && q->Preg == p->Preg + 1 && p->Pptr == q->Pptr
		  && p->Pindex == q->Pindex && q->Poffset == p->Poffset + 1
          && (p->Pop == P_MOVEM || p->Pindex != p->Preg)
          && (p->Pptr || p->Pindex || p->Poffset >= NREGS)
          && (!tgmachuse.dmovx || late_pair_mem_v66d(p)))
		    {
		    p->Pop = (p->Pop == P_MOVE) ? P_DMOVE : P_DMOVEM;
		    q->Pop = P_NOP;
		    return 1;
		    }

		/* Reuse an immediately preceding full-word load of the same
		** address.  Volatile accesses flush the peephole buffer, so they
		** cannot reach this fold.
		*/
		if (p->Pop == P_MOVE && p->Ptype == PTA_MINDEXED
		  && q->Ptype == PTA_MINDEXED
          && p->Pptr == q->Pptr && p->Pindex == q->Pindex
          && p->Poffset == q->Poffset && p->Pindex != p->Preg
          && (p->Pptr || p->Pindex || p->Poffset >= NREGS)
		  && !prevskips(p) && !prevskips(q))
		    {
		    switch (q->Pop) {
		    case P_MOVE:
		    case P_ADD:
		    case P_SUB:
		    case P_IMUL:
		    case P_AND:
		    case P_IOR:
		    case P_XOR:
			q->Ptype = PTA_REGIS;
			q->Pr2 = p->Preg;
			break;
		    default:
			;
		    }
		    }

		/* MOVE/HRRZ R,X followed by LSH R,18 is exactly HRLZ R,X.
		** Do this only here, after the ordinary halfword-store peepholes
		** have finished, so it cannot hide an HRLM opportunity.
		*/
		if ((p->Pop == P_MOVE || p->Pop == P_HRRZ)
		  && q->Pop == P_LSH && p->Preg == q->Preg
		  && !prevskips(p) && !prevskips(q)
		  && q->Ptype == PTA_RCONST && q->Pvalue == 022)
		    {
		    p->Pop = P_HRLZ;
		    q->Pop = P_NOP;
		    return 1;
		    }
    return 0;
}
#endif
