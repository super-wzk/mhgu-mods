#pragma once
float sinf(float); float cosf(float); float sqrtf(float); float atan2f(float,float);
float fabsf(float); float fminf(float,float); float fmaxf(float,float);
float floorf(float); float ceilf(float); float fmodf(float,float); float acosf(float);
double sqrt(double); double sin(double); double cos(double); double fabs(double);
#define isfinite(x) __builtin_isfinite(x)

#define INFINITY (__builtin_inff())
long lroundf(float); float roundf(float); float powf(float,float);
float fmaf(float,float,float);
float atanf(float);
float modff(float,float *);
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)

static inline float hypotf(float x,float y){return sqrtf(x*x+y*y);}
