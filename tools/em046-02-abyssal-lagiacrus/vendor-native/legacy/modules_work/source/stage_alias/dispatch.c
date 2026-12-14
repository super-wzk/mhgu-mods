#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "engine_module_api.h"
#include "mg005_host_compat.h"
#include "water_diagnostics.h"
#include "mg001_hook_compat.h"

#ifndef MHGU_GUEST_NRO
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val; void *thread; uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512 && offsetof(Cpu,simd)==256,"pinned CPU ABI");
typedef void (*GuestFn)(Cpu*);
#endif


enum { MAIN=0x200000u, Q_A033=11582u, Q_F001=11503u, Q_CEADEUS=11586u, Q_GOLDBEARD=11583u, Q_DIRE=11584u };
static uint32_t (*reg_hle)(const char*,GuestFn);
static bool (*set_hook)(uint32_t,uint32_t);
static uint32_t (*get_hook)(uint32_t);
static GuestFn (*lookup)(uint32_t);
static void (*original)(Cpu*,uint32_t);
static bool (*room)(uint32_t,bool);
static void (*rt_disp)(Cpu*);
static uint32_t prev_stage_path;
static void stage_original(Cpu *c, uint32_t pc) {
    if (pc == MAIN + 0x15339cu && prev_stage_path) {
        uint32_t spc = c->pc; c->pc = prev_stage_path; rt_disp(c); c->pc = spc; return;
    }
    original(c, pc);
}
static void (*host_log)(const char*,...);

extern void a033_stage_bind(GuestFn(*)(uint32_t),void(*)(Cpu*,uint32_t),void(*)(const char*,...));
extern void f001_stage_bind(GuestFn(*)(uint32_t),void(*)(Cpu*,uint32_t),void(*)(const char*,...));
extern bool f001_bloom_compiler_install(HMODULE);
extern void f001_bloom_compiler_stop(void);

extern void a033_path_alias(Cpu*), a033_area_map(Cpu*), a033_whole_map(Cpu*), a033_whole_update(Cpu*);
extern void a033_env_model(Cpu*), a033_env_model_del(Cpu*), a033_env_light(Cpu*), a033_env_light_del(Cpu*);
extern void a033_bloom_draw(Cpu*), a033_bloom_pass(Cpu*), a033_fog_update(Cpu*);

extern void f001_path_alias(Cpu*), f001_area_map(Cpu*), f001_whole_map(Cpu*), f001_whole_update(Cpu*);
extern void f001_env_light(Cpu*), f001_env_light_del(Cpu*), f001_env_actor_light(Cpu*);
extern void f001_bloom_draw(Cpu*), f001_bloom_pass(Cpu*), f001_fog_update(Cpu*);
extern void f001_sun_draw(Cpu*), f001_material_tick(Cpu*), f001_model_draw(Cpu*), f001_draw_flush(Cpu*), f001_corrector_draw(Cpu*);

static inline uint32_t fast_word(uint32_t addr) {
    uint32_t v=0; return mg001_read32_safe(addr,&v)?v:0;
}
static inline uint32_t current_qid(void) {
    uint32_t q=fast_word(MAIN+0x188ae38), id=q?fast_word(q+0xd68):0;
    if(id) return id;
    q=fast_word(MAIN+0x188ad90); return q?fast_word(q+0xe0):0;
}
static inline bool is_ruins_quest(uint32_t q) {
    return q==Q_A033 || q==Q_CEADEUS || q==Q_GOLDBEARD;
}
static inline bool is_tainted_quest(uint32_t q) {
    return q==Q_F001 || q==Q_DIRE;
}

static void u_path_alias(Cpu *c) {
    uint32_t q=current_qid();
    if(is_ruins_quest(q)) {
        if(c->r[2]==48u && c->r[3]==58u) {
            if(q==Q_CEADEUS) c->r[3]=0x043au;
            else if(q==Q_GOLDBEARD) c->r[3]=0x053au;
        }
        a033_path_alias(c);
        return;
    }
    if(is_tainted_quest(q)) { f001_path_alias(c); return; }
    if(q==11585u && c->r[2]==48u && (c->r[3]&0xffffu)==72u) c->r[3]=0x0248u;
    stage_original(c, MAIN+0x15339cu);
}

#define DISPATCH_BOTH(name, rva, fnA, fnF) \
    static void name(Cpu *c) { \
        uint32_t q=current_qid(); \
        if(is_ruins_quest(q)){ fnA(c); return; } \
        if(is_tainted_quest(q)){ fnF(c); return; } \
        original(c, MAIN+(rva)); \
    }
#define DISPATCH_A033(name, rva, fnA) \
    static void name(Cpu *c) { \
        if(is_ruins_quest(current_qid())){ fnA(c); return; } \
        original(c, MAIN+(rva)); \
    }
#define DISPATCH_TAINTED(name, rva, fnF) \
    static void name(Cpu *c) { \
        if(is_tainted_quest(current_qid())){ fnF(c); return; } \
        original(c, MAIN+(rva)); \
    }

DISPATCH_BOTH(u_area_map,        0x61caccu, a033_area_map,     f001_area_map)
DISPATCH_BOTH(u_whole_map,       0x61bde8u, a033_whole_map,    f001_whole_map)
DISPATCH_BOTH(u_whole_update,    0x61baa0u, a033_whole_update, f001_whole_update)
DISPATCH_A033(u_env_model,       0x93a710u, a033_env_model)
DISPATCH_A033(u_env_model_del,   0x93992cu, a033_env_model_del)
DISPATCH_BOTH(u_env_light,       0x923650u, a033_env_light,    f001_env_light)
DISPATCH_BOTH(u_env_light_del,   0x923420u, a033_env_light_del,f001_env_light_del)
DISPATCH_TAINTED(u_actor_light,  0x53d554u, f001_env_actor_light)
DISPATCH_BOTH(u_bloom_draw,      0x8c9c98u, a033_bloom_draw,   f001_bloom_draw)
DISPATCH_BOTH(u_bloom_pass,      0x8afc90u, a033_bloom_pass,   f001_bloom_pass)
DISPATCH_BOTH(u_fog_update,      0x8eded4u, a033_fog_update,   f001_fog_update)
DISPATCH_TAINTED(u_sun_draw,     0x8b5178u, f001_sun_draw)
DISPATCH_TAINTED(u_mat_tick,     0xb0ffc4u, f001_material_tick)
DISPATCH_TAINTED(u_model_draw,   0x8934fcu, f001_model_draw)
DISPATCH_TAINTED(u_draw_flush,   0x8826fcu, f001_draw_flush)
DISPATCH_TAINTED(u_corrector,    0x8c7058u, f001_corrector_draw)

static struct { uint32_t rva, detour, prev; const char *name; GuestFn fn; } hooks[] = {
    {0x15339cu,0,0,"mg004_water_stage_path",      u_path_alias},
    {0x61caccu,0,0,"mg004_water_stage_area_map",  u_area_map},
    {0x61bde8u,0,0,"mg004_water_stage_whole_map", u_whole_map},
    {0x61baa0u,0,0,"mg004_water_stage_whole_upd", u_whole_update},
    {0x93a710u,0,0,"mg004_water_env_model",       u_env_model},
    {0x93992cu,0,0,"mg004_water_env_model_del",   u_env_model_del},
    {0x923650u,0,0,"mg004_water_env_light",       u_env_light},
    {0x923420u,0,0,"mg004_water_env_light_del",   u_env_light_del},
    {0x53d554u,0,0,"mg004_tainted_actor_light",   u_actor_light},
    {0x8c9c98u,0,0,"mg004_water_bloom_draw",      u_bloom_draw},
    {0x8afc90u,0,0,"mg004_water_bloom_pass",      u_bloom_pass},
    {0x8eded4u,0,0,"mg004_water_fog_update",      u_fog_update},
    {0x8b5178u,0,0,"mg004_tainted_sun_draw",      u_sun_draw},
    {0xb0ffc4u,0,0,"mg004_tainted_mat_tick",      u_mat_tick},
    {0x8934fcu,0,0,"mg004_tainted_model_draw",    u_model_draw},
    {0x8826fcu,0,0,"mg004_tainted_draw_flush",    u_draw_flush},
    {0x8c7058u,0,0,"mg004_tainted_corrector",     u_corrector},
};
#define COUNT (sizeof hooks/sizeof hooks[0])
static HANDLE stop_event, worker;

static void uninstall(void) {
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;
        if(hooks[i].detour && get_hook(pc)==hooks[i].detour) {
            set_hook(pc, hooks[i].prev);
            hooks[i].detour=0;
        }
    }
}
static bool install(void) {
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva, owner=get_hook(pc);
        if(!lookup(pc) || !room(pc,false)) return false;
        if(owner && !mg001_is_interp_stub(owner, pc) && hooks[i].rva!=0x15339cu) return false;
    if(hooks[i].rva==0x15339cu && owner && !mg001_is_interp_stub(owner, pc)) prev_stage_path=owner;
        hooks[i].prev=owner;
    }
    for(unsigned i=0;i<COUNT;i++) {
        uint32_t pc=MAIN+hooks[i].rva;
        hooks[i].detour=reg_hle(hooks[i].name, hooks[i].fn);
        if(!hooks[i].detour || get_hook(pc)!=hooks[i].prev || !set_hook(pc,hooks[i].detour)) {
            uninstall(); return false;
        }
    }
    return true;
}
#ifndef MHGU_GUEST_NRO
static DWORD WINAPI wait_ready(void *unused) {
    (void)unused;
    for(unsigned i=0;i<2400;i++) {
        if(WaitForSingleObject(stop_event,250)!=WAIT_TIMEOUT)return 0;
        uint32_t q=fast_word(MAIN+0x188ad90);
        if(q>=0x1000 && fast_word(q) && lookup(MAIN+0x15339cu)) {
            bool ok=install();
            if(host_log)host_log("[WaterStageAlias] MG004 unified (11582/11586/11583->m62, 11503->m63, 11584->m65) %s hooks=%u\n",
                ok?"installed":"refused",(unsigned)COUNT);
            return 0;
        }
    }
    return 0;
}
static void shutdown_module(void) {
    if(stop_event)SetEvent(stop_event);
    if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=NULL;}
    uninstall();
    if(stop_event){CloseHandle(stop_event);stop_event=NULL;}
    f001_bloom_compiler_stop();
}
#endif
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
#ifdef MHGU_GUEST_NRO
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    (void)out;
    host_log=host->log; reg_hle=mhgu_guest_register; set_hook=mhgu_guest_set; get_hook=mhgu_guest_get;
    lookup=mhgu_guest_lookup; original=mhgu_guest_original; room=mhgu_guest_room; rt_disp=mhgu_guest_rt_dispatch;
    a033_stage_bind(lookup,stage_original,host_log); f001_stage_bind(lookup,stage_original,host_log);
    return install();
}
#else
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    if (!mg005_accept_host(host,out,"WaterStageAlias")) return false;
    HMODULE exe=GetModuleHandleW(NULL);
    host_log=water_diagnostics_enabled()?host->log:NULL;
#define RESOLVE(var,symbol) do{*(FARPROC*)&var=GetProcAddress(exe,symbol);if(!var)return false;}while(0)
    RESOLVE(reg_hle,"hle_register");RESOLVE(set_hook,"fnhook_set");RESOLVE(get_hook,"fnhook_get");
    RESOLVE(lookup,"dispatch_lookup");RESOLVE(original,"fnhook_call_original");RESOLVE(room,"fnhook_room");RESOLVE(rt_disp,"rt_dispatch");
    a033_stage_bind(lookup, stage_original, host_log);
    f001_stage_bind(lookup, stage_original, host_log);
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return false;
    if(!f001_bloom_compiler_install(exe)){CloseHandle(stop_event);stop_event=NULL;return false;}
    worker=CreateThread(NULL,0,wait_ready,NULL,0,NULL);
    if(!worker){shutdown_module();return false;}
    out->name="MG004 WaterStageAlias (Ruins m62 + Ragnarok m63 + Dire m65)";
    out->shutdown=shutdown_module;
    return true;
}

#endif
