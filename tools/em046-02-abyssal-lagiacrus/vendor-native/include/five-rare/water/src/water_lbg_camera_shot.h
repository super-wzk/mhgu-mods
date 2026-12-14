/* JP96 light-bowgun shot camera: 21238C8 -> 212357C(type1),
 * then 227E91C -> 227E4CC. Separate from GU projectile presentation.
 * Coordinates and ticks are source units; final camera authority belongs
 * to the camera adapter, not the native projectile producer. */
#ifndef WATER_LBG_CAMERA_SHOT_H
#define WATER_LBG_CAMERA_SHOT_H
#include <stdbool.h>
#include <math.h>

typedef struct {
    bool active;
    float position[3],remaining,previous;
} WaterLbgCameraShot;

static inline void water_lbg_camera_shot_begin(WaterLbgCameraShot *s,
    const float position[3],bool local,bool camera_present,bool actor_allowed) {
    if(!local || !camera_present || !actor_allowed)return;
    for(unsigned n=0;n<3;n++)s->position[n]=position[n];
    s->active=true;s->remaining=s->previous=20.f;
}

/* 227E91C truncates before testing, so a fractional remainder below one
 * expires too. All three source camera slots advance before selection. */
static inline void water_lbg_camera_shot_tick(WaterLbgCameraShot *s,float tick) {
    s->previous=s->remaining;s->remaining-=tick;
    if((int)s->remaining<=0) {
        s->active=false;s->remaining=s->previous=0;
    }
}

/* 3129DD0's range-reduced polynomial, specialized to the shot envelope's
 * [pi/2,3pi/2] domain. Explicit fmaf keeps PPC fmadds/fnmsubs semantics. */
static inline float water_lbg_camera_shot_sine(float angle) {
    float x=angle*.6366197466850281f;
    int quadrant=(int)(x+.5f);
    x=x-(float)quadrant;
    float square=x*x,value;
    if(quadrant&1) {
        value=fmaf(-.02039858140051365f,square,.25359493494033813f);
        value=fmaf(value,square,-1.233696699142456f);
        value=fmaf(square,value,.9999999403953552f);
    } else {
        value=fmaf(-.0046016559936106205f,square,.07968003302812576f);
        value=fmaf(value,square,-.6459634304046631f);
        value=fmaf(square,value,1.5707963705062866f);
        value=value*x;
    }
    return quadrant&2?-value:value;
}

/* Owner1 is the source hunter camera slot. Other owners still advance the
 * state but do not consume this slot. Ground-query failure does not suppress
 * the effect. Type1 has no horizontal/second-half flags. */
static inline bool water_lbg_camera_shot_apply(const WaterLbgCameraShot *s,
    unsigned owner,bool ground_hit,float ground_y,float eye[3],float target[3]) {
    if(!s->active || owner!=1)return false;
    if(ground_hit && eye[1]<ground_y+15.f && eye[1]>ground_y-15.f)return false;
    float fraction=s->remaining/20.f;
    float angle=fmaf(fraction,180.f,90.f);
    angle=angle*6.2831854820251465f;
    angle=angle/360.f;
    float envelope=water_lbg_camera_shot_sine(angle)+1.f;
    envelope=fmaf(-envelope,.5f,1.f);
    float amplitude=12.f*envelope;
    float dx=s->position[0]-eye[0],dy=s->position[1]-eye[1],dz=s->position[2]-eye[2];
    float distance=sqrtf(fmaf(dz,dz,fmaf(dx,dx,dy*dy)));
    float attenuation=distance>2000.f?0.f:1.f-distance/2000.f;
    amplitude=amplitude*attenuation;
    if(((int)s->remaining>>1)&1)amplitude=-amplitude;
    eye[1]+=amplitude;target[1]+=amplitude;
    return true;
}
#endif
