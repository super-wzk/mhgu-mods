/* M1 DEVELOPMENT entry: FU Fortress-area1 opening -> q3 movement.
 * Includes the compared rule cores unchanged. Not installed in a GU hook.
 * The caller owns update cadence, pre-advance animation delta and a one-update
 * loop-completion pulse. Their live GU producers are NOT implemented here.
 * FU loop completion clears playing for one update (08863A34..40), even though
 * playback loops; GU isMotionEnd alone cannot supply that FU signal.
 * Live integration warning: gu-clock-native-check.json establishes that GU
 * loops at the endpoint (with tolerance/remainder) and obj+500 is PRE-advance.
 * Do not wire GU bit2 / obj+500 directly into this FU-normalized contract.
 * No world XYZ/HP writes, global busy, async event queue or engine lifetime lock.
 */
#ifdef SHEN_HUNTER_SOURCES
#include "../stage-m4/gu_ai_input.h"
#endif
#include "gu_q3.c"
#include "../behavior-core/fu_low_combo.c"
enum { M1_OFF, M1_COMBO, M1_RESUME, M1_ROUTE, M1_DONE, M1_RELEASED };
#ifdef SHEN_AREA1_ROUTE
enum { M2_ROUTE_RESUME=6, M2_EXIT_NOT_CONNECTED=70 };
#include "../stage-m2/area1_adapter.c"
#ifdef SHEN_AREA1_EXIT
#include "../stage-m2/exit_adapter.c"
#ifdef SHEN_AREA2_TRANSFER
#include "../stage-m2/transfer_adapter.c"
#ifdef SHEN_AREA2_ENTRY
#include "../stage-m2/area2_adapter.c"
#endif
#endif
#endif
#endif
enum { M1_BAD_CLOCK=32, M1_BAD_CYCLE, M1_STALE_UPDATE };
#ifdef SHEN_ATTACK_LAB
/* Fixed-repeat PLAYER TEST ONLY. Not FU decision logic or native seconds. */
unsigned shen_lab_round,shen_lab_wait;
extern unsigned shen_lab_shells_live(void);
#endif
/* Return >0 accepted, 0 creation failed, <0 unavailable. Requests aren't hits.
 * A synchronous sink may change host life/ownership; recheck before continuing.
 * It must not reenter this controller. random_value is the legacy fixture
 * input; HUNTER_SOURCES draws a private FU stream at the source marker below. */
typedef int (*GuM1EventSink)(void *user,void *obj,const struct Event *event);
typedef struct { GuQ3Config route; GuM1EventSink emit; void *user; } GuM1Config;
typedef struct {
    u32 serial, suppress, cycle_completed;
    float next_frame_increment;
    int random_value;
} GuM1Sample;
/* Explicit FU-normalized observation. A future pose consumer must execute the
 * matching FuPosePlan; this interface alone does not synchronize GU bones.
 * Kept separate from GuM1Sample so existing debug entry ABI stays unchanged. */
typedef struct { u32 slot, play_flags; float frame; } GuM1Observation;
typedef struct {
    GuQ3 gu; /* first: share the existing GU service and observation adapter */
    struct State combo;
    struct Output output;
    u32 phase, updates, last_serial, have_serial, duplicates, opening_resumes;
    u32 requests, accepted, failed, unavailable, cycle_pulses;
    float sampled_frame, source_increment;
    GuM1EventSink emit;
    void *user;
} GuM1;
#ifdef SHEN_M2_REACTIONS
#include "../stage-m2/reaction_adapter.c"
#endif
static int m1_release(GuM1 *s,u32 reason) {
    release(&s->gu,reason);s->phase=M1_RELEASED;return s->phase;
}
static int m1_guard(GuM1 *s,void *obj,u32 motion) {
    if(eligible(&s->gu,obj,motion))return 1;
    s->phase=M1_RELEASED;return 0;
}
static void m1_output(GuM1 *s,void *obj) {
    struct Output *out=&s->output;
    for(int i=0;i<out->count;i++) {
        if(!m1_guard(s,obj,1))return;
        s->requests++;
        int status=s->emit?s->emit(s->user,obj,&out->events[i]):-1;
        if(status>0)s->accepted++;
        else if(status==0)s->failed++;
        else s->unavailable++;
        if(!m1_guard(s,obj,1))return;
    }
    if(out->clip>=0) {play(&s->gu,obj,(u32)out->clip);s->gu.reason=CLIP;}
    if(out->finished) {
        s->gu.motion.pose=s->combo.pose!=0;s->gu.motion.speed=s->combo.speed;
        s->gu.motion.wake=s->combo.think!=0;
        play(&s->gu,obj,1);s->gu.reason=ACTION_END;s->phase=M1_RESUME;
    }
}
#ifdef SHEN_INTRO
#include "../stage-m4/gu_intro.c"
#endif
#ifdef SHEN_MARCH_ROUTE
#include "../stage-m3a/gu_march.c"
#endif
#ifdef SHEN_FULL_QUEST
/* Packaged diagnostics only. Zero keeps the complete Area1 opening. */
volatile unsigned shen_test_start_area __attribute__((section(".data")))=0;
volatile unsigned shen_test_initial_hp __attribute__((section(".data")))=0;
volatile unsigned shen_test_red_legs __attribute__((section(".data")))=0;
#endif
#if defined(SHEN_FORTRESS_BATTLE) && !defined(SHEN_FULL_QUEST)
/* Initial input only, selected before launch by the independent Area5 lab.
 * Never overwrite the source sequence during a running quest. */
volatile unsigned shen_fortress_debug_sequence=1;
#endif
int shen_gu_m1_begin(GuM1 *s,void *obj,const GuM1Config *config) {
#ifdef SHEN_MARCH_ROUTE
    shen_m3_reset();
#endif
#ifdef SHEN_M2_REACTIONS
    shen_m2_reaction_reset();
#endif
#ifdef SHEN_AREA1_EXIT
    exit_reset((u32)obj);
#endif
    for(u32 i=0;i<sizeof(*s);i++)((volatile u8 *)s)[i]=0;
    s->gu.owner=(u32)obj;s->gu.config=config->route;s->gu.config.low=1;
    s->emit=config->emit;s->user=config->user;
    if(!(config->route.scale_z>0) || !__builtin_isfinite(config->route.scale_z)
       || !__builtin_isfinite(config->route.target_x)
       || !__builtin_isfinite(config->route.target_z))return m1_release(s,BAD_INPUT);
    if(!m1_guard(s,obj,0))return s->phase;
#ifdef SHEN_HUNTER_SOURCES
    shen_ai_reset((unsigned)obj);
#endif
#ifdef SHEN_FULL_QUEST
    if(shen_test_start_area==3 || shen_test_start_area==5) {
        if(FIELD(u8,obj,0x1054)!=shen_test_start_area)return m1_release(s,BAD_INPUT);
        s->gu.route.q=0;s->gu.motion.speed=1;s->gu.motion.pose=1;
        s->gu.route.sequence=shen_test_start_area==5?18u:1u;s->phase=M2_ROUTE_RESUME;
        if(shen_test_initial_hp) {
            unsigned rec=FIELD(unsigned,obj,0x1428);
            FIELD(int,rec,0x370)=(int)shen_test_initial_hp;
        }
        stop_host(&s->gu,obj);play(&s->gu,obj,1);
        s->gu.reason=BEGIN;return s->phase;
    }
#endif
#if defined(SHEN_FORTRESS_BATTLE) && !defined(SHEN_FULL_QUEST)
    s->gu.route.q=0;s->gu.motion.speed=1;s->gu.motion.pose=1;
    s->gu.route.sequence=shen_fortress_debug_sequence&65535u;
    s->phase=M2_ROUTE_RESUME;stop_host(&s->gu,obj);play(&s->gu,obj,1);
    s->gu.reason=BEGIN;return s->phase;
#endif
 #ifdef SHEN_INTRO
    shen_intro_music_stop(0,3);
    for(u32 i=0;i<sizeof(shen_intro_music);i++)((u8 *)&shen_intro_music)[i]=0;
    for(u32 i=0;i<sizeof(shen_intro);i++)((u8 *)&shen_intro)[i]=0;
    shen_intro.owner=(u32)obj;
    shen_intro_scene.loss_reason=shen_intro_scene.loss_update=shen_intro_scene.loss_caller=0;
    s->gu.route.q=0;s->gu.motion.speed=1;s->gu.motion.pose=1;
    s->phase=M1_INTRO;stop_host(&s->gu,obj);play(&s->gu,obj,1);
    s->gu.reason=BEGIN;return s->phase;
 #endif
    FuOpening opening;shen_opening_select(s->gu.config.active,0,&opening);
    s->gu.route.q=opening.q;s->gu.motion.speed=1;s->gu.motion.pose=1;
    s->phase=M1_COMBO;
#ifdef SHEN_ATTACK_LAB
    shen_lab_round++;shen_lab_wait=0;
#endif
    struct Input in;
    for(u32 n=0;n<sizeof(in);n++)((volatile u8 *)&in)[n]=0;
    in.owned=in.alive=1;in.stage=14;
    shen_low_combo_step(&s->combo,&in,&s->output);
    stop_host(&s->gu,obj);m1_output(s,obj);s->gu.reason=BEGIN;
    return s->phase;
}
/* Called before advancing the CURRENT animation. New clips start at 0; caller
 * must not apply the old clip's increment after a play() in this call.
 * serial identifies a logic update, not a video frame. Duplicate delivery is
 * ignored after the life guard; serial wrap is allowed with unsigned +1.
 * Animation pause means increment=0; logic pause means don't issue a new serial.
 * cycle_completed describes the PREVIOUS advance, not current>=end. */
static int m1_tick(GuM1 *s,void *obj,const GuM1Sample *sample,const GuM1Observation *observation,const GuQ3Observation *route_observation) {
    if(s->phase==M1_OFF || s->phase==M1_DONE || s->phase==M1_RELEASED)return s->phase;
    if(!m1_guard(s,obj,1))return s->phase;
    if(s->have_serial) {
        if(sample->serial==s->last_serial){s->duplicates++;return s->phase;}
        if(sample->serial!=s->last_serial+1u)return m1_release(s,M1_STALE_UPDATE);
    }
    if(!__builtin_isfinite(sample->next_frame_increment) || sample->next_frame_increment<0)
        return m1_release(s,M1_BAD_CLOCK);
    s->have_serial=1;s->last_serial=sample->serial;s->updates++;
    s->output.clip=-1;s->output.count=s->output.finished=s->output.released=0;
#ifdef SHEN_HUNTER_SOURCES
    /* Feed owned FU action identities, never GU's category numbers. Source
     * action5 death is handled before this point by the native life guard. */
    unsigned ai_main=0;
#ifdef SHEN_INTRO
    if(s->phase==M1_INTRO)ai_main=6;
    else
#endif
    if(s->phase==M1_COMBO)ai_main=3;
#ifdef SHEN_M2_REACTIONS
    else if(s->phase==M2_REACTION)ai_main=4;
#endif
#ifdef SHEN_MARCH_ROUTE
    else if(s->phase==M3_POSTURE || s->phase==M3_ACTION) {
        ai_main=shen_m3_march.main;
    }
#endif
    else if(s->phase==M1_ROUTE && s->gu.phase!=EXIT_IDLE) {
        ai_main=1;
    }
    /* cached_kind is FU navigation506. The AI adapter owns distinct4B9. */
    shen_ai_update(s->gu.config.game_base,obj,s->gu.config.cached_kind,ai_main);
#endif
#ifdef SHEN_M2_REACTIONS
    if(reaction_tick(s,obj,observation)) {
#ifdef SHEN_INTRO
        if(shen_intro.owner==(u32)obj && !shen_intro.completed)intro_cancel(&s->gu,obj);
#endif
        return s->phase;
    }
#endif
#ifdef SHEN_INTRO
    if(s->phase==M1_INTRO)return intro_tick(s,obj,sample,observation,route_observation);
#endif
#ifdef SHEN_MARCH_ROUTE
    if(s->phase==M3_ACTION)return march_action_tick(s,obj,sample,observation);
    if(s->phase==M3_POSTURE)
        return march_posture_tick(s,obj,observation?observation->play_flags:1u);
    if(s->phase==M1_RESUME && shen_m3_march.active) {
        shen_m3_march.completed++;s->phase=M2_ROUTE_RESUME;
        return s->phase;
    }
#endif
#ifdef SHEN_AREA1_ROUTE
    if(s->phase==M2_ROUTE_RESUME) {
#ifdef SHEN_FORTRESS_BATTLE
        if(FIELD(u8,obj,0x1054)==5)return march_resume(s,obj);
#endif
#ifdef SHEN_MARCH_ROUTE
        if(FIELD(u8,obj,0x1054)==3 || FIELD(u8,obj,0x1054)==4)return march_resume(s,obj);
#endif
#ifdef SHEN_AREA2_ENTRY
        if(FIELD(u8,obj,0x1054)==2) {
#ifdef SHEN_MARCH_ROUTE
            if(s->gu.route.q!=0 || shen_m3_march.active)return march_resume(s,obj);
#endif
            int next=shen_gu_area2_resume(&s->gu,obj);
            s->phase=next==RELEASED?M1_RELEASED:next==DONE?M1_DONE:M1_ROUTE;
            return s->phase;
        }
#endif
        u32 q=s->gu.route.q;
        if(q==5) {
#ifdef SHEN_AREA1_EXIT
            int next=shen_gu_exit_resume(&s->gu,obj);
#ifdef SHEN_AREA2_TRANSFER
            if(next==DONE && s->gu.reason==EXIT_TRANSFER_PENDING)
                next=shen_gu_transfer_arrival(&s->gu,obj);
#endif
            s->phase=next==RELEASED?M1_RELEASED:next==DONE?M1_DONE:M1_ROUTE;
#ifdef SHEN_AREA2_ENTRY
            if(next==DONE && s->gu.reason==AREA2_RESET_PENDING)s->phase=M2_ROUTE_RESUME;
#endif
            return s->phase;
#else
            /* Deliberate development boundary. Never substitute P4 distance
             * for original call_spot/end.route or falsely report a transfer. */
            stop_host(&s->gu,obj);s->gu.reason=M2_EXIT_NOT_CONNECTED;
            s->phase=M1_DONE;return s->phase;
#endif
        }
        int next=shen_gu_area1_resume(&s->gu,obj,q);
        s->phase=next==RELEASED?M1_RELEASED:next==DONE?M2_ROUTE_RESUME:M1_ROUTE;
        return s->phase;
    }
#endif
    if(s->phase==M1_ROUTE) {
        int result=route_observation?shen_gu_q3_tick_observed(&s->gu,obj,sample->suppress,route_observation):shen_gu_q3_tick(&s->gu,obj,sample->suppress);
        if(result==DONE)s->phase=
#ifdef SHEN_AREA1_ROUTE
            M2_ROUTE_RESUME;
#else
            M1_DONE;
#endif
        else if(result==RELEASED)s->phase=M1_RELEASED;
        return s->phase;
    }
    if(s->phase==M1_RESUME) {
#ifdef SHEN_ATTACK_LAB
        stop_host(&s->gu,obj);
        if(shen_lab_wait<300u){shen_lab_wait++;return s->phase;}
        if(shen_lab_shells_live())return s->phase;
        for(u32 n=0;n<sizeof(s->combo);n++)((volatile u8 *)&s->combo)[n]=0;
        struct Input in;
        for(u32 n=0;n<sizeof(in);n++)((volatile u8 *)&in)[n]=0;
        in.owned=in.alive=1;in.stage=14;
        shen_low_combo_step(&s->combo,&in,&s->output);
        s->phase=M1_COMBO;shen_lab_round++;shen_lab_wait=0;
        m1_output(s,obj);return s->phase;
#else
        FuScriptControl vm={0};vm.wake=s->gu.motion.wake;
        if(!shen_script_tick_begin(&vm))return s->phase;
#ifndef SHEN_AREA1_ROUTE
        GuQ3Config cfg=s->gu.config;cfg.low=s->combo.pose!=0;
#endif
        s->opening_resumes++;
        int result=
#ifdef SHEN_AREA1_ROUTE
            shen_gu_area1_resume(&s->gu,obj,3);
#else
            shen_gu_q3_begin(&s->gu,obj,&cfg);
#endif
        shen_script_tick_end(&vm);s->combo.think=vm.wake;
        s->phase=result==DONE?
#ifdef SHEN_AREA1_ROUTE
            M2_ROUTE_RESUME:
#else
            M1_DONE:
#endif
            result==RELEASED?M1_RELEASED:M1_ROUTE;
        return s->phase;
#endif
    }
    const GuClip *clip=clip_for_slot(s->gu.expected);
    float frame=observation?observation->frame:FIELD(float,obj,0x500);
    if(!clip || !(frame>=0 && frame<=clip->frames))return m1_release(s,FRAME_REWIND);
    if(observation && (observation->slot!=s->gu.expected
       || observation->play_flags>3u
       || ((observation->play_flags&2u)!=0)!=(clip->loop_start>=0)
       || (clip->loop_start>=0 && ((observation->play_flags&1u)==0)!=(sample->cycle_completed!=0))))
        return m1_release(s,M1_BAD_CLOCK);
    /* Exact FU wrap position is an explicit bridge contract. Reject a stray
     * rewind; do not silently interpret every backward frame as a valid cycle. */
    if(sample->cycle_completed && (clip->loop_start<0 || frame!=(float)clip->loop_start))
        return m1_release(s,M1_BAD_CYCLE);
    if(frame<s->gu.last_frame && !sample->cycle_completed)return m1_release(s,FRAME_REWIND);
    u32 ended=observation?!(observation->play_flags&1u):((int(*)(void *))(s->gu.config.game_base+0xb0a84))(obj)!=0;
    struct Input in;
    for(u32 n=0;n<sizeof(in);n++)((volatile u8 *)&in)[n]=0;
    in.owned=in.alive=1;in.stage=14;
#ifdef SHEN_MARCH_ROUTE
    in.stage=march_stage(obj);
#endif
    in.play_flags=(clip->loop_start>=0?2u:0u)|(clip->loop_start>=0?(sample->cycle_completed?0u:1u):(ended?0u:1u));
    in.current=frame*clip->source_ticks_per_frame;
    in.increment=sample->next_frame_increment*clip->source_ticks_per_frame;
    if(!__builtin_isfinite(in.increment) || !__builtin_isfinite(in.current+in.increment))
        return m1_release(s,M1_BAD_CLOCK);
    in.end=clip->frames*clip->source_ticks_per_frame;
    in.loop_start=clip->loop_start>=0?clip->loop_start*clip->source_ticks_per_frame:0;
    in.suppress=sample->suppress;in.random_value=sample->random_value;
#ifdef SHEN_HUNTER_SOURCES
    /* Draw at the source marker only; pause, duplicate serials, other clips
     * and suppressed markers must not advance this private stream. */
    if(s->combo.substate==2 && shen_marker(&in,4.f))
        in.random_value=(int)shen_ai_random(obj);
#endif
    s->sampled_frame=frame;s->source_increment=in.increment;
    s->gu.source_tick=in.current;s->gu.play_flags=in.play_flags;s->gu.last_frame=frame;
    s->cycle_pulses+=sample->cycle_completed!=0;
    stop_host(&s->gu,obj);
    shen_low_combo_step(&s->combo,&in,&s->output);
    m1_output(s,obj);
    return s->phase;
}

/* Legacy development fixture entry: retains the existing +500/end contract. */
int shen_gu_m1_tick(GuM1 *s,void *obj,const GuM1Sample *sample) {
    return m1_tick(s,obj,sample,0,0);
}
/* Combo path takes the separately maintained FU clock, without overwriting
 * the host's +500 or interpreting GU completion as FU completion. Route phase
 * still uses the existing q3 input path; live route synchronization is pending.
 * Ownership/HP/serial checks precede consumption of this observation. */
int shen_gu_m1_tick_observed(GuM1 *s,void *obj,const GuM1Sample *sample,const GuM1Observation *observation) {
    return m1_tick(s,obj,sample,observation,0);
}

/* Both controller phases now have an explicit observation contract. */
int shen_gu_m1_tick_motion(GuM1 *s,void *obj,const GuM1Sample *sample,
    const GuM1Observation *combo,const GuQ3Observation *route) {
    return m1_tick(s,obj,sample,combo,route);
}
