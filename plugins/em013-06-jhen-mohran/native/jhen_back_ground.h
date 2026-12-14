/* JP96 024B0BBC, 020FBA60, 02030ED0 and 020FCB3C semantics. */
#ifndef JHEN_BACK_GROUND_H
#define JHEN_BACK_GROUND_H
#include <math.h>
#include <stdbool.h>
#include "jhen_back_polygons_gen.h"

static unsigned jhen_back_set(unsigned area, unsigned clip, float frame, float sampled, unsigned mask) {
    if (area != 1) {
        if (clip == 200 && frame >= 650.f && frame <= 1630.f) return 11;
        if (clip == 109 || (clip == 106 && sampled < 230.f)) return 1;
        return 2;
    }
    if (clip == 2) return 2;
    if (clip == 3 || clip == 4) return 3;
    if (clip == 7 || clip == 9 || clip == 10 || clip == 19 || clip == 29 ||
        (clip >= 39 && clip <= 42) || (clip >= 50 && clip <= 52)) return 2;
    if (clip == 11) return frame >= 80.f ? 2 : 3;
    if (clip == 109) return 1;
    if (clip == 23 || clip == 47 || clip == 111 || clip == 114) return 3;
    if (clip >= 100 && clip <= 103) {
        /* 100 is the ordinary default; 101..103 source lookup = 3,2,2. */
        if (clip == 101) return 3;
        if (clip >= 102) return 2;
    }
    bool special = clip == 18 && frame >= 180.f && frame <= 240.f;
    unsigned pair = mask & 0x3000u;
    if (!pair) return special ? 5 : 0;
    if (pair == 0x3000u) return special ? 6 : 4;
    if (pair & 0x2000u) return special ? 10 : 8;
    return special ? 9 : 7;
}

static void jhen_back_transform(const float m[16], const float p[3], float out[3]) {
    for (unsigned i=0;i<3;i++) out[i]=m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2]+m[12+i];
}

/* General affine inverse: source bones include animated scale. */
static bool jhen_back_local(const float m[16], const float p[3], float out[3]) {
    float a=m[0], b=m[4], c=m[8], d=m[1], e=m[5], f=m[9], g=m[2], h=m[6], i=m[10];
    float det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if (!isfinite(det) || det == 0.f) return false;
    float x=p[0]-m[12], y=p[1]-m[13], z=p[2]-m[14];
    out[0]=((e*i-f*h)*x+(c*h-b*i)*y+(b*f-c*e)*z)/det;
    out[1]=((f*g-d*i)*x+(a*i-c*g)*y+(c*d-a*f)*z)/det;
    out[2]=((d*h-e*g)*x+(b*g-a*h)*y+(a*e-b*d)*z)/det;
    return true;
}

/* Source projects into XZ, accepts both winding orders, then tests the
 * triangle plane against [originY+distance, originY]. */
static bool jhen_back_triangle_slope(const float a[3], const float b[3], const float c[3],
                                     const float origin[3], float distance, float min_ny, float *height) {
    float ab=(b[0]-a[0])*(origin[2]-a[2])-(b[2]-a[2])*(origin[0]-a[0]);
    float bc=(c[0]-b[0])*(origin[2]-b[2])-(c[2]-b[2])*(origin[0]-b[0]);
    float ca=(a[0]-c[0])*(origin[2]-c[2])-(a[2]-c[2])*(origin[0]-c[0]);
    if (!((ab>=0.f && bc>=0.f && ca>=0.f)||(ab<=0.f && bc<=0.f && ca<=0.f))) return false;
    float x=a[0]-b[0], y=a[1]-b[1], z=a[2]-b[2];
    float u=c[0]-a[0], v=c[1]-a[1], w=c[2]-a[2];
    float nx=y*w-z*v, ny=z*u-x*w, nz=x*v-y*u;
    if (fabsf(ny) < min_ny) return false;
    float py=-((nx*origin[0]+nz*origin[2])-(nz*a[2]+nx*a[0]+ny*a[1]))/ny;
    if (!isfinite(py)) return false;
    if (distance < 0.f ? (py<origin[1]+distance || py>origin[1]) :
                        (py>origin[1]+distance || py<origin[1])) return false;
    *height=py;
    return true;
}

static bool jhen_back_triangle(const float a[3], const float b[3], const float c[3],
                               const float origin[3], float distance, float *height) {
    return jhen_back_triangle_slope(a, b, c, origin, distance, 0.8139999508857727f, height);
}
#endif
