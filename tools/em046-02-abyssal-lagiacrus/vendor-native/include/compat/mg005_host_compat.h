#pragma once
#include <windows.h>
#include <string.h>
#include "engine_module_api.h"

/* Release names are diagnostic, not an ABI. Require the interfaces consumed
 * below and the observed Cpu.pc read at +64. Loader/shader detours have their
 * own complete instruction signatures; guest IPS signatures remain intact.
 * This accepts compatible builds, not arbitrary future interface changes. */
static bool mg005_host_0211;
static bool (*mg005_mods_code_word)(uint32_t,uint32_t*);
static uint32_t mg005_effective_word(uint32_t pc,uint32_t word) {
#ifdef MHGU_GUEST_NRO
    mhgu_guest_code_word(pc,&word);
#else
    if(mg005_mods_code_word)mg005_mods_code_word(pc,&word);
#endif
    return word;
}
static bool mg005_accept_host(const MhguHost *host, MhguEngineModule *out,
                              const char *module) {
    if (!host || !out || host->api < 1) return false;
    HMODULE exe=GetModuleHandleW(NULL);
    static const char *required[]={"dispatch_lookup","hle_register","hle_alloc",
        "fnhook_get","fnhook_set","fnhook_room","fnhook_call_original","rt_dispatch"};
    for(unsigned i=0;i<sizeof required/sizeof *required;i++)
        if(!GetProcAddress(exe,required[i])) {
            if(host->log)host->log("[MG005:%s] refused: required interface %s missing\n",module,required[i]);
            return false;
        }
    uint8_t code[40];SIZE_T got=0;bool pc64=false;
    FARPROC dispatch=GetProcAddress(exe,"rt_dispatch");
    if(ReadProcessMemory(GetCurrentProcess(),(void*)dispatch,code,sizeof code,&got) && got==sizeof code)
        for(unsigned i=0;i+3<=sizeof code;i++)
            if(code[i]==0x8b && code[i+1]==0x71 && code[i+2]==0x40)pc64=true;
    if(!pc64) {
        if(host->log)host->log("[MG005:%s] refused: unrecognized Cpu.pc dispatch interface\n",module);
        return false;
    }
    *(FARPROC*)&mg005_mods_code_word=GetProcAddress(exe,"mods_code_word");
    mg005_host_0211=mg005_mods_code_word!=NULL;
    if (host->log) host->log("[MG005:%s] host=%s interfaces accepted (IPS decoder=%s); hook installation pending\n",
        module,host->port_version?host->port_version:"unknown",mg005_host_0211?"export":"memory");
    return true;
}
