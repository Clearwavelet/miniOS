#ifndef _ASSERT_H
#define _ASSERT_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdio.h>
#define assert(e) ((void)((e) || (__assert_fail(#e, __FILE__, __LINE__), 0)))
static __inline__ void __assert_fail(const char *e, const char *f, int l)
{ fprintf(stderr, "assertion failed: %s (%s:%d)\n", e, f, l); }
#ifdef __cplusplus
}
#endif
#endif
