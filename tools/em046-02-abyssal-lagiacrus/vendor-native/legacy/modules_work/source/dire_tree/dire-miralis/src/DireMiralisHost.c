/* D003: GU Fatalis lifecycle, original em075 rest and phase point queries.
 * Native archive completion, binding, skeletal initialization, playback and
 * animation clocks are retained. Source 258A18C / 258B860 supply the initial
 * water rest. Natural decisions, other handlers, reactions and presentation
 * are deliberately not enabled until their source adapters exist.
 * This is an uninstalled development module, NOT a playable combat release.
 */
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#ifndef MHGU_GUEST_NRO
#include <wchar.h>
#endif
#include "battle_capture_dire.h"
#include "engine_module_api.h"
#include "mg005_host_compat.h"
#include "water_diagnostics.h"
#include "mg001_hook_compat.h"
#include "dire_visibility.h"
#include "dire_host_identity.h"
#include "dire_source_query.h"

#ifndef MHGU_GUEST_NRO
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val;void *thread;uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512 && offsetof(Cpu,simd)==256,"CPU ABI 0.17.9");
typedef void (*GuestFn)(Cpu*);
#endif

enum { MAIN=0x200000,RECORD=0x1428,QUEST=11584,QUEST_G4=11584 };
static inline bool dire_quest_id(uint32_t id){return id==QUEST_G4;}
#ifndef MHGU_GUEST_NRO
#define GB 0x10000000000ULL
#endif
static GuestFn (*lookup)(uint32_t);
static uint32_t (*reg_hle)(const char*,GuestFn),(*get_hook)(uint32_t);
static bool (*set_hook)(uint32_t,uint32_t),(*room)(uint32_t,bool);
static void (*original)(Cpu*,uint32_t),(*host_log)(const char*,...),(*init_log)(const char*,...);
static HANDLE stop_event,worker;
static bool swim_required;
static Cpu *active_cpu;
static bool in_call;
static void (*runtime_dispatch)(Cpu *);
static void forward_original(Cpu *,uint32_t);
static struct {
    uint32_t actor,record,bank;
    bool requested,common_ready,bound,source,rest_started,blocked;
    uint8_t source_ee,initial_reason;
} dm;
#ifdef DIRE_COMBAT_OWNER_HOST
#include "dire_engine_resident.h"
#include "dire_engine_provider.h"
static DireEngineOwner engine;
static DireEngineResident resident;
#ifdef DIRE_RUNTIME_ENTRY
static bool runtime_reset_scene(void);
static bool runtime_after_attach(void);
static bool runtime_reset_after_initialize(void);
static bool runtime_material_step(void);
static bool runtime_intro_fx(void);
static bool runtime_death_native;
static void runtime_interpreter_hook(Cpu *);
static void runtime_token_hook(Cpu *);
static void runtime_rng_hook(Cpu *);
static void runtime_scan_hook(Cpu *);
static void runtime_restart_hook(Cpu *);
static void runtime_root_hook(Cpu *);
static void runtime_status_hook(Cpu *);
static void runtime_stage_hook(Cpu *);
static void runtime_target_hook(Cpu *);
static void runtime_target_command_hook(Cpu *);
static void runtime_water_query_hook(Cpu *);
static void runtime_alert_hook(Cpu *);
static void runtime_intro_area_hook(Cpu *);
static void runtime_intro_camera_hook(Cpu *);
static void runtime_impact_camera_hook(Cpu *);
static void runtime_intro_consumer_hook(Cpu *);
static void runtime_intro_reset_hook(Cpu *);
static void runtime_intro_hunter_hook(Cpu *);
static void runtime_intro_hud_hook(Cpu *);
static void runtime_intro_release(bool);
static void runtime_fx_close(void);
static void runtime_fx_destroy_hook(Cpu *);
static bool runtime_nested_native(void *,unsigned,const unsigned *,unsigned,const float *,unsigned,unsigned *);
static bool runtime_reaction_query(unsigned,unsigned,unsigned *);
static void runtime_reaction_finish_hook(Cpu *);
static void runtime_reaction_species_hook(Cpu *);
static void runtime_reaction_timer_hook(Cpu *);
static void runtime_reaction_play_hook(Cpu *);
static void runtime_reaction_model_hook(Cpu *);
static void runtime_incoming_dispatch_hook(Cpu *);
static void runtime_incoming_ips_bridge(Cpu *);
static void runtime_part_break_hook(Cpu *);
static void runtime_shell_bind_hook(Cpu *);
static void runtime_shell_public_resource_hook(Cpu *);
static void runtime_shell001_init_hook(Cpu *);
static void runtime_shell001_update_hook(Cpu *);
static void runtime_shell_contact_hook(Cpu *);
static void runtime_shell001_delete_hook(Cpu *);
static void runtime_shell001_cancel_hook(Cpu *);
static void runtime_shell_close(void);
static void runtime_capture_efl_hook(Cpu *);
static void runtime_capture_sound_hook(Cpu *);
static void runtime_capture_feedback_hook(Cpu *);
static void runtime_capture_feedback_world_hook(Cpu *);
static void runtime_capture_pattern_hook(Cpu *);
static void runtime_capture_body_hook(Cpu *);
static void runtime_damage_capsule_hook(Cpu *);
static void runtime_damage_scan_hook(Cpu *);
static void runtime_mss_command_hook(Cpu *);
static void runtime_bgm_table_hook(Cpu *);
static void runtime_feedback_step(void);
static void runtime_feedback_reset(void);
#endif
/* The Host constructs the source actor. Bootstrap configures its actual
 * common reset/quest/services and remaining frame/scheduler; it must use
 * resident_configure and may not substitute another actor or guessed donor
 * state. These unresolved services still prevent standalone activation. */
static DireEnginePrepare engine_prepare;
static DireEnginePrepareAsync engine_prepare_async;
static void *engine_prepare_context;
static struct {
    bool constructed,native_initialized,initializing,pending,complete,spawn_received;
    uint32_t native_result;
} bootstrap;
__declspec(dllexport) void dire_miralis_host_source_provider(DireEnginePrepare prepare,void *context) {
    engine_prepare=prepare;engine_prepare_async=NULL;engine_prepare_context=context;
}
/* Pending retains THIS constructed owner and retries on the native lifecycle
 * entry. Legacy bool false is still a rejection, never silently reinterpreted.
 * A provider must finish its actual reset/quest/services before READY. */
__declspec(dllexport) void dire_miralis_host_source_provider_async(
        DireEnginePrepareAsync prepare,void *context) {
    engine_prepare_async=prepare;engine_prepare=NULL;engine_prepare_context=context;
}
#endif

static uint32_t read32(uint32_t a) {
    uint32_t v=0;SIZE_T got=0;
    if(a>=4096)ReadProcessMemory(GetCurrentProcess(),(void*)(GB+a),&v,4,&got);
    return got==4?v:0;
}
static uint16_t read16(uint32_t a) {
    uint16_t v=0;SIZE_T got=0;
    if(a>=4096)ReadProcessMemory(GetCurrentProcess(),(void*)(GB+a),&v,2,&got);
    return got==2?v:0;
}
static uint8_t u8(uint32_t a){return *(uint8_t*)(GB+a);}
static void put32(uint32_t a,uint32_t v){memcpy((void*)(GB+a),&v,4);}
static bool span(uint32_t a,size_t n) {
    if(a<4096 || !n || (uint64_t)a+n>0x100000000ULL)return dmcap_false(__FILE__,__func__,__LINE__);
    for(uint64_t p=a;p<(uint64_t)a+n;) {
        MEMORY_BASIC_INFORMATION m;
        if(!VirtualQuery((void*)(GB+p),&m,sizeof m) || m.State!=MEM_COMMIT || (m.Protect&PAGE_GUARD))return dmcap_false(__FILE__,__func__,__LINE__);
        DWORD prot=m.Protect&255;
        if(prot!=PAGE_READWRITE && prot!=PAGE_EXECUTE_READWRITE && prot!=PAGE_WRITECOPY && prot!=PAGE_EXECUTE_WRITECOPY)return dmcap_false(__FILE__,__func__,__LINE__);
        uint64_t end=(uintptr_t)m.BaseAddress+m.RegionSize-GB;
        if(end<=p)return dmcap_false(__FILE__,__func__,__LINE__);
        p=end;
    }
    return true;
}
static bool target(uint32_t a) {
    if(read32(a)!=MAIN+0x17acaf4 || (read32(a+0xb5f4)&65535)!=13)return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;
    if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}
    uint32_t stage=read32(MAIN+0x188ca48);
    return dire_quest_id(id) && stage && (read32(stage+0x48)&255)==1;
}
static bool managed(uint32_t a){return dm.source && a==dm.actor && target(a);}
#ifdef DIRE_RUNTIME_ENTRY
static void runtime_task_row_hook(Cpu *c) {
    /* GU68310 hard-clamps ordinary rows to140. Source12801 other-row115
     * lives at appended GU row141: GU115's status/part columns differ.
     * Preserve the native caller, side effects and all other selection.
     * kind2 has no spread in both original implementations. */
    const unsigned kind=c->r[1],slot=c->r[2];
    forward_original(c,MAIN+0x68310);
    if(kind!=2 || slot>9999 || c->r[0]!=140)return;
    uint32_t quest=read32(MAIN+0x188ad90),stage=read32(MAIN+0x188ca48);
    if(!quest || !dire_quest_id(read32(quest+0xe0)) || !stage ||
       (read32(stage+0x48)&255)!=1 || !read32(quest+0xa4))return;
    for(unsigned i=0;i<5;i++)if(read32(quest+0x12d4+16*i)==slot) {
        uint32_t record=read32(quest+0xa4);
        if(read16(record+0x64+14*i)==13 && u8(record+0x6b+14*i)==141 &&
           u8(quest+0x14e5+8*i)==141)c->r[0]=141;
        return;
    }
}
#endif
static bool source_bank(uint32_t a) {
    uint32_t resource=read32(a+0xf04),bank=read32(resource+0x64);
    if(read32(a+0x490)!=49 || read32(bank)!=0x00544d4c || read16(bank+4)!=67 || read16(bank+6)!=220)return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<sizeof dire_motion_identity/sizeof dire_motion_identity[0];i++) {
        const DireMotionIdentity *id=dire_motion_identity+i;
        uint32_t clip=read32(bank+8+4*id->slot);
        if(!clip || read32(clip+4)!=id->tracks || read32(clip+8)!=id->frames)return dmcap_false(__FILE__,__func__,__LINE__);
    }
    dm.bank=resource;return true;
}
/* WaterSwim/WaterAbyssal's accepted synchronous game-thread bridge. Nested
 * callbacks execute their native common routine on the supplied Cpu directly.
 */
static bool call(uint32_t rva,const uint32_t *args,unsigned n,const float *fp,unsigned nf,uint32_t *result) {
    if(!active_cpu || in_call || n>12 || nf>3 || !result)return dmcap_false(__FILE__,__func__,__LINE__);
    GuestFn fn=lookup(MAIN+rva);if(!fn)return dmcap_false(__FILE__,__func__,__LINE__);
    Cpu saved=*active_cpu;if(saved.r[13]<0x11000)return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t sp=(saved.r[13]-32)&~15u;
    if(!span(sp-0x10000,0x10020))return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t old[32];uint32_t spill[8]={0};
    memcpy(old,(void*)(GB+sp),32);
    for(unsigned i=4;i<n;i++)spill[i-4]=args[i];
    memcpy((void*)(GB+sp),spill,32);
    for(unsigned i=0;i<4;i++)active_cpu->r[i]=i<n?args[i]:0;
    for(unsigned i=0;i<nf;i++)memcpy(active_cpu->simd+4*i,fp+i,4);
    active_cpu->r[13]=sp;in_call=true;fn(active_cpu);*result=active_cpu->r[0];
    *active_cpu=saved;in_call=false;memcpy((void*)(GB+sp),old,32);return true;
}
static bool invoke(uint32_t rva,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t args[]={a,b,c,d};return call(rva,args,4,NULL,0,r);
}
#ifndef DIRE_COMBAT_OWNER_HOST
static bool request(unsigned category,unsigned action) {
    uint32_t args[]={dm.actor,category,action,2,0},r=0;
    return call(0x76154,args,5,NULL,0,&r);
}
#ifndef DIRE_PREVIEW
static bool play(unsigned clip,unsigned blend,unsigned flags) {
    uint32_t args[]={dm.actor,clip,flags},r=0;float fp[]={(float)blend,0};
    return call(0xafda4,args,3,fp,2,&r);
}
#endif
#endif
static void block_at(const char *where,unsigned line) {
    uint32_t r=0;

    if(!dm.blocked && init_log) {
        DireBattleFlow *f=&resident.actor.update.flow;
        init_log("[DireBLOCK] ms=%u site=%s:%u actor=%08x failed=%u interpreting=%u in_call=%u bootstrap=%u source=%u/%u phase=%u mode=%u pending=%u:%u/%u gu=%u/%u clip=%u clock=%.3f lr=%08x\n",
            (unsigned)GetTickCount64(),where,line,dm.actor,engine.failed,engine.interpreting,in_call,bootstrap.pending,
            f->category,f->action,f->battle.phase.phase,f->battle.phase.mode,
            f->pending,f->pending_category,f->pending_action,u8(dm.actor+0x73e0),u8(dm.actor+0x73e1),
            read16(dm.actor+0x4b4),(double)*(float *)(GB+dm.actor+0x500),active_cpu?active_cpu->r[14]:0);
        if(dmcap_log)dmcap_dump();
    }
    if(!dm.blocked)invoke(0x7e084,dm.actor,0,0,0,&r);
    dm.blocked=true;
}
static void initial_visibility(uint32_t a) {
    memcpy((void*)(GB+a+0x110),dire_visible[0],sizeof dire_visible[0]);
}
#if defined(DIRE_PREVIEW) && !defined(MHGU_GUEST_NRO)
#ifdef DIRE_PHASE_PREVIEW
#include "dire_phase_preview.h"
#else
#include "dire_preview.h"
#endif
#endif
#ifdef DIRE_COMBAT_OWNER_HOST
static bool engine_native_call(void *context,unsigned rva,const unsigned *args,unsigned n,
        const float *fp,unsigned nf,unsigned *result) {
#ifdef DIRE_RUNTIME_ENTRY
    if(in_call)return runtime_nested_native(context,rva,args,n,fp,nf,result);
#endif
    (void)context;return call(rva,args,n,fp,nf,result);
}
static bool engine_native_write(void *context,unsigned address,const void *value,unsigned size) {
    (void)context;memcpy((void*)(GB+address),value,size);return true;
}
static bool engine_native_read(void *context,unsigned address,void *value,unsigned size) {
    (void)context;SIZE_T got=0;
    return ReadProcessMemory(GetCurrentProcess(),(void*)(GB+address),value,size,&got) && got==size;
}
static DireQueryNative *scene_query;
static void *scene_query_thread;
static bool engine_scene_decode_call(void *context,unsigned rva,const unsigned *args,
        unsigned n,const float *fp,unsigned nf,unsigned *result) {
    Cpu *c=context;
    if(n>4 || nf || fp)return dmcap_false(__FILE__,__func__,__LINE__);
    GuestFn fn=lookup(MAIN+rva);if(!fn)return dmcap_false(__FILE__,__func__,__LINE__);
    Cpu saved=*c;
    for(unsigned i=0;i<4;i++)c->r[i]=i<n?args[i]:0;
    fn(c);*result=c->r[0];*c=saved;return true;
}
static void engine_scene_prepare_hook(Cpu *c) {
    if(scene_query && c->thread==scene_query_thread &&
       c->r[0]==scene_query->manager && c->r[14]==MAIN+0x181be0)
        dire_engine_query_native_prepare(scene_query,c->r[1],c->r[3]);
    forward_original(c,MAIN+0xc3d3d0);
}
static void engine_scene_hit_hook(Cpu *c) {
    if(!scene_query || c->thread!=scene_query_thread) {
        forward_original(c,MAIN+0x181f40);return;
    }
    /* Nested native getter calls use this Cpu directly. Calling the outer
     * synchronous bridge here would be rejected by in_call. */
    DireCombatNative decode={.context=c,.call=engine_scene_decode_call};
    dire_engine_query_native_hit(scene_query,&decode,c->r[1],c->r[2]);
    c->r[0]=0; /* GU181F40's continue result; no host ground list is filled. */
}
static bool engine_scene_execute(void *context,DireQueryNative *q,uint8_t area) {
    (void)context;
    if(!active_cpu || in_call || scene_query)return dmcap_false(__FILE__,__func__,__LINE__);
    /*49BA8 ->18192C obtains this exact live sCollision singleton. */
    q->manager=read32(MAIN+0x21270e0);
    if(!q->manager)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!q->upper && !dire_engine_query_native_top(q,&q->start[1]))return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t saved_sp=active_cpu->r[13];
    if(saved_sp<0x11040)return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t position=(saved_sp-32)&~15u;
    if(!span(position,32))return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[32];memcpy(saved,(void*)(GB+position),32);
    memcpy((void*)(GB+position),q->start,12);
    active_cpu->r[13]=position;
    scene_query=q;scene_query_thread=active_cpu->thread;
    unsigned args[]={q->manager,position,0,area,0,0,0,0,0},result;
    bool ok=call(0x1819b8,args,9,NULL,0,&result);
    scene_query=NULL;scene_query_thread=NULL;
    active_cpu->r[13]=saved_sp;memcpy((void*)(GB+position),saved,32);
    return ok;
}
static DireWallNative *scene_wall;
static void *scene_wall_thread;
static void engine_wall_prepare_hook(Cpu *c) {
    if(scene_wall && c->thread==scene_wall_thread) {
        unsigned filter=read32(c->r[13]);
        if(!dire_engine_wall_native_prepare(scene_wall,filter))scene_wall->failed=true;
    }
    forward_original(c,MAIN+0xc25c48);
}
static void engine_wall_hit_hook(Cpu *c) {
    if(!scene_wall || c->thread!=scene_wall_thread) {
        forward_original(c,MAIN+0x18285c);return;
    }
    /*18285C receives collision result in r1, raw hit in r2. Its normal
     * GU actor/contact publication is replaced by source2134DE4 above. */
    dire_engine_wall_native_hit(scene_wall,c->r[1],c->r[2]);c->r[0]=0;
}
static void engine_wall_predicate_hook(Cpu *c) {
    if(!scene_wall || c->thread!=scene_wall_thread || scene_wall->request->kind!=1) {
        forward_original(c,MAIN+0x1825dc);return;
    }
    unsigned accepted=0;
    if(!dire_engine_wall_native_accept(scene_wall,c->r[1],&accepted))scene_wall->failed=true;
    c->r[0]=accepted;
}
static void engine_wall_response_hook(Cpu *c) {
    if(!scene_wall || c->thread!=scene_wall_thread ||
       (scene_wall->request->kind!=1 && scene_wall->request->kind!=2)) {
        forward_original(c,MAIN+0xc28a98);return;
    }
    /* C28A98's fp is entrySP-8: fp+C is entrySP+4 (movement),
     * fp+20 is entrySP+18 (normal). Save addresses before original. */
    unsigned base=c->r[1],movement=read32(c->r[13]+4),normal=read32(c->r[13]+0x18);
    forward_original(c,MAIN+0xc28a98);
    if(!dire_engine_wall_native_response(scene_wall,base,movement,normal))scene_wall->failed=true;
}
static bool engine_wall_execute(void *context,DireWallNative *h,const DireWallRequest *q,
        DireWallResult *r) {
    (void)context;
    if(!active_cpu || in_call || scene_wall || scene_query || (q->kind>2 && q->kind!=5))return dmcap_false(__FILE__,__func__,__LINE__);
    h->manager=read32(MAIN+0x21270e0);if(!h->manager)return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t saved_sp=active_cpu->r[13];if(saved_sp<0x11040)return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t storage=(saved_sp-32)&~15u;if(!span(storage,32))return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[32];memcpy(saved,(void*)(GB+storage),32);
    memcpy((void*)(GB+storage),q->current,12);
    memcpy((void*)(GB+storage+16),q->previous,12);
    active_cpu->r[13]=storage;scene_wall=h;scene_wall_thread=active_cpu->thread;
    /* Native actor=NULL prevents Fatalis virtuals from replacing source
     * semantics.1824E8 selects originalC17AF0 through options20000;
     * scopedC25C48 restores source constructor strategy0/iterations10.
     * Kind0 retains1825DC's actorNULL acceptance. Only source kind1 replaces
     * it with213AD38 height filtering; kinds1/2 apply per-response D8 policy.
     * source2132E0C movement/geometry equivalence remains unverified.
     * Source wall flags are EXCLUSION bits; do not use the ray3FFFFFFF. */
    unsigned args[]={h->manager,0,q->area,storage,storage+16,q->flags,0x20000},result;
    bool ok=call(0x182374,args,7,&q->radius,1,&result);
    scene_wall=NULL;scene_wall_thread=NULL;
    if(ok) {
        float solved[3];memcpy(solved,(void*)(GB+storage),12);
        for(unsigned i=0;i<3;i++)r->position[i]=solved[i]-q->offset[i];
    }
    active_cpu->r[13]=saved_sp;memcpy((void*)(GB+storage),saved,32);return ok;
}
#endif
static void init_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!target(a)){forward_original(c,MAIN+0xd8089c);return;}
    if(dm.actor!=a){
        memset(&dm,0,sizeof dm);dm.actor=a;
#ifdef DIRE_COMBAT_OWNER_HOST
        memset(&bootstrap,0,sizeof bootstrap);
#endif
    }
    Cpu *old=active_cpu;active_cpu=c;uint32_t r=0,arc=0;
    if(!dm.bound) {
        uint32_t manager=read32(MAIN+0x18571e8);
        if(!manager || !invoke(0x152c68,manager,48,13,0,&arc))goto pending;
        if(!arc && !dm.requested) {
            /* M001 preload lesson: a bridge failure has not submitted a native
             * request. Retry it; an accepted asynchronous request is kept once. */
            if(invoke(0x15334c,manager,13,0,0,&r))dm.requested=true;
            goto pending;
        }
        if(!arc || !(read32(arc+80)&1) || (read32(arc+80)&16))goto pending;
        if(!dm.common_ready) {
            if(!invoke(0x6f250,a,0,0,0,&r) || !r)goto pending;
            dm.common_ready=true;
        }
        /* Common init success and all native dependencies ready are separate
         * stages. Do not repeat a successful initializer while waiting. */
        if(!u8(a+0x7652) || !read32(a+0xfc) || !read32(a+0xf04) || !read32(a+0x75cc) ||
           !read32(a+0x75e8) || !read32(a+0x75ec) || !read32(a+RECORD))goto pending;
        dm.bound=true;dm.source=source_bank(a);dm.record=read32(a+RECORD);
    }
    /* Ordinary Fatalis retains its original init and all virtual behavior.
     * The 49-bone/source-bank identity is required before any bypass applies.
     */
#ifdef DIRE_COMBAT_OWNER_HOST
    if(dm.source) {
        if(bootstrap.complete){c->r[0]=bootstrap.native_result;active_cpu=old;return;}
        if(dm.blocked){c->r[0]=bootstrap.native_result;active_cpu=old;return;}
        if(!bootstrap.constructed) {
            DireCombatNative native={NULL,a,dm.record,engine_native_call,engine_native_write};
            dire_engine_resident_construct(&resident,&engine,&native);
            bootstrap.constructed=true;bootstrap.pending=true;
            dm.source_ee=0;dm.rest_started=false;
        }
        if(!bootstrap.native_initialized) {
            /* D8089C -> C9EB0 -> AD59C -> B8C54 -> virtual1D8. That
             * callback records the REAL reset reason; it must not enter a
             * previous actor/provider or spawn before source initialization.
             * Retain native common resource/slot setup exactly once. */
            bootstrap.initializing=true;
            forward_original(c,MAIN+0xd8089c);
            bootstrap.initializing=false;bootstrap.native_initialized=true;
            bootstrap.native_result=c->r[0];
        }
        const DireCombatNative native={NULL,a,dm.record,engine_native_call,engine_native_write};
        DireEnginePrepareResult result=engine_prepare_async?
            engine_prepare_async(engine_prepare_context,&native,dm.bank,&engine):
            (engine_prepare && engine_prepare(engine_prepare_context,&native,dm.bank,&engine)?
                DIRE_PREPARE_READY:DIRE_PREPARE_REJECTED);
        if(result==DIRE_PREPARE_PENDING)goto pending;
        if(result!=DIRE_PREPARE_READY || !bootstrap.spawn_received ||
           engine.actor!=&resident.actor || !engine.capture || !engine.publish ||
           engine.native.actor!=a || engine.native.record!=dm.record)block_at(__func__,__LINE__);
        else {
            dire_engine_resident_attach(&resident);
            dire_engine_owner_native_inputs(&engine,engine_native_read,NULL);
            if(!engine.query_scene.collect && !engine.query_scene.upper)
                dire_engine_owner_native_query_bind(&engine,engine_scene_execute,NULL);
            if(!engine.wall_scene.solve)
                dire_engine_owner_native_wall_bind(&engine,engine_wall_execute,NULL);
            if(
#ifdef DIRE_RUNTIME_ENTRY
               !runtime_after_attach() ||
#endif
               !dire_engine_owner_initialize(&engine) ||
#ifdef DIRE_RUNTIME_ENTRY
               !runtime_reset_after_initialize() ||
#endif
               !dire_engine_owner_spawn(&engine,dm.initial_reason))block_at(__func__,__LINE__);
            else {
                dire_engine_resident_initial_position(&resident);
#ifdef DIRE_RUNTIME_ENTRY
                if(!runtime_reset_scene())block_at(__func__,__LINE__);
                else bootstrap.complete=true;
#else
                bootstrap.complete=true;
#endif
            }
        }
        if(dm.blocked && !dire_engine_model_release_pending(&engine.pending))
            engine.failed=true;
        bootstrap.pending=false;c->r[0]=bootstrap.native_result;
        active_cpu=old;return;
    }
#endif
    forward_original(c,MAIN+0xd8089c);
    if(dm.source) {
        dm.source_ee=0;dm.rest_started=false;dm.blocked=false;
#ifdef DIRE_COMBAT_OWNER_HOST
        /* Source owner returns from the staged path above. */
#elif defined(DIRE_PREVIEW)
        preview_reset();
        if(!invoke(0xbc8b0,a,0,0,0,&r) || !request(0,4))block_at(__func__,__LINE__);
#else
        /* Normal source258A18C initializes mode2 and native request0/4.
         * Only that branch is supported by this development component.
         */
        if(dm.initial_reason==1 || dm.initial_reason==2 || dm.initial_reason==4)block_at(__func__,__LINE__);
        else if(!invoke(0xbc8b0,a,2,0,0,&r) || !request(0,4))block_at(__func__,__LINE__);
#endif
    }
    active_cpu=old;return;
pending:
    put32(a+12,(read32(a+12)&~7u)|1u);c->r[0]=0;active_cpu=old;
}
static void destroy_hook(Cpu *c) {
    if(c->r[0]==dm.actor){
#ifdef DIRE_COMBAT_OWNER_HOST
        /* Source2277438 owns D58 separately from the native bound model.
         * Release it on the game-thread Cpu before native actor destruction;
         * the original destructor still releases F0 and skeletal buffers. */
        Cpu *old=active_cpu;active_cpu=c;
#ifdef DIRE_RUNTIME_ENTRY
        runtime_intro_release(false);
        runtime_fx_close();
        runtime_shell_close();
#endif
        if(!dire_engine_model_release_pending(&engine.pending) && host_log)
            host_log("[DireMiralisHost] pending model release transport failed\n");
        active_cpu=old;
        memset(&engine,0,sizeof engine);
        memset(&resident,0,sizeof resident);
        memset(&bootstrap,0,sizeof bootstrap);
#endif
        memset(&dm,0,sizeof dm);
    }
    forward_original(c,MAIN+0xd80844);
}
static void spawn_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd808f0);return;}
    initial_visibility(c->r[0]);dm.source_ee=0;dm.initial_reason=(uint8_t)c->r[1];
#ifdef DIRE_COMBAT_OWNER_HOST
    bootstrap.spawn_received=true;
    if(bootstrap.initializing || bootstrap.pending){c->r[0]=0;return;}
    if(engine.actor && !dm.blocked) {
        Cpu *old=active_cpu;active_cpu=c;
        if(!dire_engine_owner_spawn(&engine,dm.initial_reason))block_at(__func__,__LINE__);
        else dire_engine_resident_initial_position(&resident);
        active_cpu=old;
    }
#endif
    dm.rest_started=false;c->r[0]=0;
}
static void motion_changed_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd8e044);return;}
    /* +13C callback can be nested inside AFDA4. Retain CA22C synchronously,
     * suppress only Fatalis clip-specific masks and action policy.
     */
    lookup(MAIN+0xca22c)(c);c->r[0]=0;
}
static void action_start_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd80c84);return;}
    dm.rest_started=false;c->r[0]=0;
}
static void dispatch_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd8d7ac);return;}
    Cpu *old=active_cpu;active_cpu=c;
#if !defined(DIRE_COMBAT_OWNER_HOST) && !defined(DIRE_PREVIEW)
    uint32_t r=0;
#endif
    if(dm.blocked)goto end;
#ifdef DIRE_COMBAT_OWNER_HOST
    if(!bootstrap.pending && !dire_engine_owner_dispatch(&engine))block_at(__func__,__LINE__);
#elif defined(DIRE_PREVIEW)
    preview_dispatch();goto end;
#else
    unsigned cat=u8(dm.actor+0x73e0),act=u8(dm.actor+0x73e1);
    if(cat!=0 || act!=4){block_at(__func__,__LINE__);goto end;}
    /* Actual source258B860, EE=0 branch. Do not manufacture source3F9 or
     * redirect the EE=1 branch to an arbitrary idle. Those producers await
     * the natural/state adapter.
     */
    if(dm.source_ee&4){block_at(__func__,__LINE__);goto end;}
    if(!dm.rest_started) {
        dm.rest_started=true;
        if(!invoke(0xbc8b0,dm.actor,2,0,0,&r) ||
           (read16(dm.actor+0x4b4)!=1 && !play(1,20,1)))block_at(__func__,__LINE__);
    } else if(!invoke(0xb0a84,dm.actor,0,0,0,&r))block_at(__func__,__LINE__);
    else if(r) {
        /* Source25B5734: preserve its status/flags request and think flag;
         * never call GU75224, which forces land mode.
         */
        if(!invoke(0xbc8b0,dm.actor,2,0,0,&r) || !invoke(0x816d0,dm.actor,0,0,0,&r))block_at(__func__,__LINE__);
        else {
            unsigned next=r && (read32(dm.record+0x1a8)&0x40)?5:4;
            if(!request(0,next) || !invoke(0x82510,dm.actor,0,0,0,&r))block_at(__func__,__LINE__);
        }
    }
#endif
end:c->r[0]=0;active_cpu=old;
}
static void ai_hook(Cpu *c) {
#ifdef DIRE_COMBAT_OWNER_HOST
    if(!managed(c->r[0])){forward_original(c,MAIN+0x82ddc);return;}
    /* The scheduler's actual82DDC transport re-enters this entry once. Run
     * original directly on its Cpu; do not enter another source update. */
    if(engine.interpreting && in_call){forward_original(c,MAIN+0x82ddc);return;}
    Cpu *old=active_cpu;active_cpu=c;
    if(!dm.blocked && !bootstrap.pending && !dire_engine_owner_think(&engine))block_at(__func__,__LINE__);
    c->r[0]=0;active_cpu=old;
#else
    /* No donor EMC/fallback decisions run on the source skeleton. Source
     * natural EMC dispatch will replace this boundary in the combat adapter.
     */
    if(managed(c->r[0])){c->r[0]=0;return;}forward_original(c,MAIN+0x82ddc);
#endif
}
#define BYPASS(name,rva) static void name(Cpu *c){ \
    if(managed(c->r[0])){c->r[0]=0;return;}forward_original(c,MAIN+rva);}
#ifdef DIRE_COMBAT_OWNER_HOST
static void species_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd81a08);return;}
    Cpu *old=active_cpu;active_cpu=c;
    if(!dm.blocked && !bootstrap.pending && !dire_engine_owner_species(&engine))block_at(__func__,__LINE__);
    c->r[0]=0;active_cpu=old;
}
static void frame_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xadb3c);return;}
    /* AD7B4 calls ADB3C for the active actor frame. Taking over only the
     * Fatalis virtual208 callback D80EEC leaves donor physics/FK and BOTH
     * intrusive body registrations in ADB3C running after the source stage.
     * Own the whole common boundary; the provider supplies source25ADDAC,
     * including its gates. Never run the donor tail after that source frame. */
    Cpu *old=active_cpu;active_cpu=c;
    if(!dm.blocked && !bootstrap.pending && !dire_engine_owner_frame(&engine))block_at(__func__,__LINE__);
    c->r[0]=0;active_cpu=old;
}
BYPASS(donor_frame_hook,0xd80eec)
static void script_request_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0x76154);return;}
#ifdef DIRE_RUNTIME_ENTRY
    /* Only the retained corpse controller owns native terminal requests.
     * Its real76154 acceptance must run; an EMC request is not acceptance. */
    if(runtime_death_native){forward_original(c,MAIN+0x76154);return;}
#endif
    /* Scoped native EMC callbacks use memory/typed services. No nested call
     * bridge and no native-kind -> source-kind numeric assumption. */

    if(dmcap_log && !dm.blocked && !bootstrap.pending && (!engine.interpreting || c->r[3]!=0))
        dmcap_log("[DireRequestMismatch] ms=%llu actor=%08x category=%u action=%u native_kind=%u interpreting=%u lr=%08x pc=%08x\n",
            GetTickCount64(),c->r[0],c->r[1],c->r[2],c->r[3],engine.interpreting,c->r[14],c->pc);
    if(!dm.blocked && !bootstrap.pending)
        dire_engine_owner_script_request(&engine,c->r[1],c->r[2],c->r[3]);
    c->r[0]=0;
}
static void presentation_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd8d8f8);return;}
    Cpu *old=active_cpu;active_cpu=c;
    if(!dm.blocked && !bootstrap.pending &&
       !dire_engine_owner_presentation(&engine,read16(dm.actor+0x4b4)))block_at(__func__,__LINE__);
#ifdef DIRE_RUNTIME_ENTRY
    /* Source25B1C24 calls material virtual1C4 after presentation. GU's
     * remaining210->20C(empty)->AF3F8 tail changes draw/status flags only. */
    if(!dm.blocked && !bootstrap.pending && !runtime_material_step())block_at(__func__,__LINE__);
    if(!dm.blocked && !bootstrap.pending && !runtime_intro_fx())block_at(__func__,__LINE__);
    if(!dm.blocked && !bootstrap.pending)runtime_feedback_step();
#endif
    c->r[0]=0;active_cpu=old;
}
#else
BYPASS(species_hook,0xd81a08)
BYPASS(frame_hook,0xd80eec)
#ifdef DIRE_COMBAT_COMPONENTS
#include "dire_combat_native.h"
static bool combat_native_call(void *context,unsigned rva,const unsigned *args,unsigned n,
                               const float *fp,unsigned nf,unsigned *result) {
    (void)context;return call(rva,args,n,fp,nf,result);
}
static bool combat_native_write(void *context,unsigned address,const void *value,unsigned size) {
    (void)context;memcpy((void*)(GB+address),value,size);return true;
}
static void presentation_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd8d8f8);return;}
    Cpu *old=active_cpu;active_cpu=c;
    DireCombatNative host={NULL,dm.actor,dm.record,combat_native_call,combat_native_write};
    if(!dm.blocked && !dire_combat_native_presentation(&host,read16(dm.actor+0x4b4)))block_at(__func__,__LINE__);
    c->r[0]=0;active_cpu=old;
}
#else
BYPASS(presentation_hook,0xd8d8f8)
#endif
#endif
#if defined(DIRE_PREVIEW) && !defined(MHGU_GUEST_NRO)
#ifdef DIRE_PHASE_PREVIEW
/* 3U 25A6178 -> 2135C44/2135330 excludes category4 from the main
 * ground list (213578C/21358E4/2135930). GU's material filter181F40
 * reads attribute1, whereas water belongs to attribute0. Reject it before
 * collection, so neither primary5B4 nor secondary980 can contain water.
 * Scope is synchronous BDF1C on this actor/thread; other scene users retain
 * their queries. C1BF24/C1C26C read the actual static SBC group, before GU's
 * 1815A4 category-to-actor mapping. No height/coordinate heuristic. */
static bool preview_ground_query;
static void *preview_ground_thread;
static void preview_ground_query_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xbdf1c);return;}
    bool saved=preview_ground_query;void *thread=preview_ground_thread;
    preview_ground_query=true;preview_ground_thread=c->thread;
    forward_original(c,MAIN+0xbdf1c);
    preview_ground_query=saved;preview_ground_thread=thread;
}
static void preview_ground_hit_hook(Cpu *c) {
    uint32_t hit=c->r[1];
    if(preview_ground_query && c->thread==preview_ground_thread &&
       read32(hit+0x1c)==~0u && !read32(hit+0x34) && !read32(hit+0x18)) {
        Cpu saved=*c;unsigned category=0;bool is_static=false;
        c->r[0]=hit;lookup(MAIN+0xc1bf24)(c);
        if(c->r[0]==1) {
            is_static=true;
            c->r[0]=hit;c->r[1]=0;lookup(MAIN+0xc1c26c)(c);category=c->r[0];
        }
        *c=saved;
        /* Source main mask FFFF excludes4 and2000; category0 is no ground. */
        if(is_static && !(category&0xdffb)){c->r[0]=0;return;}
    }
    forward_original(c,MAIN+0x181f40);
}
static uint32_t preview_ground_material(uint32_t value){return value&~0x1004u;}
static void preview_ground_attribute_hook(Cpu *c) {
    bool adapt=preview_ground_query && c->thread==preview_ground_thread &&
        c->r[1]==1 && c->r[14]==MAIN+0x181fdc;
    forward_original(c,MAIN+0xc1c26c);
    /* GU181F40 rejects material bits1004; source2135924 accepts by category
     * instead. Imported sea-bed106 includes4. Translate only this collector's
     * attribute read; never mutate SBC, wall queries or1815A4 material output. */
    if(adapt)c->r[0]=preview_ground_material(c->r[0]);
}
static void preview_floor_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xbf340);return;}
    phase_preview_floor();c->r[0]=0;
}
#else
BYPASS(preview_floor_hook,0xbf340)
#endif
BYPASS(preview_slope_hook,0xbe010)
#endif
static void query_hook(Cpu *c) {
    if(!managed(c->r[0])){forward_original(c,MAIN+0xd817f0);return;}
#ifdef DIRE_RUNTIME_ENTRY
    if(runtime_reaction_query(c->r[0],c->r[1],&c->r[0]))return;
#endif
#ifdef DIRE_COMBAT_OWNER_HOST
    unsigned result=0;
    if(!dm.blocked && !bootstrap.pending)dire_engine_owner_query(&engine,c->r[1],&result);
    c->r[0]=result;
#else
    unsigned query=c->r[1];
    /* These depend on source state/target producers still pending. Prevent a
     * future caller from treating the old blanket false as a valid decision.
     * This hook may be nested, so it does not bridge into guest services. */
    if(query>=3 && query<=6){dm.blocked=true;c->r[0]=0;return;}
    float xyz[3];memcpy(xyz,(void*)(GB+dm.record+0x40),sizeof xyz);
    c->r[0]=dire_source_query(query,dm.source_ee,u8(dm.actor+0x1054),xyz);
#endif
}
typedef struct {uint32_t rva,hle;const char *name;GuestFn fn;} Hook;
static Hook hooks[]={
    {0xd8089c,0,"miralis_host_init",init_hook},
    {0xd80844,0,"miralis_host_destroy",destroy_hook},
    {0xd808f0,0,"miralis_host_spawn",spawn_hook},
    {0xd8e044,0,"miralis_host_motion",motion_changed_hook},
    {0xd80c84,0,"miralis_host_action_start",action_start_hook},
    {0xd8d7ac,0,"miralis_host_dispatch",dispatch_hook},
    {0xd81a08,0,"miralis_host_species",species_hook},
#ifdef DIRE_COMBAT_OWNER_HOST
    {0xd80eec,0,"miralis_host_donor_frames",donor_frame_hook},
    {0xadb3c,0,"miralis_source_common_frame",frame_hook},
#else
    {0xd80eec,0,"miralis_host_frames",frame_hook},
#endif
    {0xd8d8f8,0,"miralis_host_presentation",presentation_hook},
    {0xd817f0,0,"miralis_host_query",query_hook},
    {0x82ddc,0,"miralis_host_decisions_pending",ai_hook},
#ifdef DIRE_COMBAT_OWNER_HOST
    {0x76154,0,"miralis_source_script_request",script_request_hook},
    {0xc3d3d0,0,"miralis_source_scene_query",engine_scene_prepare_hook},
    {0x181f40,0,"miralis_source_scene_raw_hit",engine_scene_hit_hook},
    {0x18285c,0,"miralis_source_wall_contact",engine_wall_hit_hook},
    {0xc25c48,0,"miralis_source_wall_prepare",engine_wall_prepare_hook},
    {0x1825dc,0,"miralis_source_wall_land_predicate",engine_wall_predicate_hook},
    {0xc28a98,0,"miralis_source_wall_land_response",engine_wall_response_hook},
#ifdef DIRE_RUNTIME_ENTRY
    {0x68310,0,"miralis_source_task_other_row",runtime_task_row_hook},
    {0x4201c,0,"miralis_source_effect_retirement",runtime_fx_destroy_hook},
    {0x4a1c84,0,"miralis_source_shell_root",runtime_shell_bind_hook},
    {0x3fb104,0,"miralis_source_shell001_init",runtime_shell001_init_hook},
    {0x3fbb30,0,"miralis_source_shell001_update",runtime_shell001_update_hook},
    {0x4a2360,0,"miralis_source_shell_contact_pass",runtime_shell_contact_hook},
    {0x152960,0,"miralis_source_shell_public_resource",runtime_shell_public_resource_hook},
    {0x3fbed0,0,"miralis_source_shell001_cancel",runtime_shell001_cancel_hook},
    {0x43b488,0,"miralis_source_shell001_delete",runtime_shell001_delete_hook},
    {0xd81bb0,0,"miralis_source_reaction_finish",runtime_reaction_finish_hook},
    {0x6bff0,0,"miralis_source_reaction_event",runtime_reaction_species_hook},
    {0xa0d10,0,"miralis_source_reaction_timer",runtime_reaction_timer_hook},
    {0xafda4,0,"miralis_source_reaction_play",runtime_reaction_play_hook},
    {0x53a1dc,0,"miralis_source_reaction_model",runtime_reaction_model_hook},
    {0x9a828,0,"miralis_source_incoming_dispatch",runtime_incoming_dispatch_hook},
    {0x99f98,0,"miralis_source_part_break_notification",runtime_part_break_hook},
    {0x82f80,0,"miralis_source_interpreter_scope",runtime_interpreter_hook},
    {0x50ce0,0,"miralis_source_token_prelude",runtime_token_hook},
    {0x496f0,0,"miralis_source_script_random",runtime_rng_hook},
    {0x8e144,0,"miralis_source_script_percent",runtime_scan_hook},
    {0x8282c,0,"miralis_source_script_reset",runtime_restart_hook},
    {0xb88f8,0,"miralis_source_root_no_donor",runtime_root_hook},
    {0x82020,0,"miralis_source_no_group20",runtime_status_hook},
    {0x49224,0,"miralis_source_stage_predicate",runtime_stage_hook},
    {0xc46c8,0,"miralis_source_live_target",runtime_target_hook},
    {0x862cc,0,"miralis_source_target_command",runtime_target_command_hook},
    {0x87f6c,0,"miralis_source_water_target_query",runtime_water_query_hook},
    {0xbcb9c,0,"miralis_source_encounter_alert",runtime_alert_hook},
    {0x3ad988,0,"miralis_de067_first_area",runtime_intro_area_hook},
    {0x1de34,0,"miralis_de067_event_camera",runtime_intro_camera_hook},
    {0x22350,0,"miralis_source_shell_camera_final",runtime_impact_camera_hook},
    {0x149c0,0,"miralis_de067_event_consumer",runtime_intro_consumer_hook},
    {0x1e954,0,"miralis_de067_camera_reset",runtime_intro_reset_hook},
    {0x29b8e8,0,"miralis_de067_hunter",runtime_intro_hunter_hook},
    {0x66601c,0,"miralis_de067_hud",runtime_intro_hud_hook},
    {0xaece50,0,"miralis_capture_efl_feedback_scope",runtime_capture_efl_hook},
    {0x4e0d80,0,"miralis_capture_sound_feedback_scope",runtime_capture_sound_hook},
    {0xc0ab50,0,"miralis_capture_feedback_request",runtime_capture_feedback_hook},
    {0xc0af28,0,"miralis_capture_feedback_world_request",runtime_capture_feedback_world_hook},
    {0x86eb10,0,"miralis_capture_vibration_pattern",runtime_capture_pattern_hook},
    {0x7dc2c,0,"miralis_capture_body_attack",runtime_capture_body_hook},
    {0x282914,0,"miralis_damage_native_capsule",runtime_damage_capsule_hook},
    {0x16b15c,0,"miralis_damage_native_scan",runtime_damage_scan_hook},
    {0x4d74f8,0,"miralis_source_mss_command",runtime_mss_command_hook},
    {0x4e60d4,0,"miralis_source_bgm_table",runtime_bgm_table_hook},
#endif
#endif
#if defined(DIRE_PREVIEW) && !defined(MHGU_GUEST_NRO)
    {0xbf340,0,"miralis_preview_fixed_height",preview_floor_hook},
    {0xbe010,0,"miralis_preview_fixed_slope",preview_slope_hook},
#ifdef DIRE_PHASE_PREVIEW
    {0xbdf1c,0,"miralis_ground_query_scope",preview_ground_query_hook},
    {0x181f40,0,"miralis_ground_exclude_water",preview_ground_hit_hook},
    {0xc1c26c,0,"miralis_ground_source_material",preview_ground_attribute_hook},
#endif
#endif
};
#define COUNT (sizeof hooks/sizeof hooks[0])
#ifdef DIRE_RUNTIME_ENTRY
#ifndef DIRE_RUNTIME_SIG_SCAN
#include "dire_runtime_signatures_gen.h"
_Static_assert(DIRE_HOST_SIGNATURES_COUNT==COUNT,"runtime hook signatures");
#endif
#elif defined(DIRE_COMBAT_OWNER_HOST)
#include "dire_engine_signatures.h"
#elif defined(DIRE_PREVIEW)
#include "dire_preview_signatures.h"
#else
#include "dire_host_signatures.h"
#endif
/* Reuse the common installer; forwarding uses the same rt_dispatch ABI as
 * Ceadeus/WaterSwim, not dispatch_lookup on an HLE token. */
#include "../../mh3u-runtime/gu_hook_chain.h"
static Mh3uHookSpec chain_hooks[COUNT];
static bool chain_lookup(uint32_t pc){return lookup(pc)!=NULL;}
static uint32_t chain_register(const char *name,void *fn){return reg_hle(name,(GuestFn)fn);}
static bool chain_read(uint32_t pc,uint8_t *out,size_t n) {
    SIZE_T got=0;
    if(!ReadProcessMemory(GetCurrentProcess(),(void*)(GB+pc),out,n,&got) || got!=n)return false;
    for(size_t i=0;i+4<=n;i+=4) {
        uint32_t word;memcpy(&word,out+i,4);
        word=mg005_effective_word(pc+(uint32_t)i,word);
        memcpy(out+i,&word,4);
    }
    return true;
}
static void forward_original(Cpu *c,uint32_t pc) {
    for(unsigned i=0;i<COUNT;i++)if(MAIN+chain_hooks[i].rva==pc && chain_hooks[i].previous_hle) {
        uint32_t prev=chain_hooks[i].previous_hle;
        if(!mg001_is_interp_stub(prev,pc)){c->pc=prev;runtime_dispatch(c);return;}
        break;
    }
    original(c,pc);
}
static Mh3uHookHost chain_host(void) {
    return (Mh3uHookHost){chain_lookup,room,get_hook,set_hook,chain_register,chain_read};
}

/* The delivered 97DDC ends in B 9A828. Both are interpreted IPS ranges:
 * runtime 0.17.9 interp_run follows that edge without fnhook_enter.
 * Route the existing LDR-PC veneer literal through the same source capture.
 * Foreign calls retain the previously installed DLL chain before the NRO.
 * A forwarding scope prevents original(9A828) from entering that chain twice.
 * Addresses/signatures are for the validated MG005 loader layout only. */
enum { DIRE_INCOMING_NRO=0x33b0a04u };
static uint32_t dire_incoming_literal;
static _Thread_local bool runtime_incoming_dispatch_forwarding;
static unsigned runtime_incoming_ips_hle;
static bool runtime_incoming_ips_installed;
static bool runtime_incoming_ips_ready(void) {
    if(read32(MAIN+0x98e54)!=0xea000673u) return false;
#ifdef MHGU_GUEST_NRO
    /* On pure-NRO guest, mh3u_hooks_install() hooks 0x9a828 directly by
     * chaining the 0xE28FF7xx veneer literal (Dire -> WaterAbyssal -> NRO). */
    return true;
#else
    uint32_t w = mg005_effective_word(MAIN+0x9a828, read32(MAIN+0x9a828));
    if((w & 0xFFFFFF00u) != 0xE28FF700u) return false;
    uint32_t veneer = (MAIN + 0x9a828u + 8u) + ((w & 0xFFu) << 18);
    if(read32(veneer) != 0xe51ff004u || read32(veneer + 4u) != DIRE_INCOMING_NRO) return false;
    dire_incoming_literal = veneer + 4u;
    return true;
#endif
}
static void uninstall(void) {
    if(runtime_incoming_ips_installed && dire_incoming_literal && read32(dire_incoming_literal)==runtime_incoming_ips_hle)
        put32(dire_incoming_literal,DIRE_INCOMING_NRO);
    runtime_incoming_ips_installed=false;

    if(!get_hook || !set_hook)return;
    Mh3uHookHost host=chain_host();mh3u_hooks_uninstall(&host,chain_hooks,COUNT);
    for(unsigned i=0;i<COUNT;i++)hooks[i].hle=0;
}
static bool install(void) {
    if(!runtime_incoming_ips_ready())return dmcap_false(__FILE__,__func__,__LINE__);
    if(!lookup(MAIN+0xca22c))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<COUNT;i++) {
        chain_hooks[i]=(Mh3uHookSpec){.rva=hooks[i].rva,.name=hooks[i].name,.fn=(void*)hooks[i].fn,
            .shared=true};
    }
    Mh3uHookHost host=chain_host();
    if(!mh3u_hooks_install(&host,chain_hooks,dire_host_signatures,COUNT))return dmcap_false(__FILE__,__func__,__LINE__);

    for(unsigned i=0;i<COUNT;i++)hooks[i].hle=chain_hooks[i].hle;
#ifndef MHGU_GUEST_NRO
    runtime_incoming_ips_hle=reg_hle("miralis_source_incoming_ips_bridge",runtime_incoming_ips_bridge);
    if(!runtime_incoming_ips_hle){uninstall();return dmcap_false(__FILE__,__func__,__LINE__);}
    put32(dire_incoming_literal,runtime_incoming_ips_hle);
    runtime_incoming_ips_installed=true;
#endif

    return true;
}
#include "dire_swim_dependency.h"
#ifndef MHGU_GUEST_NRO
static bool enabled_swim(void) {
    HMODULE self=NULL;wchar_t path[32768];
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            (LPCWSTR)(uintptr_t)&enabled_swim,&self) || !GetModuleFileNameW(self,path,32768))return dmcap_false(__FILE__,__func__,__LINE__);
    /* engine_modules/<module>/<module>.dll -> engine_modules/enabled.txt */
    for(unsigned i=0;i<2;i++) {wchar_t *p=wcsrchr(path,L'\\');if(!p)return dmcap_false(__FILE__,__func__,__LINE__);*p=0;}
    if(wcslen(path)+13>=32768)return dmcap_false(__FILE__,__func__,__LINE__);
    wcscat(path,L"\\enabled.txt");FILE *f=_wfopen(path,L"rb");if(!f)return dmcap_false(__FILE__,__func__,__LINE__);
    char line[256];bool found=false;
    while(fgets(line,sizeof line,f)) {
        char *p=line;while(*p==' ' || *p=='\t')p++;
        size_t n=strcspn(p,"\r\n \t");p[n]=0;
        if(!strcmp(p,"WaterSwim")){found=true;break;}
    }
    fclose(f);return found;
}
#endif
#ifndef MHGU_GUEST_NRO
static DWORD WINAPI ready(void *unused) {
    (void)unused;
    bool swim_seen=false;
    for(;;) {
        if(WaitForSingleObject(stop_event,250)!=WAIT_TIMEOUT)return 0;
        bool swim_loaded=GetModuleHandleW(L"WaterSwim.dll")!=NULL;
        if(swim_seen && !swim_loaded)return 0;
        swim_seen|=swim_loaded;
        uint32_t q=read32(MAIN+0x188ad90);
        if(q && read32(q) && lookup(MAIN+0xd8d7ac)) {
            /* WaterSwim.dll (DIRE-D044 Tainted-Sea + 12-weapon 124 hooks) refuses
             * all hooks if any shared entry (0x22350, 0x152960, 0x29b8e8, 0x4a2360)
             * is already occupied. Wait for WaterSwim to finish installing all 124
             * hooks (up to commit fence 0x2b2928) so DireMiralisHost chains on top. */
            if((swim_required || swim_loaded) && (!swim_loaded ||
               !get_hook(MAIN+0x22350) || !get_hook(MAIN+0x152960) ||
               !get_hook(MAIN+0x29b8e8) || !get_hook(MAIN+0x4a2360)))continue;
            if(swim_required || swim_loaded) {
                bool accepted=true;
                for(unsigned j=0;j<sizeof dire_swim_dependency_hooks/sizeof *dire_swim_dependency_hooks;j++)
                    if(!get_hook(MAIN+dire_swim_dependency_hooks[j])){accepted=false;break;}
                if(!accepted)continue;
            }
            uint32_t swim_tail=get_hook(MAIN+0x2b2928u), ab_tail=get_hook(MAIN+0x1838fcu), ce_tail=get_hook(MAIN+0x50005cu);
            if((swim_required || swim_loaded) && (!swim_tail || mg001_is_interp_stub(swim_tail,MAIN+0x2b2928u)))continue;
            if(!ab_tail || mg001_is_interp_stub(ab_tail,MAIN+0x1838fcu) ||
               !ce_tail || mg001_is_interp_stub(ce_tail,MAIN+0x50005cu))continue;
            bool ok=install();
            if(init_log)init_log("[DireMiralisRuntime] MG004 integration (11584 Dire Miralis) %s (%s)\n",
#if defined(DIRE_PREVIEW) && !defined(MHGU_GUEST_NRO)
#ifdef DIRE_PHASE_PREVIEW
                "D005-r1 fixed-root catalogue and source collision hold",
#else
                "D004 all64 skeletal preview",
#endif
#else
#ifdef DIRE_COMBAT_OWNER_HOST
                "source actor owner hooks (provider required)",
#else
                "D003 lifecycle/rest/source queries",
#endif
#endif
                ok?"installed":"refused signatures or hook conflict");
            return 0;
        }
    }
    return 0;
}
static void shutdown_module(void) {
    if(stop_event)SetEvent(stop_event);
    if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=NULL;}
    uninstall();memset(&dm,0,sizeof dm);
#ifdef DIRE_COMBAT_OWNER_HOST
    memset(&engine,0,sizeof engine);
    memset(&resident,0,sizeof resident);
    memset(&bootstrap,0,sizeof bootstrap);
#endif
    if(stop_event){CloseHandle(stop_event);stop_event=NULL;}
}
#endif
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
#ifdef DIRE_RUNTIME_ENTRY
#include "dire_runtime_entry.h"
#endif
#ifdef MHGU_GUEST_NRO
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    (void)out;
    if(!dire_runtime_register())return false;
    init_log=host->log; host_log=NULL; dmcap_log=NULL; swim_required=false;
    lookup=mhgu_guest_lookup; reg_hle=mhgu_guest_register; get_hook=mhgu_guest_get;
    set_hook=mhgu_guest_set; room=mhgu_guest_room; original=mhgu_guest_original; runtime_dispatch=mhgu_guest_rt_dispatch;
    return install();
}
#else
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    if (!mg005_accept_host(host,out,"DireMiralisRuntime")) return false;
#ifdef DIRE_RUNTIME_ENTRY
    if(!dire_runtime_register())return dmcap_false(__FILE__,__func__,__LINE__);
#endif
#ifdef DIRE_COMBAT_OWNER_HOST
    /* No incomplete candidate silently becomes a preview or donor battle. */
    if(!engine_prepare && !engine_prepare_async)return dmcap_false(__FILE__,__func__,__LINE__);
#endif
    HMODULE exe=GetModuleHandleW(NULL);init_log=host->log;host_log=water_diagnostics_enabled()?host->log:NULL;dmcap_log=host_log;
    swim_required=enabled_swim();
#define RESOLVE(var,symbol) do{*(FARPROC*)&var=GetProcAddress(exe,symbol);if(!var)return dmcap_false(__FILE__,__func__,__LINE__);}while(0)
    RESOLVE(lookup,"dispatch_lookup");RESOLVE(reg_hle,"hle_register");RESOLVE(get_hook,"fnhook_get");
    RESOLVE(set_hook,"fnhook_set");RESOLVE(room,"fnhook_room");RESOLVE(original,"fnhook_call_original");
    RESOLVE(runtime_dispatch,"rt_dispatch");
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return dmcap_false(__FILE__,__func__,__LINE__);
    worker=CreateThread(NULL,0,ready,NULL,0,NULL);
    if(!worker){shutdown_module();return dmcap_false(__FILE__,__func__,__LINE__);}
#ifdef DIRE_COMBAT_OWNER_HOST
    out->name="MG004 DireMiralisRuntime (11584 Dire Miralis)";
#elif defined(DIRE_PREVIEW)
#ifdef DIRE_PHASE_PREVIEW
    out->name="3U Dire Miralis land/water phase preview (D005-r1)";
#else
    out->name="3U Dire Miralis all64 motion preview (D004)";
#endif
#else
    out->name="3U Dire Miralis Fatalis host (D003 development)";
#endif
    out->shutdown=shutdown_module;return true;
}

#endif
