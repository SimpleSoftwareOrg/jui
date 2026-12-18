#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef float float_t;
typedef double double_t;
#define HUGE_VAL __builtin_huge_val()
#define HUGE_VALF __builtin_huge_valf()
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define M_PI 3.14159265358979323846
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define isnormal(x) __builtin_isnormal(x)
#define signbit(x) __builtin_signbit(x)
#define fpclassify(x) __builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL, FP_ZERO, x)
#define isgreater(x, y) __builtin_isgreater(x, y)
#define isgreaterequal(x, y) __builtin_isgreaterequal(x, y)
#define isless(x, y) __builtin_isless(x, y)
#define islessequal(x, y) __builtin_islessequal(x, y)
#define islessgreater(x, y) __builtin_islessgreater(x, y)
#define isunordered(x, y) __builtin_isunordered(x, y)
double fabs(double x);
double floor(double x);
double ceil(double x);
double sqrt(double x);
double pow(double x, double y);
double cos(double x);
double sin(double x);
double tan(double x);
double acos(double x);
double asin(double x);
double atan(double x);
double atan2(double y, double x);
double fmod(double x, double y);
double exp(double x);
double log(double x);
double log2(double x);
double log10(double x);
double round(double x);
double trunc(double x);
double rint(double x);
double nearbyint(double x);
long lround(double x);
long lrint(double x);
double frexp(double x, int *exponent);
double ldexp(double x, int exponent);
double modf(double x, double *integer);
double fmin(double x, double y);
double fmax(double x, double y);
double hypot(double x, double y);
double cbrt(double x);
double copysign(double x, double y);
float fabsf(float x);
float floorf(float x);
float ceilf(float x);
float sqrtf(float x);
float powf(float x, float y);
float cosf(float x);
float sinf(float x);
float acosf(float x);
float atan2f(float y, float x);
float fmodf(float x, float y);
float roundf(float x);
float truncf(float x);
long lroundf(float x);
float fminf(float x, float y);
float fmaxf(float x, float y);
float expf(float x);
float logf(float x);
float ldexpf(float x, int exponent);
float frexpf(float x, int *exponent);
float copysignf(float x, float y);
float tanf(float x);
float atanf(float x);
float asinf(float x);
float hypotf(float x, float y);
float log2f(float x);
float log10f(float x);
float exp2f(float x);
double exp2(double x);
float cbrtf(float x);
float rintf(float x);
float nearbyintf(float x);
long lrintf(float x);
float modff(float x, float *integer);
double sinh(double x);
double cosh(double x);
double tanh(double x);
float tanhf(float x);
double expm1(double x);
double log1p(double x);
double remainder(double x, double y);
float remainderf(float x, float y);
double fma(double x, double y, double z);
float fmaf(float x, float y, float z);
double fdim(double x, double y);
double scalbn(double x, int exponent);
float scalbnf(float x, int exponent);
int ilogb(double x);
double logb(double x);
double nextafter(double x, double y);
float nextafterf(float x, float y);
long long llround(double x);
long long llrint(double x);
#ifdef __cplusplus
}
#endif
