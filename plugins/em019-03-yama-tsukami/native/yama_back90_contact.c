#include "yama_back90_contact.h"

/* Every arithmetic stage is binary32. Do not enable fast-math or FMA. */
static float fu_dot(const float a[3], const float b[3])
{
    float s = 0.0f;
    s = s + a[0] * b[0];
    s = s + a[1] * b[1];
    return s + a[2] * b[2];
}

static float fu_clamp(float x)
{
    if (x > 1.0f) return 1.0f;
    if (x < -1.0f) return -1.0f;
    return x;
}

static float fu_sqrtf(float x)
{
#if defined(__arm__)
    float y;
    __asm__("vsqrt.f32 %0, %1" : "=t"(y) : "t"(x));
    return y;
#else
    return __builtin_sqrtf(x);
#endif
}

static void fu_normalize(float v[3])
{
    /* vdot.q (w=0), vrsq, zero-length selection, vscl [-1,1]. */
    float square = fu_dot(v, v);
    float scale = square == 0.0f ? 0.0f : 1.0f / fu_sqrtf(square);
    for (unsigned int i = 0; i < 3; ++i) v[i] = fu_clamp(v[i] * scale);
}

static float fu_vasin(float x)
{
    /* Replacement ONLY for VFPU vasin.s, whose output is asin(x)*2/pi.
     * 08897BF4 reduces its input to |x|<=sqrt(1/2) before calling this.
     * Taylor coefficients: binomial(2k,k)/(4^k*(2k+1))*2/pi, k=0..23,
     * rounded once to binary32. Analytic tail < 1e-10 on that interval;
     * float evaluation/coefficient rounding dominates. This is not a PSP LUT
     * emulation and may differ at angle-unit quantization boundaries.
     */
    static const float c[24] = {
        0x1.45f306p-1f, 0x1.b2995ep-4f, 0x1.8723a2p-5f, 0x1.d1a452p-6f,
        0x1.3ce52ap-6f, 0x1.d2b33ep-7f, 0x1.69fde6p-7f, 0x1.235134p-7f,
        0x1.e1f568p-8f, 0x1.9744e6p-8f, 0x1.5e0eb8p-8f, 0x1.3116f4p-8f,
        0x1.0cfcc4p-8f, 0x1.def754p-9f, 0x1.ae01fcp-9f, 0x1.84db42p-9f,
        0x1.61dfc6p-9f, 0x1.43d6e4p-9f, 0x1.29d346p-9f, 0x1.131ddcp-9f,
        0x1.fe4eccp-10f, 0x1.dafcccp-10f, 0x1.bb8fc2p-10f, 0x1.9f744ap-10f
    };
    float z = x * x;
    float p = c[23];
    for (int k = 22; k >= 0; --k) p = c[k] + z * p;
    return x * p;
}

static float fu_acos(float x)
{
    /* 08897BF4..08897C4C. Constants: 3f3504f3, 3fc90fdb.
     * Keep both vocp (1-x) steps: simplifying to conventional acos changes
     * cancellation/rounding near +1 and the later integer quantization.
     */
    float a;
    float magnitude = x < 0.0f ? -x : x;
    if (magnitude < 0x1.6a09e6p-1f) {
        a = fu_vasin(x);
    } else {
        float square = x * x;
        a = fu_vasin(fu_sqrtf(1.0f - square));
        a = (1.0f - a) * (x < 0.0f ? -1.0f : 1.0f);
    }
    return (1.0f - a) * 0x1.921fb6p+0f;
}

static unsigned int fu_units(float dot)
{
    float angle = fu_acos(fu_clamp(dot));
    float degrees = (180.0f * angle) / 0x1.921fb6p+1f; /* 40490fdb */
    if (degrees < 0.0f) degrees = degrees + 360.0f;
    return ((unsigned int)(degrees * 0x1.6c16c2p+7f)) & 0xffffu; /* 43360b61 */
}

static unsigned int fu_angle_sum(const float triangle[3][3], const float p[3])
{
    float v[3][3];
    for (unsigned int i = 0; i < 3; ++i) {
        for (unsigned int j = 0; j < 3; ++j) v[i][j] = triangle[i][j] - p[j];
        fu_normalize(v[i]);
    }
    return fu_units(fu_dot(v[0], v[1])) + fu_units(fu_dot(v[1], v[2]))
         + fu_units(fu_dot(v[2], v[0]));
}

int shen_back_fu_triangle(const float triangle[3][3], const float position[3],
                          float low, float high, float out[3])
{
    float u[3], v[3], n[3], top[3], bottom[3], delta[3];
    for (unsigned int i = 0; i < 3; ++i) {
        u[i] = triangle[2][i] - triangle[1][i];
        v[i] = triangle[0][i] - triangle[1][i];
        top[i] = position[i];
        bottom[i] = position[i];
    }
    top[1] = position[1] + high;
    bottom[1] = position[1] + low;
    n[0] = u[1] * v[2] - u[2] * v[1];
    n[1] = u[2] * v[0] - u[0] * v[2];
    n[2] = u[0] * v[1] - u[1] * v[0];
    fu_normalize(n);
    float d = -n[0] * triangle[0][0];
    d = d - n[1] * triangle[0][1];
    d = d - n[2] * triangle[0][2];
    float distance = n[0] * top[0] + n[1] * (top[1] - 30.0f);
    distance = n[2] * top[2] + distance;
    distance = d + distance;
    if (distance == 0.0f) {
        out[0] = top[0];
        out[1] = top[1] - 30.0f;
        out[2] = top[2];
        if (fu_angle_sum(triangle, out) >= 0xf000u) return 2;
    }
    for (unsigned int i = 0; i < 3; ++i) delta[i] = bottom[i] - top[i];
    distance = n[0] * top[0] + n[1] * top[1];
    distance = d + (n[2] * top[2] + distance);
    float denom = n[0] * delta[0] + n[1] * delta[1];
    denom = n[2] * delta[2] + denom;
    float t = -distance / denom;
    for (unsigned int i = 0; i < 3; ++i) {
        out[i] = top[i] + delta[i] * t;
        u[i] = top[i] - out[i];
        v[i] = bottom[i] - out[i];
    }
    fu_normalize(u);
    fu_normalize(v);
    /* NaN from a parallel/degenerate segment also fails this comparison,
     * as at 09AD722C; no float-to-integer operation occurs on that path.
     */
    if (!(fu_dot(v, u) < 0.0f)) return 0;
    return fu_angle_sum(triangle, out) >= 0xf000u ? 1 : 0;
}
