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

char *strsep(char **stringp, const char *delim)
{
    char *token, *end;
    if (!stringp || !*stringp)
        return 0;
    token = *stringp;
    end = token + strcspn(token, delim);
    if (*end) {
        *end = '\0';
        *stringp = end + 1;
    } else {
        *stringp = 0;
    }
    return token;
}

/* Version comparison used by sort -V and ls.  This is the glibc state
 * machine: integral digit runs compare numerically, while runs beginning
 * with zero are treated as fractional runs.  Keeping the state machine (as
 * opposed to a simple numeric-run comparator) is important for names such
 * as 1.02, 1.2 and 1.10. */
static int version_digit(unsigned char c)
{
    return c >= '0' && c <= '9';
}

int strverscmp(const char *s1, const char *s2)
{
    enum { S_N = 0, S_I = 3, S_F = 6, S_Z = 9, CMP = 2, LEN = 3 };
    static const signed char next_state[12] = {
        /* state       x    d    0 */
        /* S_N */     S_N, S_I, S_Z,
        /* S_I */     S_N, S_I, S_I,
        /* S_F */     S_N, S_F, S_F,
        /* S_Z */     S_N, S_F, S_Z
    };
    static const signed char result_type[36] = {
        /* state   x/x x/d x/0 d/x d/d d/0 0/x 0/d 0/0 */
        /* S_N */   CMP, CMP, CMP, CMP, LEN, CMP, CMP, CMP, CMP,
        /* S_I */   CMP, -1, -1, +1, LEN, LEN, +1, LEN, LEN,
        /* S_F */   CMP, CMP, CMP, CMP, CMP, CMP, CMP, CMP, CMP,
        /* S_Z */   CMP, +1, +1, -1, CMP, CMP, -1, CMP, CMP
    };
    const unsigned char *p1 = (const unsigned char *)s1;
    const unsigned char *p2 = (const unsigned char *)s2;
    unsigned char c1, c2;
    int state, diff;

    if (p1 == p2)
        return 0;
    c1 = *p1++;
    c2 = *p2++;
    state = S_N + (c1 == '0') + (version_digit(c1) != 0);
    while ((diff = c1 - c2) == 0) {
        if (c1 == '\0')
            return diff;
        state = next_state[state];
        c1 = *p1++;
        c2 = *p2++;
        state += (c1 == '0') + (version_digit(c1) != 0);
    }
    state = result_type[state * 3 + (c2 == '0') + (version_digit(c2) != 0)];
    switch (state) {
    case CMP:
        return diff;
    case LEN:
        while (version_digit(*p1++))
            if (!version_digit(*p2++))
                return 1;
        return version_digit(*p2) ? -1 : diff;
    default:
        return state;
    }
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
