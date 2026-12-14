/* Shot-stage adapter only. Input, camera, turning and cancellation windows
 * remain with the 3U controller; none is delegated to a GU action owner. */
#ifndef WATER_LBG_NATIVE_ROUND_H
#define WATER_LBG_NATIVE_ROUND_H
#include "water_lbg_phase.h"
#include "water_lbg_native_combat.h"
#include "water_lbg_round_state.h"

static inline bool water_lbg_native_round_begin(WaterLbgNativeRound *round,
    uint32_t actor,unsigned request,const WaterLbgMotionParameters *motion,
    WaterLbgStep *event) {
    WaterLbgNativeCombat ammo;
    bool prefire=request==75 || request==77 || request==79;
    if((!water_lbg_is_shot(request) && !prefire) || !water_lbg_native_read(actor,&ammo))return false;
    if(ammo.config==74 || !ammo.loaded)return false;
    /* Source chooser must choose a source rapid/normal recipe. GU's native
     * selected equipment supplies ammunition facts, never the action owner. */
    if((!prefire && (water_lbg_shot_recipes[request].rapid!=0)!=ammo.rapid) ||
       (prefire && ammo.rapid))return false;
    WaterLbgMotionParameters p=*motion;
    p.shots=ammo.rapid?ammo.shots:1;
    p.scale=ammo.rapid?(float)ammo.multiplier*.01f:1.f;
    /* JP2857A08..AF8 rereads the equipped rapid descriptor for the next
     * shot's timing/recovery. The request wrapper's r7 is not a substitute
     * for that equipped value. Caller obtains it from native_performance. */
    if(!water_lbg_phase_begin(&round->motion,request,&p,event))return false;
    round->actor=actor;round->config=ammo.config;
    return true;
}

static inline WaterLbgStep water_lbg_native_round_step(WaterLbgNativeRound *round,
    float previous,float frame,bool complete,float source_tick) {
    return water_lbg_phase_step(&round->motion,previous,frame,complete,source_tick);
}

static inline bool water_lbg_native_round_emit(WaterLbgNativeRound *round,
    const WaterLbgStep *event) {
    /* JP28575F8..285766C applies its local camera request and orientation
     * snapshot before submitting the projectile. The 3U controller consumes
     * camera_shot before calling this function; GU does not own that stage. */
    /* Freeze the selected ammo for a round. Source action/input locking owns
     * when selection may change; GU does not select another action here. */
    return !event->emit || water_lbg_native_fire(round->actor,round->config,
        event->scale,event->first_in_round);
}

static inline void water_lbg_native_round_cancel(WaterLbgNativeRound *round) {
    water_lbg_phase_cancel(&round->motion);
    /* Native projectiles already submitted retain their native ownership. */
}
#endif
