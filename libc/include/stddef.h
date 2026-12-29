#ifndef _STDDEF_H
#define _STDDEF_H
#if defined(__cplusplus) && __cplusplus >= 201103L
#define NULL nullptr
#else
#define NULL ((void *)0)
#endif
typedef unsigned long size_t;
typedef long ssize_t;
typedef long ptrdiff_t;
#ifdef __cplusplus
#define offsetof(t, m) __builtin_offsetof(t, m)
#else
#define offsetof(t, m) ((size_t)&((t *)0)->m)
#endif
typedef union { long _a; void * _b; long double _c; } max_align_t;
#ifndef __WINT_T_DEFINED__
#define __WINT_T_DEFINED__
typedef int wint_t;
#endif
#ifndef __cplusplus
#ifndef __WCHAR_T_DEFINED__
#define __WCHAR_T_DEFINED__
typedef int wchar_t;
#endif
#endif
typedef struct { long _; } mbstate_t;

#endif
