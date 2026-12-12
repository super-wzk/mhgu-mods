/* The SDK owns the common monster destructor. Each registered Abyssal
 * vtable overrides its two Lagiacrus entry points for private resources. */
#include "WaterAbyssal.c"
extern uint32_t ce_shell_root(uint32_t);
extern uint32_t ce_theme(uint32_t);
extern bool ce_music_active(void);

typedef void (*MonsterDestructor)(uint32_t);
static void initialize_actor(uint32_t);

static MonsterDestructor saved_destructors[2];
static uint32_t destroying_actor;
static Cpu *destructor_frame;

/* GU's shell manager normally indexes a global resource by retail class.
 * Keep the two loaded rShell objects with the registered monster instead. */
static uint32_t shell_owner, shell_root[2];
static bool shells_loaded;
static const char *const shell_name[] = {
    "shell\\em\\em046_02_shell00\\em046_02_00",
    "shell\\em\\em046_02_shell01\\em046_02_01",
};

static bool private_shells_ready(uint32_t actor) {
    if (actor == shell_owner && shells_loaded) return true;
    if (!mixed_is_a033()) return true; /* Mixed entry owns its water resources. */
    if (shell_owner && shell_owner != actor) return false;
    uint32_t manager = read32(MAIN + 0x2126a64);
    if (!manager) return false;
    shell_owner = actor;
    typedef uint32_t (*Load)(uint32_t, uint32_t, const char *, uint32_t);
    Load load = (Load)(uintptr_t)read32(read32(manager) + 0x30);
    bool ready = true;
    for (unsigned i = 0; i < 2; i++) {
        if (!shell_root[i])
            shell_root[i] = load(manager, MAIN + 0x1892468, shell_name[i], 1);
        if (!shell_root[i] || (u32(shell_root[i] + 0x50) & 0x51) != 1)
            ready = false;
    }
    shells_loaded = ready;
    if (ready && fault_host_log)
        fault_host_log("[WaterAbyssal] shell resources actor=%08x class230=%08x class231=%08x\n",
                       actor, shell_root[0], shell_root[1]);
    return ready;
}

void abyssal_shell_preload(uint32_t actor) {
    if (private_actor(actor)) private_shells_ready(actor);
}

void abyssal_shell_tick(uint32_t actor, bool authority) {
    if (!shells_loaded && private_actor(actor)) private_shells_ready(actor);
    if (authority) return;
    for (unsigned i = 0; i < 144; i++) {
        if (flights[i].owner == actor) flight_cancel(&flights[i]);
    }
}

void abyssal_monster_particle_released(uint32_t unit) {
    if (!unit || !ab.actor) return;
    for (unsigned i = 0; i < 144; i++) {
        if (flights[i].emitter == unit) {
            flights[i].emitter = 0;
            abyssal_vortex_forget(unit);
        }
    }
    for (unsigned i = 0; i < 16; i++) {
        for (unsigned j = 0; j < 2; j++) {
            if (model200[i].fx[j] == unit) model200[i].fx[j] = 0;
        }
    }
}

__attribute__((used,noinline))
static uint32_t select_shell_resource(uint32_t request, uint32_t native) {
    uint32_t family = u32(request + 4);
    if (family < 230 || family > 231) return native;
    uint32_t actor = u32(request + 12);
    if (actor && family == 231) {
        uint32_t root = ce_shell_root(actor);
        if(root)return root;
    }
    if (actor && actor == shell_owner) {
        uint32_t root = shell_root[family - 230];
        return root && (u32(root + 0x50) & 0x51) == 1 ? root : 0;
    }
    if (actor && actor == mx.actor && mx.phase == MX_WATER)
        return mx.resources[13 + family - 230];
    return native;
}

/* 48C5E8 is before the null-slot rejection, reference acquire, factory and
 * instance initializer. r0 still holds class * 3 for the next table lookup.
 * Reproduce LDR r7,[r1,#28] and CMP r7,#0 on both paths. */
__attribute__((naked)) static void shell_resource_site(void) {
    __asm__ volatile("push {r0-r3,r12,lr}\nvpush {d0-d7}\n"
                     "mov r0,r6\nldr r1,[r1,#28]\nbl select_shell_resource\nmov r7,r0\n"
                     "vpop {d0-d7}\npop {r0-r3,r12,lr}\ncmp r7,#0\n"
                     "ldr pc,1f\n1: .word 0x0068c5f0\n");
}

static void private_cleanup_original(Cpu *cpu,uint32_t site) {
    if(cpu==destructor_frame && site==MAIN+0xea24c0u)return;
    mhgu_guest_original(cpu,site);
}

static void cleanup_actor(uint32_t actor) {
    Cpu cpu={0};
    uint32_t stack[544]={0};
    cpu.r[0]=actor;
    cpu.r[13]=(uint32_t)(uintptr_t)&stack[512];
    Cpu *saved_cpu=active_cpu,*saved_frame=destructor_frame;
    bool saved_in_call=in_call;
    active_cpu=&cpu;
    destructor_frame=&cpu;
    in_call=false;
    mixed_destroy_hook(&cpu);
    in_call=saved_in_call;
    destructor_frame=saved_frame;
    active_cpu=saved_cpu;
}

static void destroy_actor(uint32_t actor,unsigned slot) {
    if(destroying_actor==actor){
        saved_destructors[slot](actor);
        return;
    }
    uint32_t previous=destroying_actor;
    destroying_actor=actor;
    abyssal_shell_retire(actor);
    cleanup_actor(actor);
    if (actor == shell_owner) {
        shell_owner = 0;
        shells_loaded = false;
        for (unsigned i = 0; i < 2; i++) {
            if (shell_root[i])
                ((void (*)(uint32_t))(MAIN + 0x887660))(shell_root[i]);
            shell_root[i] = 0;
        }
    }
    saved_destructors[slot](actor);
    destroying_actor=previous;
}

static void destroy_in_place(uint32_t actor){destroy_actor(actor,0);}
static void destroy_and_free(uint32_t actor){destroy_actor(actor,1);}

bool abyssal_monster_bind_destructors(uint32_t actor) {
    MonsterDestructor *vtable=(MonsterDestructor *)(uintptr_t)u32(actor);
    if((uintptr_t)vtable==MAIN+0x17cab40u)return false;
    if(vtable[0]==destroy_in_place && vtable[1]==destroy_and_free)return true;
    if((uintptr_t)vtable[0]!=MAIN+0xea2450u || (uintptr_t)vtable[1]!=MAIN+0xea24c0u ||
       (uintptr_t)vtable[6]!=MAIN+0xea253cu)
        return false;
    saved_destructors[0]=vtable[0];
    saved_destructors[1]=vtable[1];
    vtable[0]=destroy_in_place;
    vtable[1]=destroy_and_free;
    vtable[6]=initialize_actor;
    return true;
}

/* The 002 battle STQR lives in the Abyssal enemy ARC. Preserve Shen's
 * entry detours and Yama's sequence dispatch at their existing addresses. */
static uint32_t battle_sequence,sea_sequence;
static uint32_t sea_music_resource(void){
    if(!sea_sequence){
        uint32_t manager=read32(MAIN+0x2126a64);
        if(!manager)return 0;
        uint32_t lookup=read32(read32(manager)+0x38);
        sea_sequence=((uint32_t(*)(uint32_t,uint32_t,uint32_t,uint32_t))lookup)(
            manager,lookup,0x8732fbd8u,0x167dbbff);
    }
    return sea_sequence;
}

static uint32_t abyssal_music_resource(void) {
    if (!battle_sequence) {
        uint32_t manager = read32(MAIN + 0x2126a64);
        if (!manager) return 0;
        uint32_t lookup = read32(read32(manager) + 0x38);
        battle_sequence = ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))lookup)(
            manager, lookup, 0x7d2f1558, 0x167dbbff);
    }
    return battle_sequence;
}

void abyssal_music_release(void) {
    if(sea_sequence){((void(*)(uint32_t))(MAIN+0x887660))(sea_sequence);sea_sequence=0;}
    if (battle_sequence) {
        ((void (*)(uint32_t))(MAIN + 0x887660))(battle_sequence);
        battle_sequence = 0;
    }
}

__attribute__((used, noinline))
static bool abyssal_music_select(uint32_t boss, uint8_t *has, uint32_t *id) {
    uint32_t theme=ce_theme(boss);
    if(theme && sea_music_resource()){*has=1;*id=theme;return true;}
    if (boss != 0x022e || !mixed_is_a033() || !abyssal_music_resource()) return false;
    *has = 1;
    *id = 0x9e2;
    return true;
}

__attribute__((naked)) static void abyssal_music_select_site(void) {
    __asm__ volatile("push {r0-r3, r12, lr}\nvpush {d0-d7}\n"
                     "mov r0, r4\nmov r1, r2\nmov r2, r3\n"
                     "bl abyssal_music_select\ncmp r0, #0\n"
                     "vpop {d0-d7}\npop {r0-r3, r12, lr}\n"
                     "movne r0, #1\npopne {r4-r8, pc}\n"
                     "mov r5, r2\nmov r8, r3\n"
                     "ldr pc, 1f\n1: .word 0x006e60e4\n");
}

__attribute__((used, noinline))
static uint32_t abyssal_music_for_id(uint32_t id) {
    if(id>=0x9e3 && id<=0x9e6 && ce_music_active())return sea_music_resource();
    return id == 0x9e2 && mixed_is_a033() ? abyssal_music_resource() : 0;
}

#define ABYSSAL_SEQUENCE_SITE(name, native) \
    __attribute__((naked)) static void name(void) { \
        __asm__ volatile("push {r0-r3, r12, lr}\nvpush {d0-d7}\n" \
                         "mov r0, r1\nbl abyssal_music_for_id\ncmp r0, #0\n" \
                         "strne r0, [sp, #72]\n" \
                         "vpop {d0-d7}\npop {r0-r3, r12, lr}\n" \
                         "beq " native "\n" \
                         "ldr r3, [r2, #0xb4]\ncmp r3, #0\nbeq 2f\n" \
                         "1: ldrh r12, [r2, #0xb8]\nmov r0, #0\nldr pc, 3f\n" \
                         "2: ldr r12, [r2, #0x68]\ncmp r12, #0\nldr pc, 4f\n" \
                         "3: .word 0x00d6d744\n4: .word 0x00d6d778\n"); \
    }
ABYSSAL_SEQUENCE_SITE(abyssal_music_indexed_site, "1f")
ABYSSAL_SEQUENCE_SITE(abyssal_music_linear_site, "2f")

static bool install_abyssal_sites(void) {
    static const struct {
        uint32_t site, first, second;
        void (*detour)(void);
    } entries[] = {
        {0x48c5e8, 0xe591701c, 0xe3570000, shell_resource_site},
        {0x4e60dc, 0xe1a05002, 0xe1a08003, abyssal_music_select_site},
        {0xb6d73c, 0xe1d2cbb8, 0xe3a00000, abyssal_music_indexed_site},
        {0xb6d770, 0xe592c068, 0xe35c0000, abyssal_music_linear_site},
    };
    for (unsigned i = 0; i < sizeof(entries)/sizeof(*entries); i++) {
        uint32_t site = MAIN + entries[i].site;
        if (read32(site) != entries[i].first || read32(site+4) != entries[i].second)
            return false;
    }
    for (unsigned i = 0; i < sizeof(entries)/sizeof(*entries); i++) {
        uint32_t site = MAIN + entries[i].site;
        void *detour = (void *)entries[i].detour;
        ForgeHook hook = forge_hook_create((void *)site, detour, NULL);
        if (hook.target != site || read32(site) != 0xe51ff004 || read32(site+4) != (uintptr_t)detour)
            return false;
    }
    return true;
}

bool abyssal_monster_install(void) {
    MhguHost host={1,mhgu_guest_log,NULL,NULL,"Abyssal Lagiacrus"};
    MhguEngineModule result={0};
    if(!WaterAbyssal_entry(&host,&result))return false;
    original=private_cleanup_original;
    return install_abyssal_sites();
}

static void initialize_actor(uint32_t actor) {
    Cpu cpu={0};
    uint32_t stack[544]={0};
    cpu.r[0]=actor;
    cpu.r[13]=(uintptr_t)&stack[512];
    Cpu *before=active_cpu;
    bool nested=in_call;
    active_cpu=&cpu;
    in_call=false;
    mixed_init_hook(&cpu);
    in_call=nested;
    active_cpu=before;
}
