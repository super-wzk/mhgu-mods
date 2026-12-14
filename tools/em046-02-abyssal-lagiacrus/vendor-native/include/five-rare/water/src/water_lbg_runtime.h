/* m14 class4 source polygons; do not query the m07 source map here. */
static bool five_bowgun_surface_height(float *height) {
    if(u8(s.actor+0x1054)!=1)return false;
    TaintedGround q=tainted_ground(f32(s.actor+0x40),f32(s.actor+0x44),f32(s.actor+0x48));
    if(!isfinite(q.water))return false;
    *height=q.water;return true;
}
/* JP96 public owners and type6 drawn locomotion. Shared source movement,
 * direction and turning functions reuse the checked water implementation.
 * Shot/aim/evade owners are not inferred from GU land handlers. */
#define water_lbg_clip water_lbg_light_clip
#include "../build/weapon-lightbowgun/motion-development/water_lbg_runtime_data.h"
#undef water_lbg_clip
#include "../build/weapon-lightbowgun/motion-development/water_lbg_roots.h"
#include "../build/weapon-heavybowgun/motion-development/water_hbg_runtime_data.h"
#include "../build/weapon-heavybowgun/motion-development/water_hbg_roots.h"
static bool water_hbg_type(uint32_t actor) {
    uint32_t equipment=read32(actor+0x13c4);
    return equipment && (read32(equipment+0x4d4)&255)==4;
}
static bool water_lbg_type(uint32_t actor) {
    uint32_t equipment=read32(actor+0x13c4);
    return equipment && ((read32(equipment+0x4d4)&255)==6 || (read32(equipment+0x4d4)&255)==4);
}
static void water_lbg_zoom_sync(void) {
    WaterLbgZoom *z=&lbg.precision.zoom;
    if(!lbg.precision.active){*z=(WaterLbgZoom){0};return;}
    uint32_t equipment=read32(s.actor+0x13c4),value=0;
    /* Both actual GU bowgun vtables +2D8 resolve to2864F0. Its DF814
     * resolver reads the equipped record's variable-scope capability.
     * An unavailable bridge leaves the existing fixed scope usable. */
    bool capable=invoke(0x2864f0,s.actor,0,0,0,&value) && value==1;
    if(!z->ready || z->actor!=s.actor || z->equipment!=equipment || z->capable!=capable) {
        *z=(WaterLbgZoom){.ready=true,.capable=capable,.actor=s.actor,.equipment=equipment};
        water_lbg_zoom_restart(z);
    }
}
static unsigned water_bowgun_clip(uint32_t actor,unsigned logical) {
    return water_hbg_type(actor)?water_hbg_clip(logical):water_lbg_light_clip(logical);
}
static unsigned water_lbg_clip(unsigned logical) {
    return water_bowgun_clip(s.actor,logical);
}
static bool water_lbg_bind(void) {
    uint32_t a=s.actor,r=0;
    bool heavy=water_hbg_type(a);
    uint32_t *resource=heavy?&hbg_resource:&lbg_resource;
    uint32_t *validated=heavy?&hbg_validated_resource:&lbg_validated_resource;
    uint32_t path=heavy?hbg_path:lbg_path;
    if(*resource && *resource==*validated && lbg.bank>=8 && lbg.bank<16 &&
       u32(a+0xf04+4*lbg.bank)==*resource)return true;
    if(!*resource) {
        uint32_t manager=read32(MAIN+0x2126a64),fn=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,path,1};
        if(!fn || !call(fn,args,4,NULL,0,resource) || !*resource)return false;
        if(!(read32(*resource+0x50)&1)) {
            invoke(0x887660,*resource,0,0,0,&r);*resource=0;return false;
        }
    }
    if(*resource!=*validated) {
        for(unsigned clip=0;clip<(heavy?116u:72u);clip++)
            if(!invoke(0xb49e54,*resource,clip,0,0,&r) || !r)return false;
        *validated=*resource;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+4*bank);
        if(value==*resource){lbg.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,*resource,available,0,&r) ||
       u32(a+0xf04+4*available)!=*resource)return false;
    lbg.bank=available;return true;
}
static void water_lbg_prewarm(void) {
    if(s.actor_valid && lbg_path && water_lbg_type(s.actor)) {
        (void)water_lbg_bind();
        if(water_hbg_type(s.actor))water_hbg_audio_prewarm(s.actor);else water_lbg_audio_prewarm(s.actor);
    }
}
static bool water_lbg_overlay_weights(float primary,float secondary) {
    /* Existing GU channel carrier, checked by the GL port: channel0 is
     * 4F8, channel1 is638. Never borrow GL's aim state or resource bank. */
    uint32_t r=0,args[]={s.actor};float fp[]={secondary};
    putf(s.actor+0x4f8,primary);
    return call(MAIN+0x53a454,args,1,fp,1,&r);
}
static bool water_lbg_overlay(unsigned first,unsigned second) {
    WaterLbgOverlay pose=water_lbg_overlay_pose(lbg.aim_tilt,first,second,
        f32(s.actor+0x500));
    if(pose.logical) {
        unsigned clip=water_lbg_clip(pose.logical);uint32_t r=0;
        if(clip==~0u)return false;
        uint32_t args[]={s.actor,1,lbg.bank*1000+clip,0};
        float fp[]={0,(float)pose.start,1};
        lbg.overlay_call=true;lbg.overlay_clip=clip;
        bool ok=call(MAIN+0x53a06c,args,4,fp,3,&r) && r &&
           u16(s.actor+0x5f4)==lbg.bank*256+clip;
        lbg.overlay_call=false;
        if(!ok)return false;
    }
    lbg.overlay_owned=true;
    return water_lbg_overlay_weights(pose.primary,pose.secondary);
}
static bool water_lbg_play(unsigned logical,float blend,float start,float rate) {
    unsigned clip=water_lbg_clip(logical);uint32_t r=0;
    if(clip==~0u || !water_lbg_overlay_weights(1,0))return false;
    /* Source primary installation resets both channels. Otherwise GU's
     * preceding land aim can remain blended into source swim/draw poses. */
    lbg.overlay_owned=false;
    if(!lbg.rate_owned){lbg.rate_before=f32(s.actor+0x50c);lbg.rate_owned=true;}
    uint32_t args[]={s.actor,0,lbg.bank*1000+clip,2};float fp[]={blend,start,1};
    if(!call(MAIN+0x53a1dc,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=lbg.bank*256+clip)return false;
    uint32_t actor[]={s.actor};float speed[]={rate};
    if(!call(MAIN+0x53a0f8,actor,1,speed,1,&r))return false;
    lbg.logical=logical;lbg.clip=clip;lbg.previous=lbg.part_previous=start;s.plays++;return true;
}
#include "water_lbg_melee.h"
static void water_lbg_cancel(void) {
    water_lbg_melee_clear();
    if(lbg.mode==LBG_EVADE || lbg.mode==LBG_EVADE_RECOVERY)water_evade_window_cancel();
    water_lbg_public_cancel(&lbg.public_phase);
    water_lbg_phase_cancel(&lbg.action);
    lbg.shot_owned=false;
    lbg.siege=(WaterHbgSiege){0};
    lbg.hbg_ammo_menu=false;
    lbg.native_guard_reaction=false;lbg.guard_replayed=false;
    /* The already emitted source camera slot has its own20-tick lifetime.
     * Reaction cancellation only stops the actor's unsubmitted shot queue. */
    if(lbg.overlay_owned && !water_lbg_overlay_weights(1,0))s.fault=true;
    lbg.overlay_owned=false;lbg.aim_tilt=0;
    lbg.precision=(WaterLbgPrecision){0};
    lbg.aim_clock=0;lbg.aim_dpad=0;lbg.aim_dpad_actor=0;
    if(lbg.rate_owned) {
        uint32_t r=0,args[]={s.actor};float speed[]={lbg.rate_before};
        if(!call(MAIN+0x53a0f8,args,1,speed,1,&r))s.fault=true;
    }
    lbg.mode=LBG_OFF;lbg.logical=0;lbg.rate_owned=false;
    lbg.swim_remaining=0;lbg.turn_lean=0;
    lbg.chord=(WaterAttackChord){0};
    lbg.previous_tokens=0;
    lbg.b_input=(WaterGlBInput){0};lbg.evade_table=0;
    memset(lbg.evade_common,0,sizeof lbg.evade_common);
    memset(lbg.evade_previous_common,0,sizeof lbg.evade_previous_common);
}
static bool water_lbg_public_request(bool draw) {
    uint32_t a=s.actor,r=0,fn=read32(read32(a)+0x46c),args[]={a,draw};
    bool quick=!draw && invoke(0x2864c4,a,242,0,0,&r) && r;
    WaterLbgPublicStep e=water_lbg_public_begin(&lbg.public_phase,draw,
        (u32(a+0x13cc)&1)!=0,quick,0);
    /* JP common request2 ->28C5BFC ->28B343C(actor,1). For type4,
     * equipment kind11, this selects1051.1085 belongs to request122's
     * argument3 branch and is absent from the HBG water resource. */
    if(water_hbg_type(a)) {
        /* Plain source Y -> main-table request46 ->28C5D40 ->
         *28B39F0(actor,2), type4/kind11 selects1052. Its attachment
         * changes at111, rather than the LBG1084 frame3. */
        /* Actual102A801C chooser: common14/condition23 wins at stick
         * magnitude12000, before common13's stationary request46.
         * Request83 selects1057, including its original root curve. */
        e.logical=draw?1051:(!lbg.precision.active && lbg.stick.magnitude>=12000?1057:1052);
        s.target_pitch=0;lbg.aim_tilt=0;lbg.aim_clock=0;
        lbg.precision=(WaterLbgPrecision){0};
    }
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    if(e.clear_aim_aux)lbg.camera=(WaterLbgCamera){.mode=-1,.delay=3};
    if(e.camera_reset) {
        lbg.camera.mode=-1;lbg.camera.delay=3;
        lbg.camera_shot.active=false;
    }
    lbg.mode=LBG_PUBLIC;
    return water_lbg_play(e.logical,(float)e.blend,(float)e.start,e.rate);
}
static bool water_lbg_idle(float blend) {
    water_lbg_melee_clear();
    lbg.mode=LBG_IDLE;lbg.idle_pitch_delay=30;
    return water_lbg_play(1050,blend,0,1);
}
static bool water_lbg_resume_drawn(void) {
    return water_lbg_bind() && water_lbg_idle(4);
}
static bool water_lbg_swim(void) {
    /* JP28CA260 ->28C7244: drawn type6 uses1053, rate1.25,
     * REC44C/450=20, independently of animation looping and held input. */
    lbg.mode=LBG_SWIM;lbg.swim_remaining=20;
    return water_lbg_play(1053,4,0,water_hbg_type(s.actor)?1.f:1.25f);
}
#include "water_lbg_evade.h"
static bool water_lbg_reload_admitted(const WaterLbgNativeCombat *ammo) {
    /* JP289978C, extra16 in102A7DBC row8. An existing partial magazine
     * must be below BOTH capacity and carry; an empty magazine only needs
     * positive carry. This is not GL's loaded<capacity predicate. */
    return ammo->config!=74 && ammo->carry>0 && (!ammo->loaded ||
        (ammo->loaded<ammo->capacity && (int)ammo->loaded<ammo->carry));
}
static bool water_lbg_reload_begin(const WaterLbgNativeCombat *ammo,unsigned request) {
    WaterLbgNativePerformance performance;WaterLbgStep event;
    if(!water_lbg_native_performance(s.actor,ammo,&performance) ||
       !water_lbg_phase_begin(&lbg.action,request,&performance.motion,&event))return false;
    /* JP1007D628/630 type4 entries are BOTH1180. Type6's1181/1182
     * are a different equipment branch;1182 is absent from w04. */
    if(water_hbg_type(s.actor) && (request==42 || request==43))
        lbg.action.logical=event.logical=1180;
    /* Source row condition8019 does not contain4000: no chooser-facing
     * update. Its request flags85 preserve the existing water pitch. */
    lbg.mode=LBG_ACTION;lbg.shot_owned=false;
    if(request==42 || request==43) {
        uint32_t a=s.actor,r=0,fn=read32(read32(a)+0x46c),args[]={a,1};
        if(!fn || !call(fn,args,2,NULL,0,&r))return false;
        /* Same source draw flag/timer as2859D78..DA4. The special entry
         * installs1181/1182 directly, without an ordinary1085 in between. */
        lbg.public_phase=(WaterLbgPublicPhase){.active=true,.draw=true,.flags=0x200000};
    }
    /* JP2859BD0..C28: body, aim pair, then loaded count, then rate.
     * The source reload event happens on entry, not an invented frame. */
    if(!water_lbg_play(event.logical,event.blend,event.start,1) ||
       (event.paired_first && !water_lbg_overlay(event.paired_first,event.paired_second)) ||
       !water_lbg_native_reload(s.actor))return false;
    uint32_t r=0,args[]={s.actor};float fp[]={event.rate};
    return call(MAIN+0x53a0f8,args,1,fp,1,&r);
}
static bool water_lbg_reload_request(const WaterLbgNativeCombat *ammo) {
    return water_lbg_reload_begin(ammo,41);
}
static bool water_lbg_empty_request(void) {
    /* JP285A038, request44: no equipment/performance query, camera cue,
     * projectile or ammunition write. The entry keeps the source tilt. */
    WaterLbgMotionParameters unused={0};WaterLbgStep event;
    if(!water_lbg_phase_begin(&lbg.action,44,&unused,&event))return false;
    lbg.mode=LBG_ACTION;lbg.shot_owned=false;
    return water_lbg_play(event.logical,0,event.start,event.rate) &&
        water_lbg_overlay(event.paired_first,event.paired_second);
}
static bool water_lbg_melee_request(void) {
    /* JP2859A40 entry ->28A2080, before installing1162/contact. */
    lbg.precision=(WaterLbgPrecision){0};
    WaterLbgMotionParameters unused={0};WaterLbgStep event;
    if(!water_lbg_phase_begin(&lbg.action,40,&unused,&event))return false;
    lbg.mode=LBG_ACTION;lbg.shot_owned=false;
    return water_lbg_play(event.logical,event.blend,event.start,event.rate) &&
        water_lbg_melee_submit();
}
static bool water_lbg_action_play(const WaterLbgStep *event) {
    return !event->play || (water_lbg_play(event->logical,event->blend,event->start,event->rate) &&
        (!event->paired_first || water_lbg_overlay(event->paired_first,event->paired_second)));
}
static bool water_lbg_shot_request(const WaterLbgNativeCombat *ammo) {
    WaterLbgNativePerformance performance;WaterLbgStep event;
    if(!water_lbg_native_performance(s.actor,ammo,&performance))return false;
    /* Source main-table dynamic FB resolution, executed independently in
     * shot-input-source.json. These are source requests, not shell IDs. */
    static const unsigned requests[]={45,46,47,75,51,52,53,54,77,79};
    unsigned cls=performance.source_recoil_class;
    if(cls>=sizeof requests/sizeof *requests ||
       !water_lbg_native_round_begin(&lbg.round,s.actor,requests[cls],&performance.motion,&event))return false;
    lbg.mode=LBG_ACTION;lbg.shot_owned=true;
    return water_lbg_action_play(&event);
}
/* JP2895004 permits ordinary45..50 selection only AFTER phase2. Rapid
 *51..58 and charge75..80 keep it locked through the complete source owner.
 * The GU selector still owns cursor/ring, inventory, capacity and HUD. */
static bool water_lbg_selection_locked(void) {
    /* JP2895174..51E8 clears the selection buffer and returns for60..69.
     *59 additionally requires REC70:100000. A qualified initial
     * choice clears that flag; ordinary L-selection must not reopen it. */
    if(lbg.mode==LBG_HBG_SIEGE) {
        unsigned r=lbg.siege.request;
        return (r>=60 && r<=69) || (r==59 && !lbg.siege.selecting);
    }
    if(lbg.mode!=LBG_ACTION)return false;
    unsigned request=lbg.action.request;
    return (request>=45 && request<=50 && lbg.action.phase<=2) ||
        (request>=51 && request<=58) || (request>=75 && request<=80);
}
static void water_lbg_selection_gate_hook(Cpu *c) {
    /* Type6 vtable5D0 (174CC64), reached at2FE354 before the first
     *329A/2B78/2B80 writes. Other predicates/callers stay native. */
    if(c->r[14]==MAIN+0x2fe358 && c->r[1]==0 && owned(c->r[0]) &&
       private_action(c->r[0]) && water_lbg_type(c->r[0]) && water_lbg_active()) {
        c->r[0]=water_lbg_selection_locked();return;
    }
    original(c,MAIN+(water_hbg_type(c->r[0])?0x1189ee4:0x1196cd8));
}
static bool water_lbg_shot_event(const WaterLbgStep *event) {
    if(!event->emit)return true;
    /* JP28575F8..766C: source cue, current-body-yaw snapshot, then GU
     * producer. Its native children/contacts/serials keep their lifetimes. */
    if(event->camera_shot) {
        uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
        float position[3];
        for(unsigned k=0;k<3;k++)position[k]=f32(s.actor+0x40+4*k);
        water_lbg_camera_shot_begin(&lbg.camera_shot,position,true,camera!=0,
            camera && read32(camera+0x85c)==s.actor);
        if(lbg.camera_shot.active) {
            lbg.camera_shot_actor=s.actor;lbg.camera_shot_area=s.area;
        }
    }
    s.target_yaw=u16(s.actor+0xfec);
    bool ok=water_lbg_native_round_emit(&lbg.round,event);
    if(ok)water_lbg_net_fire_event(lbg.round.config,event->scale,event->first_in_round);
    return ok;
}
#include "water_hbg_native_siege.h"
static bool water_hbg_siege_request_flags(unsigned request,unsigned flags) {
    /* Original2894A48 is part of every request, before its handler.
     * Bit80 preserves target body pitch; bit1 preserves signed gun tilt.
     * Preparation/exit rows use0, not the preceding idle aim's state. */
    if(!(flags&0x80))s.target_pitch=0;
    if(!(flags&1))lbg.aim_tilt=0;
    lbg.aim_clock=0;
    WaterLbgNativeCombat ammo;bool qualified=false;unsigned count=0,candidate=255;
    WaterLbgStep event;
    if(!water_lbg_native_read(s.actor,&ammo) ||
       !water_hbg_siege_ammo(s.actor,&ammo,&qualified,&count))return false;
    bool initial_qualified=qualified;
    if(request==59 || request>=70) {
        if(!water_hbg_siege_candidate(s.actor,&candidate))return false;
        if(!qualified && candidate!=255) {
            if(!water_hbg_siege_select(s.actor,candidate) || !water_lbg_native_read(s.actor,&ammo) ||
               !water_hbg_siege_ammo(s.actor,&ammo,&qualified,&count))return false;
        }
    }
    if(!water_hbg_siege_begin(&lbg.siege,request,
       (request==59 || request>=70)?initial_qualified:qualified,count,ammo.config,&event))return false;
    water_lbg_melee_clear();water_lbg_phase_cancel(&lbg.action);lbg.shot_owned=false;
    lbg.mode=LBG_HBG_SIEGE;
    /* Original28A2080 is called at preparation, exit and selection entry. */
    if(request==59 || request==60 || request>=67)lbg.precision=(WaterLbgPrecision){0};
    if(request==61 && !water_hbg_siege_load(s.actor,lbg.siege.remaining))return false;
    /* Source66 uses play-if-different; do not restart an existing1188. */
    if((request==61 || request==66) && lbg.logical==1188)event.play=false;
    return water_lbg_action_play(&event);
}
static bool water_hbg_siege_request(unsigned request) {
    unsigned flags=request==61 || request==65 || request==68?0x80:
        request==66?0x85:(request==62 || request==63)?0x47:request==64?0x48:0;
    return water_hbg_siege_request_flags(request,flags);
}
static void water_lbg_surface_camera_update(uint32_t camera) {
    if(lbg.camera_actor!=camera) {
        lbg.camera_actor=camera;lbg.manual_pitch_delay=0;
    }
    /* Native255CC's r8=0 branch259B4..25A54 consumes controls1/2
     * for9E8 (pitch). Controls3/4 feed9EC (yaw), not this hold timer. */
    bool manual=(u32(s.actor+0x1434)&0x6)!=0;
    float tick=f32(camera+0x1c)*.5f;
    if(manual)lbg.manual_pitch_delay=30;
    else if(lbg.manual_pitch_delay>0)lbg.manual_pitch_delay-=tick;
    float height;
    bool surface=five_bowgun_surface_height(&height) && f32(s.actor+0x44)>height-50;
    int16_t pitch=(int16_t)u16(camera+0x9e8);
    /* Shared JP2289C88..D38, with a separate type6 clock/state. */
    lbg.surface_state=water_gl_surface_camera_step(surface,manual,
        lbg.manual_pitch_delay,tick,&pitch);
    if(lbg.surface_state)put32(camera+0x9e8,(uint16_t)pitch);
}
static void water_lbg_swim_target(void) {
    WaterGlRequestAngles camera=water_weapon_camera_angles();
    WaterGlRequestAngles target=water_gl_camera_target(camera.yaw,camera.pitch,
        lbg.stick.angle,lbg.surface_state!=0,s.target_pitch);
    s.target_yaw=target.yaw;
    /* JPHD's common43/44 have no physical input producer; use its neutral
     *28C7110 branch, not PC vertical test keys or GU's ground clamp. */
    s.target_pitch=water_gl_pitch_adjust(target.pitch,false,false,false);
}
static bool water_lbg_move(float tick,float current) {
    WaterLbgRoot root;
    if(water_hbg_type(s.actor)) {
        WaterHbgRoot h=water_hbg_root(lbg.clip);
        root=(WaterLbgRoot){.xyz=h.xyz,.count=h.count};
    } else root=water_lbg_root(lbg.clip);
    if(!root.count)return false;
    float position[2][3],frames[]={lbg.previous,current},local[3];
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);
        unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned c=0;c<3;c++)position[k][c]=root.xyz[i][c]+(root.xyz[j][c]-root.xyz[i][c])*(t-i);
    }
    for(unsigned k=0;k<3;k++) {
        local[k]=position[1][k]-position[0][k];
        if(current<lbg.previous)local[k]+=root.xyz[root.count-1][k]-root.xyz[0][k];
    }
    /* JP28C7540/7654: type6 adds5 per source tick along the body forward
     * vector, even during its initial20-tick stop gate. Root is additional. */
    if(lbg.mode==LBG_SWIM && !water_hbg_type(s.actor))local[2]+=5*tick*.5f;
    if(lbg.mode==LBG_EVADE)water_lbg_evade_extra(current,tick*.5f,local);
    /* JP28CCE88..F1C includes type4. This velocity is additional to root. */
    if(lbg.native_guard_reaction && lbg.guard_slot!=3 && current<90) {
        float recoil=-10*sinf((current/104)*90*(2*PI)/360);
        if(lbg.guard_slot==4)recoil*=.75f;
        local[2]+=recoil*tick*.5f;
    }
    memcpy(lbg.move_local,local,sizeof local);lbg.previous=current;
    return true;
}
static bool water_lbg_integrate(float tick) {
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536),dt=tick*.5f;
    const float *local=lbg.move_local;
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch),z=local[1]*sinf(pitch)+local[2]*cosf(pitch);
    stop_water_velocity();
    putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static void water_lbg_turn(float tick) {
    /* JP28A1448 follows action selection and precedes integration. Its
     * water C0 branch is shared by types6/9; no weapon-specific overlay
     * is selected for1050/1053/1084/1085. Keep LBG lean state separate. */
    uint32_t a=s.actor;
    WaterGlTurn out=water_gl_turn_step((WaterGlTurn){u16(a+0xfec),u16(a+0xff0),
        (int16_t)s.pitch,lbg.turn_lean},s.target_yaw,s.target_pitch,
        lbg.mode==LBG_IDLE || lbg.mode==LBG_SWIM,tick);
    lbg.turn_lean=out.lean;s.pitch=out.pitch;
    put32(a+0xfec,out.yaw);put32(a+0x14a0,out.yaw);
    put32(a+0xfe8,(uint16_t)out.pitch);put32(a+0xff0,out.roll);
}
static WaterLbgCameraOwner water_lbg_input_owner(bool token29) {
    unsigned group=0,request=22;
    if(lbg.mode==LBG_SWIM){group=1;request=6;}
    else if(lbg.mode==LBG_PUBLIC)request=lbg.public_phase.draw?2:1;
    else if(lbg.mode==LBG_ACTION){group=4;request=lbg.action.request;}
    else if(lbg.mode==LBG_HBG_SIEGE){group=4;request=lbg.siege.request;}
    else if(lbg.mode==LBG_EVADE)request=lbg.evade_request;
    else if(lbg.mode==LBG_EVADE_RECOVERY)request=lbg.evade_request==23?89:90;
    return (WaterLbgCameraOwner){.group=(uint8_t)group,.request=(uint16_t)request,
        /* Owner.blocked is source E00 (precision mode), not common11's
         * manual-camera veto. Precision has a separate pending owner. */
        .local=true,.blocked=lbg.precision.active,.token29=token29};
}
static void water_lbg_capture_dpad(Cpu *c) {
    /* GU5584A0 returns inside27EB90, before2A7CA0/2A7CC0 arts and
     *27D5C4 manual camera. Only the installed JP1050/mode0 owner reserves
     * directions. The physical R clock advances later in tick_input. */
    lbg.aim_dpad_actor=0;lbg.aim_dpad=0;
    uint32_t a=s.actor;
    if((lbg.mode!=LBG_IDLE && lbg.mode!=LBG_HBG_SIEGE && !lbg.precision.active) || !private_action(a) || forced(a) ||
       !(u8(a+0x2749)&1) || f32(a+0x1464)>0 || u32(a+0x1470))return;
    Cpu *before=active_cpu;bool outer=in_call;active_cpu=c;in_call=false;
    uint32_t shoulder=0;
    bool ok=invoke(0x65f93c,0,0,0,0,&shoulder);
    active_cpu=before;in_call=outer;
    if(!ok){s.fault=true;return;}
    uint16_t held=u16(a+0x13f4);
    if(!lbg.precision.active && !(held&shoulder))return;
    WaterLbgRInput next=lbg.r_input;
    water_lbg_r_step(&next,true,f32(a+0x1c)*.5f);
    bool common=water_lbg_r_aim(&next,true,true) || lbg.common29;
    if(!lbg.precision.active && !water_lbg_camera_follow_allowed(water_lbg_input_owner(common)))return;
    lbg.aim_dpad_actor=a;lbg.aim_dpad=held&15;
    *(uint16_t*)(GB+a+0x13f4)&=(uint16_t)~15u;
    *(uint16_t*)(GB+a+0x13f8)&=(uint16_t)~15u;
    /* Alternative art schemes read1404's fresh D-pad nibble. Right-stick
     *13FC/1410 remains native; global button configuration is untouched. */
    put32(a+0x1404,u32(a+0x1404)&~0x00f00000u);
}
static bool water_lbg_idle_aim(uint32_t tokens,float tick,bool blocked) {
    /* Actual water owner28B78F8 calls28A4638(1050,0). Ordinary shooting
     *1154 does not: never attach this to every LBG action update. */
    /*28B78F8's90/94 delay owns target body pitch, separately from weapon
     * tilt. Holding common29 preserves it; release counts30 source ticks. */
    bool common=lbg.common29 || lbg.previous_common29;
    bool allowed=water_lbg_camera_follow_allowed(water_lbg_input_owner(common));
    /*28A48B8..4944 admits61/62/63/66 without common29. The
     *285AD8C ->285AB48 producer supplies the left-stick directions. */
    if(lbg.mode==LBG_HBG_SIEGE && (lbg.siege.request==61 || lbg.siege.request==62 ||
       lbg.siege.request==63 || lbg.siege.request==66))allowed=true;
    if(lbg.mode==LBG_IDLE && !(lbg.idle_pitch_delay<=0 && allowed)) {
        if(common)lbg.idle_pitch_delay=30;
        else {
            lbg.idle_pitch_delay-=tick*.5f;
            if(lbg.idle_pitch_delay<=0)s.target_pitch=0;
        }
    }
    uint32_t settings=read32(MAIN+0x188ca48);
    unsigned option=settings?u8(settings+0x68):0;
    WaterLbgAim next={s.target_yaw,lbg.aim_tilt};
    if(lbg.precision.active && !blocked) {
        WaterLbgPrecision *p=&lbg.precision;
        uint16_t dpad=water_lbg_aim_directions(lbg.aim_dpad_actor==s.actor?
            lbg.aim_dpad:u16(s.actor+0x13f4),u32(s.actor+0x13fc));
        /* The GU device's signed axes are32768 units, its original3DE258
         * consumer converts /256 to the signed-byte controller domain.
         * Precision's40/90/123 thresholds belong to that byte domain. */
        uint32_t manager=read32(MAIN+0x2126888);int x=0,y=0;
        if(manager) {
            uint32_t pad=manager+u32(manager+0x6b60)*0xb50;
            x=(int32_t)u32(pad+0x208)/256;y=(int32_t)u32(pad+0x20c)/256;
        }
        unsigned magnitude=(unsigned)sqrt((double)(x*x+y*y));
        uint16_t analog=0;
        if(magnitude) {
            uint32_t t=water_lbg_tokens((WaterLbgInput){.aim_stick=true,.angle=lbg.stick.angle});
            analog=((t&1)?0x2000:0)|((t&2)?0x1000:0)|((t&4)?0x800:0)|((t&8)?0x400:0);
        }
        p->pending_dpad|=dpad;p->clock+=tick*.5f;
        while(p->clock>=1.f) {
            uint16_t sampled=dpad|p->pending_dpad;
            next=water_lbg_precision_step(p,next,sampled,analog,magnitude,option,!p->zoom.capable);
            p->previous_dpad=sampled;
            p->pending_dpad=0;p->clock-=1.f;
        }
        lbg.aim_clock=0;
    } else if(allowed && !blocked)next=water_lbg_aim_advance(next,
        tokens|lbg.previous_tokens,option,tick*.5f,&lbg.aim_clock);
    else {lbg.aim_clock=0;lbg.precision.clock=0;lbg.precision.pending_dpad=0;}
    s.target_yaw=next.yaw;lbg.aim_tilt=next.tilt;
    unsigned pair=1080;
    if(lbg.mode==LBG_HBG_SIEGE) {
        switch(lbg.logical) {
        case 1188:pair=1189;break;case 1191:pair=1192;break;
        case 1194:pair=1195;break;case 1197:pair=1198;break;
        default:return true;
        }
    }
    return water_lbg_overlay(pair,pair+1);
}
static bool water_hbg_siege_update(float previous,float current,float tick,
    uint32_t tokens,bool blocked) {
    WaterLbgNativeCombat ammo;bool qualified;unsigned count,candidate;
    if(!water_lbg_native_read(s.actor,&ammo) ||
       !water_hbg_siege_ammo(s.actor,&ammo,&qualified,&count) ||
       !water_hbg_siege_candidate(s.actor,&candidate))return false;
    unsigned request=lbg.siege.request;
    if(ammo.config!=lbg.siege.config && request>=61 && request<=66)
        return water_hbg_siege_request(67);
    WaterLbgStep event=water_hbg_siege_step(&lbg.siege,previous,current,complete(),tick*.5f,
        candidate!=255,qualified,(tokens&(1u<<16))!=0);
    if(event.emit) {
        /* Same source camera cue as ordinary shooting; GU owns every emitted
         * shell and its debit. Siege refills only the virtual magazine. */
        uint32_t manager=read32(MAIN+0x2126504),camera=manager?read32(manager+84):0;
        float position[3];for(unsigned k=0;k<3;k++)position[k]=f32(s.actor+0x40+4*k);
        water_lbg_camera_shot_begin(&lbg.camera_shot,position,true,camera!=0,
            camera && read32(camera+0x85c)==s.actor);
        if(lbg.camera_shot.active){lbg.camera_shot_actor=s.actor;lbg.camera_shot_area=s.area;}
        s.target_yaw=u16(s.actor+0xfec);
        if(!water_lbg_native_fire(s.actor,lbg.siege.config,1,true) ||
           !water_hbg_siege_load(s.actor,lbg.siege.remaining))return false;
        water_lbg_net_fire_event(lbg.siege.config,1,true);
    }
    if(event.next_request==41) {
        lbg.siege=(WaterHbgSiege){0};
        return water_lbg_reload_request(&ammo);
    }
    if(event.next_request) {
        unsigned flags=request!=68 && (event.next_request==61 || event.next_request==68) &&
            (lbg.siege.confirm_pending || (qualified && (tokens&(1u<<16))))?0x43:
            event.next_request==66?0x85:0x80;
        return water_hbg_siege_request_flags(event.next_request,flags);
    }
    if(event.finished){lbg.siege=(WaterHbgSiege){0};return water_lbg_idle(0);}
    if(!water_lbg_action_play(&event))return false;
    bool chooser=(request==61 && lbg.siege.phase>=2) || request==66 ||
        ((request==62 || request==63) && current>=(request==62?44.f:94.f));
    if(chooser && (tokens&(1u<<11))) {
        if(!lbg.siege.remaining || ammo.carry<=0)return water_hbg_siege_request(64);
        if(qualified) {
            WaterLbgNativePerformance performance;
            if(!water_lbg_native_performance(s.actor,&ammo,&performance))return false;
            unsigned cls=performance.source_recoil_class;
            if(cls>=10)return true;
            return water_hbg_siege_request(cls==0 || cls==3 || cls==4?62:63);
        }
    }
    bool exit_allowed=request==61 || request==66 ||
        ((request==62 || request==63) && current>=(request==62?26.f:84.f));
    if(exit_allowed && (tokens&(1u<<10)))return water_hbg_siege_request(60);
    if(request==61 || request==66 || ((request==62 || request==63) && lbg.siege.phase==3))
        return water_lbg_idle_aim(tokens,tick,blocked);
    return true;
}
static bool water_lbg_tick_input(float tick,uint16_t fresh,uint16_t held,uint16_t shoulder) {
    uint32_t a=s.actor;
    if(!water_lbg_type(a)){if(water_lbg_active())water_lbg_cancel();return false;}
    bool precision_before=lbg.precision.active;
    water_lbg_zoom_sync();
    uint16_t directions=lbg.aim_dpad_actor==a?lbg.aim_dpad:held;
    uint16_t sf=water_attack_from_gu(fresh,shoulder),sh=water_attack_from_gu(held,shoulder)|
        water_lbg_aim_directions(directions,u32(a+0x13fc));
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    bool blocked=restricted || lbg.camera_control_blocked;
    bool r_released=lbg.r_input.active && !(sh&0x80);
    water_lbg_r_step(&lbg.r_input,(sh&0x80)!=0,tick*.5f);
    lbg.previous_common29=lbg.common29;
    lbg.common29=!restricted && water_lbg_r_aim(&lbg.r_input,(sh&0x80)!=0,(u8(a+0x2749)&1)!=0);
    lbg.stick=restricted?(WaterGlStick){0}:water_weapon_raw_stick();
    water_lbg_evade_input(fresh,held,restricted,tick);
    /* JP28696A4 returns zero for drawn type6/E00=1, before any of the
     * 12000/20000/25000 movement thresholds. The same stick belongs to
     * 28A4638's precision steering; retain it for aiming and evade choice. */
    bool moving=!lbg.precision.active && lbg.stick.magnitude>=25000;
    if(lbg.swim_remaining>0)lbg.swim_remaining-=tick*.5f;
    uint8_t latch=water_attack_chord(&lbg.chord,sf,sh,tick*.5f);
    bool hbg_l_context=false,hbg_confirm=false;
    if(water_hbg_type(a)) {
        uint32_t left=0;
        if(!invoke(0x65f8ec,0,0,0,0,&left))return false;
        /* JP2868E48 slot6 ->28692CC: L's own clock, threshold8.
         * GU camera15 has a different producer and is not this token. */
        water_lbg_r_step(&lbg.hbg_l_input,(held&left)!=0,tick*.5f);
        hbg_l_context=!blocked && lbg.hbg_l_input.active && lbg.hbg_l_input.current>8;
        hbg_confirm=!blocked && (hbg_l_context || lbg.hbg_ammo_menu) && (sf&0x20);
    }
    /* Plain-X branch of the source weapon token5. Shoulder/chord/aim
     * selectors still require their own owners; they cannot fall into this
     * branch while the complete source chooser is being connected. */
    bool aim=water_lbg_camera_follow_allowed(water_lbg_input_owner(
        lbg.common29 || lbg.previous_common29));
    uint32_t tokens=water_lbg_tokens((WaterLbgInput){.held=sh,.fresh=sf,
        /* GU118CD44..5C and JP286A0F0..11C both produce common8
         * from Select's fresh bit. It is not the X+A chord or R+X. */
        .latch=latch,.aim=aim,
        .aim_stick=water_hbg_type(a) && lbg.mode==LBG_HBG_SIEGE &&
            water_lbg_camera_action_owner(4,lbg.siege.request) && !lbg.precision.active && lbg.stick.magnitude>=12000,
        .angle=lbg.stick.angle,.common8=!restricted && (fresh&0x1000),
        .ammo_switch_locked=water_hbg_type(a) && lbg.hbg_ammo_menu,.common11=hbg_l_context,
        .melee_locked=lbg.precision.active});
    /* The source R+X+A chord has its own draw-reload entries. */
    if((latch&8) || (!water_hbg_type(a) && (sh&0x80)))tokens&=~(1u<<5);
    if(water_hbg_type(a)) {
        if(latch&8)tokens|=1u<<9;
        if(sh&0x100)tokens|=1u<<18;
        /* JP286B8A4 fresh A -> camera15 ->285B198 weapon16. The
         * original ammo-menu flag persists through the release update. */
        if(hbg_confirm)tokens|=1u<<16;
        if(lbg.evade_common[0]&(1u<<4))tokens|=1u<<10;
    }
    if(!water_lbg_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        bool travelling=water_weapon_sheathed_attack_state();
        /* JP2869E10 still produces common10 for both bowguns' R+X, including
         * sprint1:9.102B8290 row19 selects ordinary request2; holding the
         * sprint shoulder must not veto that draw. Preserve the separate
         * R+X+A draw-reload owner. */
        bool plain=(latch&1) && !(latch&8);
        bool special=water_lbg_common_chord((WaterLbgInput){.held=sh,.latch=latch})!=0;
        WaterLbgNativeCombat ammo;
        if(!drawn && !plain && !special)return false;
        if(!drawn && special) {
            if(!water_lbg_native_read(a,&ammo)){s.fault=true;return true;}
            /* Source row18 may reject42, but its common10 still reaches
             * row19 ordinary draw. Do not drop the entire chord. */
            if(!water_lbg_reload_admitted(&ammo))special=false;
        }
        if(!release_running() || !water_lbg_bind()){s.fault=true;return true;}
        s.clip=~0u;
        bool ok=drawn?water_lbg_idle(4):special?
            water_lbg_reload_begin(&ammo,travelling?43:42):water_lbg_public_request(true);
        stop_water_velocity();
        if(!ok){s.fault=true;return true;}
        /* An acquired drawn owner must consume this update's input below.
         * A newly selected draw owner has already consumed its entry chord. */
        if(!drawn)return true;
    }
    /* Root consumption advances lbg.previous. Keep the two original frame
     * endpoints for phase events before consuming this update's movement. */
    float previous=lbg.previous,current=f32(a+0x500);
    lbg.part_previous=previous;
    bool ok=water_lbg_move(tick,current);
    if(ok && lbg.mode==LBG_PUBLIC) {
        bool draw=lbg.public_phase.draw;
        WaterLbgPublicStep e=water_lbg_public_step(&lbg.public_phase,complete(),tick*.5f);
        if(e.handoff) {
            if(draw)ok=water_lbg_idle((float)e.next_blend);
            else {
                water_lbg_cancel();s.clip=~0u;s.stop_delay=0;
                ok=play(0,(float)e.next_blend);
            }
        }
    } else if(ok && lbg.mode==LBG_ACTION) {
        if(lbg.action.draw && (lbg.action.request==42 || lbg.action.request==43))
            (void)water_lbg_public_step(&lbg.public_phase,false,tick*.5f);
        WaterLbgStep event=lbg.shot_owned?
            water_lbg_native_round_step(&lbg.round,previous,current,complete(),tick*.5f):
            water_lbg_phase_step(&lbg.action,previous,current,complete(),tick*.5f);
        if(lbg.shot_owned)ok=water_lbg_shot_event(&event);
        if(ok && event.next_request) {
            WaterLbgMotionParameters parameters={.scale=1};WaterLbgStep next;
            /* The charge owner keeps the same selected GU round and hands
             * off internally. No fresh input or extra inventory operation. */
            ok=water_lbg_phase_begin(&lbg.action,event.next_request,&parameters,&next) &&
                water_lbg_action_play(&next);
        } else if(ok)ok=water_lbg_action_play(&event);
        /* JP2859CAC ->28D1C28 ->28B2F08: drawn idle1050,
         * blend0/start0, followed by the1080/1081 tilt pair. */
        if(ok && event.finished){lbg.shot_owned=false;water_lbg_public_cancel(&lbg.public_phase);ok=water_lbg_idle(0) && water_lbg_overlay(1080,1081);}
    } else if(ok && lbg.mode==LBG_HBG_SIEGE) {
        ok=water_hbg_siege_update(previous,current,tick,tokens|lbg.previous_tokens,blocked);
    } else if(ok && lbg.mode==LBG_EVADE) {
        water_evade_window_tick(tick);
        /* Original type4 evade chooser tables6384/63C4/6404/6444/6484:
         * held weapon18, frame0..24 ->70/72/71/73/74 respectively. */
        unsigned siege=lbg.evade_request==27?70:lbg.evade_request==25?71:
            lbg.evade_request==26?72:lbg.evade_request==100?73:lbg.evade_request==101?74:0;
        if(water_hbg_type(a) && siege && current<=24 && (tokens&(1u<<18))) {
            water_evade_window_cancel();s.evade_timer_owned=false;
            ok=water_hbg_siege_request(siege);
        } else if(complete()) {
            s.evade_timer_owned=false;
            if(lbg.evade_request==23 || lbg.evade_request==24) {
                lbg.mode=LBG_EVADE_RECOVERY;
                ok=water_lbg_play(lbg.evade_request==23?1065:1067,8,0,1);
            } else ok=water_lbg_idle(8);
        }
    } else if(ok && lbg.mode==LBG_EVADE_RECOVERY) {
        if(complete())ok=water_lbg_idle(8);
    } else if(ok && (lbg.mode==LBG_IDLE || lbg.mode==LBG_SWIM)) {
        bool action_selected=false;
        uint32_t pending=tokens|lbg.previous_tokens;
        if(water_hbg_type(a) && (pending&(1u<<9))) {
            ok=water_hbg_siege_request(59);action_selected=true;
        }
        if(!action_selected && (pending&((1u<<5)|(1u<<4)))) {
            WaterLbgNativeCombat ammo;
            ok=water_lbg_native_read(a,&ammo);
            /* Main source table102A7DBC row8 precedes rows9/10. A failed
             * reload admission must still allow an empty trigger in row10.
             * Loaded shots use their separate source shooting owner. */
            if(ok && (pending&(1u<<5)) && water_lbg_reload_admitted(&ammo)) {
                ok=water_lbg_reload_request(&ammo);action_selected=true;
            } else if(ok && (pending&(1u<<4)) && !ammo.loaded) {
                ok=water_lbg_empty_request();action_selected=true;
            } else if(ok && (pending&(1u<<4)) && ammo.config!=74 && ammo.loaded) {
                ok=water_lbg_shot_request(&ammo);action_selected=true;
            }
        }
        if(ok && !action_selected && (pending&(1u<<6))) {
            ok=water_lbg_melee_request();action_selected=true;
        }
        if(ok && !action_selected)ok=water_lbg_evade_select(moving,&action_selected);
        if(ok && !action_selected) {
            if(lbg.mode==LBG_IDLE)ok=water_lbg_idle_aim(tokens,tick,blocked);
            if(lbg.mode==LBG_SWIM && moving)water_lbg_swim_target();
            if(ok) {
                if(fresh&0x10)ok=water_lbg_public_request(false);
                else if(lbg.mode==LBG_IDLE && moving)ok=water_lbg_swim();
                else if(lbg.mode==LBG_SWIM && !moving && lbg.swim_remaining<=0)ok=water_lbg_idle(10);
            }
        }
    }
    if(ok && lbg.mode==LBG_ACTION) {
        bool taken=false;ok=water_lbg_evade_select(moving,&taken);
    }
    if(ok && water_lbg_active()) {
        if(lbg.mode==LBG_EVADE && lbg.evade_request==27)water_turn(0x71c,0x71c,tick);
        else if(lbg.mode!=LBG_EVADE && lbg.mode!=LBG_EVADE_RECOVERY)water_lbg_turn(tick);
        ok=water_lbg_integrate(tick);
    }
    if(ok && water_lbg_active()) {
        /* JP2857D9C/2858038 set REC70:100000 in the action owner.
         * JP2894040 keeps REC56E open independently of L. Publish after
         * action selection so next update's plain A produces weapon16;
         * computing it before entry adds an incorrect extra input frame. */
        if(water_hbg_type(a))lbg.hbg_ammo_menu=hbg_l_context ||
            (lbg.mode==LBG_HBG_SIEGE && lbg.siege.selecting);
        /* JP28A3334 updates E00 AFTER this frame's action/turn/integration.
         * The physical release produces weapon7 once, not a held toggle.
         * REC70 flag200000 belongs to source draw entries. */
        bool toggle=r_released && !restricted && (u8(a+0x2749)&1) &&
            !(lbg.public_phase.flags&0x200000) && lbg.r_input.previous>0 && lbg.r_input.previous<=8;
        WaterLbgCameraOwner owner=water_lbg_input_owner(false);
        lbg.precision.active=water_lbg_precision_owner(lbg.precision.active,toggle,owner.group,owner.request);
        if(!lbg.precision.active){lbg.precision.aux=0;lbg.precision.clock=0;lbg.precision.pending_dpad=0;}
    }
    if(precision_before!=lbg.precision.active)water_lbg_zoom_sync();
    if(!ok){
        if(water_hbg_type(a) && entry_log)entry_log(
            "[WaterHbg] controller failure mode=%u logical=%u request=%u phase=%u frame=%.3f/end=%.3f primary=%u overlay=%u bank=%u config=%u loaded=%u remaining=%u precision=%u tokens=%08x\n",
            lbg.mode,lbg.logical,lbg.mode==LBG_HBG_SIEGE?lbg.siege.request:lbg.action.request,
            lbg.mode==LBG_HBG_SIEGE?lbg.siege.phase:lbg.action.phase,
            f32(a+0x500),f32(a+0x504),u16(a+0x4b4),u16(a+0x5f4),lbg.bank,
            u32(a+0x2b78),u8(a+0x2b82),lbg.siege.remaining,lbg.precision.active,tokens);
        water_lbg_cancel();s.fault=true;
    }
    else lbg.previous_tokens=tokens;
    if(lbg.mode!=LBG_IDLE && lbg.mode!=LBG_HBG_SIEGE)lbg.aim_clock=0;
    return true;
}
static bool water_lbg_tick(float tick) {
    if(!water_lbg_type(s.actor)){if(water_lbg_active())water_lbg_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()) {
        if(water_lbg_active()){stop_water_velocity();return true;}return false;
    }
#endif
    uint32_t shoulder=0;
    if(!invoke(0x65f93c,0,0,0,0,&shoulder)){s.fault=true;return true;}
    return water_lbg_tick_input(tick,u16(s.actor+0x13f8),u16(s.actor+0x13f4),(uint16_t)shoulder);
}
