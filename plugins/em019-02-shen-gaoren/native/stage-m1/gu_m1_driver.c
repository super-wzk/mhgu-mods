/* Unified M1 development driver. Logic and motion are separate engine phases.
 * Original FU cores are included unchanged. No fixed seconds/frame assumption.
 * Caller prepares the motion workspace, transforms new yaw before motion, and
 * owns original coordinate copy-in/out, collision and event/lifecycle services.
 * This module is not an installed live hook and does not make a missing event
 * sink equivalent to a functioning attack. */
#define GU_Q3_EXPLICIT_ROOT_OWNER 1
#include "gu_m1.c"
#include "fu_pose_clock.c"
#include "../stage-m3a/fu_body_attack.h"
#include "../stage-m3a/shen_present.h"
#include "gu_pose_consumer.c"
#include "gu_pose_hierarchy.c"
#include "fu_root_interval.c"
#include "gu_root_step.c"
#include "fu_clip_traits.h"
enum { DRIVER_NO_WORK, DRIVER_READY, DRIVER_MOVED, DRIVER_DUPLICATE,
       DRIVER_RELEASED };
enum { DRIVER_BAD_INTERVAL=40, DRIVER_MISSING_MOTION };
typedef struct {
    GuM1 control;
    FuPoseClock clock;
    GuRootState root;
    GuRootReceipt receipt;
    u32 slot,serial,have_serial,pending,status,logic_calls,motion_calls;
    float ratio,increment,budget_root;
} GuM1Driver;
static int driver_adopt(GuM1Driver *d) {
    for(u32 i=0;i<FU_TRAIT_COUNT;i++) {
        const FuClipTrait *t=fu_traits+i;
        if(t->slot!=d->control.gu.expected)continue;
        d->slot=t->slot;d->ratio=t->ratio;
        d->clock.current=0;d->clock.increment=d->increment;
        d->clock.loop_start=t->loop_start;d->clock.end=t->end;
        d->clock.flags=t->loop?3u:1u;return 1;
    }
    return 0;
}
static int driver_release(GuM1Driver *d,u32 reason) {
    m1_release(&d->control,reason);d->pending=0;d->status=DRIVER_RELEASED;
    return d->status;
}
int shen_m1_driver_begin(GuM1Driver *d,void *obj,const GuM1Config *cfg,float increment) {
    for(u32 i=0;i<sizeof(*d);i++)((volatile u8 *)d)[i]=0;
#ifdef SHEN_FULL_QUEST
    for(u32 i=0;i<sizeof(shen_idle_blend);i++)((volatile u8 *)&shen_idle_blend)[i]=0;
#endif
    d->increment=increment;
    if(!__builtin_isfinite(increment) || increment<0)return driver_release(d,M1_BAD_CLOCK);
    if(shen_gu_m1_begin(&d->control,obj,cfg)!=
#if defined(SHEN_FORTRESS_BATTLE) && !defined(SHEN_FULL_QUEST)
       M2_ROUTE_RESUME
#else
       M1_COMBO
#endif
       ) {
#ifdef SHEN_FULL_QUEST
        if((!shen_test_start_area || d->control.phase!=M2_ROUTE_RESUME)
#ifdef SHEN_INTRO
            && d->control.phase!=M1_INTRO
#endif
           )
#endif
            return driver_release(d,d->control.gu.reason);
    }
    if(!driver_adopt(d))return driver_release(d,M1_BAD_CLOCK);
    d->status=DRIVER_READY;return d->status;
}
/* Called at the action phase, after previous collision results are visible.
 * The root budget query cannot move the entity. Real movement occurs later. */
int shen_m1_driver_logic(GuM1Driver *d,void *obj,const GuM1Sample *input_sample) {
    if(d->status==DRIVER_RELEASED)return DRIVER_RELEASED;
    if(!m1_guard(&d->control,obj,1))return driver_release(d,d->control.gu.reason);
    if(d->have_serial && input_sample->serial==d->serial)return DRIVER_DUPLICATE;
    if(d->pending)return driver_release(d,DRIVER_MISSING_MOTION);
    if(d->have_serial && input_sample->serial!=d->serial+1u)return driver_release(d,M1_STALE_UPDATE);
    d->clock.increment=d->increment;d->budget_root=0;
    if((d->control.phase==M1_ROUTE && (d->control.gu.phase==FORWARD
#ifdef SHEN_AREA2_ENTRY
        || d->control.gu.phase==BACKWARD
#endif
        ))
#ifdef SHEN_INTRO
       || (d->control.phase==M1_INTRO &&
           (shen_intro.source.substate==1 || shen_intro.source.substate==2))
#endif
       ) {
        float scale=FIELD(float,obj,0x68);
        if(!__builtin_isfinite(scale) || !(scale>0)
           || !shen_gu_root_measure(obj,d->control.gu.config.game_base,&d->clock,d->ratio,&d->budget_root))
            return driver_release(d,M1_BAD_CLOCK);
        d->budget_root*=scale;
    }
    GuM1Sample sample=*input_sample;
    sample.next_frame_increment=d->increment/d->ratio;
    sample.cycle_completed=d->clock.flags==2u;
    GuM1Observation combo={d->slot,d->clock.flags,d->clock.current/d->ratio};
    GuQ3Observation route={d->slot,d->clock.flags,d->clock.current,d->budget_root};
    u32 starts=d->control.gu.starts;
    int phase=shen_gu_m1_tick_motion(&d->control,obj,&sample,&combo,&route);
    if(phase==M1_RELEASED)return driver_release(d,d->control.gu.reason);
    if(d->control.gu.starts!=starts || d->slot!=d->control.gu.expected) {
        if(!driver_adopt(d))return driver_release(d,M1_BAD_CLOCK);
#ifdef SHEN_M2_REACTIONS
        d->clock.current=(float)shen_m2_reaction.start_tick;
        shen_m2_reaction.start_tick=0;
#endif
    }
    if(phase==M1_DONE)stop_host(&d->control.gu,obj);
    d->serial=sample.serial;d->have_serial=1;d->pending=1;d->logic_calls++;
    d->status=DRIVER_READY;return d->status;
}
/* Called instead of autonomous GU animation advance, with native orientation
 * prepared from the action phase's yaw. Original wrapper/collision continues. */
static int shen_m1_driver_motion_impl_owned(GuM1Driver *d,void *obj,unsigned engine_hierarchy,unsigned separate_owner_checked) {
    if(d->status==DRIVER_RELEASED)return DRIVER_RELEASED;
    if(!separate_owner_checked && !m1_guard(&d->control,obj,1))return driver_release(d,d->control.gu.reason);
    if(!d->pending)return DRIVER_DUPLICATE;
    GuRootRequest req={d->clock,d->ratio,d->serial,d->slot};
    shen_gu_bridge_hold=0;
#ifdef SHEN_FULL_QUEST
    shen_gu_bridge_hold=d->root.have_serial
        && (d->control.phase==M2_ROUTE_RESUME || d->control.phase==M1_RESUME)
        && (d->slot==41u || d->slot==42u);
    const GuClip *idle_clip=clip_for_slot(d->slot);
    shen_idle_blend_prepare(obj,d->control.gu.starts,idle_clip?idle_clip->fu_clip:65535u,
        shen_gu_bridge_hold,d->root.have_serial);
    if(shen_gu_bridge_hold || shen_idle_blend.remaining>1u)req.clock.increment=0;
#endif
    int root_ok=shen_gu_root_step_impl(obj,d->control.gu.config.game_base,&d->root,&req,&d->receipt,engine_hierarchy);
#ifdef SHEN_FULL_QUEST
    unsigned was_bridge=shen_gu_bridge_hold;
#endif
    shen_gu_bridge_hold=0;
    if(!root_ok)
        return driver_release(d,DRIVER_BAD_INTERVAL);
#ifdef SHEN_FULL_QUEST
    if(idle_clip)shen_present(d->control.gu.config.game_base,obj,idle_clip->fu_clip,
                              &req.clock,separate_owner_checked);
#endif
    d->clock.current=d->receipt.next;d->clock.flags=d->receipt.next_flags;
#ifdef SHEN_FULL_QUEST
    if(!was_bridge) {
        shen_idle_blend.source_clock=d->clock;
        shen_idle_blend.source_ratio=d->ratio;
        shen_idle_blend.source_fu=idle_clip?idle_clip->fu_clip:65535u;
        shen_idle_blend.source_valid=1;
    }
#endif
    d->pending=0;d->motion_calls++;d->status=DRIVER_MOVED;return d->status;
}
int shen_m1_driver_motion(GuM1Driver *d,void *obj) {
    return shen_m1_driver_motion_impl_owned(d,obj,0,0);
}

/* Candidate 71DBC bridge: 71D9C..71DA8 clears root-disable bit immediately
 * before this call. Take ownership here, after the wrapper's flag writes.
 * This is exercised with the original wrapper in isolation, not installed.
 * Caller must dispatch released/non-owned actors to original 951168; an owned
 * duplicate must NOT fall back to autonomous advancement a second time. */
static int shen_m1_driver_engine_motion_owned(GuM1Driver *d,void *obj,unsigned separate_owner_checked) {
    if(d->status==DRIVER_RELEASED)return DRIVER_RELEASED;
    if(!separate_owner_checked && !m1_guard(&d->control,obj,1))return driver_release(d,d->control.gu.reason);
    if(!d->pending)return DRIVER_DUPLICATE;
    u32 before=FIELD(u32,obj,0x4bc);
    shen_diag_mark(obj,12);
    if(SHEN_BAD(obj,before&~5u,101) || SHEN_BAD(obj,!shen_gu_primary_only(obj),102)
       || SHEN_BAD(obj,FIELD(float,obj,0x4f4)!=0,103)
       || SHEN_BAD(obj,FIELD(float,obj,0x13a8)!=1,104)
       || SHEN_BAD(obj,(FIELD(u32,obj,0x13c0)&0x8002)==0x8000,105))
        return driver_release(d,DRIVER_BAD_INTERVAL);
    /* Keep the original lazy cache setup after setMotion. It consumes bit2,
     * maps LMT track IDs through the model, and resets prior clip root state. */
    if(FIELD(u16,obj,0x4b6)&2u) {
        /* Native setMotion(0 blend,0 start) creates bit100/weight1 until
         * its first clock pass. Retire that zero-duration GU transition with
         * the original clock at dt=0, before applying the FU sample. This is
         * setup only: source current stays zero, and no logic serial is issued.
         * Positive blending/start offsets are outside this adapter's scope. */
        if(SHEN_BAD(obj,FIELD(float,obj,0x4f0)!=0,106)
           || SHEN_BAD(obj,FIELD(float,obj,0x4f4)!=0,107)
           || SHEN_BAD(obj,FIELD(float,obj,0x4fc)!=0,108))return driver_release(d,DRIVER_BAD_INTERVAL);
        ((void (*)(void *))(d->control.gu.config.game_base+0x95123c))(obj);
        shen_diag_mark(obj,13);
        float dt=FIELD(float,obj,0x1c);
        FIELD(float,obj,0x1c)=0;
        ((void (*)(void *))(d->control.gu.config.game_base+0x951a80))(obj);
        FIELD(float,obj,0x1c)=dt;
        shen_diag_mark(obj,14);
    }
    u32 prepared=FIELD(u32,obj,0x4bc);
    if(SHEN_BAD(obj,prepared&~5u,109))return driver_release(d,DRIVER_BAD_INTERVAL);
    FIELD(u32,obj,0x4bc)=prepared|1u;
    /* Original 9511D0..224 publishes all allocated channel options. */
    u32 summary=prepared;
    for(u32 i=1;i<FIELD(u32,obj,0x4a4);i++)summary|=FIELD(u32,obj,0x4bc+i*0x140);
    FIELD(u32,obj,0x4a8)=(FIELD(u32,obj,0x4a8)&0xff000000u)
        |(summary&0x00ffffffu)|(FIELD(u32,obj,0x4ac)&0x00ffffffu);
    float current=d->clock.current/d->ratio;
    u16 previous=FIELD(u16,obj,0x4b6);
    /* The original outer wrapper owns final matrices and bone callbacks. */
    int result=shen_m1_driver_motion_impl_owned(d,obj,1,separate_owner_checked);
    if(result==DRIVER_RELEASED)FIELD(u32,obj,0x4bc)=before;
    else if(result==DRIVER_MOVED) {
        /* GU view of our FU-owned clock: do not copy FU flag bits into GU.
         * 500 is the pre-advance cursor, 4FC next cursor; 4B6 bit4 is the
         * original GU end/loop pulse queried by B0A84 -> 950BCC.
         * The visible pose may differ at an FU wrap (receipt.pose.final_frame).
         * Native attack/effect event tracks are NOT evaluated by this bridge. */
        FIELD(float,obj,0x500)=current;
        FIELD(float,obj,0x4fc)=d->clock.current/d->ratio;
        FIELD(float,obj,0x4c8)=d->increment/d->ratio;
        FIELD(u16,obj,0x4b8)=previous;
        FIELD(u16,obj,0x4b6)=(previous&0xff00u)|((d->clock.flags&1u)?0u:4u);
    }
    return result;
}
int shen_m1_driver_engine_motion(GuM1Driver *d,void *obj) {
    return shen_m1_driver_engine_motion_owned(d,obj,0);
}
