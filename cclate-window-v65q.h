/* Only capacity drains, never semantic flushes, retain a short tail.
** Optimize the complete current window with all ACs live at its exit.
** Retain the last six actual instructions (the longest local matcher),
** preserving their skip flags, for the next window. Deleted slots
** are not instructions and cannot consume a machine skip slot.
** No new storage: the caller's existing linear buffer is reused. */
#ifndef CCLATE_WINDOW_V65Q_H
#define CCLATE_WINDOW_V65Q_H

extern void realcode(PCODE *);

static int
late_capacity_v65q(PCODE *buf, int count)
{
    int first, n, i;

    late_block_v63i(buf, 0, count, LATE_ALL_LIVE_V63I);
    n = 0;
    for (first = count; first > 0 && n < 6; ) {
        --first;
        if (buf[first].Pop != P_NOP)
            ++n;
    }
    for (i = 0; i < first; ++i)
        realcode(&buf[i]);

    n = 0;
    for (i = first; i < count; ++i)
        if (buf[i].Pop != P_NOP)
            buf[n++] = buf[i];
    return n;
}
#endif
