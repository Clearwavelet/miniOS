/* mathf.c -- soft-float + builtin helpers compiled with -mcmodel=medany so
 * they link cleanly at VA 0x80400000 (prebuilt libgcc.a members use
 * absolute R_RISCV_HI20 relocations that overflow at that address). */
#include <stdint.h>

typedef union { double d; uint64_t u; } DU;
typedef union { float f; uint32_t u; } FU;

#define MANT53 0xFFFFFFFFFFFFFULL
#define DBIAS  1023

static uint64_t clz64(uint64_t v)
{
    uint64_t n = 0;
    if (!v) return 64;
    while (!(v & (1ULL << 63))) { v <<= 1; n++; }
    return n;
}

/* ---- integer builtins ---- */
int __clzsi2(uint32_t v)
{
    if (!v) return 32;
    uint32_t n = 0;
    while (!(v & (1u << 31))) { v <<= 1; n++; }
    return (int)n;
}
int __clzdi2(uint64_t v) { return (int)clz64(v); }
int __ctzsi2(uint32_t v)
{
    if (!v) return 32;
    uint32_t n = 0;
    while (!(v & 1)) { v >>= 1; n++; }
    return (int)n;
}
int __ctzdi2(uint64_t v)
{
    if (!v) return 64;
    uint64_t n = 0;
    while (!(v & 1)) { v >>= 1; n++; }
    return (int)n;
}
uint32_t __bswapsi2(uint32_t v)
{
    return (v >> 24) | ((v >> 8) & 0xFF00u) | ((v << 8) & 0xFF0000u) | (v << 24);
}
uint64_t __bswapdi2(uint64_t v)
{
    return ((v >> 56) | ((v >> 40) & 0xFF00ULL) | ((v >> 24) & 0xFF0000ULL) |
            ((v >> 8) & 0xFF000000ULL) | ((v << 8) & 0xFF00000000ULL) |
            ((v << 24) & 0xFF0000000000ULL) | ((v << 40) & 0xFF000000000000ULL) |
            (v << 56));
}

/* ---- double division ---- */
double __divdf3(double a, double b)
{
    DU x = { .d = a }, y = { .d = b }, r;
    int sx = (int)(x.u >> 63), sy = (int)(y.u >> 63);
    int ex = (int)((x.u >> 52) & 0x7FF), ey = (int)((y.u >> 52) & 0x7FF);
    uint64_t mx = x.u & MANT53, my = y.u & MANT53;

    if (ex == 0x7FF || ey == 0x7FF) {
        int nanx = (ex == 0x7FF && mx != 0), nany = (ey == 0x7FF && my != 0);
        if (nanx || nany) { r.u = (uint64_t)sx << 63 | 0x7FFULL << 52; return r.d; }
        if (ex == 0x7FF && ey == 0x7FF) { r.u = (uint64_t)sx << 63 | 0x7FFULL << 52; return r.d; }
        if (ex == 0x7FF) { r.u = (uint64_t)sx << 63 | 0x7FFULL << 52; return r.d; }
        r.u = (uint64_t)sx << 63; /* x/inf -> +-0 */
        return r.d;
    }
    if (!mx && !my) { r.u = 0x7FFULL << 52; return r.d; }        /* 0/0 */
    if (!mx) { r.u = (uint64_t)sx << 63; return r.d; }           /* 0/y */
    if (!my) { r.u = (uint64_t)(sx ^ sy) << 63 | 0x7FFULL << 52; return r.d; } /* x/0 = inf */

    /* normalize subnormals */
    if (!ex) { int d = (int)clz64(mx); ex = 1; mx <<= d + 1; }
    if (!ey) { int d = (int)clz64(my); ey = 1; my <<= d + 1; }

    /* mx, my in [2^52, 2^53). Bit-by-bit long division: q = floor(mx*2^54/my)
     * in [2^53, 2^55); rem is the exact remainder (< my). */
    uint64_t q = 0, rem = mx;
    for (int i = 0; i < 54; i++) {
        rem <<= 1;
        if (rem >= my) { rem -= my; q = (q << 1) | 1; }
        else q <<= 1;
    }
    /* round-to-nearest-even */
    uint64_t rem2 = rem << 1;
    if (rem2 > my || (rem2 == my && (q & 1))) q++;

    /* value = (mx/my) * 2^(ex-ey) = q * 2^(ex-ey-54); with mantissa form
     * q * 2^(E-52), E = ex - ey - 2 */
    int E = ex - ey - 2;

    /* normalize q into [2^52, 2^53) */
    while (q >= (1ULL << 53)) { q >>= 1; E++; rem = 0; }
    while (q < (1ULL << 52))  { q <<= 1; E--; rem = 0; }

    if (E > 0x7FE) { r.u = (uint64_t)(sx ^ sy) << 63 | 0x7FFULL << 52; return r.d; }
    if (E < 1) {
        /* subnormal or zero */
        if (E < -52) { r.u = (uint64_t)(sx ^ sy) << 63; return r.d; }
        int sh = 1 - E;                 /* bits beyond the 53-bit window */
        uint64_t mm = q >> sh;
        uint64_t rr = q & (((1ULL << sh) - 1));
        if (rr && (rr > ((1ULL << (sh - 1))) ||
                   (rr == (1ULL << (sh - 1)) && (mm & 1)))) mm++;
        r.u = (uint64_t)(sx ^ sy) << 63 | mm;
        return r.d;
    }
    r.u = (uint64_t)(sx ^ sy) << 63 | (uint64_t)E << 52 | (q & MANT53);
    return r.d;
}

/* ---- conversions ---- */
double __floatsidf(int64_t v)
{
    DU r; uint64_t m; int s = 0;
    if (v < 0) { s = 1; m = (uint64_t)(-(int64_t)v); }
    else m = (uint64_t)v;
    if (!m) { r.u = (uint64_t)s << 63; return r.d; }
    int sh = (int)clz64(m);            /* 64 - bitlen */
    m <<= sh;                          /* top bit now at bit 63 */
    int e = 1023 + 63 - sh;
    r.u = (uint64_t)s << 63 | (uint64_t)e << 52 | ((m >> 11) & MANT53);
    return r.d;
}
double __floatunsidf(uint64_t v) { return __floatsidf((int64_t)v); }
double __floatundidf(uint64_t v)
{
    DU r;
    if (!v) { r.u = 0; return r.d; }
    int sh = (int)clz64(v);
    v <<= sh;
    int e = 1023 + 63 - sh;
    r.u = (uint64_t)e << 52 | ((v >> 11) & MANT53);
    return r.d;
}
int64_t __fixdfsi(double d)
{
    DU x = { .d = d };
    int s = (int)(x.u >> 63);
    int e = (int)((x.u >> 52) & 0x7FF);
    uint64_t m = x.u & MANT53;
    if (!e || e == 0x7FF) return 0;    /* zero / inf / nan -> 0 (approx) */
    m |= 1ULL << 52;
    int shift = e - 1023 - 52;
    if (shift >= 0) { uint64_t v = m << shift; return s ? -(int64_t)v : (int64_t)v; }
    uint64_t v = m >> (-shift);
    return s ? -(int64_t)v : (int64_t)v;
}
uint64_t __fixunsdfdi(double d)
{
    DU x = { .d = d };
    int e = (int)((x.u >> 52) & 0x7FF);
    uint64_t m = x.u & MANT53;
    if (!e || e == 0x7FF) return 0;
    m |= 1ULL << 52;
    int shift = e - 1023 - 52;
    if (shift >= 0) return m << shift;
    return m >> (-shift);
}
double __extendsfdf2(float f)
{
    FU x = { .f = f }; DU r;
    int s = (int)(x.u >> 31);
    int e = (int)((x.u >> 23) & 0xFF);
    uint32_t m = x.u & 0x7FFFFFu;
    if (e == 0xFF) {
        r.u = (uint64_t)s << 63 | 0x7FFULL << 52 | (uint64_t)m << 29;
        return r.d;
    }
    if (!e) {
        if (!m) { r.u = (uint64_t)s << 63; return r.d; }
        int k = 0;
        while (!(m & (1u << 22))) { m <<= 1; k++; }
        int ee = 897 - k;             /* 1023 - 126 - k */
        r.u = (uint64_t)s << 63 | (uint64_t)ee << 52 | (uint64_t)(m & 0x7FFFFFu) << 29;
        return r.d;
    }
    r.u = (uint64_t)s << 63 | (uint64_t)(e + (1023 - 127)) << 52 | (uint64_t)m << 29;
    return r.d;
}
float __truncdfsf2(double d)
{
    DU x = { .d = d }; FU r;
    int s = (int)(x.u >> 63);
    int e = (int)((x.u >> 52) & 0x7FF);
    uint64_t m = x.u & MANT53;
    if (e == 0x7FF) {
        r.u = (uint32_t)s << 31 | 0xFFu << 23 | (m ? 0x7FFFFFu : 0);
        return r.f;
    }
    if (!e) { r.u = (uint32_t)s << 31; return r.f; }
    m |= 1ULL << 52;
    int ee = e + (127 - 1023);
    if (ee >= 0xFF) { r.u = (uint32_t)s << 31 | 0xFFu << 23; return r.f; }
    if (ee <= 0) {
        int sh = 1 - ee;                       /* extra bits shifted out */
        uint64_t mm = m >> sh;
        uint64_t rr = m & ((1ULL << sh) - 1);
        if (rr && (rr > (1ULL << (sh - 1)) ||
                   (rr == (1ULL << (sh - 1)) && (mm & 1)))) mm++;
        r.u = (uint32_t)s << 31 | (uint32_t)(mm & 0x7FFFFFu);
        return r.f;
    }
    r.u = (uint32_t)s << 31 | (uint32_t)ee << 23 | (uint32_t)((m >> 29) & 0x7FFFFFu);
    return r.f;
}

double frexp(double x, int *exp)
{
    DU v = { .d = x };
    int e = (int)((v.u >> 52) & 0x7FF);
    if (e == 0) { *exp = 0; return x; }
    if (e == 0x7FF) { *exp = 0; return x; }
    *exp = e - 1022;
    v.u = (v.u & ~(0x7FFULL << 52)) | (1022ULL << 52);
    return v.d;
}

double ldexp(double x, int exp)
{
    DU v = { .d = x };
    int e = (int)((v.u >> 52) & 0x7FF);
    if (e == 0 || e == 0x7FF) return x;
    e += exp;
    if (e <= 0 || e >= 0x7FF) return 0.0;
    v.u = (v.u & ~(0x7FFULL << 52)) | ((uint64_t)e << 52);
    return v.d;
}
