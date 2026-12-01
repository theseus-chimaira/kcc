#ifndef KCC_SELF_STDINT_H
#define KCC_SELF_STDINT_H

#if defined(__GNUC__) && !defined(__COMPILER_KCC__)
#include_next <stdint.h>
#else
#include <limits.h>

/* Native C99 ABI: 9-bit bytes, 18-bit short, 36-bit int/long,
 * and 71-bit long long in two words.  No false 8/16/32/64-bit
 * exact-width aliases.  Narrow limits/constants have promoted int type. */
#if CHAR_BIT != 9
#error stdint.h requires the native nine-bit C data model
#endif

typedef signed char int_least8_t;
typedef unsigned char uint_least8_t;
#define INT_LEAST8_MIN SCHAR_MIN
#define INT_LEAST8_MAX SCHAR_MAX
#define UINT_LEAST8_MAX UCHAR_MAX

typedef short int_least16_t;
typedef unsigned short uint_least16_t;
#define INT_LEAST16_MIN SHRT_MIN
#define INT_LEAST16_MAX SHRT_MAX
#define UINT_LEAST16_MAX USHRT_MAX

typedef int int_least32_t;
typedef unsigned int uint_least32_t;
#define INT_LEAST32_MIN INT_MIN
#define INT_LEAST32_MAX INT_MAX
#define UINT_LEAST32_MAX UINT_MAX

typedef long long int_least64_t;
typedef unsigned long long uint_least64_t;
#define INT_LEAST64_MIN LLONG_MIN
#define INT_LEAST64_MAX LLONG_MAX
#define UINT_LEAST64_MAX ULLONG_MAX

typedef int int_fast8_t;
typedef unsigned int uint_fast8_t;
#define INT_FAST8_MIN INT_MIN
#define INT_FAST8_MAX INT_MAX
#define UINT_FAST8_MAX UINT_MAX

typedef int int_fast16_t;
typedef unsigned int uint_fast16_t;
#define INT_FAST16_MIN INT_MIN
#define INT_FAST16_MAX INT_MAX
#define UINT_FAST16_MAX UINT_MAX

typedef int int_fast32_t;
typedef unsigned int uint_fast32_t;
#define INT_FAST32_MIN INT_MIN
#define INT_FAST32_MAX INT_MAX
#define UINT_FAST32_MAX UINT_MAX

typedef long long int_fast64_t;
typedef unsigned long long uint_fast64_t;
#define INT_FAST64_MIN LLONG_MIN
#define INT_FAST64_MAX LLONG_MAX
#define UINT_FAST64_MAX ULLONG_MAX

typedef long long intmax_t;
typedef unsigned long long uintmax_t;
#define INTMAX_MIN LLONG_MIN
#define INTMAX_MAX LLONG_MAX
#define UINTMAX_MAX ULLONG_MAX

/* Word and byte pointers both have a one-word object representation. */
typedef int intptr_t;
typedef unsigned int uintptr_t;
#define INTPTR_MIN INT_MIN
#define INTPTR_MAX INT_MAX
#define UINTPTR_MAX UINT_MAX

#define PTRDIFF_MIN INT_MIN
#define PTRDIFF_MAX INT_MAX
#define SIZE_MAX UINT_MAX
#define WCHAR_MIN INT_MIN
#define WCHAR_MAX INT_MAX
/* No sig_atomic_t or wint_t interface is supplied by the freestanding
 * library; their limits are not required (C99 TC3 7.18.3 footnote). */

#define INT8_C(v) v
#define UINT8_C(v) v
#define INT16_C(v) v
#define UINT16_C(v) v
#define INT32_C(v) v
#define UINT32_C(v) v ## U
#define INT64_C(v) v ## LL
#define UINT64_C(v) v ## ULL
#define INTMAX_C(v) v ## LL
#define UINTMAX_C(v) v ## ULL

#endif
#endif
