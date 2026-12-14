// Private 3U Abyssal theme, using DE's proven GU boss-theme selector.
// Its sequence is appended to the STQR actually loaded from loc/arc/quest.arc.
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "engine_module_api.h"
#include "water_diagnostics.h"
#include "water_quest_ids.h"

typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16],pc,nf,zf,cf,vf,qf,ge,fpscr,tpidruro,tpidrurw,excl_addr,pad0;
    uint64_t excl_val; void *thread; uint8_t pad[128],simd[256];
} Cpu;
_Static_assert(sizeof(Cpu)==512,"CPU ABI");
typedef void (*GuestFn)(Cpu*);
enum { MAIN=0x200000, SELECT=0x4e60d4, PLAY=0x4e34a4, THEME=0x9e0 };
static uint32_t (*reg_hle)(const char*,GuestFn),(*get_hook)(uint32_t);
static bool (*set_hook)(uint32_t,uint32_t),(*room)(uint32_t,bool);
static GuestFn (*lookup)(uint32_t);
static void (*original)(Cpu*,uint32_t),(*host_log)(const char*,...);
static uint32_t detour[2];
static unsigned selections,requests;
static HANDLE stop_event,worker;
static uint32_t word(uint32_t a){
    uint32_t v=0;SIZE_T got=0;
    ReadProcessMemory(GetCurrentProcess(),(void*)(0x10000000000ULL+a),&v,4,&got);
    return v;
}
static bool quest(void){
    uint32_t q=word(MAIN+0x188ae38),id=q?word(q+0xd68):0;
    if(!id){q=word(MAIN+0x188ad90);id=q?word(q+0xe0):0;}
    return water_quest_id(id);
}
static void select_theme(Cpu*c){
    uint32_t has=c->r[2],id=c->r[3];
    bool ours=quest() && c->r[1] && (*(uint16_t*)(0x10000000000ULL+c->r[1])&255)==46;
    original(c,MAIN+SELECT);
    if(!ours)return;
    *(uint8_t*)(0x10000000000ULL+has)=1;
    *(uint32_t*)(0x10000000000ULL+id)=THEME;
    if(selections++<8 && host_log)host_log("[WaterAudio] boss theme id=%x source=3U quest:86 MQ_FIGHT13 db=-5.8; GU STQR in quest.arc\n",THEME);
}
static void play_stream(Cpu*c){
    if(quest() && requests++<32 && host_log){
        uint32_t slot=c->r[3],res=slot<=4?word(c->r[0]+0x1a80+4*slot):0;
        host_log("[WaterAudio] request channel=%u kind=%u slot=%u id=%x next=%x stqr=%x\n",
            c->r[1],c->r[2],slot,word(c->r[13]),word(c->r[13]+4)&65535,res);
    }
    original(c,MAIN+PLAY);
}
static bool install(void){
    const uint32_t rva[2]={SELECT,PLAY};GuestFn fn[2]={select_theme,play_stream};
    const char*name[2]={"water_audio_select","water_audio_play"};
    for(unsigned i=0;i<2;i++)if(!lookup(MAIN+rva[i])||get_hook(MAIN+rva[i])||!room(MAIN+rva[i],false))return false;
    for(unsigned i=0;i<2;i++){
        detour[i]=reg_hle(name[i],fn[i]);
        if(!detour[i]||!set_hook(MAIN+rva[i],detour[i]))return false;
    }
    return true;
}
static DWORD WINAPI wait_ready(void*p){
    (void)p;
    for(unsigned i=0;i<2400;i++){
        if(WaitForSingleObject(stop_event,250)!=WAIT_TIMEOUT)return 0;
        // Same readiness boundary as the installed quest-access adapter.
        uint32_t q=word(MAIN+0x188ad90);
        if(q && lookup(MAIN+SELECT)){
            bool ok=install();
            if(host_log)host_log("[WaterAudio] %s theme=9e0 source=3U MQ_FIGHT13; existing combat modules retained\n",ok?"installed":"hook conflict");
            return 0;
        }
    }
    return 0;
}
static void shutdown_module(void){
    if(stop_event)SetEvent(stop_event);
    if(worker){WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=NULL;}
    const uint32_t rva[2]={SELECT,PLAY};
    for(unsigned i=0;i<2;i++)if(detour[i]&&get_hook(MAIN+rva[i])==detour[i])set_hook(MAIN+rva[i],0);
    if(stop_event){CloseHandle(stop_event);stop_event=NULL;}
}
MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api=1;
MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost*host,MhguEngineModule*out){
    if(!host||host->api!=1||!host->port_version||strcmp(host->port_version,"0.17.9"))return false;
    HMODULE exe=GetModuleHandleW(NULL);host_log=water_diagnostics_enabled()?host->log:NULL;
#define RESOLVE(v,s) do{*(FARPROC*)&v=GetProcAddress(exe,s);if(!v)return false;}while(0)
    RESOLVE(reg_hle,"hle_register");RESOLVE(get_hook,"fnhook_get");RESOLVE(set_hook,"fnhook_set");
    RESOLVE(room,"fnhook_room");RESOLVE(lookup,"dispatch_lookup");RESOLVE(original,"fnhook_call_original");
    stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);if(!stop_event)return false;
    worker=CreateThread(NULL,0,wait_ready,NULL,0,NULL);
    if(!worker){CloseHandle(stop_event);stop_event=NULL;return false;}
    out->name="3U Abyssal Lagiacrus and underwater ruins music";out->shutdown=shutdown_module;return true;
}
