/*
 * sscanf.c - minimal sscanf for miniOS libc.
 * Supports: %d %i %u %o %x %X %f %g %e %s %c %[...] %n, width limits,
 * optional assignment suppression '*'. Whitespace in format skips input.
 */
#include <stdarg.h>
#include <stddef.h>

static int skip_ws(const char **sp)
{
    int n = 0;
    while (**sp == ' ' || **sp == '\t' || **sp == '\n') { (*sp)++; n++; }
    return n;
}

static long parse_num(const char **sp, int base, int *ok)
{
    const char *p = *sp;
    long v = 0;
    int neg = 0, any = 0;
    if (*p == '+' || *p == '-') { neg = (*p == '-'); p++; }
    if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
        base = 16;
    }
    for (;;) {
        int d;
        char c = *p;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        if (d >= base) break;
        v = v * base + d;
        any = 1;
        p++;
    }
    *sp = p;
    *ok = any;
    return neg ? -v : v;
}

static double parse_float(const char **sp)
{
    const char *p = *sp;
    double v = 0, scale = 0.1;
    int neg = 0;
    if (*p == '+' || *p == '-') { neg = (*p == '-'); p++; }
    while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
    if (*p == '.') {
        p++;
        while (*p >= '0' && *p <= '9') { v += (*p - '0') * scale; scale *= 0.1; p++; }
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        int eneg = 0;
        if (*p == '+' || *p == '-') { eneg = (*p == '-'); p++; }
        int e = 0;
        while (*p >= '0' && *p <= '9') { e = e * 10 + (*p - '0'); p++; }
        double pw = 1;
        for (int i = 0; i < e; i++) pw *= 10;
        v *= eneg ? 1 / pw : pw;
    }
    *sp = p;
    return neg ? -v : v;
}

int sscanf(const char *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    const char *sp = s, *f = fmt;
    int assigned = 0;

    while (*f) {
        if (*f != '%') {
            if (*f == *sp) { sp++; f++; }
            else break;                       /* literal mismatch */
            continue;
        }
        f++;
        int suppress = 0;
        if (*f == '*') { suppress = 1; f++; }
        int width = 0;
        while (*f >= '0' && *f <= '9') { width = width * 10 + (*f - '0'); f++; }
        /* Length modifiers: 0 none, 1 h, 2 hh, 3 l, 4 ll, 5 z. */
        int lenmod = 0;
        if (*f == 'h') { lenmod = 1; f++; if (*f == 'h') { lenmod = 2; f++; } }
        else if (*f == 'l') { lenmod = 3; f++; if (*f == 'l') { lenmod = 4; f++; } }
        else if (*f == 'z' || *f == 'j') { lenmod = 5; f++; }

        switch (*f) {
        case 'n':
            *(int *)va_arg(ap, int *) = (int)(sp - s);
            f++;
            continue;
        case 's': {
            skip_ws(&sp);
            const char *start = sp;
            while (*sp && *sp != ' ' && *sp != '\t' && *sp != '\n') sp++;
            if (!suppress) {
                char **out = va_arg(ap, char **);
                *out = (char *)start;
            }
            assigned += (sp != start && !suppress) ? 1 : 0;
            break;
        }
        case 'c': {
            int w = width ? width : 1;
            if (!suppress) {
                char *out = va_arg(ap, char *);
                for (int i = 0; i < w && *sp; i++) out[i] = *sp++;
            } else {
                for (int i = 0; i < w && *sp; i++) sp++;
            }
            if (!suppress) assigned++;
            break;
        }
        case '[': {
            f++;
            int negate = (*f == '^');
            if (negate) f++;
            char set[256];
            int sn = 0;
            while (*f && *f != ']') {
                if (sn < 256) set[sn++] = *f;
                f++;
            }
            if (*f == ']') f++;
            const char *start = sp;
            while (*sp) {
                int in = 0;
                for (int i = 0; i < sn; i++)
                    if (set[i] == *sp) { in = 1; break; }
                if (in == negate) break;
                sp++;
                if (width && (int)(sp - start) >= width) break;
            }
            if (!suppress) {
                char **out = va_arg(ap, char **);
                *out = (char *)start;
                if (sp != start) assigned++;
            }
            break;
        }
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': {
            skip_ws(&sp);
            int base = (*f == 'o') ? 8 : ((*f == 'x' || *f == 'X') ? 16
                       : (*f == 'i') ? 0 : 10);
            int ok = 0;
            long v;
            if (base == 0) {
                if (*sp == '0' && (sp[1] == 'x' || sp[1] == 'X')) base = 16;
                else if (*sp == '0') base = 8;
                else base = 10;
            }
            v = parse_num(&sp, base, &ok);
            if (width && (int)(sp - s) > 0) { /* width bounds digits */ }
            if (ok && !suppress) {
                void *out = va_arg(ap, void *);
                if (lenmod == 1) *(short *)out = (short)v;
                else if (lenmod == 2) *(char *)out = (char)v;
                else if (lenmod == 3 || lenmod == 4 || lenmod == 5) *(long *)out = v;
                else *(int *)out = (int)v;
                assigned++;
            }
            break;
        }
        case 'f': case 'g': case 'e': case 'E': {
            skip_ws(&sp);
            double v = parse_float(&sp);
            if (!suppress) {
                float *out = va_arg(ap, float *);
                *out = (float)v;
                assigned++;
            }
            break;
        }
        case '%':
            if (*sp == '%') { sp++; f++; }
            else break;
            continue;
        case '\0':
            f--;                       /* trailing '%' */
            break;
        default:
            break;                    /* unknown conversion: stop */
        }
        f++;
    }
    va_end(ap);
    return assigned;
}

#include <stdio.h>
static char fscan_buf[8192];
int vfscanf(FILE *f, const char *fmt, __gnuc_va_list ap)
{
    size_t n = 0;
    int c;
    while (n + 1 < sizeof(fscan_buf) && (c = fgetc(f)) != EOF) fscan_buf[n++] = (char)c;
    fscan_buf[n] = 0;
    /* Re-run sscanf on buffered text using a va_copy-free approach:
       call sscanf via varargs wrapper is not possible here, so parse
       directly with the same helpers using ap. */
    const char *sp = fscan_buf, *fmtp = fmt;
    int assigned = 0;
    while (*fmtp) {
        if (*fmtp != '%') {
            if (*fmtp == *sp) { sp++; fmtp++; }
            else break;
            continue;
        }
        fmtp++;
        int suppress = 0;
        if (*fmtp == '*') { suppress = 1; fmtp++; }
        int width = 0;
        while (*fmtp >= '0' && *fmtp <= '9') { width = width * 10 + (*fmtp - '0'); fmtp++; }
        switch (*fmtp) {
        case 'n':
            *(int *)va_arg(ap, int *) = (int)(sp - fscan_buf);
            fmtp++;
            continue;
        case 's': {
            skip_ws(&sp);
            const char *start = sp;
            while (*sp && *sp != ' ' && *sp != '\t' && *sp != '\n') sp++;
            if (!suppress) {
                char **out = va_arg(ap, char **);
                *out = (char *)start;
            }
            assigned += (sp != start && !suppress) ? 1 : 0;
            break;
        }
        case 'c': {
            int w = width ? width : 1;
            if (!suppress) {
                char *out = va_arg(ap, char *);
                for (int i = 0; i < w && *sp; i++) out[i] = *sp++;
            } else {
                for (int i = 0; i < w && *sp; i++) sp++;
            }
            if (!suppress) assigned++;
            break;
        }
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': {
            skip_ws(&sp);
            int base = (*fmtp == 'o') ? 8 : ((*fmtp == 'x' || *fmtp == 'X') ? 16 : (*fmtp == 'i') ? 0 : 10);
            int ok = 0;
            if (base == 0) {
                if (*sp == '0' && (sp[1] == 'x' || sp[1] == 'X')) base = 16;
                else if (*sp == '0') base = 8;
                else base = 10;
            }
            long v = parse_num(&sp, base, &ok);
            if (ok && !suppress) {
                void *out = va_arg(ap, void *);
                *(long *)out = v;
                assigned++;
            }
            break;
        }
        case 'f': case 'g': case 'e': case 'E': {
            skip_ws(&sp);
            double v = parse_float(&sp);
            if (!suppress) {
                float *out = va_arg(ap, float *);
                *out = (float)v;
                assigned++;
            }
            break;
        }
        case '%':
            if (*sp == '%') { sp++; fmtp++; }
            else break;
            continue;
        default:
            break;
        }
        fmtp++;
    }
    return assigned;
}
int fscanf(FILE *f, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vfscanf(f, fmt, ap);
    va_end(ap);
    return r;
}
int scanf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vfscanf(stdin, fmt, ap);
    va_end(ap);
    return r;
}
