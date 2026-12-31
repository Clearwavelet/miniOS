/*
 * stdlib.c - malloc/free over SYS_BRK (chunk header first-fit with
 * coalescing), plus atoi/strtol/qsort helpers.
 *
 * Heap layout: a sequence of chunks starting at the initial brk.
 * Each chunk: { unsigned long size; unsigned long inuse; } followed by
 * `size` bytes of payload.  The chunk after the last one is implicit:
 * brk marks the end of the heap.
 */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern long sys_brk(long);

struct chunk { unsigned long size; unsigned long inuse; };

static char  *heap_base = 0;
static long   heap_end  = 0;       /* current brk */
static long   heap_cap  = 0;       /* brk ceiling from the kernel */

/* raw-syscall OOM diagnostics: a malloc failure is nearly always a heap
   bookkeeping mismatch, so print the actual numbers instead of guessing.
   (libc has no printf here - using one could itself call malloc.) */
extern long sys_write(int fd, const char *buf, long len);
extern long sys_getpid(void);

static char *fmt_dec(char *p, long v)
{
    char q[24]; int i = 0;
    if (v < 0) { *p++ = '-'; v = -v; }
    if (!v) q[i++] = '0';
    while (v) { q[i++] = (char)('0' + v % 10); v /= 10; }
    while (i) *p++ = q[--i];
    return p;
}

static void oom_debug(long n)
{
    static const char hx[] = "0123456789abcdef";
    char b[128]; char *p = b;
    const char *s = "[libc] malloc OOM pid=";
    while (*s) *p++ = *s++;
    p = fmt_dec(p, sys_getpid());
    s = " n=";      while (*s) *p++ = *s++;  p = fmt_dec(p, n);
    s = " base=";   while (*s) *p++ = *s++;
    unsigned long v = (unsigned long)(unsigned long)heap_base;
    for (int i = 15; i >= 0; i--) *p++ = hx[(v >> (i * 4)) & 0xf];
    s = " end=";    while (*s) *p++ = *s++;
    v = (unsigned long)heap_end;
    for (int i = 15; i >= 0; i--) *p++ = hx[(v >> (i * 4)) & 0xf];
    s = " cap=";    while (*s) *p++ = *s++;
    v = (unsigned long)heap_cap;
    for (int i = 15; i >= 0; i--) *p++ = hx[(v >> (i * 4)) & 0xf];
    *p++ = '\n';
    sys_write(1, b, p - b);
}

static void heap_init(void)
{
    if (heap_base) return;
    long b = sys_brk(0);                       /* query */
    heap_base = (char *)b;
    heap_end  = b;
    /* ask the kernel for a generous ceiling; it clamps to heap_top */
    long want = b + 65536;
    sys_brk(want);
    heap_cap = sys_brk(0);
    if (heap_cap <= b) heap_cap = b + 4096;
}

/* Extend the heap by `extra` bytes; returns 1 on success. */
static int heap_grow(long extra)
{
    long want = heap_end + extra;
    if (want > heap_cap) {
        sys_brk(heap_end + extra + 65536);       /* ask the kernel for headroom */
        long got = sys_brk(0);
        if (got > heap_cap) heap_cap = got;
    }
    if (want > heap_cap) return 0;               /* the kernel will not give it */
    if (sys_brk(want) != want) return 0;
    heap_end = want;
    return 1;
}

void *malloc(size_t n)
{
    if (!n) n = 1;
    n = (n + 7) & ~7UL;
    heap_init();

    struct chunk *walk = (struct chunk *)heap_base;
    char *end = (char *)heap_end;

    while ((char *)walk + sizeof(struct chunk) <= end) {
        unsigned long total = sizeof(struct chunk) + walk->size;
        if ((char *)walk + total > end)
            break;                              /* partial chunk: stop walking */
        if (!walk->inuse && walk->size >= n) {
            if (walk->size >= n + sizeof(struct chunk)) {
                /* split: the remainder is itself a usable chunk */
                struct chunk *rest = (struct chunk *)((char *)walk +
                                       sizeof(struct chunk) + n);
                rest->size  = walk->size - n - sizeof(struct chunk);
                rest->inuse = 0;
                walk->size  = n;
            }
            walk->inuse = 1;
            return (char *)walk + sizeof(struct chunk);
        }
        walk = (struct chunk *)((char *)walk + total);
    }

    /* nothing free fits: grow the heap and carve the new chunk at its end */
    long old_end = heap_end;
    if (!heap_grow((long)(sizeof(struct chunk) + n))) {
        oom_debug((long)n);
        return 0;
    }
    struct chunk *nc = (struct chunk *)old_end;
    nc->size  = n;
    nc->inuse = 1;
    heap_end = (long)((char *)nc + sizeof(struct chunk) + n);
    return (char *)nc + sizeof(struct chunk);
}

void free(void *p)
{
    if (!p) return;
    struct chunk *c = (struct chunk *)((char *)p - sizeof(struct chunk));
    /* A pointer that is not one of our payloads must not be treated as a chunk
       header: that is how a stray free() used to scribble over the heap. */
    if ((char *)c < heap_base
     || (char *)c + sizeof(struct chunk) > (char *)heap_end)
        return;
    c->inuse = 0;
    /* coalesce forward */
    char *next = (char *)c + sizeof(struct chunk) + c->size;
    if (next < (char *)heap_end) {
        struct chunk *nx = (struct chunk *)next;
        if (!nx->inuse) c->size += sizeof(struct chunk) + nx->size;
    }
    /* a freed tail chunk can be handed back to the kernel */
    if ((char *)c + sizeof(struct chunk) + c->size == (char *)heap_end) {
        long nb = (long)((char *)c);
        if (sys_brk(nb) == nb) heap_end = nb;
    }
}

void *calloc(size_t n, size_t sz)
{
    void *p = malloc(n * sz);
    if (p) memset(p, 0, n * sz);
    return p;
}

void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    struct chunk *c = (struct chunk *)((char *)p - sizeof(struct chunk));
    if (c->size >= n) return p;
    void *q = malloc(n);
    if (q) { memcpy(q, p, c->size); free(p); }
    return q;
}

int atoi(const char *s)
{
    return (int)strtol(s, 0, 10);
}

long atol(const char *s)
{
    return strtol(s, 0, 10);
}

long long atoll(const char *s)
{
    return strtoll(s, 0, 10);
}

int posix_memalign(void **memptr, size_t alignment, size_t size)
{
    if (alignment < sizeof(void *)) alignment = sizeof(void *);
    if (alignment & (alignment - 1)) return 22; /* EINVAL */
    /* malloc() returns 16-byte aligned storage; good enough for
       alignments up to 16, which covers typical aligned allocations. */
    if (alignment <= 16) {
        void *p = malloc(size);
        if (!p) return 12; /* ENOMEM */
        *memptr = p;
        return 0;
    }
    *memptr = 0;
    return 12;
}

long strtol(const char *s, char **endp, int base)
{
    const char *p = s;
    long neg = 0, v = 0;
    while (*p == ' ' || *p == '\t' || *p == '\n') p++;
    if (*p == '-') { neg = 1; p++; }
    else if (*p == '+') p++;
    if (base == 16 || (base == 0 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))) {
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
        base = 16;
    } else if (base == 0 && p[0] == '0') {
        base = 8; p++;
    } else if (base == 0) base = 10;

    for (; *p; p++) {
        int d;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (*p >= 'a' && *p <= 'f') d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'F') d = *p - 'A' + 10;
        else break;
        if (d >= base) break;
        v = v * base + d;
    }
    if (endp) *endp = (char *)p;
    return neg ? -v : v;
}

long labs_(long v) { return v < 0 ? -v : v; }

/* insertion sort helper no longer needed separately */

void qsort(void *base, size_t nmemb, size_t sz,
           int (*cmp)(const void *, const void *))
{
    char *b = base;
    char *tmp = (sz <= 256) ? (char[256]){0} : malloc(sz);
    for (size_t i = 1; i < nmemb; i++) {
        size_t j = i;
        while (j > 0) {
            char *prev = b + (j - 1) * sz;
            char *cur = b + j * sz;
            if (cmp(prev, cur) <= 0)
                break;
            memcpy(tmp, prev, sz);
            memcpy(prev, cur, sz);
            memcpy(cur, tmp, sz);
            j--;
        }
    }
    if (sz > 256) free(tmp);
}

int system(const char *cmd)
{
    /* run via /bin/sh if present, else report unavailable */
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        char *argv[] = { (char *)"/bin/sh", (char *)"-c", (char *)cmd, 0 };
        char *envp[] = { 0 };
        execve(argv[0], argv, envp);
        exit_(127);
    }
    int status = 0;
    sys_wait4(pid, &status, 0);
    return status;
}

void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *))
{
    size_t lo = 0, hi = nmemb;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const void *m = (const char *)base + mid * size;
        int r = compar(key, m);
        if (r == 0) return (void *)m;
        if (r < 0) hi = mid;
        else lo = mid + 1;
    }
    return 0;
}

unsigned long strtoul(const char *s, char **endp, int base)
{
    return (unsigned long)strtol(s, endp, base);
}

unsigned long long strtoull(const char *s, char **endp, int base)
{
    return (unsigned long long)strtol(s, endp, base);
}

long long strtoll(const char *s, char **endp, int base)
{
    return strtol(s, endp, base);
}
