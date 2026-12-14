/* Bounded observation of real host draws. No material, light or draw-water_capture_state writes.
 * Files are written by a water_capture_worker, never by the render thread. */
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine_module_api.h"

#include "water_capture_layout_r34.h"
#include "lighting_capture_r37.h"

enum { GENERAL_LIMIT=0, LIMIT=64, UB_BYTES=1024, UB_SLOTS=36 };
typedef struct __attribute__((packed)) Record {
    uint64_t frame,vb,vs,fs;
    uint32_t number,beam,indexed,area;
    uint32_t water,kind,hunter,renderer_mode;float hunter_xyz[3];
    uint8_t water_capture_state[TRACE_ST_BYTES],program[TRACE_NVNPROGRAM_BYTES],command[TRACE_CMDREC_BYTES];
    uint8_t vertices[64],target[TRACE_NVNTEXTURE_BYTES];
    uint8_t textures[32][TRACE_NVNTEXTURE_BYTES];
    uint8_t bone_texture[TRACE_NVNTEXTURE_BYTES];
    uint32_t constant_lengths[2];uint8_t constants[2][256];
    uint32_t lengths[UB_SLOTS];
    uint8_t uniforms[UB_SLOTS][UB_BYTES];
} Record;
typedef void (*Draw)(void*,bool);
static Draw draw_original;
static uint8_t *water_capture_exe,*water_capture_entry,*water_capture_trampoline,*water_capture_state;
static uint64_t (*frame_counter)(void);
static Record *records;
static volatile LONG published,enabled;
static unsigned branch_counts[2][2][3];
static uint64_t branch_first_frame[2][2];
static uint64_t skin_vs[128];static volatile LONG skin_vs_count;
static volatile LONG capture_area,capture_water;
static uint64_t seen_draws[1024];
static HANDLE water_capture_stop_event,water_capture_worker;
static void (*log_line)(const char*,...);
static char directory[1024];
static char source_archive[1024];
static uint64_t read64(const void *p){uint64_t v;memcpy(&v,p,8);return v;}
static uint32_t read32(const void *p){uint32_t v;memcpy(&v,p,4);return v;}
static bool read_guest(uint64_t address,void *dst,size_t bytes) {
    SIZE_T got=0;
    return address>=4096 && address+bytes<=UINT64_C(0x100000000) &&
        ReadProcessMemory(GetCurrentProcess(),(void*)(UINT64_C(0x10000000000)+address),dst,bytes,&got) && got==bytes;
}
static uint32_t guest_word(uint32_t address){uint32_t v=0;read_guest(address,&v,4);return v;}
/* compile_program (host 1524CE..1524F6) frees ShaderInfo.msl after
 * compilation. load_program (152A10) reloads precisely this saved slice.
 * Called only by the writer thread, never from a draw. */
static char *archived_source(const uint8_t *p,unsigned stage){
    uint32_t length=read32(p+(stage?TRACE_PROG_FLEN:TRACE_PROG_VLEN));
    if(!p[TRACE_PROG_SRC_SAVED] || !length)return NULL;
    uint64_t offset=read32(p+TRACE_PROG_SRC_OFF);
    if(stage)offset+=read32(p+TRACE_PROG_VLEN);
    FILE *f=fopen(source_archive,"rb");if(!f)return NULL;
    char *s=malloc((size_t)length+1);
    bool ok=s && !_fseeki64(f,(int64_t)offset,SEEK_SET) && fread(s,1,length,f)==length;
    fclose(f);if(!ok){free(s);return NULL;}s[length]=0;return s;
}
static bool private_water(void) {
    uint32_t cm=guest_word(0x200000+0x2126504),camera=cm?guest_word(cm+84):0;
    uint32_t bits=camera?guest_word(camera+68):0;float eye_y;memcpy(&eye_y,&bits,4);
    if(!camera)return false;
    uint32_t stage=guest_word(0x200000+0x188ca48),q=guest_word(0x200000+0x188ae38);
    uint32_t id=q?guest_word(q+0xd68):0;
    if(!id){q=guest_word(0x200000+0x188ad90);id=q?guest_word(q+0xe0):0;}
    uint32_t manager=guest_word(0x200000+0x1885b58),hunter=manager?guest_word(manager+28):0;
    unsigned area=hunter?guest_word(hunter+0x1054)&255:255;
    bool active=id==298 && stage && (guest_word(stage+0x48)&255)==1 && area<2;
    if(active){InterlockedExchange(&capture_area,area);InterlockedExchange(&capture_water,area==1 && eye_y<0);}
    return active;
}
static void find_skin_programs(void){
    /* Read the actual compiled VS, rather than guessing from material names.
     * These are skinned-object candidates; actor transform/bone texture in
     * the captured draw distinguishes the hunter from a companion. */
    uint8_t *table=water_capture_exe+TRACE_PROG_TAB;
    static uint64_t inspected[16384];
    for(unsigned i=0;i<16384 && skin_vs_count<128;i++){
        if(!read64(table+i*16))continue;
        uint8_t *p=(uint8_t*)(uintptr_t)read64(table+i*16+8);
        if(!p || read32(p+TRACE_PROG_STATE)!=1)continue;
        if(inspected[i]==(uint64_t)(uintptr_t)p)continue;
        uint64_t vs=read64(p+TRACE_PROG_CODE);bool seen=false;
        for(LONG j=0;j<skin_vs_count;j++)if(skin_vs[j]==vs){seen=true;break;}
        if(seen)continue;
        char *source=archived_source(p,0);
        bool skinned=source && strstr(source,"in uvec4 a3;") && strstr(source,"textureLod(t0,");
        if(source)inspected[i]=(uint64_t)(uintptr_t)p;
        free(source);if(!skinned)continue;
        LONG n=skin_vs_count;skin_vs[n]=vs;InterlockedExchange(&skin_vs_count,n+1);
    }
}
static void collect(void *command,bool indexed) {
    if(!enabled || published>=LIMIT || read32(water_capture_state+TRACE_ST_NATTRIB)<3)return;
    /* Depth/shadow submissions used the entire terrain quota before the
     * first colour draw. Observe the real RtState count, not format guesses. */
    if(!read32(water_capture_state+TRACE_ST_NCOLOR))return;
    unsigned binding=(read32(water_capture_state+TRACE_ST_ATTRIB)>>8)&31;
    if(binding>=16)return;
    uint64_t vb=read64(water_capture_state+TRACE_ST_VBUF+binding*16),size=read64(water_capture_state+TRACE_ST_VBUF+binding*16+8);
    uint8_t *program=(uint8_t*)(uintptr_t)read64(water_capture_state+TRACE_ST_PROGRAM);
    if(!program)return;
    uint64_t vs=read64(program+TRACE_NVNSHADERSTAGE_CODE_ADDR);
    uint64_t fs=read64(program+TRACE_NVNSHADERSTAGE_BYTES+TRACE_NVNSHADERSTAGE_CODE_ADDR);
    unsigned area=(unsigned)capture_area,water=(unsigned)capture_water;
    uint64_t frame=frame_counter();
    if(!branch_first_frame[area][water])branch_first_frame[area][water]=frame;
    if(frame-branch_first_frame[area][water]>180)return;
    uint8_t prefix[64]={0};size_t bytes=size<64?(size_t)size:64;
    if(bytes<16 || !read_guest(vb,prefix,bytes))return;
    unsigned beam=0,kind=0;
    for(unsigned i=0;i<sizeof trace_beams/sizeof trace_beams[0];i++)if(!memcmp(prefix,trace_beams[i],16)){beam=i+1;break;}
    if(!beam){
        kind=1;
        for(unsigned i=0;i<sizeof trace_land/sizeof trace_land[0];i++)
            if(trace_land[i].area==area && !memcmp(prefix,trace_land[i].prefix,16)){beam=i+1;break;}
    }
    if(!beam){
        kind=2;
        for(LONG i=0;i<skin_vs_count;i++)if(skin_vs[i]==vs){beam=1;break;}
    }
    if(!beam || branch_counts[area][water][kind]>=8)return;
    uint64_t key=UINT64_C(0xcbf29ce484222325);
    /* The two sides share VB/program/blend. Keep their indexed ranges apart. */
    uint64_t words[]={vb,vs,fs,read64(water_capture_state+TRACE_ST_BLEND),water_capture_state[TRACE_ST_COLOR_STATE],
        read64((const uint8_t*)command+24),read64((const uint8_t*)command+32),area,water,kind};
    for(unsigned i=0;i<sizeof words/sizeof words[0];i++)key=(key^words[i])*UINT64_C(0x100000001b3);
    if(!key)key=1;
    unsigned slot=(unsigned)(key^(key>>32))&1023,tries=0;
    while(seen_draws[slot] && seen_draws[slot]!=key && ++tries<1024)slot=(slot+1)&1023;
    if(seen_draws[slot]==key || tries==1024)return;
    seen_draws[slot]=key;
    unsigned n=(unsigned)published;
    Record *r=records+n;
    r->frame=frame;r->vb=vb;r->vs=vs;r->fs=fs;
    r->number=n;r->beam=beam;r->indexed=indexed;r->area=area;r->water=water;r->kind=kind;
    uint32_t manager=guest_word(0x200000+0x1885b58);
    r->hunter=manager?guest_word(manager+28):0;
    if(r->hunter)read_guest(r->hunter+0x40,r->hunter_xyz,12);
    uint32_t renderer=guest_word(0x200000+0x2126ad0);
    r->renderer_mode=renderer?guest_word(renderer+0x318)&255:0;
    memcpy(r->water_capture_state,water_capture_state,sizeof r->water_capture_state);memcpy(r->program,program,sizeof r->program);
    memcpy(r->command,command,sizeof r->command);memcpy(r->vertices,prefix,64);
    void *target=(void*)(uintptr_t)read64(water_capture_state);
    if(target)memcpy(r->target,target,sizeof r->target);
    for(unsigned stage=0;stage<2;stage++){
        const uint8_t *shader=program+stage*TRACE_NVNSHADERSTAGE_BYTES;
        uint64_t address=read64(shader+TRACE_NVNSHADERSTAGE_CODE_ADDR);
        uint32_t offset=read32(shader+TRACE_NVNSHADERSTAGE_CONST_OFFSET);
        uint32_t length=read32(shader+TRACE_NVNSHADERSTAGE_CONST_SIZE);
        if(length>256)length=256;
        if(length && read_guest(address+offset,r->constants[stage],length))r->constant_lengths[stage]=length;
    }
    const uint8_t *pool=(const uint8_t*)(uintptr_t)read64(water_capture_state+TRACE_ST_TPOOL);
    if(pool){
        const uint8_t *entries=(const uint8_t*)(uintptr_t)read64(pool+16);
        uint32_t count=read32(pool+8);
        if(entries)for(unsigned slot=0;slot<33;slot++){
            /* Slot32 records the actual VS bone palette, not an FS texture. */
            uint64_t handle=read64(water_capture_state+TRACE_ST_TEX+(slot==32?0:32*8+slot*8));
            uint32_t tic=(uint32_t)handle&0xfffff;
            if(handle && tic<count){
                const void *texture=(const void*)(uintptr_t)read64(entries+40*tic);
                if(texture)memcpy(slot==32?r->bone_texture:r->textures[slot],texture,TRACE_NVNTEXTURE_BYTES);
            }
        }
    }
    for(unsigned i=0;i<UB_SLOTS;i++) {
        const uint8_t *range=water_capture_state+TRACE_ST_UBUF+16*i;
        uint64_t address=read64(range),length=read64(range+8);
        size_t take=length<UB_BYTES?(size_t)length:UB_BYTES;
        if(take && read_guest(address,r->uniforms[i],take))r->lengths[i]=(uint32_t)take;
    }
    branch_counts[area][water][kind]++;
    InterlockedExchange(&published,(LONG)n+1);
}
static void trace_draw(void *command,bool indexed){collect(command,indexed);draw_original(command,indexed);}
static void jump(uint8_t *at,void *to){const uint8_t op[]={0xff,0x25,0,0,0,0};memcpy(at,op,6);memcpy(at+6,&to,8);}

static void save_programs(const Record *r) {
    /* A code pair can have several native variants. Save their cache keys and
     * source so the captured attributes/target/alpha test select the actual one. */
    static uint64_t saved[512];static unsigned nsaved;
    uint8_t *table=water_capture_exe+TRACE_PROG_TAB;
    for(unsigned i=0;i<16384;i++) {
        if(!read64(table+i*16))continue;
        uint8_t *p=(uint8_t*)(uintptr_t)read64(table+i*16+8);
        if(!p || read32(p+TRACE_PROG_STATE)!=1 || read64(p+TRACE_PROG_CODE)!=r->vs || read64(p+TRACE_PROG_CODE+8)!=r->fs)continue;
        uint64_t key=read64(p+TRACE_PROG_CK);bool seen=false;
        for(unsigned j=0;j<nsaved;j++)if(saved[j]==key){seen=true;break;}
        if(seen || nsaved==512)continue;
        saved[nsaved++]=key;
        char path[1200];snprintf(path,sizeof path,"%s/program-%016llx.bin",directory,(unsigned long long)key);
        FILE *f=fopen(path,"wb");if(f){fwrite(p,1,TRACE_PROG_BYTES,f);fclose(f);}
        for(unsigned stage=0;stage<2;stage++) {
            uint8_t *info=(uint8_t*)(uintptr_t)read64(p+stage*8);
            char *source=archived_source(p,stage);
            if(info){
                snprintf(path,sizeof path,"%s/shader-info-%016llx.%s.bin",directory,(unsigned long long)key,stage?"fs":"vs");
                f=fopen(path,"wb");if(f){fwrite(info,1,TRACE_SHADERINFO_BYTES,f);fclose(f);}
            }
            if(!source)continue;
            snprintf(path,sizeof path,"%s/program-%016llx.%s",directory,(unsigned long long)key,stage?"fs":"vs");
            f=fopen(path,"wb");if(f){fwrite(source,1,strlen(source),f);fclose(f);}free(source);
        }
    }
}
static DWORD WINAPI write_records(void *unused) {
    (void)unused;FILE *f=NULL;unsigned written=0,stable=0;bool last=false;
    for(;;) {
        bool stopping=WaitForSingleObject(water_capture_stop_event,500)!=WAIT_TIMEOUT;
        bool active=!stopping && private_water();
        stable=active?stable+1:0;
        if(active && stable>=6 && published<LIMIT)find_skin_programs();
        if(stable==6){InterlockedExchange(&enabled,1);if(log_line)log_line("[TaintedWaterDraw] armed private_quest land_water_skinned_terrain=1 bounded_unique_draws=%u no_visual_changes=1\n",LIMIT);}
        if(!active)InterlockedExchange(&enabled,0);
        unsigned n=(unsigned)InterlockedCompareExchange(&published,0,0);
        if(n>written && !f) {
            char path[1200];snprintf(path,sizeof path,"%s/scene-draws.bin",directory);
            f=fopen(path,"wb");
            if(f){uint32_t header[4]={0x35375457,3,sizeof(Record),UB_BYTES};fwrite(header,1,sizeof header,f);}
            else {InterlockedExchange(&enabled,0);if(log_line)log_line("[TaintedWaterDraw] cannot_write_capture\n");break;}
        }
        for(;written<n;written++) {
            Record *r=records+written;fwrite(r,1,sizeof *r,f);save_programs(r);
            if(log_line)log_line("[TaintedWaterDraw] draw=%u beam=%u frame=%llu vb=%llx vs=%llx fs=%llx blend_enable=%u blend=(%u,%u,%u,%u) target_format=%u\n",
                written,r->beam,(unsigned long long)r->frame,(unsigned long long)r->vb,(unsigned long long)r->vs,(unsigned long long)r->fs,
                r->water_capture_state[TRACE_ST_COLOR_STATE]&1,r->water_capture_state[TRACE_ST_BLEND],r->water_capture_state[TRACE_ST_BLEND+1],r->water_capture_state[TRACE_ST_BLEND+2],r->water_capture_state[TRACE_ST_BLEND+3],read32(r->target+TRACE_NVNTEXTURE_FORMAT));
        }
        if(f)fflush(f);
        if(last && !active && log_line)log_line("[TaintedWaterDraw] records_saved=%u bytes=%llu\n",written,(unsigned long long)written*sizeof(Record));
        last=active;
        if(stopping)break;
    }
    if(f)fclose(f);return 0;
}
static void shutdown_trace(void) {
    InterlockedExchange(&enabled,0);
    if(water_capture_stop_event)SetEvent(water_capture_stop_event);
    if(water_capture_worker){WaitForSingleObject(water_capture_worker,INFINITE);CloseHandle(water_capture_worker);water_capture_worker=NULL;}
    if(water_capture_trampoline){DWORD old,ignore;VirtualProtect(water_capture_entry,19,PAGE_EXECUTE_READWRITE,&old);memcpy(water_capture_entry,trace_prefix,19);VirtualProtect(water_capture_entry,19,old,&ignore);FlushInstructionCache(GetCurrentProcess(),water_capture_entry,19);VirtualFree(water_capture_trampoline,0,MEM_RELEASE);water_capture_trampoline=NULL;}
    if(water_capture_stop_event){CloseHandle(water_capture_stop_event);water_capture_stop_event=NULL;}
    if(records){VirtualFree(records,0,MEM_RELEASE);records=NULL;}
}

static bool water_capture_start(const MhguHost *host,MhguEngineModule *out) {
    if(!host || host->api!=1 || strcmp(host->port_version,"0.17.9"))return false;
    water_capture_exe=(uint8_t*)GetModuleHandleW(NULL);water_capture_entry=water_capture_exe+TRACE_DRAW;water_capture_state=water_capture_exe+TRACE_ST;
    if(memcmp(water_capture_entry,trace_prefix,19))return false;
    log_line=host->log;SYSTEMTIME utc;GetSystemTime(&utc);
    snprintf(directory,sizeof directory,"%s/capture-%04u%02u%02u-%02u%02u%02u-%lu",host->module_dir,
        utc.wYear,utc.wMonth,utc.wDay,utc.wHour,utc.wMinute,utc.wSecond,GetCurrentProcessId());CreateDirectoryA(directory,NULL);
    GetModuleFileNameA(NULL,source_archive,sizeof source_archive);
    char *slash=strrchr(source_archive,'\\');if(slash)strcpy(slash+1,"cache/programs.src");
    frame_counter=(void*)(water_capture_exe+TRACE_VK_FRAME_COUNTER);
    records=VirtualAlloc(NULL,sizeof(Record)*LIMIT,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    water_capture_stop_event=CreateEventW(NULL,TRUE,FALSE,NULL);
    water_capture_trampoline=VirtualAlloc(NULL,33,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!records || !water_capture_stop_event || !water_capture_trampoline){shutdown_trace();return false;}
    memcpy(water_capture_trampoline,trace_prefix,19);jump(water_capture_trampoline+19,water_capture_entry+19);
    DWORD old,ignore;VirtualProtect(water_capture_trampoline,33,PAGE_EXECUTE_READ,&old);
    draw_original=(Draw)water_capture_trampoline;VirtualProtect(water_capture_entry,19,PAGE_EXECUTE_READWRITE,&old);
    jump(water_capture_entry,(void*)trace_draw);memset(water_capture_entry+14,0x90,5);VirtualProtect(water_capture_entry,19,old,&ignore);FlushInstructionCache(GetCurrentProcess(),water_capture_entry,19);
    water_capture_worker=CreateThread(NULL,0,write_records,NULL,0,NULL);
    if(!water_capture_worker){shutdown_trace();return false;}
    if(log_line)log_line("[TaintedWaterDraw] r75 installed actual_draw_state=1 cap=%u uniform_bytes_per_slot=%u writer_thread=1 path=%s\n",LIMIT,UB_BYTES,directory);
    out->name="T002 bounded underwater material draw capture";out->shutdown=shutdown_trace;return true;
}
