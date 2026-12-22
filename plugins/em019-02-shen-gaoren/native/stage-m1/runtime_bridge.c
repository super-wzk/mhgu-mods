#include "shen_scope.h"
/* M1 hook candidate, ARM AAPCS/softfp. No patching or installation here.
 * Include this file to obtain the ABI, or allocate runtime_size() bytes aligned
 * to 4 and use the declarations below. Initialize ONCE on zeroed storage.
 * All calls, sink delivery and log draining are serialized on the main thread.
 * Sink must not reenter, destroy/free owner, or retain Event's borrowed pointer.
 * It may report failure or change HP/native state; the existing driver rechecks.
 *
 * Hook glue:
 *   82550 think: pass the original slot253 callback (not the patched callsite).
 *   DC3900 action: pass a callable displaced-prologue trampoline as original.
 *   ONLY 71DBC: replace its BL 951168 with runtime_motion(ctx,obj); retain the
 *     wrapper, orientation, copy-in/out, collision and all other 951168 callers.
 *   Before native destruction: runtime_destroy(ctx,obj), then original destroy.
 *   resetowner is the same no-dereference lifetime reset for quest teardown.
 * Released owners stay latched until that observation. Never reset every tick.
 *
 * The quest owns placement at the FIXED DEBUG start (-300,-2.5,5200), yaw 8000.
 * The ordinary module never writes XYZ, yaw on entry, HP or size. The separate
 * SHEN_ATTACK_LAB build sets entry yaw once, for its fixed debug firing lane.
 * Geometry is a rigid
 * P1->P2 transform, not a claim about a verified original spawn. Read size only.
 * DEBUG_FIXED_FU_INCREMENT is per accepted host action update, NOT video frames,
 * seconds or verified FU speed. obj+1C is a pause gate, not a FU time conversion.
 */
#include "gu_m1_driver.c"
#include "runtime_geometry.h"
#ifdef SHEN_FOOT_ATTACKS
#include "../stage-m3a/body_attack_runtime.h"
#endif

enum { RUNTIME_ABI=2, DEBUG_FIXED_FU_INCREMENT=1, RUNTIME_RING=64 };
enum { RT_EMPTY, RT_RESERVED, RT_RUNNING, RT_RELEASED, RT_WAITING };
enum { LOG_START=1, LOG_LOGIC, LOG_MOTION, LOG_INTERRUPT, LOG_DESTROY, LOG_WAIT };
enum { RT_CLOCK=64, RT_NO_SINK, RT_DESTROYED, RT_QUEST_END };
typedef int (*RuntimeThink)(void *obj);
typedef void (*RuntimeAction)(void *obj);
typedef struct {
    u32 abi, game_base;
    GuM1EventSink emit;
    void *user;
    u32 debug_clock;
    float debug_fu_increment;
    u32 cached_kind;
} RuntimeConfig;
/* token identifies an actual host action update, including repeated delivery.
 * Gaps after pauses are allowed; the driver's serial counts accepted updates.
 * suppress/RNG are explicit main-thread inputs, never sampled from video. */
/* ABI2: start_ready is an explicit DEBUG arrival gate supplied by main thread
 * (e.g. player has reached area5). It is read ONLY before the first start.
 * Owner is busy while waiting; later player movement never selects/restarts AI. */
typedef struct { u32 token, suppress; int random_value; u32 start_ready; } RuntimeInput;
typedef struct {
    u32 sequence, type, result, owner, generation, token, serial;
    u32 phase, q, slot, reason, clock_flags, starts, requests, accepted;
    u32 debug_clock, start_ready, host_action;
    int hp;
    float source_tick, debug_increment, host_dt, target[3];
    float physical[3], model[3], scale[3], local_delta[3], world_delta[3];
} RuntimeLog;
typedef struct {
    GuM1Driver driver; /* first, for existing offline inspection tools */
    RuntimeConfig config;
    u32 initialized, owner, life, generation, next_serial, token, have_token;
    u32 saved_root_option, saved_correction_option;
    u32 wait_pose_pending, start_ready;
    u32 log_head, log_count, log_sequence, log_dropped;
    RuntimeLog logs[RUNTIME_RING];
} GuM1Runtime;
#ifdef SHEN_M2_REACTIONS
extern unsigned char *shen_module_runtime;
int shen_m2_reaction_dispatch(void *obj,unsigned kind) {
    GuM1Runtime *r=(GuM1Runtime *)shen_module_runtime;
    if(r->owner!=(u32)obj || r->life!=RT_RUNNING || !obj)return 0;
    if(!shen_sdk_identity(obj))return 0;
    unsigned area=FIELD(u8,obj,0x1054);
    #ifdef SHEN_FULL_QUEST
    if(area<1 || area>5)return 0;
#elif defined(SHEN_FORTRESS_BATTLE)
    if(area!=5)return 0;
#elif defined(SHEN_MARCH_ROUTE)
    if(area<1 || area>4)return 0;
#else
    if(area!=1 && area!=2)return 0;
#endif
    u32 q=FIELD(u32,r->config.game_base+0x1838d28,0);q=q?FIELD(u32,q,0):0;
    if(!q || FIELD(u32,q,0xe0)!=SHEN_QUEST_ID)return 0;
    return reaction_dispatch(&r->driver.control,obj,kind);
}
#endif

/* Machine-readable ABI descriptor, decoded from the ELF by runtime_build.py.
 * sizeof/offsetof come from the ARM compiler, never from Python host pointers. */
#define RT_OFF(t,f) __builtin_offsetof(t,f)
const u32 shen_m1_runtime_layout[] = {
    RUNTIME_ABI,sizeof(GuM1Runtime),sizeof(RuntimeConfig),sizeof(RuntimeInput),sizeof(RuntimeLog),
    sizeof(GuM1Driver),sizeof(struct Event),RUNTIME_RING,
    RT_OFF(GuM1Runtime,driver),RT_OFF(GuM1Runtime,config),RT_OFF(GuM1Runtime,owner),
    RT_OFF(GuM1Runtime,life),RT_OFF(GuM1Runtime,generation),RT_OFF(GuM1Runtime,logs),
    RT_OFF(RuntimeConfig,abi),RT_OFF(RuntimeConfig,game_base),RT_OFF(RuntimeConfig,emit),
    RT_OFF(RuntimeConfig,user),RT_OFF(RuntimeConfig,debug_clock),
    RT_OFF(RuntimeConfig,debug_fu_increment),RT_OFF(RuntimeConfig,cached_kind),
    RT_OFF(RuntimeInput,token),RT_OFF(RuntimeInput,suppress),RT_OFF(RuntimeInput,random_value),
    RT_OFF(RuntimeInput,start_ready),
    RT_OFF(RuntimeLog,sequence),RT_OFF(RuntimeLog,type),RT_OFF(RuntimeLog,result),
    RT_OFF(RuntimeLog,owner),RT_OFF(RuntimeLog,generation),RT_OFF(RuntimeLog,token),
    RT_OFF(RuntimeLog,serial),RT_OFF(RuntimeLog,phase),RT_OFF(RuntimeLog,q),RT_OFF(RuntimeLog,slot),
    RT_OFF(RuntimeLog,reason),RT_OFF(RuntimeLog,clock_flags),RT_OFF(RuntimeLog,starts),
    RT_OFF(RuntimeLog,requests),RT_OFF(RuntimeLog,accepted),RT_OFF(RuntimeLog,debug_clock),
    RT_OFF(RuntimeLog,start_ready),
    RT_OFF(RuntimeLog,host_action),RT_OFF(RuntimeLog,hp),RT_OFF(RuntimeLog,source_tick),
    RT_OFF(RuntimeLog,debug_increment),RT_OFF(RuntimeLog,host_dt),RT_OFF(RuntimeLog,target),
    RT_OFF(RuntimeLog,physical),RT_OFF(RuntimeLog,model),RT_OFF(RuntimeLog,scale),
    RT_OFF(RuntimeLog,local_delta),RT_OFF(RuntimeLog,world_delta),
    RT_OFF(struct Event,kind),RT_OFF(struct Event,variant),
    RT_OFF(struct Event,angle90),RT_OFF(struct Event,yaw_offset)
};

static void rt_zero(void *p,u32 size) {
    for(u32 i=0;i<size;i++)((volatile u8 *)p)[i]=0;
}
static void rt_copy(void *dst,const void *src,u32 size) {
    for(u32 i=0;i<size;i++)((volatile u8 *)dst)[i]=((const volatile u8 *)src)[i];
}
u32 shen_m1_runtime_size(void) {return sizeof(GuM1Runtime);}
u32 shen_m1_runtime_log_size(void) {return sizeof(RuntimeLog);}

/* Rotation about Y plus translation only; source chord length is preserved. */
void shen_m1_runtime_transform(const float *source,float *out) {
#ifdef SHEN_AREA1_ROUTE
#if defined(SHEN_AREA2_TRANSFER) || defined(SHEN_SDK_STAGE_COORDS)
    for(u32 i=0;i<3;i++)out[i]=source[i];
    out[0]-=RUNTIME_AREA1_ORIGIN_X;out[1]-=RUNTIME_AREA1_ORIGIN_Y;out[2]-=RUNTIME_AREA1_ORIGIN_Z;
#else
    /* SOURCE-SPACE development only, not an installed map transform. */
    for(u32 i=0;i<3;i++)out[i]=source[i];
#endif
#else
    float dx=RUNTIME_P2_X-RUNTIME_P1_X,dz=RUNTIME_P2_Z-RUNTIME_P1_Z;
    float chord=length(dx,dz),c=-dz/chord,s=dx/chord;
    float x=source[0]-RUNTIME_P1_X,z=source[2]-RUNTIME_P1_Z;
    out[0]=-300.f+c*x+s*z;
    out[1]=-2.5f+source[1]-RUNTIME_P1_Y;
    out[2]=5200.f-s*x+c*z;
#endif
}
/* out: debug start XYZ, target XYZ. Quest setup consumes this; no entity writes. */
void shen_m1_runtime_debug_route(float *out) {
#ifdef SHEN_AREA1_ROUTE
    /* Existing quest1218 static record; full spawn chain remains unconfirmed. */
    out[0]=8276.f;out[1]=-266.f;out[2]=9171.f;
#if defined(SHEN_AREA2_TRANSFER) || defined(SHEN_SDK_STAGE_COORDS)
    out[0]-=RUNTIME_AREA1_ORIGIN_X;out[1]-=RUNTIME_AREA1_ORIGIN_Y;out[2]-=RUNTIME_AREA1_ORIGIN_Z;
#endif
    out[3]=RUNTIME_P2_X;out[4]=RUNTIME_P2_Y;out[5]=RUNTIME_P2_Z;
#else
    out[0]=out[3]=-300.f;out[1]=out[4]=-2.5f;out[2]=5200.f;
    out[5]=5200.f-length(RUNTIME_P2_X-RUNTIME_P1_X,RUNTIME_P2_Z-RUNTIME_P1_Z);
#endif
}
#ifndef SHEN_DISABLE_HOT_TRACE
static void rt_log(GuM1Runtime *r,void *obj,u32 type,u32 result) {
    RuntimeLog *l=&r->logs[r->log_head];rt_zero(l,sizeof(*l));
    GuM1Driver *d=&r->driver;
#ifdef SHEN_MARCH_ROUTE
    if(type!=LOG_MOTION)shen_m3_record(&d->control,obj,d->serial,d->clock.current,d->increment);
#endif
    l->sequence=++r->log_sequence;l->type=type;l->result=result;
    l->owner=r->owner;l->generation=r->generation;l->token=r->token;
    l->serial=d->serial;l->phase=d->control.phase;l->q=d->control.gu.route.q;
    l->slot=d->slot;l->reason=d->control.gu.reason;l->clock_flags=d->clock.flags;
    l->starts=d->control.gu.starts;l->requests=d->control.requests;
    l->accepted=d->control.accepted;l->source_tick=d->clock.current;
    l->debug_clock=r->config.debug_clock;l->start_ready=r->start_ready;
    l->debug_increment=r->config.debug_fu_increment;
    float route[6];shen_m1_runtime_debug_route(route);
    for(u32 i=0;i<3;i++) {
        l->target[i]=route[i+3];
#ifdef SHEN_AREA1_ROUTE
        if(r->life==RT_RUNNING) {
            if(i==0)l->target[i]=d->control.gu.config.target_x;
            if(i==1)l->target[i]=
#ifdef SHEN_AREA2_TRANSFER
                shen_m2_transfer.status==3?RUNTIME_ARRIVAL_Y:
#endif
                RUNTIME_P2_Y;
            if(i==2)l->target[i]=d->control.gu.config.target_z;
#ifdef SHEN_MARCH_ROUTE
            if(i==1 && shen_m3_march.active)l->target[i]=shen_m3_march.target_y;
#endif
        }
#endif
        if(type==LOG_MOTION && result==DRIVER_MOVED) {
            l->local_delta[i]=d->receipt.local_delta[i];
            l->world_delta[i]=d->receipt.world_delta[i];
        }
    }
    if(obj) {
        u32 rec=FIELD(u32,obj,0x1428);
        l->host_dt=FIELD(float,obj,0x1c);l->host_action=FIELD(u16,obj,0x73e0);
        l->hp=rec?FIELD(int,rec,0x370):0;
        for(u32 i=0;i<3;i++) {
            l->physical[i]=rec?FIELD(float,rec,0x40+4*i):0;
            l->model[i]=FIELD(float,obj,0x40+4*i);
            l->scale[i]=FIELD(float,obj,0x60+4*i);
        }
    }
    r->log_head=(r->log_head+1u)%RUNTIME_RING;
    if(r->log_count<RUNTIME_RING)r->log_count++;else r->log_dropped++;
}
#else
#define rt_log(r,obj,type,result) ((void)0)
#endif
u32 shen_m1_runtime_log_pop(GuM1Runtime *r,RuntimeLog *out,u32 capacity) {
    u32 n=r->log_count<capacity?r->log_count:capacity;
    for(u32 i=0;i<n;i++) {
        const volatile u8 *src=(const volatile u8 *)&r->logs[(r->log_head+RUNTIME_RING-r->log_count+i)%RUNTIME_RING];
        volatile u8 *dst=(volatile u8 *)(out+i);
        for(u32 j=0;j<sizeof(*out);j++)dst[j]=src[j];
    }
    r->log_count-=n;return n;
}
u32 shen_m1_runtime_log_dropped(const GuM1Runtime *r) {return r->log_dropped;}

int shen_m1_runtime_init(GuM1Runtime *r,const RuntimeConfig *config) {
    if(r->initialized || config->abi!=RUNTIME_ABI || !config->game_base
       || config->debug_clock!=DEBUG_FIXED_FU_INCREMENT
       || !__builtin_isfinite(config->debug_fu_increment)
       || !(config->debug_fu_increment>0))return 0;
    rt_zero(r,sizeof(*r));r->config=*config;r->initialized=1;return 1;
}
static void rt_release(GuM1Runtime *r,void *obj,u32 reason) {
    if(shen_feedback.owner==(unsigned)obj) {
        shen_feedback.owner=0;shen_feedback.remaining=0;
    }
#ifdef SHEN_INTRO
    intro_cancel(&r->driver.control.gu,obj);
#endif
#ifdef SHEN_FOOT_ATTACKS
    shen_foot_release(obj,reason);
#endif
    if(r->life==RT_RELEASED)return;
#if defined(SHEN_BACK_LAB) || defined(SHEN_QUEST_BACK)
    extern void shen_back_release(void *);
    shen_back_release(obj);
#endif
#ifdef SHEN_BODY_PORT
    extern void shen_body_resource_release(void *);
    shen_body_resource_release(obj);
#endif
    /* Restore only bits owned by this adapter, only if native code has not
     * changed the clip. Do not overwrite a native interrupt's new options. */
    if((r->life==RT_RUNNING || r->life==RT_WAITING)
       && FIELD(u16,obj,0x4b4)==r->driver.control.gu.expected) {
        FIELD(u32,obj,0x4bc)=(FIELD(u32,obj,0x4bc)&~1u)|r->saved_root_option;
        FIELD(u32,obj,0x13c0)=(FIELD(u32,obj,0x13c0)&~2u)|r->saved_correction_option;
    }
    driver_release(&r->driver,reason);r->life=RT_RELEASED;
    rt_log(r,obj,LOG_INTERRUPT,DRIVER_RELEASED);
}
#ifdef SHEN_FULL_QUEST
/* Used only at GU's final-fort time-expiry branch. Other quests retain GU's
 * displaced mov r0,#1. FU11224 opcode42 calls09AC89F0: active species55 must
 * have current HP <= trunc(maxHP/2); no damage-total or GU phase substitute. */
unsigned shen_m1_runtime_timeout(GuM1Runtime *r,void *quest) {
    if(!quest || FIELD(u32,quest,0xe0)!=SHEN_QUEST_ID)return 1;
    void *obj=(void *)r->owner;
    if(!obj || !shen_sdk_identity(obj))return 0;
    u32 rec=FIELD(u32,obj,0x1428);
    if(!rec)return 0;
    int hp=FIELD(int,rec,0x370),max=FIELD(int,rec,0x374);
    return hp>0 && max>0 && hp<=max/2;
}
/* Called before effects/body/action work. Native queries keep their GU enums;
 * a dead owner remains on its separately owned death/corpse lifecycle. */
int shen_m1_runtime_quest_end(GuM1Runtime *r,void *obj) {
    if(!obj || r->owner!=(u32)obj || !shen_sdk_identity(obj))return 0;
    u32 rec=FIELD(u32,obj,0x1428);
    if(!rec || FIELD(int,rec,0x370)<=0)return 0;
    u32 q=FIELD(u32,r->config.game_base+0x1838d28,0);
    q=q?FIELD(u32,q,0):0;
    if(!q || FIELD(u32,q,0xe0)!=SHEN_QUEST_ID)return 0;
    unsigned (*query)(void *,unsigned,unsigned)=(void *)(r->config.game_base+0x3a5ed0);
    if(!query((void *)q,1,1) && !query((void *)q,0,1))return 0;
    if(r->life!=RT_RELEASED) {
        rt_release(r,obj,RT_QUEST_END);
        extern void shen_module_death_retire(void *);
        shen_module_death_retire(obj);
    }
    return 1;
}
#endif
/* Explicit sink binding may arm an empty context. Removing/replacing a sink
 * during ownership releases it and does not silently restart the same owner. */
void shen_m1_runtime_bind_sink(GuM1Runtime *r,GuM1EventSink emit,void *user) {
    if(r->owner && r->life!=RT_RELEASED && (emit!=r->config.emit || user!=r->config.user))
        rt_release(r,(void *)r->owner,RT_NO_SINK);
    r->config.emit=emit;r->config.user=user;
}
static int rt_scope(GuM1Runtime *r,void *obj) {
    if(!r->initialized || !obj)return 0;
    /* Reject unrelated objects before reading any em019-specific offsets. */
    if(!shen_sdk_identity(obj))return 0;
#if defined(SHEN_FORTRESS_BATTLE) && !defined(SHEN_FULL_QUEST)
    if(FIELD(u8,obj,0x1054)!=5)return 0;
#elif defined(SHEN_BACK_LAB) || defined(SHEN_BOMB_LAB)
    if(FIELD(u8,obj,0x1054)!=2)return 0;
#elif defined(SHEN_AREA2_TRANSFER)
    /* Area2 may only continue the already-owned transferred entity. */
#ifdef SHEN_FULL_QUEST
    if(FIELD(u8,obj,0x1054)!=(shen_test_start_area?shen_test_start_area:1u))return 0;
#else
    if(FIELD(u8,obj,0x1054)!=1)return 0;
#endif
#endif
    GuQ3 probe;rt_zero(&probe,sizeof(probe));
    probe.owner=(u32)obj;probe.config.game_base=r->config.game_base;probe.config.active=1;
    return eligible(&probe,obj,0);
}
static int rt_owned(GuM1Runtime *r,void *obj,u32 claim) {
    if(r->owner) {
        if(r->owner!=(u32)obj || r->life==RT_RELEASED)return 0;
        if(!r->config.emit) {rt_release(r,obj,RT_NO_SINK);return 0;}
        if(!m1_guard(&r->driver.control,obj,r->life==RT_RUNNING || r->life==RT_WAITING)) {
            rt_release(r,obj,r->driver.control.gu.reason);return 0;
        }
        return 1;
    }
    if(!claim || !r->config.emit || !rt_scope(r,obj))return 0;
    float dt=FIELD(float,obj,0x1c);
    if(!__builtin_isfinite(dt) || !(dt>0))return 0;
    r->owner=(u32)obj;r->life=RT_RESERVED;r->generation++;
#ifdef SHEN_FULL_QUEST
    /* Scope/living-owner checks above precede this one-time assignment.
     * Waiting, route transfers, hit recovery and released owners never
     * re-enter this branch. Native destruction permits a fresh quest owner.
     * Diagnostic current-HP overrides still run once at controller begin. */
    #include "../stage-m4/combat_tuning.h"
    u32 hp_record=FIELD(u32,obj,0x1428);
    FIELD(int,hp_record,0x374)=SHEN_QUEST_INITIAL_HP;
    FIELD(int,hp_record,0x370)=SHEN_QUEST_INITIAL_HP;
#endif
#ifdef SHEN_ATTACK_LAB
    /* One-time debug facing BEFORE the waiting pose; never reset mid-combo.
     * In this orientation the rear-shell shots travel toward the area interior. */
    FIELD(u32,FIELD(u32,obj,0x1428),0x54)=0;
    shen_lab_round=shen_lab_wait=0;
#endif
    /* New object generation only; keep its first failure after handback. */
    for(u32 i=0;i<sizeof(shen_m1_diagnostic)/4;i++)((volatile u32 *)&shen_m1_diagnostic)[i]=0;
    shen_m1_diagnostic.version=1;shen_m1_diagnostic.generation=r->generation;
    r->driver.control.gu.owner=(u32)obj;
    r->driver.control.gu.config.game_base=r->config.game_base;
    r->driver.control.gu.config.active=1;
    r->saved_root_option=FIELD(u32,obj,0x4bc)&1u;
    r->saved_correction_option=FIELD(u32,obj,0x13c0)&2u;
    return 1;
}
#ifdef SHEN_DEATH_PORT
#include "../stage-m4/death_runtime.c"
#endif
int shen_m1_runtime_think(GuM1Runtime *r,void *obj,RuntimeThink original) {
#ifdef SHEN_DEATH_PORT
    /* This hook is only the autonomous decision call site, not global busy. */
    if(death_owned(r,obj))return 1;
#endif
    return rt_owned(r,obj,1)?1:original(obj);
}
/* Returns 0 after original dispatch, otherwise a DRIVER_* result. original
 * must always be valid. A repeated action token never creates a new update. */
#ifdef SHEN_BACK_DYNAMIC
#include "../stage-m3a/back_sequence.c"
#endif
int shen_m1_runtime_action(GuM1Runtime *r,void *obj,const RuntimeInput *input,RuntimeAction original) {
#ifdef SHEN_DEATH_PORT
    if(death_action(r,obj,input))return DRIVER_READY;
#endif
    if(!rt_owned(r,obj,1)) {if(original)original(obj);return DRIVER_NO_WORK;}
    float dt=FIELD(float,obj,0x1c);
    if(!__builtin_isfinite(dt) || dt<0 || !input) {
        rt_release(r,obj,RT_CLOCK);if(original)original(obj);return DRIVER_NO_WORK;
    }
    r->start_ready=input->start_ready!=0;
    if(dt==0 || (r->have_token && input->token==r->token)) {
        rt_log(r,obj,LOG_LOGIC,DRIVER_DUPLICATE);return DRIVER_DUPLICATE;
    }
#if defined(SHEN_BACK_LAB) || defined(SHEN_BOMB_LAB)
    #ifdef SHEN_BOMB_LAB
    #define SHEN_BACK_IDLE_CLIP 14
    #define SHEN_BACK_HOLD_POSE
    #endif
    #ifndef SHEN_BACK_IDLE_CLIP
    #define SHEN_BACK_IDLE_CLIP 30
    #endif
    /* Fixed stationary pose ONLY for access/carry/gather testing.
     * FU natural action selection is not asserted by this lab. Keep native
     * interruption/zeroHP checks above, normal pose clock and outer physics. */
    if(r->life==RT_RESERVED) {
        play(&r->driver.control.gu,obj,SHEN_BACK_IDLE_CLIP);
        if(!driver_adopt(&r->driver)) {
            rt_release(r,obj,M1_BAD_CLOCK);if(original)original(obj);return DRIVER_NO_WORK;
        }
        r->life=RT_RUNNING;r->driver.control.phase=M1_DONE;
        #ifdef SHEN_BACK_DYNAMIC
        back_sequence_begin();
        #endif
    }
    if(r->driver.pending) {
        rt_release(r,obj,DRIVER_MISSING_MOTION);if(original)original(obj);return DRIVER_NO_WORK;
    }
    #ifdef SHEN_BACK_DYNAMIC
    if(!back_sequence_tick(r,obj)) {
        rt_release(r,obj,M1_BAD_CLOCK);if(original)original(obj);return DRIVER_NO_WORK;
    }
    #elif defined(SHEN_BACK_HOLD_POSE)
    /* Source clip14 at tick0: the closed idle obstructs its own ride surface.
     * Only this private lab's animation clock is held. rt_owned above still
     * handles zero HP/interruption, and native physics/resources keep running.
     * This is not a natural FU action duration or an attack implementation. */
    r->driver.clock.increment=0.f;
    #else
    r->driver.clock.increment=r->config.debug_fu_increment;
    #endif
    r->driver.serial=r->next_serial++;r->driver.pending=1;
    r->driver.status=DRIVER_READY;r->driver.logic_calls++;
    r->token=input->token;r->have_token=1;
    stop_host(&r->driver.control.gu,obj);
    rt_log(r,obj,LOG_LOGIC,DRIVER_READY);return DRIVER_READY;
#endif
    if(r->life!=RT_RUNNING && !input->start_ready) {
        if(r->life==RT_RESERVED) {
            /* Single native idle selection, then one zero-interval pose sample
             * at the motion hook. No combo begin, event, logic serial or clock
             * advancement while the player is travelling to the debug area. */
            r->life=RT_WAITING;play(&r->driver.control.gu,obj,1);
            if(!driver_adopt(&r->driver)) {
                rt_release(r,obj,M1_BAD_CLOCK);if(original)original(obj);return DRIVER_NO_WORK;
            }
            r->wait_pose_pending=1;
        }
        stop_host(&r->driver.control.gu,obj);
        rt_log(r,obj,LOG_WAIT,DRIVER_DUPLICATE);return DRIVER_DUPLICATE;
    }
    if(r->life==RT_RESERVED || r->life==RT_WAITING) {
        u32 was_waiting=r->life==RT_WAITING,wait_slot=r->driver.control.gu.expected;
        float route[6];shen_m1_runtime_debug_route(route);
        GuM1Config cfg={{r->config.game_base,1,r->config.cached_kind,1,
                        route[3],route[5],FIELD(float,obj,0x68)},r->config.emit,r->config.user};
        r->life=RT_RUNNING;r->wait_pose_pending=0;
        int start=shen_m1_driver_begin(&r->driver,obj,&cfg,r->config.debug_fu_increment);
        if(start==DRIVER_RELEASED) {
            /* begin clears driver state before validating scale. If it failed
             * before playing anything, the frozen idle still owns its options. */
            if(was_waiting && !r->driver.control.gu.starts
               && FIELD(u16,obj,0x4b4)==wait_slot)r->driver.control.gu.expected=wait_slot;
            rt_release(r,obj,r->driver.control.gu.reason);if(original)original(obj);return DRIVER_NO_WORK;
        }
        rt_log(r,obj,LOG_START,start);
    }
    r->token=input->token;r->have_token=1;
    GuM1Sample sample={r->next_serial,input->suppress,0,0,input->random_value};
    int result=shen_m1_driver_logic(&r->driver,obj,&sample);
    rt_log(r,obj,LOG_LOGIC,result);
    if(result==DRIVER_RELEASED) {
        rt_release(r,obj,r->driver.control.gu.reason);if(original)original(obj);return DRIVER_NO_WORK;
    }
    if(result==DRIVER_READY) {
#ifdef SHEN_FOOT_ATTACKS
        GuM1Driver *d=&r->driver;
        for(u32 i=0;i<sizeof(q3_clips)/sizeof(q3_clips[0]);i++)if(q3_clips[i].slot==d->slot) {
            /* Source callback state zero is the existing march adapter's
             * explicit scope. Same-area uses the real GU hunter query. */
            ShenBodyAttackClock c={d->clock.current,d->clock.increment,
                d->clock.loop_start,d->clock.end,d->clock.flags,0,
                ((u32(*)(void))(r->config.game_base+0x4971c))()==FIELD(u8,obj,0x1054)};
            shen_foot_sample(r->config.game_base,obj,d->serial,q3_clips[i].fu_clip,&c);
            break;
        }
#endif
        r->next_serial++;
    }
    return result;
}
int shen_m1_runtime_motion(GuM1Runtime *r,void *obj) {
#ifdef SHEN_DEATH_PORT
    if(death_motion(r,obj))return DRIVER_MOVED;
#endif
#ifndef SHEN_DISABLE_HOT_TRACE
    if(r->owner==(u32)obj && !shen_m1_diagnostic.failed) {
        volatile u32 *v=shen_m1_diagnostic.context;
        v[0]=r->owner;v[1]=r->life;v[2]=r->wait_pose_pending;v[3]=r->driver.pending;
        v[4]=r->token;v[5]=r->driver.serial;v[6]=r->driver.slot;
        v[7]=r->driver.control.gu.expected;
        rt_copy((void *)(v+8),&r->driver.clock,sizeof(r->driver.clock));
        rt_copy((void *)(v+13),&r->driver.ratio,4);
        v[14]=r->driver.control.phase;v[15]=r->start_ready;
    }
#endif
    /* The wrapper has just established its native root option. Preserve that
     * particular bit on handback, rather than restoring an entry-time value
     * over 71D9C..71DA8's decision. Other objects are never touched. */
    u32 native_root=0;
    if(r->owner==(u32)obj && r->life!=RT_RELEASED)native_root=FIELD(u32,obj,0x4bc)&1u;
    u32 was_owned=r->owner==(u32)obj && r->life!=RT_RELEASED;
    if(rt_owned(r,obj,0)) {
        float dt=FIELD(float,obj,0x1c);
        if(!__builtin_isfinite(dt) || dt<0)rt_release(r,obj,RT_CLOCK);
        else {
            int result=DRIVER_DUPLICATE;
            if(dt>0 && r->life==RT_WAITING && r->wait_pose_pending) {
                /* Reuse the verified native cache/pose adapter with a private
                 * zero-increment sample. Its receipt/serial are NOT published
                 * as stage1 progression. Root interval is exactly [0,0]. */
                GuM1Driver idle;rt_copy(&idle,&r->driver,sizeof(idle));idle.pending=1;
                result=shen_m1_driver_engine_motion(&idle,obj);
                if(result==DRIVER_RELEASED)r->driver.control.gu.reason=idle.control.gu.reason;
                else {r->wait_pose_pending=0;result=DRIVER_DUPLICATE;}
            } else if(dt>0 && r->life==RT_RUNNING)
                result=shen_m1_driver_engine_motion(&r->driver,obj);
            rt_log(r,obj,LOG_MOTION,result);
            if(result!=DRIVER_RELEASED)return result; /* duplicates MUST stop here */
            rt_release(r,obj,r->driver.control.gu.reason);
        }
    }
    if(was_owned)FIELD(u32,obj,0x4bc)=(FIELD(u32,obj,0x4bc)&~1u)|native_root;
    shen_sdk_original_motion(obj);
    return DRIVER_NO_WORK;
}
/* No object/record dereference: usable immediately before native destruction,
 * or at teardown after the memory is gone. Wrong objects cannot reset owner.
 * Main thread must observe this BEFORE the allocator reuses the address. */
void shen_m1_runtime_resetowner(GuM1Runtime *r,void *obj) {
#ifdef SHEN_INTRO
    if(r->owner==(u32)obj) {
        intro_cancel(&r->driver.control.gu,obj);
    }
#endif
#ifdef SHEN_DEATH_PORT
    death_reset(obj);
#endif
    if(!r->owner || r->owner!=(u32)obj)return;
#ifdef SHEN_QUEST_BACK
    extern void shen_back_release(void *);
    shen_back_release(obj);
#endif
#ifdef SHEN_MARCH_ROUTE
    shen_m3_reset();
#endif
#ifdef SHEN_AREA1_EXIT
    exit_reset((u32)obj);
#endif
    driver_release(&r->driver,RT_DESTROYED);rt_log(r,0,LOG_DESTROY,DRIVER_RELEASED);
    rt_zero(&r->driver,sizeof(r->driver));r->owner=0;r->life=RT_EMPTY;
    r->next_serial=r->token=r->have_token=0;
    r->saved_root_option=r->saved_correction_option=0;
    r->wait_pose_pending=r->start_ready=0;
}
void shen_m1_runtime_destroy(GuM1Runtime *r,void *obj) {shen_m1_runtime_resetowner(r,obj);}
#ifdef SHEN_QUEST_BACK
/* 2 means a live owner awaiting its next pose: skip publication, do not reset
 * gather count or discard the platform on every animation transition. */
unsigned shen_back_quest_state(void *obj) {
    extern unsigned char *shen_module_runtime;
    GuM1Runtime *r=(GuM1Runtime *)shen_module_runtime;
    if(!obj || r->owner!=(u32)obj || r->life!=RT_RUNNING)return 0;
    u32 rec=FIELD(u32,obj,0x1428),area=FIELD(u8,obj,0x1054);
    if(!rec || FIELD(int,rec,0x370)<=0 || area<1 || area>5 ||
       FIELD(u16,obj,0x73e0)!=0)return 0;
    if(!(FIELD(float,obj,0x1c)>0) || r->driver.pending ||
       FIELD(u16,obj,0x4b4)!=r->driver.control.gu.expected)return 2;
    return 1;
}
#endif
#ifdef SHEN_BACK_LAB
extern unsigned char *shen_module_runtime;
unsigned shen_back_lab_owned(void *obj) {
    GuM1Runtime *r=(GuM1Runtime *)shen_module_runtime;
    if(!obj || r->owner!=(u32)obj || r->life!=RT_RUNNING || r->driver.pending)return 0;
    u32 rec=FIELD(u32,obj,0x1428);
    return rec && FIELD(int,rec,0x370)>0 && FIELD(u8,obj,0x1054)==2 &&
        FIELD(u16,obj,0x73e0)==0 && FIELD(u16,obj,0x4b4)==r->driver.control.gu.expected;
}
#endif
