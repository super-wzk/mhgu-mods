/* em069 water action adapter, with original tables and retained GU services.
 * Reuses DE enemy APIs and the accepted WaterSwim host bridge. No custom
 * animation clock, collision evaluator, HP/guard calculation or frame I/O.
 * Default idle -> request7/0 -> idle is diagnostic, not natural AI. The separate
 * TURN_DEVELOPMENT build adds source-table turn/height, request5/2 approach,
 * source base playback rate and native0/4,5 completion/rest. The interpreter
 * runs selected unchanged EMC subchains; NATURAL_ROOT runs original0/14.
 * Native0/4,5 are action requests, NOT EMC script0/4,5.
 * Source reaction tables run on GU's retained executor; world contact and
 * hunter water recovery require gameplay acceptance. */
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include "engine_module_api.h"
#include "mg005_host_compat.h"
#include "water_diagnostics.h"
#include "water_spit_cost.h"
#include "water_quest_ids.h"
#include "mg001_hook_compat.h"
#include "water_abyssal_visibility.h"
#include "water_abyssal_reactions.h"
#include "water_abyssal_completion.h"
#include "water_abyssal_stagger.h"
/* Separate development binary: accepted A032-r8 builds keep their policy.
 * No new hook, clock or model runner. Do not ship this as natural combat. */
#ifndef WATER_ABYSSAL_TURN_DEVELOPMENT
#define WATER_ABYSSAL_TURN_DEVELOPMENT 0
#endif
#ifndef WATER_ABYSSAL_ATTACK_EXPANSION
#define WATER_ABYSSAL_ATTACK_EXPANSION 0
#endif
#ifndef WATER_ABYSSAL_NATURAL_ACTIONS
#define WATER_ABYSSAL_NATURAL_ACTIONS 0
#endif
#ifndef WATER_ABYSSAL_NATURAL_ROOT
#define WATER_ABYSSAL_NATURAL_ROOT 0
#endif
#if WATER_ABYSSAL_NATURAL_ROOT
#if !WATER_ABYSSAL_NATURAL_ACTIONS || !WATER_ABYSSAL_ATTACK_EXPANSION || !WATER_ABYSSAL_TURN_DEVELOPMENT
#error Natural root requires all original water action adapters
#endif
#include "water_abyssal_natural_distance.h"
static uint32_t natural_distance_data;
static bool natural_ai_running;
static bool source_natural_begin(void);
#endif
#if WATER_ABYSSAL_NATURAL_ACTIONS
#include "water_abyssal_natural_turn_data.h"
static uint32_t natural_turn_data;
#endif
#if WATER_ABYSSAL_TURN_DEVELOPMENT
#include "water_abyssal_turn.h"
#if WATER_ABYSSAL_ATTACK_EXPANSION
#include "water_abyssal_attacks.h"
#include "water_abyssal_black_fx.h"
#include "water_abyssal_strong_body_fx.h"
#include "water_abyssal_attack_fx.h"
#include "water_abyssal_shell_ids.h"
#include "water_abyssal_frame_shell_ids.h"
#include "water_abyssal_shell_motion.h"
#include "water_abyssal_shell_transform.h"
#include "water_abyssal_ranged.h"
#include "water_abyssal_area208.h"
#include "water_abyssal_special220.h"
#include "water_abyssal_special_shells.h"
#endif
static uint32_t turn_data;
#endif

#ifndef MHGU_GUEST_NRO
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val; void *thread; uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512 && offsetof(Cpu,simd)==256,"CPU ABI 0.17.9");
typedef void (*GuestFn)(Cpu*);
#endif
enum { MAIN=0x200000, QUEST=11503, RECORD=0x1428, VIS=0x110 };
#ifndef MHGU_GUEST_NRO
#define GB 0x10000000000ULL
#endif
static GuestFn (*lookup)(uint32_t);
static uint32_t (*reg_hle)(const char*,GuestFn),(*get_hook)(uint32_t);
static uint32_t (*alloc_guest)(uint32_t);
static bool (*set_hook)(uint32_t,uint32_t),(*room)(uint32_t,bool);
static void (*original)(Cpu*,uint32_t),(*log_line)(const char*,...);
static void (*host_log)(const char*,...);
static void (*fault_host_log)(const char*,...);
#ifndef MHGU_GUEST_NRO
#include "water_abyssal_log_queue.h"
#endif
static HANDLE stop_event,worker;
static Cpu *active_cpu;
static bool in_call;
static uint32_t reaction_data;
static bool native_reaction_active;
static unsigned motion_notifications;
enum { AB_OFF,AB_IDLE,AB_MELEE,AB_RETURN,AB_REACTION,AB_DEATH,AB_DEATH_WAIT,AB_BLOCKED,AB_TURN,AB_APPROACH,AB_SOURCE_REST };
typedef struct {
    uint32_t actor,record,bank;
    unsigned state,phase,motions,attacks,completions,resumes,events;
    unsigned visible_index,updates,wall_samples;
    bool fault;
    bool water_pitch_hold;
    bool reaction_finished;
    unsigned reaction_category,reaction_action,reactions;
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    unsigned rest_action;
    uint32_t script_begin,script_end,script_helper,script_helper_end;
    unsigned script_helper_slot,script_helper_return;
    unsigned selected_script;
    bool script_started,script_finished;
    uint32_t resume_cursor;
    uint8_t resume_slot,resume_depth,resume_stack[8];
    bool resume_valid,recover_script;
    unsigned combat_cycles,script_recoveries,encounter_handoffs,state_handoffs,world_samples;
    float retreat_vector[3],retreat_remaining;
    bool retreat_stopped;
#if WATER_ABYSSAL_ATTACK_EXPANSION
    unsigned active_category,active_action;
    bool followup_armed;
    uint32_t action_seen;
    unsigned electrical_shells;
    bool black_fx_triggered;
    unsigned black_fx_motion;
    unsigned black_fx_runs,black_fx_posts,black_fx_failed;
    float charge_origin[3];
#if WATER_ABYSSAL_NATURAL_ACTIONS
    unsigned source_subphase,source_loops;
    float source_timer,source_timer_previous,source_snapshot[3];
    /* Source record860, zeroed by25A6C34; dynamic writer not yet mapped. */
    float source_breath_vector[3];
    unsigned source_breath_posts;
#endif
#endif
#endif
    int32_t hp;
} Abyssal;
static Abyssal ab;
#if WATER_ABYSSAL_ATTACK_EXPANSION && WATER_ABYSSAL_TURN_DEVELOPMENT
/* One source009 instance, managed and destroyed by GU. */
static struct { uint32_t object,owner,ref,vtable; ABArea208 sequence; } area208;
typedef struct {
    uint32_t object,owner,ref,vtable,variant;
    ABSpecialShell motion;
    float elapsed;
    bool stationary,collision_ended;
} SpecialObject;
static SpecialObject special_objects[32];
static uint32_t effect_scratch;
/* Each original20D2F84 call allocates an independent controller. A later
 * attack must not retire an earlier controller's still-live children. */
typedef struct BodyElectric {
    struct BodyElectric *next;
    unsigned kind,group;
    float elapsed,wait,scale;
    uint32_t children[16];
} BodyElectric;
static BodyElectric *body_fx;
#endif
/* Native unit init is one-shot unless its low lifecycle bits are returned to
 * pending. AD59C otherwise ignores 7051C failure and consumes empty resources. */
static struct { uint32_t actor,archive; unsigned waits; bool requested,bound,failed; } boot;
static bool boot_playback;
#if WATER_ABYSSAL_ATTACK_EXPANSION && WATER_ABYSSAL_TURN_DEVELOPMENT
static void black_fx_stop(void);
static void black_fx_begin(unsigned kind);
#if WATER_ABYSSAL_NATURAL_ROOT
static void body31_stop(void);
static void persistent_electric_stop(void);
static void source_models_stop(void);
static void electrical_material_reset(void);
static void source_break_stop_all(void);
static void source_common_water_stop(void);
static void source_mouth_motion(uint32_t object);
#endif
static void area208_stop(void);
static void special_objects_stop(void);
#endif

static bool span(uint32_t a,size_t n) {
    if(a<4096 || !n || (uint64_t)a+n>0x100000000ULL)return false;
    for(uint64_t p=a;p<(uint64_t)a+n;) {
        MEMORY_BASIC_INFORMATION m;
        if(!VirtualQuery((void*)(GB+p),&m,sizeof m) || m.State!=MEM_COMMIT ||
           (m.Protect&PAGE_GUARD))return false;
        DWORD prot=m.Protect&255;
        if(prot!=PAGE_READWRITE && prot!=PAGE_EXECUTE_READWRITE &&
           prot!=PAGE_WRITECOPY && prot!=PAGE_EXECUTE_WRITECOPY)return false;
        uint64_t end=(uintptr_t)m.BaseAddress+m.RegionSize-GB;
        if(end<=p)return false;
        p=end;
    }
    return true;
}
static uint32_t read32(uint32_t a) {
    uint32_t v=0;SIZE_T got=0;
    if(a>=4096)ReadProcessMemory(GetCurrentProcess(),(void*)(GB+a),&v,4,&got);
    return got==4?v:0;
}
static uint32_t u32(uint32_t a){uint32_t v;memcpy(&v,(void*)(GB+a),4);return v;}
static uint16_t u16(uint32_t a){uint16_t v;memcpy(&v,(void*)(GB+a),2);return v;}
static uint8_t u8(uint32_t a){return *(uint8_t*)(GB+a);}
static float f32(uint32_t a){float v;memcpy(&v,(void*)(GB+a),4);return v;}
static void put32(uint32_t a,uint32_t v){memcpy((void*)(GB+a),&v,4);}
static bool private_actor(uint32_t a) {
    if(read32(a)!=MAIN+0x17cab40)return false;
    uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;
    if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}
    uint32_t stage=read32(MAIN+0x188ca48);
    return water_quest_id(id) && stage && (read32(stage+0x48)&255)==1 &&
        ((read32(a+0xb5f4)&65535)==46u || (read32(a+0xb5f4)&65535)==0x022eu);
}
/* Same synchronous game-thread ABI bridge as WaterSwim; no new guest runner. */
static bool call(uint32_t rva,const uint32_t *args,unsigned n,const float *fp,unsigned nf,uint32_t *result) {
    if(!active_cpu || in_call || n>8 || nf>3 || !result)return false;
    GuestFn fn=lookup(MAIN+rva);if(!fn)return false;
    Cpu saved=*active_cpu;
    if(saved.r[13]<0x11000)return false;
    uint32_t sp=(saved.r[13]-32)&~15u;
    if(!span(sp-0x10000,0x10020))return false;
    uint8_t old[32];uint32_t spill[8]={0};
    memcpy(old,(void*)(GB+sp),32);
    for(unsigned i=4;i<n;i++)spill[i-4]=args[i];
    memcpy((void*)(GB+sp),spill,32);
    for(unsigned i=0;i<4;i++)active_cpu->r[i]=i<n?args[i]:0;
    for(unsigned i=0;i<nf;i++)memcpy(active_cpu->simd+4*i,fp+i,4);
    active_cpu->r[13]=sp;in_call=true;
#ifdef MHGU_GUEST_NRO
    active_cpu->pc=MAIN+rva;
#endif
    fn(active_cpu);*result=active_cpu->r[0];
    *active_cpu=saved;in_call=false;memcpy((void*)(GB+sp),old,32);
    return true;
}
static bool invoke(uint32_t rva,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t args[]={a,b,c,d};return call(rva,args,4,NULL,0,r);
}
#if WATER_ABYSSAL_TURN_DEVELOPMENT
/* Source25BB8E8/25BBA04 call25BB32C for flags&2, even on arrival.
 * GU79330/78F7C retain 3D aiming but dropped the per-update881 hold.
 * Keep that source flag through the existing post-collision auto-level. */
static bool source_progress_init(unsigned flags,float offset,uint32_t *r) {
    uint32_t args[]={ab.actor,flags,0};
    if(!call(0x78b88,args,3,&offset,1,r))return false;
    if(flags&2)ab.water_pitch_hold=true;
    return true;
}
static bool source_progress_step(unsigned angle,unsigned limit,uint32_t *r) {
    unsigned flags=u16(ab.record+0x334);
    if(!invoke(0x78f7c,ab.actor,angle,limit,0,r))return false;
    if(flags&2)ab.water_pitch_hold=true;
    return true;
}
#endif
static void pending_init(uint32_t a) {
    put32(a+12,(u32(a+12)&~7u)|1u);
}
static void init_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+0xea253c);return;}
    if(boot.actor!=a){memset(&boot,0,sizeof boot);boot.actor=a;}
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t manager=read32(MAIN+0x18571e8),arc=0,r=0;
    uint32_t species=u16(a+0xb5f4)?(u16(a+0xb5f4)==46u?0x022eu:u16(a+0xb5f4)):0x022eu;
    if(!manager || !invoke(0x152c68,manager,48,species,0,&arc))goto wait;
    boot.archive=arc;
    if(!arc && !boot.requested) {
        boot.requested=true;
        if(!invoke(0x15334c,manager,species,0,0,&r))boot.failed=true;
        if(log_line)log_line("[WaterAbyssal] init resource request actor=%08x archive=%08x native=15334c kind=48 species=46\n",a,r);
        goto wait;
    }
    if(!arc || !(read32(arc+80)&1) || (read32(arc+80)&16) || boot.failed)goto wait;
    if(!boot.bound) {
        /* Bind only after the archive's real completion flag. Native code
         * owns model construction/refcounts and every bank/data callback. */
        if(!invoke(0x6f250,a,0,0,0,&r) || !r || !u8(a+0x7652) ||
           !u32(a+0xfc) || !u32(a+0xf04) || !u32(a+0x75e8) || !u32(a+0x75ec)) {
            boot.failed=true;
            if(log_line)log_line("[WaterAbyssal] init binding FAILED actor=%08x archive=%08x flags=%08x ready=%u meshes=%u bank=%08x cmd=%08x base=%08x tune=%08x; no empty-resource init\n",
                a,arc,read32(arc+80),u8(a+0x7652),u32(a+0xfc),u32(a+0xf04),u32(a+0x75e4),u32(a+0x75e8),u32(a+0x75ec));
            goto wait;
        }
        boot.bound=true;
    }
    boot_playback=true;original(c,MAIN+0xea253c);boot_playback=false;
    if(u8(a+0x7652))*(uint8_t*)(GB+a+0xb5f5)=0;
    if(log_line) {
        uint32_t rec=read32(a+RECORD);
        log_line("[WaterAbyssal] native init finished actor=%08x record=%08x archive=%08x ready=%u meshes=%u bank=%08x hp=%d mode=%u xyz=(%.1f,%.1f,%.1f) lifecycle=%08x\n",
            a,rec,arc,u8(a+0x7652),u32(a+0xfc),u32(a+0xf04),
            (int32_t)read32(rec+0x370),span(rec,443)?u8(rec+442):255,
            span(rec,76)?f32(rec+64):0,span(rec,76)?f32(rec+68):0,span(rec,76)?f32(rec+72):0,u32(a+12));
    }
    active_cpu=old;return;
wait:
    if(log_line && (boot.waits==0 || boot.waits==120 || boot.waits==600))
        log_line("[WaterAbyssal] init pending actor=%08x archive=%08x flags=%08x requested=%u failed=%u updates=%u\n",
            a,arc,arc?read32(arc+80):0,boot.requested,boot.failed,boot.waits);
    boot.waits++;pending_init(a);c->r[0]=0;active_cpu=old;
}
static void bootstrap_motion_hook(Cpu *c) {
    /* B8C54's land startup clip1 is absent from the 3U water bank. Map this
     * init-only request to the original source idle; never change later clips. */
    if(boot_playback && c->r[0]==boot.actor && private_actor(c->r[0]) && c->r[1]==1)
        c->r[1]=50;
    original(c,MAIN+0xafda4);
}
static void __attribute__((unused)) start_area_hook(Cpu *c) {
    /* Parsed quest record, not serialized QD offsets: +8=id, +16=map.
     * Only initial quest selection calls this routine. Farcaster/cart/area
     * transitions keep native destination selection and the camp SIS header. */
    uint32_t q=c->r[1];
    bool target=span(q,18) && water_quest_id(u32(q+8)) && u8(q+16)==1;
    original(c,MAIN+0x3ad988);
    if(target) {
        c->r[0]=3;
        if(log_line)log_line("[WaterAbyssal] private initial area=3; native scene/SIS placement (A032-r4)\n");
    }
}
static void factory_hook(Cpu *c) {
    bool target=(c->r[1]==46u || c->r[1]==0x022eu);
    original(c,MAIN+0x5d628);
    uint32_t a=c->r[0];
    if(target && private_actor(a) && log_line) {
        uint32_t rec=read32(a+RECORD);
        log_line("[WaterAbyssal] native factory actor=%08x record=%08x area=%u xyz=(%.1f,%.1f,%.1f) rows=%u/%u/%u; identity from native return\n",
            a,rec,u8(a+0x1054),f32(rec+64),f32(rec+68),f32(rec+72),u8(rec+924),u8(rec+925),u8(rec+926));
    }
}
static void destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];
#if WATER_ABYSSAL_ATTACK_EXPANSION && WATER_ABYSSAL_TURN_DEVELOPMENT
    if(a==ab.actor && !in_call) {
        Cpu *old=active_cpu;active_cpu=c;black_fx_stop();area208_stop();special_objects_stop();
#if WATER_ABYSSAL_NATURAL_ROOT
        body31_stop();
        source_break_stop_all();
        source_common_water_stop();
        persistent_electric_stop();
        source_models_stop();
#endif
        active_cpu=old;
    }
#endif
    if(a==ab.actor) {
#if WATER_ABYSSAL_NATURAL_ROOT
        electrical_material_reset();
#endif
        memset(&ab,0,sizeof ab);
    }
    if(a==boot.actor){memset(&boot,0,sizeof boot);boot_playback=false;}
    original(c,MAIN+0xea24c0);
}
static void event(const char *why) {
    /* Always retain the first failure, even after the ordinary event budget.
     * fault stops later dispatches, so this cannot flood once per tick. */
    if(log_line && (ab.fault || ab.events++<96))log_line(
        "[WaterAbyssal] %s actor=%08x state=%u phase=%u motion=%u frame=%.2f hp=%d xyz=(%.1f,%.1f,%.1f) plays=%u attacks=%u done=%u resume=%u native=%u/%u mode=%u reason=%u updates=%u reactions=%u\n",
        why,ab.actor,ab.state,ab.phase,u16(ab.actor+0x4b4),f32(ab.actor+0x500),
        (int32_t)u32(ab.record+0x370),f32(ab.record+64),f32(ab.record+68),f32(ab.record+72),
        ab.motions,ab.attacks,ab.completions,ab.resumes,
        u8(ab.actor+0x73e0),u8(ab.actor+0x73e1),u8(ab.record+442),
        u16(ab.record+942),ab.updates,ab.reactions);
}
static bool source_pair(uint32_t a) {
#if WATER_ABYSSAL_NATURAL_ACTIONS
    unsigned nc=u8(a+0x73e0),na=u8(a+0x73e1);
    if((nc==5 && ((na>=5 && na<=10) || na==17 || na==19 || na==20 || na==22 || na==23 || (na>=30 && na<=32) || na==34 || na==35 || na==44)) ||
       (nc==7 && (na==31 || na==32 || na==37 || na==89 || na==90)))return true;
#endif
#if WATER_ABYSSAL_ATTACK_EXPANSION
    unsigned cat=u8(a+0x73e0),act=u8(a+0x73e1);
    if((cat==5 && act==3) || (cat==7 &&
       (act==1 || act==2 || act==3 || act==4 || act==8 || act==9 || act==10 ||
        (act>=17 && act<=22) || act==27 || act==28 || act==29 ||
        act==6 || act==11 || act==38 || act==39 || act==41 || act==42 ||
        act==43 || act==44 || act==45 || act==46 || act==47 ||
        act==7 || act==15 || act==67 || act==69 || act==71 || act==73 ||
        act==74 || act==81 || act==82 || act==97)))return true;
#endif
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    if((u8(a+0x73e0)==5 && (u8(a+0x73e1)==1 || u8(a+0x73e1)==2 || u8(a+0x73e1)==4 || u8(a+0x73e1)==28)) ||
       (u8(a+0x73e0)==0 && (u8(a+0x73e1)==4 || u8(a+0x73e1)==5)))return true;
#endif
    return (u8(a+0x73e0)==5 || u8(a+0x73e0)==7) && u8(a+0x73e1)==0;
}
static bool clear_attack(void) {
    uint32_t r=0;return invoke(0x7e084,ab.actor,0,0,0,&r);
}
static void block(const char *why) {
    /* Never resume donor land AI on a water rig after a boundary fails.
     * In particular do not zero HP, fake a recovery, or freeze frame speed.
     * Unsupported reactions stay explicit; supported water reactions use the
     * retained executor below. This DLL is not yet a combat package. */
    clear_attack();ab.state=AB_BLOCKED;ab.fault=true;event(why);if(fault_host_log)fault_host_log("[WaterAbyssal] FAULT qid=%u state=%u cat=%u act=%u clip=%u b5f4=%04x: %s\n",read32(MAIN+0x188ad90)?read32(read32(MAIN+0x188ad90)+0xe0):0,ab.state,ab.actor?u8(ab.actor+0x73e0):0,ab.actor?u8(ab.actor+0x73e1):0,ab.actor?u16(ab.actor+0x4b4):0,ab.actor?u16(ab.actor+0xb5f4):0,why);
}
static void initial_visibility(uint32_t a) {
    /* GU 89079C / 72D34: source group numbers, native bitmap storage.
     * The native parts callback updates break/sever snapshots thereafter.
     * Private group13 holds the original separate intact tip (A032-r8),
     * skinned on the original body's bones34..36, not the cut cap12. */
    memcpy((void*)(GB+a+VIS),water_abyssal_visible[0],sizeof water_abyssal_visible[0]);
}
static unsigned mixed_cut_state(uint32_t rec);
static unsigned part_visibility_index(uint32_t rec) {
    /* 9D428 reads the native break ranks. A3CB0 reads the native sever
     * mask; these remain owned by GU's damage and part-accumulation code.
     * Source25B8D2C thresholds: head2/chest2/back3/claw1, tail mask1. */
    const unsigned parts[]={0,1,3,4}, thresholds[]={2,2,3,1};
    unsigned broken=0;
    for(unsigned i=0;i<4;i++)
        if(u8(rec+956+12*parts[i])>=thresholds[i])broken|=1u<<i;
    return broken*4+mixed_cut_state(rec);
}
static bool enter(unsigned state) {
    uint32_t a=ab.actor,r=0,cat=state==AB_MELEE?7:5;
    uint32_t action=state==AB_TURN?1:state==AB_APPROACH?2:0;
    uint32_t args[]={a,cat,action,2,0};
    if(!call(0x76154,args,5,NULL,0,&r) ||
       u8(a+0x73e0)!=cat || u8(a+0x73e1)!=action)return false;
    if(!invoke(0x7bdd4,a,0,0,0,&r) || !invoke(0xbc8b0,a,2,0,0,&r) ||
       u8(ab.record+442)!=2)return false;
    ab.state=state;ab.phase=0;return true;
}
static bool play_at(unsigned clip,unsigned flags,float blend,float start) {
    uint32_t r=0,args[]={ab.actor,clip,flags};float fp[]={blend,start};
    unsigned previous=u16(ab.actor+0x4b4);
    float previous_frame=f32(ab.actor+0x500);
    /* GU AFDA4 owns blend/start, source flags1/3 and both motion layers.
     * One install per action entry; never seek/replay during a running phase. */
    if(!call(0xafda4,args,3,fp,2,&r) || u16(ab.actor+0x4b4)!=clip)return false;
    ab.motions++;
    if(log_line)log_line("[WaterTransition] play=%u update=%u action=%u/%u from=%u frame=%.3f to=%u start=%.3f blend=%.3f flags=%u rate=%.3f\n",
        ab.motions,ab.updates,u8(ab.actor+0x73e0),u8(ab.actor+0x73e1),previous,previous_frame,
        clip,start,blend,flags,f32(ab.actor+0x50c));
    return true;
}
static bool play(unsigned clip,unsigned flags,float blend) {
    return play_at(clip,flags,blend,0);
}
static bool attack_arm(unsigned slot,unsigned row,unsigned flags) {
    uint32_t r=0;
    if(!invoke(0x7dc2c,ab.actor,slot,row,flags,&r) || !r)return false;
    ab.attacks++;
    /* One bounded observation per registration, never a second attack or
     * collision query. Damage(+38) is distinct from reaction strength(+3C). */
    if(log_line && ab.attacks<=48) {
        uint32_t p=ab.record+0x998+slot*0xb8;
        log_line("[WaterAttack] armed=%u native=%u/%u clip=%u frame=%.2f slot=%u row=%u active=%u start=%.2f duration=%.2f damage=%u type=%u reaction=%u group=%u flags=%08x\n",
            ab.attacks,u8(ab.actor+0x73e0),u8(ab.actor+0x73e1),u16(ab.actor+0x4b4),f32(ab.actor+0x500),
            slot,row,u8(p+5),f32(p+0x5c),f32(p+0x60),u16(p+0x38),u8(p+0x3a),u8(p+0x3c),u32(p+0x88),u32(p+0x40));
    }
    return true;
}
static bool initialize(uint32_t a) {
#ifdef MHGU_GUEST_NRO
    static uint32_t fail_detail_logged;
#define AB_INIT_FAIL(step, clip, ok, rv) do { \
        if(fault_host_log && fail_detail_logged++<2) \
            fault_host_log("[WaterAbyssal] NRO init fail step=%u clip=%u ok=%u r=%08x bank=%08x species=%04x\n", \
                (unsigned)(step), (unsigned)(clip), (unsigned)(ok), (unsigned)(rv), bank, u16(a+0xb5f4)); \
        return false; \
    } while(0)
#else
#define AB_INIT_FAIL(step, clip, ok, rv) return false
#endif
    if(!span(a,0xcb30))return false;
    uint32_t rec=u32(a+RECORD),bank=u32(a+0xf04),r=0;
    if(!span(rec,0x6000) || !bank || !span(bank,0x70) || !(u32(bank+0x50)&1))AB_INIT_FAIL(1,0,0,0);
    { bool ok50=invoke(0xb49e54,bank,50,0,0,&r); if(!ok50 || !r) AB_INIT_FAIL(2,50,ok50,r); }
    { bool ok77=invoke(0xb49e54,bank,77,0,0,&r); if(!ok77 || !r) AB_INIT_FAIL(2,77,ok77,r); }
    const unsigned needed[]={100,101,102,103,104,108,111,112};
    for(unsigned i=0;i<sizeof needed/sizeof needed[0];i++) {
        bool ok=invoke(0xb49e54,bank,needed[i],0,0,&r);
        if(!ok || !r) AB_INIT_FAIL(3,needed[i],ok,r);
    }
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    const unsigned turn_clips[]={56,51,52,38,39,55,47,40,54
#if WATER_ABYSSAL_ATTACK_EXPANSION
        ,58,74,75,76,78,79,91,92,93,94,206,208,220,221
#endif
    };
    if(!turn_data || !span(turn_data,sizeof ab_turn_table))AB_INIT_FAIL(4,0,0,turn_data);
    for(unsigned i=0;i<sizeof turn_clips/sizeof turn_clips[0];i++) {
        bool ok=invoke(0xb49e54,bank,turn_clips[i],0,0,&r);
        if(!ok || !r) AB_INIT_FAIL(5,turn_clips[i],ok,r);
    }
#endif
    if(!reaction_data || !span(reaction_data,AB_REACTION_BYTES))AB_INIT_FAIL(6,0,0,reaction_data);
#undef AB_INIT_FAIL
    /* Resource readiness is a retryable wait, not an action/position error. */
    memset(&ab,0,sizeof ab);ab.actor=a;ab.record=rec;ab.bank=bank;
    ab.hp=(int32_t)u32(rec+0x370);
    memcpy((void*)(GB+a+VIS),water_abyssal_visible[part_visibility_index(rec)],sizeof water_abyssal_visible[0]);
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    /* Source241F110 stores base0.84 in rec+8E0. GU's matching native init
     * stores the SAME float at EA28C0 to rec+394, but spawn_hook skips that
     * donor setup. Restore only its base, once after readiness, before play.
     * C05F0/B0BEC retain ownership of rec+38C state multiplier. Multiplying
     * both fields, or repeatedly multiplying +394, would compound the rate. */
    const float base_rate=0.84f;
    memcpy((void*)(GB+rec+0x394),&base_rate,4);
#endif
    if(u8(a+0x73e0)==10 || u8(a+0x73e0)==11)ab.state=AB_IDLE;
    else if(!enter(AB_IDLE)){block("native action entry failed");return false;}
#if WATER_ABYSSAL_NATURAL_ROOT
    if(!source_natural_begin()){block("original natural root resource not ready");return false;}
#endif
#if WATER_ABYSSAL_TURN_DEVELOPMENT
#if WATER_ABYSSAL_NATURAL_ROOT
    event("ready natural development; source base0.84; retained underwater root0/14 and encounter/state scripts; native services; gameplay acceptance pending");
#else
#if WATER_ABYSSAL_ATTACK_EXPANSION
    event("ready A033-r12a-development; source base0.84;22 selected EMC subchains;79/93/94/208/220/221; original black FX owner-bound requests; full root disabled");
#else
#if WATER_ABYSSAL_NATURAL_ROOT
    event("ready; source base0.84; retained underwater natural root0/14; no fixed playlist");
#else
    event("ready; source base0.84; repeating original EMC1,1 then1,0; limited combat, not full natural AI");
#endif
#endif
#endif
#else
    event("ready; diagnostic source idle50 / request7,0 only");
#endif
    return true;
}
static const AbReactionRoute *reaction_route(unsigned category,unsigned action) {
    if(category==10 && action==199) {
        static AbReactionRoute stagger={10,199,0};
        unsigned native_direction=u8(ab.record+23755)&7;
        unsigned direction=native_direction>=1 && native_direction<=4?native_direction-1:4;
        unsigned part=(u8(ab.record+23755)>>3)&7;
        unsigned source_action=ab_water_stagger_actions[direction][part];
        if(source_action>=48)return NULL; /* Original48..51 are no-motion. */
        stagger.offset=ab_water_stagger_tables[source_action-40];
        return &stagger;
    }
    for(unsigned i=0;i<sizeof ab_reaction_routes/sizeof ab_reaction_routes[0];i++)
        if(ab_reaction_routes[i].category==category && ab_reaction_routes[i].action==action)
            return ab_reaction_routes+i;
    return NULL;
}
static bool prepare_reactions(void) {
#if WATER_ABYSSAL_NATURAL_ROOT
    natural_distance_data=alloc_guest(sizeof ab_natural_distance);
    if(!natural_distance_data || !span(natural_distance_data,sizeof ab_natural_distance))return false;
    memcpy((void*)(GB+natural_distance_data),ab_natural_distance,sizeof ab_natural_distance);
#endif
    reaction_data=alloc_guest(AB_REACTION_BYTES);
    if(!reaction_data || !span(reaction_data,AB_REACTION_BYTES))return false;
    memcpy((void*)(GB+reaction_data),ab_reaction_data,AB_REACTION_BYTES);
    for(unsigned i=0;i<sizeof ab_reaction_reloc/sizeof ab_reaction_reloc[0];i++) {
        uint32_t at=reaction_data+ab_reaction_reloc[i];
        put32(at,u32(at)+reaction_data);
    }
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    turn_data=alloc_guest(sizeof ab_turn_table);
    if(!turn_data || !span(turn_data,sizeof ab_turn_table))return false;
    memcpy((void*)(GB+turn_data),ab_turn_table,sizeof ab_turn_table);
#if WATER_ABYSSAL_NATURAL_ACTIONS
    natural_turn_data=alloc_guest(sizeof ab_natural_turn_table);
    if(!natural_turn_data || !span(natural_turn_data,sizeof ab_natural_turn_table))return false;
    memcpy((void*)(GB+natural_turn_data),ab_natural_turn_table,sizeof ab_natural_turn_table);
#endif
#if WATER_ABYSSAL_ATTACK_EXPANSION
    effect_scratch=alloc_guest(512);
    if(!effect_scratch || !span(effect_scratch,512))return false;
#endif
#endif
    return true;
}
#if WATER_ABYSSAL_TURN_DEVELOPMENT
static bool source_script_begin(unsigned slot);
static bool selected_script_done(void) {
    uint32_t a=ab.actor,cursor=u32(a+0x72f8);
    if(u8(a+0x734c)!=0)return false;
    if(cursor==ab.script_end)return true;
#if WATER_ABYSSAL_ATTACK_EXPANSION
    /* The five exact post-request PCs in byte-matched EMC1/3. End this
     * DEVELOPMENT playlist entry after the selected attack has completed,
     * before native FF can run an unsupported full root. This playlist
     * handoff is not the original weighted root or its full tail execution. */
    if(ab.selected_script==3 || ab.selected_script==24) {
        const unsigned offsets[]={11,17,23,29,34};
        for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++)
            if(cursor==ab.script_begin+offsets[i])return true;
    }
    /* Source1/2 and1/12 continue with state-dependent rest/helper tails.
     * This finite attack delivery ends at their exact request boundary, before
     * those tails can fall into the still-disabled weighted root. */
    if((ab.selected_script==2 || ab.selected_script==12) &&
       cursor==ab.script_begin+5)return true;
    if((ab.selected_script==17 || ab.selected_script==46 ||
        ab.selected_script==64 || ab.selected_script==65) &&
       (cursor==ab.script_begin+11 || cursor==ab.script_begin+16))return true;
    if(ab.selected_script==83 && (cursor==ab.script_begin+18 ||
       cursor==ab.script_begin+24 || cursor==ab.script_begin+30))return true;
#endif
    return false;
}
static bool source_script_context(void) {
    uint32_t a=ab.actor,cursor=u32(a+0x72f8);
    if(u8(a+0x72fc)!=1)return false;
    if(u8(a+0x734c)==0)return u8(a+0x72fd)==ab.selected_script &&
        cursor>=ab.script_begin && cursor<=ab.script_end;
    if(u8(a+0x734c)!=1 || u8(a+0x72fd)!=ab.script_helper_slot ||
       cursor<ab.script_helper || cursor>=ab.script_helper_end)return false;
    /* The only selected call frame must return to the selected entry after
     * opcode14. Never adopt an unrelated stack just because its PC is near. */
    return u8(a+0x7350)==1 && u8(a+0x7351)==ab.selected_script &&
        u32(a+0x7354)==ab.script_begin+ab.script_helper_return;
}
static bool source_script_checkpoint(void) {
    if(!source_script_context())return false;
    uint32_t a=ab.actor;
    ab.resume_cursor=u32(a+0x72f8);ab.resume_slot=u8(a+0x72fd);
    ab.resume_depth=u8(a+0x734c);
    memcpy(ab.resume_stack,(void*)(GB+a+0x7350),sizeof ab.resume_stack);
    ab.resume_valid=true;return true;
}
static bool restore_selected_checkpoint(void) {
    uint32_t a=ab.actor;
    if(!ab.resume_valid)return false;
    put32(a+0x72f8,ab.resume_cursor);
    *(uint8_t*)(GB+a+0x72fc)=1;*(uint8_t*)(GB+a+0x72fd)=ab.resume_slot;
    *(uint8_t*)(GB+a+0x734c)=ab.resume_depth;
    memcpy((void*)(GB+a+0x7350),ab.resume_stack,sizeof ab.resume_stack);
    put32(a+0x7300,0);
    /* 82F80 treats +36A as an interrupt-script snapshot. We have explicitly
     * returned from that script to selected group1, so release its marker. */
    *(uint8_t*)(GB+ab.record+0x36a)=0;
    ab.script_finished=false;
    return source_script_context();
}
static bool source_script_recover(void) {
#if WATER_ABYSSAL_NATURAL_ROOT
    /* GU owns its full call stack and interrupt snapshot. A supported water
     * reaction completes through source_complete; never restore a playlist PC. */
    ab.script_recoveries++;
    return ab.script_started;
#endif
    /* A completed supported reaction resumes after the interrupted request.
     * Do not roll back HP, target XYZ, movement, or model-clock state. */
    if(!ab.script_started)return source_script_begin(1);
    if(!restore_selected_checkpoint())return false;
    ab.script_recoveries++;
    event("supported water reaction -> saved selected EMC continuation (limited policy)");
    return true;
}
 static bool source_event_handoff(void) {
    /* Native7E2A4 (encounter5/0) and7F8A4..7F9A8 (state6/0) save the
     * selected continuation at73B4..B8 without replacing its call stack.
     * These event actions are outside this limited delivery. Accept only
     * the untouched, byte-matched event entry and matching saved checkpoint.
     * Preserve native state/rate/HP/position. This does NOT play the full
     * encounter or state-transition animation, nor enable a full AI root. */
    const uint8_t encounter[]={0x0c,0,0x0c,1,2,0x42,0,0,5,0x13,0x42,0xff,
        0,5,4,0,5,9,0x0c,2,0,2,1,0,1,0,0x0c,0xff,0xff};
    const uint8_t state[]={0x0c,0,0x0c,1,2,0x42,0,0,5,0x13,0x42,0xff,
        0x14,0x29,0,5,9,0x0c,2,0,2,1,0,1,0,0x0c,0xff,0xff};
    uint32_t a=ab.actor;unsigned group=u8(a+0x72fc);
    if(!ab.resume_valid || (group!=5 && group!=6) || u8(a+0x72fd)!=0)return false;
    const uint8_t *entry=group==5?encounter:state;
    size_t bytes=group==5?sizeof encounter:sizeof state;
    uint32_t root=read32(a+0x72f4),table=read32(root+4*group),script=read32(table);
    if(!span(script,bytes) || memcmp((void*)(GB+script),entry,bytes) ||
       u32(a+0x72f8)!=script || u8(a+0x73b4)!=1 ||
       u8(a+0x73b5)!=ab.resume_slot || u32(a+0x73b8)!=ab.resume_cursor ||
       u8(a+0x734c)!=ab.resume_depth ||
       (ab.resume_depth && memcmp((void*)(GB+a+0x7350),ab.resume_stack,8)))return false;
    if(!restore_selected_checkpoint())return false;
    if(group==5)ab.encounter_handoffs++;else ab.state_handoffs++;
    event(group==5?"native encounter EMC5,0 -> matching saved selected continuation (limited policy)":
        "native state EMC6,0 -> matching saved selected continuation; native state/rate preserved (limited policy)");
    if(group==6 && log_line && ab.state_handoffs<=8)
        log_line("[WaterAbyssal] state handoff=%u cycles=%u native_state=%u status=%.3f saved_slot=%u depth=%u cursor=%08x\n",
            ab.state_handoffs,ab.combat_cycles,u8(ab.record+0x518),f32(ab.record+0x38c),
            ab.resume_slot,ab.resume_depth,ab.resume_cursor);
    return true;
}
static bool source_target(void) {
    /* The selected subchains omit their full root's opcode1 target setup.
     * Reuse the actual root0/14 arguments and its original GU handler862CC.
     * Mode1 retains a valid target, otherwise C6E14/C5B14 acquire one; the
     * same handler refreshes slot0 through C46C8. No injected hunter XYZ.
     * Native acquisition may find no eligible target; keep its result and
     * retry on the next decision, rather than faulting on a gameplay state. */
    const uint8_t prefix[]={0x43,0,0x0a,0,0x0a,1,1,1,0,0,0,0};
    uint32_t a=ab.actor,root=read32(a+0x72f4),table=read32(root);
    uint32_t script=read32(table+14*4),r=0;
    return span(script,sizeof prefix) &&
        !memcmp((void*)(GB+script),prefix,sizeof prefix) &&
        invoke(0x862cc,a,script+8,1,0,&r);
}
static bool source_complete(void) {
    /* Source25B5734 -> water mode2 -> 25A0D88 -> rec+9C bit40 ->
     * 25B5588(native0/4 or0/5) -> 25A3F18(think requested).
     * GU816D0 is the exact corresponding status-byte {2,3} predicate;
     * rec+1A8 bit40 is used by GU75224's equivalent continuation branch.
     * Do not call75224 (forces land), or interpret 4/5 as EMC slot indexes. */
    uint32_t a=ab.actor,r=0;
    if(!invoke(0xbc8b0,a,2,0,0,&r) || !invoke(0x816d0,a,0,0,0,&r))return false;
    unsigned action=r && (u8(ab.record+0x1a8)&0x40)?5:4;
    uint32_t args[]={a,0,action,2,0};
    if(!call(0x76154,args,5,NULL,0,&r) || u8(a+0x73e0)!=0 ||
       u8(a+0x73e1)!=action || !invoke(0x82510,a,0,0,0,&r))return false;
    ab.state=AB_SOURCE_REST;ab.phase=0;ab.rest_action=action;ab.resumes++;
    event("source completion -> native0,4/5 rest and native think request");
    return true;
}
static bool source_script_begin(unsigned slot) {
    /* Development order: SOURCE1/1 (prepare/approach), then1/0 (turn/attack).
     * This selected test order is NOT source weighted natural selection.
     * Selected SOURCE subchain1/0 calls original1/41 then7/0. Reuse loaded
     * GU commands byte-for-byte; neither synthesize scripts nor replace their
     * conditions. Full root0/14 remains closed until its actions are covered.
     * Native stack/cursor survive each action and are resumed by82DDC.
     * The two selected subchains repeat; this does not enable root0/14. */
    const unsigned char entries[][6]={{0x14,41,0,7,0,0xff},{0x14,49,0,5,2,0xff}};
    const unsigned char turn[]={0x16,0,0,0x16,1,4,0,5,28,0x16,2,0,5,1,0x16,0xff,0xff};
    const unsigned char prepare[]={0x0a,0,0x0a,1,1,0,5,1,0x0a,2,0,5,4,0x0a,0xff,0xff};
    const unsigned char *entry=NULL;size_t entry_bytes=6;
#if WATER_ABYSSAL_ATTACK_EXPANSION
    const unsigned char e4[]={0x14,41,0,5,3,0xff};
    const unsigned char e31[]={0x14,41,0,7,27,0xff};
    /* Original EMC1/3, including its five height-query branches. Filled
     * from the pinned GU/source-matching program by the expansion tool. */
    if(slot==4)entry=e4;
    else if(slot==31)entry=e31;
    else if(slot==3){entry=ab_attack_emc3;entry_bytes=sizeof ab_attack_emc3;}
    else if(slot==2){entry=ab_attack_emc2;entry_bytes=sizeof ab_attack_emc2;}
    else if(slot==12){entry=ab_attack_emc12;entry_bytes=sizeof ab_attack_emc12;}
    else if(slot==24){entry=ab_attack_emc24;entry_bytes=sizeof ab_attack_emc24;}
    else if(slot==25){entry=ab_attack_emc25;entry_bytes=sizeof ab_attack_emc25;}
    else if(slot==22){entry=ab_attack_emc22;entry_bytes=sizeof ab_attack_emc22;}
    else if(slot==32){entry=ab_attack_emc32;entry_bytes=sizeof ab_attack_emc32;}
    else if(slot==10){entry=ab_attack_emc10;entry_bytes=sizeof ab_attack_emc10;}
    else if(slot==17){entry=ab_attack_emc17;entry_bytes=sizeof ab_attack_emc17;}
    else if(slot==46){entry=ab_attack_emc46;entry_bytes=sizeof ab_attack_emc46;}
    else if(slot==64){entry=ab_attack_emc64;entry_bytes=sizeof ab_attack_emc64;}
    else if(slot==65){entry=ab_attack_emc65;entry_bytes=sizeof ab_attack_emc65;}
    else if(slot==74){entry=ab_ranged_emc74;entry_bytes=sizeof ab_ranged_emc74;}
    else if(slot==75){entry=ab_ranged_emc75;entry_bytes=sizeof ab_ranged_emc75;}
    else if(slot==77){entry=ab_ranged_emc77;entry_bytes=sizeof ab_ranged_emc77;}
    else if(slot==11){entry=ab_ranged_emc11;entry_bytes=sizeof ab_ranged_emc11;}
    else if(slot==78){entry=ab_ranged_emc78;entry_bytes=sizeof ab_ranged_emc78;}
    else if(slot==83){entry=ab_ranged_emc83;entry_bytes=sizeof ab_ranged_emc83;}
    else
#endif
    if(slot<=1)entry=entries[slot];
    if(!entry)return false;
    const unsigned char *branch=slot==1?prepare:turn;
    size_t branch_bytes=slot==1?sizeof prepare:sizeof turn;
    unsigned helper_slot=slot==1?49:41,helper_return=2;
#if WATER_ABYSSAL_ATTACK_EXPANSION
    if(slot==11) {
        branch=ab_attack_emc10;branch_bytes=sizeof ab_attack_emc10;
        helper_slot=10;helper_return=8;
    }
#endif
    uint32_t a=ab.actor,root=read32(a+0x72f4),table=read32(root+4);
    uint32_t script=read32(table+slot*4),helper=read32(table+helper_slot*4);
    if(!span(root,8) || !span(table,(slot+1>50?slot+1:50)*4) ||
       !span(script,entry_bytes) || !span(helper,branch_bytes) ||
       memcmp((void*)(GB+script),entry,entry_bytes) ||
       memcmp((void*)(GB+helper),branch,branch_bytes))return false;
    put32(a+0x72f8,script);
    *(uint8_t*)(GB+a+0x72fc)=1;*(uint8_t*)(GB+a+0x72fd)=(uint8_t)slot;
    *(uint8_t*)(GB+a+0x734c)=0;
    const float delay=0;memcpy((void*)(GB+a+0x7300),&delay,4);
    ab.script_begin=script;ab.script_end=script+(uint32_t)entry_bytes-1;
    ab.script_helper=helper;ab.script_helper_end=helper+(uint32_t)branch_bytes;
    ab.script_helper_slot=helper_slot;ab.script_helper_return=helper_return;
    ab.selected_script=slot;
    ab.script_started=true;ab.script_finished=false;
    if(!source_script_checkpoint())return false;
    if(log_line && ab.events<96)log_line("[WaterAbyssal] selected unchanged EMC1/%u bytes=%u helper=1/%u\n",
        slot,(unsigned)entry_bytes,slot==1?49:41);
    event("selected original EMC subchain started; full natural root remains disabled");
    return true;
}
static void source_rest(void) {
    /* Control flow from native handlers241F628/241F6D8, not scripts0/4,5.
     * 25B9058 only installs when the clip differs; same-clip re-entry MUST
     * preserve playback, blend and native completion instead of frame reset.
     * Source0/4 enables the retained weighted neck follow each update. */
    uint32_t a=ab.actor,r=0;
    unsigned action=u8(a+0x73e1),clip=action==4?40:54;
#if WATER_ABYSSAL_NATURAL_ACTIONS
    if(action==4)*(uint8_t*)(GB+a+30024)=1;
#endif
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           (u16(a+0x4b4)!=clip && !play(clip,3,action==4?40:30))) {
            block("source native0,4/5 rest entry unavailable");return;
        }
        ab.phase=1;event("source native0,4/5 rest: clip40/54 retained or installed once");
    } else {
        if(!invoke(0xb0a84,a,0,0,0,&r)) {
            block("source native0,4/5 rest completion unavailable");return;
        }
        if(r) {
            ab.completions++;
            if(!source_complete())block("source rest continuation unavailable");
        }
    }
}
static uint32_t current_turn_table(void) {
    return turn_data+(u8(ab.actor+0x73e1)==4?64:0);
}
static bool turn_select_table(uint32_t table,int16_t delta) {
    uint32_t r=0;
    if(!invoke(0x77370,ab.actor,table,(uint32_t)(int32_t)delta,0,&r))return false;
    ab.motions++;return true;
}
static bool turn_step(uint32_t table) {
    uint16_t yaw=u16(ab.record+0x54),target=u16(ab.record+0x200);
    int16_t delta=(int16_t)(target-yaw);
    unsigned flags=u16(ab.record+0x336);
    bool small=u8(ab.record+0x338)!=0;
    float begin=small?0:f32(table),end=small?f32(table+8):f32(table+4);
    bool window=small?end>0:(begin!=0 || end!=0);
    if(!window)end=f32(ab.actor+0x504);
    float rate=f32(ab.actor+0x50c),previous=f32(ab.actor+0x4fc);
    unsigned base=ab_source_turn_base(begin,end,u16(table+(small?14:12)),rate);
    float fraction=window?ab_source_turn_fraction(begin,end,previous,f32(ab.actor+0x500),
        f32(ab.actor+0x504),f32(ab.actor+0x508)):1;
    unsigned speed=ab_source_turn_speed(base,delta,flags,end,previous,rate,fraction);
    put32(ab.record+0x54,ab_source_turn_yaw(yaw,target,flags,speed,f32(ab.actor+0x1c)));
    return true;
}
static bool turn_begin(uint32_t table,unsigned flags,int offset) {
    /* 25BC54C mode0. Use the selected animation cursor, including its
     * nonzero start frame; GU's bit200 elapsed clock starts at zero. */
    float dx=f32(ab.record+0x1d0)-f32(ab.record+64);
    float dz=f32(ab.record+0x1d8)-f32(ab.record+72);
    uint16_t target=(uint16_t)((int32_t)(atan2f(dx,dz)*10430.3779296875f+0.5f)+offset);
    uint16_t bits=(uint16_t)flags;
    memcpy((void*)(GB+ab.record+0x336),&bits,2);
    *(uint8_t*)(GB+ab.record+0x338)=0;
    put32(ab.record+0x200,target);
    uint32_t r=0;
    return turn_select_table(table,(int16_t)(target-u16(ab.record+0x54))) &&
        turn_step(table) && (!u8(ab.record+0x338) || (flags&8) ||
        invoke(0xc0644,ab.actor,0,0,0,&r));
}
static bool turn_update(uint32_t table,bool *complete) {
    uint32_t a=ab.actor,r=0;*complete=false;
    /* 25BC71C: wait through blend, except bit1 or the final partial tick.
     * This gates completion/reselection as well as the angular step. */
    float blend=f32(a+0x4f4);
    if(blend>0 && !(u32(a+0x13c0)&1) && blend-f32(a+0x1c)>=0)return true;
    if(!turn_step(table) || !invoke(0xb0a84,a,0,0,0,&r))return false;
    if(r) {
        int16_t delta=(int16_t)(u16(ab.record+0x200)-u16(ab.record+0x54));
        unsigned remaining=delta<0?(unsigned)-(int32_t)delta:(unsigned)delta;
        bool small=u8(ab.record+0x338)!=0;
        float begin=small?0:f32(table),end=small?f32(table+8):f32(table+4);
        if((small && end<=0) || (!small && begin==0 && end==0))end=f32(a+0x504);
        unsigned base=ab_source_turn_base(begin,end,u16(table+(small?14:12)),f32(a+0x50c));
        if(remaining>base && !(u16(ab.record+0x336)&0x40)) {
            if(!turn_select_table(table,delta))return false;
        } else *complete=true;
    }
    return !u8(ab.record+0x338) || (u16(ab.record+0x336)&8) ||
        invoke(0xc0644,a,0,0,0,&r);
}
static void source_turn(void) {
    /* Source2420E9C parameters0 (5/1) and1 (5/28);2421570 parameter0
     * (5/4) uses the original alternate1003C840 table, same turn/height body.
     * Parameter1 takes
     * its velocity snapshot once and moves before the shared turn update.
     * Host primitives choose source56/51/52 and own frame-window/rate queries.
     * This adapter is not an independent animation/movement clock. */
    uint32_t a=ab.actor,r=0;
    bool retreat=u8(a+0x73e1)==28;
    if(!invoke(0xc46c8,a,0,0,0,&r)) {block("native water turn target refresh unavailable");return;}
    if(ab.phase==0) {
        /* GU target slot0 and its angle encoding; no target relocation or
         * model-origin lookup. Source also snapshots desired yaw at entry. */
        if(!turn_begin(current_turn_table(),1,0)) {block("native dynamic water turn entry unavailable");return;}
        if(retreat) {
            /* Original205D138 ->205D76C: rotate local(0,0,-5) by
             * SNAPSHOT target yaw; do not follow a newly moved hunter.
             * Original25BDC5C applies this source vector to record XYZ;
             * the unchanged native scene update still resolves collision. */
            float angle=((float)u16(ab.record+0x200)*6.2831854820251465f)*0.0000152587890625f;
            ab.retreat_vector[0]=-5.0f*sinf(angle);
            ab.retreat_vector[1]=0;
            ab.retreat_vector[2]=-5.0f*cosf(angle);
            ab.retreat_remaining=40;ab.retreat_stopped=false;
        }
        ab.phase=1;event(retreat?"source5,28: source turn plus snapshot retreat-5, budget40":
            u8(a+0x73e1)==4?"source5,4: original table1003C840, clips56/38/39":
            "source5,1: original table1003C800, clips56/51/52");
        return;
    }
    if(retreat && !ab.retreat_stopped) {
        float dt=f32(a+0x1c)*AB_SOURCE_TIME_FACTOR;
        for(unsigned i=0;i<3;i++) {
            float next=fmaf(ab.retreat_vector[i],dt,f32(ab.record+64+4*i));
            memcpy((void*)(GB+ab.record+64+4*i),&next,4);
        }
        ab.retreat_remaining-=dt;
        /* Source truncates remaining to signed int before testing <=0. */
        if((int32_t)ab.retreat_remaining<=0)ab.retreat_stopped=true;
    }
    bool complete=false;
    if(!turn_update(current_turn_table(),&complete)) {block("native dynamic water turn update unavailable");return;}
    if(complete) {
        ab.completions++;
        if(!source_complete())block("source turn continuation unavailable");
        return;
    }
    float clock=f32(a+0x1c),y=f32(ab.record+68),target=f32(ab.record+0x1d4);
    float speed=u8(ab.record+0x338)?AB_TURN_SMALL_SPEED:AB_TURN_LARGE_SPEED;
    /* No guessed vertical speed, extra integrator or correction of model Y. */
    float next=ab_source_height(y,target,speed,clock);
    memcpy((void*)(GB+ab.record+68),&next,4);
}
static void source_approach(void) {
    /* Source24210BC:5/2=(0,0),5/10=(1,0),5/31=(4,0),5/32=(4,1).
     * GU owns animation/root/collision updates;
     * these retained helpers measure actual record XYZ progress, not a new
     * requested-velocity integrator. In particular never invoke 954A68 here:
     * the normal model update already consumes that root interval once. */
    uint32_t a=ab.actor,r=0;unsigned action=u8(a+0x73e1);
#if WATER_ABYSSAL_NATURAL_ACTIONS
    *(uint8_t*)(GB+a+30024)=1; /* Source2421118. */
#endif
    if(!invoke(0xc46c8,a,0,0,0,&r)) {block("native water approach target refresh unavailable");return;}
    if(ab.phase==0) {
        float offset=-360.0f;
#if WATER_ABYSSAL_NATURAL_ACTIONS
        if(action==10 || action==31 || action==32)offset=0;
#endif
        /* 78B88 calls BECF0 and scales this offset internally, just like
         * source25BB8E8 ->25AD3CC. Passing an already scaled value doubles it. */
        if(!play(action==32?48:55,1,20) || !source_progress_init(0x12,offset,&r)) {
            block("native source5,2 approach entry unavailable");return;
        }
#if WATER_ABYSSAL_NATURAL_ACTIONS
        /* Source24211D4 parameter1 replaces the distance budget with700.
         * 25BB8E8 rec320 and GU78B88 rec1F0 are the verified progress fields. */
        if(action==10 || ((action==31 || action==32) && f32(ab.record+0x1f0)>700)) {
            float budget=700;memcpy((void*)(GB+ab.record+0x1f0),&budget,4);
        }
#endif
        ab.phase=1;event("source5,2/10/31/32: native approach budget initialized once");
    } else if(ab.phase==1) {
        if(!source_progress_step(0,0x80,&r)) {
            block("native source5,2 progress unavailable");return;
        }
        if(!r)return;
        /* Source25B9780 ->22775B0 waits while blend>0, even after arrival.
         * GU B0A8C is the matching actor+4F4 predicate. No guessed delay. */
        if(!invoke(0xb0a8c,a,0,0,0,&r)) {
            block("native source5,2 blend query unavailable");return;
        }
        if(r)return;
        if(!play(47,1,40)) {block("native source5,2 deceleration unavailable");return;}
        ab.phase=2;event("source5,2: progress complete and blend clear -> motion47 once");
    } else {
        if(!invoke(0xb0a84,a,0,0,0,&r)) {
            block("native source5,2 completion unavailable");return;
        }
        if(!r)return;
        ab.completions++;
        if(!source_complete())block("source approach continuation unavailable");
    }
}
#if WATER_ABYSSAL_ATTACK_EXPANSION
/* Source handlers24214B8,24277F0 and2424020. Shared GU clock, collision,
 * attackEx slots and animation layers; no per-frame allocation or replay. */
static bool frame_at(float frame,bool *reached) {
    uint32_t r=0,args[]={ab.actor,1,0};float fp[]={frame,0};
    if(!call(0xb0a24,args,3,fp,2,&r))return false;
    *reached=r!=0;return true;
}
static bool layer_weight(float weight) {
    uint32_t r=0,args[]={ab.actor};
    /* Native GU secondary-channel weight, verified53A454. Primary blending
     * is owned by the native model; do not guess source->GU field offsets. */
    return call(0x53a454,args,1,&weight,1,&r);
}
static bool frame_crossed(float frame,bool *crossed) {
    uint32_t r=0,args[]={ab.actor,0,0};float fp[]={frame,0};
    /* Source25B9418 mode0: interval crossing, NOT mode1's >= predicate.
     * Native B0A24 preserves previous/current samples and loop handling. */
    if(!call(0xb0a24,args,3,fp,2,&r))return false;
    *crossed=r!=0;return true;
}
static bool charge_pitch(void) {
    /* Source record+90 -> GU record+50; preserve exact half-turn exception. */
    uint16_t pitch=u16(ab.record+0x50);
    if(pitch>0x1000 && pitch<0x8000)put32(ab.record+0x50,0x1000);
    else if(pitch>0x8000 && pitch<0xf000)put32(ab.record+0x50,0xf000);
    return true;
}
static bool charge_yaw(float begin,float end) {
    uint32_t r=0,args[]={ab.actor,0x8000};float fp[]={begin,end};
    return call(0x76e8c,args,2,fp,2,&r);
}
static void source_approach_attack(void) {
    /* Source2426900 params0..6, requests7/17..22 and7/28. Retain its10-frame gate,
     * flags10 progress and92-frame fallback, followed by the actual source
     * successor. GU owns movement, clock and request side effects. */
    uint32_t a=ab.actor,r=0;unsigned act=u8(a+0x73e1);
    if(ab.phase==0) {
        float offset=act==17?-1300.0f:act==28?-620.0f:
            act==38 || act==45 || act==46 || act==47?-800.0f:-820.0f;
        if(!invoke(0xbc8b0,a,2,0,0,&r) || !play(58,1,10) ||
           !attack_arm(0,37,0) || !source_progress_init(0x10,offset,&r)) {
            block("source approach-attack entry unavailable");return;
        }
        ab.phase=1;unsigned bit=act==28?15:act==38?20:act==45?21:act==46?22:act==47?23:9+act-17;
        bool first=(ab.action_seen&(1u<<bit))==0;ab.action_seen|=1u<<bit;
        if(log_line && (first || ab.events<96))log_line(
            "[WaterAbyssal] approach entered=7/%u clip=58 offset=%.0f seen=%04x\n",
            act,offset,ab.action_seen);
        return;
    }
    if(ab.phase==1) {
        bool reached=false;
        if(!frame_at(10,&reached)){block("source approach-attack early gate unavailable");return;}
        if(!reached)return;
        if(!source_progress_step(0,0x40,&r)){block("source approach-attack progress unavailable");return;}
        bool progress=r!=0;
        if(!progress && !frame_at(92,&reached)){block("source approach-attack late gate unavailable");return;}
        if(!progress && !reached)return;
        float exit_frame=f32(a+0x500);
        if(act==17) {
            /* Source stays in THIS handler:77 starts at50; do not substitute
             * request7/0, whose early aiming and start frame are different. */
            if(!play_at(77,1,20,50) || !attack_arm(0,1,0)) {
                block("source approach58 ->77 start50 unavailable");return;
            }
            ab.phase=2;
        } else {
            const unsigned successors[]={1,2,3,9,10};
            unsigned next=act==28?27:act==38?11:act==45?42:act==46?39:act==47?43:successors[act-18];
            /* GU76A58 is the retained death-guarded immediate successor:
             * native76154 mode1 plus73EA notification. No think request,
             * rest, EMC cursor change or manually written action identity. */
            if(!invoke(0x76a58,a,7,next,0,&r) ||
               u8(a+0x73e0)!=7 || u8(a+0x73e1)!=next) {
                block("source approach-attack successor unavailable");return;
            }
        }
        if(log_line && ab.events<96)log_line(
            "[WaterAbyssal] approach exit=7/%u reason=%s frame=%.2f successor=%u/%u phase=%u\n",
            act,progress?"progress":"frame92",exit_frame,u8(a+0x73e0),u8(a+0x73e1),ab.phase);
        return;
    }
    if(!invoke(0xb0a84,a,0,0,0,&r)){block("source approach77 completion unavailable");return;}
    if(r) {
        ab.completions++;
        if(!source_complete())block("source approach77 continuation unavailable");
    }
}
static void source_charge_attack(void) {
    /* Original2424378 parameters0 (7/4),2 (7/8),3 (7/29). Root displacement and
     * collision run in the regular GU model/scene tick; never consume roots
     * here. No timer replaces original motion-complete/progress queries. */
    uint32_t a=ab.actor,r=0;unsigned act=u8(a+0x73e1);
    bool variant=act==8,feint=act==29,crossed=false;
    if(ab.phase==0) {
        float offset=variant || feint?0:-720;
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           !invoke(0xbd494,a,(uint32_t)(int32_t)-10,0,0,&r) ||
           !invoke(0xc46c8,a,0,0,0,&r) || !source_progress_init(0x12,offset,&r) ||
           !play(feint?57:70,1,10)) {block("source charge entry unavailable");return;}
        /* Original parameter2 stores this snapshot; no read exists in the
         * source species handler range. Retain it privately, not at guessed
         * host actor offsets. The native progress helper owns its own XYZ. */
        for(unsigned i=0;i<3;i++)ab.charge_origin[i]=f32(ab.record+64+4*i);
        ab.phase=feint?6:1;unsigned bit=feint?16:variant?8:7;
        bool first=(ab.action_seen&(1u<<bit))==0;ab.action_seen|=1u<<bit;
        if(log_line && (first || ab.events<96))log_line(
            "[WaterAbyssal] expansion entered=7/%u clip=%u parameter=%u offset=%.0f seen=%05x attacks=%u\n",
            act,feint?57:70,feint?3:variant?2:0,offset,ab.action_seen,ab.attacks);
        event("source charge: original progress budget, native stamina cost, one motion install");return;
    }
    if(ab.phase==6 && feint) {
#if WATER_ABYSSAL_NATURAL_ACTIONS
        *(uint8_t*)(GB+a+30024)=1; /* Source24246B8, before the69 subphase. */
#endif
        bool reached=false;
        if(!source_progress_step(0,0x80,&r) || !charge_pitch() || !frame_at(64,&reached) ||
           (reached && !invoke(0x76cc4,a,48,0,0,&r)) || !frame_crossed(116,&crossed)) {
            block("source57 preparation progress/aim unavailable");return;
        }
        /* Source stays in phase1 with a subphase byte. Keep that subphase
         * privately rather than writing a guessed GU species-record offset. */
        if(crossed) {
            if(!play(69,0,4)){block("source57 ->69 unavailable");return;}
            ab.phase=1;event("source57 crossed116 ->69; paired attacks wait for69 frame90");
        }
        return;
    }
    if(ab.phase==1) {
        if(!source_progress_step(0,0x80,&r) || !charge_pitch() ||
           !frame_crossed(feint?90:42,&crossed)) {block("source charge update unavailable");return;}
        if(crossed && (!attack_arm(0,3,0x0b) || !attack_arm(1,19,0x23))) {
            block("source charge paired attacks unavailable");return;
        }
        if(!invoke(0xb0a84,a,0,0,0,&r)){block("source charge motion completion unavailable");return;}
        if(r) {
            if(!play(71,0,0)){block("source charge ->71 unavailable");return;}
            ab.phase=2;event(feint?"source69 complete -> looping71; wait for actual progress":
                "source70 complete -> looping71; wait for actual progress");
        }
        return;
    }
    if(ab.phase==2) {
        if(!source_progress_step(0,0x80,&r)) {block("source71 charge progress unavailable");return;}
        if(r) {
            if(!play(variant?73:72,1,8)){block("source71 followup unavailable");return;}
            ab.phase=3;event(variant?"source71 progress complete ->73 variant":"source71 progress complete ->72 recovery");
        }
        charge_pitch();return;
    }
    if(ab.phase==3 && variant) {
        if(!charge_yaw(40,80) || !frame_crossed(8,&crossed)) {block("source73 early turn/query unavailable");return;}
        if(crossed && (!invoke(0x7e048,a,0,0,0,&r) || !attack_arm(0,40,0x10))) {
            block("source73 early attack switch unavailable");return;
        }
        if(!frame_crossed(16,&crossed) || (crossed && !invoke(0x7e048,a,1,0,0,&r)) ||
           !frame_crossed(180,&crossed)) {block("source73 paired slot/query unavailable");return;}
        if(crossed && (!attack_arm(0,3,0x0b) || !attack_arm(1,19,0x23))) {
            block("source73 late paired attack unavailable");return;
        }
        if(!invoke(0xb0a84,a,0,0,0,&r)){block("source73 completion unavailable");return;}
        if(r) {
            if(!play(72,1,8)){block("source73 ->72 unavailable");return;}
            ab.phase=5;event("source73 complete ->72 final attack/recovery");
        }
        return;
    }
    if(!frame_crossed(8,&crossed)) {block("source72 attack query unavailable");return;}
    if(crossed && (!invoke(0x7e048,a,0,0,0,&r) || !attack_arm(0,39,0x10))) {
        block("source72 attack switch unavailable");return;
    }
    if(!frame_crossed(16,&crossed) || (crossed && !invoke(0x7e048,a,1,0,0,&r)) ||
       !charge_yaw(60,130) || !invoke(0xb0a84,a,0,0,0,&r)) {
        block("source72 turn/completion unavailable");return;
    }
    if(r) {
        if(!clear_attack()){block("source charge final cleanup unavailable");return;}
        ab.completions++;
        if(!source_complete())block("source charge continuation unavailable");
    }
}
/* Source21878C0/27B888C is a stationary uShell003 collider. GU230 is a
 * projectile and must not stand in for it. Use native static class231 with
 * private source HDS/HTS variants; keep its allocator/manager/lifecycle. */
static bool source_static_shell(unsigned kind,uint32_t serial,
                                const float *position,const float *previous) {
    uint32_t manager=read32(MAIN+0x1892550),request=0,r=0;
    /* Source rec+BCC = slot0 serial (source slot+0C); native slot+34.
     * Reuse that hit serial so body and close shell share the original hit. */
    if(kind!=3 && kind!=4 && kind!=8)return false;
    if(!manager || !invoke(0x3faf28,64,16,0,0,&request) || !span(request,64))return false;
    memset((void*)(GB+request),0,64);
    put32(request,MAIN+0x17556a0);put32(request+4,231);
    put32(request+8,kind==3?AB_SHELL003_03:kind==4?AB_SHELL003_04:AB_SHELL003_08);
    put32(request+12,ab.actor);
    /* Source21878C0 places the collider at boneFF's world translation.
     * Its caller's (-150,0,150/280) is used by the separate cosmetic event;
     * the shell constructor does NOT consume that vector. Keep native
     * owner-origin placement instead of incorrectly offsetting its collider. */
    memcpy((void*)(GB+request+16),position?position:(void*)(GB+ab.record+64),12);
    uint16_t hit=(uint16_t)serial;memcpy((void*)(GB+request+60),&hit,2);
    /* Manager consumes and frees the request even on allocation failure.
     * Do not retain, free or update it from this module after submission. */
    if(!invoke(0x48c4f0,manager,request,0,0,&r))return false;
    if(!span(r,5720))return false;
    if(previous)memcpy((void*)(GB+r+4096),previous,12);
    /* Source timer100, plus native collision flags2 (not class231's1F).
     * Creation initialized the owner/resources; rearm this slot using the
     * native constructor and the already-bound private source collision row.
     * It owns source start20/10, duration10 and radius600/500 respectively. */
    float lifetime=100.;memcpy((void*)(GB+r+5652),&lifetime,4);
    uint32_t ignored=0;
    uint32_t args[]={r,0,(kind==3?AB_SHELL003_03_ROW:kind==4?AB_SHELL003_04_ROW:AB_SHELL003_08_ROW),UINT32_MAX,7,2,hit};
    /* Source27B888C selects type7, flags2. Native4A2790 already applies
     * the owner's enemy damage multiplier;43B51C adds hunter-only rules. */
    if(!call(0x4a2790,args,7,NULL,0,&ignored))return false;
    ab.electrical_shells++;
    if(log_line && ab.electrical_shells<=12)log_line(
        "[WaterAbyssal] static shell clip=%u family=231 source_kind=%u native_result=%08x serial=%u stationary=1 source_collision=1\n",
        u16(ab.actor+0x4b4),kind,r,serial);
    return r!=0;
}
static bool source_close_shell(unsigned kind) {
    return source_static_shell(kind,u16(ab.record+0x998+0x34),NULL,NULL);
}
static bool source_electrical_state(uint32_t a,uint32_t *value) {
    /* Source24216A0 species69, including its exact precedence and count3.
     * Shared with the EMC predicate and continuous79's immediate successor. */
    uint32_t r=0;*value=0;
    if(!invoke(0x7ff90,a,0,0,0,&r))return false;
    if(r)return true;
    *value=1;if(!invoke(0x816d0,a,0,0,0,&r))return false;
    if(r)return true;
    *value=2;if(!invoke(0x8172c,a,0,0,0,&r))return false;
    if(r)return true;
    if(!invoke(0x9d428,a,3,0,0,&r))return false;
    *value=r<3?2:1;return true;
}
static bool area208_owned(void) {
    uint32_t object=area208.object,ref=area208.ref;
    return object && ref && read32(object)==area208.vtable &&
        read32(object+4972)==ref && (read32(ref+8)&255u)==AB_SHELL009_00 &&
        read32(ref+12)==area208.owner && (read32(object+4)&0xfeu)!=0xfeu;
}
static void area208_stop(void) {
    uint32_t object=area208.object,r=0;bool owned=area208_owned();
    memset(&area208,0,sizeof area208);
    if(owned)invoke(0x3fbed0,object,1,0,0,&r);
}
static bool source_area208_shell(unsigned parameter) {
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0,r=0;
    if(area208.object && !area208_owned())memset(&area208,0,sizeof area208);
    /* The previous source009 must have retired before another is issued.
     * Never overwrite a live native instance or leave an untracked collider. */
    if(area208.object || !manager ||
       !invoke(0x3faf28,64,16,0,0,&request) || !span(request,64))return false;
    memset((void*)(GB+request),0,64);
    put32(request,MAIN+0x17556a0);put32(request+4,231);
    put32(request+8,AB_SHELL009_00);put32(request+12,ab.actor);
    memcpy((void*)(GB+request+16),(void*)(GB+ab.record+64),12);
    put32(request+52,u32(ab.record+84));
    /* Source ctor259E47C proves record=actor+E30; source E70/EC4
     * are record40/94. Native selected-action tuple76154 ends in73E8,
     * matching source25A47B0's recEF/F0/F6 category/action/serial tuple. */
    uint16_t serial=u16(ab.actor+0x73e8);
    memcpy((void*)(GB+request+60),&serial,2);
    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5720))return false;
    area208.object=object;area208.owner=ab.actor;
    area208.ref=read32(object+4972);area208.vtable=read32(object);
    if(!invoke(0x4a2a50,object,0,0,0,&r)) {area208_stop();return false;}
    float origin[3];memcpy(origin,(void*)(GB+ab.record+64),12);
    if(ab_area208_init(&area208.sequence,parameter,serial,u16(ab.actor+0x4b4),
        origin,(int32_t)u32(ab.record+84),30)==AB_AREA208_INVALID) {area208_stop();return false;}
    if(log_line)log_line("[WaterAbyssal] source208 native231=%08x serial=%u single_object=1 max=30\n",object,serial);
    return true;
}
static void source_area208_attack(void) {
    uint32_t a=ab.actor,r=0;bool crossed=false;
    if(!ab.phase) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           !invoke(0xbd494,a,(uint32_t)(int32_t)-10,0,0,&r) || !play(208,1,20)) {
            block("source208 entry unavailable");return;
        }
        ab.phase=1;return;
    }
    if(!frame_crossed(220,&crossed) ||
       (crossed && !source_area208_shell(u8(a+0x73e1)==15?1:0)) ||
       !frame_crossed(230,&crossed) || (crossed && !attack_arm(0,10,3)) ||
       !frame_crossed(400,&crossed) || (crossed && !invoke(0x7e048,a,0,0,0,&r)) ||
       !invoke(0xb0a84,a,0,0,0,&r)) {block("source208 event/object boundary unavailable");return;}
    if(r) {ab.completions++;if(!source_complete())block("source208 continuation unavailable");}
}
static bool special_object_owned(const SpecialObject *s) {
    return s->object && s->ref && read32(s->object)==s->vtable &&
        read32(s->object+4972)==s->ref && read32(s->ref+12)==s->owner &&
        (read32(s->ref+8)&255u)==s->variant && (read32(s->object+4)&0xfeu)!=0xfeu;
}
static void special_object_stop(SpecialObject *s) {
    uint32_t object=s->object,entry=special_object_owned(s)?read32(s->vtable+328):0,r=0;
    memset(s,0,sizeof *s);
    if(entry>=MAIN)invoke(entry-MAIN,object,1,0,0,&r);
}
static void special_objects_stop(void) {
    for(unsigned i=0;i<32;i++)special_object_stop(&special_objects[i]);
}
/* Source220 uses native231 for001/54 and native230 for the three moving
 * objects. Native managers retain allocation, owner ref, hit/world queries,
 * FX children and retirement. Track only source-specific motion/phase. */
static bool special_object_create(unsigned family,unsigned kind,const float position[3],
        uint32_t yaw,uint32_t serial_argument) {
    SpecialObject *s=NULL;
    for(unsigned i=0;i<32;i++) {
        if(special_objects[i].object && !special_object_owned(&special_objects[i]))
            memset(&special_objects[i],0,sizeof special_objects[i]);
        if(!s && !special_objects[i].object)s=&special_objects[i];
    }
    if(!s)return false;
    bool stationary=family==1;
    unsigned variant=stationary?AB_SHELL001_54:family==50?AB_SHELL050_01:
        kind==0x49?AB_SHELL005_49:kind==0x4f?AB_SHELL005_4F:AB_SHELL005_4E;
    unsigned row=stationary?AB_SHELL001_54_ROW:family==50?AB_SHELL050_01_ROW:
        kind==0x49?AB_SHELL005_49_ROW:kind==0x4f?AB_SHELL005_4F_ROW:AB_SHELL005_4E_ROW;
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0,r=0;
    unsigned bytes=stationary?64:48;
    if(!manager || !invoke(stationary?0x3faf28:0x3f94a8,bytes,16,0,0,&request) || !span(request,bytes))return false;
    memset((void*)(GB+request),0,bytes);
    put32(request,MAIN+(stationary?0x17556a0:0x17554e8));
    put32(request+4,stationary?231:230);put32(request+8,variant);put32(request+12,ab.actor);
    memcpy((void*)(GB+request+16),position,12);
    put32(request+(stationary?52:36),yaw);
    uint16_t serial=(uint16_t)serial_argument;
    if(stationary)memcpy((void*)(GB+request+60),&serial,2);
    else {*(uint8_t*)(GB+request+44)=255;memcpy((void*)(GB+request+46),&serial,2);}
    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;
    *s=(SpecialObject){.object=object,.owner=ab.actor,.ref=read32(object+4972),
        .vtable=read32(object),.variant=variant,.stationary=stationary};
    ab_special_shell_init(&s->motion,kind,position,yaw,serial);
    memcpy((void*)(GB+object+64),position,12);
    memcpy((void*)(GB+object+4096),position,12);
    put32(object+4072,0);put32(object+4076,s->motion.yaw);put32(object+4080,0);
    uint32_t args[]={object,0,row,UINT32_MAX,0x1f,2,serial};
    if(!invoke(0x4a2a50,object,0,0,0,&r) || !call(0x4a2790,args,7,NULL,0,&r)) {
        special_object_stop(s);return false;
    }
    ab.electrical_shells++;
    if(log_line)log_line("[WaterAbyssal] source220 shell family=%u kind=%02x object=%08x row=%u yaw=%u serial=%u native_lifecycle=1 active=%u start=%.2f duration=%.2f shape=%08x group=%u area=%u\n",
        family,kind,object,row,(unsigned)(uint16_t)yaw,serial,u8(object+5037),
        f32(object+5124),f32(object+5128),u32(object+5164),u32(object+5168),u8(object+5039));
    return true;
}
/* DE em089_efx.c post_full: world posts go directly through53B500.
 * 6FF74 adds the owner's attach model and overrides world placement for
 * transform modes0..2. Submit pose in the request, before async creation. */
static bool source_fx_live(uint32_t handle) {
    /* 41F10 proof-effect identity;32A034 ends emission at phase+48=2.
     * Recycled cEffect/model allocations can also have live bits at+12. */
    if(!handle || read32(handle)!=MAIN+0x1731578 || read32(handle+48)==2)return false;
    unsigned life=read32(handle+12)&7u;
    return life==1 || life==2;
}
static uint32_t source_post_fx_pose(unsigned id,const float *position,
                                    const float *degrees,float scale) {
    uint32_t request=effect_scratch,r=0,handle=0;
    if(!request || !span(request,512) || !invoke(0x40b10,request,0,0,0,&r))return 0;
    if(position) {
        /* FU Tower45/Shen: 53B500 uses the actor for area only. A world
         * pose still needs its lifetime owner reference, independently of
         * model attachment. em046 virtual+130 is the native6BE88 getter. */
        if(!invoke(0x6be88,ab.actor,0,0,0,&r) || !r) {
            invoke(0x40b50,request,0,0,0,&r);return 0;
        }
        put32(request+208,r);
        put32(request+28,u32(request+28)|3u);
        memcpy((void*)(GB+request+192),position,12);
        put32(request+204,0);
    }
    if(degrees) {
        put32(request+20,u32(request+20)|2u);
        memcpy((void*)(GB+request+48),degrees,12);put32(request+60,0);
    }
    if(scale!=1) {
        put32(request+20,u32(request+20)|0x40000000u);
        for(unsigned i=0;i<3;i++)memcpy((void*)(GB+request+64+4*i),&scale,4);
        put32(request+76,0);
    }
    uint32_t args[]={ab.actor,read32(ab.actor+0xb624),2,id,request,read32(ab.actor+0xb628)};
    bool posted=position?call(0x53b500,args,6,NULL,0,&handle):
        invoke(0x6ff74,ab.actor,2,id,request,&handle);
    bool cleaned=invoke(0x40b50,request,0,0,0,&r);
    static unsigned samples[298];
    unsigned sample=id>=1100 && id<=1396?id-1100:297;
    if(log_line && samples[sample]++<2)
        log_line("[WaterFx] private id=%u handle=%08x bank=%08x mode=%u GU_hyper=%u world=%u scale=%.2f pos=(%.1f,%.1f,%.1f)\n",
            id,handle,read32(ab.actor+0xb624),u8(ab.record+442),u8(ab.actor+0xb720),position!=NULL,scale,
            position?position[0]:0,position?position[1]:0,position?position[2]:0);
    return posted && cleaned?handle:0;
}
static uint32_t source_post_fx(unsigned id,const float *position) {
    return source_post_fx_pose(id,position,NULL,1);
}
static void source_mouth_motion(uint32_t object) {
    float position[3],velocity[3],acceleration[3];
    memcpy(position,(void*)(GB+object+64),12);
    memcpy(velocity,(void*)(GB+object+4112),12);
    memcpy(acceleration,(void*)(GB+object+4128),12);
    memcpy((void*)(GB+object+4096),position,12);
    ab_shell_source_motion(position,velocity,acceleration,f32(object+28),
        9.999999747378752e-05f);
    memcpy((void*)(GB+object+64),position,12);
    memcpy((void*)(GB+object+4112),velocity,12);
}
static bool source_world_fx(unsigned id,const float position[3]) {
    uint32_t handle=source_post_fx(id,position);
    if(log_line)log_line("[WaterAbyssal] original world_fx id=%u accepted=%u native_lifetime=1 pos=(%.1f,%.1f,%.1f)\n",
        id,handle!=0,position[0],position[1],position[2]);
    return handle!=0;
}
#if WATER_ABYSSAL_NATURAL_ROOT
#include "water_abyssal_natural_fx.h"
#include "water_abyssal_break_fx.h"
#include "water_abyssal_native_models.h"
#include "water_abyssal_audio.h"
#include "water_abyssal_mouth_impact.h"
#endif
static void source_special220_attack(unsigned parameter) {
    uint32_t a=ab.actor,r=0;bool gates_ok=true;
#if WATER_ABYSSAL_NATURAL_ACTIONS
    *(uint8_t*)(GB+a+30024)=1; /* Source242C068, including entry. */
#endif
    /* Source25AD2B4 ->rec8AB; GU7FCBC ->rec36B. Both consumers
     * skip ordinary reaction selection and clear when no queued reaction
     * remains (25ABE3C /7F0CC). Retain the native setter, not a new flag. */
    if(!invoke(0x7fcbc,a,0,0,0,&r)){block("source220 native reaction guard unavailable");return;}
    AbSpecial220Gates gates={0};
    if(ab.phase==1)gates_ok=frame_crossed(110,&gates.cross110) &&
        frame_crossed(130,&gates.cross130) && frame_crossed(170,&gates.cross170);
    else if(ab.phase==2) {
        gates_ok=frame_crossed(190,&gates.cross190) && invoke(0xb0a84,a,0,0,0,&r);
        gates.motion_done=r!=0;
    }
    if(!gates_ok){block("source220 native event query unavailable");return;}
    AbSpecial220Rules rule=ab_special220_rules(ab.phase,gates);
    ab.phase=rule.phase_after;
    if(rule.events&AB220_ENTER) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           !invoke(0xbd494,a,(uint32_t)(int32_t)-15,0,0,&r) ||
           !play(220,0,4) || !attack_arm(0,62,0))block("source220 entry unavailable");
        return;
    }
    float position[3];memcpy(position,(void*)(GB+ab.record+64),12);position[1]-=1200;
    if(rule.events&AB220_FX110)source_world_fx(ABYSSAL_ATTACK_FX_101,position);
    if(rule.events&AB220_FX130)source_world_fx(ABYSSAL_ATTACK_FX_130,position);
    if(rule.events&AB220_SHELL170) {
        float position[3];memcpy(position,(void*)(GB+ab.record+64),12);position[1]-=1200;
        if(!special_object_create(1,0x54,position,0,UINT16_MAX))block("source220 stationary object unavailable");
        return; /* Original phase1 never falls through into190. */
    }
    if(rule.events&AB220_TRIPLE190) {
        /* Source242AEF8/242AFA4/242AFCC/242B004 refresh slot0 once,
         * before the three objects; keep the snapshot for the next action. */
        if(!invoke(0xc46c8,a,0,0,0,&r)){block("source220 triple target refresh unavailable");return;}
        float position[3];memcpy(position,(void*)(GB+ab.record+64),12);
        AbSpecial220Triple triple=ab_special220_triple(parameter,u16(ab.record+84),u16(a+0x73e8));
        /* boneFF is the actor's world transform anchor, not a skeleton bone.
         * 27AE5F4/25AF8E0 use that same world translation for zero local. */
        bool created=true;
        /* Source005's constructor27CF428 adds the owner's yaw to the
         * descriptor. Source050 receives an already-world yaw instead. */
        for(unsigned i=0;i<3;i++)created=special_object_create(triple.family,triple.kind,
            position,(uint16_t)(triple.yaw_offset[i]+(triple.family==5?u16(ab.record+84):0)),
            triple.serial_argument[i]) && created;
        float value=900;memcpy((void*)(GB+a+AB220_GU_FIELD),&value,4);
        if(!created){block("source220 triple native submission unavailable; source900 retained");return;}
    }
    if(rule.events&AB220_COMPLETE) {
        ab.completions++;if(!source_complete())block("source220 continuation unavailable");
    }
}
/* Source2426E24/2187BDC/27CEE30. The private FUP supplies bone3 and local
 * (0,-45,70), so native init places both collision and FX at the mouth.
 * No target is polled by the projectile: the original shot is not homing. */
static bool source_mouth_shell(unsigned kind) {
    if(kind!=0x47 && kind!=0x48)return false;
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0,ignored=0;
    if(!manager || !invoke(0x3f94a8,48,16,0,0,&request) || !span(request,48))return false;
    memset((void*)(GB+request),0,48);
    put32(request,MAIN+0x17554e8);put32(request+4,230);
    put32(request+8,kind==0x47?AB_SHELL005_47:AB_SHELL005_48);
    put32(request+12,ab.actor);
    memcpy((void*)(GB+request+16),(void*)(GB+ab.record+64),12);
    uint32_t angle[3]={u32(ab.record+80),u32(ab.record+84),0};
    memcpy((void*)(GB+request+32),angle,sizeof angle);
    *(uint8_t*)(GB+request+44)=255;
    uint16_t serial=UINT16_MAX;memcpy((void*)(GB+request+46),&serial,2);
    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;
    /* Source27CEE30's36/18 ticks belong to this private source updater.
     * Install them after the GU constructor, not through donor lifetime. */
    float native_life=f32(object+5676),life=kind==0x47?36.f:18.f;
    memcpy((void*)(GB+object+5628),&life,4);
    memcpy((void*)(GB+object+5676),&life,4);
    float velocity[3],acceleration[3];
    ab_shell_launch_vectors(angle,velocity,acceleration);
    memcpy((void*)(GB+object+4112),velocity,sizeof velocity);
    memcpy((void*)(GB+object+4128),acceleration,sizeof acceleration);
    /* Native target snapshot is retained for native callbacks, not steering. */
    memcpy((void*)(GB+object+5696),(void*)(GB+ab.record+0x1d0),12);
    uint32_t args[]={object,0,kind==0x47?AB_SHELL005_47_ROW:AB_SHELL005_48_ROW,UINT32_MAX,0x1f,2,serial};
    if(!call(0x4a2790,args,7,NULL,0,&ignored))return false;
    ab.electrical_shells++;
    if(log_line && ab.electrical_shells<=24)log_line(
        "[WaterAbyssal] mouth shell kind=%02x native=%08x bone=3 serial=FFFF life=%.1f native_life=%.3f native_dt=%.3f pos=(%.1f,%.1f,%.1f) source_motion=1 root=%08x native_hit_row=%d armed=%u shape=%08x group=%u hit_pending=%u effect0=%08x\n",
        kind,object,life,native_life,f32(object+28),f32(object+64),f32(object+68),f32(object+72),
        u32(object+4996),(int32_t)u32(object+5592),u8(object+5037),u32(object+5164),
        u32(object+5168),u8(object+5537),u32(object+5576));
    return true;
}
static void source_mouth_attack(void) {
    uint32_t a=ab.actor,r=0;unsigned action=u8(a+0x73e1);
    unsigned clip=action==67?93:action==73?221:94;
    float launch=clip==93?110:clip==94?90:108;
    bool reached=false,crossed=false;
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           !invoke(0xbd494,a,(uint32_t)(int32_t)-10,0,0,&r) ||
           !play(clip,0,clip==221?4:10)) {block("source mouth attack entry unavailable");return;}
        ab.phase=1;ab.followup_armed=false;
        event("source mouth attack entered; native projectile manager");return;
    }
    /* Original frame query mode2 is <, unlike mode1's >=. */
    if(f32(a+0x500)<50 && !invoke(0x76d64,a,384,384,0,&r)) {
        block("source mouth pitch/yaw aim unavailable");return;
    }
    if(!frame_crossed(launch,&crossed)){block("source mouth launch event unavailable");return;}
    if(crossed && !ab.followup_armed) {
        /* Source2428E84/24292A4/242AB6C refresh slot0 at emission.
         * Preserve the locked owner angles; this is not another aim step. */
        if(!invoke(0xc46c8,a,0,0,0,&r) || !source_mouth_shell(clip==94?0x48:0x47)) {
            block("source mouth target refresh or native shell creation failed");return;
        }
        ab.followup_armed=true;
    }
    /* Source2428DE8/24290E4/242AB10 ->25BB32C sets881 per update. */
    ab.water_pitch_hold=f32(a+0x500)<launch;
    if(action==69) {
        if(!frame_crossed(130,&reached)){block("source94 short exit unavailable");return;}
        if(!reached)return;
    } else {
        if(!invoke(0xb0a84,a,0,0,0,&r)){block("source mouth completion unavailable");return;}
        if(!r)return;
    }
    if(!clear_attack()){block("source mouth cleanup unavailable");return;}
    ab.completions++;
    if(!source_complete())block("source mouth continuation unavailable");
}
static unsigned source_final_electrical_yaw(float current,float previous) {
    float limit=current<14?previous*22.85714340209961f:
        current<24?fmaf(70.4000015258789f,previous-14,256):
        current<60?1024:fmaf(-85.33333587646484f,previous-60,1024);
    return (uint16_t)(int32_t)limit;
}
static void source_close_attack(void) {
    uint32_t a=ab.actor,r=0;unsigned act=u8(a+0x73e1);
    bool strong=act==42 || act==43 || act==44;
    bool repeat=act==39 || act==43,final=act==41 || act==44;
    bool crossed=false,reached=false;
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           (!final && !invoke(0xbd494,a,(uint32_t)(int32_t)-10,0,0,&r)) ||
           !play(final?91:79,final?0:1,final?0:10) ||
           !attack_arm(0,final?(strong?45:44):(strong?43:6),0)) {
            block("source79 entry unavailable");return;
        }
        ab.phase=1;ab.followup_armed=false;
        unsigned bit=strong?19:18;bool first=(ab.action_seen&(1u<<bit))==0;
        ab.action_seen|=1u<<bit;
        if(log_line && (first || ab.events<96))log_line(
            "[WaterAbyssal] electrical entered=7/%u clip=%u row=%u repeat=%u shell_event140 kind=%u\n",
            act,final?91:79,final?(strong?45:44):(strong?43:6),repeat,strong?8:3);
        event(final?"source91 final electrical":"source79 electrical");
        return;
    }
#if WATER_ABYSSAL_NATURAL_ROOT
    if(ab.phase==1)source_close_charge_fx(strong,final);
#endif
    if(!frame_at(final?70:100,&reached)){block("source electrical aim gate unavailable");return;}
    if(!reached && ab.phase==1) {
#if WATER_ABYSSAL_NATURAL_ACTIONS
        if(final)*(uint8_t*)(GB+a+30024)=1; /* Source24285F4, frame<70. */
#endif
        float previous=f32(a+0x4fc),current=f32(a+0x500);
        unsigned speed=final?source_final_electrical_yaw(current,previous):80;
        if(!invoke(0xc46c8,a,0,0,0,&r) || !invoke(0x76cc4,a,speed,0,0,&r)) {
            block("source79 target/aim unavailable");return;
        }
        float y=ab_source_height(f32(ab.record+68),f32(ab.record+0x1d4),10,f32(a+0x1c));
        memcpy((void*)(GB+ab.record+68),&y,4);
    }
    if(ab.phase==1 && !frame_crossed(140,&crossed)){block("source79 shell gate unavailable");return;}
    if(ab.phase==1 && crossed && !ab.followup_armed) {
        if(!source_close_shell(strong?8:3)){block("native close electrical shell creation failed");return;}
#if WATER_ABYSSAL_NATURAL_ROOT
        /* Only the normal79/91 branch uses source31. Strong79 uses
         * source39/body142 and an independent world model at this event. */
        if(!strong)body31_begin(150);
        else {
            float position[3]={final?150.f:-150.f,0,280};
            uint32_t angles[3]={u32(ab.record+80),u32(ab.record+84),u32(ab.record+88)};
            ab_shell_rotate(position,angles);
            for(unsigned i=0;i<3;i++)position[i]+=f32(ab.record+64+4*i);
            float scale=final?2*f32(ab.record+0x1ac)*f32(ab.record+0x1b0):2;
            source_model201_begin(1,scale,position,angles);
        }
#endif
        ab.followup_armed=true;
    }
#if WATER_ABYSSAL_NATURAL_ROOT
    if(strong && ab.phase==1) {
        /* Executed JP v96 events:79 has four pulses,91 five earlier pulses.
         * Original source39 joint142, A6 scale1.5. Kind73 ultimately
         * submits C4 (233BF30 falls through233BF74), scale1; selector1317
         * is rebound by the r14 resource builder. Do not infer C2 from the
         * first override load or inject the merely staged057 resource. */
        const float a6[]={126,132,138,144},c2[]={128,134,140,146};
        const float a6final[]={112,118,124,130,136},c2final[]={114,120,126,132,138};
        for(unsigned i=0;i<(final?5u:4u);i++) {
            if(frame_crossed(final?a6final[i]:a6[i],&crossed) && crossed)source_post_fx(1316,NULL);
            if(frame_crossed(final?c2final[i]:c2[i],&crossed) && crossed)source_post_fx(1317,NULL);
        }
    }
#endif
    if(repeat) {
        if(ab.phase==1) {
            if(!frame_at(140,&reached)){block("source79 repeat gate unavailable");return;}
            if(!reached)return;
            if(!play(92,0,0)){block("source79 ->92 unavailable");return;}
            ab.phase=2;
        }
        /*25A087C's FF byte is execution authority, produced by25A3DFC's
         * player-owner arbitration. GU B161C/B167C produce actor7420 with
         * the same local-player comparison. Never replace it with done. */
        if(!u8(a+0x7420))return;
        /* Source2425F6C/2425FB4 use the authority-aware25B5CB8. */
        if(!source_electrical_state(a,&r) || !invoke(0x76984,a,7,r?44:41,0,&r))
            block("source92 authority/query successor unavailable");
        return;
    }
    if(!invoke(0xb0a84,a,0,0,0,&r)){block("source79 completion unavailable");return;}
    if(r) {
        if(!clear_attack()){block("source79 cleanup unavailable");return;}
        ab.completions++;
        if(!source_complete())block("source79 continuation unavailable");
    }
}
static void source_pulse206(void) {
    uint32_t a=ab.actor,r=0;bool reached=false;
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) || !play(206,0,20)) {
            block("source206 entry unavailable");return;
        }
        ab.phase=1;bool first=(ab.action_seen&(1u<<17))==0;ab.action_seen|=1u<<17;
        if(log_line && (first || ab.events<96))log_line(
            "[WaterAbyssal] electrical entered=7/6 clip=206 row5_at130 clear_at220 black_fx=source_uEffect014_at8 source_visual_parity=pending\n");
        event("source7,6:206; row5 at130, clear at220");return;
    }
    if(ab.phase==1) {
        if(!frame_at(130,&reached)){block("source206 attack gate unavailable");return;}
        if(reached) {
            if(!attack_arm(0,5,3)){block("source206 attack unavailable");return;}
            ab.phase=2;
        }
    } else if(ab.phase==2) {
        if(!frame_at(220,&reached)){block("source206 clear gate unavailable");return;}
        if(reached) {
            if(!invoke(0x7e048,a,0,0,0,&r)){block("source206 clear unavailable");return;}
            ab.phase=3;
        }
    }
    if(!invoke(0xb0a84,a,0,0,0,&r)){block("source206 completion unavailable");return;}
    if(r) {
        if(!clear_attack()){block("source206 cleanup unavailable");return;}
        ab.completions++;
        if(!source_complete())block("source206 continuation unavailable");
    }
}
static void source_expanded_attack(void) {
    uint32_t a=ab.actor,r=0;unsigned cat=u8(a+0x73e0),act=u8(a+0x73e1);
    bool family=cat==7 && (act==1 || act==2 || act==3 || act==9 || act==10);
    if(ab.phase==0) {
        unsigned clip=cat==5?58:act==27?78:74;
        if(!invoke(0xbc8b0,a,2,0,0,&r) || !play(clip,act==27?0:1,family?14:10)) {
            block("source expanded motion install unavailable");return;
        }
        ab.followup_armed=false;
        if(family) {
            if(act!=1) {
                unsigned layer_clip=(act==2 || act==9)?75:76;
                uint32_t args[]={a,layer_clip,1};float fp[]={14,0,f32(a+0x50c)};
                if(!call(0x53a1c4,args,3,fp,3,&r) || u16(a+0x5f4)!=layer_clip) {
                    block("source secondary native layer install unavailable");return;
                }
            }
            if(!layer_weight(0) || !attack_arm(0,2,8) || !attack_arm(1,36,24)) {
                block("source74 family native attack/layer setup rejected");return;
            }
        } else if(cat==5 ? !attack_arm(0,37,0) :
                  (!attack_arm(0,16,8) || !attack_arm(1,17,16))) {
            block("source58/78 native attack setup rejected");return;
        }
        ab.phase=1;
        unsigned bit=cat==5?0:act==27?1:act==1?2:act==2?3:act==3?4:act==9?5:6;
        bool first=(ab.action_seen&(1u<<bit))==0;
        ab.action_seen|=1u<<bit;
        if(log_line && (first || ab.events<96))log_line("[WaterAbyssal] expansion entered=%u/%u clip=%u layer=%u seen=%02x attacks=%u\n",
            cat,act,clip,u16(a+0x5f4),ab.action_seen,ab.attacks);
        event("source expanded action entered; native slots armed once");return;
    }
    if(family) {
        if(act!=1) {
            bool f40,f160,f230;
            if(!frame_at(40,&f40) || !frame_at(160,&f160) || !frame_at(230,&f230)) {
                block("source layer frame query unavailable");return;
            }
            /* Source25B9400 reads2A0, the current sample. 25B9770 uses
             * D1C as the preceding event sample;29C is not current. */
            float frame=f32(a+0x500);
            float weight=!f40?frame/40.0f:!f160?1.0f:!f230?1.0f-(frame-160.0f)/70.0f:0;
            weight=fmaxf(0,fminf(1,weight));if(act==9 || act==10)weight*=0.5f;
            if(!layer_weight(weight)){block("source layer weight update unavailable");return;}
        }
        if(!ab.followup_armed && !u8(ab.record+0x998+5)) {
            if(!attack_arm(0,31,16)){block("source74 late attack registration rejected");return;}
            ab.followup_armed=true;event("source74 first slot ended -> late row31 armed once");
        }
        uint32_t args[]={a,(uint32_t)(int32_t)-5461};float fp[]={0,70};
        if(!call(0x76e8c,args,2,fp,2,&r)){block("native source74 early yaw curve unavailable");return;}
        args[1]=38229;fp[0]=70;fp[1]=140;
        if(!call(0x76e8c,args,2,fp,2,&r)){block("native source74 late yaw curve unavailable");return;}
    } else if(act==27 && cat==7) {
        bool reached;
        if(!frame_at(50,&reached)){block("source78 frame query unavailable");return;}
        if(!reached) {
            if(!invoke(0xc46c8,a,0,0,0,&r)){block("source78 target refresh unavailable");return;}
            float y=ab_source_height(f32(ab.record+68),f32(ab.record+0x1d4),10,f32(a+0x1c));
            memcpy((void*)(GB+ab.record+68),&y,4);
            if(!invoke(0x76cc4,a,64,0,0,&r)){block("source78 native aim unavailable");return;}
        }
    }
    if(!invoke(0xb0a84,a,0,0,0,&r)){block("source expanded completion unavailable");return;}
    if(r) {
        if(!clear_attack()){block("source expanded attack cleanup unavailable");return;}
        ab.completions++;
        if(!source_complete())block("source expanded continuation unavailable");
    }
}
#if WATER_ABYSSAL_NATURAL_ACTIONS
#include "water_abyssal_natural_actions.h"
#endif
#endif
#endif
static bool no_motion_reaction(unsigned category,unsigned action) {
    /* Exact native defaults; exclude land tables, special handlers and death. */
    return category==10 && action<256 &&
        (ab_no_motion_reactions[action/8]&(1u<<(action%8)))!=0;
}
static void reaction_completion_hook(Cpu *c) {
    if(native_reaction_active && c->r[0]==ab.actor && private_actor(c->r[0]) &&
       ab.state==AB_REACTION) {
        /* A134C or EAA9EC/76144 reached its retained completion virtual.
         * Do not call GU
         * 75224: it explicitly changes mode2 to land0. No nested guest call
         * inside the ABI bridge. Resume after its executor returns, in the
         * same dispatch; the next scheduler opportunity still owns selection. */
        ab.reaction_finished=true;c->r[0]=0;return;
    }
    original(c,MAIN+0x75224);
}
static void native_reaction(unsigned category,unsigned action,const AbReactionRoute *route) {
    if((ab.state!=AB_REACTION && ab.state!=AB_DEATH) ||
       ab.reaction_category!=category || ab.reaction_action!=action) {
        if(!clear_attack()){block("reaction attack reset unavailable");return;}
        ab.state=category==11?AB_DEATH:AB_REACTION;ab.reaction_finished=false;
        ab.reaction_category=category;ab.reaction_action=action;ab.reactions++;
        event(category==11?"native death -> source water table":
            route?"native interruption -> source water table":
                  "native no-motion reaction -> retained completion");
    }
    uint32_t r=0;native_reaction_active=true;
    bool ok=route?invoke(0xa134c,ab.actor,reaction_data+route->offset,2,0,&r):
                  invoke(0xeaa9ec,ab.actor,0,0,0,&r);
    native_reaction_active=false;
    if(!ok){block("native water reaction executor unavailable");return;}
    if(ab.reaction_finished) {
#if WATER_ABYSSAL_NATURAL_ROOT
        if(category==10 && (int32_t)u32(ab.record+0x370)>0) {
            /* Source reaction terminal calls25B5734 during this update.
             * We are now outside invoke/A134C: no nested guest bridge.
             * Waiting until the next dispatch postponed think one update
             * and installed rest40 before the scheduler could select a turn. */
            if(!source_complete() || !source_script_recover()) {
                block("source same-update reaction continuation unavailable");return;
            }
            ab.recover_script=false;
            event("native reaction complete; source continuation requested in same update");
            return;
        }
#endif
        ab.state=AB_RETURN;ab.phase=0;
#if WATER_ABYSSAL_TURN_DEVELOPMENT
        if(category==10)ab.recover_script=true;
#endif
        event("native reaction complete; water decision deferred to next update");
    }
}
static void observe_hp(void) {
    int32_t hp=(int32_t)u32(ab.record+0x370);
    if(hp!=ab.hp){ab.hp=hp;event("native HP changed (contact provenance not yet traced)");}
}
#if WATER_ABYSSAL_TURN_DEVELOPMENT
static void observe_world(void) {
    /* Sixteen samples at most, once per300 native dispatches. These are
     * observations for the actual world test, never a second movement tick. */
    if(!log_line || ab.updates%300 || ab.world_samples>=16)return;
    ab.world_samples++;
    log_line("[WaterAbyssal] world sample=%u updates=%u cycles=%u recovered=%u encounter_handoffs=%u state_handoffs=%u state=%u native=%u/%u clip=%u frame=%.2f xyz=(%.1f,%.1f,%.1f) target=(%.1f,%.1f,%.1f) target_kind=%u yaw=%u desired=%u progress_remaining=%.2f script=%u/%u depth=%u cursor=%08x base=%.3f status=%.3f dt=%.3f rate=%.3f increment=%.3f\n",
        ab.world_samples,ab.updates,ab.combat_cycles,ab.script_recoveries,ab.encounter_handoffs,ab.state_handoffs,ab.state,
        u8(ab.actor+0x73e0),u8(ab.actor+0x73e1),u16(ab.actor+0x4b4),f32(ab.actor+0x500),
        f32(ab.record+64),f32(ab.record+68),f32(ab.record+72),
        f32(ab.record+0x1d0),f32(ab.record+0x1d4),f32(ab.record+0x1d8),u8(ab.record+0x230),
        u16(ab.record+0x54),u16(ab.record+0x200),f32(ab.record+0x1f0),
        u8(ab.actor+0x72fc),u8(ab.actor+0x72fd),u8(ab.actor+0x734c),u32(ab.actor+0x72f8),
        f32(ab.record+0x394),f32(ab.record+0x38c),f32(ab.actor+0x1c),
        f32(ab.actor+0x50c),f32(ab.actor+0x13b8));
}
#endif
static void dispatch_hook_inner(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+0xeabc48);return;}
    Cpu *old=active_cpu;active_cpu=c;
    if(a!=ab.actor || ab.state==AB_OFF) {
        if(!initialize(a)){
#ifdef MHGU_GUEST_NRO
            static uint32_t init_fail_logged;
            if(fault_host_log && init_fail_logged++<2)
                fault_host_log("[WaterAbyssal] NRO initialize failed actor=%08x rec=%08x bank=%08x bank50=%08x turn=%08x react=%08x\n",
                    a, u32(a+RECORD), u32(a+0xf04), u32(a+0xf04)?u32(u32(a+0xf04)+0x50):0, turn_data, reaction_data);
#endif
            c->r[0]=0;active_cpu=old;return;
        }
#ifdef MHGU_GUEST_NRO
        if(fault_host_log)
            fault_host_log("[WaterAbyssal] NRO initialize OK actor=%08x state=%u hp=%d\n", a, ab.state, ab.hp);
#endif
    }
    if(ab.fault){c->r[0]=0;active_cpu=old;return;}
    ab.water_pitch_hold=false; /* Source25AE3FC ->25A7784, before actions. */
#if WATER_ABYSSAL_NATURAL_ACTIONS
    /* GU A5198 resets mode/speed before dispatch. Source resets820 and830
     * likewise; A79F8/A7BAC and the existing AB1A0 pose callback own follow.
     * The private dtbparts carries source bones and weights, not host bones. */
    *(uint8_t*)(GB+a+30024)=0;
    const float follow_speed=.5f;memcpy((void*)(GB+a+30020),&follow_speed,4);
#endif
    ab.updates++;
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    observe_world();
#endif
    unsigned category=u8(a+0x73e0),action=u8(a+0x73e1);
    bool new_reaction=category==11 || (category==10 &&
        (category!=ab.reaction_category || action!=ab.reaction_action));
    if(ab.state==AB_RETURN && !new_reaction && (int32_t)u32(ab.record+0x370)>0) {
#if WATER_ABYSSAL_TURN_DEVELOPMENT
        /* Reaction completion no longer invents a diagnostic idle successor.
         * Water-specific reaction continuation still needs per-route parity. */
        if(!source_complete())block("source reaction continuation unavailable");
        else if(ab.recover_script) {
            ab.recover_script=false;
            if(!source_script_recover())block("supported water reaction script continuation unavailable");
        }
#else
        /* Completion and decision opportunity are separate updates.
         * The next action below is a diagnostic policy, not source AI. */
        uint32_t r=0;
        if(!invoke(0x82510,a,0,0,0,&r) || !enter(AB_IDLE))block("idle re-entry failed");
        else {ab.resumes++;event("decision opportunity -> diagnostic idle");}
#endif
        category=u8(a+0x73e0);action=u8(a+0x73e1);
    }
    if(!ab.fault && (category==10 || category==11)) {
        const AbReactionRoute *route=reaction_route(category,action);
        if(route || no_motion_reaction(category,action))native_reaction(category,action,route);
        else block("unsupported native reaction route; source mapping required");
        observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(ab.state==AB_DEATH && category==12) {
        /* The retained corpse executor requested native cleanup. Never
         * restart the diagnostic attack policy, even if HP was modified. */
        original(c,MAIN+0xeabc48);active_cpu=old;return;
    }
    if(!ab.fault && (int32_t)u32(ab.record+0x370)<=0) {
        if(ab.state!=AB_DEATH_WAIT) {
            clear_attack();ab.state=AB_DEATH_WAIT;
            event("HP depleted; native scheduler retains death request ownership");
        }
        observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(!ab.fault && !source_pair(a)) {
        block("unsupported action outside bounded water combat policy");
        c->r[0]=0;active_cpu=old;return;
    }
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    /* Native requests may arrive between updates. Adopt only implemented
     * pairs without calling setAction again or replaying a running motion.
     * Unsupported requests are reported by source_pair above, never rerolled. */
    unsigned requested=category==0?AB_SOURCE_REST:
        (category==7 || action==3)?AB_MELEE:(action==1 || action==4 || action==28)?AB_TURN:
        (action==2
#if WATER_ABYSSAL_NATURAL_ACTIONS
        || action==10 || action==31 || action==32
#endif
        )?AB_APPROACH:AB_IDLE;
    bool changed=ab.state!=requested || (requested==AB_SOURCE_REST && ab.rest_action!=action);
#if WATER_ABYSSAL_ATTACK_EXPANSION
    changed=changed || ab.active_category!=category || ab.active_action!=action;
    if(changed && log_line)log_line("[WaterTransition] request update=%u from=%u/%u phase=%u to=%u/%u clip=%u frame=%.3f reason=%u\n",
        ab.updates,ab.active_category,ab.active_action,ab.phase,category,action,
        u16(a+0x4b4),f32(a+0x500),u8(ab.record+0x36a));
    ab.active_category=category;ab.active_action=action;
#endif
    if(changed) {
        ab.state=requested;ab.phase=0;ab.rest_action=action;
    }
#if WATER_ABYSSAL_ATTACK_EXPANSION
#if WATER_ABYSSAL_NATURAL_ACTIONS
    if(category==5 && action==20) {
        source_water_look_around();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==5 && (action==17 || action==44)) {
        source_swim_prepare();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==5 && ((action>=5 && action<=8) || action==22 || action==23 || action==34 || action==35)) {
        source_swim_turn();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==5 && (action==9 || action==19 || action==30)) {
        source_movement_event();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && (action==31 || action==32 || action==37 || action==89 || action==90)) {
        source_turn_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
#endif
    uint32_t special_parameter=0;
    if(ab_special220_parameter(category,action,&special_parameter)) {
        source_special220_attack(special_parameter);observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && (action==7 || action==15)) {
        source_area208_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && (action==67 || action==69 || action==71 || action==73)) {
        source_mouth_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && ((action>=17 && action<=22) || action==28 || action==38 || action==45 || action==46 || action==47)) {
        source_approach_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && (action==11 || action==39 || action==41 || action==42 || action==43 || action==44)) {
        source_close_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && action==6) {
        source_pulse206();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(category==7 && (action==4 || action==8 || action==29)) {
        source_charge_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if((category==5 && action==3) || (category==7 && action!=0)) {
        source_expanded_attack();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
#endif
    if(ab.state==AB_SOURCE_REST) {
        source_rest();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(ab.state==AB_TURN) {
        source_turn();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    if(ab.state==AB_APPROACH) {
        source_approach();observe_hp();c->r[0]=0;active_cpu=old;return;
    }
#endif
    if(!ab.fault && ab.phase==0) {
        bool attack=ab.state==AB_MELEE;
        if(!play(attack?77:50,attack?1:3,attack?20:40))block("native motion install failed");
        else if(attack) {
            if(!attack_arm(0,1,0))block("native attack registration rejected");
            else {ab.phase=1;event("source7,0: motion77 and native row1 armed once");}
        } else {ab.phase=1;event("source5,0: motion50 installed once");}
    } else if(!ab.fault && ab.phase==1) {
        uint32_t r=0;
        if(ab.state==AB_MELEE) {
            uint32_t args[]={a,1,0};float fp[]={36,0};
            if(!call(0xb0a24,args,3,fp,2,&r))block("native frame query unavailable");
            else if(!r && !invoke(0x76cc4,a,0x40,0,0,&r))block("native turn helper unavailable");
        }
        if(!ab.fault) {
            if(!invoke(0xb0a84,a,0,0,0,&r))block("native completion query unavailable");
            else if(r) {
                if(!clear_attack())block("native attack reset unavailable");
                else {
                    ab.completions++;
                    if(ab.state==AB_IDLE) {
#if WATER_ABYSSAL_TURN_DEVELOPMENT
                        if(!source_complete())block("source idle continuation unavailable");
#if !WATER_ABYSSAL_NATURAL_ROOT
                        else if(!source_script_begin(1))block("original EMC1,1 table not ready or mismatched");
#endif
#else
                        if(!enter(AB_MELEE))block("diagnostic request7,0 failed");
                        else event("idle complete -> diagnostic request7,0");
#endif
                    } else {
#if WATER_ABYSSAL_TURN_DEVELOPMENT
                        if(!source_complete())block("source attack continuation unavailable");
#else
                        ab.state=AB_RETURN;ab.phase=0;
                        event("source action complete; next decision pending (source0,4/5 not yet mapped)");
#endif
                    }
                }
            }
        }
    }
    observe_hp();
    c->r[0]=0;active_cpu=old;
}
static void spawn_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+0xea26e8);return;}
    uint32_t a=c->r[0];
#if WATER_ABYSSAL_NATURAL_ROOT
    electrical_material_reset();
#endif
    if(a==ab.actor)memset(&ab,0,sizeof ab);
    if(span(a,0xcb30))initial_visibility(a);
    /* Skip GU thornray material scans/state14/15; source has 13 mesh groups.
     * Common B8C54 setup before/after this virtual is retained. */
    c->r[0]=0;
}
static void motion_changed_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+0xeacb84);return;}
    /* GU virtual+316 is invoked by 72628 during B8C54 initialization,
     * BEFORE our dispatch/ready state, and again on every native playback.
     * EACB84 unconditionally reads the donor command object's virtual+68
     * through actor+75E4. This source-water adapter owns the action policy;
     * its donor command object may be null. Retain the shared CA22C motion
     * masks, omit only the donor electrical/land-motion command policy.
     * Call synchronously on this CPU: the callback can be nested inside
     * play()'s existing bridge, so entering call() again is invalid. */
    unsigned clip=c->r[1];
    GuestFn common=lookup(MAIN+0xca22c);
    common(c);
    c->r[0]=0;
    if(log_line && motion_notifications++<4)
        log_line("[WaterAbyssal] source-water motion callback actor=%08x clip=%u donor_command=%08x common_masks=retained (A032-r1)\n",
                 a,clip,read32(a+0x75e4));
}
#define PRIVATE_BYPASS(name,rva) static void name(Cpu *c){ \
    if(private_actor(c->r[0])){c->r[0]=0;return;}original(c,MAIN+rva);}
static void species_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+0xea35b0);return;}
    /* Source241F22C and retained EA35B0 agree on these temporary clears.
     * Skip donor land policy; retain the source69 species counters below.
     * No position, scale, native type or HP correction. */
    uint32_t rec=read32(a+RECORD);
    if(span(rec,60))for(unsigned i=0;i<3;i++)put32(rec+48+4*i,0);
#if WATER_ABYSSAL_ATTACK_EXPANSION && WATER_ABYSSAL_TURN_DEVELOPMENT
    Cpu *old=active_cpu;active_cpu=c;uint32_t inhibited=0;
    if(invoke(0x7ff90,a,0,0,0,&inhibited)) {
        /* Source species+10 and GU CAD0 share the target-discovery age.
         * Source33D maps to native24D (EA35B0). Test before adding, retain
         * the original possible one-update overshoot at900. This timer
         * measures combat detection; it is independent of rage state518. */
        if(!inhibited) {
            float age=f32(a+0xcad0);
            if(!u8(rec+0x24d))age=0;
            else if(age<900)age=fmaf(f32(a+28),.5f,age);
            memcpy((void*)(GB+a+0xcad0),&age,4);
        }
        float value=ab_special220_source_decay(f32(a+AB220_GU_FIELD),f32(a+28),true,inhibited!=0);
        memcpy((void*)(GB+a+AB220_GU_FIELD),&value,4);
    }
    active_cpu=old;
#endif
    c->r[0]=0;
}
#if WATER_ABYSSAL_ATTACK_EXPANSION && WATER_ABYSSAL_TURN_DEVELOPMENT
static void black_fx_reap(BodyElectric *fx) {
    for(unsigned i=0;i<16;i++)if(fx->children[i]) {
        if(!source_fx_live(fx->children[i]))fx->children[i]=0;
    }
}
static void black_fx_release(BodyElectric *fx) {
    black_fx_reap(fx);
    for(unsigned i=0;i<16;i++)if(fx->children[i]) {
        uint32_t r=0;invoke(0x32a400,fx->children[i],0,0,0,&r);
    }
    HeapFree(GetProcessHeap(),0,fx);
}
static void black_fx_stop(void) {
    while(body_fx) {
        BodyElectric *next=body_fx->next;
        black_fx_release(body_fx);body_fx=next;
    }
}
static unsigned black_fx_random_bit(void) {
    uint32_t r=0;invoke(0x496f0,0,0,0,0,&r);return r&1;
}
static void black_fx_begin(unsigned kind) {
    BodyElectric *fx=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *fx);
    if(!fx){ab.black_fx_failed++;return;}
    fx->kind=kind;fx->wait=(float)black_fx_random_bit();
    fx->scale=f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
    /* Keep source creation order; a new call owns a separate sixteen-slot set. */
    BodyElectric **tail=&body_fx;while(*tail)tail=&(*tail)->next;*tail=fx;
    ab.black_fx_runs++;
    if(log_line && ab.black_fx_runs<=24)log_line(
        "[WaterFx] source14 begin kind=%u clip=%u frame=%.2f wait=%.0f scale=%.3f independent=1\n",
        kind,u16(ab.actor+0x4b4),f32(ab.actor+0x500),fx->wait,fx->scale);
}
static void black_fx_tick(float dt) {
    if(!(dt>0) || !isfinite(dt))return;
    BodyElectric **link=&body_fx;
    while(*link) {
        BodyElectric *fx=*link;
        /* Source uEffect014: one group per update; failed creates/full slots
         * consume the group. Native sprites own follow, draw and release. */
        black_fx_reap(fx);fx->elapsed+=dt;
        if(fx->elapsed>50.0f) {
            *link=fx->next;black_fx_release(fx);continue;
        }
        if(fx->wait>0)fx->wait-=dt;
        else if(fx->group<11) {
            const uint16_t *ids=(fx->kind==7?abyssal_strong_fx_groups:
                abyssal_black_fx_groups)[fx->group];
            unsigned count=0;
            while(count<3 && ids[count])count++;
            for(unsigned k=0;k<count;k++) {
                unsigned slot=0;while(slot<16 && fx->children[slot])slot++;
                if(slot==16)break;
                uint32_t effect=source_post_fx(ids[k],NULL);
                if(effect && span(effect,16)) {
                    fx->children[slot]=effect;ab.black_fx_posts++;
                } else ab.black_fx_failed++;
            }
#if WATER_ABYSSAL_NATURAL_ROOT
            /* Original22FC194 iterates FIRST count child slots, rather than
             * just-created slots. Preserve the original kind7 row semantics. */
            if(fx->kind==7)for(unsigned j=0;j<count;j++)
                source_fx_scale(fx->children[j],abyssal_strong_fx_scales[fx->group][j]*fx->scale);
#endif
            fx->group++;fx->wait=2.0f+(float)black_fx_random_bit();
        }
        link=&fx->next;
    }
}
#endif
#if WATER_ABYSSAL_NATURAL_ROOT
#include "water_abyssal_electrical_materials.h"
#include "water_abyssal_persistent_electric.h"
#endif
static void frame_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+0xeabde4);return;}
#if WATER_ABYSSAL_ATTACK_EXPANSION && WATER_ABYSSAL_TURN_DEVELOPMENT
    /* Keep EABDE4's unrelated donor motion/command paths bypassed. This is
     * the source206 body emitter, not GU PEL30 or a guessed rage aura. */
    if(a==ab.actor && ab.record && !in_call) {
        Cpu *old=active_cpu;active_cpu=c;
        unsigned clip=u16(a+0x4b4);
        bool presentation_valid=!ab.fault && u8(ab.record+442)==2;
        bool valid=presentation_valid && (int32_t)u32(ab.record+0x370)>0;
#if WATER_ABYSSAL_NATURAL_ROOT
        if(valid && !source_models_attempted)source_models_prepare();
        body31_tick(f32(a+0x1c)*AB_SOURCE_TIME_FACTOR,valid);
        source_frame31_tick(valid);
        source32_follow_tick(presentation_valid);
        source32_death_tick(presentation_valid);
        source_common_water_tick(f32(a+0x1c)*AB_SOURCE_TIME_FACTOR,presentation_valid);
        source_break_tick(f32(a+0x1c)*AB_SOURCE_TIME_FACTOR,presentation_valid);
        source_frame_native_tick(presentation_valid);
        source_common_water_events(presentation_valid);
        source_rage_breath_tick(valid);
        source_models_tick(f32(a+0x1c)*AB_SOURCE_TIME_FACTOR,presentation_valid);
        if(valid && clip==206 && f32(a+0x1c)>0 &&
           f32(a+0x500)>=18 && f32(a+0x500)<=98)source_model040_begin();
        /* Source2433CE8 continues material ramps during death. Stopping on
         * HP zero stranded the last rage values in the model's cloned CBs. */
        electrical_material_tick(f32(a+0x1c),presentation_valid);
        persistent_electric_tick(f32(a+0x1c)*AB_SOURCE_TIME_FACTOR,valid);
#endif
        /* Both original frame posts call20D2F84(kind0). Its species69
         * branch22FBF98 selects the same black11-group table102517BC;
         * the wrapper ignores the caller's bone/scale arguments. */
        bool source_body=clip==67 || clip==206;
        unsigned body_gate=clip==67?2:8;
        if(!source_body || clip!=ab.black_fx_motion)ab.black_fx_triggered=false;
        ab.black_fx_motion=clip;
        if(!valid)black_fx_stop();
        else {
            bool reached=false;
            if(source_body && f32(a+0x1c)>0 && !ab.black_fx_triggered &&
               frame_at((float)body_gate,&reached) && reached) {
                ab.black_fx_triggered=true;black_fx_begin(0);
            }
            /* Source emitter survives an ordinary action change. Its own
             * strict >50 clock, owner validity or destruction ends it. */
            black_fx_tick(f32(a+0x1c)*AB_SOURCE_TIME_FACTOR);
        }
        active_cpu=old;
    }
#endif
    c->r[0]=0;
}
static void parts_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+0xeac3f4);return;}
    uint32_t rec=read32(a+RECORD);
    if(span(rec,1040)) {
        unsigned index=part_visibility_index(rec);
        memcpy((void*)(GB+a+VIS),water_abyssal_visible[index],sizeof water_abyssal_visible[index]);
        if(a==ab.actor && index!=ab.visible_index) {
            ab.visible_index=index;
            if(log_line)log_line("[WaterParts] snapshot=%u ranks=%u/%u/%u/%u sever=%04x native_accumulators=retained\n",
                index,u8(rec+956),u8(rec+968),u8(rec+992),u8(rec+1004),u16(rec+948));
        }
    }
    c->r[0]=0;
}
#if WATER_ABYSSAL_NATURAL_ROOT
static void native_presentation_hook_inner(Cpu *c) {
    /* A4274's land rage producer posts1120/1121 every32 native ticks.
     * JP242F6CC owns this actor's underwater breath instead. Do not gate
     * that original rage breath on fatigue, or disable real fatigue events. */
    if(private_actor(c->r[0])) {
        if(c->r[1]<=1) {c->r[0]=0;return;}
        for(unsigned i=0;i<4;i++)if(c->r[1]==source_break_enum[i] && c->r[0]==ab.actor) {
            Cpu *old=active_cpu;bool nested=in_call;
            active_cpu=c;in_call=false;source_break_begin(i);
            in_call=nested;active_cpu=old;c->r[0]=0;return;
        }
    }
    original(c,MAIN+0xeacc98);
}
#endif
PRIVATE_BYPASS(rate_pre_hook,0xeacdf8)
PRIVATE_BYPASS(rate_post_hook,0xead1d0)
#if WATER_ABYSSAL_NATURAL_ROOT
#include "water_abyssal_natural_root.h"
#endif
static void ai_hook_inner(Cpu *c) {
#if WATER_ABYSSAL_NATURAL_ROOT
    if(private_actor(c->r[0])) {
        uint32_t a=c->r[0];
        if(a!=ab.actor || !ab.script_started || ab.fault ||
           (int32_t)u32(ab.record+0x370)<=0) {c->r[0]=0;return;}
        /* Called at the existing GU scheduler opportunity. The native
         * interpreter owns target acquisition, local weights, helpers,
         * interrupt returns and root fall-through. Exactly one invocation. */
        Cpu *old=active_cpu;active_cpu=c;natural_ai_running=true;
        original(c,MAIN+0x82ddc);
        natural_ai_running=false;active_cpu=old;
        ab.combat_cycles++;
        if(log_line && ab.combat_cycles<=80)
            log_line("[WaterNatural] decision=%u script=%u/%u depth=%u cursor=%08x request=%u/%u mode=%u state=%u special=%.2f\n",
                ab.combat_cycles,u8(a+0x72fc),u8(a+0x72fd),u8(a+0x734c),u32(a+0x72f8),
                u8(a+0x73e0),u8(a+0x73e1),u8(ab.record+0x1ba),u8(ab.record+0x518),f32(a+0xcacc));
        return;
    }
#endif
    if(private_actor(c->r[0])) {
#if WATER_ABYSSAL_TURN_DEVELOPMENT
        uint32_t a=c->r[0];
        /* Called by GU's normal82538 scheduler, never from dispatch or a
         * nested guest call. Keep original player snapshots, predicates,
         * call stack and request installation. No reroll or forced successor.
         * At a selected root terminator enter the next original subchain,
         * before GU falls through to donor/full-root actions not implemented. */
        if(a==ab.actor && ab.script_started && !ab.script_finished && !ab.fault &&
           ab.state==AB_SOURCE_REST && u8(a+0x72f0) && !u8(a+0x73dd) &&
           u8(a+0x7420) && u8(a+0x73e0)==0 && (int32_t)u32(ab.record+0x370)>0) {
            if(!source_script_context() && !source_event_handoff()) {
                Cpu *old=active_cpu;active_cpu=c;
                block("unrecognized native script handoff; selected continuation not restored");
                active_cpu=old;c->r[0]=0;return;
            }
            if(selected_script_done()) {
                if(ab.selected_script==1) {
                    if(!source_script_begin(0)) {
                        Cpu *old=active_cpu;active_cpu=c;
                        block("original EMC1,0 table not ready or mismatched");
                        active_cpu=old;c->r[0]=0;return;
                    }
                } else {
#if WATER_ABYSSAL_ATTACK_EXPANSION
                    /* Fixed delivery playlist, with original conditions INSIDE
                     * each selected script. Do not call this weighted AI. */
                    unsigned next=ab.selected_script==0?4:ab.selected_script==4?31:
                        ab.selected_script==31?3:ab.selected_script==3?2:ab.selected_script==2?12:
                        ab.selected_script==12?25:ab.selected_script==25?24:
                        ab.selected_script==24?32:ab.selected_script==32?22:
                        ab.selected_script==22?17:ab.selected_script==17?46:
                        ab.selected_script==46?10:ab.selected_script==10?64:
                        ab.selected_script==64?65:ab.selected_script==65?74:
                        ab.selected_script==74?75:ab.selected_script==75?77:
                        ab.selected_script==77?11:ab.selected_script==11?78:
                        ab.selected_script==78?83:1;
                    if(next==1)ab.combat_cycles++;
                    if(!source_script_begin(next)) {
#else
                    ab.combat_cycles++;
                    if(!source_script_begin(1)) {
#endif
                        Cpu *old=active_cpu;active_cpu=c;
                        block("repeat selected EMC1,1 table not ready or mismatched");
                        active_cpu=old;c->r[0]=0;return;
                    }
                    event("selected subchain complete -> next original subchain in limited playlist");
                }
            }
            if(!ab.script_finished) {
                if(!source_script_context()) {
                    Cpu *old=active_cpu;active_cpu=c;
                    block("native interruption changed selected script context; full-root execution deferred");
                    active_cpu=old;
                } else {
                    Cpu *old=active_cpu;active_cpu=c;
                    bool targeted=source_target();
                    active_cpu=old;
                    if(!targeted) {
                        old=active_cpu;active_cpu=c;
                        block("original root target parameters or native target service unavailable");
                        active_cpu=old;c->r[0]=0;return;
                    }
                    original(c,MAIN+0x82ddc);
                    if(!source_script_checkpoint()) {
                        Cpu *old=active_cpu;active_cpu=c;
                        block("native selected EMC emitted unowned continuation; no automatic reroll");
                        active_cpu=old;c->r[0]=0;return;
                    }
                    event("native EMC resumed retained cursor and emitted request");
                    return;
                }
            }
        }
#endif
        c->r[0]=0;return;
    }
    original(c,MAIN+0x82ddc);
}
#define WATER_BYPASS(name,rva) static void name(Cpu *c){ \
    /* Protect the initial resource-wait phase too: a donor floor clamp before
     * the first dispatch would already destroy the intended water spawn. */ \
    if(private_actor(c->r[0])){c->r[0]=0;return;}original(c,MAIN+rva);}
static void water_attack_query_hook(Cpu *c) {
#if WATER_ABYSSAL_TURN_DEVELOPMENT && WATER_ABYSSAL_ATTACK_EXPANSION
    if(private_actor(c->r[0])) {
        /* Source24216A0 species69: status11/14 or12/FF ->0, status2/3
         * ->1, state1 ->2, otherwise count3<3 ->2 else1. Native EA2F84
         * retains this branch for type2 but reads GU rank-dependent limits.
         * Use its actual shared predicates, source limit3, private quest only.
         * Never temporarily change the actor's native species/type. */
        Cpu *old=active_cpu;active_cpu=c;uint32_t value=0;
        bool ok=source_electrical_state(c->r[0],&value);
        if(!ok)block("source water electrical query unavailable");
        active_cpu=old;c->r[0]=value;return;
    }
#endif
    original(c,MAIN+0xea2f84);
}
static void shell_source_motion_hook(Cpu *c) {
#if WATER_ABYSSAL_TURN_DEVELOPMENT && WATER_ABYSSAL_ATTACK_EXPANSION
    uint32_t object=c->r[0],ref=read32(object+4972);
    uint32_t owner=ref?read32(ref+12):0,kind=ref?(read32(ref+8)&255u):UINT32_MAX;
    for(unsigned i=0;i<32;i++)if(special_objects[i].object==object) {
        SpecialObject *s=&special_objects[i];
        if(!special_object_owned(s)){memset(s,0,sizeof *s);break;}
        if(s->stationary)break;
        float position[3];memcpy(position,(void*)(GB+object+64),12);
        memcpy((void*)(GB+object+4096),position,12);
        /* Source27C3EC8 ->27AE840 ->212F568 refreshes the live shell's
         * hit duration to100 each update. Copying HDS row68's initial99
         * alone let GU16919C turn damage off while the vortex kept moving.
         * Source050 kind1 does the same at2805A58..2805A68, including
         * its no-world-contact path. Its row1 is a40-damage attack. */
        if(s->motion.kind==0x49 || s->motion.kind==0x4e || s->motion.kind==0x4f || s->motion.kind==1)
            put32(object+5128,0x42c80000u); /* 100.0f */
        /* Two samples per moving object, including beyond initial99 ticks.
         * Retirement clears active normally and is not evidence of a fault. */
        float previous_elapsed=s->elapsed;s->elapsed+=f32(object+28);
        if(log_line && (previous_elapsed==0 || (previous_elapsed<120 && s->elapsed>=120)))
            log_line("[WaterShell] vortex live object=%08x source_kind=%02x elapsed=%.2f active=%u duration=%.2f group=%u area=%u xyz=(%.1f,%.1f,%.1f)\n",
                object,s->motion.kind,s->elapsed,u8(object+5037),f32(object+5128),
                u32(object+5168),u8(object+5039),position[0],position[1],position[2]);
        ab_special_shell_motion(&s->motion,position,f32(object+28),f32(object+5676));
        memcpy((void*)(GB+object+64),position,12);
        put32(object+4076,s->motion.yaw);
        c->r[0]=0;return;
    }
    if(read32(object)==MAIN+0x17cb9f0 && private_actor(owner) &&
       (kind==AB_SHELL005_47 || kind==AB_SHELL005_48) && span(object,5744)) {
        /* Native class230 still owns owner lifetime, hit serials, world
         * collision, effects, damage and cleanup. Replace only539F4C's
         * analytic movement with the source27AEBD4 integer-substep Euler.
         * Never run this from the enemy tick or advance the shell twice. */
        put32(object+5128,0x42c80000u);
        source_mouth_motion(object);c->r[0]=0;return;
    }
#endif
    original(c,MAIN+0x3fa560);
}
static void area208_tick_hook(Cpu *c) {
#if WATER_ABYSSAL_TURN_DEVELOPMENT && WATER_ABYSSAL_ATTACK_EXPANSION
    uint32_t object=c->r[0];
    for(unsigned i=0;i<32;i++)if(special_objects[i].object==object) {
        SpecialObject *s=&special_objects[i];
        if(!special_object_owned(s)){memset(s,0,sizeof *s);break;}
        if(!s->stationary)break;
        Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
        s->elapsed+=f32(object+28);
        if(!s->collision_ended && (!u8(object+5037) || s->elapsed>=78)) {
            invoke(0x4a2a50,object,0,0,0,&r);s->collision_ended=true;s->elapsed=0;
        } else if(s->collision_ended && s->elapsed>=50) {
            special_object_stop(s);active_cpu=old;c->r[0]=0;return;
        }
        float zero=0,lifetime=fmaxf(f32(object+28),1);
        memcpy((void*)(GB+object+5656),&zero,4);memcpy((void*)(GB+object+5652),&lifetime,4);
        active_cpu=old;original(c,MAIN+0x3fbcb4);return;
    }
    if(object==area208.object && !area208_owned())memset(&area208,0,sizeof area208);
    if(object==area208.object && object) {
        Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
        uint32_t owner=area208.owner;
        unsigned life=read32(owner+12)&7u;
        if(!private_actor(owner))life=0;
        ABArea208Emission emission;
        int result=ab_area208_tick(&area208.sequence,f32(object+28),life,
            life==1 || life==2?u16(owner+0x4b4):0,&emission);
        if(result==AB_AREA208_END || result==AB_AREA208_INVALID) {
            if(log_line)log_line("[WaterAbyssal] source208 end generated=%u result=%d native_cleanup=1\n",
                area208.sequence.generated,result);
            area208_stop();active_cpu=old;c->r[0]=0;return;
        }
        if(result==AB_AREA208_EMIT) {
            memcpy((void*)(GB+object+64),emission.world,12);
            memcpy((void*)(GB+object+4096),emission.world,12);
            ABArea208NativeArm arm=ab_area208_native_arm(object,AB_SHELL009_00_ROW,area208.sequence.serial);
            if(!invoke(0x4a2a50,object,0,0,0,&r) ||
               !call(0x4a2790,arm.args,7,NULL,0,&r) ||
               !call(0x43b7e0,&object,1,&arm.scale,1,&r)) {
                /* Retire through GU on an ABI failure; never leave an active
                 * untracked shell or freeze the enemy in a custom wait. */
                area208_stop();active_cpu=old;c->r[0]=0;return;
            }
#if WATER_ABYSSAL_NATURAL_ROOT
            source_area_visual(emission.world);
#endif
        }
        /* GU still updates collision, effects and lifecycle. Prevent its
         * donor100 lifetime from ending the source sequence before tick265. */
        float elapsed=0,lifetime=fmaxf(f32(object+28),1.f);
        memcpy((void*)(GB+object+5656),&elapsed,4);
        memcpy((void*)(GB+object+5652),&lifetime,4);
        active_cpu=old;original(c,MAIN+0x3fbcb4);
        if(!area208_owned())memset(&area208,0,sizeof area208);
        return;
    }
#endif
    original(c,MAIN+0x3fbcb4);
}
#include "water_abyssal_water_bounds.h"
static void floor_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+0xbf340);return;}
    /* BDF1C has just queried the real scene floor. The former blanket
     * bypass also removed3U's underwater lower bound, allowing the actor
     * to swim below the seabed. Preserve the source360*scale clearance.
     * Do not use GU's land snap or change the wall solver/mesh filters. */
    uint32_t rec=read32(c->r[0]+RECORD);
    if(c->r[0]==ab.actor && rec && u8(rec+442)==2 && !u8(rec+1468)) {
        float before=f32(rec+68),ground=f32(rec+1460);
        float after=ab_source_water_floor(before,ground,u32(rec+1456),f32(rec+428)*f32(rec+432));
        memcpy((void*)(GB+rec+68),&after,4);
        static unsigned samples;
        if(after!=before && log_line && samples++<12)
            log_line("[WaterFloor] source25AD82C before=%.3f after=%.3f ground=%.3f hit=%u clearance=%.3f clip=%u frame=%.3f\n",
                before,after,ground,u32(rec+1456),360.f*f32(rec+428)*f32(rec+432),u16(ab.actor+0x4b4),f32(ab.actor+0x500));
    }
#if WATER_ABYSSAL_NATURAL_ACTIONS
    /* Source25AEB30 physics ->25AEB38 auto-level ->25AEB48 pose.
     * The existing native post-collision hook occupies the same interval.
     * GU removed881; keep its source meaning in the private actor state. */
    if(c->r[0]==ab.actor && ab.record && !ab.fault && !ab.water_pitch_hold &&
       u8(ab.record+442)>=1 && u8(ab.record+442)<=4 && f32(ab.actor+0x1c)>0)
        put32(ab.record+80,ab_shell_relax_pitch(u16(ab.record+80),f32(ab.actor+0x1c)));
#endif
    /* Native A6298 already ran A62D4/A71AC before calling this land clamp.
     * Observe actual wall contacts here; never move the actor or solve twice. */
    if(log_line && c->r[0]==ab.actor && ab.record && !ab.fault &&
       u8(ab.record+0x7a0) && ab.wall_samples<24) {
        uint32_t r=ab.record,param=0,res=read32(ab.actor+30184);
        if(res && span(res,198) && u8(res+197)) {
            param=read32(res+132);
            if(param && u8(r+23734)==103)param+=52;
        }
        float radius=param && span(param,52)?f32(param+48):0;
        ab.wall_samples++;
        log_line("[WaterWall] sample=%u native=%u/%u mode=%u contacts=%u result=%u flags=%08x disabled=%u bypass=%u center=(%.1f,%.1f,%.1f) factor=%.3f radius_base=%.2f radius_factor=%.3f xyz=(%.1f,%.1f,%.1f)\n",
            ab.wall_samples,u8(ab.actor+0x73e0),u8(ab.actor+0x73e1),u8(r+442),u8(r+0x7a0),u32(r+0x7a4),u32(r+0x1a8),
            u8(r+0x918),(u8(r+0x1a9)>>2)&1,f32(r+0x900),f32(r+0x904),f32(r+0x908),f32(r+0x910),radius,f32(r+0x914),
            f32(r+64),f32(r+68),f32(r+72));
    }
    c->r[0]=0;
}
WATER_BYPASS(slope_hook,0xbe010)

static void timed_action(Cpu *c,GuestFn fn,const char *phase) {
    uint32_t a=c->r[0];bool watch=private_actor(a);
    unsigned clip=watch?u16(a+0x4b4):0;
    float frame=watch?f32(a+0x500):0,dt=watch?f32(a+28):0;
    uint64_t begin=watch?water_cost_now():0;
    fn(c);
    if(watch && log_line) {
        double ms=water_cost_ms(water_cost_now()-begin);
        if(ms>8.)log_line("[WaterActionCost] phase=%s clip=%u frame=%.3f dt=%.3f wall_ms=%.3f\n",phase,clip,frame,dt,ms);
    }
}
static void dispatch_hook(Cpu *c){timed_action(c,dispatch_hook_inner,"dispatch");}
static void ai_hook(Cpu *c){timed_action(c,ai_hook_inner,"ai");}
#if WATER_ABYSSAL_NATURAL_ROOT
static void native_presentation_hook(Cpu *c){timed_action(c,native_presentation_hook_inner,"presentation");}
#endif

static uint32_t ab_current_qid(void) {
    uint32_t q=read32(MAIN+0x188ae38), id=q?read32(q+0xd68):0;
    if(!id){ q=read32(MAIN+0x188ad90); id=q?read32(q+0xe0):0; }
    return id;
}
static void ab_nando_hook(Cpu *c) {
    uint32_t a=c->r[0];
    original(c, MAIN+0x68310u);
    if(c->r[0]==140u && private_actor(a)) {
        uint32_t qid=ab_current_qid();
        if(qid==11582u || qid==11503u) c->r[0]=141u;
    }
}
static void ab_tally_hook(Cpu *c) {
    uint32_t qid=ab_current_qid();
    if((qid==11582u || qid==11503u) && (c->r[1]&0xffffu)==46u) c->r[1]=0x022eu;
    original(c, MAIN+0x3a75c8u);
}
#include "mixed_entry_runtime.h"
#include "five_rare_shore.h"
typedef struct {uint32_t rva,hle;const char *name;GuestFn fn;} Hook;
static Hook hooks[]={
    {0xc46c8,0,"five_rare_dry_coast_target",five_shore_target},
    {0x3ad988,0,"mixed_abyssal_test_initial_area3",mixed_start_area_hook},
    {0xea253c,0,"mixed_abyssal_water_resource_init",mixed_init_hook},
    {0xafda4,0,"mixed_abyssal_water_bootstrap_motion",mixed_bootstrap_motion_hook},
    {0x5d628,0,"mixed_abyssal_water_native_factory",mixed_factory_hook},
    {0xea24c0,0,"mixed_abyssal_water_destroy",mixed_destroy_hook},
    {0xea26e8,0,"mixed_abyssal_water_spawn",mixed_spawn_hook},
    {0xea35b0,0,"mixed_abyssal_water_species",mixed_species_hook},
    {0xeabc48,0,"mixed_abyssal_water_dispatch",mixed_dispatch_hook},
    {0xeabde4,0,"mixed_abyssal_water_frames",mixed_frame_hook},
    {0xeac3f4,0,"mixed_abyssal_water_parts",mixed_parts_hook},
    {0xeacdf8,0,"mixed_abyssal_water_rate_pre",mixed_rate_pre_hook},
    {0xead1d0,0,"mixed_abyssal_water_rate_post",mixed_rate_post_hook},
    {0x82ddc,0,"mixed_abyssal_water_diagnostic_decisions",mixed_ai_hook},
    {0xbf340,0,"five_rare_dry_coast_floor",five_shore_floor},
    {0xbe010,0,"mixed_abyssal_water_land_slope",mixed_slope_hook},
    {0x75224,0,"mixed_abyssal_water_reaction_completion",mixed_reaction_completion_hook},
    {0xeacb84,0,"mixed_abyssal_water_motion_changed",mixed_motion_changed_hook},
    {0xea2f84,0,"mixed_abyssal_water_source_electrical_query",mixed_water_attack_query_hook},
    {0x3fa560,0,"mixed_abyssal_private_shell_source_motion",mixed_shell_source_motion_hook},
    {0x3fbcb4,0,"mixed_abyssal_private_area208_sequence",mixed_area208_tick_hook},
#if WATER_ABYSSAL_NATURAL_ROOT
    {0x71164,0,"mixed_abyssal_natural_distance_rows",mixed_natural_distance_hook},
    {0x71190,0,"mixed_abyssal_natural_distance_origin",mixed_natural_origin_hook},
    {0xeac840,0,"mixed_abyssal_natural_query7",mixed_natural_query_hook},
    {0x816f0,0,"mixed_abyssal_natural_state24",mixed_natural_state24_hook},
    {0x81744,0,"mixed_abyssal_natural_state1c",mixed_natural_state1c_hook},
    {0xead998,0,"mixed_abyssal_private_mouth_world_contact",mixed_shell_mouth_contact_hook},
    {0x3fa3a4,0,"mixed_abyssal_private_mouth_lifetime",mixed_shell_mouth_update_hook},
    {0x4d74f8,0,"mixed_abyssal_private_cafe_sound_command",mixed_sound_command_hook},
    {0xeacc98,0,"mixed_abyssal_private_source_presentation",mixed_native_presentation_hook},
#endif
    {0x97ddc,0,"mixed_mixed_damage",mixed_damage},
    {0x9a828,0,"mixed_mixed_damage_end",mixed_damage_end},
    {0x9a764,0,"mixed_mixed_hp_set",mixed_hp_set},
    {0x9a7b8,0,"mixed_mixed_hp_add",mixed_hp_add},
    {0x9ce9c,0,"mixed_mixed_hp_periodic",mixed_hp_periodic},
    {0x76154,0,"mixed_mixed_action_request",mixed_action_request},
    {0xbc8b0,0,"mixed_mixed_mode",mixed_mode},
    {0xc2330,0,"mixed_mixed_cut_hook",mixed_cut_hook},
    {0x4a1c84,0,"mixed_mixed_shell_bind",mixed_shell_bind},
    {0x68310,0,"mg001_abyssal_nando_141",ab_nando_hook},
    {0x3a75c8,0,"mg001_abyssal_tally_022e",ab_tally_hook},
    {0x979cc,0,"five_rare_beach_block",five_shore_block},
    {0x1838fc,0,"five_rare_lucent_segment",five_lucent_segment},
};
#define COUNT (sizeof hooks/sizeof hooks[0])
#include "abyssal_signatures.h"
#include "mixed_install.h"
#ifndef MHGU_GUEST_NRO
static DWORD WINAPI ready(void *unused) {
    (void)unused;
    for(unsigned i=0;i<2400;i++) {
        if(WaitForSingleObject(stop_event,250)!=WAIT_TIMEOUT)return 0;
        if(read32(MAIN+0x188ad90) && lookup(MAIN+0xeabc48)) {
            bool ok=install();if(log_line)log_line("[WaterAbyssal] %s; DEVELOPMENT only, no natural AI/contact acceptance\n",
                ok?"installed bounded water object adapter":"refused signature/hook conflict");
#if WATER_ABYSSAL_TURN_DEVELOPMENT
#if WATER_ABYSSAL_ATTACK_EXPANSION
#if WATER_ABYSSAL_NATURAL_ROOT
            if(ok && log_line)log_line("[WaterAbyssal] A033-r14-development: retained natural root0/14; GU native shells/models/materials/audio; complete presentation and gameplay acceptance pending\n");
#else
            if(ok && log_line)log_line("[WaterAbyssal] A033-r12a:22 selected EMC subchains; GU native shells/effects; explicit FX owner requests; source220 guard/state; full natural root disabled\n");
#endif
#else
            if(ok && log_line)log_line("[WaterAbyssal] A033-r2: native target services and matching encounter/state event handoffs enabled\n");
#endif
#endif
            flush_abyssal_log();
            if(ok && host_log)while(WaitForSingleObject(stop_event,50)==WAIT_TIMEOUT)flush_abyssal_log();
            flush_abyssal_log();return 0;
        }
    }
    if(log_line)log_line("[WaterAbyssal] initialization timeout\n");return 0;
}
static void shutdown_module(void) {
    if(stop_event)SetEvent(stop_event);
    if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=NULL;}
    uninstall();memset(&ab,0,sizeof ab);
    flush_abyssal_log();
    if(host_log)host_log("[WaterAbyssalLog] exit queued=%u dropped=%u synchronous_game_thread_writes=0\n",
        abyssal_log_queued,abyssal_log_dropped);
    if(stop_event){CloseHandle(stop_event);stop_event=NULL;}
}
#endif
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
#ifdef MHGU_GUEST_NRO
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    (void)out;
    fault_host_log=host->log;host_log=NULL;log_line=NULL;
    lookup=mhgu_guest_lookup;reg_hle=mhgu_guest_register;get_hook=mhgu_guest_get;
    set_hook=mhgu_guest_set;room=mhgu_guest_room;original=mhgu_guest_original;
    alloc_guest=mhgu_guest_alloc;mixed_runtime_dispatch=mhgu_guest_rt_dispatch;
    return install();
}
#else
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    if (!mg005_accept_host(host,out,"WaterAbyssal")) return false;
    HMODULE exe=GetModuleHandleW(NULL);fault_host_log=host->log;host_log=water_diagnostics_enabled()?host->log:NULL;log_line=host_log?queue_abyssal_log:NULL;
#define RESOLVE(var,symbol) do{*(FARPROC*)&var=GetProcAddress(exe,symbol);if(!var)return false;}while(0)
    RESOLVE(lookup,"dispatch_lookup");RESOLVE(reg_hle,"hle_register");RESOLVE(get_hook,"fnhook_get");
    RESOLVE(set_hook,"fnhook_set");RESOLVE(room,"fnhook_room");RESOLVE(original,"fnhook_call_original");RESOLVE(alloc_guest,"hle_alloc");RESOLVE(mixed_runtime_dispatch,"rt_dispatch");
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return false;
    worker=CreateThread(NULL,0,ready,NULL,0,NULL);
    if(!worker){shutdown_module();return false;}
    out->name="3U Abyssal first water handler (development, not combat validated)";
    out->shutdown=shutdown_module;return true;
}

#endif
