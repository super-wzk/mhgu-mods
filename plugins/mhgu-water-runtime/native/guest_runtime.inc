typedef struct GuestHook { GuestFn fn; uint32_t target, original, stub, words[2]; } GuestHook;
#ifdef MHGU_MONSTERS_NRO
#define GUEST_HOOK_CAPACITY 512u
#define GUEST_LOOKUP_CAPACITY 1024u
#else
#define GUEST_HOOK_CAPACITY 256u
#define GUEST_LOOKUP_CAPACITY 256u
#endif
static GuestHook hooks[GUEST_HOOK_CAPACITY];
/* Only physical monster entries may tail-return. Never bypass a nested
 * shared-next call, where a provider can still have work after GU returns. */
static bool monster_entry[GUEST_HOOK_CAPACITY];
extern bool water_rt_confirmed_land(void);
_Static_assert(offsetof(Cpu, pad) == 128, "arm_cpu_bridge tail PC");
static uint32_t hook_count;
static uint32_t active_slot;
extern const uint32_t mhgu_hook_stubs[GUEST_HOOK_CAPACITY];
static uint32_t lookup_targets[GUEST_LOOKUP_CAPACITY];
static uint32_t lookup_count;
extern const uint32_t mhgu_lookup_stubs[GUEST_LOOKUP_CAPACITY];

static void guest_dispatch(Cpu *c) {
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
        if (lookup_targets[i] == pc) return (GuestFn)((uintptr_t)mhgu_lookup_stubs + mhgu_lookup_stubs[i]);
    if (lookup_count == GUEST_LOOKUP_CAPACITY) return NULL;
    uint32_t i = lookup_count++;
    lookup_targets[i] = pc;
    return (GuestFn)((uintptr_t)mhgu_lookup_stubs + mhgu_lookup_stubs[i]);
}
static uint32_t guest_register(const char *name, GuestFn fn) {
    (void)name;
    if (hook_count == GUEST_HOOK_CAPACITY) return 0;
    uint32_t i = hook_count++;
    hooks[i].fn = fn;
    hooks[i].stub = (uintptr_t)mhgu_hook_stubs + mhgu_hook_stubs[i];
    return hooks[i].stub;
}
uint32_t mhgu_guest_register_monster(const char *name, GuestFn fn) {
    uint32_t i = hook_count;
    uint32_t stub = guest_register(name, fn);
    if (stub) monster_entry[i] = true;
    return stub;
}
/* Wrap the existing water callback in-place. The previous C function
 * takes Cpu*, not a guest PC. Native original always remains the same. */
GuestFn water_outer(uint32_t pc,GuestFn fn) {
    for(uint32_t i=0;i<hook_count;i++) if(hooks[i].target==pc){
        monster_entry[i] = false;
        GuestFn old=hooks[i].fn;hooks[i].fn=fn;return old;
    }
    return NULL;
}
static uint32_t guest_get(uint32_t target) {
    if (g_rd32(target) == 0xe51ff004u) return g_rd32(target+4u);
    return 0;
}

/* 5.0: Estrellian owns the 3BCAC4 entry. Its trampoline or the native
 * entry already pushed 6 words and set r6=r3. Rebuild the original
 * six-argument frame for the unchanged WaterQuestAccess callback.
 * The native fallback below never re-enters Estrellian or this site. */
static uint32_t water50_entry_stub __attribute__((used));
__attribute__((naked)) static void water50_entry_local(void) {
    __asm__ volatile(
        "pop {r4-r7,fp,lr}\n"
        "ldr ip,1f\n"
        "0: ldr pc,[pc,ip]\n"
        "1: .word water50_entry_stub-(0b+8)\n");
}
__attribute__((naked)) static void water50_entry_native(void) {
    __asm__ volatile(
        "push {r4-r7,fp,lr}\n"
        "mov r6,r3\n"
        "cmp r1,#0\n"
        "ldreq pc,1f\n"
        "ldr pc,2f\n"
        "1: .word 0x005bcde8\n"
        "2: .word 0x005bcad4\n");
}
static bool guest_set(uint32_t target, uint32_t stub) {
    for (uint32_t i=0; i<hook_count; i++) {
        GuestHook *h = &hooks[i];
        if (h->stub != stub || h->target) continue;
        if (guest_get(target)) return false;
        h->words[0]=g_rd32(target); h->words[1]=g_rd32(target+4);
        if (target == 0x005bcaccu) {
            if (h->words[0]!=0xe3510000u || h->words[1]!=0x0a0000c4u) return false;
            water50_entry_stub=stub;
            h->target=target;
            h->original=(uint32_t)(uintptr_t)water50_entry_native;
            ForgeHook installed=forge_hook_create((void *)(uintptr_t)target,
                                                  (void *)water50_entry_local,NULL);
            return installed.target==target &&
                guest_get(target)==(uint32_t)(uintptr_t)water50_entry_local;
        }
        void *original=NULL;
        ForgeHook installed=forge_hook_create((void *)(uintptr_t)target,
                                              (void *)(uintptr_t)stub, &original);
        h->target=target; h->original=(uint32_t)(uintptr_t)original;
        return original && installed.trampoline && installed.target==target && guest_get(target)==stub;
    }
    return false;
}
static void guest_original(Cpu *c, uint32_t target) {
    /* Two PC-relative prologues in GU 1.4. Use the branch target / literal
     * in the original image even when the core failed after stub creation. */
    if (target==0x200000u+0x13f2b0u) {
        arm_call_tramp((void *)(uintptr_t)(0x200000u+0x12ad80u),c);return;
    }
    if (target==0x200000u+0x502484u) {
        c->r[1]=target+12+g_rd32(target+20);
        c->r[0]=*(const uint16_t *)(uintptr_t)(c->r[1]+(c->r[0]<<1));return;
    }
    for (uint32_t i=0; i<hook_count; i++) {
        if (hooks[i].target==target) {
            arm_call_tramp((void *)(uintptr_t)hooks[i].original,c); return;
        }
    }
    if (target) arm_call_tramp((void *)(uintptr_t)target,c);
}
void mhgu_guest_dispatch(uint32_t slot, Cpu *c) {
    extern bool water_core_ready(void);
    /* The bridge restores entry SP, LR, flags and VFP registers before
     * branching to this saved Forge trampoline. Do not call the patched
     * address, skip its prologue, or execute the normal dispatcher as well. */
    if (monster_entry[slot] && hooks[slot].original && water_rt_confirmed_land()) {
        memcpy(c->pad, &hooks[slot].original, sizeof(uint32_t));
        return;
    }
    uint32_t saved=active_slot; active_slot=slot;
    memset(c->pad,0,4);
    /* Same GU nn::os::GetCurrentThread import as SDK service::on_game_thread. */
    c->thread = ((void *(*)(void))(uintptr_t)(0x200000u+0x13effd4u))();
    c->pc = hooks[slot].stub;
    if (hooks[slot].target && !water_core_ready()) guest_original(c,hooks[slot].target);
    else hooks[slot].fn(c);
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
void mhgu_guest_call_tramp(const void *target, Cpu *c) {
    if (target) arm_call_tramp((void *)target, c);
}
bool mhgu_guest_room(uint32_t p,bool outer){(void)p;(void)outer;return hook_count<GUEST_HOOK_CAPACITY;}
uint32_t mhgu_guest_alloc(uint32_t n){return (uint32_t)(uintptr_t)malloc(n);}

void mhgu_guest_log_str(const char *text) {
    if (text) forge_log(1, "%s", text);
}

void mhgu_guest_log(const char *fmt, ...) {
    char text[512]; va_list ap; va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap); va_end(ap);
    forge_log(1, "%s", text);
}


/* Only finite game-scale angles are supplied to lroundf by the controllers. */
long lroundf(float value) {
    return (long)(value >= 0.0f ? value + 0.5f : value - 0.5f);
}
int abs(int value) { return value < 0 ? -value : value; }
int strncmp(const char *left, const char *right, size_t size) {
    for (size_t i = 0; i < size; i++) {
        unsigned a = (unsigned char)left[i], b = (unsigned char)right[i];
        if (a != b) return (int)a - (int)b;
        if (!a) break;
    }
    return 0;
}

/* This NRO has abort-only panic handling and no EHABI personality. */
__attribute__((noreturn, visibility("hidden"))) void __aeabi_unwind_cpp_pr0(void) {
    __builtin_trap();
}
