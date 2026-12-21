// MG001 unified WaterQuestAccess: A033 (11582) 12-weapon + no prowler + no combat palico.
// Quest unlock and stage names ("海底遗迹" / "厄海") are handled natively by MG001 subsdk1.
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


enum { MAIN=0x200000u, ENTRY_RVA=0x3bcaccu, OTOMO_RVA=0x259894u, A033_QUEST=11582u };
static uint32_t (*reg_hle)(const char*,GuestFn);
static bool (*set_hook)(uint32_t,uint32_t);
static uint32_t (*get_hook)(uint32_t);
static GuestFn (*lookup)(uint32_t);
static void (*original)(Cpu*,uint32_t);
static bool (*room)(uint32_t,bool);
static void (*host_log)(const char*,...);

static uint32_t detour[3], prev_owner[3];
static HANDLE stop_event, worker;

static uint32_t word(uint32_t addr) {
    uint32_t value=0;
    return mg001_read32_safe(addr,&value)?value:0;
}
static bool supported_equipment(uint32_t type) {
    switch(type) {
    case 7:case 8:case 9:case 10:case 11:case 13:
    case 14:case 15:case 16:case 17:case 18:case 19:return true;
    default:return false;
    }
}
static void quest_entry(Cpu *c) {
    uint32_t resource=c->r[1], record=resource && word(resource+0x64)?word(resource+0x6c):0;
    uint32_t qid=record?word(record+8):0;
    bool ours=(qid==11582u || qid==11586u || qid==11583u);
    uint32_t actor=ours?word(c->r[13]):0;
    original(c,MAIN+ENTRY_RVA);
    if(!ours || !c->r[0])return;
    if(!actor || (word(actor+0x13cc)&4)){c->r[0]=0;return;}
    uint32_t equipment=word(actor+0x13c4);
    if(!equipment){c->r[0]=0;return;}
    uint32_t type=word(equipment+0x1c)&31;
    c->r[0]=supported_equipment(type);
}
static void quest_otomo(Cpu *c) {
    if(c->r[3]==0) {
        uint32_t q=word(MAIN+0x188ad90);
        uint32_t qid=q?word(q+0xe0):0;
        if(qid==11582u || qid==11586u || qid==11583u) { c->r[0]=0; return; }
    }
    original(c,MAIN+OTOMO_RVA);
}

static void monster_msg_fallback(Cpu *c) {
    if(c->r[1]==3u) {
        uint32_t q=word(MAIN+0x188ae38), qid=q?word(q+0xd68):0;
        if(!qid){ q=word(MAIN+0x188ad90); qid=q?word(q+0xe0):0; }
        if((c->r[2]==117u || c->r[2]==233u) && qid==11584u) c->r[2]=285u;
        else if((c->r[2]==46u || c->r[2]==178u) && qid==11586u) c->r[2]=283u;
        else if((c->r[2]==46u || c->r[2]==178u) && qid==11583u) c->r[2]=284u;
        else if((c->r[2]==60u || c->r[2]==192u) && qid==11585u) c->r[2]=286u;
    }
    original(c,MAIN+0x55bc4cu);
}
static const uint32_t hook_rvas[3] = { ENTRY_RVA, OTOMO_RVA, 0x55bc4cu };
static void uninstall(void) {
    for(unsigned i=0;i<3;i++) {
        uint32_t pc=MAIN+hook_rvas[i];
        if(detour[i] && get_hook(pc)==detour[i]) {
            set_hook(pc, prev_owner[i]);
            detour[i]=0;
        }
    }
}
static bool install(void) {
    GuestFn handlers[3] = { quest_entry, quest_otomo, monster_msg_fallback };
    const char *names[3] = { "mg004_water_quest_entry", "mg004_water_quest_otomo", "mg004_monster_msg_fallback" };
    for(unsigned i=0;i<3;i++) {
        uint32_t pc=MAIN+hook_rvas[i], owner=get_hook(pc);
        if(!lookup(pc) || !room(pc,false)) return false;
        if(owner && !mg001_is_interp_stub(owner, pc)) return false;
        prev_owner[i]=owner;
    }
    for(unsigned i=0;i<3;i++) {
        uint32_t pc=MAIN+hook_rvas[i];
        detour[i]=reg_hle(names[i],handlers[i]);
        if(!detour[i] || get_hook(pc)!=prev_owner[i] || !set_hook(pc,detour[i])) {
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
        uint32_t q=word(MAIN+0x188ad90);
        if(q>=0x1000 && word(q) && lookup(MAIN+ENTRY_RVA)) {
            bool ok=install();
            if(host_log)host_log("[WaterQuestAccess] MG001 A033(11582) %s\n",ok?"installed (12-weapon + no combat palico)":"refused");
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
}
#endif
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
#ifdef MHGU_GUEST_NRO
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    (void)out;
    host_log=host->log; reg_hle=mhgu_guest_register; set_hook=mhgu_guest_set; get_hook=mhgu_guest_get;
    lookup=mhgu_guest_lookup; original=mhgu_guest_original; room=mhgu_guest_room;
    return install();
}
#else
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host,MhguEngineModule *out) {
    if (!mg005_accept_host(host,out,"WaterQuestAccess")) return false;
    HMODULE exe=GetModuleHandleW(NULL);
    host_log=water_diagnostics_enabled()?host->log:NULL;
#define RESOLVE(var,symbol) do{*(FARPROC*)&var=GetProcAddress(exe,symbol);if(!var)return false;}while(0)
    RESOLVE(reg_hle,"hle_register");RESOLVE(set_hook,"fnhook_set");RESOLVE(get_hook,"fnhook_get");
    RESOLVE(lookup,"dispatch_lookup");RESOLVE(original,"fnhook_call_original");RESOLVE(room,"fnhook_room");
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return false;
    worker=CreateThread(NULL,0,wait_ready,NULL,0,NULL);
    if(!worker){CloseHandle(stop_event);stop_event=NULL;return false;}
    out->name="MG004 WaterQuestAccess (11582/11586/11583/11584 3G rules + name fallback)";
    out->shutdown=shutdown_module;
    return true;
}

#endif
