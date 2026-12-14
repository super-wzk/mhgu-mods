/* JP96 scm006 mode3, 0228B710: follow target /3 then clamp the eye.
 * Called at GU's existing virtual+58 boundary, before native scene collision.
 */
#ifndef JHEN_CABIN_CAMERA_H
#define JHEN_CABIN_CAMERA_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "jhen_cabin_camera_gen.h"
typedef struct { bool active; float target[3]; } JhenCabinCamera;
static bool jhen_cabin_contains(const float p[3]) {
    if (p[1] < jhen_cabin_volume_y || p[1] >= jhen_cabin_volume_y+jhen_cabin_volume_height) return false;
    for (unsigned i=0;i<4;i++) {
        const float *a=jhen_cabin_points[i], *b=jhen_cabin_points[(i+1)%4];
        if ((b[1]-a[1])*(p[0]-a[0])-(p[2]-a[1])*(b[0]-a[0])<0.f) return false;
    }
    return true;
}
static void jhen_cabin_pose(JhenCabinCamera *s, const float player[3], float eye[3], float target[3]) {
    for (unsigned i=0;i<3;i++) {
        float goal=player[i]+(i==1 ? jhen_cabin_target_height : 0.f);
        s->target[i]=s->active ? s->target[i]+(goal-s->target[i])/3.f : goal;
        target[i]=s->target[i];
    }
    s->active=true;
    uint16_t pitch=(uint16_t)(int)(jhen_cabin_pitch*(65536.f/360.f)+.5f);
    uint16_t yaw=(uint16_t)(int)(jhen_cabin_yaw*(65536.f/360.f)+.5f);
    float px=pitch*(6.2831853071795864769f/65536.f), py=yaw*(6.2831853071795864769f/65536.f);
    float horizontal=jhen_cabin_distance*cosf(px);
    eye[0]=target[0]+horizontal*sinf(py);
    eye[1]=target[1]-jhen_cabin_distance*sinf(px);
    eye[2]=target[2]+horizontal*cosf(py);
    /* Source mode3 has no lower-Y clamp. Limits are extents from pan_pos. */
    if (eye[0]<jhen_cabin_pan[0]) eye[0]=jhen_cabin_pan[0];
    if (eye[0]>jhen_cabin_pan[0]+jhen_cabin_limit[0]) eye[0]=jhen_cabin_pan[0]+jhen_cabin_limit[0];
    if (eye[1]>jhen_cabin_pan[1]+jhen_cabin_limit[1]) eye[1]=jhen_cabin_pan[1]+jhen_cabin_limit[1];
    if (eye[2]<jhen_cabin_pan[2]) eye[2]=jhen_cabin_pan[2];
    if (eye[2]>jhen_cabin_pan[2]+jhen_cabin_limit[2]) eye[2]=jhen_cabin_pan[2]+jhen_cabin_limit[2];
}
#endif
