#ifndef DAHREN_PRESENTATION_REFERENCE_H
#define DAHREN_PRESENTATION_REFERENCE_H
/* MH4U v1.1 em046, ordinary 4U battle tracks and the two shake producers
 * in table 82. No GU hook, pointer or reserved resource ID. */
#include <stdbool.h>
#include <stdint.h>
static inline unsigned dahren_4u_combat_seq(unsigned area,bool hero1779) {
    return area==2 ? (hero1779 ? 13u : 12u) : 11u;
}
/* Use only after accepting the new action. Slot zero means no request.
 * Covers type 7 only. Do not set camera ownership before native acceptance. */
static inline unsigned dahren_4u_camera7(unsigned cat,unsigned id,bool same_area,
        unsigned step,bool crossed570,float x) {
    if (!same_area) return 0;
    if (cat==10 && id==141) return x>0.f ? 11u : 9u;
    if (cat!=3) return 0;
    if (step==0 && (id==2 || id==4)) return id==2 ? 8u : 10u;
    if (step==2 && crossed570 && id<=1) return id==0 ? 8u : 10u;
    return 0;
}
typedef struct {
    float left,total,phase2,phase4;
    uint8_t flags,amplitude;
    bool flip2,flip4;
} Dahren4uShake;
/* Caller supplies a zeroed private state at mission start. Both em046
 * producers submit priority 0. Only call after native arbitration and
 * same-area checks. Keep source position together with the winning request.
 * 0xBFEA60 resets phase counts; the two sign latches are not written there. */
static inline bool dahren_4u_shake_start(Dahren4uShake *q,uint8_t code) {
    static const uint8_t length[10]={0,40,60,0,100,60,100,20,0,60};
    static const uint8_t amp[10]={0,15,13,0,13,38,31,13,0,27};
    unsigned i=code&31u;
    if (i>=10 || !length[i]) return false;
    q->left=q->total=(float)length[i]; q->phase2=q->phase4=0.f;
    q->flags=code&0xe0u; q->amplitude=amp[i];
    return true;
}
typedef struct {float first,second;} Dahren4uOffset;
/* The first flip is tested at 2 then reset at 4. Second at 4 and 8.
 * Test the reset condition before updating the sign, also on a long step. */
static inline bool dahren_4u_negative(float *phase,bool *latch,float tick,float half) {
    *phase+=tick;
    if (*phase>=2.f*half && *latch) {
        *phase=0.f; *latch=false; return false;
    }
    if (*phase<half) return false;
    *latch=true; return true;
}
/* Supply sin(pi/2 + pi * remaining_after_step / total) from the caller's
 * already-verified math ABI. Caller computes the source-space 3D distance.
 * Never advance from drawing or apply again on a second camera pass. */
static inline Dahren4uOffset dahren_4u_shake_step(Dahren4uShake *q,float tick,
        float distance,float sine_after_step) {
    Dahren4uOffset out={0.f,0.f};
    if (!(q->left>0.f)) return out;
    q->left-=tick;
    if (!(q->left>0.f)) return out;
    float scale=1.f;
    if (!(q->flags&0x80u))
        scale=distance>2600.f ? 0.f : 1.f-distance*(1.f/2600.f);
    float y=(1.f-.5f*(1.f+sine_after_step))*.5f*(float)q->amplitude*scale;
    if (dahren_4u_negative(&q->phase2,&q->flip2,tick,2.f)) y=-y;
    out.second=y;
    if ((q->flags&0x40u) && q->left>q->total*.5f) {
        out.first=.5f*y;
        if (dahren_4u_negative(&q->phase4,&q->flip4,tick,4.f)) out.first=-out.first;
    }
    return out;
}
#endif
