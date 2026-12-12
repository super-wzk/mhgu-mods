/* Optional development continuation, not an installed complete march.
 * Original deep scripts request one behavior at a time. Unsupported services
 * stop with their source PC, without skipping attacks or borrowing host AI.
 * Ordinary native lifecycle still passes through the outer ownership guard.
 */
#ifdef SHEN_FORTRESS_BATTLE
#include "../stage-m3b/route_program.c"
#ifdef SHEN_FULL_QUEST
#include "../stage-m4/full-route/route_geometry.h"
#else
#include "../stage-m3b/route_geometry.h"
#endif
#else
#include "route_program.c"
#include "route_geometry.h"
#endif
#include "posture.c"
#include "march_actions.c"
#ifdef SHEN_FORTRESS_BATTLE
#include "../stage-m3b/fortress_runtime.c"
#endif
#include "exit_geometry.h"
enum {M3_POSTURE=8,M3_ACTION=9,M3_ENTRANCE_DONE=82,M3_SERVICE_BOUNDARY=80,M3_EXIT_BOUNDARY=81};
typedef struct {
    unsigned owner,active,stage,source_pc,main,sub,requests,completed;
    unsigned reaction_count,stop_kind,stop_pc,target_point;
    float target_y;
    MarchState script;
    MarchPosture posture;
    MarchAction action;
    unsigned local_pending,exit_mode,task419,count_service_requests,effect_service_requests;
} GuMarch;
GuMarch shen_m3_march;
#ifdef SHEN_FORTRESS_BATTLE
static int fortress_reaction_source(GuM1 *s,unsigned *main,unsigned *sub) {
    if(s->phase!=M1_ROUTE && s->phase!=M3_POSTURE && s->phase!=M3_ACTION)return 0;
    *main=shen_m3_march.main;*sub=shen_m3_march.sub;return 1;
}
#endif
typedef struct {
    unsigned sequence,serial,area,q,phase,main,sub,pc,reason,slot,pose;
    int hp;unsigned yaw,starts,task419,exit_attempts;
    float tick,x,y,z,target_x,target_y,target_z,increment;
} MarchLog;
typedef struct {unsigned head,count,total,dropped;MarchLog rows[64];} MarchLogs;
MarchLogs shen_m3_logs;
static void shen_m3_record(GuM1 *s,void *obj,unsigned serial,float tick,float increment) {
    if(!obj)return;
    unsigned rec=FIELD(unsigned,obj,0x1428);if(!rec)return;
    unsigned area=FIELD(u8,obj,0x1054);int hp=FIELD(int,rec,0x370);
    MarchLogs *a=&shen_m3_logs;GuMarch *m=&shen_m3_march;GuQ3 *g=&s->gu;
    if(a->count) {
        MarchLog *last=&a->rows[(a->head+63)%64];
        if(last->area==area && last->q==g->route.q && last->phase==s->phase &&
           last->starts==g->starts && last->reason==g->reason && last->hp==hp &&
           last->pc==m->source_pc && last->exit_attempts==shen_m2_exit.attempts)return;
    }
    MarchLog *l=&a->rows[a->head];l->sequence=++a->total;l->serial=serial;l->area=area;
    l->q=g->route.q;l->phase=s->phase;l->main=m->main;l->sub=m->sub;l->pc=m->source_pc;
    l->reason=g->reason;l->slot=g->expected;l->pose=g->motion.pose;l->hp=hp;
    l->yaw=FIELD(unsigned,rec,0x54);l->starts=g->starts;l->task419=m->task419;l->exit_attempts=shen_m2_exit.attempts;
    l->tick=tick;l->increment=increment;l->x=FIELD(float,rec,0x40);l->y=FIELD(float,rec,0x44);l->z=FIELD(float,rec,0x48);
    l->target_x=g->config.target_x;l->target_y=m->target_y;l->target_z=g->config.target_z;
    a->head=(a->head+1)%64;if(a->count<64)a->count++;else a->dropped++;
}
void shen_m3_reset(void) {
#ifdef SHEN_FORTRESS_BATTLE
    fortress_reset();
#endif
    for(unsigned i=0;i<sizeof(shen_m3_march);i++)((volatile u8 *)&shen_m3_march)[i]=0;
    shen_m3_single_action=0;
    for(unsigned i=0;i<sizeof(shen_m3_logs);i++)((volatile u8 *)&shen_m3_logs)[i]=0;
}
static unsigned march_stage(void *obj) {
    unsigned area=FIELD(u8,obj,0x1054);
    return area==1?14:area==2?30:area==3?28:area==4?11:12;
}
static int march_boundary(GuM1 *s,void *obj,unsigned kind,unsigned pc,unsigned reason) {
    shen_m3_march.stop_kind=kind;shen_m3_march.stop_pc=pc;
    shen_m3_single_action=0;stop_host(&s->gu,obj);
    s->gu.reason=reason;s->phase=M1_DONE;return s->phase;
}
static int march_posture_tick(GuM1 *s,void *obj,unsigned flags) {
    GuMarch *m=&shen_m3_march;
    MarchPostureInput in={m->sub==4,flags};MarchPostureOutput out;
    shen_march_posture(&m->posture,&in,&out);
    s->gu.motion.pose=m->posture.pose;s->gu.motion.flags=m->posture.flags;
    s->gu.motion.speed=m->posture.speed;s->gu.motion.wake=m->posture.wake;
    stop_host(&s->gu,obj);
    if(out.clip>=0){play(&s->gu,obj,(unsigned)out.clip);s->gu.reason=CLIP;}
    if(out.finished) {
        play(&s->gu,obj,out.idle_sub==1?1:30);s->gu.reason=ACTION_END;
        s->phase=M2_ROUTE_RESUME;m->completed++;
    }
    return s->phase;
}
/* Shared exit actions/end.route, with geometry from each original record.
 * World ray selection remains the existing single-node adapter boundary. */
static int march_exit(GuM1 *s,void *obj) {
    GuMarch *m=&shen_m3_march;GuQ3 *g=&s->gu;
    unsigned area=FIELD(u8,obj,0x1054);
#ifdef SHEN_FULL_QUEST
    extern volatile unsigned shen_test_start_area;
    if(shen_test_start_area==3 && area==3)
        return march_boundary(s,obj,MARCH_DONE,m->source_pc,M3_EXIT_BOUNDARY);
#endif
    if(area<2 || area>4)return m1_release(s,BAD_INPUT);
    const MarchExit *x=&march_exits[area-2];GuArea1Exit *e=&shen_m2_exit;
    if(!m->exit_mode) {
        for(unsigned i=0;i<sizeof(*e);i++)((volatile u8 *)e)[i]=0;
        e->owner=(unsigned)obj;e->entered=1;
        e->flags=shen_exit_species_flag(0,RUNTIME_EXIT_SPECIES_PARAMETER);
        e->state.target_kind=e->state.saved_kind=9;e->decision.continuation=FU_EXIT_RETRY;
        m->exit_mode=1;
        g->config.cached_kind=9;g->config.target_x=x->departure[0];g->config.target_z=x->departure[2];
        m->target_y=x->departure[1];
        if(!eligible(g,obj,1))return m1_release(s,g->reason);
        shen_exit_actions_begin(&e->actions,g->motion.pose,g->distance);
    }
    FuExitRequest req;shen_exit_actions_next(&e->actions,g->config.active,&req);
    if(!req.done) {
        FuQ3Request motion={req.request,req.main,req.sub,0};
        shen_m3_single_action=1;g->pair.pose=g->motion.pose;
        request_motion(g,obj,&motion);s->phase=g->phase==RELEASED?M1_RELEASED:M1_ROUTE;
        return s->phase;
    }
    if(!eligible(g,obj,1))return m1_release(s,g->reason);
    FuExitInput in={g->config.active,e->flags,4,g->distance};
    if(!shen_exit_finish(&e->state,&in,&e->decision))return m1_release(s,BAD_INPUT);
    e->attempts++;
    if(e->decision.continuation==FU_EXIT_RETRY) {
        shen_exit_actions_begin(&e->actions,g->motion.pose,g->distance);
        s->phase=M2_ROUTE_RESUME;return s->phase;
    }
    if(e->decision.continuation!=FU_EXIT_TRANSFER)
        return march_boundary(s,obj,MARCH_DONE,m->source_pc,EXIT_RETURN_BOUNDARY);
    GuAreaTransfer *t=&shen_m2_transfer;
    if(t->owner!=(unsigned)obj || t->status!=3 || t->new_area!=area)return m1_release(s,BAD_INPUT);
    t->status=1;t->count++;t->old_area=area;t->new_area=area+1;t->old_q=g->route.q;t->pose=g->motion.pose;
#ifdef SHEN_QUEST_BACK
    extern void shen_back_suspend(void *);
    shen_back_suspend(obj);
#endif
    unsigned rec=FIELD(unsigned,obj,0x1428),base=g->config.game_base;
    for(unsigned i=0;i<3;i++)FIELD(float,rec,0x40+4*i)=x->arrival[i];
    FIELD(unsigned,rec,0x54)=x->yaw;FIELD(u8,obj,0x73f8)=area+1;
    ((void(*)(void *,unsigned))(base+0xb5d6c))(obj,0);t->status=2;
    ((void(*)(void *))(base+0x95ca0))(obj);t->status=3;
    if(!eligible(g,obj,1))return m1_release(s,g->reason);
    g->route.q=0;g->motion.remaining=0;g->root_delta=g->last_root=0;
    shen_m2_area2.sequence=g->route.sequence;
    shen_m2_area2.field534=shen_m2_area2.field535=255;shen_m2_area2.field54e=1800;
    shen_m2_area2.field550=(int)(short)(9000+1800*runtime_reset_factors[g->route.sequence&31u]);
    shen_m2_area2.post_state=1;
    g->config.cached_kind=0;g->config.target_x=x->arrival[0];g->config.target_z=x->arrival[2];m->target_y=x->arrival[1];
    m->script.running=0;m->exit_mode=m->local_pending=0;shen_m3_single_action=0;
    play(g,obj,g->motion.pose?1:30);stop_host(g,obj);g->phase=DONE;
    g->reason=area==4?M3_ENTRANCE_DONE:AREA2_RESET_PENDING;
#ifdef SHEN_FULL_QUEST
    /* Keep transferred pose/q/sequence. The original stage12 q0 script owns
     * approach and first choice; do not inject a final-area lab seed. */
    s->phase=M2_ROUTE_RESUME;
#else
    s->phase=area==4?M1_DONE:M2_ROUTE_RESUME;
#endif
    return s->phase;
}
static int march_action_tick(GuM1 *s,void *obj,const GuM1Sample *sample,const GuM1Observation *obs) {
    GuMarch *m=&shen_m3_march;GuQ3 *g=&s->gu;
    const GuClip *clip=clip_for_slot(g->expected);
    if(!clip || !obs || obs->slot!=g->expected)return m1_release(s,M1_BAD_CLOCK);
    MarchActionInput in;
    for(unsigned i=0;i<sizeof(in);i++)((volatile u8 *)&in)[i]=0;
    in.sub=m->sub;in.active=g->config.active;in.stage=march_stage(obj);in.sequence=g->route.sequence;
    in.clock.play_flags=obs->play_flags;in.clock.current=obs->frame*clip->source_ticks_per_frame;
    in.clock.increment=sample?sample->next_frame_increment*clip->source_ticks_per_frame:0;
    in.clock.end=clip->frames*clip->source_ticks_per_frame;
    in.clock.loop_start=clip->loop_start>=0?clip->loop_start*clip->source_ticks_per_frame:0;
    in.clock.suppress=sample?sample->suppress:0;
    m->action.q=g->route.q;
    MarchActionOutput out;
#ifdef SHEN_FORTRESS_BATTLE
    if(in.sub==2 || in.sub==8)fortress_action(&m->action,&in,&out);
    else
#endif
    shen_march_action(&m->action,&in,&out);
#ifdef SHEN_FORTRESS_BATTLE
    fortress_count_event(&in,out.services,g->config.game_base);
#endif
    g->motion.pose=m->action.pose;g->motion.flags=m->action.flags;g->motion.speed=m->action.speed;
    g->route.q=m->script.q=m->action.q;m->task419=m->action.task419;
    /* These are request counts. The opt-in final-area adapter above consumes
     * durability requests; march-only builds keep them pending. Counting a
     * map-effect request never implies that the effect was rendered. */
    if(out.services&1u)m->count_service_requests++;
    if(out.services&2u)m->effect_service_requests++;
    g->source_tick=in.clock.current;g->play_flags=in.clock.play_flags;
    stop_host(g,obj);
    for(int i=0;i<out.action.count;i++) {
        s->requests++;int ok=s->emit?s->emit(s->user,obj,&out.action.events[i]):-1;
        if(ok>0)s->accepted++;else if(ok==0)s->failed++;else s->unavailable++;
        if(!m1_guard(s,obj,1))return s->phase;
    }
    if(out.action.clip>=0){play(g,obj,out.action.clip);g->reason=CLIP;}
    if(out.action.released)return m1_release(s,BAD_INPUT);
    if(out.action.finished){g->motion.wake=1;play(g,obj,g->motion.pose?1:30);g->reason=ACTION_END;s->phase=M2_ROUTE_RESUME;m->completed++;}
    return s->phase;
}
static int march_resume(GuM1 *s,void *obj) {
    GuMarch *m=&shen_m3_march;GuQ3 *g=&s->gu;
    unsigned stage=march_stage(obj);
#ifdef SHEN_FORTRESS_BATTLE
    if(stage==12) {
        if(!fortress_gu_bind(g->config.game_base))return march_boundary(s,obj,MARCH_ERROR,m->source_pc,90);
        shen_fortress_state.last_q=g->route.q;
        if(shen_fortress_state.terminal)return march_boundary(s,obj,MARCH_DONE,m->source_pc,89);
    }
#endif
    if(m->owner && m->owner!=(unsigned)obj)return m1_release(s,WRONG_SCOPE);
    m->owner=(unsigned)obj;
    if(m->reaction_count!=shen_m2_reaction.finished) {
        /* Restart from preserved q; discard old request/ret2 continuation. */
        m->script.running=0;m->local_pending=0;
        if(m->exit_mode){m->exit_mode=0;}
        m->reaction_count=shen_m2_reaction.finished;
    }
    if(m->exit_mode)return march_exit(s,obj);
    if(!m->script.running || m->stage!=stage) {
#ifdef SHEN_HUNTER_SOURCES
        /* Original call0..4 executes opcode53 before the q/deep dispatch. */
        shen_ai_choose(obj,g->route.sequence);
#endif
        m->stage=stage;m->script.sequence=g->route.sequence;
        if(!shen_march_begin(&m->script,stage,g->route.q)) {
            unsigned area=FIELD(u8,obj,0x1054);
            if((area==2 && g->route.q==13) || ((area==3 || area==4) && g->route.q==8))return march_exit(s,obj);
            return m1_release(s,BAD_INPUT);
        }
    }
    m->active=1;shen_m3_single_action=0;
    for(unsigned attempt=0;attempt<MARCH_PROGRAM_COUNT;attempt++) {
        if(!m1_guard(s,obj,1))return s->phase;
        MarchInput in={g->config.active,g->motion.pose,g->distance};MarchOutput out;
        unsigned kind;
        if(m->local_pending) {
            m->local_pending=0;kind=MARCH_ACTION;
            out.kind=kind;out.source_pc=m->source_pc;out.main=3;out.sub=shen_march_local_choice(g->route.sequence);out.requested=g->config.active!=0;
        } else kind=shen_march_next(&m->script,&in,&out);
        g->route.q=m->script.q;g->route.sequence=m->script.sequence;m->source_pc=out.source_pc;
        if(kind==MARCH_TARGET) {
            const MarchPoint *p=0;
            if(m->script.target_kind==2 && m->script.target_table==1)
                for(unsigned i=0;i<MARCH_POINT_COUNT;i++)
                    if(march_points[i].stage==stage && march_points[i].point==m->script.target_point){p=march_points+i;break;}
            if(!p)return m1_release(s,BAD_INPUT);
            g->config.cached_kind=2;g->config.target_x=p->x;g->config.target_z=p->z;
            m->target_point=p->point;m->target_y=p->y;continue;
        }
        /* FU opcode4D (09AC1458) resolves the selected navigation target; it
         * does not run hunter priority/sensing. TARGET resolved the static
         * map point above, and m1_guard/eligible refresh distance at each VM
         * iteration. No additional mutation is needed for kind2/table1.
         * Other target kinds must supply their own resolver before reuse. */
        if(kind==MARCH_REFRESH)continue;
        if(kind==MARCH_DONE){s->phase=M2_ROUTE_RESUME;return s->phase;}
        if(kind==MARCH_ERROR)return m1_release(s,BAD_INPUT);
        if(kind==MARCH_LOCAL) {
            if(g->motion.pose==0){m->local_pending=1;out.main=0;out.sub=4;}
            else {out.main=3;out.sub=shen_march_local_choice(g->route.sequence);}
            out.requested=g->config.active!=0;kind=MARCH_ACTION;
        }
        if(kind!=MARCH_ACTION)return m1_release(s,BAD_INPUT);
        m->main=out.main;m->sub=out.sub;m->requests++;
        if(!out.requested){s->phase=M2_ROUTE_RESUME;return s->phase;}
        if(out.main==1 || (out.main==0 && (out.sub==1 || out.sub==2))) {
            shen_m3_single_action=1;g->pair.pose=g->motion.pose;g->config.low=g->motion.pose!=0;
            FuQ3Request req={1,out.main,out.sub,0};stop_host(g,obj);request_motion(g,obj,&req);
            s->phase=g->phase==RELEASED?M1_RELEASED:M1_ROUTE;return s->phase;
        }
        if(out.main==0 && (out.sub==3 || out.sub==4)) {
            for(unsigned i=0;i<sizeof(m->posture);i++)((volatile u8 *)&m->posture)[i]=0;
            m->posture.pose=g->motion.pose;m->posture.flags=g->motion.flags;m->posture.speed=g->motion.speed;
            g->motion.rate=0;s->phase=M3_POSTURE;return march_posture_tick(s,obj,1);
        }
        if(out.main==3 && out.sub==0) {
            for(unsigned i=0;i<sizeof(s->combo);i++)((volatile u8 *)&s->combo)[i]=0;
            struct Input combo;for(unsigned i=0;i<sizeof(combo);i++)((volatile u8 *)&combo)[i]=0;
            combo.owned=combo.alive=1;combo.stage=stage;
            shen_low_combo_step(&s->combo,&combo,&s->output);
            g->motion.rate=0;s->phase=M1_COMBO;m1_output(s,obj);return s->phase;
        }
        if(out.main==3 && (out.sub==1 || (out.sub>=3 && out.sub<=6)
#ifdef SHEN_FORTRESS_BATTLE
            || out.sub==2 || out.sub==8
#endif
        )) {
            for(unsigned i=0;i<sizeof(m->action);i++)((volatile u8 *)&m->action)[i]=0;
            m->action.flags=g->motion.flags;m->action.speed=g->motion.speed;m->action.task419=m->task419;
            g->motion.rate=0;s->phase=M3_ACTION;
            GuM1Observation obs={g->expected,1,0};return march_action_tick(s,obj,0,&obs);
        }
        return m1_release(s,BAD_INPUT);
    }
    return m1_release(s,BAD_INPUT);
}
