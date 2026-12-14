/* MH3U v96 024A9B48, dispatched by 024AAF80 for 6/10 and 6/28.
 * World velocity, visual height and paired animation have separate owners.
 * Reuse Dire's verified 25B9354 / 25B924C arithmetic, without em075 policy.
 * Call once per source actor update; do not subdivide a long update.
 */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include "dire_motion.h"

typedef struct {
    float position[3], velocity[3], acceleration[3]; /* rec40/2D0/2E0 */
    float remaining, lean, visual_height;           /* rec320/448/70 */
    uint16_t yaw;
    uint8_t phase;
} JhenCruise;

typedef struct {
    float target[3], dt, cursor;
    bool fast, frame_gate;
} JhenCruiseInput;

typedef struct {
    bool play_idle, pair, done;
    DirePairedMotion motion;
} JhenCruiseOutput;

static inline uint16_t jhen_cruise_direction(const float *a,const float *b) {
    float angle=atan2f(b[0]-a[0],b[2]-a[2]);
    float scaled=angle*65536.f;
    return (uint16_t)(int32_t)(scaled/6.2831854820251465f+0.5f);
}
static inline uint16_t jhen_cruise_yaw(uint16_t current,float lean,float dt) {
    float degrees=30.f*lean;
    float scaled=degrees*65536.f;
    uint16_t target=(uint16_t)((int32_t)(scaled/360.f+0.5f)+0x8000);
    int delta=(int16_t)(target-current);
    unsigned step=(unsigned)((64.f*dt)*0.5f);
    if((unsigned)abs(delta)<step)return target;
    return (uint16_t)(current+(delta<0?-(int)step:(int)step));
}
static inline void jhen_cruise_stop(JhenCruise *s) {
    for(unsigned i=0;i<3;i++)s->velocity[i]=s->acceleration[i]=0;
}
static inline JhenCruiseOutput jhen_cruise_step(JhenCruise *s,const JhenCruiseInput *i) {
    JhenCruiseOutput out={0};
    if(s->phase==0) {
        s->phase=1;out.play_idle=true;return out;
    }
    if(s->phase==1) {
        if(i->frame_gate) {
            s->lean=0;s->phase=2;s->visual_height=630.f;jhen_cruise_stop(s);
            float x=i->target[0]-s->position[0],z=i->target[2]-s->position[2];
            s->remaining=sqrtf(x*x+z*z);
        }
        return out;
    }
    /* Keep rec2D0 and rec2E0 in units per 30 Hz source tick. GU supplies
     * elapsed units at 60 Hz. At dt=2 this is exactly the JP96 step. */
    const float step=i->dt*0.5f;
    const float speed=i->fast?11.f:10.f;
    if(s->phase==2) {
        uint16_t angle=jhen_cruise_direction(s->position,i->target);
        float rad=((float)angle*6.2831854820251465f)*0.0000152587890625f;
        /* Original rotates UNIT_Z, retaining the 16-bit direction quantization. */
        float direction[3]={sinf(rad),0,cosf(rad)},desired[3];
        for(unsigned axis=0;axis<3;axis++) {
            desired[axis]=direction[axis]*speed;
            s->velocity[axis]=fmaf(desired[axis],0.004999999888241291f*step,s->velocity[axis]);
        }
        float norm=sqrtf(fmaf(s->velocity[2],s->velocity[2],
            fmaf(s->velocity[0],s->velocity[0],s->velocity[1]*s->velocity[1])));
        if(speed<norm) {
            for(unsigned axis=0;axis<3;axis++)s->velocity[axis]=desired[axis];
            norm=speed;
        }
        s->lean=dire_paired_approach(s->lean,-s->velocity[0]/10.f,1.f,i->dt);
        out.pair=true;out.motion=dire_paired_select(15,16,s->lean,i->cursor);
        s->yaw=jhen_cruise_yaw(s->yaw,s->lean,i->dt);
        for(unsigned axis=0;axis<3;axis++)
            s->position[axis]=fmaf(s->velocity[axis],step,s->position[axis]);
        s->remaining-=norm*step;
        if(s->remaining<=0) {
            for(unsigned axis=0;axis<3;axis++)
                s->acceleration[axis]=(-direction[axis]*speed)*0.004999999888241291f;
            s->phase=3;
        }
        return out;
    }
    if(s->phase!=3)return out;
    for(unsigned axis=0;axis<3;axis++) {
        s->position[axis]=fmaf(s->velocity[axis],step,s->position[axis]);
        s->velocity[axis]=fmaf(s->acceleration[axis],step,s->velocity[axis]);
    }
    float dot=fmaf(s->acceleration[2],s->velocity[2],
        fmaf(s->acceleration[0],s->velocity[0],s->acceleration[1]*s->velocity[1]));
    out.done=dot>0;
    if(out.done)jhen_cruise_stop(s);
    s->lean=dire_paired_approach(s->lean,-s->velocity[0]/10.f,1.f,i->dt);
    out.pair=true;out.motion=dire_paired_select(15,16,s->lean,i->cursor);
    s->yaw=jhen_cruise_yaw(s->yaw,s->lean,i->dt);
    return out;
}
