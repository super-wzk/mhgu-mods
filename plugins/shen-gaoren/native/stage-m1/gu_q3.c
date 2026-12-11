#include "shen_scope.h"
/* Developer GU adapter for the already compared FU q3 movement subset.
 * No installation, full VM, event creation, or world-position writes here.
 * A caller explicitly begins q3 after the opening handler has finished.
 * GU services/offsets come from the existing A/B2 interfaces. Root curves and
 * source animation ticks come from q3_geometry.h's DEVELOPMENT LMT bank.
 * One tick per caller update is a DEBUG scheduling choice, not FU frequency.
 * scale_z is explicit at the root-service boundary; its live GU producer is
 * still to be connected. Never apply it to world coordinates in this adapter.
 */
#include "../behavior-core/fu_q3_movement.c"
#ifdef SHEN_AREA1_ROUTE
#include "../behavior-core/fu_area1_route.c"
#else
#include "../behavior-core/fu_q3_route.c"
#endif
#include "q3_geometry.h"
#ifdef SHEN_AREA2_ENTRY
#include "../behavior-core/fu_backward_movement.c"
#include "../behavior-core/fu_backward_entry.c"
#include "../behavior-core/fu_area2_entry.c"
typedef struct {u32 attempts,requested,selected,sequence;int field534,field535,field54e,field550;u32 post_state;} GuArea2Entry;
GuArea2Entry shen_m2_area2;
#endif
#ifdef SHEN_AREA1_EXIT
#include "../behavior-core/fu_exit_route.c"
/* This runtime owns one entity. Keep optional exit state outside the stable
 * M1 ABI, reset only on begin/destruction, and never borrow another owner. */
typedef struct {
    u32 owner,entered,flags,attempts;
    FuExitActions actions;
    FuExitState state;
    FuExitDecision decision;
} GuArea1Exit;
GuArea1Exit shen_m2_exit;
#ifdef SHEN_AREA2_TRANSFER
/* Optional development transfer, outside the unchanged M1 ABI. */
typedef struct {u32 owner,status,count,old_area,new_area,old_q,pose;} GuAreaTransfer;
GuAreaTransfer shen_m2_transfer;
#endif
static void exit_reset(u32 owner) {
    if(shen_m2_exit.owner && shen_m2_exit.owner!=owner)return;
    for(u32 i=0;i<sizeof(shen_m2_exit);i++)((volatile unsigned char *)&shen_m2_exit)[i]=0;
#ifdef SHEN_AREA2_TRANSFER
    for(u32 i=0;i<sizeof(shen_m2_transfer);i++)((volatile unsigned char *)&shen_m2_transfer)[i]=0;
#ifdef SHEN_AREA2_ENTRY
    for(u32 i=0;i<sizeof(shen_m2_area2);i++)((volatile unsigned char *)&shen_m2_area2)[i]=0;
#endif
#endif
}
#endif
typedef unsigned char u8;
typedef unsigned short u16;
typedef void (__attribute__((pcs("aapcs-vfp"))) *SetMotion)(void *,u32,float,float);
#define FIELD(t,p,n) (*(volatile t *)((u8 *)(p)+(n)))
#include "motion_diagnostic.h"
enum { OFF, ALIGN, FORWARD, RESUME_FORWARD, RESUME_POST, DONE, RELEASED };
#ifdef SHEN_AREA1_EXIT
enum { EXIT_IDLE=7, EXIT_TRANSFER_PENDING=71, EXIT_RETRY=72, EXIT_RETURN_BOUNDARY=73 };
#endif
#ifdef SHEN_AREA2_ENTRY
enum { BACK_ALIGN=8, BACKWARD=9, AREA2_ENTRY_DONE=75 };
#endif
enum { NONE, BEGIN, CLIP, ACTION_END, REPLAY, ARRIVED, OUTSIDE,
       DEAD, NATIVE_ACTION, AREA_MOVE, UNEXPECTED_CLIP, WRONG_SCOPE,
       FRAME_REWIND, INACTIVE, BAD_INPUT };
typedef struct {
    u32 game_base, active, cached_kind, low;
    float target_x, target_z, scale_z;
} GuQ3Config;
typedef struct {
    u32 owner, phase, expected, updates, reason, starts, resumes, root_reads;
    FuQ3MotionState motion;
    FuQ3State route;
    FuQ3Move pair;
    GuQ3Config config;
    float last_frame, last_root, root_delta, distance, x, y, z, source_tick;
    int hp;
    u32 host_action, play_flags, finished_actions;
} GuQ3;
static float length(float x,float z) {
    float d=x*x+z*z; __asm__("vsqrt.f32 %0,%1":"=t"(d):"t"(d)); return d;
}
static u32 angle(float x,float z,u32 fallback) {
    float ax=__builtin_fabsf(x),az=__builtin_fabsf(z);
    if(ax+az==0) return fallback&65535u;
    float v=(ax>az?az/ax:ax/az)*256.0f;
    int i=(int)v;
    int a=(int)(q3_angles[i]+(q3_angles[i+1]-q3_angles[i])*(v-i)+.5f);
    if(ax>az)a=16384-a;
    if(z<0)a=32768-a;
    return (x<0?-a:a)&65535u;
}
#ifdef SHEN_HUNTER_SOURCES
/* Same GU world/yaw convention as accepted route motion. This is the GU
 * target-angle service, not execution of FU's VFPU angle routine. */
u32 shen_ai_target_yaw(float x,float z,u32 fallback) {return angle(x,z,fallback);}
#endif
static const GuClip *clip_for_slot(u32 slot) {
    for(u32 i=0;i<Q3_CLIP_COUNT;i++) if(q3_clips[i].slot==slot)return q3_clips+i;
    return 0;
}
static const GuClip *clip_for_fu(u32 clip) {
    for(u32 i=0;i<Q3_CLIP_COUNT;i++) if(q3_clips[i].fu_clip==clip)return q3_clips+i;
    return 0;
}
static float root_at(const GuClip *clip,float frame) {
    if(!clip->root)return 0;
    if(frame<=0)return clip->root[0];
    if(frame>=clip->frames)return clip->root[clip->frames];
    u32 i=(u32)frame;
    return clip->root[i]+(clip->root[i+1]-clip->root[i])*(frame-i);
}
static void release(GuQ3 *s,u32 reason) {s->phase=RELEASED;s->reason=reason;}
static u32 eligible(GuQ3 *s,void *obj,u32 check_motion) {
#ifdef SHEN_FULL_QUEST
    extern volatile unsigned shen_test_start_area;
#endif
    u32 rec=FIELD(u32,obj,0x1428);
    s->host_action=FIELD(u16,obj,0x73e0);
    s->hp=rec?FIELD(int,rec,0x370):0;
    if(s->owner!=(u32)obj || !shen_sdk_identity(obj)
       ||
#if defined(SHEN_FORTRESS_BATTLE) && !defined(SHEN_FULL_QUEST)
          FIELD(u8,obj,0x1054)!=5
#elif defined(SHEN_BACK_LAB) || defined(SHEN_BOMB_LAB)
          FIELD(u8,obj,0x1054)!=2
#elif defined(SHEN_AREA2_TRANSFER)
          (FIELD(u8,obj,0x1054)!=1 && !(
#ifdef SHEN_FULL_QUEST
           ((shen_test_start_area==3 || shen_test_start_area==5) && FIELD(u8,obj,0x1054)==shen_test_start_area) ||
#endif
           (
#ifdef SHEN_MARCH_ROUTE
           (FIELD(u8,obj,0x1054)>=2 && FIELD(u8,obj,0x1054)<=5) &&
#else
           FIELD(u8,obj,0x1054)==2 &&
#endif
           shen_m2_transfer.owner==(u32)obj && shen_m2_transfer.status==3)))
#else
          FIELD(u8,obj,0x1054)!=
#ifdef SHEN_AREA1_ROUTE
          1
#else
          5
#endif
#endif
       || !rec) {
        release(s,WRONG_SCOPE);return 0;
    }
    u32 quest=FIELD(u32,s->config.game_base+0x1838d28,0);
    quest=quest?FIELD(u32,quest,0):0;
    if(!quest || FIELD(u32,quest,0xe0)!=SHEN_QUEST_ID){release(s,WRONG_SCOPE);return 0;}
    if(s->hp<=0){release(s,DEAD);return 0;}
    if(s->host_action){release(s,NATIVE_ACTION);return 0;}
    if(FIELD(u8,obj,0xba44)&2){release(s,AREA_MOVE);return 0;}
    if(check_motion && FIELD(u16,obj,0x4b4)!=s->expected){release(s,UNEXPECTED_CLIP);return 0;}
    if(!shen_script_active(s->config.active)){release(s,INACTIVE);return 0;}
    /* Preserve FU full-word carries; GU stores a normalized u16 angle in a word.
     * Refresh only the physical low angle from the host, never export high bits. */
    s->motion.yaw=(s->motion.yaw&0xffff0000u)|(FIELD(u32,rec,0x54)&65535u);
    #ifdef GU_Q3_EXPLICIT_ROOT_OWNER
    /* C2844/collision commit physical position to record; A8138 can add a
     * model-only offset later. Route decisions must use the physical record. */
    s->x=FIELD(float,rec,0x40);s->y=FIELD(float,rec,0x44);s->z=FIELD(float,rec,0x48);
#else
    s->x=FIELD(float,obj,0x40);s->y=FIELD(float,obj,0x44);s->z=FIELD(float,obj,0x48);
#endif
    s->distance=length(s->config.target_x-s->x,s->config.target_z-s->z);
    return 1;
}
static void stop_host(GuQ3 *s,void *obj) {
    ((void(*)(void *))(s->config.game_base+0x7bdd4))(obj);
    /* Same-action watchdog renewal only while eligible and explicitly owned. */
    FIELD(float,obj,0x13f8)=0;
}
#ifdef SHEN_FULL_QUEST
static void shen_idle_before_play(void *,unsigned,unsigned,unsigned);
#endif
static void play(GuQ3 *s,void *obj,u32 fu_clip) {
    shen_diag_mark(obj,10); /* before native motion request */
    const GuClip *clip=clip_for_fu(fu_clip);
#ifdef SHEN_FULL_QUEST
    shen_idle_before_play(obj,s->config.game_base,fu_clip,s->starts+1u);
#endif
    s->expected=clip->slot;s->starts++;
    s->last_root=0;s->last_frame=0;
    ((void(*)(void *,int))(s->config.game_base+0xbc8b0))(obj,0);
    /* GU takes blend/start in s0/s1, even though this module uses softfp. */
    #ifdef GU_Q3_EXPLICIT_ROOT_OWNER
    /* AFDA4 -> 72628 stores flags at 13C0. Bit1 prevents wrapper 71EAC
     * from applying 72170's second root correction. Keep native setMotion,
     * cache setup and per-motion callbacks; only FU root owns displacement. */
    typedef void (__attribute__((pcs("aapcs-vfp"))) *SetMotionOptions)(void *,u32,u32,float,float);
    ((SetMotionOptions)(s->config.game_base+0xafda4))(obj,clip->slot,2u,0,0);
#else
    ((SetMotion)(s->config.game_base+0xaff40))(obj,clip->slot,0,0);
#endif
    shen_diag_mark(obj,11); /* after native motion request */
}
/* Native-driver observation: FU units, independent of GU +500/end bits.
 * scaled_root_z is this update's root-service result, never world XYZ delta. */
typedef struct { u32 slot, play_flags; float current, scaled_root_z; } GuQ3Observation;
#ifdef SHEN_MARCH_ROUTE
/* One original script request at a time; no implicit ret0/ret1 continuation. */
unsigned shen_m3_single_action;
#endif
static FuQ3MotionInput input(GuQ3 *s,void *obj,u32 suppress) {
    const GuClip *clip=clip_for_slot(s->expected);
    FuQ3MotionInput in={0};
    in.low=s->pair.pose!=0;in.suppress=suppress;
    in.play_flags=((int(*)(void *))(s->config.game_base+0xb0a84))(obj)?0:1;
    in.target_yaw=angle(s->config.target_x-s->x,s->config.target_z-s->z,s->motion.yaw);
    in.current=clip?FIELD(float,obj,0x500)*clip->source_ticks_per_frame:0;
    s->source_tick=in.current;s->play_flags=in.play_flags;
    return in;
}
#ifdef SHEN_MARCH_ROUTE
static void request_motion(GuQ3 *s,void *obj,const FuQ3Request *requested) {
    FuQ3Request req=*requested;
    if(!req.request || req.done){release(s,INACTIVE);return;}
    s->motion.substate=0;s->motion.rate=0;
    /* The remainder is the existing compared movement adapter. */
#ifdef SHEN_AREA1_EXIT
    if(req.main==0) {
        s->phase=EXIT_IDLE;s->motion.substate=1;s->motion.pose=req.sub==1;
        s->motion.flags&=~2u;
        /* FU09D1B2C4..318: an already selected low idle is not requested
         * again. A scheduling bridge has selected it but held its cursor;
         * its first real sample/mix is consumed by the motion phase here. */
        if(!s->motion.pose || s->expected!=clip_for_fu(1)->slot)
            play(s,obj,s->motion.pose?1:30);
        s->reason=CLIP;return;
    }
#endif
    FuQ3MotionInput in=input(s,obj,0);FuQ3MotionOutput out;
#ifdef SHEN_AREA2_ENTRY
    if(req.sub==6 || req.sub==7) {
        s->phase=BACK_ALIGN;shen_back_align_step(&s->motion,&in,&out);
        play(s,obj,out.clip);s->reason=CLIP;return;
    }
    if(req.sub==1 || req.sub==3) {
        FuBackwardInput bi={req.sub,s->config.cached_kind,s->motion.yaw,in.target_yaw,s->distance};
        FuBackwardEntry bo;shen_backward_entry(&bi,&bo);
        shen_m2_area2.requested=req.sub;shen_m2_area2.selected=bo.selected_sub;
        s->motion.speed=bo.speed;s->motion.tracking=bo.target_mode;s->motion.remaining=bo.remaining;
        s->phase=(bo.selected_sub&1)?BACKWARD:FORWARD;
        if(s->phase==BACKWARD)shen_back_step(&s->motion,&in,&out);
        else shen_q3_forward_step(&s->motion,&in,&out);
        play(s,obj,out.clip);s->reason=CLIP;return;
    }
#endif
    if(req.sub==4 || req.sub==5) {
        s->phase=ALIGN;shen_q3_align_step(&s->motion,&in,&out);
    } else {
        s->phase=FORWARD;
        FuQ3ForwardRequest f={s->config.cached_kind,s->distance};
        shen_q3_forward_request(&s->motion,&f);
        shen_q3_forward_step(&s->motion,&in,&out);
    }
    play(s,obj,out.clip);s->reason=CLIP;
}
#endif
static void request(GuQ3 *s,void *obj) {
    FuQ3Request req;
#ifdef SHEN_AREA2_ENTRY
    if(FIELD(u8,obj,0x1054)==2)shen_area2_move_next(&s->pair,s->config.active,&req);
    else
#endif
#ifdef SHEN_AREA1_EXIT
    if(s->route.q==5) {
        FuExitRequest e;shen_exit_actions_next(&shen_m2_exit.actions,s->config.active,&e);
        req.request=e.request;req.main=e.main;req.sub=e.sub;req.done=e.done;
    } else
#endif
    shen_q3_move_next(&s->pair,s->config.active,&req);
#ifdef SHEN_MARCH_ROUTE
    request_motion(s,obj,&req);
#else
    if(!req.request || req.done){release(s,INACTIVE);return;}
    s->motion.substate=0;s->motion.rate=0;
    /* The remainder is the existing compared movement adapter. */
#ifdef SHEN_AREA1_EXIT
    if(req.main==0) {
        s->phase=EXIT_IDLE;s->motion.substate=1;s->motion.pose=req.sub==1;
        s->motion.flags&=~2u;
        play(s,obj,s->motion.pose?1:30);s->reason=CLIP;return;
    }
#endif
    FuQ3MotionInput in=input(s,obj,0);FuQ3MotionOutput out;
#ifdef SHEN_AREA2_ENTRY
    if(req.sub==6 || req.sub==7) {
        s->phase=BACK_ALIGN;shen_back_align_step(&s->motion,&in,&out);
        play(s,obj,out.clip);s->reason=CLIP;return;
    }
    if(req.sub==1 || req.sub==3) {
        FuBackwardInput bi={req.sub,s->config.cached_kind,s->motion.yaw,in.target_yaw,s->distance};
        FuBackwardEntry bo;shen_backward_entry(&bi,&bo);
        shen_m2_area2.requested=req.sub;shen_m2_area2.selected=bo.selected_sub;
        s->motion.speed=bo.speed;s->motion.tracking=bo.target_mode;s->motion.remaining=bo.remaining;
        s->phase=(bo.selected_sub&1)?BACKWARD:FORWARD;
        if(s->phase==BACKWARD)shen_back_step(&s->motion,&in,&out);
        else shen_q3_forward_step(&s->motion,&in,&out);
        play(s,obj,out.clip);s->reason=CLIP;return;
    }
#endif
    if(req.sub==4 || req.sub==5) {
        s->phase=ALIGN;shen_q3_align_step(&s->motion,&in,&out);
    } else {
        s->phase=FORWARD;
        FuQ3ForwardRequest f={s->config.cached_kind,s->distance};
        shen_q3_forward_request(&s->motion,&f);
        shen_q3_forward_step(&s->motion,&in,&out);
    }
    play(s,obj,out.clip);s->reason=CLIP;
#endif
}
/* Caller supplies a zero-initialized context; explicit begin is the only rearm.
 * A failed begin is terminal until the caller makes a new begin decision. */
int shen_gu_q3_begin(GuQ3 *s,void *obj,const GuQ3Config *config) {
    /* Freestanding module has no libc memclr helper. */
    for(u32 i=0;i<sizeof(*s);i++)((volatile u8 *)s)[i]=0;
    s->config=*config;s->owner=(u32)obj;
    s->route.q=3;s->motion.pose=config->low!=0;s->motion.speed=1;
    if(!(config->scale_z>0) || !__builtin_isfinite(config->scale_z)
       || !__builtin_isfinite(config->target_x) || !__builtin_isfinite(config->target_z)) {release(s,BAD_INPUT);return RELEASED;}
    if(!eligible(s,obj,0))return s->phase;
    FuQ3Input in={config->active,0,s->distance};FuQ3Decision out;
    shen_q3_decide(&s->route,&in,&out);
    if(out.continuation!=FU_Q3_MOVE){s->phase=DONE;s->reason=ARRIVED;return DONE;}
    shen_q3_move_begin(&s->pair,s->motion.pose);
    stop_host(s,obj);request(s,obj);s->reason=BEGIN;
    return s->phase;
}
/* Resume consumes a completed handler on a subsequent adapter invocation.
 * This is an explicit GU scheduler bridge, not the original FU VM executor.
 * Return RELEASED/DONE to stop ownership; never call a global busy override. */
static int q3_tick(GuQ3 *s,void *obj,u32 suppress,const GuQ3Observation *observation) {
    if(s->phase==OFF || s->phase==DONE || s->phase==RELEASED)return s->phase;
    if(!eligible(s,obj,1))return s->phase;
    s->updates++;s->root_delta=0;
    stop_host(s,obj);
    if(s->phase==RESUME_FORWARD || s->phase==RESUME_POST) {
        FuScriptControl vm={0};vm.wake=s->motion.wake;
        if(!shen_script_tick_begin(&vm))return s->phase;
        s->resumes++;
        if(s->phase==RESUME_FORWARD)request(s,obj);
        else {
#ifdef SHEN_AREA2_ENTRY
            if(FIELD(u8,obj,0x1054)==2) {
                FuQ3Input in={s->config.active,1,s->distance};FuQ3Decision out;
                shen_area2_decide(&s->route,&in,&out);shen_m2_area2.attempts++;
                s->phase=DONE;s->reason=out.arrived?AREA2_ENTRY_DONE:OUTSIDE;
            } else
#endif
#ifdef SHEN_AREA1_EXIT
            if(s->route.q==5) {
                FuExitInput in={s->config.active,shen_m2_exit.flags,4,s->distance};
                if(shen_m2_exit.owner!=(u32)obj || !shen_m2_exit.entered ||
                   !shen_exit_finish(&shen_m2_exit.state,&in,&shen_m2_exit.decision)) {
                    release(s,BAD_INPUT);return s->phase;
                }
                shen_m2_exit.attempts++;
                s->phase=DONE;
                s->reason=shen_m2_exit.decision.continuation==FU_EXIT_RETRY?EXIT_RETRY:
                    shen_m2_exit.decision.continuation==FU_EXIT_TRANSFER?EXIT_TRANSFER_PENDING:EXIT_RETURN_BOUNDARY;
            } else {
#endif
            FuQ3Input in={s->config.active,1,s->distance};FuQ3Decision out;
#ifdef SHEN_AREA1_ROUTE
            if(!shen_area1_route_decide(&s->route,&in,&out)){release(s,BAD_INPUT);return s->phase;}
#else
            shen_q3_decide(&s->route,&in,&out);
#endif
            s->phase=DONE;s->reason=out.arrived?ARRIVED:OUTSIDE;
#ifdef SHEN_AREA1_EXIT
            }
#endif
        }
        shen_script_tick_end(&vm);s->motion.wake=vm.wake;
        return s->phase;
    }
    const GuClip *clip=clip_for_slot(s->expected);
    float frame=observation?observation->current/clip->source_ticks_per_frame:FIELD(float,obj,0x500);
    if(!(frame>=0 && frame<=clip->frames)
       || (frame<s->last_frame && (!observation || observation->play_flags!=2u))) {
        release(s,FRAME_REWIND);return s->phase;
    }
    if(observation && (observation->slot!=s->expected || observation->play_flags>3u
       || !__builtin_isfinite(observation->scaled_root_z))) {
        release(s,BAD_INPUT);return s->phase;
    }
    FuQ3MotionInput in={0};FuQ3MotionOutput out;
    if(observation) {
        in.low=s->pair.pose!=0;in.suppress=suppress;
        in.target_yaw=angle(s->config.target_x-s->x,s->config.target_z-s->z,s->motion.yaw);
        in.current=observation->current;in.play_flags=observation->play_flags;
        s->source_tick=in.current;s->play_flags=in.play_flags;
    } else in=input(s,obj,suppress);
    if(s->phase==ALIGN)shen_q3_align_step(&s->motion,&in,&out);
#ifdef SHEN_AREA2_ENTRY
    else if(s->phase==BACK_ALIGN)shen_back_align_step(&s->motion,&in,&out);
#endif
#ifdef SHEN_AREA1_EXIT
    else if(s->phase==EXIT_IDLE) {
        motion_output(&out);
        if(!(in.play_flags&1u)) {s->motion.substate=2;motion_finish(&s->motion,&out);}
    }
#endif
    else {
        float root=observation?0:root_at(clip,frame);
        in.scaled_root_z=observation?observation->scaled_root_z:(root-s->last_root)*s->config.scale_z;
        s->root_delta=in.scaled_root_z;s->last_root=root;s->root_reads++;
#ifdef SHEN_AREA2_ENTRY
        if(s->phase==BACKWARD)shen_back_step(&s->motion,&in,&out);else
#endif
        shen_q3_forward_step(&s->motion,&in,&out);
    }
    s->last_frame=frame;
    FIELD(u32,FIELD(u32,obj,0x1428),0x54)=s->motion.yaw&65535u;
    if(out.finished) {
#ifdef SHEN_MARCH_ROUTE
        if(shen_m3_single_action) {
            s->finished_actions++;s->phase=DONE;
            play(s,obj,out.idle_sub==1?1:30);s->reason=ACTION_END;
            return s->phase;
        }
#endif
        s->finished_actions++;s->phase=(s->phase==ALIGN
#ifdef SHEN_AREA2_ENTRY
            || s->phase==BACK_ALIGN
#endif
            )?RESUME_FORWARD:RESUME_POST;
        play(s,obj,out.idle_sub==1?1:30);s->reason=ACTION_END;
    } else if(out.clip>=0) {play(s,obj,out.clip);s->reason=REPLAY;}
    else if(s->phase==FORWARD && !in.play_flags && !observation) {
        /* Non-looping packed stride ended with remaining budget: replay it.
         * Last root was consumed BEFORE reset; never subtract a wrapped root. */
        play(s,obj,s->pair.pose?2:31);s->reason=REPLAY;
    }
    return s->phase;
}

/* Keep the legacy development contract for historical replay tests. */
int shen_gu_q3_tick(GuQ3 *s,void *obj,u32 suppress) {return q3_tick(s,obj,suppress,0);}
int shen_gu_q3_tick_observed(GuQ3 *s,void *obj,u32 suppress,const GuQ3Observation *observation) {
    return q3_tick(s,obj,suppress,observation);
}
