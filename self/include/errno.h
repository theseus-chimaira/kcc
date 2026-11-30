#ifndef KCC_SELF_ERRNO_H
#define KCC_SELF_ERRNO_H

#define _ERRNO_LASTSYSERR 0

/* Finite math domain/range errors, shared with the GCC runtime. */
#define EDOM 33
#define ERANGE 34

extern int errno;

#endif
