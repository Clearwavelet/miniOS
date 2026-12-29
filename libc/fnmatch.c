/*
 * fnmatch.c - glob pattern matching for miniOS libc.
 * Supports *, ?, [...] character classes, backslash escapes.
 */
#include <fnmatch.h>

static char lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

int fnmatch(const char *pattern, const char *string, int flags)
{
    const char *p = pattern, *s = string;
    int casefold = flags & FNM_CASEFOLD;

    while (*p) {
        if (*p == '*') {
            p++;
            /* collapse consecutive stars */
            while (*p == '*') p++;
            if (*p == '\0')
                return 0;               /* trailing * matches everything */
            while (*s) {
                int r = fnmatch(p, s, flags & ~FNM_PATHNAME);
                if (r == 0)
                    return 0;
                if (*s == '/')
                    break;
                s++;
            }
            return fnmatch(p, s, flags);
        }
        if (*p == '?') {
            if (*s == '\0' || (*s == '/' && (flags & FNM_PATHNAME)))
                return FNM_NOMATCH;
            s++; p++;
            continue;
        }
        if (*p == '[') {
            p++;
            int negate = 0;
            if (*p == '!' || *p == '^') { negate = 1; p++; }
            int matched = 0;
            while (*p && *p != ']') {
                char lo = *p;
                if (casefold) lo = lower(lo);
                p++;
                if (p[0] == '-' && p[1] && p[1] != ']') {
                    p++;
                    char hi = *p;
                    if (casefold) hi = lower(hi);
                    char c = *s;
                    if (casefold) c = lower(c);
                    if (c >= lo && c <= hi) matched = 1;
                    p++;
                } else {
                    char c = *s;
                    if (casefold) c = lower(c);
                    if (c == lo) matched = 1;
                }
            }
            if (!*p) return FNM_NOMATCH;   /* unterminated [ */
            p++;                            /* skip ']' */
            if (matched == negate)
                return FNM_NOMATCH;
            s++;
            continue;
        }
        if (*p == '\\') {
            p++;
            if (!*p) return FNM_NOMATCH;
        }
        /* literal compare */
        char a = *p, b = *s;
        if (casefold) { a = lower(a); b = lower(b); }
        if (a != b)
            return FNM_NOMATCH;
        if (a == '\0')
            break;
        s++; p++;
    }
    return (*s == '\0') ? 0 : FNM_NOMATCH;
}
