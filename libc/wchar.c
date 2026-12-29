#include <wchar.h>
#include <stddef.h>
#include <wctype.h>

size_t wcslen(const wchar_t *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

wchar_t *wmemcpy(wchar_t *d, const wchar_t *s, size_t n)
{
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return d;
}

wchar_t *wmemmove(wchar_t *d, const wchar_t *s, size_t n)
{
    if (d < s || d >= s + n)
        return wmemcpy(d, s, n);
    for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    return d;
}

wchar_t *wcscpy(wchar_t *d, const wchar_t *s)
{
    size_t n = wcslen(s);
    wmemcpy(d, s, n);
    d[n] = 0;
    return d;
}

wchar_t *wcsncpy(wchar_t *d, const wchar_t *s, size_t n)
{
    size_t i = 0;
    while (i < n && s[i]) d[i] = s[i], i++;
    while (i < n) d[i++] = 0;
    return d;
}

int wcscmp(const wchar_t *a, const wchar_t *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (int)*a - (int)*b;
}

int wcscoll(const wchar_t *a, const wchar_t *b) { return wcscmp(a, b); }
size_t wcsxfrm(wchar_t *d, const wchar_t *s, size_t n)
{
    size_t i = 0;
    while (i < n && s[i]) { d[i] = s[i]; i++; }
    return i;
}

wchar_t *wcscat(wchar_t *d, const wchar_t *s)
{
    size_t n = wcslen(d);
    wcscpy(d + n, s);
    return d;
}

wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n)
{
    for (size_t i = 0; i < n; i++) if (s[i] == c) return (wchar_t *)(s + i);
    return 0;
}
int wmemcmp(const wchar_t *a, const wchar_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    return 0;
}
wchar_t *wmemset(wchar_t *d, wchar_t c, size_t n)
{
    for (size_t i = 0; i < n; i++) d[i] = c;
    return d;
}
int mbrtowc(wchar_t *p, const char *s, size_t n, mbstate_t *st)
{
    (void)st;
    if (!s || !*s) return 0;
    if (p) *p = (unsigned char)*s;
    return 1;
}
int wcrtomb(char *d, wchar_t c, mbstate_t *st)
{
    (void)st;
    if (d) *d = (char)(c & 0xff);
    return 1;
}
int wcsftime(wchar_t *d, size_t n, const wchar_t *fmt, const struct tm *t)
{
    (void)t;
    size_t i = 0;
    while (fmt[i] && i + 1 < n) { d[i] = fmt[i]; i++; }
    if (n) d[i] = 0;
    return (int)i;
}

size_t mbstowcs(wchar_t *dst, const char *src, size_t n)
{
    size_t i = 0;
    if (dst) {
        while (src[i] && i < n) { dst[i] = (unsigned char)src[i]; i++; }
        if (i >= n && src[i]) return (size_t)-1;
        if (dst) dst[i] = 0;
    } else {
        while (src[i]) i++;
    }
    return i;
}

int wctob(wchar_t c) { return (c >= 0 && c < 256) ? (int)c : -1; }
wchar_t btowc(int c) { return (c < 0 || c > 255) ? (wchar_t)-1 : (wchar_t)c; }
wchar_t towlower(wchar_t c) { return (c >= 'A' && c <= 'Z') ? (wchar_t)(c + 32) : c; }
wchar_t towupper(wchar_t c) { return (c >= 'a' && c <= 'z') ? (wchar_t)(c - 32) : c; }
wctype_t wctype(const char *name)
{
    if (!name) return 0;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'p' && name[3] == 'h' && name[4] == 'a') return 1 << 2;
    if (name[0] == 'd' && name[1] == 'i' && name[2] == 'g') return 1 << 3;
    if (name[0] == 's' && name[1] == 'p' && name[2] == 'a') return 1 << 5;
    if (name[0] == 'p' && name[1] == 'r' && name[2] == 'i') return 1 << 6;
    if (name[0] == 'u' && name[1] == 'p') return 1 << 0;
    if (name[0] == 'l' && name[1] == 'o') return 1 << 1;
    if (name[0] == 'p' && name[1] == 'u' && name[2] == 'n') return 1 << 10;
    if (name[0] == 'x' && name[1] == 'd') return 1 << 4;
    if (name[0] == 'c' && name[1] == 'n') return 1 << 9;
    if (name[0] == 'g' && name[1] == 'r') return 1 << 7;
    if (name[0] == 'b' && name[1] == 'l') return 1 << 8;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'n') return 1 << 11;
    return 0;
}
