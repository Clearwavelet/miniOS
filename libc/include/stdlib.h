#ifndef _STDLIB_H
#define _STDLIB_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
#include <getopt.h>   /* glibc's stdlib.h exposes optind/optarg; mirror it */
void *malloc(size_t);
void  free(void *);
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *));
unsigned long strtoul(const char *, char **, int);
unsigned long long strtoull(const char *, char **, int);
long long   strtoll(const char *, char **, int);
int   atoi(const char *);
long  strtol(const char *, char **, int);
void  qsort(void *, size_t, size_t, int (*)(const void *, const void *));
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 2147483647
double strtod(const char *nptr, char **endptr);
float strtof(const char *nptr, char **endptr);
long double strtold(const char *nptr, char **endptr);
unsigned int arc4random(void);
void abort(void);
void exit(int status);
int abs(int);
typedef struct { int quot; int rem; } div_t;
typedef struct { long quot; long rem; } ldiv_t;
typedef struct { long long quot; long long rem; } lldiv_t;
div_t div(int, int);
ldiv_t ldiv(long, long);
lldiv_t lldiv(long long, long long);

/* Environment.  Implemented in libc/extra.c; declared here because without a
   prototype a caller assumes int and loses the high half of the pointer. */
char *getenv(const char *name);
int   setenv(const char *name, const char *value, int overwrite);
int   unsetenv(const char *name);
int   putenv(char *str);

int   rand(void);
void  srand(unsigned seed);
int   mkstemp(char *tmpl);
char *mktemp(char *tmpl);
void *aligned_alloc(size_t, size_t);
int atexit(void (*)(void));
int at_quick_exit(void (*)(void));
void quick_exit(int);
void _Exit(int);
double atof(const char *);
long atol(const char *);
int posix_memalign(void **, size_t, size_t);
long long atoll(const char *);
long labs(long);
long long llabs(long long);
float strtof(const char *, char **);
long double strtold(const char *, char **);
int mblen(const char *, size_t);
int mbtowc(wchar_t *, const char *, size_t);
int wctomb(char *, wchar_t);
size_t wcstombs(char *, const wchar_t *, size_t);
int system(const char *);
size_t mbstowcs(wchar_t *, const char *, size_t);
void *alloca(size_t);

#ifdef __cplusplus
}
#endif
#endif
