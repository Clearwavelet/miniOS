/*
 * string.c - freestanding string/memory routines.
 */
#include <string.h>
#include <stddef.h>

void *memcpy(void *dst, const void *src, size_t n)
{
    char *d = dst; const char *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
    char *d = dst; const char *s = src;
    if (d < s) { while (n--) *d++ = *s++; }
    else {
        char *dend = d + n; const char *send = s + n;
        while (n--) *--dend = *--send;
    }
    return dst;
}

void *memset(void *dst, int c, size_t n)
{
    char *d = dst;
    while (n--) *d++ = (char)c;
    return dst;
}

void *memchr(const void *s, int c, size_t n)
{
    const unsigned char *p = s;
    while (n--) if (*p == (unsigned char)c) return (void *)p;
    return 0;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const char *x = a, *y = b;
    while (n--) {
        if (*x != *y) return *x - *y;
        x++; y++;
    }
    return 0;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

char *strcpy(char *dst, const char *src)
{
    char *d = dst;
    while ((*d++ = *src++)) ;
    return dst;
}

char *strcat(char *dst, const char *src)
{
    char *d = dst;
    while (*d) d++;
    while ((*d++ = *src++)) ;
    return dst;
}

char *strncat(char *dst, const char *src, size_t n)
{
    char *d = dst;
    while (*d) d++;
    size_t i = 0;
    while (i < n && src[i]) d[i] = src[i], i++;
    d[i] = '\0';
    return dst;
}

char *strncpy(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    while (i < n && src[i]) { dst[i] = src[i]; i++; }
    while (i < n) dst[i++] = '\0';
    return dst;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    while (n && *a && *a == *b) { a++; b++; n--; }
    if (!n) return 0;
    return (unsigned char)*a - (unsigned char)*b;
}

char *strchr(const char *s, int c)
{
    char cc = (char)c;
    while (*s) { if (*s == cc) return (char *)s; s++; }
    return cc ? 0 : (char *)s;
}

char *strrchr(const char *s, int c)
{
    char cc = (char)c;
    const char *last = 0;
    while (*s) { if (*s == cc) last = s; s++; }
    return (char *)last;
}

char *strstr(const char *hay, const char *need)
{
    size_t nl = strlen(need);
    if (!nl) return (char *)hay;
    for (; *hay; hay++)
        if (!strncmp(hay, need, nl)) return (char *)hay;
    return 0;
}

size_t strnlen(const char *s, size_t n)
{
    size_t i = 0;
    while (i < n && s[i]) i++;
    return i;
}

char *strtok(char *s, const char *delim)
{
    static char *save;
    return strtok_r(s, delim, &save);
}

char *strtok_r(char *s, const char *delim, char **saveptr)
{
    char *start, *p;
    if (s)
        start = s;
    else
        start = *saveptr;
    if (!start)
        return 0;
    start += strspn(start, delim);
    if (*start == '\0') { *saveptr = 0; return 0; }
    p = start + strcspn(start, delim);
    if (*p) { *p = '\0'; *saveptr = p + 1; }
    else    *saveptr = 0;
    return start;
}

size_t strspn(const char *s, const char *accept)
{
    const char *p = s;
    while (*p) {
        const char *a = accept;
        int found = 0;
        while (*a) {
            if (*a == *p) { found = 1; break; }
            a++;
        }
        if (!found) break;
        p++;
    }
    return (size_t)(p - s);
}

size_t strcspn(const char *s, const char *reject)
{
    const char *p = s;
    while (*p) {
        const char *r = reject;
        int found = 0;
        while (*r) {
            if (*r == *p) { found = 1; break; }
            r++;
        }
        if (found) break;
        p++;
    }
    return (size_t)(p - s);
}

int strcoll(const char *a, const char *b) { return strcmp(a, b); }
size_t strxfrm(char *d, const char *s, size_t n)
{
    size_t i = 0;
    while (i < n && s[i]) { d[i] = s[i]; i++; }
    return i;
}
