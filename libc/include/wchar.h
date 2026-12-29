#ifndef _WCHAR_H
#define _WCHAR_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
#include <stdio.h>
#include <time.h>
size_t wcslen(const wchar_t *);
wchar_t *wcscpy(wchar_t *, const wchar_t *);
int wcscmp(const wchar_t *, const wchar_t *);
wchar_t *wcschr(const wchar_t *, wchar_t);
int wctob(wchar_t);
wchar_t btowc(int);
int wcsftime(wchar_t *, size_t, const wchar_t *, const struct tm *);
size_t wcstombs(char *, const wchar_t *, size_t);
size_t mbstowcs(wchar_t *, const char *, size_t);
wchar_t *wcsstr(const wchar_t *, const wchar_t *);
wchar_t *wcsncpy(wchar_t *, const wchar_t *, size_t);
wchar_t *wcsncat(wchar_t *, const wchar_t *, size_t);
wint_t fgetwc(FILE *);
wchar_t *fgetws(wchar_t *, size_t, FILE *);
wint_t fputwc(wchar_t, FILE *);
int fputws(const wchar_t *, FILE *);
int fwide(FILE *, int);
int fwprintf(FILE *, const wchar_t *, ...);
int fwscanf(FILE *, const wchar_t *, ...);
wint_t getwc(FILE *);
wchar_t *getws(wchar_t *, size_t);
wint_t putwc(wchar_t, FILE *);
int putws(const wchar_t *);
int swprintf(wchar_t *, size_t, const wchar_t *, ...);
int swscanf(const wchar_t *, const wchar_t *, ...);
int vfwprintf(FILE *, const wchar_t *, __builtin_va_list);
int vfwscanf(FILE *, const wchar_t *, __builtin_va_list);
int vwprintf(const wchar_t *, __builtin_va_list);
int vwscanf(const wchar_t *, __builtin_va_list);
int wprintf(const wchar_t *, ...);
int wscanf(const wchar_t *, ...);
double wcstof(const wchar_t *, wchar_t **);
long wcstol(const wchar_t *, wchar_t **, int);
long long wcstoll(const wchar_t *, wchar_t **, int);
unsigned long wcstoul(const wchar_t *, wchar_t **, int);
unsigned long long wcstoull(const wchar_t *, wchar_t **, int);
wchar_t *wcscat(wchar_t *, const wchar_t *);
int wcsncmp(const wchar_t *, const wchar_t *, size_t);
wchar_t *wcspbrk(const wchar_t *, const wchar_t *);
size_t wcslen(const wchar_t *);
wchar_t *wcsrchr(const wchar_t *, wchar_t);
wchar_t *wcstok(wchar_t *, const wchar_t *, wchar_t **);
size_t wcsspn(const wchar_t *, const wchar_t *);
size_t wcscspn(const wchar_t *, const wchar_t *);
int wcscoll(const wchar_t *, const wchar_t *);
wchar_t *wcsdup(const wchar_t *);
int wcswidth(const wchar_t *, size_t);
int wcwidth(wchar_t);
int wctomb(char *, wchar_t);
int mbrtowc(wchar_t *, const char *, size_t, mbstate_t *);
wint_t getwchar(void);
wint_t putwchar(wchar_t);
size_t mbrlen(const char *, size_t, mbstate_t *);
int mbsinit(mbstate_t *);
size_t mbsnlen(const char *, size_t);
int mbsrtowcs(wchar_t *, const char **, size_t, mbstate_t *);
int wcsrtombs(char *, const wchar_t **, size_t, mbstate_t *);
wint_t ungetwc(wchar_t, FILE *);
int vswprintf(wchar_t *, size_t, const wchar_t *, __builtin_va_list);
int vswscanf(const wchar_t *, const wchar_t *, __builtin_va_list);
int wcrtomb(char *, wchar_t, mbstate_t *);
double wcstod(const wchar_t *, wchar_t **);
long double wcstold(const wchar_t *, wchar_t **);
size_t wcsxfrm(wchar_t *, const wchar_t *, size_t);
wchar_t *wmemchr(const wchar_t *, wchar_t, size_t);
int wmemcmp(const wchar_t *, const wchar_t *, size_t);
wchar_t *wmemcpy(wchar_t *, const wchar_t *, size_t);
wchar_t *wmemmove(wchar_t *, const wchar_t *, size_t);
wchar_t *wmemset(wchar_t *, wchar_t, size_t);
#ifdef __cplusplus
}
#endif
#endif
