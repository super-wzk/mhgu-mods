/* Source25AD2D4: timed physical movement, before25A5F90/model sampling.
 * D8 is NOT a resource default:25B35F4 binds it to owner+1BEC, which
 *25AF544..554 writes with this frame's dt*.5. Do not use animation rate. */
#ifndef DIRE_ENGINE_EXTRA_MOTION_H
#define DIRE_ENGINE_EXTRA_MOTION_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
typedef struct {
    float velocity[3]; /* sourceC0/C4/C8 */
    float remaining,previous; /* sourceD0/D4 */
    uint8_t blocked; /* source8AD bits0/1/2, reset before actions */
    bool ready;
} DireExtraMotion;
static inline bool dire_engine_extra_motion_step(DireExtraMotion *s,float dt,float position[3]) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    float before=s->remaining;
    /* Original ble is !GT, so unordered skips all writes too. */
    if(!(before>0.f))return true;
    s->previous=before;s->remaining=before-dt*0.5f;
    if(!(before>=0.f && before<2147483648.f))return true;
    for(unsigned i=0;i<3;i++)if(!(s->blocked&(1u<<i)))
        position[i]=fmaf(s->velocity[i],dt*0.5f,position[i]);
    return true;
}
#endif
