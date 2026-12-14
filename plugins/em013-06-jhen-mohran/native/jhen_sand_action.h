/* MH3U 024A90B0 (6/2,6/3), 024AA860 (6/23).
 * This owns the action motor only. Request selection and destinations are
 * supplied by the caller; the legacy scheduler is not an EMC replacement.
 */
#pragma once
#include "jhen_cruise.h"

typedef struct {
    float position[3], velocity[3], acceleration[3];
    float remaining, visual_height, timer, previous_timer;
    uint8_t phase;
} JhenSandAction;
typedef struct {
    float target[3], dt;
    unsigned action;
    bool blending;
} JhenSandInput;
typedef struct { bool play_idle, done; } JhenSandOutput;

static inline JhenSandOutput jhen_sand_action_step(JhenSandAction *s,
                                                  const JhenSandInput *i) {
    JhenSandOutput out={0};
    if (!s->phase) {
        s->phase=1; s->visual_height=630.f; out.play_idle=true;
        if (i->action==23u || i->action==15u) s->timer=s->previous_timer=(i->action==15u ? 240.f : 150.f);
        else {
            for (unsigned a=0;a<3;a++) s->velocity[a]=s->acceleration[a]=0.f;
            float x=i->target[0]-s->position[0], z=i->target[2]-s->position[2];
            s->remaining=sqrtf(x*x+z*z);
        }
        return out;
    }
    if (i->action==23u || i->action==15u) {
        if (s->phase==1u) {
            s->previous_timer=s->timer;
            s->timer-=i->dt*0.5f;
            out.done=s->timer<=0.f;
        }
        return out;
    }
    if (s->phase==2u) {out.done=!i->blending;return out;}
    if (s->phase!=1u) return out;
    /* 205D138 is target -> current. The source then rotates NEGATIVE Z;
     * reversing the endpoints changes the source's 16-bit rounding. */
    uint16_t angle=jhen_cruise_direction(i->target,s->position);
    float rad=((float)angle*6.2831854820251465f)*0.0000152587890625f;
    float speed=(i->action==2u) ? 1.f : ((i->action==1u || i->action==4u || i->action==5u) ? 2.f : 4.f);
    float half=i->dt*0.5f;
    s->velocity[0]=(-speed*sinf(rad))*half;
    s->velocity[1]=0.f;
    s->velocity[2]=(-speed*cosf(rad))*half;
    for (unsigned a=0;a<3;a++) s->position[a]+=s->velocity[a];
    float length=sqrtf(s->velocity[2]*s->velocity[2]+
                      s->velocity[0]*s->velocity[0]+
                      s->velocity[1]*s->velocity[1]);
    s->remaining-=length;
    if (s->remaining<=0.f) s->phase=2;
    return out;
}
