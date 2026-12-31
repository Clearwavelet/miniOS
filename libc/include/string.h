#ifndef _STRING_H
#define _STRING_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int   memcmp(const void *, const void *, size_t);
void *memchr(const void *, int, size_t);
size_t strlen(const char *);
size_t strnlen(const char *, size_t);
char *strcpy(char *, const char *);
char *strcat(char *, const char *);
char *strncpy(char *, const char *, size_t);
char *strncat(char *, const char *, size_t);
int strcoll(const char *, const char *);
size_t strxfrm(char *, const char *, size_t);
int   strcmp(const char *, const char *);
int   strncmp(const char *, const char *, size_t);
char *strchr(const char *, int);
char *strrchr(const char *, int);
char *strstr(const char *, const char *);
char *strtok(char *s, const char *delim);
size_t strspn(const char *s, const char *accept);
size_t strcspn(const char *s, const char *reject);
char *strtok_r(char *s, const char *delim, char **saveptr);
char *strsep(char **stringp, const char *delim);
int   strverscmp(const char *s1, const char *s2);

extern char *strchrnul(const char *, int);
extern size_t strnlen(const char *, size_t);

char *stpcpy(char *dst, const char *src);
char *stpncpy(char *dst, const char *src, size_t n);

#include <strings.h>

/* Declared, not only defined.  A BusyBox file that uses one of these without a
   prototype assumes it returns int, and a pointer returned from a function the
   compiler thinks returns int is a truncated garbage value - later freed, later
   printed, later dereferenced. */
void *mempcpy(void *dst, const void *src, size_t n);
char *strpbrk(const char *s, const char *accept);
char *strdup(const char *s);
char *strndup(const char *s, size_t n);
char *strerror(int err);
int strerror_r(int, char *, size_t);
int strcoll(const char *, const char *);
size_t strxfrm(char *, const char *, size_t);

#ifdef __cplusplus
}
#endif
#endif
