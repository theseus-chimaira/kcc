#ifndef KCC_SELF_STDDEF_H
#define KCC_SELF_STDDEF_H

#define NULL ((void *)0)
typedef int ptrdiff_t;
typedef unsigned int size_t;
typedef int wchar_t;
#define offsetof(type, member) _KCC_offsetof(type, member)

#endif
