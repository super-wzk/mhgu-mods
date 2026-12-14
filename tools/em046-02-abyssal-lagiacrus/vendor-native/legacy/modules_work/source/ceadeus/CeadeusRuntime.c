/* em020 on the native em058 factory. Native resources, scheduler and physics
 * remain owned by GU. Only this project's private quests are intercepted.
 * CE002 is an integration binary, not a complete playable quest package. */
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include "engine_module_api.h"
#include "mg005_host_compat.h"
#include "water_diagnostics.h"
#include "mg001_hook_compat.h"
#include "ceadeus_gu.h"
#include "ceadeus_ai.h"
#include "ceadeus_ai_data.h"
#include "ceadeus_move_data.h"
#include "ceadeus_host_contract.h"
#include "ceadeus_turn_data.h"
#include "ceadeus_reaction_data.h"
#include <math.h>
#include "ceadeus_horn.h"

#ifndef MHGU_GUEST_NRO
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val;void *thread;uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512 && offsetof(Cpu,simd)==256,"CPU ABI 0.17.9");
typedef void (*GuestFn)(Cpu *);
#endif

#ifndef MHGU_GUEST_NRO
#define GB 0x10000000000ULL
#endif
#define MAIN 0x200000u
enum { CE_QUEST_PRIMARY=11586, CE_QUEST_STORY=12515, CE_QUEST_GOLDBEARD=11583 };
static GuestFn (*lookup)(uint32_t);
static uint32_t (*reg_hle)(const char *,GuestFn),(*get_hook)(uint32_t);
static uint32_t (*alloc_guest)(uint32_t);
static uint32_t turn_data,reaction_data,completion_previous,orientation_previous,height_previous,wall_query_previous,stage_gate_previous,route_gate_previous;
static uint32_t intro_camera_previous,intro_hunter_previous,intro_consumer_previous,intro_reset_previous,intro_hud_previous;
static uint32_t test_start_previous;
static uint32_t damage_previous,monster_name_previous,monster_icon_previous,sis_exit_previous;
static void (*runtime_dispatch)(Cpu *);
static bool reaction_active;
static bool (*set_hook)(uint32_t,uint32_t),(*room)(uint32_t,bool);
static void (*original)(Cpu *,uint32_t),(*logger)(const char *,...),(*init_log)(const char *,...);
static Cpu *active_cpu;
static bool in_call;
static HANDLE stop_event,worker;
static struct {
    CeGu gu;
    CeTimers timers;
    uint32_t actor,record,archive,bank,category,action,advance8000,native_result;
    uint32_t scene_known,scene_values,scene_pending;
    uint32_t move_node,move_index;
    uint32_t horn_resource,horn_l_res,horn_r_res,horn_l_static,horn_l_attached,horn_r_attached;
    uint8_t horn_stage;
    CeHorn horn;
    struct {bool active,hunter_placed;} test;
    bool route_query;
    void *departure_wall_thread;
    uint8_t glow_rgb[3];
    uint8_t wall_bits[4],wall_pending[4];
    float pursuit_hp_threshold;
    uint8_t progress_once,break_reward_mask;
    uint32_t pending_source_events[6];
    struct {
        uint32_t camera,stack,level,hunter,scene;
        float clock,previous_clock,action_time;
        bool waiting,playing,surface_hold,scene50_seen,skip_armed;
    } demo;
    uint32_t init_stage;
    bool requested,bound,ready,spawn_pending,action_valid,unsupported,reaction_finished,walls_ready;
} ce;

static uint32_t read32(uint32_t a) {
    uint32_t v=0;SIZE_T got=0;
    if(a>=4096)ReadProcessMemory(GetCurrentProcess(),(void *)(GB+a),&v,4,&got);
    return got==4?v:0;
}
static uint8_t read8(uint32_t a){return *(uint8_t *)(GB+a);}
static float readf(uint32_t a){float v;memcpy(&v,(void *)(GB+a),4);return v;}
static void put32(uint32_t a,uint32_t v){memcpy((void *)(GB+a),&v,4);}
static bool span(uint32_t a,size_t n) {
    if(a<4096 || !n || (uint64_t)a+n>0x100000000ULL)return false;
    for(uint64_t p=a;p<(uint64_t)a+n;) {
        MEMORY_BASIC_INFORMATION m;
        if(!VirtualQuery((void *)(GB+p),&m,sizeof m) || m.State!=MEM_COMMIT || (m.Protect&PAGE_GUARD))return false;
        DWORD prot=m.Protect&255;
        if(prot!=PAGE_READWRITE && prot!=PAGE_EXECUTE_READWRITE && prot!=PAGE_WRITECOPY && prot!=PAGE_EXECUTE_WRITECOPY)return false;
        uint64_t end=(uintptr_t)m.BaseAddress+m.RegionSize-GB;
        if(end<=p)return false;
        p=end;
    }
    return true;
}
static bool prepare_turn_data(void) {
    if(turn_data)return true;
    uint32_t address=alloc_guest(sizeof ce_turn_table);
    if(!address || !span(address,sizeof ce_turn_table))return false;
    memcpy((void *)(GB+address),ce_turn_table,sizeof ce_turn_table);
    turn_data=address;return true;
}
static bool prepare_reaction_data(void) {
    if(reaction_data)return true;
    uint32_t address=alloc_guest(sizeof ce_reaction_table);
    if(!address || !span(address,sizeof ce_reaction_table))return false;
    memcpy((void *)(GB+address),ce_reaction_table,sizeof ce_reaction_table);
    for(unsigned i=0;i<sizeof ce_reaction_reloc/sizeof ce_reaction_reloc[0];i++) {
        uint32_t at=address+ce_reaction_reloc[i];put32(at,read32(at)+address);
    }
    reaction_data=address;return true;
}
static uint32_t ce_quest_id(void) {
    uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;
    if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}
    return id;
}
static bool ce_is_goldbeard(void) {
    return ce_quest_id()==CE_QUEST_GOLDBEARD;
}
static bool private_actor(uint32_t a) {
    if(read32(a)!=MAIN+0x17d3094)return false;
    uint32_t id=ce_quest_id();
    uint32_t stage=read32(MAIN+0x188ca48);
    return (id==CE_QUEST_PRIMARY || id==CE_QUEST_STORY || id==CE_QUEST_GOLDBEARD) && stage &&
        (read32(stage+0x48)&255)==1 && (read32(a+0xb5f4)&65535)==58;
}
/* Verbatim WaterAbyssal synchronous bridge, retaining CPU and spill bytes. */
static uint32_t guest_call(void *context,uint32_t rva,const uint32_t *args,
    uint32_t n,const float *fp,uint32_t nf,uint32_t *result) {
    (void)context;
    if(!active_cpu || in_call || n>10 || nf>3 || !result)return 0;
    /* The opt-in stationary target still accepts the native idle request
     * after reactions. Suppress only its subsequent ordinary AI selection;
     * never intercept damage, break, carve, death or action acceptance. */
    if(ce.test.active && rva==0x82510 && n && args[0]==ce.actor &&
       read8(ce.actor+0x73e0)==0){*result=0;return 1;}
    GuestFn fn=lookup(MAIN+rva);if(!fn)return 0;
    Cpu saved=*active_cpu;
    if(saved.r[13]<0x11000)return 0;
    uint32_t sp=(saved.r[13]-32)&~15u;
    if(!span(sp-0x10000,0x10020))return 0;
    uint8_t old[32];uint32_t spill[8]={0};
    memcpy(old,(void *)(GB+sp),32);
    for(unsigned i=4;i<n;i++)spill[i-4]=args[i];
    memcpy((void *)(GB+sp),spill,32);
    for(unsigned i=0;i<4;i++)active_cpu->r[i]=i<n?args[i]:0;
    for(unsigned i=0;i<nf;i++)memcpy(active_cpu->simd+4*i,fp+i,4);
    active_cpu->r[13]=sp;in_call=true;
    fn(active_cpu);*result=active_cpu->r[0];
    *active_cpu=saved;in_call=false;memcpy((void *)(GB+sp),old,32);
    return 1;
}
static bool invoke(uint32_t rva,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t args[]={a,b,c,d};return guest_call(NULL,rva,args,4,NULL,0,r)!=0;
}
static void dispatch_hook(Cpu *c);
static void ce_test_start_area_hook(Cpu *c) {
    /* Reuse the accepted WaterAbyssal initial selector. QD start3 alone
     * still returns camp for this host quest. Never write world/player area:
     * native6C03A8 and the stage/SIS loader consume the selected return.
     * 3U q_12502 (Goldbeard Ceadeus) spawns directly in Area 3 like q_11825. */
    uint32_t q=c->r[1];char flag[2]={0};
    bool target=span(q,18) && read8(q+16)==1 && read8(q+17)==3 && (
        read32(q+8)==CE_QUEST_GOLDBEARD ||
        (read32(q+8)==CE_QUEST_PRIMARY &&
         GetEnvironmentVariableA("CE004_AREA3_TEST",flag,sizeof flag)==1 && flag[0]=='1'));
    if(test_start_previous){c->pc=test_start_previous;runtime_dispatch(c);}
    else original(c,MAIN+CE_HOST_TEST_START);
    if(target)c->r[0]=3;
}
static uint32_t source_service(void *,uint32_t,uint32_t,uint32_t,uint32_t,float,float);
#include "ceadeus_walls.h"
#include "ceadeus_water.h"
#include "ceadeus_shell16_native.h"
#include "ceadeus_shell13_native.h"
#include "ceadeus_audio.h"
#include "ceadeus_attack_fx.h"
#include "ceadeus_wall_debris_native.h"
static void ce_test_place_hunter(Cpu *,uint32_t);
#include "ceadeus_music.h"
#include "ceadeus_intro_native.h"
#include "ceadeus_visual.h"
#include "ceadeus_intro_fx.h"
#include "ceadeus_stage_slot.h"
#include "ceadeus_horn_native.h"
static void ce_test_place_hunter(Cpu *c,uint32_t hunter) {
    if(!ce.test.active || ce.test.hunter_placed || !ce.ready || !private_actor(ce.actor))return;
    uint32_t world=read32(MAIN+0x188ca48),registry=read32(MAIN+0x1885b58),local=0;
    if(!world || read8(world+0x49)!=3 ||
       (read8(world+0x4a)!=3 && read8(world+0x4a)!=255) ||
       !registry || read8(hunter+0x1054)!=3)return;
    Cpu *old=active_cpu;active_cpu=c;
    if(invoke(0x276278,registry,0,0,0,&local) && local==hunter) {
        const float lever[3]={-6289,-24800,-848};
        memcpy((void *)(GB+hunter+64),lever,12);
        ce.test.hunter_placed=true;
    }
    active_cpu=old;
}
static uint32_t source_service(void *context,uint32_t op,uint32_t a,uint32_t b,
    uint32_t c,float x,float y) {
    (void)context;(void)b;(void)c;(void)x;(void)y;
    if(op==CE_DEMO_FX){if(b==50)ce_scene50_fx_events(a);else ce_intro_fx_events(a);return 1;}
    if(op==CE_DEMO_BATTLE_INIT) {
        /* 3U 0x02480AFC..0x02480B1C: only normal em020 (species 20) sets 0x976|=0x8000
         * on 13/2 entry; em070 (species 70) keeps golden beard intact until part 1 breaks. */
        if(!ce_is_goldbeard())ce.advance8000|=0x8000;
        ce.pursuit_hp_threshold=-1.f;
        memcpy((void *)(GB+ce.record+0x380),&ce.pursuit_hp_threshold,4);return 1;
    }
    if(op==CE_RELOAD_SHARED22D8){ce.timers.shared22d8=3600.f;return 1;}
    if(op==CE_DEMO_WAIT)return ce.demo.playing && ce.demo.clock>=(float)(a/2);
    if(op==CE_DEMO_SURFACE_HOLD){ce.demo.surface_hold=true;return 1;}
    if(op==CE_DEMO_CLEAR_TIME){ce.demo.action_time=0;return 1;}
    if(op==CE_DEMO_VERTICAL) {
        /* Source25B996C integrates x*dt*.5; GU BF7D8 integrates x*dt.
         * Both setters retain the velocity and inhibit automatic damping. */
        uint32_t args[]={ce.actor},result=0;float fp[]={a?x*.5f:x};
        return guest_call(NULL,a?0xbf7d8:0xbf7bc,args,1,fp,1,&result);
    }
    if(op==CE_EVENT_PERIOD) {
        /* Source25A8518 adds1 before2118B88; the caller passes the final
         * period. Reuse the existing pause-aware water quest clock. */
        uint32_t game=read32(MAIN+0x188ca48),core=read32(MAIN+0x2126764);
        if(!a || !game || !core || !(readf(ce.actor+28)>0))return 0;
        float now=((float)read32(game+52)*60.f+readf(game+56))*.5f;
        float before=now-readf(core+104)*.5f;
        return (uint32_t)(now/(float)a)!=(uint32_t)(fmaxf(before,0)/(float)a);
    }
    if(op!=CE_SOURCE_EVENT || a>=6)return 0;
    if(a==CE_EVENT_SHELL16) {
        if(!shell16_begin_sub(b,y)){ce.gu.failed=1;return 0;}
        return 1;
    }
    if(a==CE_EVENT_SHELL13 && (b==2 || b==3)) {
        /* 247CF10 emits source013/3 only for ordinary em020. */
        if(b==3 && ce_is_goldbeard())return 1;
        if(!shell13_begin_kind(b)){ce.gu.failed=1;return 0;}
        return 1;
    }
    if(a==CE_EVENT_FAMILY39 && (b==95 || b==96 || b==97 || b==136 || b==137 || b==167 || b==168)) {
        if(!ce_attack_fx(b,c,x,y)){ce.gu.failed=1;return 0;}
        return 1;
    }
    if((a==CE_EVENT_EFFECT_ATTACHED && (b==45 || b==47)) || (a==CE_EVENT_EFFECT_WORLD && b==44)) {
        /* A missing child retires source8 itself (22EAC9C..22EAD00);
         * native effect allocation failure must not disable the monster AI. */
        if(!ce_source8_fx(b)){ce.pending_source_events[a]++;return 0;}
        return 1;
    }
    if(a==CE_EVENT_ACTOR_PRESENTATION && b==6) {
        /* 247C9E0..9EC:25BE5AC(actor,joint3,se6), not a particle event. */
        uint32_t r=0;
        if(!invoke(0xc1660,ce.actor,c,shell16_scratch,0,&r))return 0;
        float position[3];memcpy(position,(void *)(GB+shell16_scratch+48),12);
        return ce_attack_audio(6,position);
    }
    /* Keep unadapted source consumers explicit. These counters are pending
     * delivery items, never evidence that an effect was emitted/rendered. */
    ce.pending_source_events[a]++;return 0;
}
static void stage_gate_hook(Cpu *c) {
    /* 3U20CF0E8 rejects the group's source area-state mask after a
     * successful base filter. A031's exploration gates were permanently
     * open; CE004 restores their closed masks and tags only these groups.
     * GU181358 consumes word0/2, word4 is the proven LB029 metadata slot.
     * The original collision geometry/BVH and solver remain unchanged. */
    /* Both native predicates receive a live 32-byte SBC group from the
     * synchronous collision traversal. Read its metadata like the native
     * word0/word2 loads; no cross-process read or pointer cache is needed. */
    uint32_t tag;memcpy(&tag,(const void *)(GB+c->r[2]+16),4);
    unsigned area=(tag>>8)&255u,mask=tag&255u;
    if((tag&0xffff0000u)==0xcead0000u && area>=1 && area<=3 && mask && mask<=7 &&
       (ce_quest_id()==11582u || (ce.ready && private_actor(ce.actor) && (ce.wall_bits[area]&mask)))) {
        c->r[0]=0;return;
    }
    forward_shared(c,CE_HOST_STAGE_GATE,stage_gate_previous);
}
static void route_gate_hook(Cpu *c) {
    /*182F70 uses C47EF4, not181358. Only this synchronous private query
     * inherits the source20CF0E8 area-state exclusion. */
    /* Both native predicates receive a live 32-byte SBC group from the
     * synchronous collision traversal. Read its metadata like the native
     * word0/word2 loads; no cross-process read or pointer cache is needed. */
    uint32_t tag;memcpy(&tag,(const void *)(GB+c->r[2]+16),4);
    unsigned area=(tag>>8)&255u,mask=tag&255u;
    bool departure=ce.departure_wall_thread && ce.departure_wall_thread==c->thread;
    if(departure) {
        /* The physical182374/C25C48 path uses this predicate too. Its
         * GU AA29C flags are an include mask; source25A3A3C's1A84 is an
         * exclusion mask. Preserve the physical query/solver options and
         * translate only this private source group decision. */
        c->r[1]=0x40001a84u;
    }
    /* Most visited groups have no CE gate. Identity checks belong only
     * to tagged groups; the caller's physical query flags still apply to
     * every group, including untagged groups and another thread's query. */
    if((ce.route_query || departure) && (tag&0xffff0000u)==0xcead0000u &&
       area>=1 && area<=3 && mask && mask<=7 && ce.ready &&
       (ce.wall_bits[area]&mask) && private_actor(ce.actor)) {c->r[0]=0;return;}
    forward_shared(c,CE_HOST_ROUTE_GATE,route_gate_previous);
}
static void reset_actor(uint32_t a) {
    disable_walls();
    memset(&ce,0,sizeof ce);ce.actor=a;
    ce_demo_admission_logs=0;ce_demo_admission_mask=0;ce_demo_event_observed=false;
    ce.gu.call=guest_call;ce.gu.guest_base=GB;ce.gu.actor=a;
    ce.gu.species=ce_is_goldbeard()?70u:20u;
    ce.gu.turn_table=turn_data;
    ce.gu.source_service=source_service;
    ce.timers.pursuit213c=900;
    /* Original constructor2477958, constant1003EB2C. */
    ce.timers.shared22d8=3600;
    /* Ordinary247864C ->24786C4, not an animation playback multiplier. */
    ce.pursuit_hp_threshold=.75f;
}
static void beard_visibility(void) {
    /* Source visibility rows102156B0 use976 bit8000 for body selector255:
     * intact group5, broken group6. GU89079C consumes this native bitmap.
     * Touch only these source groups; other parts retain their own owner. */
    uint32_t word=read32(ce.actor+0x110),broken=(ce.advance8000&0x8000)!=0;
    word=(word&~((1u<<5)|(1u<<6)))|(1u<<(broken?6:5));
    put32(ce.actor+0x110,word);
}
static void fresh_part_visibility(void) {
    /* Original102156B0 (em020) and 10215778 (em070) body-selector 255.
     * 3U 0x10215778 em070 body: right horn intact = groups 2+3 (broken = 4),
     * left horn intact = groups 12+13 (broken = 14).
     * Initialize once: a later part update must never regrow broken parts. */
    if(ce_is_goldbeard()) {
        const uint32_t intact=(1u<<2)|(1u<<3)|(1u<<12)|(1u<<13)|(1u<<5)|(1u<<7)|(1u<<10);
        const uint32_t broken=(1u<<4)|(1u<<14)|(1u<<6)|(1u<<8)|(1u<<11);
        put32(ce.actor+0x110,(read32(ce.actor+0x110)&~broken)|intact);
    } else {
        const uint32_t intact=(1u<<3)|(1u<<5)|(1u<<7)|(1u<<10);
        const uint32_t broken=(1u<<4)|(1u<<6)|(1u<<8)|(1u<<11);
        put32(ce.actor+0x110,(read32(ce.actor+0x110)&~broken)|intact);
    }
    ce_visual_part_visibility();
}
static void pending_init(uint32_t a){put32(a+12,(read32(a+12)&~7u)|1u);}
static void finish_source_spawn(Cpu *c);
static void dispatch_hook(Cpu *c);
static void init_progress(unsigned stage) {
    if(ce.init_stage>=stage)return;
    ce.init_stage=stage;
    if(logger)logger("[Ceadeus] init stage=%u actor=%08x bound=%u ready=%u\n",
        stage,ce.actor,(unsigned)ce.bound,(unsigned)ce.ready);
}
static void init_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_INIT);return;}
    if(ce.actor!=a)reset_actor(a);
    if(ce.ready){c->r[0]=ce.native_result;return;}
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t manager=read32(MAIN+0x18571e8),arc=0,r=0;
    init_progress(1);
    if(!manager || !invoke(0x152c68,manager,48,58,0,&arc))goto wait;
    ce.archive=arc;
    if(!arc && !ce.requested) {
        /* Only mark a request after the bridge actually ran it. Not-ready
         * and unavailable-bridge are retryable, never permanent disable. */
        if(invoke(0x15334c,manager,58,0,0,&r))ce.requested=true;
        goto wait;
    }
    if(!arc || !(read32(arc+80)&1) || (read32(arc+80)&16))goto wait;
    init_progress(2);
    if(!ce.bound) {
        if(!invoke(0x6f250,a,0,0,0,&r) || !r || !read8(a+0x7652))goto wait;
        /* em058 metadata1732A68[46] leaves bank0 absent (column4=-1)
         * and binds mot/em058_00_1 to bank1 (column5) via4ACC4/70864.
         * Our resource compiler merges all source clips into that member,
         * while source actions use logical IDs0..220. Bind the same LMT to
         * bank0 using the native reference-owning setter, as95123C resolves
         * bank=(motion>>8)&15. Waiting for the absent bank can never finish. */
        uint32_t source_bank=read32(a+0xf08);
        if(!source_bank || !invoke(0x957400,a,source_bank,0,0,&r) ||
           !read32(a+0xfc) || !read32(a+0xf04) || !read32(a+0x75e8) || !read32(a+0x75ec))goto wait;
        ce.bound=true;
    }
    /* F09980 -> C9EB0 -> AD59C retains generic construction. The donor
     * spawn, frame, species and part callbacks below are private policies. */
    ce.record=read32(a+0x1428);ce.bank=read32(a+0xf04);
    if(!span(ce.record,0x6000))goto wait;
    init_progress(3);
    const unsigned clips[]={1,2,3,19,35,36,37,41,44,47,50,51,52,55,56,58,67,68,70,71,72,73,74,75,76,77,78,79,80,81,82,100,101,102,111,112,200,202,203,204,205,206,207,208,209,210,211,212};
    for(unsigned i=0;i<sizeof clips/sizeof clips[0];i++)
        if(!invoke(0xb49e54,ce.bank,clips[i],0,0,&r) || !r)goto wait;
    if(ce_is_goldbeard()) {
        const unsigned gb_clips[]={220,221,230};
        for(unsigned i=0;i<sizeof gb_clips/sizeof gb_clips[0];i++)
            if(!invoke(0xb49e54,ce.bank,gb_clips[i],0,0,&r) || !r)goto wait;
        ce.wall_bits[1]=7;ce.wall_bits[2]=7;
    } else {
        init_progress(4);if(!initialize_walls())goto wait;
    }
    init_progress(5);if(!shell16_resources())goto wait;
    init_progress(6);if(!shell13_resources())goto wait;
    init_progress(7);if(!ce_audio_resources())goto wait;
    init_progress(8);if(!ce_horn_resources())goto wait;
    original(c,MAIN+CE_HOST_INIT);ce.native_result=c->r[0];
    *(uint8_t *)(GB+a+0x8b94)=2;
    *(uint8_t *)(GB+a+0x8b97)=3;
    fresh_part_visibility();beard_visibility();
    ce.ready=true;
    /* Actual AD59C -> B8C54 -> vt1D8 happens INSIDE original(), before
     * generic construction/default playback has returned. Commit the source
     * scene entry after that return, rather than losing its entry callback
     * while !ready and relying on an unrelated first world decision tick. */
    finish_source_spawn(c);
    c->r[0]=ce.native_result;init_progress(9);active_cpu=old;return;
wait:
    pending_init(a);c->r[0]=0;active_cpu=old;
}
static void destroy_hook(Cpu *c) {
    if(c->r[0]==ce.actor){
        Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
        ce_demo_release(false);
        shell16_stop();
        shell16_movie_stop();
        shell13_stop();
        ce_wall_visual_release();
        ce_follow_fx_clear(true);
        ce_audio_release();
        ce_horn_release();
        if(shell13_model_resource)invoke(0x887660,shell13_model_resource,0,0,0,&r);
        shell13_model_resource=0;
        if(shell16_model_resource)invoke(0x887660,shell16_model_resource,0,0,0,&r);
        shell16_model_resource=0;shell16_registered=false;active_cpu=old;
        disable_walls();memset(&ce,0,sizeof ce);
    }
    original(c,MAIN+CE_HOST_DESTROY);
}
static void spawn_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+CE_HOST_SPAWN);return;}
    if(ce.actor!=c->r[0])reset_actor(c->r[0]);
    ce.spawn_pending=true;
    finish_source_spawn(c);
    c->r[0]=0;
}
static void finish_source_spawn(Cpu *c) {
    /* Fresh source2478C54 ->247864C normally requests0/4; task1515's
     * scene49 admission overrides it with13/0 before ordinary AI runs.
     * GU76154 mode1 is the retained
     * direct request (25B5D88), not the authority-constrained mode2 used
     * for ordinary action completion. Do not call think from this callback:
     * the original spawn leaves that to the normal update scheduler.
     * Saved-record restoration and2478BB8 material selection remain separate. */
    if(ce.spawn_pending && ce.ready && ce.record && ce.bound) {
        ce.spawn_pending=false;
        Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
        if(ce_is_goldbeard()) {
            /* 3U uEm020::spawn (0x0247890C) + sDemo 0x101FBB40 (q_12502 scene 62,
             * identical camera/action to scene 50): direct Area 3 spawn with
             * Area 3 intro cutscene (13/2 -> 13/5), real G4 HP & golden beard intact. */
            ce.demo.scene50_seen=false;
            ce.pursuit_hp_threshold=-1.f;
            memcpy((void *)(GB+ce.record+0x380),&ce.pursuit_hp_threshold,4);
            const float base_rate=1.f;
            memcpy((void *)(GB+ce.record+0x394),&base_rate,4);
            uint32_t request[]={ce.actor,0,4,1,0};
            if(!invoke(0x6bbf4,ce.actor,3,0,0,&r) ||
               !invoke(0xbc8b0,ce.actor,2,0,0,&r) ||
               !guest_call(NULL,0x76154,request,5,NULL,0,&r) ||
               read8(ce.actor+0x73e0)!=0 || read8(ce.actor+0x73e1)!=4)ce.gu.failed=1;
            if(!ce.gu.failed){c->r[0]=ce.actor;dispatch_hook(c);}
            ce_horn_attached_sync();
            if(logger)logger("[Ceadeus] goldbeard Area3 spawn ready=%u request=%u/%u failed=%u\n",
                (unsigned)ce.ready,read8(ce.actor+0x73e0),read8(ce.actor+0x73e1),ce.gu.failed);
            active_cpu=old;return;
        }
        /* Explicit opt-in acceptance aid. This branch also requires native
         * test-quest area3 placement; the ordinary CE004 QD cannot enter it. */
        char test_env[2]={0};
        if(GetEnvironmentVariableA("CE004_AREA3_TEST",test_env,sizeof test_env)==1 &&
           test_env[0]=='1' && read8(ce.actor+0x1054)==3) {
            ce.test.active=true;ce.demo.scene50_seen=true;
            ce.pursuit_hp_threshold=-1.f;
            memcpy((void *)(GB+ce.record+0x380),&ce.pursuit_hp_threshold,4);
            /* Opt-in only: keep actual HP/maxHP and the native65% gate. */
            put32(ce.record+0x374,2000);put32(ce.record+0x370,2000);
            const float target[3]={-4000,-25528,-460},rate=1;
            memcpy((void *)(GB+ce.record+64),target,12);
            memcpy((void *)(GB+ce.actor+64),target,12);
            put32(ce.record+0x50,0);put32(ce.record+0x54,0);put32(ce.record+0x58,0);
            memcpy((void *)(GB+ce.record+0x394),&rate,4);
            uint32_t request[]={ce.actor,0,4,1,0};
            if(!invoke(0x6bbf4,ce.actor,3,0,0,&r) ||
               !invoke(0xbc8b0,ce.actor,2,0,0,&r) ||
               !guest_call(NULL,0x76154,request,5,NULL,0,&r) ||
               read8(ce.actor+0x73e0)!=0 || read8(ce.actor+0x73e1)!=4)ce.gu.failed=1;
            if(!ce.gu.failed){c->r[0]=ce.actor;dispatch_hook(c);}
            active_cpu=old;return;
        }
        ce.pursuit_hp_threshold=.75f;
        /* Source25A65DC/25A6614 initializes REC8E0 to1; em020 has no
         * species override. Our private spawn skips the donor initializer.
         * Match WaterAbyssal's base394 assignment without its em069 .84.
         * Native C0528/B0B84 still own38C from the source rage resource;
         * AFDA4 resets398 per motion. Never multiply these fields twice. */
        const float base_rate=1.f;
        memcpy((void *)(GB+ce.record+0x394),&base_rate,4);
        /* Native99304/9CFxx use380 both as the source HP floor and as
         * the reaction threshold. This is NOT playback394. The original
         * damage selector retains priority and owns HP/permission checks. */
        memcpy((void *)(GB+ce.record+0x380),&ce.pursuit_hp_threshold,4);
        /* GU3AADCC discards a setEmMain whose area is0 before creating
         * any actor. The private quest therefore creates in host area1.
         * Restore source1515 Settype0's virtual area0 here, before the
         * source spawn request and first decision tick. Native6BBF4 is
         * this actor's vt+A4 setter, also used by6FB14. Source root0/0
         * still owns the0->1 commit; no route point or scene is skipped. */
        ce.demo.waiting=true;
        uint32_t args[]={ce.actor,13,0,1,0};
        if(!invoke(0x6bbf4,ce.actor,0,0,0,&r) ||
           !invoke(0xbc8b0,ce.actor,2,0,0,&r) ||
           !guest_call(NULL,0x76154,args,5,NULL,0,&r) ||
           read8(ce.actor+0x73e0)!=13 || read8(ce.actor+0x73e1)!=0)
            ce.gu.failed=1;
        /* Original 247F7CC phase0 sets mode, motion and the scene pose; it
         * consumes neither movie time nor ordinary pursuit. Execute that
         * entry now so camera admission has a real initialized producer.
         * Subsequent phases remain on the normal monster scheduler. */
        if(!ce.gu.failed) {
            c->r[0]=ce.actor;dispatch_hook(c);
        }
        if(logger)logger("[Ceadeus] source spawn ready=%u request=%u/%u phase=%u failed=%u\n",
            (unsigned)ce.ready,read8(ce.actor+0x73e0),read8(ce.actor+0x73e1),
            ce.gu.action.phase,ce.gu.failed);
        active_cpu=old;
    }
}
static void reaction_complete_hook(Cpu *c) {
    if(reaction_active && c->r[0]==ce.actor && private_actor(c->r[0]) && ce.category==10) {
        /* The executor is still inside guest_call. Mark completion here;
         * request/think only after it returns, within the same dispatch. */
        ce.reaction_finished=true;c->r[0]=0;return;
    }
    if(completion_previous){c->pc=completion_previous;runtime_dispatch(c);}
    else original(c,MAIN+CE_HOST_REACTION_COMPLETE);
}
static bool run_reaction(unsigned category,unsigned action) {
    unsigned i;
    for(i=0;i<sizeof ce_reaction_routes/sizeof ce_reaction_routes[0];i++)
        if(ce_reaction_routes[i].category==category && ce_reaction_routes[i].action==action)break;
    if(ce.gu.failed)return false;
    /* Ordinary247F718/247F7B4 tail-call25B5734 for every other cat10.
     * That function is mode2 + accepted idle request + think, NOT a donor
     * reaction and not a wait for an animation that was never started. */
    if(i==sizeof ce_reaction_routes/sizeof ce_reaction_routes[0])
        return category==10 && ceadeus_gu_complete(&ce.gu)!=0;
    if(!reaction_data)return false;
    if(ce.gu.action.phase==0) {
        uint32_t r=0;
        if(!invoke(0x7e048,ce.actor,0,0,0,&r) || !invoke(0x7e048,ce.actor,1,0,0,&r)) {
            ce.gu.failed=1;return false;
        }
        ce.gu.action.phase=1;
    }
    ce.gu.pitch_hold=0;ce.gu.completed=0;ce.reaction_finished=false;
    uint32_t r=0;reaction_active=true;
    bool ok=invoke(0xa134c,ce.actor,reaction_data+ce_reaction_routes[i].offset,2,0,&r);
    reaction_active=false;
    if(!ok){ce.gu.failed=1;return false;}
    if(ce.reaction_finished)return ceadeus_gu_complete(&ce.gu)!=0;
    return !ce.gu.failed;
}
static void damage_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a) || !ce.ready || ce.actor!=a ||
       read32(a+0x1428)!=ce.record || read8(ce.record+0x1ba)!=2 ||
       !read8(ce.record+0x444) || read8(ce.record+0x484)!=33) {
        forward_shared(c,CE_HOST_DAMAGE,damage_previous);return;
    }
    uint32_t record=ce.record,flags=read32(record+0x3a8);
    /* F0A748..758's native default, omitted by our species dispatcher.
     * Keep siege damage out of the donor5D30/reason28 accumulator. */
    *(uint8_t *)(GB+record+0x5d34)=2;
    /* 97DDC otherwise calls9BFD0 BEFORE vt1FC can translate a request.
     * Only suppress em058's special electric-restraint permission for this
     * real siege contact; native HP/parts/response selection still execute. */
    put32(record+0x3a8,flags&~0x10u);
    forward_shared(c,CE_HOST_DAMAGE,damage_previous);
    if(ce.ready && ce.actor==a && ce.record==record && read32(a+0x1428)==record)
        put32(record+0x3a8,(read32(record+0x3a8)&~0x10u)|(flags&0x10u));
}
/* Source physical flinch IDs40/41 collide with GU's status-entry IDs.
 * 755B4 processes them AFTER vt204:40 callsA2C04 (bit04),41 callsA2F0C
 * (bit10). Carry neutral IDs through native acceptance; decode only at
 * the private source consumers. Neither alias has a GU status constructor
 * (758D8 ->75E00), and9E9C8 returns without meter changes for both. */
static unsigned source_reaction_id(unsigned category,unsigned action) {
    return category==10 && action>=224 && action<=225?action-184:action;
}
static void dispatch_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_DISPATCH);return;}
    if(!ce.ready || ce.actor!=a){c->r[0]=0;return;}
    /* Preserve native F0A6FC's per-dispatch siege accumulator default,
     * without restoring the unrelated Amatsu species action policies. */
    *(uint8_t *)(GB+ce.record+0x5d34)=2;
    Cpu *old=active_cpu;active_cpu=c;
    ce.demo.surface_hold=false;
    unsigned cat=read8(a+0x73e0),action=source_reaction_id(cat,read8(a+0x73e1));
    if(!ce.action_valid || ce.category!=cat || ce.action!=action) {
        ce.gu.action=(CeActionState){0};ce.category=cat;ce.action=action;ce.action_valid=true;
        ceadeus_action_changed(&ce.timers,cat,action);
    }
    if(ce.test.active && cat==0) {
        /* Hold the source idle, never intercept a real reaction/corpse.
         * Native animation, BDD, damage and child/carve updates still run. */
        ceadeus_gu_dispatch(&ce.gu,cat,action);
        c->r[0]=0;active_cpu=old;return;
    }
    if(cat==5 && (action==7 || action==8) && ce.gu.action.phase==0) {
        unsigned area=read8(a+0x1054);
        CeWaterGround q={-INFINITY,-INFINITY};
        if(area>=1 && area<=3)
            q=ce_water_ground(area,ce.wall_bits[area],readf(ce.record+64),readf(ce.record+68),readf(ce.record+72));
        ce.gu.surface_valid=isfinite(q.water);
        ce.gu.surface_ceiling=q.water;
    }
    if(cat==12) {
        /* A134C's retained corpse stages request12 through the native
         * scheduler. The generic host terminal forwards vt3DC; do not turn
         * this request into an unsupported action or a living AI restart. */
        original(c,MAIN+CE_HOST_DISPATCH);active_cpu=old;return;
    }
    if(!((cat==10 || cat==11)?run_reaction(cat,action):ceadeus_gu_dispatch(&ce.gu,cat,action))) {
        if(!ce.unsupported && logger)logger("[Ceadeus] request %u/%u pending implementation or native call failure\n",cat,action);
        ce.unsupported=true;
    } else ce.unsupported=false;
    c->r[0]=0;active_cpu=old;
}
static void ce_break_rewards_update(void) {
    /* Source2485AA0's persisted part qualifications and217220C's
     * conditions1/4/2. GU9D428 reads the equivalent native part-state
     * bytes. Private BUI maps these source condition ordinals to ordinary
     * GU groups (20/50/30), following the accepted fortress native list.
     * Horn has its separate two-carve object, not pool0 of another species. */
    const unsigned condition[]={1,4,2},bit[]={1,2,4};
    bool qualified[]={
        (ce.advance8000&0x8000)!=0,
        read8(ce.record+0x3bc+12*3)>=2,
        read8(ce.record+0x3bc+12*5)>0};
    uint32_t quest=read32(MAIN+0x188ad90);
    if(!quest || !span(quest+0x564,0x16a))return;
    for(unsigned i=0;i<3;i++) {
        if(!qualified[i] || (ce.break_reward_mask&bit[i]))continue;
        uint32_t args[]={read32(ce.actor+0xb5f0)&65535u,
            read8(ce.record+0x5cb6),condition[i],0,0},result=0;
        if(!guest_call(NULL,0x49964,args,5,NULL,0,&result))continue;
        /* A submitted call is not a committed reward. Consume ownership
         * only when the original list consumer actually contains it. */
        unsigned count=read8(quest+0x564);
        for(unsigned j=0;j<count && j<60;j++) {
            uint32_t row=quest+0x566+6*j;
            if((read32(row)&65535u)==args[0] &&
               read8(row+2)==10*(condition[i]+1) && read8(row+3)>0 &&
               (read32(row+4)&65535u)==0) {
                ce.break_reward_mask|=bit[i];break;
            }
        }
    }
}
static void action_entered_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_ACTION_ENTERED);return;}
    /* Native76154 assigns the accepted request before755B4 calls vt+204.
     * vt+200 is an exit callback with the OLD request. This entry also fires
     * when the accepted request equals the previous one: never infer entry
     * solely from polling its category/action bytes on the next tick. */
    if(ce.actor==a && ce.ready) {
        unsigned category=c->r[1]&255,action=source_reaction_id(category,c->r[2]&255);
        ce.gu.action=(CeActionState){0};ce.gu.pitch_hold=0;
        ce.category=category;ce.action=action;ce.action_valid=true;
        ceadeus_action_changed(&ce.timers,category,action);
        if(category==10 && action==203) {
            Cpu *old=active_cpu;active_cpu=c;ce_horn_accept();active_cpu=old;
        }
        if(ce_is_goldbeard() && category==10 && action==41 &&
           read8(ce.record+0x3bc+12*1)>=2) {
            /* 3U 0x02481D3C: em070 beard (part 1) stage-2 break on 10/41 switches
             * REC+0x976 bit 0x8000 -> broken beard group 6. */
            ce.advance8000|=0x8000;
            beard_visibility();
        }
        if(category==10 && action==247) {
            /* Source ordinary2481CC0..2481D14. This is an ACCEPTED entry,
             * never HP polling or a speculative request. Source quest once
             * notification and family39 code183 rendering remain unadapted;
             * progress_once retains the source bitmap, not a GU reward. */
            ce.progress_once|=2;
            ce.advance8000|=0x8000;
            ce.pursuit_hp_threshold=-1.f;
            memcpy((void *)(GB+ce.record+0x380),&ce.pursuit_hp_threshold,4);
            beard_visibility();
        }
    }
    c->r[0]=0;
}
/* These are real em058 virtual callbacks. Source implementations are added
 * here as their action/part/effect paths are connected. Donor data indexes
 * are never consumed against the original42-bone rig. */
#define PRIVATE_POLICY(name,rva) static void name(Cpu *c){ \
    if(private_actor(c->r[0])){c->r[0]=0;return;}original(c,MAIN+rva);}
static void species_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_SPECIES_UPDATE);return;}
    if(ce.ready && ce.actor==a) {
        ceadeus_timers_update(&ce.timers,readf(a+28),7,read8(a+0x1054),read8(a+0x7305));
        Cpu *old=active_cpu;active_cpu=c;ce_visual_update();ce_visual_apply();ce_break_rewards_update();active_cpu=old;
    }
    c->r[0]=0;
}
/* Native7051C calls vt+158 as soon as actor resources become ready,
 * before ce.bound/ce.ready. DonorF09984 registers shells252..258 and
 * must never run for em020. Source visuals are requested by our explicit
 * source consumers; horn/material initialization remains a recorded gap. */
PRIVATE_POLICY(resources_ready_hook,CE_HOST_RESOURCES_READY)
/* AE1F0 calls vt+2A0 independently of the species/frame callbacks. Amatsu's
 * F09A10 runs sixteen private CC20..CEF0 periodic controllers and rotates
 * donor bones200/210/212 etc. Our 42-bone source rig has no such appendages.
 * The skipped donor spawn never initializes these curve periods; F11F7C
 * then loops forever subtracting zero. Keep source LMT pose and the common
 * caller's remaining work; never run this host-only procedural pose pass. */
static void donor_pose_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_DONOR_POSE);return;}
    if(ce.ready && ce.actor==a && ce_is_goldbeard()) {
        Cpu *old=active_cpu;active_cpu=c;ce_horn_attached_sync();active_cpu=old;
    }
    c->r[0]=0;
}
PRIVATE_POLICY(frame_hook,CE_HOST_FRAME_EVENTS)
static void parts_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+CE_HOST_PARTS);return;}
    if(ce.ready && ce.actor==c->r[0]) {
        beard_visibility();ce_visual_part_visibility();ce_horn_visibility();
    }
    c->r[0]=0;
}
static void final_part_permission_hook(Cpu *c) {
    uint32_t actor=c->r[0];
    if(!private_actor(actor)){original(c,MAIN+CE_HOST_FINAL_PART_PERMISSION);return;}
    /* Actual damage consumer989E0 calls vt234 before committing REC3B3.
     * Source2484D08 replaces Amatsu's unrelated not-action7/12 policy.
     * Keep every surrounding native durability/reaction admission gate. */
    uint32_t record=read32(actor+0x1428);
    if(!record || read8(actor+0x1054)!=3){c->r[0]=0;return;}
    int32_t hp=(int32_t)read32(record+0x370),maximum=(int32_t)read32(record+0x374);
    c->r[0]=maximum>0 && (float)hp/(float)maximum<=.6499999761581421f;
}
static void filter_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+CE_HOST_REQUEST_FILTER);return;}
    if(ce.actor==c->r[0] && read8(c->r[1])==10 && read8(ce.record+0x1ba)==2) {
        unsigned reason=read32(ce.record+0x3ae)&65535u;
        unsigned action=read8(c->r[2]);
        /* 9A828 reason3 ->9E5E4 water emits the generic199. Source
         * 25C9C34 ->25C9058 kind7 reads em020's00/00 direction policy,
         * then uses REC971's part (GU3B2), not GU's direction enum.
         * Both installed dtbase+70 and original metadata have00/00. */
        if(reason==3 && action==199) {
            unsigned part=read8(ce.record+0x3b2);
            *(uint8_t *)(GB+c->r[2])=(uint8_t)(part>=1 && part<=7?40+part:40);
        }
        /* 9AB04/9B27C reason14 water emits114, carrying source972's
         * reaction subtype in GU REC6A. 25CAAF0 uses table1004DE34.
         * Subtypes2..7 intentionally use the source default completion. */
        if(reason==14 && action==114) {
            unsigned subtype=read8(ce.record+0x6a);
            if(subtype<=7)*(uint8_t *)(GB+c->r[2])=(uint8_t)(203+subtype);
        }
    }
    /* Real GU9A828 maps selected reason26 to10/142 at9ACA4, while
     * 3U25CCAxx maps it to10/247. Remap only that actual selected reason;
     * do not manufacture a request from HP, or remap arbitrary10/142.
     * This virtual receives pointers to category/action, not their values. */
    if(ce.actor==c->r[0] && read8(c->r[1])==10 && read8(c->r[2])==142 &&
       (read32(ce.record+0x3ae)&65535u)==26)
        *(uint8_t *)(GB+c->r[2])=247;
    /* Source25CB5E0 reason28 ->25CB5A0 requests253 underwater.
     * GU9ACB4/9B134 selects175 instead. Translate BEFORE acceptance,
     * so common entry/status presentation never sees the donor request.
     * Source247F718 defaults253 to completion;203 remains horn-only. */
    if(ce.actor==c->r[0] && read8(c->r[1])==10 && read8(c->r[2])==175 &&
       (read32(ce.record+0x3ae)&65535u)==28 && read8(ce.record+0x1ba)==2)
        *(uint8_t *)(GB+c->r[2])=253;
    /* GU9A828 reason1 ->9B2BC mode2 ->9B57C requests water death11/2.
     * Source ordinary247F7B8 dispatches its water table as11/10. Keep
     * the real damage/request gates; only translate their selected death. */
    if(ce.actor==c->r[0] && read8(c->r[1])==11 && read8(c->r[2])==2 &&
       (read32(ce.record+0x3ae)&65535u)==1 && read8(ce.record+0x1ba)==2)
        *(uint8_t *)(GB+c->r[2])=10;
    /* Keep source40/41 out of GU's common ailment constructors. Requests
     * can pass this filter twice; the transport aliases are idempotent.
     * The accepted callback/dispatcher decode without changing the native
     * request bytes, so755B4 never observes an ailment action here. */
    if(ce.actor==c->r[0] && read8(c->r[1])==10 && read8(ce.record+0x1ba)==2) {
        unsigned action=read8(c->r[2]);
        /* Native755B4's status switch ends at222. Unlike220/221, these
         * aliases take758C4 ->75E00 without another common action handler. */
        if(action==40 || action==41)*(uint8_t *)(GB+c->r[2])=(uint8_t)(action+184);
    }
    c->r[0]=0;
}
static void presentation_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+CE_HOST_PRESENTATION);return;}
    if(ce.ready && ce.actor==c->r[0]) {
        Cpu *old=active_cpu;active_cpu=c;ce_visual_apply();active_cpu=old;
    }
    c->r[0]=0;
}
/* Source25ADAA0's mode2 path, after physics and before pose consumption.
 * All currently supported source handlers enter mode2. Source880/882 have
 * no producer among these requests (882 belongs to unimplemented7/29..33).
 * Do not extend this contract to other modes or those future handlers.
 */
static uint32_t source_level_angle(uint32_t angle,float dt) {
    uint32_t low=angle&65535u,step=(uint32_t)((dt*.5f)*256.f);
    if(low<32768u)return low<step?0:angle-step;
    return low>65536u-step?0:angle+step;
}
static void orientation_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a) || ce.actor!=a || !ce.ready || read8(ce.record+442)!=2) {
        forward_shared(c,CE_HOST_WATER_ORIENTATION,orientation_previous);return;
    }
    /* GU A6298 already ran movement/wall solve, floor query and BF340.
     * BF340's private adapter applies source water height/clearance first.
     * Replace BE010's land slope policy
     * here, rather than calling it and repairing its resulting pose later.
     * 881 persists through this consumer;25A7784 clears it next update.
     */
    if(!ce.gu.failed) {
        float dt=readf(a+28);
        if(!ce.gu.pitch_hold)put32(ce.record+0x50,source_level_angle(read32(ce.record+0x50),dt));
        if(!ce.gu.roll_hold)put32(ce.record+0x58,source_level_angle(read32(ce.record+0x58),dt));
    }
    c->r[0]=0;
}
static void query_hook(Cpu *c) {
    if(!private_actor(c->r[0])){original(c,MAIN+CE_HOST_QUERY);return;}
    uint32_t a=c->r[0],q=c->r[1];
    if(a!=ce.actor || !ce.ready){c->r[0]=0;return;}
    if(q==CE_AI_SPECIES_QUERY){c->r[0]=ce_is_goldbeard()?70u:20u;return;}
    /* 3U2A queries the source map. GU2A queries actor virtual+9C
     * (6BBDC reads actor1053), so it cannot carry this condition. The private
     * actor guard already establishes the frozen A031 map1 -> source map7. */
    if(q==CE_AI_MAP_QUERY){c->r[0]=7;return;}
    if(q==CE_AI_RAGE_QUERY){c->r[0]=read8(ce.record+0x518)==1;return;}
    if(q==CE_AI_DISTANCE_QUERY) {
        c->r[0]=ceadeus_distance_band((float *)(GB+ce.record+64),(float *)(GB+ce.record+0x1d0));return;
    }
    if(q>=CE_AI_SCENE_BASE && q<CE_AI_SCENE_BASE+32) {
        uint32_t bit=1u<<(q-CE_AI_SCENE_BASE);
        /* Scene producers are connected individually with their actions.
         * Unimplemented predicates cannot masquerade as source false. */
        if(!(ce.scene_known&bit)){ce.gu.failed=1;c->r[0]=0;return;}
        c->r[0]=(ce.scene_values&bit)!=0;return;
    }
    CeQueryInput input={0};
    input.own_y=readf(ce.record+68);input.target_y=readf(ce.record+0x1d4);
    input.cooldown2130=ce.timers.cooldown2130;input.pursuit213c=ce.timers.pursuit213c;
    input.shared22d8=ce.timers.shared22d8;
    input.point_a_y=ce_gb_area3_points[10][1];
    input.point_b_y=ce_gb_area3_points[11][1];
    input.point_c_y=ce_gb_area3_points[12][1];
    input.advance8000=ce.advance8000;
    if(q==2 && !ce_stage_slot_busy(&input.scene2dc0)) {
        /* No accepted facility state yet. Reject this choice, retry through
         * the native AI later; do not poison the monster's action executor. */
        c->r[0]=0;return;
    }
    c->r[0]=ceadeus_query(q,&input);
}
static void source_point_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_SOURCE_POINT);return;}
    uint32_t area=c->r[3]==0xffffffffu?read8(a+0x1054):(c->r[3]&255);
    float point[4];
    if(!ceadeus_source_point_species(ce_is_goldbeard()?70u:20u,area,c->r[1]&255,point)) {
        ce.gu.failed=1;c->r[0]=0;return;
    }
    memcpy((void *)(GB+c->r[2]),point,sizeof point);c->r[0]=1;
}
static void area_committed_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!private_actor(a)){original(c,MAIN+CE_HOST_AREA_COMMITTED);return;}
    /* Source2484C3C ->25BF8C0. GU's callback is vt+228, not the
     * identically numbered source vt+1E4 (GU calls that one every frame).
     * Keep scene9/10 requests pending until their stage actors are connected. */
    *(uint8_t *)(GB+a+0x7305)=0;
    uint32_t area=read8(a+0x1054),scene=area==2?9:area==3?10:0;
    if(scene) {
        uint32_t bit=1u<<scene;ce.scene_known|=bit;ce.scene_values|=bit;ce.scene_pending|=bit;
    }
    c->r[0]=0;
}
static uint32_t move_word(unsigned at) {
    return (uint32_t)ce_source_move[at]<<24 | (uint32_t)ce_source_move[at+1]<<16 |
        (uint32_t)ce_source_move[at+2]<<8 | ce_source_move[at+3];
}
static unsigned move_half(unsigned at) {
    return (unsigned)ce_source_move[at]<<8 | ce_source_move[at+1];
}
static uint32_t entrance_move(unsigned from,unsigned to,unsigned selector) {
    /*2084B3C/25A2868: FF searches destination, other modes index the
     * area's EMG node array (including FC local wall-approach routes).
     * Private GU map1 is source map7. */
    if(move_word(0x10)!=7)return 0;
    unsigned rows=move_word(0x14),count=move_word(0x18);
    for(unsigned i=0;i<count;i++,rows+=16) {
        if(move_word(rows)!=from)continue;
        unsigned node=move_word(rows+8),n=move_word(rows+4);
        if(selector!=255)return selector<n?node+16*selector:0;
        for(unsigned j=0;j<n;j++,node+=16)if(move_word(node)==to)return node;
    }
    return 0;
}
static bool move_script(uint32_t a,unsigned slot) {
    /* Source25BF850 against GU's actual rEnemyCmd pointer tree. */
    uint32_t root=read32(a+0x72f4),group=root?read32(root+8):0;
    uint32_t code=group?read32(group+slot*4):0;
    if(!code)return false;
    *(uint8_t *)(GB+a+0x72fc)=2;*(uint8_t *)(GB+a+0x72fd)=slot;
    /*83DB4->855AC adds four operands after862CC returns. */
    put32(a+0x72f8,code-4);return true;
}
static bool move_visible(uint32_t a,unsigned point,unsigned type,bool *visible) {
    uint32_t manager=read32(MAIN+0x21270e0),result=0;
    if(!manager || !active_cpu)return false;
    uint32_t scratch=(active_cpu->r[13]-0x11000)&~15u;
    if(!span(scratch,128))return false;
    uint8_t saved[128];memcpy(saved,(void *)(GB+scratch),128);
    float to[4];unsigned area=read8(a+0x1054);
    if(!ceadeus_source_point(area,point,to))return false;
    memcpy((void *)(GB+scratch),(void *)(GB+ce.record+64),12);
    put32(scratch+12,0);memcpy((void *)(GB+scratch+16),to,16);
    /*25A3A3C on actual em020 metadataCA061/CA069 in water:1A84.
     *2135E78 type bit1 queries walls; bit2 queries ground. GU modes2/1.
     *The converted groups carry source exclusion bits, but not the Cafe
     *40000000 complement marker. C47EF4 needs that bit on the QUERY to
     *retain exclusion sense. 182F70 forwards it unchanged; bare1A84
     *inverts all29 area1/2 group decisions relative to20CF0E8. This is
     *private LOS only; never substitute it for BD814's physical flags. */
    uint32_t args[]={manager,scratch,scratch+16,area,scratch+32,
        scratch+48,scratch+64,2,0x40001a84,0};
    ce.route_query=true;
    bool ok=guest_call(NULL,0x182f70,args,10,NULL,0,&result)!=0;
    bool hit=result!=0;
    if(ok && type==3) {
        args[7]=1;
        ok=guest_call(NULL,0x182f70,args,10,NULL,0,&result)!=0;
        hit=hit || result!=0;
    }
    ce.route_query=false;memcpy((void *)(GB+scratch),saved,128);
    *visible=!hit;return ok;
}
static bool move_select(uint32_t a,uint32_t node) {
    unsigned first=move_word(node+4),index=0;
    /*25A3B14: first visible eligible waypoint, fallback index0. Source
     *m07 area1/2 floor group class is always0 (including floor miss).
     *The accepted0->1 single-node route has the same index for all results. */
    if(read8(a+0x1054)!=0) {
        for(unsigned at=first;move_half(at)!=65535;at+=12) {
            if(ce_source_move[at+9]!=0 || ce_source_move[at+10]==1){index++;continue;}
            bool visible=false;
            if(!move_visible(a,move_half(at),ce_source_move[at+10]==2?3:1,&visible))return false;
            if(visible){ce.move_index=index;return true;}
            index++;
        }
    }
    ce.move_index=0;return true;
}
static bool move_target(uint32_t a) {
    unsigned way=move_word(ce.move_node+4)+12*ce.move_index;
    uint32_t result=0,args[]={a,5,8,move_half(way),0};
    return guest_call(NULL,0xc6e14,args,5,NULL,0,&result) &&
        invoke(0xc46c8,a,0,0,0,&result) && move_script(a,ce_source_move[way+8]);
}
static void target_command_hook(Cpu *c) {
    uint32_t a=c->r[0],operand=c->r[1];
    if(!private_actor(a) || read8(operand)!=CE_AI_ROUTE_TAG) {
        original(c,MAIN+CE_HOST_TARGET_COMMAND);return;
    }
    uint32_t op=read8(operand+1),mode=read8(operand+2),value=read8(operand+3);
    if(op==93) {
        /* 3U25C66E0:5D only sets REC+B4F. GU's corresponding route
         * flag is actor733F; do not consume the EMG or rewind here. */
        *(uint8_t *)(GB+a+0x733f)=1;c->r[0]=0;return;
    }
    if(op==255) {
        if(!ce.move_node || read8(a+0x72fc)!=2){ce.gu.failed=1;c->r[0]=0;return;}
        uint32_t node=ce.move_node,way=move_word(node+4)+12*ce.move_index,result=0;
        float radius;uint32_t bits=move_word(way+4);memcpy(&radius,&bits,4);
        float x=readf(ce.record+0x1d0)-readf(ce.record+64);
        float z=readf(ce.record+0x1d8)-readf(ce.record+72);
        unsigned tries=read8(a+0x733d)+1;
        *(uint8_t *)(GB+a+0x733d)=tries;
        /* Source25C6A28/25C5370 uses XZ distance, with its native ten
         * return-attempt bound. No wall query or timeout is fabricated. */
        bool reached=tries>=10 || sqrtf(fmaf(x,x,z*z))<=radius;
        Cpu *old=active_cpu;active_cpu=c;
        if(!reached || ce.move_index) {
            if(reached) {
                /*25C6A7C/25C53D4: this exact EMG has no+A1 or+B
                 *restriction, so reverse traversal never skips a node. */
                ce.move_index--;*(uint8_t *)(GB+a+0x733d)=0;
            }
            if(!move_target(a))ce.gu.failed=1;
            active_cpu=old;c->r[0]=0;return;
        }
        unsigned destination=move_word(node);
        if(destination==252 || destination==254) {
            /*25A765C->25C5258: a local approach returns to its parent.
             * FC00 is NOT an entry XYZ. Do not notify area commit, reset
             * progress, or retire the pending cross-area destination. */
            *(uint8_t *)(GB+a+0x72fc)=read8(a+0x7340);
            *(uint8_t *)(GB+a+0x72fd)=read8(a+0x7341);
            put32(a+0x72f8,read32(a+0x7344)-4);ce.move_node=0;
            active_cpu=old;c->r[0]=0;return;
        }
        float point[4];unsigned entry=move_half(node+8);
        if(!ceadeus_source_point(entry>>8,entry&255,point)){ce.gu.failed=1;active_cpu=old;c->r[0]=0;return;}
        /* Original25A765C: entry point and yaw BEFORE native area commit.
         * Native B5D6C retains its position/ground/callback consumers. */
        memcpy((void *)(GB+ce.record+64),point,sizeof point);
        put32(ce.record+0x54,move_half(node+10));
        if(!invoke(0xb5d6c,a,0,0,0,&result) || read8(a+0x1054)!=(entry>>8))ce.gu.failed=1;
        else {
            *(uint8_t *)(GB+a+0x73f9)=255;
            uint32_t args[]={a,6,255,0,0};
            if(!guest_call(NULL,0xc6e14,args,5,NULL,0,&result) ||
               !invoke(0xc46c8,a,0,0,0,&result))ce.gu.failed=1;
            *(uint8_t *)(GB+a+0x72fc)=read8(a+0x7340);
            *(uint8_t *)(GB+a+0x72fd)=read8(a+0x7341);
            put32(a+0x72f8,read32(a+0x7344)-4);
            ce.move_node=0;
        }
        active_cpu=old;c->r[0]=0;return;
    }
    if(op==3 && mode==1 && value>=1 && value<=3) {
        /*03 chooses destination. EMG, not the empty EAR, supplies its
         * actual move node when06 accepts group2. */
        *(uint8_t *)(GB+a+0x73f8)=value;*(uint8_t *)(GB+a+0x73f9)=value;
        c->r[0]=0;return;
    }
    if(op!=6 || (mode!=1 && mode!=2 && mode!=255) || value!=0) {
        ce.gu.failed=1;c->r[0]=0;return;
    }
    /* Save the adapted parent continuation before selecting the EMG script. */
    *(uint8_t *)(GB+a+0x733c)=mode;*(uint8_t *)(GB+a+0x733d)=0;
    *(uint8_t *)(GB+a+0x733e)=value;put32(a+0x7348,0);
    *(uint8_t *)(GB+a+0x7340)=read8(a+0x72fc);
    *(uint8_t *)(GB+a+0x7341)=read8(a+0x72fd);put32(a+0x7344,operand+4);
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t result=0,destination=read8(a+0x73f8);
    uint32_t node=entrance_move(read8(a+0x1054),destination,mode);
    if(node) {
        ce.move_node=node;
        if(!move_select(a,node) || !move_target(a))ce.gu.failed=1;
        active_cpu=old;c->r[0]=0;return;
    }
    if(destination!=255) {
        if(!invoke(0xb5d6c,a,0,0,0,&result))ce.gu.failed=1;
        else {
            /* Source commit retires the reached final destination and
             * changes the route target to the retained static target. */
            *(uint8_t *)(GB+a+0x73f9)=255;
            uint32_t args[]={a,6,255,0,0};
            if(!guest_call(NULL,0xc6e14,args,5,NULL,0,&result) ||
               !invoke(0xc46c8,a,0,0,0,&result))ce.gu.failed=1;
        }
    }
    *(uint8_t *)(GB+a+0x72fc)=read8(a+0x7340);
    *(uint8_t *)(GB+a+0x72fd)=read8(a+0x7341);put32(a+0x72f8,read32(a+0x7344));
    /* The retained interpreter adds its operand length after this hook.
     * Leave its current cursor in place; it owns the final +4 advance. */
    put32(a+0x72f8,operand);
    active_cpu=old;c->r[0]=0;
}
static void monster_name_hook(Cpu *c) {
    uint32_t sp=c->r[1]&0xffffu;
    if(sp==58u) {
        uint32_t q=ce_quest_id();
        if(q==CE_QUEST_PRIMARY || q==CE_QUEST_STORY) {c->r[0]=283u;return;}
        if(q==CE_QUEST_GOLDBEARD) {c->r[0]=284u;return;}
    } else if(sp==13u && ce_quest_id()==11584u) {
        c->r[0]=285u;return;
    } else if(sp==72u && ce_quest_id()==11585u) {
        c->r[0]=286u;return;
    }
    forward_shared(c,CE_HOST_MONSTER_NAME,monster_name_previous);
}
static void monster_icon_hook(Cpu *c) {
    uint32_t sp=c->r[1]&0xffffu;
    if(sp==58u) {
        uint32_t q=ce_quest_id();
        if(q==CE_QUEST_PRIMARY || q==CE_QUEST_STORY) {c->r[0]=235u;return;}
        if(q==CE_QUEST_GOLDBEARD) {c->r[0]=236u;return;}
    } else if(sp==13u && ce_quest_id()==11584u) {
        c->r[0]=237u;return;
    } else if(sp==72u && ce_quest_id()==11585u) {
        c->r[0]=238u;return;
    }
    forward_shared(c,CE_HOST_MONSTER_ICON,monster_icon_previous);
}
static void sis_exit_hook(Cpu *c) {
    if(ce_is_goldbeard() || ce_quest_id()==11582u) {
        uint32_t world=read32(MAIN+0x188ca48);
        if(world && read8(world+0x48)==1u) {
            unsigned area=read8(world+0x49);
            if(area==3u) {c->r[0]=0;return;}
            if(area==0u) {
                uint32_t stage=c->r[0];
                uint32_t info=span(stage+0x388,4)?read32(stage+0x388):0;
                uint32_t cnt=(info && span(info+0xb8,16))?read32(info+0xb8):0;
                uint32_t arr=cnt?read32(info+0xc4):0;
                uint32_t rec=(arr && span(arr,4))?read32(arr):0;
                if(rec && span(rec+0x21,1) && read8(rec+0x21)==1u) {
                    *(uint8_t *)(GB+rec+0x21)=3u;
                    forward_shared(c,CE_HOST_SIS_EXIT,sis_exit_previous);
                    *(uint8_t *)(GB+rec+0x21)=1u;
                    return;
                }
            }
        }
    }
    forward_shared(c,CE_HOST_SIS_EXIT,sis_exit_previous);
}
typedef struct {uint32_t rva,hle;const char *name;GuestFn fn;} Hook;

typedef struct {unsigned long long calls,samples,ticks,max;} CePerfRow;
static CePerfRow ceperf_rows[64];
static LARGE_INTEGER ceperf_frequency;
static ULONGLONG ceperf_last;
static void ceperf_call(Cpu *c,unsigned slot,GuestFn fn,unsigned stride) {
    if(!logger){fn(c);return;}
    CePerfRow *r=ceperf_rows+slot;
    bool sample=(r->calls++%stride)==0;
    LARGE_INTEGER begin,end;
    if(sample)QueryPerformanceCounter(&begin);
    fn(c);
    if(sample){QueryPerformanceCounter(&end);unsigned long long elapsed=end.QuadPart-begin.QuadPart;
        r->samples++;r->ticks+=elapsed;if(elapsed>r->max)r->max=elapsed;}
}
static void ceperf_report(void);
static void ceperf_0(Cpu *c){ceperf_call(c,0,init_hook,1);}
static void ceperf_1(Cpu *c){ceperf_call(c,1,destroy_hook,1);}
static void ceperf_2(Cpu *c){ceperf_call(c,2,spawn_hook,1);}
static void ceperf_3(Cpu *c){ceperf_call(c,3,dispatch_hook,1);}
static void ceperf_4(Cpu *c){ceperf_call(c,4,species_hook,1);}
static void ceperf_5(Cpu *c){ceperf_call(c,5,frame_hook,1);}
static void ceperf_6(Cpu *c){ceperf_call(c,6,parts_hook,1);}
static void ceperf_7(Cpu *c){ceperf_call(c,7,final_part_permission_hook,1);}
static void ceperf_8(Cpu *c){ceperf_call(c,8,filter_hook,1);}
static void ceperf_9(Cpu *c){ceperf_call(c,9,presentation_hook,1);}
static void ceperf_10(Cpu *c){ceperf_call(c,10,query_hook,1);}
static void ceperf_11(Cpu *c){ceperf_call(c,11,source_point_hook,1);}
static void ceperf_12(Cpu *c){ceperf_call(c,12,area_committed_hook,1);}
static void ceperf_13(Cpu *c){ceperf_call(c,13,target_command_hook,1);}
static void ceperf_14(Cpu *c){ceperf_call(c,14,action_entered_hook,1);}
static void ceperf_15(Cpu *c){ceperf_call(c,15,reaction_complete_hook,1);}
static void ceperf_16(Cpu *c){ceperf_call(c,16,collision_hook,1);}
static void ceperf_17(Cpu *c){ceperf_call(c,17,wall_contact_hook,1);}
static void ceperf_18(Cpu *c){ceperf_call(c,18,orientation_hook,1);}
static void ceperf_19(Cpu *c){ceperf_call(c,19,water_height_hook,1);}
static void ceperf_20(Cpu *c){ceperf_call(c,20,water_wall_query_hook,1);}
static void ceperf_21(Cpu *c){ceperf_call(c,21,stage_gate_hook,1024);}
static void ceperf_22(Cpu *c){ceperf_call(c,22,shell16_tick_hook,1);}
static void ceperf_23(Cpu *c){ceperf_call(c,23,shell16_collision_hook,1);}
static void ceperf_24(Cpu *c){ceperf_call(c,24,shell13_tick_hook,1);}
static void ceperf_25(Cpu *c){ceperf_call(c,25,resources_ready_hook,1);}
static void ceperf_26(Cpu *c){ceperf_call(c,26,attack_fx_tick_hook,1);}
static void ceperf_27(Cpu *c){ceperf_call(c,27,attack_fx_destroy_hook,1);}
static void ceperf_28(Cpu *c){ceperf_call(c,28,donor_pose_hook,1);}
static void ceperf_29(Cpu *c){ceperf_call(c,29,ce_demo_camera_hook,1);ceperf_report();}
static void ceperf_30(Cpu *c){ceperf_call(c,30,ce_demo_hunter_hook,1);}
static void ceperf_31(Cpu *c){ceperf_call(c,31,ce_demo_consumer_hook,1);}
static void ceperf_32(Cpu *c){ceperf_call(c,32,ce_demo_reset_hook,1);}
static void ceperf_33(Cpu *c){ceperf_call(c,33,ce_demo_hud_hook,1);}
static void ceperf_34(Cpu *c){ceperf_call(c,34,route_gate_hook,1024);}
static void ceperf_35(Cpu *c){ceperf_call(c,35,ce_horn_physics_hook,1);}
static void ceperf_36(Cpu *c){ceperf_call(c,36,ce_horn_mask_hook,1);}
static void ceperf_37(Cpu *c){ceperf_call(c,37,ce_test_start_area_hook,1);}
static void ceperf_38(Cpu *c){ceperf_call(c,38,ce_music_select_hook,1);}
static void ceperf_39(Cpu *c){ceperf_call(c,39,ce_music_play_hook,1);}
static void ceperf_40(Cpu *c){ceperf_call(c,40,damage_hook,1);}
static void ceperf_41(Cpu *c){ceperf_call(c,41,monster_name_hook,1);}
static void ceperf_42(Cpu *c){ceperf_call(c,42,monster_icon_hook,1);}
static void ceperf_43(Cpu *c){ceperf_call(c,43,sis_exit_hook,1);}
static Hook hooks[]={
    {CE_HOST_INIT,0,"ceadeus_resource_init",ceperf_0},
    {CE_HOST_DESTROY,0,"ceadeus_native_destroy",ceperf_1},
    {CE_HOST_SPAWN,0,"ceadeus_source_spawn",ceperf_2},
    {CE_HOST_DISPATCH,0,"ceadeus_source_dispatch",ceperf_3},
    {CE_HOST_SPECIES_UPDATE,0,"ceadeus_source_species",ceperf_4},
    {CE_HOST_FRAME_EVENTS,0,"ceadeus_source_frame_events",ceperf_5},
    {CE_HOST_PARTS,0,"ceadeus_source_parts",ceperf_6},
    {CE_HOST_FINAL_PART_PERMISSION,0,"ceadeus_source_final_part_permission",ceperf_7},
    {CE_HOST_REQUEST_FILTER,0,"ceadeus_source_request_filter",ceperf_8},
    {CE_HOST_PRESENTATION,0,"ceadeus_source_presentation",ceperf_9},
    {CE_HOST_QUERY,0,"ceadeus_source_query",ceperf_10},
    {CE_HOST_SOURCE_POINT,0,"ceadeus_source_map_point",ceperf_11},
    {CE_HOST_AREA_COMMITTED,0,"ceadeus_source_area_committed",ceperf_12},
    {CE_HOST_TARGET_COMMAND,0,"ceadeus_source_route_transport",ceperf_13},
    {CE_HOST_ACTION_ENTERED,0,"ceadeus_source_action_entered",ceperf_14},
    {CE_HOST_REACTION_COMPLETE,0,"ceadeus_water_reaction_complete",ceperf_15},
    {CE_HOST_COLLISION_PROCESS,0,"ceadeus_wall_receivers",ceperf_16},
    {CE_HOST_WALL_CONTACT,0,"ceadeus_wall_source_damage",ceperf_17},
    {CE_HOST_WATER_ORIENTATION,0,"ceadeus_source_water_orientation",ceperf_18},
    {CE_HOST_WATER_HEIGHT,0,"ceadeus_source_water_height",ceperf_19},
    {CE_HOST_WALL_QUERY,0,"ceadeus_source_wall_radius",ceperf_20},
    {CE_HOST_STAGE_GATE,0,"ceadeus_source_stage_gate",ceperf_21},
    {CE_HOST_SHELL16_TICK,0,"ceadeus_source016_update",ceperf_22},
    {CE_HOST_SHELL16_COLLISION,0,"ceadeus_source016_endpoints",ceperf_23},
    {CE_HOST_SHELL13_TICK,0,"ceadeus_source013_update",ceperf_24},
    {CE_HOST_RESOURCES_READY,0,"ceadeus_source_resources_ready",ceperf_25},
    {CE_HOST_ATTACK_FX_TICK,0,"ceadeus_source8_follow",ceperf_26},
    {CE_HOST_ATTACK_FX_DESTROY,0,"ceadeus_source8_release",ceperf_27},
    {CE_HOST_DONOR_POSE,0,"ceadeus_source_rig_pose_policy",ceperf_28}
    ,{CE_HOST_INTRO_CAMERA,0,"ceadeus_scene49_camera",ceperf_29}
    ,{CE_HOST_INTRO_HUNTER,0,"ceadeus_scene49_hunter_gate",ceperf_30}
    ,{CE_HOST_INTRO_CONSUMER,0,"ceadeus_scene49_consumer",ceperf_31}
    ,{CE_HOST_INTRO_RESET,0,"ceadeus_scene49_reset",ceperf_32}
    ,{CE_HOST_INTRO_HUD,0,"ceadeus_scene49_hud",ceperf_33}
    ,{CE_HOST_ROUTE_GATE,0,"ceadeus_source_route_gate",ceperf_34}
    ,{CE_HOST_HORN_PHYSICS,0,"ceadeus_source_horn_physics",ceperf_35}
    ,{CE_HOST_HORN_MASK,0,"ceadeus_source_horn_mask",ceperf_36}
    ,{CE_HOST_TEST_START,0,"ceadeus_opt_in_area3_start",ceperf_37}
    ,{CE_HOST_MUSIC_SELECT,0,"ceadeus_music_select",ceperf_38}
    ,{CE_HOST_MUSIC_PLAY,0,"ceadeus_music_play",ceperf_39}
    ,{CE_HOST_DAMAGE,0,"ceadeus_siege_physical_damage",ceperf_40}
    ,{CE_HOST_MONSTER_NAME,0,"ceadeus_goldbeard_monster_name",ceperf_41}
    ,{CE_HOST_MONSTER_ICON,0,"ceadeus_goldbeard_monster_icon",ceperf_42}
    ,{CE_HOST_SIS_EXIT,0,"ceadeus_goldbeard_sis_exit",ceperf_43}
};
static void ceperf_report(void) {
    if(!logger || !ce.ready)return;
    ULONGLONG now=GetTickCount64();if(now-ceperf_last<2000)return;
    if(!ceperf_frequency.QuadPart)QueryPerformanceFrequency(&ceperf_frequency);
    logger("[CePerf] ms=%llu window_ms=%llu actor=%08x area=%u action=%u/%u movie=%u waiting=%u scene=%u clock=%.3f failed=%u\n",
        now,ceperf_last?now-ceperf_last:0,ce.actor,read8(ce.actor+0x1054),ce.category,ce.action,
        ce.demo.playing,ce.demo.waiting,ce.demo.scene,ce.demo.clock,ce.gu.failed);
    logger("[CeMotion] phase=%u subphase=%u ending=%u unsupported=%u motion=%u frame=%.3f previous=%.3f end=%.3f loop=%.3f rate=%.3f blend=%.3f dt=%.3f layer=%08x model_flags=%08x root_hold=%.3f hitstop=%.3f remaining=%.3f delta=(%.3f,%.3f,%.3f) pos=(%.3f,%.3f,%.3f) pending=%u/%u active=%u mss=%08x srqr=%08x\n",
        ce.gu.action.phase,ce.gu.action.subphase,ce.gu.action.ending,ce.unsupported,
        read32(ce.actor+0x4b4)&65535u,readf(ce.actor+0x4fc),readf(ce.actor+0x500),
        readf(ce.actor+0x504),readf(ce.actor+0x508),readf(ce.actor+0x50c),readf(ce.actor+0x4f4),
        readf(ce.actor+28),read32(ce.actor+0x4bc),read32(ce.actor+0x13c4),
        readf(ce.actor+0x13a0),readf(ce.actor+0x13a4),readf(ce.record+0x1f0),
        readf(ce.record+0x320),readf(ce.record+0x324),readf(ce.record+0x328),
        readf(ce.record+64),readf(ce.record+68),readf(ce.record+72),
        read8(ce.actor+0x73e6),read8(ce.actor+0x73e7),read8(ce.actor+0x7420),
        read32(ce.actor+4380+336),read32(ce.actor+4380+368));
    for(unsigned i=0;i<44;i++)if(ceperf_rows[i].calls) {
        CePerfRow *r=ceperf_rows+i;
        logger("[CePerfHook] rva=%08x name=%s calls=%llu samples=%llu sampled_total_ms=%.3f sampled_max_ms=%.3f\n",
            hooks[i].rva,hooks[i].name,r->calls,r->samples,
            (double)r->ticks*1000./ceperf_frequency.QuadPart,(double)r->max*1000./ceperf_frequency.QuadPart);
    }
    memset(ceperf_rows,0,sizeof ceperf_rows);ceperf_last=now;
}

#define COUNT (sizeof hooks/sizeof hooks[0])
static bool shared_hook(uint32_t rva) {
    return rva==CE_HOST_REACTION_COMPLETE || rva==CE_HOST_COLLISION_PROCESS ||
        rva==CE_HOST_WALL_CONTACT || rva==CE_HOST_WATER_ORIENTATION || rva==CE_HOST_WATER_HEIGHT || rva==CE_HOST_WALL_QUERY || rva==CE_HOST_STAGE_GATE ||
        rva==CE_HOST_SHELL16_TICK || rva==CE_HOST_SHELL16_COLLISION || rva==CE_HOST_SHELL13_TICK || rva==CE_HOST_ATTACK_FX_TICK || rva==CE_HOST_ATTACK_FX_DESTROY ||
        rva==CE_HOST_INTRO_CAMERA || rva==CE_HOST_INTRO_HUNTER ||
        rva==CE_HOST_INTRO_CONSUMER || rva==CE_HOST_INTRO_RESET || rva==CE_HOST_INTRO_HUD || rva==CE_HOST_ROUTE_GATE ||
        rva==CE_HOST_HORN_PHYSICS || rva==CE_HOST_HORN_MASK || rva==CE_HOST_TEST_START ||
        rva==CE_HOST_MUSIC_SELECT || rva==CE_HOST_MUSIC_PLAY || rva==CE_HOST_DAMAGE ||
        rva==CE_HOST_MONSTER_NAME || rva==CE_HOST_MONSTER_ICON || rva==CE_HOST_SIS_EXIT;
}
static uint32_t previous_hook(uint32_t rva) {
    return rva==CE_HOST_SIS_EXIT?sis_exit_previous:
        rva==CE_HOST_MONSTER_ICON?monster_icon_previous:
        rva==CE_HOST_MONSTER_NAME?monster_name_previous:
        rva==CE_HOST_DAMAGE?damage_previous:
        rva==CE_HOST_MUSIC_SELECT?music_select_previous:
        rva==CE_HOST_MUSIC_PLAY?music_play_previous:
        rva==CE_HOST_REACTION_COMPLETE?completion_previous:
        rva==CE_HOST_TEST_START?test_start_previous:
        rva==CE_HOST_HORN_PHYSICS?horn_physics_previous:
        rva==CE_HOST_HORN_MASK?horn_mask_previous:
        rva==CE_HOST_ROUTE_GATE?route_gate_previous:
        rva==CE_HOST_INTRO_CAMERA?intro_camera_previous:
        rva==CE_HOST_INTRO_HUNTER?intro_hunter_previous:
        rva==CE_HOST_INTRO_CONSUMER?intro_consumer_previous:
        rva==CE_HOST_INTRO_RESET?intro_reset_previous:
        rva==CE_HOST_INTRO_HUD?intro_hud_previous:
        rva==CE_HOST_COLLISION_PROCESS?collision_previous:
        rva==CE_HOST_WALL_CONTACT?contact_previous:
        rva==CE_HOST_WATER_ORIENTATION?orientation_previous:
        rva==CE_HOST_WATER_HEIGHT?height_previous:
        rva==CE_HOST_WALL_QUERY?wall_query_previous:
        rva==CE_HOST_STAGE_GATE?stage_gate_previous:
        rva==CE_HOST_SHELL16_TICK?shell16_tick_previous:
        rva==CE_HOST_SHELL16_COLLISION?shell16_collision_previous:
        rva==CE_HOST_SHELL13_TICK?shell13_tick_previous:
        rva==CE_HOST_ATTACK_FX_TICK?attack_fx_tick_previous:attack_fx_destroy_previous;
}
static uint32_t ce_installed_previous[COUNT];
static void uninstall(void) {
    for(unsigned i=0;i<COUNT;i++)if(hooks[i].hle && get_hook(MAIN+hooks[i].rva)==hooks[i].hle)
        set_hook(MAIN+hooks[i].rva,ce_installed_previous[i]);
}
static bool install(void) {
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;unsigned char bytes[16];SIZE_T got=0;
        uint32_t owner=get_hook(pc);
        bool is_interp=mg001_is_interp_stub(owner,pc);
        bool check_sig=!shared_hook(hooks[i].rva) && !is_interp;
        if(!lookup(pc) || (owner && !shared_hook(hooks[i].rva) && !is_interp) || !room(pc,false) ||
           !ReadProcessMemory(GetCurrentProcess(),(void *)(GB+pc),bytes,16,&got) || got!=16)return false;
        if(check_sig) {
            uint32_t _w0=0; memcpy(&_w0,bytes,4); _w0=mg005_effective_word(pc,_w0);
            bool _ven=((_w0&0xFFFFFF00u)==0xE28FF700u)||((_w0&0xFF000000u)==0xEA000000u);
            if(memcmp(bytes+(_ven?4:0),ce_host_signatures[i]+(_ven?4:0),_ven?12:16))return false;
        }
        ce_installed_previous[i]=owner;
        if(is_interp)owner=0; /* Forward via original, restore the raw owner. */
        if(hooks[i].rva==CE_HOST_MUSIC_SELECT)music_select_previous=owner;
        if(hooks[i].rva==CE_HOST_MUSIC_PLAY)music_play_previous=owner;
        if(hooks[i].rva==CE_HOST_DAMAGE)damage_previous=owner;
        if(hooks[i].rva==CE_HOST_MONSTER_NAME)monster_name_previous=owner;
        if(hooks[i].rva==CE_HOST_MONSTER_ICON)monster_icon_previous=owner;
        if(hooks[i].rva==CE_HOST_SIS_EXIT)sis_exit_previous=owner;
        if(hooks[i].rva==CE_HOST_REACTION_COMPLETE)completion_previous=owner;
        if(hooks[i].rva==CE_HOST_TEST_START)test_start_previous=owner;
        if(hooks[i].rva==CE_HOST_HORN_PHYSICS)horn_physics_previous=owner;
        if(hooks[i].rva==CE_HOST_HORN_MASK)horn_mask_previous=owner;
        if(hooks[i].rva==CE_HOST_ROUTE_GATE)route_gate_previous=owner;
        if(hooks[i].rva==CE_HOST_INTRO_CAMERA)intro_camera_previous=owner;
        if(hooks[i].rva==CE_HOST_INTRO_HUNTER)intro_hunter_previous=owner;
        if(hooks[i].rva==CE_HOST_INTRO_CONSUMER)intro_consumer_previous=owner;
        if(hooks[i].rva==CE_HOST_INTRO_RESET)intro_reset_previous=owner;
        if(hooks[i].rva==CE_HOST_INTRO_HUD)intro_hud_previous=owner;
        if(hooks[i].rva==CE_HOST_COLLISION_PROCESS)collision_previous=owner;
        if(hooks[i].rva==CE_HOST_WALL_CONTACT)contact_previous=owner;
        if(hooks[i].rva==CE_HOST_WATER_ORIENTATION)orientation_previous=owner;
        if(hooks[i].rva==CE_HOST_WATER_HEIGHT)height_previous=owner;
        if(hooks[i].rva==CE_HOST_WALL_QUERY)wall_query_previous=owner;
        if(hooks[i].rva==CE_HOST_STAGE_GATE)stage_gate_previous=owner;
        if(hooks[i].rva==CE_HOST_SHELL16_TICK)shell16_tick_previous=owner;
        if(hooks[i].rva==CE_HOST_SHELL16_COLLISION)shell16_collision_previous=owner;
        if(hooks[i].rva==CE_HOST_SHELL13_TICK)shell13_tick_previous=owner;
        if(hooks[i].rva==CE_HOST_ATTACK_FX_TICK)attack_fx_tick_previous=owner;
        if(hooks[i].rva==CE_HOST_ATTACK_FX_DESTROY)attack_fx_destroy_previous=owner;
    }
    for(unsigned i=0;i<COUNT;i++) {
        hooks[i].hle=reg_hle(hooks[i].name,hooks[i].fn);
        uint32_t expected=ce_installed_previous[i];
        if(!hooks[i].hle || get_hook(MAIN+hooks[i].rva)!=expected ||
           !set_hook(MAIN+hooks[i].rva,hooks[i].hle)){uninstall();return false;}
    }
    return true;
}
#ifndef MHGU_GUEST_NRO
static DWORD WINAPI ready(void *unused) {
    (void)unused;
    for(unsigned i=0;i<2400;i++) {
        if(WaitForSingleObject(stop_event,250)!=WAIT_TIMEOUT)return 0;
        uint32_t swim_tail=get_hook(MAIN+0x2b2928u), ab_tail=get_hook(MAIN+0x1838fcu);
        if(read32(MAIN+0x188ad90) && lookup(MAIN+CE_HOST_DISPATCH) &&
           swim_tail && !mg001_is_interp_stub(swim_tail,MAIN+0x2b2928u) &&
           ab_tail && !mg001_is_interp_stub(ab_tail,MAIN+0x1838fcu)) {
            bool ok=install();
            if(init_log)init_log("[Ceadeus] MG004 integration (11586 Ceadeus + 11583 Goldbeard + 11584 icon/name) %s\n",ok?"installed":"refused");
            return 0;
        }
    }
    return 0;
}
static void shutdown_module(void) {
    if(stop_event)SetEvent(stop_event);
    if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=NULL;}
    uninstall();ce_follow_fx_clear(false);disable_walls();memset(&ce,0,sizeof ce);
    if(stop_event){CloseHandle(stop_event);stop_event=NULL;}
}
#endif
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
#ifdef MHGU_GUEST_NRO
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    (void)out;
    init_log=host->log; logger=NULL; lookup=mhgu_guest_lookup; reg_hle=mhgu_guest_register; get_hook=mhgu_guest_get;
    set_hook=mhgu_guest_set; room=mhgu_guest_room; original=mhgu_guest_original;
    alloc_guest=mhgu_guest_alloc; runtime_dispatch=mhgu_guest_rt_dispatch;
    if(!prepare_turn_data() || !prepare_reaction_data() || !prepare_wall_data() || !shell16_prepare_scratch())return false;
    return install();
}
#else
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    if (!mg005_accept_host(host,out,"CeadeusRuntime")) return false;
    HMODULE exe=GetModuleHandleW(NULL);init_log=host->log;logger=water_diagnostics_enabled()?host->log:NULL;
#define RESOLVE(var,symbol) do{*(FARPROC *)&var=GetProcAddress(exe,symbol);if(!var)return false;}while(0)
    RESOLVE(lookup,"dispatch_lookup");RESOLVE(reg_hle,"hle_register");RESOLVE(get_hook,"fnhook_get");
    RESOLVE(set_hook,"fnhook_set");RESOLVE(room,"fnhook_room");RESOLVE(original,"fnhook_call_original");
    RESOLVE(alloc_guest,"hle_alloc");
    RESOLVE(runtime_dispatch,"rt_dispatch");
    if(!prepare_turn_data() || !prepare_reaction_data() || !prepare_wall_data() || !shell16_prepare_scratch())return false;
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return false;
    worker=CreateThread(NULL,0,ready,NULL,0,NULL);
    if(!worker){shutdown_module();return false;}
    out->name="MG004 CeadeusRuntime (11586 Ceadeus + 11583 Goldbeard)";out->shutdown=shutdown_module;return true;
}

#endif
