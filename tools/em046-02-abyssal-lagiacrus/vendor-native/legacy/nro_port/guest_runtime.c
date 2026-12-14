/* Forge/ABI plumbing only; monster and table hooks remain in core/*.c. */
#ifdef MHGU_MONSTERS_NRO
enum { MAIN=0x200000u };
#include "../core/engine_module_api.h"
#endif
#include "../core/mhgu002_core.h"
#include <stdio.h>
#include <stdlib.h>
#include "build/code_sites.h"
#ifdef MHGU_MONSTERS_NRO
#include <windows.h>
#include "build/monsters_short_entries.h"
#include "../core/engine_module_api.h"
#endif

CoreRunner g_rt;
char g_romfs_002_dir[MAX_PATH];
uint32_t g_subsdk1_base, g_subsdk1_end;
bool g_mods_patched, g_nro_loaded, g_hooks_installed, g_reg_extended;

typedef struct GuestHook { GuestFn fn; uint32_t target, original, stub, words[2]; } GuestHook;
#ifdef MHGU_MONSTERS_NRO
#define GUEST_HOOK_CAPACITY 512u
#define GUEST_LOOKUP_CAPACITY 1024u
#else
#define GUEST_HOOK_CAPACITY 256u
#define GUEST_LOOKUP_CAPACITY 256u
#endif
static GuestHook hooks[GUEST_HOOK_CAPACITY];
static uint32_t hook_count;
static uint32_t active_slot;
static uint32_t veneer_count;
void mhgu_guest_note_veneer(void) { ++veneer_count; }
extern const uint32_t mhgu_hook_stubs[GUEST_HOOK_CAPACITY];
static uint32_t lookup_targets[GUEST_LOOKUP_CAPACITY];
static uint32_t lookup_count;
extern const uint32_t mhgu_lookup_stubs[GUEST_LOOKUP_CAPACITY];

/* Forge's mid-function installer is the public entry to interpreting a changed
 * game function. During synchronous onLoad, install a temporary mid-site hook
 * and put its two original words back immediately. No displaced instruction is
 * executed at another PC. The owning function remains registered/interpreted.
 * Probe positions come from the existing real function-entry table at build. */
void mhgu_guest_mark_interpreted(uint32_t rva) {
    for (uint32_t i=0; i<sizeof guest_code_sites/sizeof *guest_code_sites; i++) {
        if (guest_code_sites[i][0] != rva) continue;
        uint32_t pc=MAIN+guest_code_sites[i][1];
        uint32_t words[2]={g_rd32(pc),g_rd32(pc+4)};
        (void)forge_hook_create((void *)(uintptr_t)pc,(void *)(uintptr_t)pc,NULL);
        g_wr32(pc,words[0]); g_wr32(pc+4,words[1]);
        return;
    }
}
bool mhgu_guest_function_entry(uint32_t rva) {
    if (rva == 0x1f90u || rva == 0x1f9cu || rva == 0xdb70dcu) return true;
    for (uint32_t i=0; i<sizeof guest_code_sites/sizeof *guest_code_sites; i++)
        if (guest_code_sites[i][0] == rva) return guest_code_sites[i][1] == rva+4u;
    return false;
}

static bool caller_lr_passthrough(Cpu *c) {
    return hooks[active_slot].target==MAIN+0x152960u && c->r[14]==MAIN+0x48c41cu;
}
static void guest_dispatch(Cpu *c) {
    if(caller_lr_passthrough(c)){memcpy(c->pad,&c->pc,4);return;}
    arm_call_tramp((void *)(uintptr_t)c->pc, c);
}
void mhgu_guest_lookup_call(uint32_t idx, Cpu *c) {
    uint32_t saved_pc = c->pc;
    c->pc = lookup_targets[idx];
    guest_dispatch(c);
    c->pc = saved_pc;
}
static GuestFn guest_lookup(uint32_t pc) {
    if (!pc) return NULL;
    for (uint32_t i = 0; i < lookup_count; i++)
        if (lookup_targets[i] == pc) return (GuestFn)(uintptr_t)mhgu_lookup_stubs[i];
    if (lookup_count == GUEST_LOOKUP_CAPACITY) return NULL;
    uint32_t i = lookup_count++;
    lookup_targets[i] = pc;
    return (GuestFn)(uintptr_t)mhgu_lookup_stubs[i];
}
static uint32_t guest_register(const char *name, GuestFn fn) {
    (void)name;
    if (hook_count == GUEST_HOOK_CAPACITY) return 0;
    uint32_t i = hook_count++;
    hooks[i].fn = fn;
    hooks[i].stub = mhgu_hook_stubs[i];
    return hooks[i].stub;
}
static uint32_t guest_get(uint32_t target) {
#ifdef MHGU_MONSTERS_NRO
    uint32_t w = g_rd32(target);
    if (w == 0xe51ff004u) return g_rd32(target + 4u);
    if ((w & 0xfffff000u) == 0xe28ff000u) {
        uint32_t rot = ((w >> 8) & 15u) * 2u, imm = w & 255u;
        uint32_t off = rot ? (imm >> rot) | (imm << (32u - rot)) : imm;
        uint32_t veneer = target + 8u + off;
        if (g_rd32(veneer) == 0xe51ff004u) {
            uint32_t cur = g_rd32(veneer + 4u);
            for (uint32_t i = 0; i < hook_count; i++)
                if (hooks[i].stub == cur) return cur;
        }
    }
    return 0u;
#else
    for (uint32_t i = 0; i < hook_count; i++)
        if (hooks[i].target == target) return hooks[i].stub;
    return 0;
#endif
}
static bool guest_set(uint32_t target, uint32_t stub) {
    for (uint32_t i = 0; i < hook_count; i++) {
        GuestHook *h = hooks + i;
        if (h->stub != stub) continue;
        h->words[0]=g_rd32(target);h->words[1]=g_rd32(target+4);
#ifdef MHGU_MONSTERS_NRO
        /* Chain cleanly through 001-mhgu002-core's 1-word ADD-pc veneers
         * (Shen/Yama sites such as 0x0bf340, 0x2e846c, 0x09a828, 0x53b500, etc.)
         * without clobbering target+4 or breaking PC-relative veneers in Forge trampolines. */
        uint32_t word0=g_rd32(target);
        if((word0&0xfffff000u)==0xe28ff000u){
            uint32_t rot=((word0>>8)&15u)*2u, imm=word0&255u;
            uint32_t off=rot?(imm>>rot)|(imm<<(32u-rot)):imm;
            uint32_t veneer=target+8u+off;
            if(g_rd32(veneer)==0xe51ff004u){
                uint32_t prior=g_rd32(veneer+4u);
                g_wr32(veneer+4u,stub);
                h->target=target;h->original=prior;return true;
            }
        }
        /* Four-byte GU leaves use the same Forge patch entry
         * publication as core's short veneers, preserving the adjacent entry. */
        bool short_entry=false;
        for(unsigned k=0;k<sizeof short_entries/sizeof *short_entries;k++)short_entry|=target==short_entries[k];
        if(short_entry){
            extern uint8_t mhgu_guest_arena[];
            uint32_t *saved=(uint32_t *)(mhgu_guest_arena+16u*i);
            uint32_t word=g_rd32(target);
            if((word&0xff000000u)==0xea000000u){saved[0]=0xe51ff004u;saved[1]=target+8+(uint32_t)((int32_t)(word<<8)>>6);}
            else if((word&0xfffff000u)==0xe28ff000u){
                uint32_t rot=((word>>8)&15u)*2u, imm=word&255u;
                uint32_t off=rot?(imm>>rot)|(imm<<(32u-rot)):imm;
                saved[0]=0xe51ff004u;saved[1]=target+8u+off;
            }
            else if(word==0xe51ff004u){saved[0]=0xe51ff004u;saved[1]=g_rd32(target+4u);}
            else{saved[0]=word;saved[1]=0xe51ff004u;saved[2]=target+4;}
            uint32_t next=g_rd32(target+4),jump[2]={0xe51ff004u,stub};
            ForgePatch patch=forge_patch_create((void *)(uintptr_t)target,jump,8,true);
            g_wr32(target+4,next);
            if(!patch.enabled)return false;
            h->target=target;h->original=(uint32_t)(uintptr_t)saved;return true;
        }
#endif
        void *original = NULL;
        ForgeHook result = forge_hook_create((void *)(uintptr_t)target,
                                              (void *)(uintptr_t)stub, &original);
        if (!original || !result.trampoline) return false;
        h->target = target;
        h->original = (uint32_t)(uintptr_t)original;
        return true;
    }
    return false;
}
static void guest_original(Cpu *c, uint32_t target) {
    if(target==MAIN+0x3b8094u || target==MAIN+0x3b9e54u){
        memcpy(c->pad,&hooks[active_slot].original,4);return;
    }
    if(target==MAIN+0x152960u && caller_lr_passthrough(c)){
        memcpy(c->pad,&hooks[active_slot].original,4);return;
    }
#ifdef MHGU_MONSTERS_NRO
    if (hooks[active_slot].target==target) {
        arm_call_tramp((void *)(uintptr_t)hooks[active_slot].original,c); return;
    }
#endif
    for (uint32_t i = 0; i < hook_count; i++) {
        if (hooks[i].target == target) {
            arm_call_tramp((void *)(uintptr_t)hooks[i].original, c);
            return;
        }
    }
    if (target) arm_call_tramp((void *)(uintptr_t)target, c);
}
void mhgu_guest_dispatch(uint32_t slot, Cpu *c) {
    extern uint32_t forge_thread_getCurrentThreadHandle(void);
    uint32_t saved=active_slot; active_slot=slot;
    memset(c->pad,0,4);
    c->thread = (void *)(uintptr_t)forge_thread_getCurrentThreadHandle();
    c->pc = hooks[slot].stub;
    hooks[slot].fn(c);
    active_slot=saved;
}
bool mhgu_guest_code_word(uint32_t pc,uint32_t *word) {
    for(uint32_t i=0;i<hook_count;i++)if(hooks[i].target && pc>=hooks[i].target && pc<hooks[i].target+8u){
        *word=hooks[i].words[(pc-hooks[i].target)/4u];return true;
    }
    return false;
}
uint32_t mhgu_guest_register(const char *n,GuestFn f){return guest_register(n,f);}
bool mhgu_guest_set(uint32_t p,uint32_t f){return guest_set(p,f);}
uint32_t mhgu_guest_get(uint32_t p){return guest_get(p);}
GuestFn mhgu_guest_lookup(uint32_t p){return guest_lookup(p);}
void mhgu_guest_original(Cpu *c,uint32_t p){guest_original(c,p);}
void mhgu_guest_rt_dispatch(Cpu *c){guest_dispatch(c);}
bool mhgu_guest_room(uint32_t p,bool outer){(void)p;(void)outer;return true;}
uint32_t mhgu_guest_alloc(uint32_t n){return (uint32_t)(uintptr_t)malloc(n);}

/* 0.21.x keeps unrelocated IPS words in RAM. Resolve only the already-known
 * 001 ADD-pc relocation, using the detected live MOD0 base. 0.17.9's RAM word
 * already points into that live module, so it is deliberately left alone. */
static bool guest_code_word(uint32_t pc, uint32_t *w) {
    if (!g_subsdk1_base || (*w & 0xfffff000u) != 0xe28ff000u) return false;
    uint32_t rot = ((*w >> 8) & 15u) * 2u, imm = *w & 255u;
    uint32_t off = rot ? (imm >> rot) | (imm << (32u - rot)) : imm;
    uint32_t target = pc + 8u + off;
    if (target < 0x02915000u || target >= g_subsdk1_base) return false;
    off += g_subsdk1_base - 0x02915000u;
    for (uint32_t r = 0; r < 16; r++) {
        uint32_t v = r ? (off << (2*r)) | (off >> (32-2*r)) : off;
        if (v <= 255u) { *w = 0xe28ff000u | (r << 8) | v; return true; }
    }
    return false;
}

void mhgu_guest_log(const char *fmt, ...) {
    char text[512]; va_list ap; va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap); va_end(ap);
    forge_log(1, "%s", text);
}

__attribute__((visibility("default")))
void forge_onLoad(void *param) {
    uint8_t *p = param;
    memset(p, 0, 72);
#ifdef MHGU_MONSTERS_NRO
    memcpy(p+6,"MHGU 002 Monsters",18);
#else
    memcpy(p + 6, "MHGU 002 Core", 14);
    if (forge_mem_getMainTextAddr() != MAIN) {
        forge_log(3, "002: unsupported main text base"); return;
    }
    g_rt.log = mhgu_guest_log;
    g_rt.dispatch_lookup = guest_lookup;
    g_rt.rt_dispatch = guest_dispatch;
    g_rt.hle_register = guest_register;
    g_rt.fnhook_get = guest_get;
    g_rt.fnhook_set = guest_set;
    g_rt.fnhook_call_original = guest_original;
    g_rt.mods_code_word = guest_code_word;
    snprintf(g_romfs_002_dir, sizeof g_romfs_002_dir, "%s:/nativeNX/mhgu_002",
             forge_fs_getRomFsMountPoint());
    mhgu002_on_mods_patched();
    mhgu002_on_shen_nro_loaded();
    mhgu002_extend_reg_tables_once();
    if (!g_hooks_installed || !g_reg_extended)
        forge_log(3, "002: core startup incomplete");
#endif
}
#ifdef MHGU_MONSTERS_NRO
extern bool WaterStageAlias_entry(const MhguHost *,MhguEngineModule *);
extern bool WaterSwim_entry(const MhguHost *,MhguEngineModule *);
extern bool WaterAbyssal_entry(const MhguHost *,MhguEngineModule *);
extern bool WaterQuestAccess_entry(const MhguHost *,MhguEngineModule *);
extern bool CeadeusRuntime_entry(const MhguHost *,MhguEngineModule *);
extern bool DireMiralisRuntime_entry(const MhguHost *,MhguEngineModule *);
extern bool MorudomuntoRuntime_entry(const MhguHost *,MhguEngineModule *);
static uint32_t monsters_initialized;
__attribute__((visibility("default"))) void forge_onInit(void *param) {
    (void)param;
    MhguHost host={1,mhgu_guest_log,NULL,NULL,"Forge NRO"}; MhguEngineModule out={0};
#define INIT(module) do { if(!module##_entry(&host,&out)){forge_log(3,#module " initialization failed");return;} ++monsters_initialized; } while(0)
    INIT(WaterStageAlias); INIT(WaterSwim); INIT(WaterQuestAccess);
    INIT(WaterAbyssal); INIT(CeadeusRuntime);
    INIT(DireMiralisRuntime); INIT(MorudomuntoRuntime);
#undef INIT
    forge_log(1,"002: seven monster modules initialized synchronously, hooks=%u lookups=%u",hook_count,lookup_count);
}
__attribute__((visibility("default"))) uint32_t mhgu002_monsters_ready(void){return monsters_initialized;}
__attribute__((visibility("default"))) void forge_onUpdate(void) {}
HMODULE GetModuleHandleW(const wchar_t *name){(void)name;return (HMODULE)1;}
extern uint32_t mhgu002_resolve_site(uint32_t);
extern bool mhgu002_subsdk1_range(uint32_t *,uint32_t *);
FARPROC GetProcAddress(HMODULE module,const char *name){
    (void)module;
#define SYMBOL(n,f) if(!strcmp(name,n))return (FARPROC)f
    SYMBOL("dispatch_lookup",mhgu_guest_lookup); SYMBOL("hle_register",mhgu_guest_register);
    SYMBOL("fnhook_get",mhgu_guest_get); SYMBOL("fnhook_set",mhgu_guest_set);
    SYMBOL("fnhook_room",mhgu_guest_room); SYMBOL("fnhook_call_original",mhgu_guest_original);
    SYMBOL("rt_dispatch",mhgu_guest_rt_dispatch); SYMBOL("hle_alloc",mhgu_guest_alloc);
    SYMBOL("mhgu002_resolve_site",mhgu002_resolve_site); SYMBOL("mhgu002_subsdk1_range",mhgu002_subsdk1_range);
#undef SYMBOL
    return NULL;
}
#else
__attribute__((visibility("default"))) void forge_onInit(void *param) { (void)param; }
__attribute__((visibility("default"))) void forge_onUpdate(void) {
    static uint32_t ticks = 0;
    if (ticks < 5u && ++ticks == 5u) {
        mhgu002_install_deferred_09d6f8();
    }
}
MHGU_ENGINE_MODULE_EXPORT uint32_t mhgu002_guest_install_counts(void) {
    uint32_t installed=0;
    for (uint32_t i=0;i<hook_count;i++)
        if (hooks[i].target && hooks[i].original) ++installed;
    return (installed<<16) | veneer_count;
}
MHGU_ENGINE_MODULE_EXPORT bool mhgu002_core_ready(void) {
    uint32_t c = mhgu002_guest_install_counts();
    return g_nro_loaded && g_hooks_installed && g_reg_extended &&
           (c == ((88u<<16)|109u) || c == ((88u<<16)|110u));
}
/* The relocated Frontier SDK imports this legacy host barrier. All core
 * publication is synchronous in onLoad, before the SDK's onLoad is called. */
MHGU_ENGINE_MODULE_EXPORT uint32_t mhgu_sdk_runtime_wait_for_host(uint32_t unused) {
    (void)unused;
    return 0;
}
MHGU_ENGINE_MODULE_EXPORT bool mhgu002_subsdk1_range(uint32_t *base, uint32_t *end) {
    if (!g_subsdk1_base) return false;
    if (base) *base = g_subsdk1_base;
    if (end) *end = g_subsdk1_end;
    return true;
}
MHGU_ENGINE_MODULE_EXPORT uint32_t mhgu002_resolve_site(uint32_t rva) {
    uint32_t pc = MAIN + rva, w = g_rd32(pc);
    guest_code_word(pc, &w);
    if ((w & 0xfffff000u) != 0xe28ff000u) return 0;
    uint32_t r = ((w >> 8) & 15u)*2u, v = w & 255u;
    uint32_t a = pc + 8u + (r ? (v >> r) | (v << (32u-r)) : v);
    return g_rd32(a) == 0xe51ff004u ? g_rd32(a+4) : a;
}
#endif

/* Small freestanding libc surface needed by the unchanged C sources. */
void *memcpy(void *d, const void *s, size_t n) {
    uint8_t *a=d; const uint8_t *b=s; for (size_t i=0;i<n;i++) a[i]=b[i]; return d;
}
void *memset(void *d, int v, size_t n) { uint8_t *a=d; for (size_t i=0;i<n;i++) a[i]=(uint8_t)v; return d; }
int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *x=a,*y=b; for(size_t i=0;i<n;i++) if(x[i]!=y[i]) return x[i]-y[i]; return 0;
}
size_t strlen(const char *s) { size_t n=0; while(s[n]) n++; return n; }
int strcmp(const char *a,const char *b) { while(*a && *a==*b) a++,b++; return (uint8_t)*a-(uint8_t)*b; }
int _stricmp(const char *a,const char *b) {
    for (;;) { unsigned x=(uint8_t)*a++, y=(uint8_t)*b++;
        if(x>='A' && x<='Z') x+=32; if(y>='A' && y<='Z') y+=32;
        if(x!=y || !x) return (int)x-(int)y;
    }
}
char *strstr(const char *s,const char *t) {
    size_t n=strlen(t); if(!n) return (char *)s;
    for(;*s;s++) { size_t i=0; while(i<n && s[i] && s[i]==t[i]) i++; if(i==n) return (char *)s; } return NULL;
}
char *strrchr(const char *s,int c) { const char *p=NULL; do { if(*s==(char)c) p=s; } while(*s++); return (char *)p; }
static void output_char(char *dst,size_t cap,size_t *n,char c) { if(*n+1<cap) dst[*n]=c; ++*n; }
int vsnprintf(char *dst,size_t cap,const char *fmt,va_list ap) {
    size_t n=0;
    while(*fmt) {
        if(*fmt!='%') { output_char(dst,cap,&n,*fmt++); continue; }
        fmt++; unsigned width=0; char pad=' '; int prec=-1;
        if(*fmt=='0') pad='0',fmt++;
        while(*fmt>='0' && *fmt<='9') width=width*10+(unsigned)(*fmt++-'0');
        if(*fmt=='.') { fmt++; prec=0; while(*fmt>='0' && *fmt<='9') prec=prec*10+(int)(*fmt++-'0'); }
        while(*fmt=='l' || *fmt=='z') fmt++;
        char kind=*fmt++;
        if(kind=='s') { const char *s=va_arg(ap,const char *); if(!s) s="(null)"; while(*s) output_char(dst,cap,&n,*s++); }
        else if(kind=='%') output_char(dst,cap,&n,'%');
        else if(kind=='f' || kind=='g') {
            double dv=va_arg(ap,double);
            if(dv<0.0) { output_char(dst,cap,&n,'-'); dv=-dv; }
            int p=(prec>=0 && prec<=6)?prec:3;
            uint32_t scale=1; for(int i=0;i<p;i++) scale*=10u;
            uint64_t scaled=(uint64_t)(dv*(double)scale+0.5);
            uint32_t iv=(uint32_t)(scaled/scale), fv=(uint32_t)(scaled%scale);
            char b[32]; unsigned k=0;
            do { b[k++]="0123456789"[iv%10u]; iv/=10u; } while(iv);
            while(k) output_char(dst,cap,&n,b[--k]);
            if(p>0) {
                output_char(dst,cap,&n,'.');
                for(int i=p-1;i>=0;i--) { b[i]="0123456789"[fv%10u]; fv/=10u; }
                for(int i=0;i<p;i++) output_char(dst,cap,&n,b[i]);
            }
        }
        else if(kind=='u' || kind=='x' || kind=='X' || kind=='d' || kind=='p') {
            uint32_t v=va_arg(ap,uint32_t); unsigned base=(kind=='x'||kind=='X'||kind=='p')?16:10; char b[32]; unsigned k=0;
            if(kind=='d' && (int32_t)v<0) output_char(dst,cap,&n,'-'),v=0u-v;
            do { b[k++]="0123456789abcdef"[v%base]; v/=base; } while(v);
            while(width>k) output_char(dst,cap,&n,pad),width--;
            while(k) output_char(dst,cap,&n,b[--k]);
        }
    }
    if(cap) dst[n<cap?n:cap-1]=0; return (int)n;
}
int snprintf(char *d,size_t n,const char *fmt,...) { va_list ap; va_start(ap,fmt); int r=vsnprintf(d,n,fmt,ap); va_end(ap); return r; }

FILE *fopen(const char *path,const char *mode) {
    (void)mode; char normalized[2*MAX_PATH]; size_t n=strlen(path);
    if(n>=sizeof normalized) return NULL;
    for(size_t i=0;i<=n;i++) normalized[i]=path[i]=='\\'?'/':path[i];
    FILE *f=malloc(sizeof *f); if(!f) return NULL;
    if(!forge_fs_openFile(normalized,1,&f->handle)) { free(f); return NULL; }
    if(!forge_fs_getFileSize(f->handle,&f->size)) { forge_fs_closeFile(f->handle); free(f); return NULL; }
    f->pos=0; return f;
}
int fseek(FILE *f,long off,int origin) { f->pos=(origin==SEEK_END?f->size:0)+off; return 0; }
long ftell(FILE *f) { return (long)f->pos; }
size_t fread(void *out,size_t size,size_t count,FILE *f) {
    size_t n=size*count; if(f->pos<0 || f->pos+(int64_t)n>f->size) return 0;
    if(!forge_fs_readFile(f->handle,f->pos,out,n)) return 0;
    f->pos+=n; return count;
}
int fclose(FILE *f) { forge_fs_closeFile(f->handle); free(f); return 0; }

void qsort(void *base,size_t count,size_t size,int (*compare)(const void *,const void *)) {
    uint8_t *a=base;
    for(size_t i=1;i<count;i++)for(size_t j=i;j && compare(a+(j-1)*size,a+j*size)>0;j--)
        for(size_t k=0;k<size;k++){uint8_t v=a[(j-1)*size+k];a[(j-1)*size+k]=a[j*size+k];a[j*size+k]=v;}
}
