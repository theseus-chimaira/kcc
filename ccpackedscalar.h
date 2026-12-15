/* Final scalar/aggregate fragments. KGEN owns addresses and allocation.
** KOPT owns bit layout, shifts, masks and pointer advancement.
** Record: op, value AC, address/raw-source AC, scratch AC, width,
** representation, phase, raw-source word count (EXTRACT only).
** The value is a right-justified scalar (wide low limb has 35 bits)
** or a left-justified raw aggregate (36-bit limbs).
*/
#ifndef CCPACKEDSCALAR_H
#define CCPACKEDSCALAR_H
#define PACKED_LOAD 4
#define PACKED_STORE 5
#define PACKED_EXTRACT 6
#define PACKED_BIT 1
#define PACKED_FIELD 2
#define PACKED_BYTE 3
#define PACKED_PAD 4
#define PACKED_RAW 5
/* Polymorphic single-word access: word count field selects native LDB/DPB. */
#define PACKED_MAYBIT 6

#if !KCC_PHASE_GEN
static INT
packed_lowmask(int bits)
{
    return (INT)(((unsigned INT)1 << bits) - 1);
}

static void
packed_const(int op, int ac, INT value)
{
    PCODE p;
    p.Ptype = PTV_IMMED;
    p.Pop = op;
    p.Preg = ac;
    p.Pvalue = value;
    realcode(&p);
}

static void
packed_extract(int dst, int src, int right, int take)
{
    if (dst != src) packed_reg(P_MOVE, dst, src);
    if (right) packed_shift(dst, -right);
    if (take < 36) packed_mask(dst, packed_lowmask(take));
}

/* Bound each fragment at the memory unit and at the register limb.
** Known word fields use a local S=1 pointer whose P/S can be changed
** without disturbing the address; unknown bit pointers advance by IBP.
*/
static int
packed_scalar(const INT *w)
{
    int op, val, ptr, tmp, bits, mode, phase, extent, split, done;
    int limb, end, take, pos, unit, right, prevps, ps, ac, vtake;
    int used, raw, sourcewords, work, advance;
    INT mask;
    static unsigned int serial;
    unsigned int lab = 0;
    int maybit, nativebyte;

    if (w[0] < PACKED_LOAD || w[0] > PACKED_EXTRACT ||
        w[1] < 1 || w[1] > 014 || w[2] < 1 || w[2] > 014 ||
        w[3] < 1 || (w[3] > 014 && w[3] != 016) || w[4] < 1 || w[4] > 72 ||
        w[5] < 1 || w[5] > PACKED_MAYBIT || w[6] < 0 ||
        w[6] > 71 || w[7] < 0 || w[7] > 2)
        return -1;
    op = (int)w[0]; val = (int)w[1]; ptr = (int)w[2];
    tmp = (int)w[3]; bits = (int)w[4]; mode = (int)w[5];
    phase = (int)w[6]; sourcewords = (int)w[7];
    maybit = mode == PACKED_MAYBIT;
    nativebyte = sourcewords;
    if (maybit) {
        if (op == PACKED_EXTRACT || bits > 36 ||
            phase || sourcewords > 1 || tmp != 016)
            return -1;
        mode = PACKED_BIT;
        sourcewords = 0;
    }
    raw = mode == PACKED_RAW;
    if ((raw && bits % 9) || (!raw && bits > 71) ||
        (op != PACKED_STORE && mode == PACKED_PAD) ||
        (mode == PACKED_PAD && bits > 36) ||
        (mode == PACKED_BYTE && bits > 36) ||
        (bits > 36 && val == 014) ||
        (ptr >= val && ptr <= val + (bits > 36)) ||
        (tmp >= val && tmp <= val + (bits > 36)) ||
        tmp == ptr || (op == PACKED_STORE && mode >= PACKED_BYTE && tmp == 016))
        return -1;

    if (op == PACKED_EXTRACT) {
        if (mode != PACKED_BIT || !sourcewords ||
            ptr + sourcewords - 1 > 014 ||
            phase + bits > 36 * sourcewords ||
            (val < ptr + sourcewords && val + (bits > 36) >= ptr) ||
            (tmp >= ptr && tmp < ptr + sourcewords))
            return -1;
    } else {
        if (sourcewords ||
            (mode == PACKED_BIT && phase != 0) ||
            (mode == PACKED_FIELD && phase >= 36) ||
            (mode >= PACKED_BYTE && phase >= 9))
            return -1;
    }

    /* The pointer AC is disposable; the value AC survives a store.
    ** Both paths use the same physical registers. No allocator-visible
    ** branch, temporary stack word or duplicated pointer evaluation. */
    if (maybit) {
        PCODE p;
        lab = serial++;
        if (fprintf(out, "\tHLRZ\t16,0%o\n\tLSH\t16,-6\n"
                    "\tANDI\t16,77\n\tCAIN\t16,1\n"
                    "\tJRST\t%%PM64M%oB\n", ptr, lab) < 0)
            return -1;
        if (nativebyte)
            packed_reg(op == PACKED_LOAD ? P_LDB : P_DPB,
                            val, ptr);
        else {
            p.Ptype = PTA_MINDEXED;
            p.Pop = op == PACKED_LOAD ? P_MOVE : P_MOVEM;
            p.Preg = val;
            p.Pptr = NULL;
            p.Poffset = 0;
            p.Pindex = ptr;
            p.Pbsize = 0;
            realcode(&p);
        }
        if (fprintf(out, "\tJRST\t%%PM64M%oD\n%%PM64M%oB:\n",
                    lab, lab) < 0)
            return -1;
    }

    extent = bits;
    if (mode == PACKED_PAD) extent = (bits + 8) / 9 * 9;
    split = bits > 36 ? (raw ? 36 : bits - 35) : bits;
    done = advance = 0;
    prevps = mode == PACKED_FIELD ? ((35 - phase) << 6) | 1 : 0;
    while (done < extent) {
        limb = done < split ? 0 : 1;
        end = limb ? bits : split;
        if (done >= bits) {
            /* Only trailing padding in a partial final C byte. */
            limb = 0;
            end = extent;
        }
        ac = val + limb;
        used = done - (limb ? split : 0);

        if (op == PACKED_EXTRACT || mode == PACKED_FIELD) {
            unit = 36;
            pos = (phase + done) % 36;
        } else if (mode == PACKED_BIT) {
            unit = 1;
            pos = 0;
        } else {
            unit = 9;
            pos = (phase + done) % 9;
        }
        take = unit - pos;
        /* For a padded scalar, combine value and padding within the
        ** last byte; do not perform a second read/modify/write. */
        if (mode != PACKED_PAD && take > end - done)
            take = end - done;
        if (take > extent - done) take = extent - done;
        right = unit - pos - take;

        /* The first fragment initializes its destination directly. */
        work = op != PACKED_STORE && !used ? ac : tmp;
        if (op == PACKED_EXTRACT) {
            packed_extract(work, ptr + (phase + done) / 36,
                right, take);
        } else {
            if (mode == PACKED_FIELD) {
                if (done && !pos)
                    packed_const(P_ADD, ptr, 1);
                ps = (right << 6) | take;
                if (ps != prevps)
                    packed_const(P_TLC, ptr, (ps ^ prevps) << 6);
                prevps = ps;
                right = 0;
            }
            if (op == PACKED_LOAD) {
                packed_reg(advance ? P_ILDB : P_LDB, work, ptr);
                if (right) packed_shift(work, -right);
                if (unit == 9 && take < 9)
                    packed_mask(work, packed_lowmask(take));
            } else {
                vtake = take;
                if (vtake > bits - done) vtake = bits - done;
                if (vtake < 0) vtake = 0;
                if (vtake) {
                    int shift = (raw ? 36 - used : end - done) - vtake;
                    int left = right + take - vtake;
                    /* DPB truncates its operand; a mask is necessary only
                    ** when combining with unrelated bits of a containing byte. */
                    if (!shift && !left && !(unit == 9 && take < 9))
                        work = ac;
                    else {
                        packed_reg(P_MOVE, tmp, ac);
                        if (shift) packed_shift(tmp, -shift);
                        if (unit == 9 && take < 9)
                            packed_mask(tmp, packed_lowmask(vtake));
                        if (left) packed_shift(tmp, left);
                    }
                } else packed_reg(P_SETZ, tmp, 0);
                if (unit == 9 && take < 9) {
                    mask = packed_lowmask(take) << right;
                    packed_reg(advance ? P_ILDB : P_LDB, 016, ptr);
                    packed_mask(016, 0777L ^ mask);
                    packed_reg(P_IOR, tmp, 016);
                    advance = 0;
                }
                packed_reg(advance ? P_IDPB : P_DPB, work, ptr);
            }
        }
        if (op != PACKED_STORE) {
            if (used) {
                packed_shift(ac, take);
                packed_reg(P_IOR, ac, tmp);
            }
            if (raw && done + take == end && used + take < 36)
                packed_shift(ac, 36 - used - take);
        }
        done += take;
        advance = op != PACKED_EXTRACT &&
            mode != PACKED_FIELD && pos + take == unit;
    }
    if (maybit && fprintf(out, "%%PM64M%oD:\n", lab) < 0)
        return -1;
    return ferror(out) ? -1 : 0;
}
#endif
#endif
