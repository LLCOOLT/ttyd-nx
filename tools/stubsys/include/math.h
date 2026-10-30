#pragma once
#ifdef __cplusplus
extern "C" {
#endif
double pow(double, double); float powf(float, float); double fmod(double, double); float fmodf(float, float);
double sqrt(double); float sqrtf(float); double floor(double); double ceil(double); double fabs(double); float fabsf(float);
double ldexp(double, int); double frexp(double, int *); double modf(double, double *); double exp(double); double log(double);
double sin(double); double cos(double); float sinf(float); float cosf(float);
#define HUGE_VAL __builtin_huge_val()
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#ifdef __cplusplus
}
#endif
