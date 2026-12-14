#include <stdint.h>
static void water_giant_camera_reset(void);
static uint32_t tainted_facility_sound_scratch;
/* WATER-A033 private quests298/11497. GU owns animation, camera, scene queries,
 * land actions and transitions. No guest VM, runtime assets or frame log files.
 * Host bridge follows Lucent LB-029; bank binding follows super-wzk MotionBanks.
 * GS integration is a development candidate, not validated weapon combat. */
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#ifndef MHGU_GUEST_NRO
#include <xinput.h>
#endif
#include "engine_module_api.h"
#include "mg005_host_compat.h"
#include "water_diagnostics.h"
#include "water_quest_ids.h"
#include "swim_roots.h"
#include "tainted_geometry.h"
#include "tainted_wall.h"
#include "camp_entry_surface.h"
#include "mg001_hook_compat.h"
#include "water_lbg_native_scope.h"

#ifndef MHGU_GUEST_NRO
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val; void *thread; uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512 && offsetof(Cpu,simd)==256,"CPU ABI 0.17.9");
typedef void (*GuestFn)(Cpu*);
#endif
enum { MAIN=0x200000, QUEST=11503, GROUP=16, SLOT=0x81e0 };
#ifndef MHGU_GUEST_NRO
#define GB 0x10000000000ULL
#endif
#define PI 3.14159265358979323846f
static GuestFn (*lookup)(uint32_t);
static uint32_t (*reg_hle)(const char*,GuestFn),(*get_hook)(uint32_t),(*alloc_guest)(uint32_t);
static bool (*set_hook)(uint32_t,uint32_t),(*room)(uint32_t,bool);
static void (*native_original)(Cpu*,uint32_t),(*log_line)(const char*,...);
static uint32_t shellstep_previous, fileid_previous, sa_dispatch_previous;
static void (*shellstep_runtime_dispatch)(Cpu*);
static void original(Cpu *c,uint32_t pc) {
    if(pc==MAIN+0x47957cu && shellstep_previous) {
        uint32_t saved_pc=c->pc;c->pc=shellstep_previous;
        shellstep_runtime_dispatch(c);c->pc=saved_pc;return;
    }
    if(pc==MAIN+0x152960u && fileid_previous) {
        uint32_t saved_pc=c->pc;c->pc=fileid_previous;
        shellstep_runtime_dispatch(c);c->pc=saved_pc;return;
    }
    if(pc==MAIN+0x40978u && sa_dispatch_previous) {
        uint32_t saved_pc=c->pc;c->pc=sa_dispatch_previous;
        shellstep_runtime_dispatch(c);c->pc=saved_pc;return;
    }
    native_original(c,pc);
}
/* GU255CC already belongs to the host mouse camera. Keep that inner owner
 * for every camera outside our source LBG pose, and restore it on unload. */
static uint32_t lbg_manual_previous;
static void (*lbg_runtime_dispatch)(Cpu*);
/* Bow failures are one-shot reports even when routine diagnostics are off. */
static void (*bow_failure_log)(const char*,...);
/* Startup/entry results must remain observable with routine diagnostics off. */
static void (*entry_log)(const char*,...);
static HANDLE stop_event,worker;
static uint32_t scratch,resource,local_actor;
static Cpu *active_cpu;
static bool in_call;
static bool water_query;
static unsigned camp_probe_events;
static void dragon_reset(void);

static unsigned incoming_samples,reaction_samples,blight_admissions;

#ifndef MHGU_GUEST_NRO
static HMODULE controller_library;
static DWORD (WINAPI *controller_state)(DWORD,XINPUT_STATE*);
#endif
static unsigned event_count;
typedef struct {
    uint32_t actor; unsigned area,bank,clip,updates,queries,hits,plays;
    bool swimming,dispatched,fault,actor_valid;
    float pitch,stop_delay,elapsed,summary_clock,root_frame,sprint_hold;
    bool sprint_exhausted;
    bool running_owned;
    LARGE_INTEGER begun;
    double host_microseconds;
    uint32_t shore_state;unsigned shore_events;unsigned shore_clip;
    bool shore_airborne;
    unsigned contacts,contact_peak,ceiling_contacts;
    uint32_t query_mask,query_options;
    bool native_item,native_carve,camp_return_pending;
    bool reaction_pending;
    bool hurt_active,hurt_position_ready;
    bool faint_active,has_faint_clip;
    float hurt_position[3];
    bool spawn_pending;
    unsigned spawn_area;
    float spawn_y;
    unsigned hurt_slot,hurt_source,hurt_phase,hurt_motion,hurt_starts,hurt_finishes,hurt_loops;
    float hurt_previous;
    float stun_remaining;
    unsigned stun_levels,stun_inputs;
    uint32_t blight_state;unsigned blight_changes;
    unsigned item_requests,item_returns,item_rejections,item_effect_calls;
    uint32_t item_id,item_before,mapped_motion,mapped_clip,item_posts,item_sharpness;
    bool evading,evade_recovery,evade_timer_owned;
    unsigned evade_clip,evade_starts,evade_finishes,evade_interrupts;
    float evade_prior_timer,evade_timer_start,evade_timer_last,evade_native_elapsed;
    uint16_t target_yaw;
    int16_t target_pitch;
} Swim;
static Swim s;
#include "water_gs_state.h"
#include "water_ls_input.h"
#include "water_ls_state.h"
#include "water_ls_net_state.h"
#include "water_db_state.h"
#include "water_hh_state.h"
#include "water_hm_state.h"
#include "water_bow_native_state.h"
#include "water_bow_state.h"

#include "water_gl_state.h"
#include "water_sns_input.h"
#include "water_sns_state.h"
#include "water_sns_net_state.h"
#include "water_net_state.h"
#include "water_lance_state.h"
#include "water_sa_state.h"
#include "water_lbg_state.h"
static void water_lance_audio_prewarm(uint32_t a);
static void water_sa_audio_prewarm(uint32_t a);
static void water_hbg_audio_prewarm(uint32_t a);
static void water_hbg_audio_clock_hook(Cpu *c);
static void water_hbg_audio_command_hook(Cpu *c);
static void water_lbg_audio_prewarm(uint32_t a);
static void water_lbg_audio_clock_hook(Cpu *c);
static void water_lbg_audio_command_hook(Cpu *c);
static void water_lance_fx_stop(uint32_t a);
static void water_lance_net_reset(void);
static void water_sa_net_reset(void);
static void water_lance_net_forget(uint32_t actor);
static void water_sa_net_forget(uint32_t actor);
static bool water_room_remote(uint32_t actor);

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
    uint32_t v=0; SIZE_T got=0;
    if(a>=4096)ReadProcessMemory(GetCurrentProcess(),(void*)(GB+a),&v,4,&got);
    return got==4?v:0;
}
/* actor/scratch spans are checked on this game-thread callback before use. */
static uint32_t u32(uint32_t a){uint32_t v;memcpy(&v,(void*)(GB+a),4);return v;}
static uint16_t u16(uint32_t a){uint16_t v;memcpy(&v,(void*)(GB+a),2);return v;}
static uint8_t u8(uint32_t a){return *(uint8_t*)(GB+a);}
static float f32(uint32_t a){float v;memcpy(&v,(void*)(GB+a),4);return v;}
static void put32(uint32_t a,uint32_t v){memcpy((void*)(GB+a),&v,4);}
static void putf(uint32_t a,float v){memcpy((void*)(GB+a),&v,4);}
static inline uint32_t swim_quest_id(void){uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}return id;}
static inline bool quest_is_a033(void){uint32_t id=swim_quest_id();return id==11582u || id==11586u || id==11583u;}
static inline bool quest_is_f001(void){return swim_quest_id()==11503u;}
static inline bool quest_is_m14(void){uint32_t id=swim_quest_id();return id==11503u || id==11584u;}
static bool quest_active(void) {
    uint32_t q=read32(MAIN+0x188ae38),id=q?read32(q+0xd68):0;
    if(!id){q=read32(MAIN+0x188ad90);id=q?read32(q+0xe0):0;}
    uint32_t stage=read32(MAIN+0x188ca48);
    return water_quest_id(id) && stage && (read32(stage+0x48)&255)==1;
}
static void entry_quest_snapshot(void) {
    if(!entry_log)return;
    uint32_t q=read32(MAIN+0x188ae38),fallback=read32(MAIN+0x188ad90);
    uint32_t stage=read32(MAIN+0x188ca48);
    uint32_t values[]={q?read32(q+0xd68):0,fallback?read32(fallback+0xe0):0,
        stage?read32(stage+0x48)&255:~0u};
    static uint32_t previous[3];static unsigned count;
    if(count>=12 || (count && !memcmp(previous,values,sizeof values)))return;
    memcpy(previous,values,sizeof values);count++;
    entry_log("[WaterEntry] quest primary=%u fallback=%u stage=%u accepted=%u\n",
        values[0],values[1],values[2],quest_active());
}
/* Save/restore the live CPU and argument spill area, including VFP arguments.
 * Calls occur only while a game-thread hook supplies the current Cpu. */
static bool call(uint32_t pc,const uint32_t *args,unsigned n,const float *fp,unsigned nf,uint32_t *result) {
    if(!active_cpu || in_call || n>10 || nf>3 || !result)return false;
    GuestFn fn=lookup(pc);if(!fn && !shellstep_runtime_dispatch)return false;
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
    active_cpu->pc=pc;
#endif
    if(fn)fn(active_cpu);
    else{active_cpu->pc=pc;active_cpu->r[14]=0;shellstep_runtime_dispatch(active_cpu);}
    *result=active_cpu->r[0];
    *active_cpu=saved;in_call=false;memcpy((void*)(GB+sp),old,32);
    return true;
}
static bool invoke(uint32_t rva,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t *r) {
    uint32_t args[]={a,b,c,d};return call(MAIN+rva,args,4,NULL,0,r);
}
#include "water_lbg_native_round.h"
#include "water_lbg_native_performance.h"
#include "water_lbg_public_phase.h"
static bool release_running(void) {
    if(!s.running_owned)return true;
    uint32_t r=0;
    /* The native setter ORs bit1 at actor+2749; passing zero to it cannot
     * clear the bit. The paired native clear helper preserves other flags. */
    if(!invoke(0x2a25f0,s.actor,1,0,0,&r))return false;
    s.running_owned=false;return true;
}
static void water_set_fault(const char *file, int line) {
    static unsigned fault_reports;
    if (!s.fault && entry_log && fault_reports < 8) {
        fault_reports++;
        const char *bn = strrchr(file, '\\'); if (!bn) bn = strrchr(file, '/');
        entry_log("[WaterFault] site=%s:%d qid=%u actor=%08x area=%u action=%u:%u mot=%04x bank_res=%08x swim=%u clip=%u bank=%u xyz=(%.2f,%.2f,%.2f) cpu=%d incall=%u\n",
            bn ? bn + 1 : file, line, swim_quest_id(), s.actor, s.area,
            s.actor_valid ? u16(s.actor+0x2506) : 0u, s.actor_valid ? u16(s.actor+0x250a) : 0u,
            s.actor_valid ? u16(s.actor+0x4b4) : 0u,
            (s.actor_valid && s.bank < 16) ? u32(s.actor+0xf04+s.bank*4) : 0u,
            (unsigned)s.swimming, s.clip, s.bank,
            s.actor_valid ? f32(s.actor+0x40) : 0.f,
            s.actor_valid ? f32(s.actor+0x44) : 0.f,
            s.actor_valid ? f32(s.actor+0x48) : 0.f,
            active_cpu != NULL, (unsigned)in_call);
    }
    s.fault = true;
}
static void event(const char *why) {
    if(log_line && event_count++<160)log_line("[WaterSwim] %s actor=%08x area=%u clip=%u xyz=(%.1f,%.1f,%.1f)\n",
        why,s.actor,s.area,s.clip,s.actor_valid?f32(s.actor+0x40):0,
        s.actor_valid?f32(s.actor+0x44):0,s.actor_valid?f32(s.actor+0x48):0);
}
static bool owned(uint32_t actor) {
    return actor==s.actor && s.actor_valid && s.swimming && !s.fault;
}
static bool private_action(uint32_t actor){return u16(actor+0x2506)==GROUP && u16(actor+0x250a)==SLOT;}
static bool forced(uint32_t actor){return (u8(actor+0x2515)&4)!=0;}
static void orientation(uint32_t actor,float pitch) {
    /* GU 8A8384 consumes quaternion XYZW at +50 and places its forward row at
     * +90. qY(yaw)*qX(pitch) yields the same forward vector as integration. */
    float y=u16(actor+0xfec)*(PI/65536),p=pitch*(PI/65536);
    float sy=sinf(y),cy=cosf(y),sp=sinf(p),cp=cosf(p);
    putf(actor+0x50,cy*sp);putf(actor+0x54,sy*cp);
    putf(actor+0x58,-sy*sp);putf(actor+0x5c,cy*cp);
}
#include "tainted_scene_effects.h"
#include "a033_water_effects.h"
#include "tainted_scene_audio.h"

/* Release the owners we actually acquired, regardless of the current quest ID.
 * Called on the game thread before actor/quest replacement or destruction. */
static uint32_t water_scene_quest;
static void water_scene_reset(void) {
    water_mist_stop();tainted_fx_stop();
    uint32_t result=0;
    if(a033_scene_resource)invoke(0x887660,a033_scene_resource,0,0,0,&result);
    if(tainted_scene_resource)invoke(0x887660,tainted_scene_resource,0,0,0,&result);
    a033_scene_resource=0;tainted_scene_resource=0;water_scene_quest=0;
    memset(&a033_water_fx,0,sizeof a033_water_fx);memset(&water_fx,0,sizeof water_fx);
}

static void water_weapons_release(void);
static void water_common_release(void) {
    uint32_t result=0;
    if(resource && invoke(0x887660,resource,0,0,0,&result)) {
        resource=0;s.bank=0;
    }
    water_weapons_release();
}
static void forget(void) {
    water_common_release();
    /* No guest access to the old actor, which may already have been destroyed. */
    water_net_reset();
    water_giant_camera_reset();
    water_scene_reset();
    water_gl_boundary_reset();water_ls_fx_stop(0);water_sns_fx_stop(0);water_db_fx_stop(0);water_lance_fx_stop(0);water_hm_fx_stop(0);water_hh_fx_stop(0);water_sa_fx_stop(0);
    memset(&s,0,sizeof s);memset(&gs,0,sizeof gs);memset(&gl,0,sizeof gl);memset(&ls,0,sizeof ls);memset(&sns,0,sizeof sns);memset(&db,0,sizeof db);memset(&lance,0,sizeof lance);memset(&hm,0,sizeof hm);memset(&hh,0,sizeof hh);memset(&sa,0,sizeof sa);sns_item_return_drawn=false;
    memset(&bow,0,sizeof bow);bow_motion.bank=0;bow_motion.aim_enabled=false;bow_motion.overlay_call=false;
    memset(&lbg,0,sizeof lbg);
    local_actor=0;memset(&water_fx,0,sizeof water_fx);memset(&a033_water_fx,0,sizeof a033_water_fx);
    water_ls_net_reset();water_sns_net_reset();water_db_net_reset();water_lance_net_reset();water_hm_net_reset();water_hh_net_reset();water_sa_net_reset();water_bow_net_reset();water_lbg_net_reset();
}
static float water_swim_rate(unsigned clip) {
    /* JP96 28C7244:109/101 skills199/253 x1.05. 28C78C4:119 and
     * 28C9574:115 use x1.1, otherwise skill200 x.9;115 starts at1.6.
     * These rates belong to common swimming, including evade handoffs. */
    bool fast_swim=clip==19 || clip==94;
    float rate=clip==94?1.6f:1;
    if(!fast_swim && clip!=1 && clip!=9)return rate;
    uint32_t r=0;
    bool fast=invoke(0x2864c4,s.actor,199,0,0,&r) && r;
    fast=fast || (invoke(0x2864c4,s.actor,253,0,0,&r) && r);
    if(fast)rate*=fast_swim?1.1f:1.05f;
    else if(fast_swim && invoke(0x2864c4,s.actor,200,0,0,&r) && r)rate*=.9f;
    return rate;
}
static bool play_at(unsigned clip,float blend,float start) {
    if(s.clip==clip)return true;
    uint32_t args[]={s.actor,0,s.bank*1000+clip,0},r=0;
    float fp[]={blend,start,1};
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=(s.bank*256+clip))return false;
    if(clip==1 || clip==9 || clip==19 || clip==94) {
        uint32_t rate_args[]={s.actor};float rate[]={water_swim_rate(clip)};
        if(!call(MAIN+0x53a0f8,rate_args,1,rate,1,&r))return false;
    }
    /* Source28C7244 initializes20 once at action entry. 109 ->101 is
     * an in-action animation change; holding the stick never refreshes it. */
    if(clip==9 || (clip==1 && s.clip!=9))s.stop_delay=20;
    /* JP28B32B8 ordinary idle and28C7870 swim-stop entry clear604.
     * Preserve the duration/history; moving101 and sprint119 do not reset it. */
    if((clip==0 || clip==10) && water_gl_type(s.actor))gl.b_input.state=0;
    s.clip=clip;s.root_frame=start;s.plays++;event("motion");return true;
}
static bool play(unsigned clip,float blend){return play_at(clip,blend,0);}
static bool bind_bank(void) {
    uint32_t actor=s.actor,r=0;
    if(!resource) {
        uint32_t manager=read32(MAIN+0x2126a64);
        if(!manager || !scratch)return false;
        uint32_t vt=read32(manager),load=vt?read32(vt+0x30):0;
        /* Same pathname used to retain the Ruins bank into Tainted Sea.
         * Each actual content variant has its own resource-manager key. */
        const char *path=quest_is_m14()?"player\\mot\\water\\m_sw14":
            (swim_quest_id()==11582u?"player\\mot\\water\\m_sw07":"player\\mot\\water\\m_swce");
        memcpy((void*)(GB+scratch),path,strlen(path)+1);
        uint32_t args[]={manager,MAIN+0x2125210,scratch,1};
        if(!load || !call(load,args,4,NULL,0,&resource) || !resource)return false;
        if(!(read32(resource+0x50)&1)) {
            invoke(0x887660,resource,0,0,0,&r);resource=0;return false;
        }
    }
    const unsigned clips[]={7,8,13,18,0,1,2,3,4,9,10,17,19,23,16,51,52,53,54,55,56,61,62,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,94};
    for(unsigned i=quest_is_m14()?0u:4u;i<sizeof clips/sizeof clips[0];i++)if(!invoke(0xb49e54,resource,clips[i],0,0,&r) || !r)return false;
    if(water_gl_type(actor) || water_lance_type(actor))for(unsigned clip=95;clip<109;clip++)
        if(!invoke(0xb49e54,resource,clip,0,0,&r) || !r)return false;
    s.has_faint_clip=invoke(0xb49e54,resource,109,0,0,&r) && r!=0;
    unsigned free_bank=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(actor+0xf04+bank*4);
        if(value==resource){s.bank=bank;return true;}
        if(!value && !free_bank)free_bank=bank;
    }
    if(!free_bank)return false;
    if(!invoke(0x957400,actor,resource,free_bank,0,&r))return false;
    if(u32(actor+0xf04+free_bank*4)!=resource)return false;
    s.bank=free_bank;event("bound free native motion bank");return true;
}
static bool quest_hunter(uint32_t actor) {
    uint32_t manager=read32(MAIN+0x1885b58),r=0;
    bool found=manager && invoke(0x276278,manager,0,0,0,&r);
    static uint32_t previous_local=~0u;static unsigned local_count;
    if(entry_log && r!=previous_local && local_count<8) {
        previous_local=r;local_count++;
        entry_log("[WaterEntry] local lookup manager=%08x called=%u result=%08x\n",manager,found,r);
    }
    if(!found || r!=actor)return false;
    uint32_t vt=read32(actor),typefn=vt?read32(vt+0x14):0;
    uint32_t args[]={actor};
    bool called=typefn && call(typefn,args,1,NULL,0,&r),accepted=false;
    uint32_t type=called?r:0;
    if(called)for(unsigned i=0;i<16 && r;i++,r=read32(r+0x10))
        if(r==MAIN+0x1886bb8){accepted=true;break;}
    static uint32_t previous;static unsigned count;
    if(entry_log && actor!=previous && count<8) {
        previous=actor;count++;
        entry_log("[WaterEntry] local actor=%08x vtable=%08x typefn=%08x called=%u type=%08x hunter=%u\n",
            actor,vt,typefn,called,type,accepted);
    }
    return accepted;
}
static void rebind_equipped_weapon(uint32_t a) {
    (void)a;
    water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();
    water_gl_boundary_reset();water_ls_fx_stop(0);water_sns_fx_stop(0);water_db_fx_stop(0);water_lance_fx_stop(0);water_hm_fx_stop(0);water_hh_fx_stop(0);water_sa_fx_stop(0);
    memset(&gs,0,sizeof gs);memset(&gl,0,sizeof gl);memset(&ls,0,sizeof ls);memset(&sns,0,sizeof sns);memset(&db,0,sizeof db);memset(&lance,0,sizeof lance);memset(&hm,0,sizeof hm);memset(&hh,0,sizeof hh);memset(&sa,0,sizeof sa);memset(&bow,0,sizeof bow);memset(&lbg,0,sizeof lbg);
    bow_motion.bank=0;bow_motion.aim_enabled=false;bow_motion.overlay_call=false;sns_item_return_drawn=false;
    s.bank=0;s.fault=false;
    (void)bind_bank();
    water_gs_prewarm();water_gl_prewarm();water_ls_prewarm();water_sns_prewarm();water_db_prewarm();water_lance_prewarm();water_hm_prewarm();water_hh_prewarm();water_sa_prewarm();water_bow_prewarm();water_lbg_prewarm();
}
#include "five_player_coast.h"
static void init_actor(uint32_t actor) {
    forget();s.actor=actor;
    s.actor_valid=span(actor,0x3400);
    if(!s.actor_valid) {
        static unsigned rejected_count;
        if(entry_log && rejected_count++<8)entry_log("[WaterEntry] actor span rejected actor=%08x size=00003400\n",actor);
        return;
    }
    local_actor=actor;s.area=u8(actor+0x1054);s.clip=~0u;
    if(!bind_bank())event("motion bank not ready (retry at water entry)");
    water_gs_prewarm();water_gl_prewarm();water_ls_prewarm();water_sns_prewarm();water_db_prewarm();water_lance_prewarm();water_hm_prewarm();water_hh_prewarm();water_sa_prewarm();water_bow_prewarm();water_lbg_prewarm();
    five_player_coast.weapon_seeded=false;five_player_coast.position_valid=false;five_weapon_refresh(actor);
    static unsigned init_count;
    if(entry_log && init_count++<8)entry_log("[WaterEntry] actor initialized actor=%08x area=%u common_resource=%08x common_bank=%u lbg_bank=%u\n",
        actor,s.area,resource,s.bank,lbg.bank);
}
static void init_hook(Cpu *c) {
    uint32_t actor=c->r[0];original(c,MAIN+0x29b7d4);
    water_net_forget_actor(actor);water_ls_net_forget(actor);water_sns_net_forget(actor);water_db_net_forget(actor);water_lance_net_forget(actor);water_hm_net_forget(actor);water_hh_net_forget(actor);water_sa_net_forget(actor);water_bow_net_forget(actor);water_lbg_net_forget(actor);
    if(!quest_active())return;
    Cpu *old=active_cpu;active_cpu=c;
    if(quest_hunter(actor))init_actor(actor);
    active_cpu=old;
}
static void initial_water_placement_hook(Cpu *c) {
    uint32_t a=c->r[0],area=c->r[3];
    bool initial=a==s.actor && s.actor_valid && quest_active() && span(c->r[1],12) && (quest_is_a033()?(s.area==255 && area>=1 && area<=3):(area==1));
    float requested_y=initial?f32(c->r[1]+4):0;
    original(c,MAIN+0x2ae238);
    if(!initial)return;
    float placed_y=f32(a+0x44);
    /* Native placement can snap an initial airborne hunter DOWN onto the
     * seabed before the water dispatcher owns it. Preserve the SIS water
     * start; leave upward obstruction correction, camp and later arrivals
     * with the native engine. Previous-position Y must agree as well. */
    if(placed_y<requested_y) {
        putf(a+0x44,requested_y);putf(a+0x1004,requested_y);
    }
    /* Scene startup still runs a second land placement after this function.
     * Carry the source water height to the first action dispatch, where the
     * water owner can also suppress subsequent land corrections. */
    s.spawn_pending=true;s.spawn_area=area;s.spawn_y=f32(a+0x44);
    if(log_line)log_line("[WaterSwim] initial-water-placement area=%u requested_y=%.3f native_y=%.3f final_y=%.3f xyz=(%.3f,%.3f,%.3f) downward_snap_removed=%u\n",
        area,requested_y,placed_y,f32(a+0x44),f32(a+0x40),f32(a+0x44),f32(a+0x48),placed_y<requested_y);
}
/* Pinned GU282DA8 + captured quest hunter vtable1749A88:
 * 1 common, 2 locomotion, 4 jump/fall, 32 guard, 64 ordinary hurt.
 * Verified by tools/verify_hunter_action_dispatch.py, not fixture labels. */
static bool eligible_group(uint16_t group){return group==1 || group==2 || group==4;}
static void acquire_initial_water(uint32_t a) {
    if(!s.spawn_pending || u8(a+0x1054)!=s.spawn_area ||
       !eligible_group(u16(a+0x2506)) || forced(a))return;
    float late_y=f32(a+0x44);
    putf(a+0x44,s.spawn_y);putf(a+0x1004,s.spawn_y);
    s.spawn_pending=false;
    if(quest_is_m14() && s.spawn_y>TAINTED_SURFACE_Y) {
        uint32_t result=0;invoke(0x2ab670,a,4,1,0,&result);
        event("T002 above-water arrival; native fall requested");
    }
    if(log_line)log_line("[WaterSwim] initial-water-acquired area=%u late_land_y=%.3f source_y=%.3f xyz=(%.3f,%.3f,%.3f)\n",
        s.spawn_area,late_y,s.spawn_y,f32(a+0x40),f32(a+0x44),f32(a+0x48));
}
static bool enter_water_state(bool idle) {
    if(quest_is_m14() && !five_water_allowed(s.actor))return false;
    uint32_t a=s.actor,r=0;
    if(!u32(a+0xf0)) {
        static uint32_t deferred_actor;
        if(entry_log && deferred_actor!=a) {
            deferred_actor=a;
            entry_log("[WaterEntry] deferring water entry while body model is unbound actor=%08x area=%u\n",a,u8(a+0x1054));
        }
        return false;
    }
    if((!s.bank || s.bank>=16 || u32(a+0xf04+s.bank*4)!=resource) && !bind_bank())return false;
    water_gs_prewarm();water_gl_prewarm();water_ls_prewarm();water_sns_prewarm();water_db_prewarm();water_lance_prewarm();water_hm_prewarm();water_hh_prewarm();water_sa_prewarm();water_bow_prewarm();water_lbg_prewarm();
    /* Native common state entry resets phase/history/contact/motion bookkeeping.
     * Both native dispatchers are guarded before this private slot can appear. */
    float prior_y=f32(a+0x44);
    if(!invoke(0x2ab670,a,GROUP,SLOT,0,&r) || !private_action(a))return false;
    static unsigned entry_y_samples;
    if(log_line && entry_y_samples<8 && fabsf(f32(a+0x44)-prior_y)>80) {
        entry_y_samples++;
        log_line("[WaterHunterMotion] phase=state-entry before_y=%.3f after_y=%.3f floor_cache=%.3f mode=%u state=%u:%u\n",
            prior_y,f32(a+0x44),f32(a+0x10f0),u8(a+0x2505),u16(a+0x2506),u16(a+0x250a));
    }
    s.swimming=true;s.pitch=0;s.stop_delay=0;s.clip=~0u;
    s.reaction_pending=false;
    s.target_yaw=u16(a+0xfec);s.target_pitch=0;
    putf(a+0x147c,0);putf(a+5296,1);
    *(uint8_t*)(GB+a+0x2505)=2;
    put32(a+0xfe8,0);put32(a+0xff0,0);
    if(idle && !play(0,6)){water_set_fault(__FILE__,__LINE__);event("native playback failed; controller held");return false;}
    event("water entered");return true;
}
static bool complete(void) {
    float frame=f32(s.actor+0x500),end=f32(s.actor+0x504);
    return (u8(s.actor+0x4b6)&4) || (end>0 && frame>=end);
}
static bool enter_water(void){return enter_water_state(true);}
#include "water_common.h"
#define water_fx_post a033_water_fx_post
#define water_fx_resource a033_scene_resource
#include "water_dragonator.h"
#undef water_fx_resource
#undef water_fx_post
#include "water_hm_wave.h"
#include "water_bow_native.h"
#include "water_bow_motions.h"

static int16_t angle_step(int16_t current,int16_t target,unsigned step) {
    int16_t delta=(int16_t)((uint16_t)target-(uint16_t)current);
    if(abs((int)delta)<=(int)step)return target;
    return (int16_t)((uint16_t)current+(delta>0?(int)step:-(int)step));
}
/* Source28A1448 runs outside the selected action handler. Evades retain
 * the target but keep turning towards it; they do not freeze orientation. */
static void water_turn(unsigned yaw_step,unsigned pitch_step,float tick) {
    uint32_t a=s.actor;
    uint16_t yaw=(uint16_t)angle_step((int16_t)u16(a+0xfec),(int16_t)s.target_yaw,
                                     (unsigned)(yaw_step*tick*.5f));
    s.pitch=angle_step((int16_t)s.pitch,s.target_pitch,(unsigned)(pitch_step*tick*.5f));
    put32(a+0xfec,yaw);put32(a+0x14a0,yaw);
    put32(a+0xfe8,(uint16_t)(int16_t)s.pitch);put32(a+0xff0,0);
}
#include "water_evade.h"
/* JP v96 286C130: rotate unit forward by stick-relative yaw, then camera
 * pitch, then extract pitch (205D76C -> 205D680 -> 205D208). A sideways
 * stick has zero vertical component; a backward stick reverses it. This is
 * the camera contribution, before the separate source 28C7110 adjustment. */
static float camera_swim_pitch(float camera_pitch,uint16_t stick_angle) {
    float yaw=(int16_t)(stick_angle-0x4000)*(2*PI/65536);
    float pitch=camera_pitch*(2*PI/65536);
    float x=sinf(yaw),z=cosf(yaw)*cosf(pitch),minus_y=cosf(yaw)*sinf(pitch);
    return atan2f(minus_y,sqrtf(x*x+z*z))*65536/(2*PI);
}
static float camera_swim_yaw(float camera_pitch,uint16_t stick_angle) {
    float yaw=(int16_t)(stick_angle-0x4000)*(2*PI/65536);
    float pitch=camera_pitch*(2*PI/65536);
    return atan2f(sinf(yaw),cosf(yaw)*cosf(pitch))*65536/(2*PI);
}
static float root_at(RootCurve curve,float frame) {
    frame=fminf(fmaxf(frame,0),curve.count-1);
    unsigned i=(unsigned)frame;
    return i+1<curve.count?curve.z[i]+(curve.z[i+1]-curve.z[i])*(frame-i):curve.z[i];
}
static float root_interval(unsigned clip,float previous,float current) {
    RootCurve curve=root_curve(clip);
    if(!curve.count || !isfinite(previous) || !isfinite(current))return 0;
    float delta=root_at(curve,current)-root_at(curve,previous);
    if(curve.loop && current<previous)delta+=curve.z[curve.count-1]-curve.z[0];
    return delta;
}
static bool water_swim_target(bool moving,bool focused,bool up,bool down) {
    uint32_t a=s.actor;
    uint16_t target_yaw=u16(a+0xfec);float target_pitch=0;
    /* Native camera input remains authoritative. Additional vertical controls
     * use GU D-pad up/down in the NRO, PageUp/Down in the legacy PC module.
     * The original Wii U physical mapping of tokens 2B/2C is not claimed. */
    uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;
    if(moving && camera && span(camera+64,48)) {
        float dx=f32(camera+96)-f32(camera+64),dy=f32(camera+100)-f32(camera+68);
        float dz=f32(camera+104)-f32(camera+72);
        float camera_pitch=-atan2f(dy,sqrtf(dx*dx+dz*dz))*65536/(2*PI);
        /* 3U uses the live view. GU's land helper can retain the heading from
         * the start of a held stick, preventing steering while moving. */
        target_yaw=(uint16_t)(int)lroundf(atan2f(dx,dz)*65536/(2*PI)+
            camera_swim_yaw(camera_pitch,u16(a+0x140c)));
        target_pitch=camera_swim_pitch(camera_pitch,u16(a+0x140c));
    }
    if(up!=down){target_pitch=up?-0x3e94:0x3e94;moving=true;}
    if(target_pitch>0x3e94)target_pitch=0x3e94;
    if(target_pitch<-0x3e93)target_pitch=-0x3e93;
    (void)focused;
    if(f32(a+0x44)>=(quest_is_a033()?0.0f:(TAINTED_SURFACE_Y-30.0f)) && target_pitch<0)target_pitch=0;
    s.target_yaw=target_yaw;s.target_pitch=(int16_t)target_pitch;
    return moving;
}
static WaterGlStick water_weapon_raw_stick(void) {
    /* GU3DE258 uses this selected device before its lossy /256 conversion. */
    uint32_t manager=read32(MAIN+0x2126888);
    if(!manager)return (WaterGlStick){0};
    uint32_t controller=manager+u32(manager+0x6b60)*0xb50;
    return water_gl_stick((int32_t)u32(controller+0x208),(int32_t)u32(controller+0x20c));
}
static WaterGlRequestAngles water_weapon_camera_angles(void) {
    WaterGlRequestAngles out={0};
    uint32_t cm=read32(MAIN+0x2126504),camera=cm?read32(cm+84):0;
    if(camera && span(camera+64,48)) {
        float dx=f32(camera+96)-f32(camera+64),dz=f32(camera+104)-f32(camera+72);
        float dy=f32(camera+100)-f32(camera+68);
        out.yaw=(uint16_t)(int)(.5f+atan2f(dx,dz)*65536/(2*PI));
        out.pitch=(int16_t)(int)(.5f-atan2f(dy,sqrtf(dx*dx+dz*dz))*65536/(2*PI));
    }
    return out;
}
static void water_weapon_draw_guard_target(WaterGlStick stick,uint16_t camera_yaw) {
    /* Source289F130..16C group5:6/12 calls286C0E4 at nonzero movement. No body
     * snap: the existing water turn still advances towards this target. */
    WaterGlRequestAngles out=water_gl_request_angles(0x80,true,stick.magnitude,
        stick.angle,false,camera_yaw,s.target_yaw,s.target_pitch);
    s.target_yaw=out.yaw;s.target_pitch=out.pitch;
}
static bool water_weapon_sheathed_attack_state(void) {
    /* JP owners: idle0:22 has610=0, stop1:8 has40; swim1:7 and
     * sprint1:9 setC0. extra3/24 test180, extra37 tests its absence.
     * Use the current owner, not today's stick or a constantC0 fixture. */
    return s.clip==1 || s.clip==9 || s.clip==19 || s.clip==94;
}
static bool water_weapon_request_stun(void) {
    /* Shared/sheathed and GS/GL idle tables: JP6:35 ->28AC378(mode1).
     * Native admission still owns its status/equipment/effect bookkeeping. */
    uint32_t result=0;
    if(!invoke(0x2ab670,s.actor,64,26,0,&result))return false;
    water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();s.reaction_pending=true;
    stop_water_velocity();return true;
}
static void tainted_shore_tick(uint32_t,float);
static void tainted_water_height(uint32_t);
#include "water_gs_runtime.h"
#include "water_gl_runtime.h"
#include "water_ls_runtime.h"
#include "water_sns_runtime.h"
#include "water_db_runtime.h"
#define WATER_HH_SONG_PRESENT(c,a,e) water_hh_song_presentation(c,a,e)
#include "water_hh_runtime.h"
#include "water_lance_runtime.h"
#include "water_hm_runtime.h"
#include "water_sa_runtime.h"
#include "water_lbg_runtime.h"
#include "water_lbg_direction_runtime.h"
#include "water_hbg_guard.h"
#include "water_guard_recovery.h"
#include "water_lance_guard.h"
#include "water_sns_guard.h"
#include "water_hurt_recovery.h"
#include "water_ls_net.h"
#include "water_hm_net.h"
#include "water_lance_net.h"
#include "water_sa_net.h"
#include "water_sns_net.h"
#include "water_ls_audio.h"
#include "water_hm_audio.h"
#include "water_bow_audio.h"
#include "water_lance_audio.h"
#include "water_sa_audio.h"
#include "water_sns_audio.h"
#include "water_ls_effects.h"
#include "water_sns_effects.h"
#include "water_db_net.h"
#include "water_hh_net.h"
#include "water_lbg_net.h"
#include "water_hh_audio.h"
#include "water_hh_effects.h"
#include "water_db_damage.h"
#include "water_sa_attack.h"
#include "water_sa_sharpness.h"
#include "water_sa_damage.h"
#include "water_sa_shell.h"
#include "water_sa_effects.h"
#include "water_sa_source_models.h"
#include "water_sa_parts.h"
#include "water_hbg_parts.h"
static bool five_facility_camera_active(void);
#include "water_hbg_hud.h"
#include "water_bow_equipment.h"
#include "water_bow_volley.h"
#include "water_bow_effects.h"
#include "water_bow_runtime.h"
#include "water_bow_net.h"
#include "water_bow_string.h"
#include "water_bow_host_state.h"
#include "water_lbg_host_state.h"
#include "water_bow_guide.h"
#include "water_bow_arc_guide.h"
#include "water_db_audio.h"
#include "water_lbg_audio.h"
#include "water_db_effects.h"
#include "water_lance_effects.h"
#include "water_hm_effects.h"
#include "water_giant_camera.h"
static bool water_escape_available(void) {
    /* GU671AC traverses sEnemy's ten native slots and calls C78E8:
     * active, alert, visible to this hunter, same area, facing away.
     * Reuse that whole predicate instead of a second monster registry. */
    uint32_t manager=read32(MAIN+0x1851fe0),r=0;
    return manager && invoke(0x671ac,manager,s.actor,0,0,&r) && r!=0;
}
static void swim_tick(void) {
    uint32_t a=s.actor,r=0;
    float tick=f32(a+0x1c);
    if(!(tick>0) || !isfinite(tick))return;
    water_giant_camera_tick(tick);
    if(quest_is_a033() && dragon_lever_tick())return;
    if(quest_is_m14() && s.shore_clip){tainted_shore_tick(a,tick);return;}
    if(begin_water_carve())return;
    if(water_gs_tick(tick) || water_gl_tick(tick) || water_ls_tick(tick) || water_sns_tick(tick) || water_db_tick(tick) || water_lance_tick(tick) || water_hm_tick(tick) || water_hh_tick(tick) || water_sa_tick(tick) || water_bow_tick(tick) || water_lbg_tick(tick))return;
    if(s.evading){water_evade_tick(tick);return;}
    if(begin_water_item())return;
#ifdef MHGU_GUEST_NRO
    /* GU 2A79CC publishes sPad held into uPlayer+13F4. Native menu and
     * input-admission fields gate these additional vertical controls. */
    bool focused=true;
    bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
    bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    bool focused=foreground==GetCurrentProcessId();
    bool up=focused && (GetAsyncKeyState(VK_PRIOR)&0x8000);
    bool down=focused && (GetAsyncKeyState(VK_NEXT)&0x8000);
#endif
    /* Source289CC00 evaluates B before the swimming handler updates its
     * target. Row flags80 do not request the4000 input-heading override. */
    if(!water_gl_type(a) && begin_water_evade(up,down)) {
        if(s.evading)water_turn(0x71c,0x71c,tick);
        return;
    }
    bool moving=invoke(0x27e608,a,0,0,0,&r) && r!=0;
    moving=water_swim_target(moving,focused,up,down);
    water_turn(0x444,0x16c,tick);
    uint16_t yaw=u16(a+0xfec);
    /* GU's own run-button query, including the user's shoulder configuration.
     * Stamina/skills/recovery stay with the native running helpers. */
    bool run=invoke(0x285e2c,a,0,0,0,&r) && r==1;
    if(!run)s.sprint_exhausted=false;
    if(f32(a+0x13e0)<=0)s.sprint_exhausted=true;
    bool sprint=moving && run && !s.sprint_exhausted;
    bool escape=sprint && water_escape_available();
    /* Source REC90/REC98 countdown consumes actor1C*.5, like the motion
     * clock. Keeping40 while subtracting full GU ticks halved the hold. */
    s.sprint_hold=fmaxf(0,s.sprint_hold-tick*.5f);
    if(s.clip==9 || s.clip==1)s.stop_delay=fmaxf(0,s.stop_delay-tick*.5f);
    if(sprint) {
        unsigned clip=escape?94:19;
        if(s.clip!=clip) {
            /* Source119 ->115 doubles the playhead;115 ->119 halves it.
             * Both truncate to an integer before installing the next clip. */
            float frame=f32(a+0x500);
            float start=escape && s.clip==19?fminf(floorf(frame*2),130):
                !escape && s.clip==94?floorf(frame*.5f):0;
            if(!play_at(clip,4,start))water_set_fault(__FILE__,__LINE__);
            if(escape) {
                event("source115 escape swim; native threat predicate");
            }
            s.sprint_hold=40;
        }
    } else if((s.clip==19 || s.clip==94) && (s.sprint_hold<=0 || s.sprint_exhausted || s.clip==94)) {
        if(!play(moving?1:10,6))water_set_fault(__FILE__,__LINE__);
    } else if(moving && s.clip!=19 && s.clip!=94) {
        if(s.clip==0 || s.clip==10 || s.clip==18){if(!play(9,4))water_set_fault(__FILE__,__LINE__);}
        else if(s.clip==9 && complete()){if(!play(1,10))water_set_fault(__FILE__,__LINE__);}
    } else if(s.clip==9 || s.clip==1) {
        if(s.stop_delay<=0 && !play(10,4))water_set_fault(__FILE__,__LINE__);
    } else if(s.clip==10 && complete() && !play(0,4))water_set_fault(__FILE__,__LINE__);
    if(s.clip==18) {
        TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
        if((!isfinite(q.water) || fabsf(f32(a+0x44)-q.water)>50) && !play(0,4))water_set_fault(__FILE__,__LINE__);
    }
    if(s.clip==19 || s.clip==94) {
        /* Source286648C multiplies continuous cost by actor1C*.5.
         * GU2A3E50 uses full actor1C, so halve the cost at this boundary. */
        uint32_t stamina_args[]={a,0};float cost[]={-.5f};
        if(s.clip==94) {
            /* Original28C89B0 drains6, skill20 drains10. */
            bool extra=invoke(0x2864c4,a,20,0,0,&r) && r;
            cost[0]=extra?-5:-3;
        }
        if(!invoke(0x2a25a8,a,1,0,0,&r))water_set_fault(__FILE__,__LINE__);
        else s.running_owned=true;
        if(!call(MAIN+0x2a5ce4,stamina_args,2,cost,1,&r))water_set_fault(__FILE__,__LINE__);
        putf(a+10092,fmaxf(f32(a+10092),fmaxf(tick,2)+1));
    } else if(!release_running())water_set_fault(__FILE__,__LINE__);
    /* Source 28C75A8: sheathed additive speed10 (3 belongs to a drawn-weapon
     * branch). Sprint 28C7FB0 adds2 plus clip119's root curve. The actual GU
     * playhead drives the predecoded curve; no independent animation clock. */
    bool travelling=s.clip==9 || s.clip==1 || s.clip==19 || s.clip==94;
    float pitch=s.pitch*(2*PI/65536),heading=yaw*(2*PI/65536);
    float frame=f32(a+0x500);
    float root=root_interval(s.clip,s.root_frame,frame);s.root_frame=frame;
    float speed=(travelling?(s.clip==94?0:s.clip==19?2:10):0)+root/(tick*.5f);
    putf(a+0x1010,sinf(heading)*cosf(pitch)*speed);
    putf(a+0x1014,-sinf(pitch)*speed);putf(a+0x1018,cosf(heading)*cosf(pitch)*speed);
    /* The independent +28 callback adds this native land displacement again
     * (29C638..664). Water integration owns movement; forced reactions have
     * already left this path and continue using their native displacement. */
    /* 0x1040..0x1048 (+0x1050) is sHitPush 3D monster push displacement;
     * preserved for 0x29c5fc..0x29c664 -> sphere_hook (0x2e7aa0) clamping. */
    uint32_t args[]={a};float fp[]={tick*.5f};
    if(!call(MAIN+0x280428,args,1,fp,1,&r))water_set_fault(__FILE__,__LINE__);

    if(quest_is_a033() && f32(a+0x44)>0)putf(a+0x44,0);
}
#include "tainted_shore.h"
#include "tainted_facilities.h"
static bool five_facility_camera_active(void){return quest_is_a033()?(dragon.camera!=0):(facility_camera.active!=0);}
static void dispatch_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(water_room_remote(a)){
        if(water_room_remote(a) && private_action(a))put32(a+0x2500,u32(a+0x2500)&~1u);
        c->r[0]=0;return;
    }
    if(a!=s.actor || !s.actor_valid){original(c,MAIN+0x282da8);return;}
    if(quest_is_m14())five_coast_resolve(a);
    if(quest_is_m14() && u8(a+0x1054)==1 && !five_water_allowed(a) && !s.swimming && !private_action(a)){original(c,MAIN+0x282da8);return;}
    if(entry_log) {
        uint32_t values[]={a,u8(a+0x1054),u16(a+0x2506),u16(a+0x250a),
            forced(a),s.swimming,s.fault,s.bank};
        static uint32_t previous[8];static unsigned count;
        if(count<16 && (!count || memcmp(previous,values,sizeof values))) {
            memcpy(previous,values,sizeof values);count++;
            entry_log("[WaterEntry] dispatch actor=%08x area=%u action=%u:%u forced=%u swim=%u fault=%u common_bank=%u y=%.2f\n",
                a,values[1],values[2],values[3],values[4],values[5],values[6],values[7],f32(a+0x44));
        }
    }
    acquire_initial_water(a);
    water_gl_heat_sync();
    if(forced(a)) {
        s.shore_clip=0;
        bool was_water=s.swimming || s.reaction_pending;
        s.hurt_active=false;s.faint_active=false;
        water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();
        cancel_water_evade();
        s.native_item=false;s.native_carve=false;s.mapped_motion=0;sns_item_return_drawn=false;
        if(!release_running())water_set_fault(__FILE__,__LINE__);
        if(s.swimming){s.swimming=false;s.pitch=0;put32(a+0xfe8,0);orientation(a,0);event("native forced action owns hunter");}
        s.reaction_pending=was_water;
        original(c,MAIN+0x282da8);return;
    }
    unsigned area=u8(a+0x1054);
    if(area!=s.area){
        s.shore_clip=0;s.shore_airborne=false;
        water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();
        cancel_water_evade();
        bool interrupted_item=s.native_item;
        s.native_item=false;s.native_carve=false;s.mapped_motion=0;sns_item_return_drawn=false;
        if(!release_running())water_set_fault(__FILE__,__LINE__);
        s.area=area;s.swimming=false;s.reaction_pending=false;s.hurt_active=false;s.faint_active=false;s.pitch=0;orientation(a,0);
        if(area==0)*(uint8_t*)(GB+a+0x2505)=0;
        if(interrupted_item && water_item_action(a)) {
            uint32_t r=0;invoke(0x2ab670,a,1,0,0,&r);
            stop_water_velocity();
            if(area==0)*(uint8_t*)(GB+a+0x2505)=0;
        }
        /* Native scene changes usually reset the action. Handle a surviving
         * private action explicitly, especially the return to dry camp. */
        if(private_action(a)) {
            uint32_t r=0;
            if(area==0){
                *(uint8_t*)(GB+a+0x2505)=0;
                if(u8(a+0x2749)&1) {
                    /* Existing native idle chooser retains GU's equipment
                     * and land-style decision. Water playback is no longer owned. */
                    uint32_t args[]={a,0,4,0,0};
                    if(!call(MAIN+0x2b6e94,args,5,NULL,0,&r))water_set_fault(__FILE__,__LINE__);
                } else if(!invoke(0x2ab670,a,1,0,0,&r))water_set_fault(__FILE__,__LINE__);
                put32(a+0xfe8,0);
                for(unsigned i=0;i<3;i++)putf(a+0x1010+4*i,0);
            }
            else if(quest_is_a033()?(area<4):tainted_submerged(a))enter_water();
            else {*(uint8_t*)(GB+a+0x2505)=0;uint32_t unused=0;invoke(0x2ab670,a,1,0,0,&unused);}
        }
        event("native area changed");
    }
    /* The area byte changes before native landing is necessarily complete.
     * Retain land/floor ownership across a transient zero position. The camp
     * source water-surface probe is at Y50; a positive dry landing releases
     * this handoff, and the next ordinary jump can enter water as before. */
    if(s.camp_return_pending) {
        float y=f32(a+0x44);
        if(area==0 && isfinite(y) && (!quest_is_a033() || y>50) && eligible_group(u16(a+0x2506))) {
            s.camp_return_pending=false;
            *(uint8_t*)(GB+a+0x2505)=0;
            event("farcaster dry camp landing; native land control");
        }
        original(c,MAIN+0x282da8);return;
    }
    bool alive=(int16_t)u16(a+0x13d6)>0;
    if(hm.public_active) {
        if(water_ls_public_owner()){original(c,MAIN+0x282da8);return;}
        hm.public_active=false;
    }
    if(sns.public_active) {
        if(water_ls_public_owner()){original(c,MAIN+0x282da8);return;}
        sns.public_active=false;
    }
    if(ls.public_active || db.public_active || hh.public_active) {
        if((ls.public_active && water_ls_public_owner()) || (db.public_active && water_db_public_owner()) || (hh.public_active && water_hh_public_owner())) {
            original(c,MAIN+0x282da8);return;
        }
        ls.public_active=false;db.public_active=false;hh.public_active=false;
    }
    if(lance.public_active) {
        if(alive && water_gl_public_owner()){original(c,MAIN+0x282da8);return;}
        lance.public_active=false;
    }
    if(sa.public_active) {
        if(alive && water_ls_public_owner()){original(c,MAIN+0x282da8);return;}
        sa.public_active=false;
    }
    if(bow.public_active) {
        if(alive && water_gl_public_owner()){original(c,MAIN+0x282da8);return;}
        bow.public_active=false;
    }
    if(u16(a+0x2506)>=32)s.shore_clip=0;
    if(dispatch_water_faint(c))return;
    if(s.faint_active)s.faint_active=false;
    if(alive && dispatch_water_stun(c))return;
    if(dispatch_water_hurt(c))return;
    if(s.hurt_active)s.hurt_active=false; /* native status/guard/cart preempted it */
    if(alive && (dispatch_water_guard(c) || dispatch_water_gl_guard(c) || dispatch_water_sns_guard(c) || dispatch_water_lance_guard(c) || dispatch_water_hbg_guard(c)))return;
    unsigned group=u16(a+0x2506);
    if(gl.public_active) {
        if(alive && water_gl_public_owner()) {
            original(c,MAIN+0x282da8);return;
        }
        /* A normal owner resumes swimming; damage, cart, area and forced
         * transitions retain their existing higher-priority paths. */
        gl.public_active=false;
    }
    /* Incoming damage, unhandled guard/status and cart/death outrank every
     * private action, even without the generic forced bit. Never turn these
     * into idle or resume because of an arbitrary timeout. */
    if(!alive || group==32 || group==64 || group==128 || group==256 || group==512) {
        if(s.swimming || s.reaction_pending || water_gs_active() || (water_gl_active() || water_ls_active() || water_sns_active() || water_db_active() || (water_lance_active() || water_hm_active() || water_hh_active() || water_sa_active() || water_bow_active() || water_lbg_active()))) {
            water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();cancel_water_evade();
            s.native_item=false;s.native_carve=false;s.mapped_motion=0;sns_item_return_drawn=false;
            if(!release_running())water_set_fault(__FILE__,__LINE__);
            s.swimming=false;s.reaction_pending=false;
            if(log_line && reaction_samples++<24)
                log_line("[WaterHurt] native fallback group=%u slot=%u phase=%u mode=%u type=%u power=%u hp=%d forced=%u; water animation not mapped\n",
                    group,u16(a+0x250a),u8(a+5),u8(a+0x2505),u8(a+0x3216),u8(a+0x3217),
                    (int16_t)u16(a+0x13d6),forced(a));
            event("native reaction retained; no private idle takeover");
        }
        original(c,MAIN+0x282da8);return;
    }
    if(quest_is_m14() && alive && owned(a) && (facility.lever || !s.dispatched)){
        bool handled=s.dispatched?facility.lever:facility_lever_tick();
        if(handled){
            put32(a+0x2500,u32(a+0x2500)&~1u);
            s.dispatched=true;c->r[0]=0;return;
        }
    }
    if(!s.native_carve && alive && s.swimming && !s.fault && !forced(a) && !s.shore_clip &&
       area==s.area && group==1 && (u16(a+0x250a)==83 || u16(a+0x250a)==84)) {
        if(!release_running()){water_set_fault(__FILE__,__LINE__);original(c,MAIN+0x282da8);return;}
        s.native_carve=true;s.mapped_motion=0;s.pitch=0;
        stop_water_velocity();orientation(a,0);
    }
    if(s.native_carve && s.swimming && !s.fault) {
        put32(a+0x2500,u32(a+0x2500)&~1u);
        if(!s.dispatched){s.dispatched=true;dispatch_water_carve(c);}
        else c->r[0]=0;
        return;
    }
    if(s.native_item && s.swimming && !s.fault) {
        /* The native main can redispatch immediately after a state request.
         * A deferred second dispatch must acknowledge that request, otherwise
         * its changed-bit loop cannot terminate. Execute each handler once. */
        put32(a+0x2500,u32(a+0x2500)&~1u);
        if(!s.dispatched){s.dispatched=true;dispatch_water_item(c);}
        else c->r[0]=0;
        return;
    }
    if(gs.native_guard_reaction || gl.native_guard_reaction || sns.native_guard_reaction || lance.native_guard_reaction || lbg.native_guard_reaction) {
        /* A native interruption already changed the action; don't replay a
         * completed guard or synthesize a new one on top of it. */
        water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();s.swimming=false;s.reaction_pending=false;
    }
    if(s.swimming && !private_action(a)){
        /* A land style must not replace an active water evade. Forced damage,
         * scene changes and items have their separate ownership paths above. */
        if((s.evading || water_gs_active() || (water_gl_active() || water_ls_active() || water_sns_active() || water_db_active() || (water_lance_active() || water_hm_active() || water_hh_active() || water_sa_active() || water_bow_active() || water_lbg_active()))) && !s.fault) {
            uint32_t r=0;
            if(!invoke(0x2ab670,a,GROUP,SLOT,0,&r) || !private_action(a)) {
                cancel_water_evade();water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_sa_cancel();water_bow_cancel();water_lbg_cancel();water_set_fault(__FILE__,__LINE__);
            }
        }
    }
    if(s.swimming && !private_action(a)){
        if(!release_running())water_set_fault(__FILE__,__LINE__);
        s.swimming=false;event("native action took ownership");
    }
    if(quest_is_a033()){
        if(!s.swimming && area<4 && (area!=0 || f32(a+0x44)<=0) && eligible_group(u16(a+0x2506)))enter_water();
    } else {
        if(!s.swimming && eligible_group(u16(a+0x2506)))tainted_land_mode(a);
    if(!s.swimming && tainted_submerged(a) &&
       eligible_group(u16(a+0x2506))) {
        unsigned clip=s.shore_airborne?13:7;
        TaintedGround q=tainted_ground(f32(a+0x40),f32(a+0x44),f32(a+0x48));
        if(log_line && s.shore_events++<24)log_line("[TaintedShore] entry source-land=%.3f seabed=%.3f water=%.3f anchorY=%.3f native-state=%u:%u clip=%u\n",q.land,q.bed,q.water,f32(a+0x44),u16(a+0x2506),u16(a+0x250a),clip);
        /* JP96 28A2B38 starts a real airborne entry at the water plane.
         * A walk off the low shore remains source mode0 and requests107,
         * even when GU has already requested its generic4:0 fall. */
        if(clip==13)putf(a+0x44,q.water);
        if(enter_water_state(false)){
            stop_water_velocity();orientation(a,0);
            s.shore_clip=clip;s.shore_airborne=false;
            if(!play(clip,clip==13?2:4))water_set_fault(__FILE__,__LINE__);
        }
    }
    if(s.swimming && private_action(a) && (!water_gs_active() || gs.mode==GS_IDLE) && !water_gl_active() && !water_ls_active() && !water_sns_active() && !water_db_active() && !water_lance_active() && !water_hm_active() && !water_hh_active() && !water_sa_active() && !water_bow_active() && !water_lbg_active() && !s.evading)tainted_exit_water(a);
    }
    if(s.swimming || private_action(a)) {
        put32(a+0x2500,u32(a+0x2500)&~1u);
        if(!s.dispatched && !s.fault){s.dispatched=true;swim_tick();}
        c->r[0]=0;return;
    }
    original(c,MAIN+0x282da8);
}
static void weapon_hook(Cpu *c) {
    if(water_room_remote(c->r[0])){c->r[0]=0;return;}
    if(c->r[0]==s.actor && s.actor_valid &&
       (private_action(c->r[0]) || s.native_item || s.native_carve)){c->r[0]=0;return;}
    original(c,MAIN+0x2b8178);
}
/* Source212A22C: resistance10 lowers strong to weak, resistance20 prevents
 * both; GU176774/179484 instead read15/25. Use the native collision builders
 * with source thresholds only during this hunter's water/thunder contact.
 * Numeric received codes stay native: weak1/strong41, NOT source31/51. */
static void blight_contact(Cpu *c,uint32_t entry) {
    uint32_t a=c->r[2],hit=c->r[1];
    if(!owned(a) || s.area<1 || s.area>3 || u8(a+0x1054)!=s.area) {
        original(c,MAIN+entry);return;
    }
    unsigned element=u32(hit+64)&0xd4u;
    if(element!=0x10 && element!=0x40) {original(c,MAIN+entry);return;}
    uint32_t lower=MAIN+0x1628458,upper=MAIN+0x162845c;
    uint32_t old_lower=u32(lower),old_upper=u32(upper);
    put32(lower,10);put32(upper,20);
    original(c,MAIN+entry);
    put32(lower,old_lower);put32(upper,old_upper);
}
static void blight_contact_first_hook(Cpu *c){blight_contact(c,0x175ff4);}
static void blight_contact_second_hook(Cpu *c){blight_contact(c,0x178b00);}
static void blight_admission_hook(Cpu *c) {
    uint32_t a=c->r[0];
    int incoming=(int16_t)u16(a+0x323a);
    if(!owned(a) || s.area<1 || s.area>3 || u8(a+0x1054)!=s.area) {
        original(c,MAIN+0x2f331c);return;
    }
    int thunder=(int16_t)u16(a+0x323c);
    blight_admissions++;
    unsigned before=u32(a+0x2850)&0x3ffu;
    /* 2F331C never reads water timer28F4, only writes it after admission.
     * A synchronous write marker distinguishes a real refresh from immune
     * or blocked hits, including an already-full3600 timer. Restore on skip.
     * Capture incoming BEFORE native promotion of a weak hit on strong blight:
     * source retains strong state but refreshes it with the weak900 clock. */
    float previous=f32(a+0x28f4);
    bool weak_water=incoming>=1 && incoming<=40;
    if(weak_water)putf(a+0x28f4,-1);
    original(c,MAIN+0x2f331c);
    bool admitted=weak_water && f32(a+0x28f4)>=0;
    if(weak_water)putf(a+0x28f4,admitted?1800:previous);
    static unsigned refreshes;
    if(admitted && log_line && refreshes++<16)
        log_line("[WaterBlight] source weak-water refresh received=%d strength=%u timer=1800 source=900 native_clock=60\n",
            incoming,(u32(a+0x2850)>>2)&3);
    /* Capture the actual admission gates on elemental contacts. The old hit
     * log showed the payload but could not distinguish an immune hunter from
     * an admission call that never ran. No second status application. */
    static unsigned elemental_samples;
    if(log_line && elemental_samples<16 && (incoming>0 || thunder>0)) {
        elemental_samples++;
        uint32_t eq=read32(a+0x13c4),skills=eq?read32(eq+0x18c):0;
        unsigned skill60=skills?(read32(skills+0x3dc+4)&(1u<<28))!=0:0;
        unsigned skill185=skills?(read32(skills+0x3dc+20)&(1u<<25))!=0:0;
        log_line("[WaterBlight] admission=%u received=(%d,%d) state=%03x->%03x timers=(%.1f,%.1f) skill60=%u skill185=%u flags13cc=%08x flags2840=%08x flags2844=%08x flags2858=%08x thunder_immunity=%u hp=%d\n",
            blight_admissions,incoming,thunder,before,u32(a+0x2850)&0x3ffu,
            f32(a+0x28f4),f32(a+0x28f8),skill60,skill185,u32(a+0x13cc),
            u32(a+0x2840),u32(a+0x2844),u32(a+0x2858),u8(a+0x29ee),
            (int16_t)u16(a+0x13d6));
    }
}
static void incoming_hook(Cpu *c) {
    uint32_t a=c->r[0];
    bool water=owned(a) && s.area>=1 && s.area<=3 && u8(a+0x1054)==s.area &&
        u8(a+0x2505)==2;
    if(!water){original(c,MAIN+0x2ee508);return;}
    /* GU2F1C60 interprets mode2 as airborne. This is only the synchronous
     * native incoming adjudication context: HP, guard, skills and statuses
     * still execute once in2EE508. Never change the land function globally.
     * The subsequent ordinary group64 request receives its source water owner. */
    int hp_before=(int16_t)u16(a+0x13d6);
    unsigned type=u8(a+0x3216),power=u8(a+0x3217);
    unsigned guard=u32(a+0x2510)&0x10,contact_flags=u16(a+0x3214);
    unsigned hit_yaw=u16(a+0x3218),guard_yaw=u16(a+0x14a0),body_yaw=u16(a+0xfec);
    unsigned blight_before=u32(a+0x2850)&0x3ffu;
    int water_incoming=(int16_t)u16(a+0x323a),thunder_incoming=(int16_t)u16(a+0x323c);
    unsigned group_before=u16(a+0x2506),slot_before=u16(a+0x250a);
    unsigned admission_before=blight_admissions;
    *(uint8_t*)(GB+a+0x2505)=0;
    original(c,MAIN+0x2ee508);
    if(s.actor==a && s.actor_valid && u8(a+0x1054)==s.area && u8(a+0x2505)==0) {
        unsigned ng=u16(a+0x2506),ns=u16(a+0x250a);
        bool keep_water=((int16_t)u16(a+0x13d6)>0 && ng!=128 && ng!=256 && ng!=512) ||
            ng==256 || (ng==64 && water_hurt_source(ns)!=~0u);
        if(keep_water)*(uint8_t*)(GB+a+0x2505)=2;
    }
    if(log_line && incoming_samples<64 && (hp_before!=(int16_t)u16(a+0x13d6) ||
       group_before!=u16(a+0x2506) || slot_before!=u16(a+0x250a) ||
       blight_before!=(u32(a+0x2850)&0x3ffu) || type==18 || type==19 || type==36)) {
        incoming_samples++;
        log_line("[WaterHit] incoming=%u type=%u power=%u hp=%d->%d request=%u:%u phase=%u mode=%u native-result=%u invul=%.2f xyz=(%.1f,%.1f,%.1f) guard=%u contact_flags=%04x hit_yaw=%u guard_yaw=%u body_yaw=%u guard_delta_deg=%.2f blight=%03x->%03x received_water=%d received_thunder=%d timers=(%.1f,%.1f) admission_calls=%u\n",
            incoming_samples,type,power,hp_before,(int16_t)u16(a+0x13d6),
            u16(a+0x2506),u16(a+0x250a),u8(a+5),u8(a+0x2505),c->r[0],f32(a+0x2b40),
            f32(a+0x40),f32(a+0x44),f32(a+0x48),guard!=0,contact_flags,hit_yaw,guard_yaw,body_yaw,
            (int16_t)(guard_yaw-hit_yaw)*(360.f/65536.f),
            blight_before,u32(a+0x2850)&0x3ffu,water_incoming,thunder_incoming,f32(a+0x28f4),f32(a+0x28f8),
            blight_admissions-admission_before);
    }
}
#include "mixed_water_motion.h"
#include "water_motion_handoff.h"
static void main_hook(Cpu *c) {
    uint32_t a=c->r[0];Cpu *old=active_cpu;active_cpu=c;
    entry_quest_snapshot();
    if(!quest_active()) {
        if(dragon.manager || dragon.camera)dragon_reset();
        five_player_coast.ready=false;five_player_coast.position_valid=false;five_player_coast.weapon_seeded=false;
        facility_camera_end("quest ended");
        forget();original(c,MAIN+0x29b8e8);active_cpu=old;return;
    }
    if(a!=local_actor && quest_hunter(a))init_actor(a);
    bool local=a==s.actor && s.actor_valid;
    if(!local)water_net_remote_tick(a);
    if(local){water_gl_heat_sync();water_gl_boundary_tick(a);s.dispatched=false;s.hurt_position_ready=false;QueryPerformanceCounter(&s.begun);if(quest_is_a033())water_motion_frame_begin(a); else {if(quest_is_m14())five_coast_begin(a);mixed_water_frame_begin(a);}}
    if(local){if(quest_is_a033())dragon_clock(f32(a+0x1c)); else facility_clock(f32(a+0x1c));}
    /* Native DB11C132C sets this gate while demonized. Our water presentation
     * replaces that consumer; retain its stamina semantics across29CEC4's
     * clock and regeneration pass. Otherwise idle recovery offsets the source
     * drain. Bracket only this update and preserve an existing run owner. */
    bool db_stamina_gate=local && water_db_scope(a) && (water_db_modes(a)&1) && !(u8(a+0x2749)&2);
    bool bow_stamina_gate=local && owned(a) && water_bow_type(a) && water_bow_active() && bow.stamina_pause;
    uint32_t db_stamina_result=0;
    if(db_stamina_gate || bow_stamina_gate)invoke(0x2a25a8,a,1,0,0,&db_stamina_result);
    water_sa_source_models_tick(a);
    original(c,MAIN+0x29b8e8);
    if(local)if(quest_is_m14())five_coast_resolve(a);
    water_sa_source_models_tick(a);water_sa_parts_tick(a);
    if(local){water_bow_guide_tick(a,f32(a+0x1c));water_bow_arc_guide_tick(a);}
    if(db_stamina_gate || bow_stamina_gate)invoke(0x2a25f0,a,1,0,0,&db_stamina_result);
    if(local){if(water_lbg_type(a))water_lbg_net_tick();else if(water_bow_type(a))water_bow_net_tick();else if(water_hh_type(a))water_hh_net_tick();else if(water_hm_type(a))water_hm_net_tick();else if(water_sa_type(a))water_sa_net_tick();else if(water_lance_type(a))water_lance_net_tick();else if(water_db_type(a))water_db_net_tick();else if(water_sns_type(a))water_sns_net_tick();else if(water_ls_type(a))water_ls_net_tick();else water_net_tick();}
    if(!local){water_lbg_net_peer_tick(a);water_bow_net_peer_tick(a);water_ls_net_peer_tick(a);water_sns_net_peer_tick(a);water_db_net_peer_tick(a);water_lance_net_peer_tick(a);water_sa_net_peer_tick(a);water_hm_net_peer_tick(a);water_hh_net_peer_tick(a);}
    if(local || water_ls_net_remote(a))water_ls_fx_tick(a);
    if(local || water_sns_net_remote(a))water_sns_fx_tick(a);
    if(local || water_db_net_remote(a))water_db_fx_tick(a);
    if(local || water_lance_net_remote(a))water_lance_fx_tick(a);
    if(local || water_sa_net_remote(a))water_sa_fx_tick(a);
    if(local || water_hm_net_remote(a))water_hm_fx_tick(a);
    if(local) {
        uint32_t blight=u32(a+0x2850)&0x3ffu;
        if(blight!=s.blight_state) {
            if(log_line && s.blight_changes++<24)log_line(
                "[WaterBlight] state=%03x->%03x water=%u thunder=%u timers=(%.1f,%.1f) mode=%u native_update=1\n",
                s.blight_state,blight,(blight>>2)&3,(blight>>4)&3,
                f32(a+0x28f4),f32(a+0x28f8),u8(a+0x2505));
            s.blight_state=blight;
        }
        s.updates++;
        float dt=f32(a+0x1c);
        uint32_t scene_quest=swim_quest_id();
        if(water_scene_quest!=scene_quest){water_scene_reset();water_scene_quest=scene_quest;}
        if(quest_is_a033())a033_water_fx_tick(a,dt); else if(quest_is_m14())water_fx_tick(a,dt);
        /* Bounded state transitions at the original camp opening, not frame
         * traces. In particular a short native jump cannot disappear between
         * the ten-second summaries as it did in the first player report. */
        float dx=f32(a+0x40)+160,dz=f32(a+0x48)+3040;
        if(!s.swimming && s.area==0 && dt>0 && dx*dx+dz*dz<1300*1300) {
            uint32_t state=u16(a+0x2506)|(u16(a+0x250a)<<8)|(u8(a+0x2505)<<24);
            if(state!=s.shore_state && s.shore_events<24 && log_line) {
                s.shore_state=state;s.shore_events++;
                log_line("[WaterSwim] shore state=%u:%u mode=%u forced=%u xyz=(%.1f,%.1f,%.1f) velocityY=%.2f (entry-r1)\n",
                    u16(a+0x2506),u16(a+0x250a),u8(a+0x2505),forced(a),
                    f32(a+0x40),f32(a+0x44),f32(a+0x48),f32(a+0x1014));
            }
        }
        if(dt>0 && isfinite(dt)){s.elapsed+=dt;s.summary_clock+=dt;}
        LARGE_INTEGER end,freq;QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
        s.host_microseconds+=(double)(end.QuadPart-s.begun.QuadPart)*1000000/freq.QuadPart;
        if(s.summary_clock>=600 && log_line) {
            log_line("[WaterEvade] summary active=%u recovery=%u starts=%u finishes=%u interrupts=%u native-invul=%.2f\n",
                s.evading,s.evade_recovery,s.evade_starts,s.evade_finishes,s.evade_interrupts,f32(a+0x2b40));
            log_line("[WaterWeapon] GS mode=%u motion=%u bank=%u requests=%u attacks=%u returns=%u interrupts=%u charge=%.1f level=%u evades=%u/%u recoils=%u (A032-r2 candidate)\n",
                gs.mode,gs.logical,gs.bank,gs.starts,gs.attacks,gs.returns,gs.interrupts,gs.charge.elapsed,gs.charge.level,
                gs.evade_finishes,gs.evade_starts,gs.recoils);
            log_line("[WaterWeapon] guard starts=%u returns=%u owned=%u native-reaction=%u impacts=%u recovered=%u strong-starts=%u\n",
                gs.guard_starts,gs.guard_returns,gs.guard_owned,gs.native_guard_reaction,
                gs.guard_impacts,gs.guard_recoveries,gs.strong_starts);
            log_line("[WaterWeapon] charge-feedback posts=%u stops=%u unavailable=%u active=%u continued=%u\n",
                gs.charge_fx_posts,gs.charge_fx_stops,gs.charge_fx_failures,gs.charge_fx_handle!=0,gs.charge_fx_continues);
            log_line("[WaterItem] summary active=%u item=%u begin=%u return=%u rejected=%u current-effect-calls=%u\n",
                s.native_item,s.item_id,s.item_requests,s.item_returns,s.item_rejections,s.item_effect_calls);
            log_line("[WaterFX] posts=%u failures=%u bank-attempts=%u disabled=%u post-peak-us=%.1f (A015)\n",
                water_fx.posts,water_fx.failures,water_fx.attempts,water_fx.disabled,water_fx.peak_us);
            log_line("[WaterSwim] summary ticks=%u plays=%u queries=%u hits=%u motion=%.2f/%.2f state=%u:%u swim=%u fault=%u xyz=(%.1f,%.1f,%.1f) native-main-mean-us=%.1f\n",
                s.updates,s.plays,s.queries,s.hits,f32(a+0x500),f32(a+0x504),u16(a+0x2506),u16(a+0x250a),
                s.swimming,s.fault,f32(a+0x40),f32(a+0x44),f32(a+0x48),s.host_microseconds/s.updates);
            log_line("[WaterSwim] collision mask=%08x options=%08x contacts=%u peak=%u ceiling-contacts=%u (A013 native reset and water prefilter)\n",
                s.query_mask,s.query_options,s.contacts,s.contact_peak,s.ceiling_contacts);
            /* The original local input producer 2A79CC copies this singleton
             * into +140C..1412. Log both sides to distinguish stale actor
             * input from an upstream controller/UI failure. No input writes,
             * per-frame file output or speculative reset. The separate physical
             * controller diagnostic below runs only at this summary interval. */
            uint32_t input=read32(MAIN+0x188c670);
            if(input && span(input+0x6b9c,0x1c))
                log_line("[WaterSwim] input cached=(%d,%d) raw=(%u,%u) buttons=%08x/%08x stick=%04x/%04x (steering-r2 diagnostic)\n",
                    (int16_t)u16(a+0x1410),(int16_t)u16(a+0x1412),
                    u32(input+0x6bb0),u32(input+0x6bb4),u32(a+0x1404),u32(input+0x6ba4),
                    u16(a+0x140c),u16(input+0x6bac));
#ifndef MHGU_GUEST_NRO
            if(controller_state) {
                for(DWORD index=0;index<4;index++) {
                    XINPUT_STATE pad={0};
                    if(controller_state(index,&pad)==ERROR_SUCCESS) {
                        DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
                        log_line("[WaterSwim] physical-pad index=%lu packet=%lu buttons=%04x left=(%d,%d) right=(%d,%d) foreground=%u stamina=%.1f (read-only diagnostic)\n",
                            (unsigned long)index,(unsigned long)pad.dwPacketNumber,pad.Gamepad.wButtons,
                            pad.Gamepad.sThumbLX,pad.Gamepad.sThumbLY,pad.Gamepad.sThumbRX,pad.Gamepad.sThumbRY,
                            foreground==GetCurrentProcessId(),f32(a+0x13e0));
                        break;
                    }
                }
            }
#endif
            s.summary_clock=0;
        }
    }
    active_cpu=old;
}
static uint32_t tainted_wall_actor;
static void tainted_wall_query_hook(Cpu *c) {
    /*182374's sixth argument is the triangle filter, not the wall registry
     * selector. Native18252C keeps registry2; do not add ground registry1.
     * Scope through the actual player sphere call, excluding camera/others. */
    if(tainted_wall_actor && c->r[1]==tainted_wall_actor) {
        uint32_t a=tainted_wall_actor,at=c->r[13]+4,previous=u32(at);
        unsigned mask=tainted_common_wall_mask(s.swimming,u16(a+0x2506),
            u16(a+0x250a),s.evading,s.evade_clip);
        put32(at,mask);
        static unsigned samples;
        if(log_line && samples++<12)log_line("[TaintedShore] wall-filter GU=%x source=%x state=%u:%u swim=%u shore=%u registry=2\n",
            previous,mask,u16(a+0x2506),u16(a+0x250a),s.swimming,s.shore_clip);
        original(c,MAIN+0x182374);
        put32(at,previous);
        return;
    }
    original(c,MAIN+0x182374);
}
static void sphere_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(!owned(a)){
        uint32_t previous=tainted_wall_actor;
        if(quest_is_m14() && a==s.actor && s.actor_valid && quest_active() && u8(a+0x1054)==1)
            tainted_wall_actor=a;
        if(quest_is_m14())five_coast_resolve(a);
        original(c,MAIN+0x2e7aa0);
        if(quest_is_m14())five_coast_resolve(a);
        tainted_wall_actor=previous;return;
    }
    if(s.hurt_position_ready && (quest_is_a033()?water_motion_owned(a):mixed_water_motion_owned(a))) {
        /*29C638..6A8 can add native animation displacement after our source
         * hurt integrator. Restore its actual output at the collision entry,
         * after native sampling, then let GU solve against the scene once. */
        static unsigned samples;
        float extra[3];
        for(unsigned i=0;i<3;i++)extra[i]=f32(a+0x40+4*i)-s.hurt_position[i];
        memcpy((void*)(GB+a+0x40),s.hurt_position,12);
        if(u8(a+0x1050)!=0) {
            float px=f32(a+0x1040),py=f32(a+0x1044),pz=f32(a+0x1048);
            if(isfinite(px)&&isfinite(py)&&isfinite(pz)) {
                putf(a+0x40,f32(a+0x40)+px);
                putf(a+0x44,f32(a+0x44)+py);
                putf(a+0x48,f32(a+0x48)+pz);
            }
            putf(a+0x1040,0);putf(a+0x1044,0);putf(a+0x1048,0);
            *(uint8_t*)(GB+a+0x1050)=0;
        }
        s.hurt_position_ready=false;
        if(log_line && fabsf(extra[0])+fabsf(extra[1])+fabsf(extra[2])>.01f && samples++<12)log_line(
            "[WaterMotion] collision-entry native-extra=(%.2f,%.2f,%.2f) source_xyz=(%.2f,%.2f,%.2f)\n",
            extra[0],extra[1],extra[2],s.hurt_position[0],s.hurt_position[1],s.hurt_position[2]);
    }
    float requested[3],previous_position[3];
    memcpy(requested,(void*)(GB+a+0x40),12);
    memcpy(previous_position,(void*)(GB+a+0x1000),12);
    Cpu *old=active_cpu;active_cpu=c;uint32_t vt=u32(a),mask=0,options=0,r=0;
    /* Restore 2E7ABC..2E7B60 contact lifecycle, omitted by the old replacement.
     * 2E8330 only has ten slots: never carry contacts into a later update/area. */
    put32(a+0x2bf4,0);put32(a+0x2e80,0);put32(a+0x2e84,0);
    uint32_t clear[]={a,0x40};
    bool ok=call(u32(vt+0x264),clear,2,NULL,0,&r);
    *(uint8_t*)(GB+a+0x2ed1)=0;*(uint8_t*)(GB+a+0x2ed2)=0;
    *(uint8_t*)(GB+a+0x274a)&=(uint8_t)~2;
    uint32_t args[]={a,2};
    ok=ok && call(u32(vt+0xac),args,2,NULL,0,&mask) && call(u32(vt+0xa8),args,1,NULL,0,&options);
    /* 182464 -> context+34 -> 1825DC: disable the LAND anchor-above-all-
     * vertices rejection. A flat ceiling contacts our radius48 sphere while
     * actor Y is already 2 units above it (center=actorY-50), so that filter
     * incorrectly discards a solid source face. Native bit16 opts out without
     * replacing the solver, triangle predicate, slide or scene geometry.
     * Actual ARM regression: tools/verify_collision_a013.py. */
    if(quest_is_m14()) mask=tainted_common_wall_mask(true,u16(a+0x2506),u16(a+0x250a),s.evading,s.evade_clip);
    options|=0x10000;s.query_mask=mask;s.query_options=options;
    /* 2E8084..8C: GOT -> singleton storage -> actual scene object.
     * Passing the singleton storage itself made every A005 query miss. */
    uint32_t scene_slot=read32(MAIN+0x1839320);
    uint32_t scene=scene_slot?read32(scene_slot):0;
    for(unsigned i=0;i<3;i++) {
        float off=i==1?-50:0;
        putf(scratch+64+4*i,f32(a+0x40+4*i)+off);
        putf(scratch+80+4*i,f32(a+0x1000+4*i)+off);
    }
    uint32_t query[]={scene,a,u8(a+0x1054),scratch+64,scratch+80,mask,options};float fp[]={48};
    if(quest_is_a033())water_query=true;
    bool queried=ok && scene && call(MAIN+0x182374,query,7,fp,1,&r);
    water_query=false;
    s.contacts=u32(a+0x2bf4);
    if(s.contacts>s.contact_peak)s.contact_peak=s.contacts;
    for(unsigned i=0;i<s.contacts && i<10;i++)
        if(f32(a+0x2c24+i*48)<-0.5f)s.ceiling_contacts++;
    if(!queried) {
        water_set_fault(__FILE__,__LINE__);event("native scene query unavailable; no collision-success claim");
    } else if(r==1) {
        for(unsigned i=0;i<3;i++)putf(a+0x40+4*i,f32(scratch+64+4*i)+(i==1?50:0));
        s.hits++;
    }
    s.queries++;
    /* Source28A337C..3384 resolves wall spheres first, then ground/water. */
    if(quest_is_a033()){ if(f32(a+0x44)>0)putf(a+0x44,0); water_motion_scene_end(a); }
    else { tainted_water_height(a); mixed_water_scene_end(a); }
    /* The saved r59 session contains a 482-unit hunter rise at dt1.
     * Record the existing query's input/output only when a large step occurs;
     * no second query, movement clamp or per-frame log. */
    float advance2=0,correction2=0;
    for(unsigned i=0;i<3;i++) {
        float advance=requested[i]-previous_position[i];
        float correction=f32(a+0x40+4*i)-requested[i];
        advance2+=advance*advance;correction2+=correction*correction;
    }
    static unsigned position_samples;
    if(log_line && position_samples<16 &&
       (fabsf(requested[1]-previous_position[1])>100 || correction2>10000)) {
        position_samples++;
        log_line("[WaterHunterMotion] event=%u area=%u mode=%u state=%u:%u motion=%u frame=%.3f dt=%.3f previous=(%.3f,%.3f,%.3f) requested=(%.3f,%.3f,%.3f) solved=(%.3f,%.3f,%.3f) advance2=%.3f correction2=%.3f contacts=%u mask=%08x options=%08x query=%u\n",
            position_samples,u8(a+0x1054),u8(a+0x2505),u16(a+0x2506),u16(a+0x250a),
            u16(a+0x4b4),f32(a+0x500),f32(a+0x1c),
            previous_position[0],previous_position[1],previous_position[2],
            requested[0],requested[1],requested[2],f32(a+0x40),f32(a+0x44),f32(a+0x48),
            advance2,correction2,s.contacts,mask,options,r);
    }
    c->r[0]=r;active_cpu=old;
}

/* GU's 2A81DC samples ground 60 units forward and 300 units above feet.
 * Source g00 groups9/10 are Y50 water-transition surfaces, not solid GU
 * floors. Supply them only to the missing ledge look-ahead query. Ordinary
 * ground, scene collision, jump motion and world position stay GU-owned. */


/* Comfort adjustment requested by the player, not a new source exit. The
 * sloping left shoreline leaves level floor under GU's 60-unit probe before
 * the hunter capsule reaches the narrow mouth. Permit an earlier native jump
 * there; do not move walls/floors or turn the surrounding coast into an exit.
 * The right edge stays inside the solid wall's 48-unit capsule clearance. */

static void query_filter_hook(Cpu *c) {
    if(water_query && c->r[1]==2)c->r[1]=3;
    original(c,MAIN+0xc17aa0);
}
static bool camp_water_surface(float x,float z) {
    float dx=x+160,dz=z+3040;
    if(dx*dx+dz*dz>=1300*1300)return false;
    for(unsigned i=0;i<sizeof camp_entry_surface/sizeof camp_entry_surface[0];i++) {
        const float *t=camp_entry_surface[i];
        float bx=t[2]-t[0],bz=t[3]-t[1],cx=t[4]-t[0],cz=t[5]-t[1];
        float den=bx*cz-bz*cx;
        if(fabsf(den)<0.001f)continue;
        float u=((x-t[0])*cz-(z-t[1])*cx)/den;
        float v=(bx*(z-t[1])-bz*(x-t[0]))/den;
        if(u>=0 && v>=0 && u+v<=1)return true;
    }
    return false;
}
static bool camp_probe_surface(float x,float y,float z,uint16_t yaw,float *px,float *pz) {
    if(!isfinite(x)||!isfinite(y)||!isfinite(z)||y<=110 || y>1800)return false;
    float theta=yaw*(2*PI/65536);
    x+=60*sinf(theta);z+=60*cosf(theta);
    if(!camp_water_surface(x,z))return false;
    *px=x;*pz=z;return true;
}
/* Comfort adjustment requested by the player, not a new source exit. The
 * sloping left shoreline leaves level floor under GU's 60-unit probe before
 * the hunter capsule reaches the narrow mouth. Permit an earlier native jump
 * there; do not move walls/floors or turn the surrounding coast into an exit.
 * The right edge stays inside the solid wall's 48-unit capsule clearance. */
static bool camp_exit_assist(float x,float y,float z,uint16_t yaw,float *px,float *pz) {
    if(!isfinite(x)||!isfinite(y)||!isfinite(z) ||
       x < -535.663025f || x > -420 || y < 715 || y > 720 ||
       z < -2472 || z > -2436)return false;
    if(abs((int16_t)(yaw-0x8000))>0x1555)return false;
    float theta=yaw*(2*PI/65536);
    float end_x=x+156*sinf(theta),end_z=z+156*cosf(theta);
    if(end_x < -535.663025f || end_x > -420 || !camp_water_surface(end_x,end_z))return false;
    *px=end_x;*pz=end_z;return true;
}
static void camp_probe_hook(Cpu *c) {
    uint32_t actor=c->r[0],hit=c->r[1];
    original(c,MAIN+0x2a81dc);
    if(actor!=s.actor || !s.actor_valid || s.swimming || s.fault || forced(actor) || !span(hit,1))return;
    if(quest_is_m14() && u8(actor+0x1054)==1) {
        five_weapon_refresh(actor);
        if(!five_water_allowed(actor))return;
        float y=f32(actor+0x44);
        if(y<TAINTED_SURFACE_Y+40.0f || y>TAINTED_SURFACE_Y+350.0f)return;
        float yaw=u16(actor+0xfec)*(2.0f*PI/65536.0f);
        TaintedGround q=tainted_ground(f32(actor+0x40)+156.0f*sinf(yaw),y,f32(actor+0x48)+156.0f*cosf(yaw));
        if(!isfinite(q.water) || isfinite(q.land))return;
        float native_height;memcpy(&native_height,c->simd,4);
        if(u8(hit) && native_height>y+40.0f)return;
        float height=q.water;
        *(uint8_t*)(GB+hit)=1;memcpy(c->simd,&height,4);
        return;
    }
    if(u8(actor+0x1054)!=0 || !quest_is_a033())return;
    float x,z;
    float ax=f32(actor+0x40),ay=f32(actor+0x44),az=f32(actor+0x48);
    uint16_t yaw=u16(actor+0xfec);
    bool assisted=false;
    if(u8(hit) || !camp_probe_surface(ax,ay,az,yaw,&x,&z)) {
        float native_height;memcpy(&native_height,c->simd,4);
        /* Preserve genuine obstacles and lower/higher ground results. Only
         * same-level ground can be replaced in this tiny approach strip. */
        if(forced(actor) || s.camp_return_pending ||
           (u8(hit) && (!isfinite(native_height) || fabsf(native_height-ay)>2)) ||
           !camp_exit_assist(ax,ay,az,yaw,&x,&z))return;
        assisted=true;
    }
    float height=50;
    *(uint8_t*)(GB+hit)=1;memcpy(c->simd,&height,4);
    if(log_line && camp_probe_events++<8)
        log_line("[WaterSwim] camp source water-surface lookahead x=%.1f z=%.1f height=50 assist=%u; native jump decision retained (A030-ENTRY)\n",x,z,(unsigned)assisted);
}

/* Water-only ownership of GU's land correction, timed motion and yaw.
 * Original callbacks remain installed and run unchanged for every other actor
 * and for land/forced actions. Animation and model/camera updates are retained. */
#define BYPASS(name,rva) static void name(Cpu *c){if(owned(c->r[0]) || water_room_remote(c->r[0])){c->r[0]=0;return;}original(c,MAIN+rva);}
BYPASS(timed_hook,0x2806e0)
BYPASS(floor_hook,0x29febc)
BYPASS(height_hook,0x2e846c)
BYPASS(terrain_hook,0x2e9720)
BYPASS(yaw_hook,0x2807a0)
BYPASS(slope_pitch_hook,0x2e91fc)
static void model_hook(Cpu *c) {
    if(water_room_remote(c->r[0]))orientation(c->r[0],(int16_t)u16(c->r[0]+0xfe8));
    else if(owned(c->r[0]))orientation(c->r[0],s.pitch);
    original(c,MAIN+0x27c354);
}
static uint32_t water_camera_actor,shore_follow_camera;
#include "tainted_shore_camera.h"
#include "tainted_camp_camera.h"
#include "water_lbg_camera_runtime.h"
/* GU1193FFC uses both2A063C ->19148 ->1CE9C and191C8 ->1D090
 * in its special-ammunition branches. Preserve shell replacement, its state
 * consumption and sounds; only its land-owner camera requests are excluded.
 * The source underwater shot event has its own camera consumer. */
static void water_lbg_land_camera_owner_hook(Cpu *c) {
    if(water_lbg_native_camera_suppressed(c->r[1]))return;
    original(c,MAIN+0x191c8);
}
static void camera_update_scope_hook(Cpu *c) {
    /* GU24E54 tests 2A80E8 every frame, independently of281998's reset.
     * Its land-item branch forces pitch64256 and a separate camera pose.
     * Scope the query rather than clearing actor1068, which gameplay uses. */
    uint32_t camera=c->r[0],previous=water_camera_actor,previous_shore=shore_follow_camera;
    uint32_t previous_camp=camp_follow_camera;
    uint32_t actor=read32(camera+0x85c);
    if(lbg.precision_camera_owned && lbg.precision_camera==camera &&
       (!water_lbg_active() || !lbg.precision.active || !owned(actor) || facility_camera.active ||
        !water_lbg_type(actor) || s.fault)) {
        putf(camera+0x3c,lbg.precision_fov_before);lbg.precision_camera_owned=false;
    }
    /* Replacement cameras own their native FOV; never copy the old restore
     * value to them or dereference a possibly retired camera object. */
    if(lbg.precision_camera_owned && lbg.precision_camera!=camera) {
        lbg.precision_camera_owned=false;water_lbg_zoom_restart(&lbg.precision.zoom);
    }
    if(actor==s.actor && !s.swimming)lbg.pose_camera=0;
    water_camera_actor=owned(actor)?actor:0;
    unsigned previous_phase=shore_camera.phase;
    bool eligible=water_camera_actor || (actor==s.actor && s.actor_valid && !s.fault && quest_active());
    shore_camera_begin(camera,actor,eligible,water_camera_actor!=0,water_camera_actor && s.shore_clip==8);
    shore_follow_camera=shore_camera.phase?camera:0;
    int old_region=camp_camera.region;
    camp_camera_begin(camera,actor,eligible && u8(actor+0x1054)==0);
    camp_follow_camera=camp_camera.region>=0?camera:0;
    static unsigned camp_transitions;
    if(log_line && old_region!=camp_camera.region && camp_transitions++<24)
        log_line("[TaintedCampCamera] region=%d yaw=%.3f source=scm014 mode0 distance490 height190 pitch-5; before native collision\n",
            camp_camera.region,camp_camera.yaw);
    static unsigned transitions;
    if(log_line && previous_phase!=shore_camera.phase && transitions++<32)
        log_line("[TaintedShoreCamera] phase=%u hold=%u actor=%08x camera=%08x water=%u source108=%u oldEyeY=%.3f oldTargetY=%.3f\n",
            shore_camera.phase,shore_camera.hold,actor,camera,water_camera_actor!=0,s.shore_clip==8,shore_camera.eye_y,shore_camera.target_y);
    if(!five_facility_camera_active() && water_camera_actor && water_lbg_type(actor))
        water_lbg_camera_capture(c->r[0]);
    original(c,MAIN+0x24e54);
    /* GU2E0B10 skips255CC entirely. A tap queued before that admission
     * change must not replay when the ordinary owner becomes available. */
    if(lbg.pose_camera==camera && !lbg.camera_input_seen) {
        lbg.camera_input_clock=0;lbg.camera_pending_controls=0;
    }
    if(!five_facility_camera_active() && water_camera_actor && water_bow_camera_pose(camera)) {
        /* Native virtual58=26E64 ->26934 resolves the submitted eye/target
         * against terrain. Parent21A90 subsequently keeps collision, cues,
         * shake and final view construction in their ordinary order. */
        Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
        invoke(0x26e64,camera,3,0,0,&r);active_cpu=old;
    } else if(bow_local_camera.active)bow_local_camera=(WaterBowLocalCamera){0};
    water_camera_actor=previous;
    shore_follow_camera=previous_shore;
    camp_follow_camera=previous_camp;
}
static void shore_camera_input_hook(Cpu *c) {
    uint32_t camera=c->r[0];
    original(c,MAIN+0x2619c);
    if(camera==shore_follow_camera && shore_camera.phase==SHORE_CAMERA_CLIMB)
        put32(camera+0x9e8,0); /* target only; native current-pitch interpolation retained */
}
static void shore_camera_pitch_hook(Cpu *c) {
    uint32_t camera=c->r[0];
    original(c,MAIN+0x23d80);
    if(camera==shore_follow_camera && shore_camera.phase==SHORE_CAMERA_CLIMB) {
        put32(camera+0x9e8,0);
        put32(camera+0x9d8,u32(camera+0x9e0)&65535); /* exclude GU ground elevation offset */
    }
}
static void shore_camera_collision_hook(Cpu *c) {
    if(c->r[0]==camp_follow_camera)camp_camera_pose(c->r[0]);
    else if(c->r[0]==shore_follow_camera)shore_camera_pose(c->r[0]);
    if(c->r[0]!=camp_follow_camera && c->r[0]!=shore_follow_camera) {
        water_lbg_camera_collision_hook(c);return;
    }
    original(c,MAIN+0x26e64); /* real virtual+58 ->26934, unchanged collision flags */
}
static void camera_land_item_query_hook(Cpu *c) {
    if(water_camera_actor && c->r[0]==water_camera_actor) {
        static unsigned suppressed;
        if((u8(c->r[0]+0x1068)&0x20) && log_line && suppressed++<8)
            log_line("[WaterCamera] suppress per-frame land item pose actor=%08x item=%u; actor flags preserved\n",c->r[0],s.native_item);
        c->r[0]=0;return;
    }
    original(c,MAIN+0x2a80e8);
}
static void camera_ground_pitch_hook(Cpu *c) {
    uint32_t camera=c->r[0];
    if(!five_facility_camera_active() && water_camera_actor &&
       read32(camera+0x85c)==water_camera_actor) {
        /* Source22864E4 water mode3 clears its ground-height classification.
         * GU sees our mode2 as aerial and25D30 otherwise writes pitch from
         * the sea floor. Clear its two latches as native26088 does; leave
         * pitch, manual input, target following and event cameras intact. */
        *(uint8_t*)(GB+camera+0x850)=0;
        *(uint8_t*)(GB+camera+0x9f8)=0;
        water_bow_camera_follow(camera);
        if(water_gl_type(water_camera_actor))water_gl_surface_camera_update(camera);
        if(water_lbg_type(water_camera_actor)) {
            water_lbg_camera_recenter(camera);
            water_lbg_surface_camera_update(camera);
            if(water_lbg_camera_owns(camera))lbg.camera.pitch=u16(camera+0x9e8);
        }
        static unsigned suppressed;
        if(log_line && suppressed++<4)
            log_line("[WaterCamera] source water ground-pitch disabled camera=%08x item=%u pitch=%u\n",camera,s.native_item,u16(camera+0x9e8));
        c->r[0]=0;return;
    }
    original(c,MAIN+0x25d30);
}
static void camera_parameter_hook(Cpu *c) {
    uint32_t camera=c->r[0],parameter=c->r[1];
    original(c,MAIN+0x1eadc);
    if(five_facility_camera_active() || !s.swimming || s.fault || read32(camera+0x85c)!=s.actor)return;
    float value;
    if(s.shore_clip==8 && (parameter==1 || parameter==3)) {
        value=170.f;memcpy(c->simd,&value,4);return;
    }
    if(giant_cam.blend<=0.f && water_lbg_type(s.actor)) {
        if(parameter==1 || parameter==3)value=WATER_LBG_CAMERA_HEIGHT;
        else if(parameter==0 || parameter==2)value=WATER_LBG_CAMERA_DISTANCE;
        else if(parameter==0x1b || parameter==0x1c)value=0x3e94*(360.f/65536.f);
        else return;
        memcpy(c->simd,&value,4);return;
    }
    if(!water_giant_camera_param(parameter,&value))return;
    memcpy(c->simd,&value,4);
}

/* Native264DC uses separate target-camera pitch limits and may skip pitch
 * via the land camera-height option. Keep its yaw/target registration, then
 * aim vertically only for our swimming local hunter and a full target request.
 * C83E4 supplies the native bone/parameter focus point, not entity origin.
 * No settings mutation, new per-frame camera driver, or collision bypass. */
static void camera_target_hook(Cpu *c) {
    uint32_t camera=c->r[0],target=c->r[1],flags=c->r[2];
    original(c,MAIN+0x264dc);
    if(five_facility_camera_active() || !owned(s.actor) || in_call || (flags&2) || !target ||
       read32(camera+0x85c)!=s.actor || !span(camera+0x9d8,20) ||
       !scratch || !span(scratch+384,16))return;
    Cpu *old=active_cpu;active_cpu=c;
    uint32_t args[]={target,scratch+384,s.actor,0,0},result=0;
    bool ok=call(MAIN+0xc83e4,args,5,NULL,0,&result);
    active_cpu=old;
    if(!ok)return;
    float dx=f32(s.actor+0x40)-f32(scratch+384);
    float dy=f32(s.actor+0x44)+170.f-f32(scratch+388);
    float dz=f32(s.actor+0x48)-f32(scratch+392);
    float horizontal=hypotf(dx,dz);
    if(!isfinite(horizontal) || !isfinite(dy))return;
    int32_t pitch=(int32_t)(atan2f(-dy,horizontal)*(65536.f/(2.f*PI))+.5f);
    if(pitch>16020)pitch=16020;
    if(pitch<-16020)pitch=-16020;
    put32(camera+0x9d8,(uint16_t)pitch);
    put32(camera+0x9e8,(uint16_t)pitch);
    static unsigned target_events;
    if(log_line && target_events++<8)
        log_line("[WaterSwim] water target pitch=%d native_focus=(%.1f,%.1f,%.1f) horizontal=%.1f flags=%u\n",
            pitch,f32(scratch+384),f32(scratch+388),f32(scratch+392),horizontal,flags);
}

#include "water_net_runtime.h"

/* One registration per GU endpoint. Existing weapon wire consumers retain
 * their native schema; the actor's native equipment selects its consumer. */
static bool water_room_remote(uint32_t a) {
    return water_lbg_net_remote(a) || water_bow_net_remote(a) || water_hh_net_remote(a) || water_hm_net_remote(a) || water_sa_net_remote(a) || water_lance_net_remote(a) || water_db_net_remote(a) || water_sns_net_remote(a) || water_ls_net_remote(a) || water_net_remote(a);
}
static void water_room_pack_hook(Cpu *c) {
    if(water_lbg_type(c->r[1]))water_lbg_net_pack_hook(c);
    else if(water_bow_type(c->r[1]))water_bow_net_pack_hook(c);
    else if(water_hh_type(c->r[1]))water_hh_net_pack_hook(c);
    else if(water_hm_type(c->r[1]))water_hm_net_pack_hook(c);
    else if(water_sa_type(c->r[1]))water_sa_net_pack_hook(c);
    else if(water_lance_type(c->r[1]))water_lance_net_pack_hook(c);
    else if(water_sns_type(c->r[1]))water_sns_net_pack_hook(c);
    else if(water_db_type(c->r[1]))water_db_net_pack_hook(c);
    else if(water_ls_type(c->r[1]))water_ls_net_pack_hook(c);
    else water_net_pack_hook(c);
}
static void water_room_receive_hook(Cpu *c) {
    if(water_lbg_type(c->r[1]))water_lbg_net_receive_hook(c);
    else if(water_bow_type(c->r[1]))water_bow_net_receive_hook(c);
    else if(water_hh_type(c->r[1]))water_hh_net_receive_hook(c);
    else if(water_hm_type(c->r[1]))water_hm_net_receive_hook(c);
    else if(water_sa_type(c->r[1]))water_sa_net_receive_hook(c);
    else if(water_lance_type(c->r[1]))water_lance_net_receive_hook(c);
    else if(water_sns_type(c->r[1]))water_sns_net_receive_hook(c);
    else if(water_db_type(c->r[1]))water_db_net_receive_hook(c);
    else if(water_ls_type(c->r[1]))water_ls_net_receive_hook(c);
    else water_net_receive_hook(c);
}
static void water_room_destroy_hook(Cpu *c) {
    Cpu *before=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(c->r[0]==local_actor){water_scene_reset();water_common_release();}
    water_lance_fx_stop(c->r[0]);water_hm_wave_forget(c->r[0]);
    WaterLbgPeer *lbg_peer=water_lbg_peer(c->r[0],false);
    if(lbg_peer && lbg_peer->active)water_lbg_peer_release(lbg_peer);
    water_lbg_net_forget(c->r[0]);
    WaterHhPeer *hh_peer=water_hh_peer(c->r[0],false);
    if(hh_peer && hh_peer->active)water_hh_peer_release(hh_peer);
    water_hh_net_forget(c->r[0]);
    water_sa_fx_stop(c->r[0]);
    water_bow_native_forget_owner(c->r[0]);water_bow_net_forget(c->r[0]);water_bow_fx_stop(c->r[0],0);
    active_cpu=before;in_call=nested;
    if(water_hm_peer(c->r[0],false)){water_net_forget_actor(c->r[0]);water_ls_net_forget(c->r[0]);water_hm_net_destroy_hook(c);return;}
    water_hm_net_forget(c->r[0]);
    if(water_sa_peer(c->r[0],false)){water_net_forget_actor(c->r[0]);water_ls_net_forget(c->r[0]);water_sa_net_destroy_hook(c);return;}
    if(water_lance_peer(c->r[0],false)){water_net_forget_actor(c->r[0]);water_ls_net_forget(c->r[0]);water_lance_net_destroy_hook(c);return;}
    if(water_sns_peer(c->r[0],false)){water_net_forget_actor(c->r[0]);water_ls_net_forget(c->r[0]);water_sns_net_destroy_hook(c);return;}
    if(water_db_peer(c->r[0],false)) {
        water_net_forget_actor(c->r[0]);water_ls_net_forget(c->r[0]);water_db_net_destroy_hook(c);
    } else if(water_ls_peer(c->r[0],false)) {
        water_net_forget_actor(c->r[0]);water_ls_net_destroy_hook(c);
    } else {
        water_ls_net_forget(c->r[0]);water_net_destroy_hook(c);
    }
}
static void water_room_fx_release_hook(Cpu *c) {
    water_lance_fx_cleanup_hook(c);water_hm_fx_cleanup_hook(c);water_hh_fx_cleanup_hook(c);
    water_sa_fx_cleanup_hook(c);
    water_bow_fx_cleanup_hook(c);
    water_ls_fx_cleanup_hook(c);water_sns_fx_cleanup_hook(c);water_db_fx_cleanup_hook(c);
    water_gl_fx_release_hook(c);
}
static void water_room_fx_colour_hook(Cpu *c) {
    water_bow_fx_colour_hook(c);
    water_lance_fx_colour_hook(c);water_hm_fx_colour_hook(c);
    water_sa_fx_colour_hook(c);
    water_ls_fx_colour_hook(c);
}

#include "water_sns_equipment.h"
#include "water_lbg_attachment.h"

typedef struct {uint32_t rva,hle;const char *name;GuestFn fn;} Hook;
static void water_room_hit_hook(Cpu *c) {
    if(water_db_type(read32(c->r[13])))water_db_hit_hook(c);else water_ls_hit_hook(c);
}
static void water_room_gauge_hook(Cpu *c) {
    if(!water_db_scope(c->r[0])){water_ls_gauge_hook(c);return;}
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    water_db_gauge_add((int)c->r[1]);c->r[0]=0;active_cpu=old;in_call=nested;
}
#include "water_pushbox.h"

static void water_rel_one(uint32_t *p) {
    uint32_t r=0;
    if(*p && invoke(0x887660,*p,0,0,0,&r))*p=0;
}
static void water_weapons_release(void) {
    if(!active_cpu || in_call)return;
    facility_fx_reset();
    dragon_reset();
    water_sa_source_models_forget(0,false);
    water_rel_one(&gs_resource);gs_validated_resource=0;
    water_rel_one(&gl_resource);gl_validated_resource=0;water_rel_one(&gl_shell_geometry);water_rel_one(&gl_fx.resource);
    water_rel_one(&ls_resource);ls_validated_resource=0;water_rel_one(&ls_geometry);water_rel_one(&ls_fx_bank);water_rel_one(&ls_audio_mss);
    for(unsigned i=0;i<sizeof ls_model_resources/sizeof ls_model_resources[0];i++)water_rel_one(&ls_model_resources[i]);
    for(unsigned i=0;i<sizeof water_ls_audio_banks/sizeof water_ls_audio_banks[0];i++)water_rel_one(&water_ls_audio_banks[i].resource);
    water_rel_one(&sns_resource);sns_validated_resource=0;water_rel_one(&sns_geometry);water_rel_one(&sns_fx_bank);water_rel_one(&sns_audio_mss);
    for(unsigned i=0;i<sizeof sns_model_resources/sizeof sns_model_resources[0];i++)water_rel_one(&sns_model_resources[i]);
    for(unsigned i=0;i<sizeof water_sns_audio_banks/sizeof water_sns_audio_banks[0];i++)water_rel_one(&water_sns_audio_banks[i].resource);
    water_rel_one(&db_resource);db_validated_resource=0;water_rel_one(&db_geometry);water_rel_one(&db_fx_bank);water_rel_one(&db_wake_resource);water_rel_one(&db_audio_mss);
    for(unsigned i=0;i<sizeof water_db_audio_banks/sizeof water_db_audio_banks[0];i++)water_rel_one(&water_db_audio_banks[i].resource);
    water_rel_one(&lance_resource);lance_validated_resource=0;water_rel_one(&lance_geometry);water_rel_one(&lance_fx_bank);water_rel_one(&lance_audio_mss);
    for(unsigned i=0;i<sizeof lance_model_resources/sizeof lance_model_resources[0];i++)water_rel_one(&lance_model_resources[i]);
    for(unsigned i=0;i<sizeof water_lance_audio_banks/sizeof water_lance_audio_banks[0];i++)water_rel_one(&water_lance_audio_banks[i].resource);
    water_rel_one(&hm_resource);hm_validated_resource=0;water_rel_one(&hm_geometry);water_rel_one(&hm_fx_bank);water_rel_one(&hm_audio_mss);
    for(unsigned i=0;i<sizeof hm_model_resources/sizeof hm_model_resources[0];i++)water_rel_one(&hm_model_resources[i]);
    for(unsigned i=0;i<sizeof water_hm_audio_banks/sizeof water_hm_audio_banks[0];i++)water_rel_one(&water_hm_audio_banks[i].resource);
    water_rel_one(&hh_resource);hh_validated_resource=0;water_rel_one(&hh_geometry);water_rel_one(&hh_fx_bank);water_rel_one(&hh_audio_mss);
    for(unsigned i=0;i<sizeof water_hh_audio_banks/sizeof water_hh_audio_banks[0];i++)water_rel_one(&water_hh_audio_banks[i].resource);
    water_rel_one(&sa_resource);sa_validated_resource=0;water_rel_one(&sa_geometry);water_rel_one(&sa_shell_geometry);water_rel_one(&sa_fx_bank);water_rel_one(&sa_audio_mss);
    for(unsigned i=0;i<sizeof sa_source_resources/sizeof sa_source_resources[0];i++)water_rel_one(&sa_source_resources[i]);
    for(unsigned i=0;i<sizeof water_sa_audio_banks/sizeof water_sa_audio_banks[0];i++)water_rel_one(&water_sa_audio_banks[i].resource);
    water_rel_one(&bow_motion.resource);bow_motion.validated=0;water_rel_one(&bow_string_bank);water_rel_one(&bow_fx_bank);water_rel_one(&bow_guide_resource);water_rel_one(&bow_audio_mss);water_rel_one(&bow_audio_common);
    for(unsigned i=0;i<sizeof water_bow_audio_banks/sizeof water_bow_audio_banks[0];i++)water_rel_one(&water_bow_audio_banks[i].resource);
    water_rel_one(&lbg_resource);lbg_validated_resource=0;water_rel_one(&lbg_audio_mss);
    for(unsigned i=0;i<sizeof water_lbg_audio_banks/sizeof water_lbg_audio_banks[0];i++)water_rel_one(&water_lbg_audio_banks[i].resource);
    water_rel_one(&hbg_resource);hbg_validated_resource=0;water_rel_one(&hbg_audio_mss);water_rel_one(&hbg_audio_armor);
    for(unsigned i=0;i<sizeof water_hbg_audio_banks/sizeof water_hbg_audio_banks[0];i++)water_rel_one(&water_hbg_audio_banks[i].resource);
}

static void u_fac_register(Cpu *c){ if(quest_is_a033())dragon_register_hook(c); else if(quest_is_m14())facility_register_hook(c); else original(c,MAIN+0x4feb40u); }
static void u_fac_map_init(Cpu *c){ if(quest_is_a033())dragon_map_init_hook(c); else if(quest_is_m14())facility_map_init_hook(c); else original(c,MAIN+0x1f90u); }
static void u_fac_spear_init(Cpu *c){ if(quest_is_a033())dragon_spear_init_hook(c); else if(quest_is_m14())facility_spear_init_hook(c); else original(c,MAIN+0x492a6cu); }
static void u_fac_motion(Cpu *c){ if(quest_is_a033())dragon_spear_motion_hook(c); else if(quest_is_m14())facility_motion_hook(c); else original(c,MAIN+0x492db4u); }
static void u_fac_collision(Cpu *c){ if(quest_is_a033())dragon_collision_hook(c); else if(quest_is_m14())facility_collision_hook(c); else original(c,MAIN+0x4a2360u); }
static void u_fac_ready(Cpu *c){ if(quest_is_a033())dragon_ready_hook(c); else if(quest_is_m14())facility_ready_hook(c); else original(c,MAIN+0x503b88u); }
static void u_fac_fire(Cpu *c){ if(quest_is_a033())dragon_fire_hook(c); else if(quest_is_m14())facility_fire_hook(c); else original(c,MAIN+0x503bb0u); }
static void u_fac_manager(Cpu *c){ if(quest_is_a033())dragon_manager_tick_hook(c); else if(quest_is_m14())facility_manager_hook(c); else original(c,MAIN+0x503c7cu); }
static void u_fac_prompt(Cpu *c){ if(quest_is_a033())dragon_prompt_hook(c); else if(quest_is_m14())facility_prompt_hook(c); else original(c,MAIN+0x60ebc0u); }
static void u_water_integrate(Cpu *c){ if(quest_is_a033())water_motion_integrate_hook(c); else if(quest_is_m14())mixed_water_integrate_hook(c); else original(c,MAIN+0x280428u); }
static void u_fac_flags(Cpu *c){ if(quest_is_m14())facility_flags_hook(c); else original(c,MAIN+0x502484u); }
static void u_fac_ballista_model(Cpu *c){ if(quest_is_m14())facility_ballista_model_hook(c); else original(c,MAIN+0x49406cu); }
static void u_fac_model_get(Cpu *c){ if(quest_is_m14())facility_model_get_hook(c); else original(c,MAIN+0x152960u); }
static void u_tainted_audio(Cpu *c){ if(quest_is_m14())tainted_scene_audio(c); else original(c,MAIN+0x4e41d4u); }
static Hook hooks[]={
    {0x4feb40,0,"mg001_water_fac_reg",u_fac_register},
    {0x1f90,0,"mg001_water_fac_init",u_fac_map_init},
    {0x502484,0,"mg001_water_fac_flags",u_fac_flags},
    {0x49406c,0,"mg001_water_fac_bmod",u_fac_ballista_model},
    {0x152960,0,"mg001_water_fac_mget",u_fac_model_get},
    {0x492a6c,0,"mg001_water_fac_sinit",u_fac_spear_init},
    {0x492db4,0,"mg001_water_fac_mot",u_fac_motion},
    {0x4a2360,0,"mg001_water_fac_col",u_fac_collision},
    {0x503b88,0,"mg001_water_fac_rdy",u_fac_ready},
    {0x503bb0,0,"mg001_water_fac_fire",u_fac_fire},
    {0x503c7c,0,"mg001_water_fac_mgr",u_fac_manager},
    {0x60ebc0,0,"mg001_water_fac_pmt",u_fac_prompt},
    {0x4e41d4,0,"mg001_tainted_ambience",u_tainted_audio},

    {0x61e20c,0,"water_heavybowgun_source_dotsight",water_hbg_hud_hook},
    {0x1188b94,0,"water_heavybowgun_exclude_land_close_camera",water_lbg_host_close_camera_hook},
    {0x1189ee4,0,"water_heavybowgun_source_ammo_selection",water_lbg_selection_gate_hook},
    {0x11891fc,0,"water_heavybowgun_source_muzzle_orientation",water_lbg_muzzle_hook},
    {0x118af10,0,"water_heavybowgun_source_auto_shield",water_hbg_auto_guard_hook},
    {0x1195498,0,"water_lightbowgun_exclude_land_close_camera",water_lbg_host_close_camera_hook},
    {0x2a1c48,0,"water_lightbowgun_source_precision_readers",water_lbg_host_precision_hook},
    {0x2a3018,0,"water_heavybowgun_source_siege_ammo_flags",water_hbg_host_ammo_flags_hook},
 {0x1196cd8,0,"lbg_source_ammo_selection",water_lbg_selection_gate_hook},
    {0x2a740c,0,"water_lightbowgun_source_projectile_direction",water_lbg_direction_hook},
    {0x1195e38,0,"water_lightbowgun_source_muzzle_orientation",water_lbg_muzzle_hook},
    {0x191c8,0,"water_lightbowgun_exclude_land_camera_owner",water_lbg_land_camera_owner_hook},
    {0x1798cc,0,"water_switchaxe_source_contact_effect",water_sa_hit_effect_hook},
    {0x40978,0,"water_switchaxe_source_contact_effect_dispatch",water_sa_hit_dispatch_hook},
    {0x9bd638,0,"water_switchaxe_source_world_effect_pose",water_sa_fx_world_pose_hook},
    {0x169548,0,"water_switchaxe_source_raw_ratio",water_sa_raw_hook},
    {0x16dc6c,0,"water_switchaxe_source_sharpness",water_sa_sharpness_hook},
    {0x94e2a4,0,"water_weapon_source_moving_parts",water_weapon_parts_hook},
    {0x2aff84,0,"water_huntinghorn_source_song_receive",water_hh_song_receive_hook},
    {0x112a030,0,"water_huntinghorn_source_song_companion",water_hh_song_npc_hook},
    {0x13f2b0,0,"water_huntinghorn_source_song_duration",water_hh_song_duration_hook},
    {0x2afd80,0,"water_huntinghorn_source_song_health",water_hh_song_health_hook},
    {0x46991c,0,"water_hammer_wave_init",water_hm_wave_init_hook},
    {0x469a18,0,"water_hammer_wave_lifetime",water_hm_wave_update_hook},
    {0x47c68c,0,"water_hammer_wave_destroy",water_hm_wave_destroy_hook},
    {0x474a2c,0,"water_switchaxe_source_shell_init",water_sa_shell_init_hook},
    {0x474d90,0,"water_switchaxe_source_shell_update",water_sa_shell_update_hook},
    {0x11a75f8,0,"water_switchaxe_source_clock",water_sa_clock_hook},
    {0x4784b8,0,"water_bow_arrow_init",water_bow_native_init_hook},
    {0x47957c,0,"water_bow_arrow_update",water_bow_native_update_hook},
    {0x47bbd0,0,"water_bow_arc_child_init",water_bow_native_arc_init_hook},
    {0x47bf88,0,"water_bow_arc_child_update",water_bow_native_arc_update_hook},
    {0x308b3c,0,"water_bow_independent_skeleton",water_bow_string_hook},
    {0x11b88cc,0,"water_bow_source_charge_reader",water_bow_host_charge_hook},
    {0x11b7750,0,"water_bow_source_aim_reader",water_bow_host_aim_hook},
    {0x11b9568,0,"water_bow_source_guide_reader",water_bow_host_guide_hook},
    {0x2a784c,0,"water_bow_source_camera_aim",water_bow_host_camera_aim_hook},
    {0x285e2c,0,"water_weapon_source_common_aim",water_weapon_host_common_hook},
    {0x288738,0,"water_source_weapon_attachment",water_weapon_attachment_hook},
    {0x11c12ec,0,"water_dualblades_source_presentation_scope",water_db_presentation_hook},
    {0x11bad38,0,"water_dualblades_source_contact_modifier",water_db_damage_hook},
    {0x11c1624,0,"water_dualblades_remote_demon",water_db_demon_hook},
    {0x11c1664,0,"water_dualblades_remote_archdemon",water_db_archdemon_hook},
    {0x11c11d0,0,"water_dualblades_source_clock",water_db_clock_hook},
    {0x22350,0,"water_gl_source_camera_feedback",water_gl_camera_hook},
    {0x2a063c,0,"water_gl_native_camera_cue_scope",water_gl_native_camera_cue_hook},
    {0x53aad8,0,"water_gl_scoped_muzzle_matrix",water_gl_muzzle_hook},
    {0x6487cc,0,"water_gl_heat_hud_scope",water_gl_hud_hook},
    {0x168e98,0,"water_gl_scoped_shell_contact",water_gl_shell_contact_hook},
    {0x4a2210,0,"water_gl_scoped_shell_geometry",water_gl_shell_geometry_hook},
    {0x47631c,0,"water_gl_source_shell_damage",water_gl_shell_damage_hook},
    {0x11aa480,0,"water_gl_heat_add",water_gl_add_heat_hook},
    {0x11aa34c,0,"water_gl_heat_update",water_gl_heat_tick_hook},
    {0x327bac,0,"water_ls_trail_colour_consumer",water_room_fx_colour_hook},
    {0x4d5e90,0,"water_weapon_native_sound_update",water_weapon_audio_update_hook},
    {0x4d64a8,0,"water_weapon_native_sound_clock",water_weapon_audio_clock_hook},
    {0x4d75ec,0,"water_weapon_native_sound_command",water_weapon_audio_command_hook},
    {0x1720d4,0,"water_weapon_true_hit",water_room_hit_hook},
    {0x119ed98,0,"water_longsword_source_level",water_ls_level_hook},
    {0x119eef0,0,"water_longsword_source_clock",water_ls_clock_hook},
    {0x2a309c,0,"water_weapon_source_gauge",water_room_gauge_hook},
    {0x2619c,0,"tainted_shore_camera_input",shore_camera_input_hook},
    {0x23d80,0,"tainted_shore_camera_pitch",shore_camera_pitch_hook},
    {0x26e64,0,"tainted_shore_camera_before_collision",shore_camera_collision_hook},
    {0x182374,0,"tainted_source_wall_filter",tainted_wall_query_hook},
    {0x280428,0,"mg001_water_integrate",u_water_integrate},
    {0xc17aa0,0,"mg001_water_query_filter",query_filter_hook},
    {0x17cf40,0,"mg001_water_enemy_push",water_enemy_push_hook},
    {0x19998,0,"water_item_camera_reset",item_camera_reset_hook},
    {0x281998,0,"water_animation_camera_scope",animation_camera_scope_hook},
    {0x24e54,0,"water_camera_update_scope",camera_update_scope_hook},
    {0x255cc,0,"water_lightbowgun_source_manual_camera",water_lbg_camera_manual_hook},
    {0x25d30,0,"water_camera_ground_pitch",camera_ground_pitch_hook},
    {0x2a80e8,0,"water_camera_land_item_query",camera_land_item_query_hook},
    {0x2ae238,0,"water_initial_submerged_placement",initial_water_placement_hook},
    {0x29b7d4,0,"water_hunter_init",init_hook},
    {0x29b8e8,0,"water_hunter_main",main_hook},
    {0x282da8,0,"water_common_dispatch",dispatch_hook},
    {0x2b8178,0,"water_weapon_dispatch",weapon_hook},
    {0x2806e0,0,"water_timed_motion",timed_hook},
    {0x29febc,0,"water_land_floor",floor_hook},
    {0x2e7aa0,0,"water_scene_sphere",sphere_hook},
    {0x2e846c,0,"water_land_height",height_hook},
    {0x2e9720,0,"water_land_terrain",terrain_hook},
    {0x2807a0,0,"water_yaw",yaw_hook},
    {0x2e91fc,0,"water_slope_pitch",slope_pitch_hook},
    {0x27c354,0,"water_model_orientation",model_hook},
    {0x1eadc,0,"water_camera_parameters",camera_parameter_hook},
    {0x264dc,0,"water_target_camera_pitch",camera_target_hook},
    {0x2a81dc,0,"water_camp_surface_probe",camp_probe_hook},
    {0x53a06c,0,"water_common_play",common_play_hook},
    {0x53a058,0,"water_common_motion_identity",common_motion_hook},
    {0x2fafc4,0,"water_native_item_effect_observer",item_effect_hook},
    {0x48c4f0,0,"water_native_item_projectile_observer",item_post_hook},
    {0x2a8a88,0,"water_weapon_scoped_attack_row",water_gs_row_hook},
    {0x453478,0,"water_gs_owned_charge_proof_policy",water_gs_charge_fx_policy_hook},
    {0x282624,0,"water_gl_private_effect_proof",water_gl_fx_anchor_hook},
    {0x32a104,0,"water_weapon_effect_release",water_room_fx_release_hook},
    {0x9bd5a0,0,"water_gl_effect_rotation",water_gl_fx_rotation_hook},
    {0x2864d4,0,"water_gl_source_food_contact",water_gl_food_contact_hook},
    {0x16db68,0,"water_gl_source_contact_hitstop",water_gl_hitstop_hook},
    {0x5584a0,0,"water_gl_camera_control_gate",water_gl_camera_control_hook},
    {0x5584e0,0,"water_gl_menu_close19",water_gl_menu_close19_hook},
    {0x558500,0,"water_gl_menu_close1a",water_gl_menu_close1a_hook},
    {0x2ee508,0,"water_native_incoming_context",incoming_hook},
    {0x2f147c,0,"water_gl_action_reaction_timer",water_gl_reaction_hook},
    {0x175ff4,0,"water_source_blight_contact_first",blight_contact_first_hook},
    {0x178b00,0,"water_source_blight_contact_second",blight_contact_second_hook},
    {0x2f331c,0,"water_source_blight_duration",blight_admission_hook},
    {0x1fed90,0,"water_net_private_pack",water_room_pack_hook},
    {0x1ff308,0,"water_net_private_receive",water_room_receive_hook},
    {0x2b2928,0,"water_net_actor_destroy",water_room_destroy_hook},
};
#define COUNT (sizeof hooks/sizeof hooks[0])
#include "swim_signatures.h"
static uint32_t swim_prev_owner[sizeof hooks/sizeof hooks[0]];
static void uninstall(void) {
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;
        if(hooks[i].hle && get_hook(pc)==hooks[i].hle) {
            set_hook(pc, swim_prev_owner[i]);
            hooks[i].hle=0;
        }
    }
}
static bool install_refused(const char *reason,uint32_t pc,uint32_t detail) {
    if(entry_log)entry_log("[WaterEntry] install refused reason=%s pc=%08x detail=%08x\n",reason,pc,detail);
    return false;
}
static bool install(void) {
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;
        if(!lookup(pc))return install_refused("missing-dispatch",pc,0);
        uint32_t owner=get_hook(pc);
        bool is_interp=mg001_is_interp_stub(owner, pc);
        bool host_arrow=mg005_host_0211 && hooks[i].rva==0x47957cu &&
            owner>=0x03000000u && owner<0x03100000u;
        bool core_fileid=(hooks[i].rva==0x152960u && owner && !is_interp);
        bool peer_sa_dispatch=(hooks[i].rva==0x40978u && owner && !is_interp);
        if(owner && !is_interp && hooks[i].rva!=0x255cc && !host_arrow && !core_fileid && !peer_sa_dispatch)
            return install_refused("existing-hook",pc,owner);
        if(host_arrow)shellstep_previous=owner;
        if(core_fileid)fileid_previous=owner;
        if(peer_sa_dispatch)sa_dispatch_previous=owner;
        if(!room(pc,false))return install_refused("hook-capacity",pc,0);
        swim_prev_owner[i]=owner;
        if(hooks[i].rva==0x255cc)lbg_manual_previous=owner;
    }
    scratch=alloc_guest(1664); /* GL/LS paths and synchronous world matrices. */
    if(!scratch || !span(scratch,1664))return false;
    facility_camera_scratch=alloc_guest(64);
    if(!facility_camera_scratch)return false;
    dragon_scratch=alloc_guest(128);
    if(!dragon_scratch || !span(dragon_scratch,128))return false;
    pushbox_scratch=alloc_guest(64);
    if(!pushbox_scratch || !span(pushbox_scratch,64))return false;
    tainted_facility_sound_scratch=alloc_guest(32);
    if(!tainted_facility_sound_scratch || !span(tainted_facility_sound_scratch,32))return false;
    const char registry_name[]="mhgu::WeaponRegistryV7";
    memcpy((void*)(GB+scratch+1632),registry_name,sizeof registry_name);
    lbg_path=alloc_guest(32);
    if(!lbg_path || !span(lbg_path,32))return install_refused("lbg-path-scratch",0,lbg_path);
    const char lightbowgun[]="player\\mot\\water\\m_w06";
    memcpy((void*)(GB+lbg_path),lightbowgun,sizeof lightbowgun);
    hbg_path=alloc_guest(32);
    if(!hbg_path || !span(hbg_path,32))return install_refused("hbg-path-scratch",0,hbg_path);
    static const char heavybowgun[]="water\\heavybowgun";
    memcpy((void*)(GB+hbg_path),heavybowgun,sizeof heavybowgun);
    const char path[]="player\\mot\\water\\m_swim";
    memcpy((void*)(GB+scratch),path,sizeof path);
    const char effects[]="water\\fx\\bank";
    memcpy((void*)(GB+scratch+160),effects,sizeof effects);
    const char weapon[]="player\\mot\\water\\m_w00";
    memcpy((void*)(GB+scratch+256),weapon,sizeof weapon);
    const char gunlance[]="player\\mot\\water\\m_w09";
    memcpy((void*)(GB+scratch+400),gunlance,sizeof gunlance);
    const char shell_geometry[]="shell\\water\\gl_hitsize";
    memcpy((void*)(GB+scratch+528),shell_geometry,sizeof shell_geometry);
    const char gunlance_effects[]="water\\glfx\\bank";
    memcpy((void*)(GB+scratch+560),gunlance_effects,sizeof gunlance_effects);
    const char longsword[]="player\\mot\\water\\m_w07";
    memcpy((void*)(GB+scratch+1088),longsword,sizeof longsword);
    const char swordshield[]="player\\mot\\water\\m_w01";
    memcpy((void*)(GB+scratch+1152),swordshield,sizeof swordshield);
    const char swordshield_geometry[]="player\\hit\\water\\w01_hitsize";
    memcpy((void*)(GB+scratch+1184),swordshield_geometry,sizeof swordshield_geometry);
    const char longsword_geometry[]="player\\hit\\water\\w07_hitsize";
    memcpy((void*)(GB+scratch+1120),longsword_geometry,sizeof longsword_geometry);
    const char dualblades[]="player\\mot\\water\\m_w11";
    memcpy((void*)(GB+scratch+1216),dualblades,sizeof dualblades);
    const char dualblades_geometry[]="player\\hit\\water\\w11_hitsize";
    memcpy((void*)(GB+scratch+1248),dualblades_geometry,sizeof dualblades_geometry);
    const char lance_path[]="player\\mot\\water\\m_w03";
    memcpy((void*)(GB+scratch+1280),lance_path,sizeof lance_path);
    const char lance_geometry_path[]="player\\hit\\water\\w03_hitsize";
    memcpy((void*)(GB+scratch+1312),lance_geometry_path,sizeof lance_geometry_path);
    const char hammer[]="player\\mot\\water\\m_w02_water";
    memcpy((void*)(GB+scratch+1344),hammer,sizeof hammer);
    const char hammer_geometry[]="player\\hit\\water\\w02_hitsize";
    memcpy((void*)(GB+scratch+1376),hammer_geometry,sizeof hammer_geometry);
    const char hammer_wave[]="player\\hit\\water\\w02_wave";
    memcpy((void*)(GB+scratch+1408),hammer_wave,sizeof hammer_wave);
    const char sa_path[]="player\\mot\\water\\m_w08";
    memcpy((void*)(GB+scratch+1440),sa_path,sizeof sa_path);
    const char sa_geometry_path[]="player\\hit\\water\\w08_hitsize";
    memcpy((void*)(GB+scratch+1472),sa_geometry_path,sizeof sa_geometry_path);
    const char sa_shell_geometry_path[]="player\\hit\\water\\w08_shell";
    memcpy((void*)(GB+scratch+1504),sa_shell_geometry_path,sizeof sa_shell_geometry_path);
    const char horn[]= "player\\mot\\water\\m_w12",horn_geometry[]="player\\hit\\water\\w12_hitsize";
    memcpy((void*)(GB+scratch+1568),horn,sizeof horn);
    memcpy((void*)(GB+scratch+1600),horn_geometry,sizeof horn_geometry);
    for(unsigned i=0;i<COUNT;i++) {
        hooks[i].hle=reg_hle(hooks[i].name,hooks[i].fn);
        uint32_t pc=MAIN+hooks[i].rva;
        uint32_t expected=swim_prev_owner[i];
        if(!hooks[i].hle || get_hook(pc)!=expected || !set_hook(pc,hooks[i].hle)) {
            uninstall();return install_refused("hook-registration",pc,hooks[i].hle);
        }
    }
    if(entry_log)entry_log("[WaterEntry] installed hooks=%u revision=LBG-r1-second-stick camera_previous=%08x\n",
        (unsigned)COUNT,lbg_manual_previous);
    return true;
}
#ifndef MHGU_GUEST_NRO
static DWORD WINAPI ready(void *unused) {
    (void)unused;
    if(entry_log)entry_log("[WaterEntry] worker started revision=LBG-r1-second-stick\n");
    for(unsigned i=0;i<2400;i++) {
        if(WaitForSingleObject(stop_event,250)!=WAIT_TIMEOUT)return 0;
        uint32_t q=read32(MAIN+0x188ad90);
        if(q && read32(q) && lookup(MAIN+0x29b8e8)) {
            bool ok=install();if(log_line)log_line("[WaterSwim] %s (A033-r78: source Dragonator352, three shafts, shell017 collision, water camera; r77 gameplay merge retained; private quests298/11497)\n",ok?"installed native swim integration":"refused signature/hook conflict");
            return 0;
        }
    }
    if(entry_log)entry_log("[WaterEntry] initialization timeout quest_manager=%08x dispatch=%u\n",
        read32(MAIN+0x188ad90),lookup(MAIN+0x29b8e8)!=NULL);
    return 0;
}
static void shutdown_module(void) {
    if(stop_event)SetEvent(stop_event);
    if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=NULL;}
    uninstall();shellstep_previous=0;fileid_previous=0;sa_dispatch_previous=0;
    /* Host process exit: guest threads/services are no longer available.
     * Live quest replacement and actor destruction still call forget/reset
     * on their game thread. The process owns remaining allocations here. */
    active_cpu=NULL;
    controller_state=NULL;
    if(controller_library){FreeLibrary(controller_library);controller_library=NULL;}
    if(stop_event){CloseHandle(stop_event);stop_event=NULL;}
}
#endif
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
#ifdef MHGU_GUEST_NRO
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    (void)out;
    log_line=NULL; bow_failure_log=host->log; entry_log=host->log;
    lookup=mhgu_guest_lookup;reg_hle=mhgu_guest_register;get_hook=mhgu_guest_get;
    set_hook=mhgu_guest_set;room=mhgu_guest_room;native_original=mhgu_guest_original;
    alloc_guest=mhgu_guest_alloc;lbg_runtime_dispatch=mhgu_guest_rt_dispatch;
    shellstep_runtime_dispatch=lbg_runtime_dispatch;
    return install();
}
#else
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    if (!mg005_accept_host(host,out,"WaterSwim")) return false;
    HMODULE exe=GetModuleHandleW(NULL);log_line=water_diagnostics_enabled()?host->log:NULL;
    bow_failure_log=host->log;
    entry_log=host->log;
#define RESOLVE(var,symbol) do{*(FARPROC*)&var=GetProcAddress(exe,symbol);if(!var)return false;}while(0)
    RESOLVE(lookup,"dispatch_lookup");RESOLVE(reg_hle,"hle_register");RESOLVE(get_hook,"fnhook_get");
    RESOLVE(set_hook,"fnhook_set");RESOLVE(room,"fnhook_room");RESOLVE(native_original,"fnhook_call_original");RESOLVE(alloc_guest,"hle_alloc");
    RESOLVE(lbg_runtime_dispatch,"rt_dispatch");
    shellstep_runtime_dispatch=lbg_runtime_dispatch;
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return false;
    controller_library=LoadLibraryExW(L"xinput1_4.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(controller_library)*(FARPROC*)&controller_state=GetProcAddress(controller_library,"XInputGetState");
    worker=CreateThread(NULL,0,ready,NULL,0,NULL);
    if(!worker){shutdown_module();return false;}
    out->name="3U water ten weapons (W10-r1)";out->shutdown=shutdown_module;return true;
}

#endif
