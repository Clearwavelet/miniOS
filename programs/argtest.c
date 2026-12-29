/* argtest.c - U-mode diagnostic: what does PID 1 actually receive?
 *
 * Prints argc, the argv array pointer, every argv entry (pointer plus the
 * first bytes it points at) and the current stack pointer.  Used to check
 * the kernel's execve-style entry convention (a0 = argc, a1 = argv).
 */
#include <unistd.h>

static void out(const char *s)
{
    long n = 0;
    while (s[n]) n++;
    write(1, s, n);
}

static void hex(unsigned long v)
{
    static const char d[] = "0123456789abcdef";
    char b[19];
    b[18] = 0;
    for (int i = 17; i >= 0; i--) { b[i] = d[v & 0xf]; v >>= 4; }
    out(b);
}

static void dec(long v)
{
    char b[12];
    int i = 11;
    if (v < 0) { out("-"); v = -v; }
    b[i] = 0;
    do { b[--i] = '0' + (char)(v % 10); v /= 10; } while (v);
    out(&b[i]);
}

static void bytes(const char *p, int n)
{
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)p[i];
        char b[3];
        b[2] = 0;
        b[0] = "0123456789abcdef"[c >> 4];
        b[1] = "0123456789abcdef"[c & 0xf];
        out(b);
        out(" ");
    }
}

int main(int argc, char **argv)
{
    long sp;
    __asm__ volatile("mv %0, sp" : "=r"(sp));

    out("argc="); dec(argc); out("\n");
    out("argv="); hex((unsigned long)argv); out("\n");
    out("sp=");   hex((unsigned long)sp);    out("\n");
    for (int i = 0; i < argc; i++) {
        out("argv["); dec(i); out("]="); hex((unsigned long)argv[i]);
        out(" bytes: "); bytes(argv[i], 12); out("\n");
    }
    out("argv[argc]="); hex((unsigned long)argv[argc]); out("\n");
    return 0;
}
