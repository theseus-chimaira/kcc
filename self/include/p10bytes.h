#ifndef KCC_P10BYTES_H
#define KCC_P10BYTES_H

/* OS-independent PDP-10 packed byte-pointer operations.
 *
 * p10_byte_pointer is the RAW, one-word PDP-10 pointer encoding
 * (P, S, I, X, Y). It is not an ordinary C char * and conversion to or
 * from typed pointers is implementation-specific. Callers must provide
 * valid pointer sizes, correct bounds, and nonoverlapping copy ranges.
 *
 * The C ABI passes the three operands in AC1, AC2, AC3. The copy and
 * fill operations return their original destination descriptor in AC1;
 * compare returns -1/0/+1 (unsigned byte-value ordering).
 */
typedef unsigned long p10_byte_pointer;

p10_byte_pointer p10bcopy(p10_byte_pointer destination,
                               p10_byte_pointer source,
                               unsigned int elements);
p10_byte_pointer p10bfill(p10_byte_pointer destination,
                               unsigned long value,
                               unsigned int elements);
int p10bcmp(p10_byte_pointer first,
               p10_byte_pointer second,
               unsigned int elements);

#endif
