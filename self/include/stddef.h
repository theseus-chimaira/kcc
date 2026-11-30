#ifndef KCC_SELF_STDDEF_H
#define KCC_SELF_STDDEF_H

#define NULL ((void *)0)
#define ptrdiff_t int
#define size_t unsigned int
typedef int wchar_t;
#define offsetof(type, member) _KCC_offsetof(type, member)

#endif
