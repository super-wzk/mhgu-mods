/* JP96 28B343C/28B39F0 specialized to underwater mode3 and actual LBG
 * equipment13. 1051/1052 are not missing-resource fallbacks for this actor.
 * No GU draw/sheathe owner, camera owner or animation is requested here. */
#ifndef WATER_LBG_PUBLIC_PHASE_H
#define WATER_LBG_PUBLIC_PHASE_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    bool active,draw;
    uint32_t flags;
    float timer,previous;
} WaterLbgPublicPhase;
typedef struct {
    bool play,drawn,clear_aim_aux,clear_draw_byte,reset_pending;
    bool camera_reset,handoff;
    unsigned logical,blend,start,mode,next_blend;
    float rate,camera_first,camera_second;
} WaterLbgPublicStep;
static inline WaterLbgPublicStep water_lbg_public_begin(WaterLbgPublicPhase *a,
    bool draw,bool local,bool quick_sheathe,uint32_t flags) {
    *a=(WaterLbgPublicPhase){.active=true,.draw=draw,.flags=flags};
    return (WaterLbgPublicStep){.play=true,.drawn=draw,.mode=3,
        .logical=draw?1085:1084,.blend=4,.rate=!draw && quick_sheathe?1.4f:1.f,
        .clear_aim_aux=draw,.clear_draw_byte=draw,.reset_pending=draw,
        .camera_reset=!draw && local,.camera_first=1,.camera_second=0};
}
static inline WaterLbgPublicStep water_lbg_public_step(WaterLbgPublicPhase *a,
    bool complete,float source_tick) {
    WaterLbgPublicStep e={0};
    if(!a->active)return e;
    if(complete) {
        /* r4 to28B3418 is movement mode, r5 is blend, not group/request.
         * Source sheathe table102B62FC[(type*2+1)*2] is signed16 blend4. */
        e.handoff=true;e.mode=3;e.next_blend=4;a->active=false;return e;
    }
    if(a->draw && (a->flags&0x200000)) {
        a->previous=a->timer;a->timer+=source_tick;
        if(a->timer>=3.f)a->flags&=~0x200000u;
    }
    return e;
}
static inline void water_lbg_public_cancel(WaterLbgPublicPhase *a) {
    a->active=false;
}
#endif
