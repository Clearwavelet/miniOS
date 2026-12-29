#ifndef _MATH_H
#define _MATH_H
#ifdef __cplusplus
extern "C" {
#endif
#define HUGE_VAL (__extension__ 1e1000000000000000000.0)
#define M_PI 3.14159265358979323846
double fabs(double); double floor(double); double ceil(double);
double sqrt(double); double pow(double, double); double exp(double);
double log(double); double sin(double); double cos(double);
long labs(long); double atof(const char *);
double round(double); double trunc(double);
double frexp(double, int *); double ldexp(double, int);
double acos(double); double asin(double); double atan(double); double atan2(double, double);
double cosh(double); double sinh(double); double tan(double); double tanh(double);
double fmod(double, double); double log10(double); double modf(double, double *);
double acosh(double); double asinh(double); double atanh(double); double cbrt(double);
double copysign(double, double); double erf(double); double erfc(double); double expm(double);
double fdim(double, double); double fma(double, double, double); double fmax(double, double);
double fmin(double, double); double hypot(double, double); double ilogb(double);
double lgamma(double); double logb(double); double nearbyint(double); double nextafter(double, double);
double nexttoward(double, double); double remainder(double, double); double remquo(double, double, int *);
double rint(double); double scalbln(double, long); double scalbn(double, int); double tgamma(double);
long double acosl(long double); long double asinl(long double); long double atanl(long double);
long double atan2l(long double, long double); long double coshl(long double); long double sinhl(long double);
long double tanl(long double); long double tanhl(long double); long double fmodl(long double, long double);
long double log10l(long double); long double modfl(long double, long double *); long double acoshl(long double);
long double asinhl(long double); long double atanhl(long double); long double cbrtl(long double);
long double copysignl(long double, long double); long double erfl(long double); long double erfcl(long double);
long double expl(long double); long double fdiml(long double, long double); long double fmal(long double, long double, long double);
long double fmaxl(long double, long double); long double fminl(long double, long double); long double hypotl(long double, long double);
long double ilogbl(long double); long double lgammal(long double); long double logbl(long double);
long double nearbyintl(long double); long double nextafterl(long double, long double); long double nexttowardl(long double, long double);
long double powl(long double, long double); long double remainderl(long double, long double); long double remquol(long double, long double, int *);
long double rintl(long double); long double scalblnl(long double, long); long double scalbnl(long double, int);
long double sinl(long double); long double cosl(long double); long double sqrtl(long double); long double tanl(long double);
long double logl(long double); long double fabsl(long double); long double floorl(long double); long double ceill(long double);
long double roundl(long double); long double truncl(long double); long double frexpl(long double, int *); long double ldexpl(long double, int);
float acosf(float); float asinf(float); float atanf(float); float atan2f(float, float); float coshf(float); float sinhf(float);
float tanf(float); float tanhf(float); float fmodf(float, float); float log10f(float); float modff(float, float *);
float acoshf(float); float asinhf(float); float atanhf(float); float cbrtf(float); float copysignf(float, float);
float erff(float); float erfcf(float); float expf(float); float fdimf(float, float); float fmaf(float, float, float);
float fmaxf(float, float); float fminf(float, float); float hypotf(float, float); float ilogbf(float);
float lgammaf(float); float logbf(float); float nearbyintf(float); float nextafterf(float, float); float nexttowardf(float, float);
float powf(float, float); float remainderf(float, float); float remquof(float, float, int *); float rintf(float);
float scalblnf(float, long); float scalbnf(float, int); float sinf(float); float cosf(float); float sqrtf(float);
float logf(float); float fabsf(float); float floorf(float); float ceilf(float); float roundf(float); float truncf(float);
float frexpf(float, int *); float ldexpf(float, int); float tgammaf(float); float tgammal(long double);
long llrint(double); long llrintf(float); long llrintl(long double); long llround(double); long llroundf(float); long llroundl(long double);
long lrint(double); long lrintf(float); long lrintl(long double); long lround(double); long lroundf(float); long lroundl(long double);
double nan(const char *); float nanf(const char *); long double nanl(const char *);
typedef double double_t; typedef float float_t;
#define FP_INFINITE 1
#define FP_NAN 2
#define FP_NORMAL 3
#define FP_SUBNORMAL 4
#define FP_ZERO 5
double exp2(double); float exp2f(float); long double exp2l(long double);
double expm1(double); float expm1f(float); long double expm1l(long double);
double log1p(double); float log1pf(float); long double log1pl(long double);
double log2(double); float log2f(float); long double log2l(long double);
#define FP_FAST_FLOAT 1
#define FP_FAST_DOUBLE 1
#define FP_FAST_LONG_DOUBLE 1
#define FP_ROMAN 0
#ifdef __cplusplus
}
#endif
#endif
