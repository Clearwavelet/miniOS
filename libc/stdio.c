/*
 * stdio.c - stdio + printf over miniOS syscalls.
 *
 * printf engine: flags -, 0, space; width; precision; conversions
 * c s d i u x X o p % with l/ll/z modifiers.  No floating point.
 *
 * FILE layer: buffered read/write over fd 0/1/2 or ramfs files
 * opened with fopen().  stdout is line-buffered; files are
 * block-buffered.  Enough for busybox hush applets.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

extern long sys_lseek(int fd, long off, int whence);

/* ---------------- printf engine ---------------- */

static void putchar_(char c);

static char out_buf[512];
static int  out_len = 0;
static int  format_capture = 0;

void stdout_flush(void)
{
    if (out_len) {
        sys_write(1, out_buf, out_len);
        out_len = 0;
    }
}

static void emit_num(unsigned long v, int base, int upper,
                     int sign, int width, int zero, int left, int prec)
{
    char tmp[24];
    int n = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (!v) tmp[n++] = '0';
    while (v) { tmp[n++] = digits[v % base]; v /= base; }
    int pad = prec > n ? prec - n : 0;
    int total = n + pad + (sign ? 1 : 0);
    int spaces = width > total ? width - total : 0;
    if (!left) {
        if (zero) while (spaces-- > 0) putchar_('0');
        else      while (spaces-- > 0) putchar_(' ');
    }
    if (sign) putchar_((char)sign);
    while (pad-- > 0) putchar_('0');
    while (n-- > 0) putchar_(tmp[n]);
    if (left) while (spaces-- > 0) putchar_(' ');
}

static void emit_float(double v, int prec, int width, int zero, int left, int space)
{
    if (prec < 0) prec = 6;
    if (prec > 15) prec = 15;
    int neg = v < 0;
    double av = neg ? -v : v;
    unsigned long long ip = (unsigned long long)av;
    double frac = av - (double)ip;
    unsigned long long scale = 1;
    for (int i = 0; i < prec; i++) scale *= 10ULL;
    unsigned long long fp = (unsigned long long)(frac * (double)scale + 0.5);
    if (fp >= scale) { fp -= scale; ip++; }
    /* build digits: integer part + '.' + prec digits */
    char ib[24]; int ni = 0;
    if (!ip) ib[ni++] = '0';
    while (ip) { ib[ni++] = (char)('0' + (ip % 10)); ip /= 10; }
    char fb[16]; int nf = 0;
    for (int i = 0; i < prec; i++) { fb[nf++] = (char)('0' + (fp % 10)); fp /= 10; }
    int total = ni + prec + (prec ? 1 : 0) + (neg || space ? 1 : 0);
    int spaces = width > total ? width - total : 0;
    if (!left) {
        if (zero) while (spaces-- > 0) putchar_('0');
        else      while (spaces-- > 0) putchar_(' ');
    }
    if (neg) putchar_('-'); else if (space) putchar_(' ');
    for (int i = ni - 1; i >= 0; i--) putchar_(ib[i]);
    if (prec) {
        putchar_('.');
        for (int i = nf - 1; i >= 0; i--) putchar_(fb[i]);
    }
    if (left) while (spaces-- > 0) putchar_(' ');
}

static int vformat(const char *fmt, va_list ap)
{
    /* The conversion branch advances fmt itself, so the loop must not also
       step: doing so swallowed the character after every %... specifier. */
    while (*fmt) {
        if (*fmt != '%') { putchar_(*fmt++); continue; }
        fmt++;
        int left = 0, zero = 0, space = 0;
        for (;;) {
            if (*fmt == '-') { left = 1; fmt++; }
            else if (*fmt == '0') { zero = 1; fmt++; }
            else if (*fmt == ' ') { space = 1; fmt++; }
            else break;
        }
        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        /* '*' takes the width from the argument list (busybox ls pads its
           columns with printf("%*s", width, ""); without this the format was
           printed literally and no name ever appeared) */
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) { left = 1; width = -width; }
            fmt++;
        }
        int prec = -1;
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
            else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
        }
        long mod = 0;                    /* 1=long 2=long long 3=size_t 4=long double */
        if (*fmt == 'l') { mod = 1; fmt++; if (*fmt == 'l') { mod = 2; fmt++; } }
        else if (*fmt == 'z') { mod = 3; fmt++; }
        else if (*fmt == 'L') { mod = 4; fmt++; }
        char conv = *fmt;
        if (!conv) break;
        fmt++;

        switch (conv) {
        case 'c':
            putchar_((char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            int sl = prec >= 0 ? (int)strnlen(s, (size_t)prec) : (int)strlen(s);
            int sp = width > sl ? width - sl : 0;
            if (!left) while (sp-- > 0) putchar_(' ');
            while (sl-- > 0) putchar_(*s++);
            if (left) while (sp-- > 0) putchar_(' ');
            break;
        }
        case 'd': case 'i': {
            long long v = (mod == 2) ? va_arg(ap, long long)
                           : (mod == 1 || mod == 3) ? va_arg(ap, long)
                                                   : va_arg(ap, int);
            unsigned long uv = v < 0 ? (unsigned long)(-v) : (unsigned long)v;
            int sign = v < 0 ? '-' : (space && v > 0 ? ' ' : 0);
            emit_num(uv, 10, 0, sign, width, zero && !left, left, prec);
            break;
        }
        case 'u': {
            unsigned long uv = (mod == 2) ? va_arg(ap, unsigned long long)
                              : (mod == 1 || mod == 3) ? va_arg(ap, unsigned long)
                                                       : va_arg(ap, unsigned int);
            emit_num(uv, 10, 0, 0, width, zero && !left, left, prec);
            break;
        }
        case 'x': case 'X': case 'o': {
            unsigned long uv = (mod == 2) ? va_arg(ap, unsigned long long)
                              : (mod == 1 || mod == 3) ? va_arg(ap, unsigned long)
                                                       : va_arg(ap, unsigned int);
            int base = (conv == 'x' || conv == 'X') ? 16 : 8;
            emit_num(uv, base, conv == 'X', 0, width, zero && !left, left, prec);
            break;
        }
        case 'p': {
            unsigned long uv = (unsigned long)(size_t)va_arg(ap, void *);
            emit_num(uv, 16, 0, 0, width, zero, 0, prec);
            break;
        }
        case 'f': case 'F':
            emit_float(va_arg(ap, double), prec, width, zero && !left, left, space);
            break;
        case 'e': case 'E': case 'g': case 'G':
            emit_float(va_arg(ap, double), prec, width, zero && !left, left, space);
            break;
        case '%':
            putchar_('%');
            break;
        default:
            putchar_('%'); putchar_(conv);
            break;
        }
    }
    return 0;
}

static void putchar_(char c);   /* defined below, after struct _FILE */

int putchar(int c)
{
    putchar_((char)c);
    return c;
}

int puts(const char *s)
{
    while (*s) putchar_(*s++);
    putchar_('\n');
    return 0;
}

int putstr(const char *s)          /* no newline; used internally */
{
    while (*s) putchar_(*s++);
    return 0;
}

int printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vformat(fmt, ap);
    va_end(ap);
    return r;
}

int sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char save_buf[512]; int save_len = out_len;
    int saved_capture = format_capture;
    memcpy(save_buf, out_buf, sizeof(save_buf));
    out_len = 0;
    format_capture = 1;
    vformat(fmt, ap);
    format_capture = saved_capture;
    memcpy(dst, out_buf, out_len);
    dst[out_len] = 0;
    int r = out_len;
    out_len = save_len;
    memcpy(out_buf, save_buf, sizeof(save_buf));
    va_end(ap);
    return r;
}

int snprintf(char *dst, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char save_buf[512]; int save_len = out_len;
    int saved_capture = format_capture;
    memcpy(save_buf, out_buf, sizeof(save_buf));
    out_len = 0;
    format_capture = 1;
    vformat(fmt, ap);
    format_capture = saved_capture;
    if (cap > 0 && out_len > (int)cap - 1) out_len = (int)cap - 1;
    memcpy(dst, out_buf, out_len);
    dst[out_len] = 0;
    int r = out_len;
    out_len = save_len;
    memcpy(out_buf, save_buf, sizeof(save_buf));
    va_end(ap);
    return r;
}

int vsprintf(char *dst, const char *fmt, va_list ap)
{
    char save_buf[512]; int save_len = out_len;
    int saved_capture = format_capture;
    memcpy(save_buf, out_buf, sizeof(save_buf));
    out_len = 0;
    format_capture = 1;
    vformat(fmt, ap);
    format_capture = saved_capture;
    memcpy(dst, out_buf, out_len);
    dst[out_len] = 0;
    int r = out_len;
    out_len = save_len;
    memcpy(out_buf, save_buf, sizeof(save_buf));
    return r;
}

int vsnprintf(char *dst, size_t cap, const char *fmt, va_list ap)
{
    char save_buf[512]; int save_len = out_len;
    int saved_capture = format_capture;
    memcpy(save_buf, out_buf, sizeof(save_buf));
    out_len = 0;
    format_capture = 1;
    vformat(fmt, ap);
    format_capture = saved_capture;
    if (cap > 0 && out_len > (int)cap - 1) out_len = (int)cap - 1;
    memcpy(dst, out_buf, out_len);
    dst[out_len] = 0;
    int r = out_len;
    out_len = save_len;
    memcpy(out_buf, save_buf, sizeof(save_buf));
    return r;
}

static struct _FILE *sink;
static int sink_count;

int vfprintf(FILE *f, const char *fmt, va_list ap)
{
    if (f && f != stdout && f != stderr) {
        sink = f; sink_count = 0;
        vformat(fmt, ap);
        sink = 0;
        return sink_count;
    }
    return vformat(fmt, ap);
}

int fprintf(FILE *f, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vfprintf(f, fmt, ap);
    va_end(ap);
    return r;
}

/* ---------------- FILE layer ---------------- */

struct _FILE {
    int   fd;
    int   writing;        /* 1 = buffered writer */
    int   eof;
    char  buf[1024];      /* read buffer */
    char  wbuf[1024];     /* independent write buffer for "r+" streams */
    int   pos, len;       /* read cursor / buffered bytes */
    int   wlen;           /* pending bytes in wbuf */
    int   unbuffered;     /* setvbuf(..., _IONBF, ...) */
};

/* vfprintf sink (declared above): when set, formatted output goes straight
   into the target FILE's buffer (fflush/fclose drain it), not out_buf. */

static void putchar_(char c)
{
    if (format_capture) {
        if (out_len < (int)sizeof(out_buf) - 1)
            out_buf[out_len++] = c;
        return;
    }
    if (sink) {
        sink_count++;
        if (sink->unbuffered) {
            sys_write(sink->fd, &c, 1);
            return;
        }
        sink->wbuf[sink->wlen++] = c;
        if (sink->wlen >= (int)sizeof(sink->wbuf)) {
            sys_write(sink->fd, sink->wbuf, sink->wlen);
            sink->wlen = 0;
        }
        return;
    }
    if (stdout->unbuffered) {
        sys_write(1, &c, 1);
        return;
    }
    out_buf[out_len++] = c;
    if (out_len >= (int)sizeof(out_buf)) stdout_flush();
    else if (c == '\n') stdout_flush();   /* line-buffered on tty */
}

ssize_t getline(char **lineptr, size_t *n, FILE *stream)
{
    if (!lineptr || !n || !stream) return -1;
    if (*lineptr == NULL) { *lineptr = malloc(64); *n = 64; }
    if (!*lineptr) return -1;
    size_t len = 0;
    for (;;) {
        int c = fgetc(stream);
        if (c == EOF) {
            if (len == 0) return -1;
            (*lineptr)[len] = '\0';
            return len;
        }
        if (len + 1 >= *n) {
            size_t nn = *n * 2;
            char *np = realloc(*lineptr, nn);
            if (!np) return -1;
            *lineptr = np; *n = nn;
        }
        (*lineptr)[len++] = (char)c;
        if (c == '\n') { (*lineptr)[len] = '\0'; return len; }
    }
}

int getchar(void)
{
    char c = 0;
    if (sys_read(0, &c, 1) <= 0) return -1;
    return (unsigned char)c;
}

FILE *fopen(const char *path, const char *mode)
{
    int flags = 0;
    if (mode[0] == 'r') flags = 0;
    else if (mode[0] == 'w') flags = 1 | 64 | 512; /* O_WRONLY|O_CREAT|O_TRUNC */
    else if (mode[0] == 'a') flags = 1 | 64 | 1024;/* O_WRONLY|O_CREAT|O_APPEND */
    else return 0;
    if (mode[1] == '+') flags |= 2;              /* O_RDWR, keep O_CREAT etc. */
    int fd = (int)sys_open(path, flags, 0644);
    if (fd < 0) { errno_ = (int)-fd; return 0; }
    FILE *f = malloc(sizeof(FILE));
    if (!f) { sys_close(fd); return 0; }
    f->fd = fd;
    f->writing = (flags & 3) != 0 || mode[1] == '+';
    f->eof = 0;
    f->pos = f->len = 0;
    f->wlen = 0;
    f->unbuffered = 0;
    if (flags & 512) sys_fstatat(-100, path, 0, 0);  /* keep compiler quiet */
    return f;
}

void rewind(FILE *f)
{
    fseek(f, 0, SEEK_SET);
}

FILE *tmpfile(void)
{
    return fopen("tmpXXXXXX", "w");
}

FILE *freopen(const char *path, const char *mode, FILE *f)
{
    if (f && f != stdout && f != stderr) fclose(f);
    return fopen(path, mode);
}

int fclose(FILE *f)
{
    if (!f) return -1;
    if (f->writing && f->wlen) {
        sys_write(f->fd, f->wbuf, f->wlen);
        f->wlen = 0;
    }
    sys_close(f->fd);
    free(f);
    return 0;
}

int fileno(FILE *f) { return f ? f->fd : -1; }

int feof(FILE *f) { return f ? f->eof : 0; }

/* The std streams share the one line-buffered out_buf that printf() uses.
   Giving them a private FILE buffer instead split the output into two
   queues that drained in the wrong order, and text written with fputs()
   (busybox print_name() does exactly that) sat in it until exit - which
   lost it entirely.  Route them through the shared path. */
static void std_stream_write(FILE *f, const char *p, int n)
{
    stdout_flush();                 /* keep ordering with printf() output */
    if (f == stderr || f->unbuffered) {
        sys_write(f->fd, p, n);     /* stderr and _IONBF streams */
        return;
    }
    while (n--) putchar_(*p++);     /* line buffered, like the tty should be */
}

int fflush(FILE *f)
{
    if (!f) { stdout_flush(); return 0; }
    if (f == stdout || f == stderr) { stdout_flush(); return 0; }
    if (f->writing && f->wlen) {
        sys_write(f->fd, f->wbuf, f->wlen);
        f->wlen = 0;
    }
    return 0;
}

int setvbuf(FILE *f, char *buf, int mode, size_t size)
{
    (void)buf; (void)size;
    if (!f || (mode != _IOFBF && mode != _IOLBF && mode != _IONBF)) return -1;
    fflush(f);
    f->unbuffered = (mode == _IONBF);
    return 0;
}

void setbuf(FILE *f, char *buf)
{
    setvbuf(f, buf, buf ? _IOFBF : _IONBF, buf ? 1024 : 0);
}

int fseeko(FILE *f, long off, int whence) { return fseek(f, off, whence); }
long ftello(FILE *f) { return ftell(f); }

int fputc(int c, FILE *f)
{
    if (!f) { putchar_( (char)c); return c; }
    if (f == stdout || f == stderr) { std_stream_write(f, (char *)&c, 1); return c; }
    if (f->writing) {
        if (f->unbuffered) {
            char cc = (char)c;
            sys_write(f->fd, &cc, 1);
            return c;
        }
        f->wbuf[f->wlen++] = (char)c;
        if (f->wlen >= (int)sizeof(f->wbuf)) {
            sys_write(f->fd, f->wbuf, f->wlen);
            f->wlen = 0;
        }
        return c;
    }
    /* unbuffered reader passthrough */
    char cc = (char)c;
    sys_read(f->fd, &cc, 1);
    return c;
}

int fputs(const char *s, FILE *f)
{
    if (!f) { putstr(s); return 0; }
    if (f == stdout || f == stderr) { std_stream_write(f, s, strlen(s)); return 0; }
    while (*s) fputc(*s++, f);
    return 0;
}

size_t fwrite(const void *p, size_t sz, size_t n, FILE *f)
{
    size_t total = sz * n;
    const char *src = p;
    if (f == stdout || f == stderr) {
        std_stream_write(f, src, (int)total);
        return n;
    }
    if (f->writing) {
        if (f->unbuffered) {
            sys_write(f->fd, src, (long)total);
            return n;
        }
        while (total) {
            int take = total < (size_t)(sizeof(f->wbuf) - f->wlen)
                     ? (int)total : (int)(sizeof(f->wbuf) - f->wlen);
            memcpy(f->wbuf + f->wlen, src, take);
            f->wlen += take; src += take; total -= take;
            if (f->wlen >= (int)sizeof(f->wbuf)) {
                sys_write(f->fd, f->wbuf, f->wlen);
                f->wlen = 0;
            }
        }
        return n;
    }
    char got = 0;
    long r = sys_read(f->fd, (char *)p, (long)total);
    (void)got;
    return r > 0 ? (size_t)(r / (sz ? sz : 1)) : 0;
}

size_t fread(void *p, size_t sz, size_t n, FILE *f)
{
    size_t want = sz * n;
    char *dst = p;
    size_t got = 0;
    while (got < want) {
        if (f->pos >= f->len) {                    /* refill */
            f->len = (int)sys_read(f->fd, f->buf, sizeof(f->buf));
            f->pos = 0;
            if (f->len <= 0) { f->eof = 1; break; }
        }
        int take = f->len - f->pos;
        if ((size_t)take > want - got) take = (int)(want - got);
        memcpy(dst + got, f->buf + f->pos, take);
        f->pos += take; got += take;
    }
    return got / (sz ? sz : 1);
}

char *fgets(char *buf, int cap, FILE *f)
{
    int n = 0;
    char c;
    while (n < cap - 1) {
        if (f->pos >= f->len) {
            f->len = (int)sys_read(f->fd, f->buf, sizeof(f->buf));
            f->pos = 0;
            if (f->len <= 0) { f->eof = 1; break; }
        }
        c = f->buf[f->pos++];
        buf[n++] = c;
        if (c == '\n') break;
    }
    buf[n] = 0;
    return n ? buf : 0;
}

int fgetc(FILE *f)
{
    if (f->pos >= f->len) {
        f->len = (int)sys_read(f->fd, f->buf, sizeof(f->buf));
        f->pos = 0;
        if (f->len <= 0) { f->eof = 1; return -1; }
    }
    return (unsigned char)f->buf[f->pos++];
}

int fseek(FILE *f, long off, int whence)
{
    if (!f || f == stdout || f == stderr) return -1;
    if (f->writing) {
        fflush(f);
        f->pos = f->len = 0; f->eof = 0;
        return sys_lseek(f->fd, off, whence) < 0 ? -1 : 0;
    }
    /* Reading: buffered bytes are already read from the fd, so SEEK_CUR
       must be computed from the logical position, not the fd offset. */
    long phys = sys_lseek(f->fd, 0, SEEK_CUR);
    if (phys < 0) return -1;
    long logical = phys - (f->len - f->pos);
    long r;
    if (whence == SEEK_CUR) r = sys_lseek(f->fd, logical + off, SEEK_SET);
    else r = sys_lseek(f->fd, off, whence);
    f->pos = f->len = 0; f->eof = 0;
    return r < 0 ? -1 : 0;
}

long ftell(FILE *f)
{
    if (!f || f == stdout || f == stderr) return -1;
    long pos = sys_lseek(f->fd, 0, SEEK_CUR);
    if (pos < 0) return -1;
    if (f->writing) return pos + f->wlen;
    return pos - (f->len - f->pos);
}

int getc(FILE *f) { return fgetc(f); }

int ungetc(int c, FILE *f)
{
    if (c == EOF || !f || f->pos <= 0) return EOF;
    f->pos--;
    f->eof = 0;
    return c;
}

FILE *stdin  = &(FILE){ .fd = 0, .writing = 0, .eof = 0, .pos = 0, .len = 0 };
FILE *stdout = &(FILE){ .fd = 1, .writing = 1, .eof = 0, .pos = 0, .len = 0 };
FILE *stderr = &(FILE){ .fd = 2, .writing = 1, .eof = 0, .pos = 0, .len = 0 };

FILE *stdio_fdopen(int fd, const char *mode)
{
    FILE *f = malloc(sizeof(FILE));
    if (!f) return 0;
    f->fd = fd;
    f->writing = (mode[0] == 'w' || mode[0] == 'a' || mode[1] == '+') ? 1 : 0;
    f->eof = 0;
    f->pos = f->len = 0;
    f->wlen = 0;
    f->unbuffered = 0;
    return f;
}
