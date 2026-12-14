/* WATER-A024. JP v96 actual swim table102B8290 -> common slot27,
 * 28B9208 variant0:123 from0, with no variant25/26 added speed.
 * Vertical23/24 use28B7C48, then102/117 (28C2900).
 * GU retains its real stamina,
 * invulnerability countdown and hit eligibility. No runtime PPC or frame IO. */
#include "evade_roots.h"

static float evade_at(EvadeRoot root,unsigned axis,float frame) {
    float p=fminf(fmaxf(frame*2,0),root.count-1);
    unsigned i=(unsigned)p;
    return i+1<root.count?root.xyz[i][axis]+(root.xyz[i+1][axis]-root.xyz[i][axis])*(p-i):root.xyz[i][axis];
}
static void water_evade_window_cancel(void) {
    /* Restore only this short evade's unexpired contribution. An increased
     * native timer belongs to a new reaction and must not be erased. The
     * baseline timer ages in native ticks, just like GU 29CF30/53AA84. */
    float current=f32(s.actor+0x2b40);
    if(s.evade_timer_owned && isfinite(current) && current>0 && current<=s.evade_timer_last) {
        float elapsed=fmaxf(s.evade_native_elapsed,s.evade_timer_start-current);
        float baseline=fmaxf(0,s.evade_prior_timer-elapsed);
        if(current>baseline)putf(s.actor+0x2b40,baseline);
    }
    s.evade_timer_owned=false;
}
static void water_evade_window_tick(float tick) {
    s.evade_native_elapsed+=tick;
    float timer=f32(s.actor+0x2b40);
    if(timer>s.evade_timer_last)s.evade_timer_owned=false;
    s.evade_timer_last=timer;
}
/* Both drawn and sheathed water evades use the same native cost/skill/timer
 * bridge. Playback and completion belong to their respective source actions. */
static bool water_evade_window_begin_cost(bool pay) {
    uint32_t a=s.actor,r=0;
    s.evade_prior_timer=f32(a+0x2b40);
    if(!isfinite(s.evade_prior_timer) || !invoke(0x2a69dc,a,0,0,0,&r))return false;
    int level=(int32_t)r;
    float source_time=level>=2?12:level==1?10:level<0?3:6;
    uint32_t args[]={a,0};float cost[]={-150},time[]={source_time*2};
    if((pay && !call(MAIN+0x2a5ebc,args,2,cost,1,&r)) ||
       !call(MAIN+0x2a6760,args,2,time,1,&r))return false;
    s.evade_native_elapsed=0;s.evade_timer_last=f32(a+0x2b40);
    s.evade_timer_start=s.evade_timer_last;
    s.evade_timer_owned=s.evade_prior_timer<=source_time*2;
    return true;
}
static bool water_evade_window_begin(void){return water_evade_window_begin_cost(true);}
static void cancel_water_evade(void) {
    if(!s.evading)return;
    water_evade_window_cancel();
    s.evading=false;s.evade_recovery=false;
    s.evade_interrupts++;
    stop_water_velocity();event("water evade interrupted; native ownership restored");
}
static bool water_evade_tick(float tick) {
    uint32_t a=s.actor,r=0;
    if(!(tick>0) || !isfinite(tick))return true;
    water_turn(0x71c,0x71c,tick);
    water_evade_window_tick(tick);
    bool ended=complete();
    float frame=f32(a+0x500),delta[3]={0,0,0};
    if(!isfinite(frame)){cancel_water_evade();s.fault=true;return true;}
    {
        EvadeRoot curve=evade_root(s.clip);
        if(!curve.count || frame<s.root_frame){cancel_water_evade();s.fault=true;return true;}
        for(unsigned i=0;i<3;i++)delta[i]=evade_at(curve,i,frame)-evade_at(curve,i,s.root_frame);
        /* Actual slot27 has no ordinary extra-speed path. Apply only the
         * converted source root interval, not slot25/26's20/cosine. */
    }
    s.root_frame=frame;
    float yaw=u16(a+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
    float local_y=delta[1]*cosf(pitch)-delta[2]*sinf(pitch);
    float local_z=delta[1]*sinf(pitch)+delta[2]*cosf(pitch);
    stop_water_velocity();
    putf(a+0x1010,(delta[0]*cosf(yaw)+local_z*sinf(yaw))/(tick*.5f));
    putf(a+0x1014,local_y/(tick*.5f));
    putf(a+0x1018,(-delta[0]*sinf(yaw)+local_z*cosf(yaw))/(tick*.5f));
    uint32_t args[]={a};float dt[]={tick*.5f};
    if(!call(MAIN+0x280428,args,1,dt,1,&r)) {cancel_water_evade();s.fault=true;return true;}
    if(f32(a+0x44)>0)putf(a+0x44,0);
    if(ended) {
        stop_water_velocity();
        if(!s.evade_recovery && s.evade_clip!=23) {
            s.evade_recovery=true;s.pitch=0;s.target_pitch=0;put32(a+0xfe8,0);
            if(!play(s.evade_clip==3?2:17,0)) {cancel_water_evade();s.fault=true;}
        } else {
            /* Normal completion happens after the original short i-frame
             * window. Do not recreate or refresh invulnerability on return. */
            s.evading=false;s.evade_recovery=false;s.evade_timer_owned=false;
            s.evade_finishes++;s.stop_delay=0;
            /* Local sheathed completion28B9734..28B97EC chooses group1
             * slots7/8/9. Their handlers start101/blend6,110/blend4,
             * or119/blend4. No new B/target sampling during recovery. */
#ifdef MHGU_GUEST_NRO
            bool moving=s.evade_clip==23 &&
#else
            DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
            bool moving=s.evade_clip==23 && foreground==GetCurrentProcessId() &&
#endif
                invoke(0x27e608,a,0,0,0,&r) && r>=2;
            bool sprint=moving && f32(a+0x13e0)>0 &&
                invoke(0x285e2c,a,0,0,0,&r) && r==1;
            if(!play(s.evade_clip!=23?0:sprint?19:moving?1:10,moving&&!sprint?6:4))s.fault=true;
            if(sprint)s.sprint_hold=40;
            event("water evade complete; swimming ready");
        }
    }
    return true;
}
static bool begin_water_evade_clip(unsigned clip) {
    uint32_t a=s.actor;
    if(!owned(a) || !private_action(a) || s.native_item || s.evading)return false;
    if(!release_running()){s.fault=true;return true;}
    /* 28B9380..28B9390: actual swimming B slot27 starts123 at0. */
    if(!play_at(clip,4,0)){s.fault=true;return true;}
    if(!water_evade_window_begin()) {s.fault=true;return true;}
    s.evading=true;s.evade_recovery=false;s.evade_clip=clip;
    s.evade_starts++;stop_water_velocity();
    if(log_line && event_count++<160)
        log_line("[WaterEvade] begin source=%u frames=%u native-timer=%.1f stamina=%.1f water-only\n",
            100+clip,clip==23?83:53,s.evade_timer_last,f32(a+0x13e0));
    return true;
}
static bool begin_water_evade(bool up,bool down) {
    uint32_t a=s.actor,r=0;
    /* Native 27CD68(raw fresh B bit80) -> 27DB78 -> common token4.
     * GL selects its source rows before reaching this legacy shared entry. */
    if(!invoke(0x285e2c,a,4,0,0,&r) || r!=1 || f32(a+0x13e0)<=0)return false;
    return begin_water_evade_clip(up!=down?(up?3:4):23);
}
