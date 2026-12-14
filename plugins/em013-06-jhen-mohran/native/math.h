#pragma once
#define isfinite __builtin_isfinite
#define fabsf __builtin_fabsf
#define ceilf __builtin_ceilf
#define fminf __builtin_fminf
#define fmaxf __builtin_fmaxf
#define RUST __attribute__((pcs("aapcs")))
// Rust uses base AAPCS even when the C translation unit uses hard-float.
// A builtin can lower to a hard-float call to the soft-ABI compiler runtime.
#define sqrtf jhen_sqrtf
RUST float jhen_sqrtf(float);
#define fmaf jhen_fmaf
RUST float jhen_fmaf(float, float, float);
#define sinf jhen_sinf
#define cosf jhen_cosf
#define fmodf jhen_fmodf
#define hypotf jhen_hypotf
#define lroundf jhen_lroundf
RUST float sinf(float),cosf(float),fmodf(float,float),hypotf(float,float);
RUST long lroundf(float);

#define atan2f jhen_atan2f
RUST float atan2f(float,float);
