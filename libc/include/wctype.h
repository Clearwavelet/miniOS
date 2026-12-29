#ifndef _WCTYPE_H
#define _WCTYPE_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
#include <wchar.h>
typedef struct { long _; } wint_t_dummy;
int iswalnum(wchar_t);
int iswalpha(wchar_t);
int iswblank(wchar_t);
int iswdigit(wchar_t);
int iswgraph(wchar_t);
int iswlower(wchar_t);
int iswprint(wchar_t);
int iswpunct(wchar_t);
int iswspace(wchar_t);
int iswupper(wchar_t);
int iswxdigit(wchar_t);
wchar_t towlower(wchar_t);
wchar_t towupper(wchar_t);
wchar_t *wcsncpy(wchar_t *, const wchar_t *, size_t);
int iswcntrl(wchar_t);
int iswctype(wchar_t, unsigned long);
wchar_t towctrans(wchar_t, unsigned long);
unsigned long wctrans(wchar_t, unsigned long);
typedef unsigned long wctrans_t;
typedef unsigned long wctype_t;
wctype_t wctype(const char *);
#ifdef __cplusplus
}
#endif
#endif
