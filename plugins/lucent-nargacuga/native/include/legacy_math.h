#pragma once
#define isfinite(x) __builtin_isfinite(x)
#define fabsf(x) __builtin_fabsf(x)
/* Cortex-A57 VFP fused single arithmetic, no external libm dependency. */
static inline float lc_fmaf(float a,float b,float c){__asm__("vfma.f32 %0, %1, %2" : "+t"(c) : "t"(a),"t"(b));return c;}
#define fmaf(a,b,c) lc_fmaf(a,b,c)
static inline float fminf(float a,float b){return a<b?a:b;}
static inline float fmaxf(float a,float b){return a>b?a:b;}
