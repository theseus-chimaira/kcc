#ifndef PDP10_FREESTANDING_MATH_V1_H
#define PDP10_FREESTANDING_MATH_V1_H

/* Finite PDP-10 D-format subset, in the optional libp10math-v1.a.
 * There are no IEEE infinities, NaNs or subnormal numbers. */
#include <float.h>
#define HUGE_VAL DBL_MAX
#define MATH_ERRNO 1
#define MATH_ERREXCEPT 2
#define math_errhandling MATH_ERRNO

double floor(double value);
double pow(double base, double exponent);

#endif
