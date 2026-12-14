/* em075 breath shells:27CEE30 /27BFD18 /27C30B8. Native storage and
 * collision are adapters; never run the class231 donor motion controller. */
#ifndef DIRE_SHELL005_H
#define DIRE_SHELL005_H
#include "dire_shell054.h"

typedef struct {
    DireShell054Flight flight;
    unsigned effect,owner,area,serial;
    float elapsed,previous_elapsed;
    uint8_t phase,wet,finish_started;
} DireShell005;

static inline unsigned dire_shell005_row(unsigned kind) {
    return kind==67?9:kind==69?10:kind==76?11:UINT32_MAX;
}
static inline uint16_t dire_shell005_pitch(const float *a,const float *b) {
    float x=b[0]-a[0],y=b[1]-a[1],z=b[2]-a[2];
    float angle=atan2f(-y,sqrtf(fmaf(x,x,z*z)));
    float units=(angle*65536.f)/6.2831854820251465f;
    return (uint16_t)(int32_t)(units+0.5f);
}
static inline uint16_t dire_shell005_yaw(const float *a,const float *b) {
    float angle=atan2f(b[0]-a[0],b[2]-a[2]);
    float units=(angle*65536.f)/6.2831854820251465f;
    return (uint16_t)(int32_t)(units+0.5f);
}
static inline unsigned dire_shell005_approach(unsigned current,unsigned target,int step) {
    int delta=(int16_t)(uint16_t)(target-current);
    if(delta>step)delta=step;else if(delta < -step)delta=-step;
    return current+(unsigned)delta;
}
/* Bone matrix is sampled at emission, target is the current action target.
 * The local vector is rotated before translation; scale lives in the matrix.
 *69 retains world gravity while rotating its horizontal acceleration. */
static inline bool dire_shell005_begin(DireShell005 *s,unsigned kind,unsigned owner,
        unsigned area,unsigned serial,const float matrix[16],const unsigned angles[3],
        const float local[3],unsigned pitch,unsigned yaw,const float target[3]) {
    if(dire_shell005_row(kind)==UINT32_MAX)return dmcap_false(__FILE__,__func__,__LINE__);
    *s=(DireShell005){.effect=UINT32_MAX,.owner=owner,.area=area,
        .serial=serial&65535,.phase=1};
    DireShell054Flight *f=&s->flight;f->kind=kind;
    f->hit_row=kind==69?67:65;f->remaining=f->previous_remaining=200;
    f->angle[0]=angles[0]+(uint16_t)pitch;
    f->angle[1]=angles[1]+(uint16_t)yaw;f->angle[2]=0;
    for(unsigned i=0;i<3;i++) {
        f->position[i]=fmaf(matrix[8+i],local[2],
            fmaf(matrix[i],local[0],matrix[4+i]*local[1]))+matrix[12+i];
        f->previous[i]=f->position[i];
    }
    if(kind==67) {
        unsigned angle=dire_shell005_pitch(f->position,target);
        f->angle[0]=angle<0x8000?(angle>0x2aab?0x2aab:angle):angle>0xd555?0:angle;
        f->angle[1]=dire_shell005_approach(f->angle[1],
            dire_shell005_yaw(f->position,target),0xb6);
    } else if(kind==76) {
        f->angle[0]=dire_shell005_approach(f->angle[0],
            dire_shell005_pitch(f->position,target),0x38e);
        f->angle[1]=dire_shell005_approach(f->angle[1],
            dire_shell005_yaw(f->position,target),0x148);
    }
    f->velocity[1]=kind==69?-5:0;f->velocity[2]=kind==69?150:160;
    f->acceleration[2]=kind==69?8:-0.4f;
    if(!dire_shell054_rotate(NULL,f->acceleration,f->angle) ||
       !dire_shell054_rotate(NULL,f->velocity,f->angle))return dmcap_false(__FILE__,__func__,__LINE__);
    if(kind==69)f->acceleration[1]=-4;
    return true;
}
#endif
