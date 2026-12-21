/* mhgu-water-runtime shared dispatch (14 R3 sites, including 0x4A1C84 ShellBind
 * transferred in WR06-A), shell resource router (1 R4 site: 0x48C5EC; battle &
 * event BGM moved to official SDK BGM1 in WR02), and cutscene camera event
 * router (2 sites: 0x1C4AC LR=0x21B08, 0x1E95C).
 *
 * Sole physical installer of all 17 shared/resource/camera hooks in WR06-A. */
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "engine_module_api.h"
#include "mhgu_guest_compat.h"

enum { MAIN = 0x200000u };

#define WATER_SHARED_ROLE_COUNT 14u
#define WATER_SHARED_LAYER_COUNT 4u

extern void water_swim_main_hook(Cpu *c);
extern void water_swim_gl_camera_hook(Cpu *c);
extern void water_swim_shell_bind_hook(Cpu *c);
extern uint32_t mhgu_guest_register_monster(const char *name, GuestFn fn);

/* Rust runtime provider dispatchers */
extern uint32_t water_rt_select_shell(uint32_t request, uint32_t native_root);
extern void water_rt_dispatch_camera_event(uint32_t camera, uint32_t reset);

static inline uint32_t rd32(uint32_t addr) {
    uint32_t v = 0;
    if (addr >= 4096u) memcpy(&v, (const void *)(uintptr_t)addr, 4u);
    return v;
}

/* -------------------------------------------------------------------------
 * 14 R3 shared function hooks: fixed role & fixed priority layer (0..3).
 * Layer 0 = Dire, Layer 1 = Ceadeus, Layer 2 = Abyssal, Layer 3 = Swim.
 * Terminal fallback invokes mhgu_guest_original(c, MAIN + rva) ONCE.
 * ------------------------------------------------------------------------- */
typedef struct {
    uint32_t rva;
    const char *name;
    GuestFn layers[WATER_SHARED_LAYER_COUNT];
    uint32_t stub;
    bool installed;
} SharedChain;

static SharedChain shared_chains[WATER_SHARED_ROLE_COUNT] = {
    { 0x0149C0u, "water_shared_intro_consumer",    {0}, 0, false }, /* 0:  IntroConsumer */
    { 0x022350u, "water_shared_impact_camera",     {0}, 0, false }, /* 1:  ImpactCamera */
    { 0x04201Cu, "water_shared_fx_destroy",        {0}, 0, false }, /* 2:  FxDestroy */
    { 0x075224u, "water_shared_reaction_complete", {0}, 0, false }, /* 3:  ReactionComplete */
    { 0x082DDCu, "water_shared_ai_decision",       {0}, 0, false }, /* 4:  AiDecision */
    { 0x0862CCu, "water_shared_target_command",    {0}, 0, false }, /* 5:  TargetCommand */
    { 0x097DDCu, "water_shared_monster_damage",    {0}, 0, false }, /* 6:  MonsterDamage */
    { 0x0AFDA4u, "water_shared_bootstrap_motion",  {0}, 0, false }, /* 7:  BootstrapMotion */
    { 0x0BE010u, "water_shared_slope_orientation", {0}, 0, false }, /* 8:  SlopeOrientation */
    { 0x0C46C8u, "water_shared_target_refresh",    {0}, 0, false }, /* 9:  TargetRefresh */
    { 0x29B8E8u, "water_shared_hunter_main",       {0}, 0, false }, /* 10: HunterMain */
    { 0x3FBCB4u, "water_shared_shell_tick",        {0}, 0, false }, /* 11: ShellTick */
    { 0x4D74F8u, "water_shared_sound_command",     {0}, 0, false }, /* 12: SoundCommand */
    { 0x4A1C84u, "water_shared_shell_bind",        {0}, 0, false }, /* 13: ShellBind */
};

static void shared_dispatch_from(uint32_t role, uint32_t start_layer, Cpu *c) {
    if (role >= WATER_SHARED_ROLE_COUNT) return;
    SharedChain *ch = &shared_chains[role];
    for (uint32_t i = start_layer; i < WATER_SHARED_LAYER_COUNT; i++) {
        GuestFn fn = ch->layers[i];
        if (fn) {
            fn(c);
            return;
        }
    }
    mhgu_guest_original(c, MAIN + ch->rva);
}

#define DEFINE_SHARED_ROLE_FNS(R) \
    static void shared_entry_##R(Cpu *c)  { shared_dispatch_from(R, 0u, c); } \
    static void shared_next_##R##_0(Cpu *c) { shared_dispatch_from(R, 1u, c); } \
    static void shared_next_##R##_1(Cpu *c) { shared_dispatch_from(R, 2u, c); } \
    static void shared_next_##R##_2(Cpu *c) { shared_dispatch_from(R, 3u, c); } \
    static void shared_next_##R##_3(Cpu *c) { shared_dispatch_from(R, 4u, c); }

DEFINE_SHARED_ROLE_FNS(0)
DEFINE_SHARED_ROLE_FNS(1)
DEFINE_SHARED_ROLE_FNS(2)
DEFINE_SHARED_ROLE_FNS(3)
DEFINE_SHARED_ROLE_FNS(4)
DEFINE_SHARED_ROLE_FNS(5)
DEFINE_SHARED_ROLE_FNS(6)
DEFINE_SHARED_ROLE_FNS(7)
DEFINE_SHARED_ROLE_FNS(8)
DEFINE_SHARED_ROLE_FNS(9)
DEFINE_SHARED_ROLE_FNS(10)
DEFINE_SHARED_ROLE_FNS(11)
DEFINE_SHARED_ROLE_FNS(12)
DEFINE_SHARED_ROLE_FNS(13)

static const GuestFn shared_entries[WATER_SHARED_ROLE_COUNT] = {
    shared_entry_0, shared_entry_1, shared_entry_2, shared_entry_3,
    shared_entry_4, shared_entry_5, shared_entry_6, shared_entry_7,
    shared_entry_8, shared_entry_9, shared_entry_10, shared_entry_11,
    shared_entry_12, shared_entry_13,
};

static const GuestFn shared_next_table[WATER_SHARED_ROLE_COUNT][WATER_SHARED_LAYER_COUNT] = {
    { shared_next_0_0,  shared_next_0_1,  shared_next_0_2,  shared_next_0_3  },
    { shared_next_1_0,  shared_next_1_1,  shared_next_1_2,  shared_next_1_3  },
    { shared_next_2_0,  shared_next_2_1,  shared_next_2_2,  shared_next_2_3  },
    { shared_next_3_0,  shared_next_3_1,  shared_next_3_2,  shared_next_3_3  },
    { shared_next_4_0,  shared_next_4_1,  shared_next_4_2,  shared_next_4_3  },
    { shared_next_5_0,  shared_next_5_1,  shared_next_5_2,  shared_next_5_3  },
    { shared_next_6_0,  shared_next_6_1,  shared_next_6_2,  shared_next_6_3  },
    { shared_next_7_0,  shared_next_7_1,  shared_next_7_2,  shared_next_7_3  },
    { shared_next_8_0,  shared_next_8_1,  shared_next_8_2,  shared_next_8_3  },
    { shared_next_9_0,  shared_next_9_1,  shared_next_9_2,  shared_next_9_3  },
    { shared_next_10_0, shared_next_10_1, shared_next_10_2, shared_next_10_3 },
    { shared_next_11_0, shared_next_11_1, shared_next_11_2, shared_next_11_3 },
    { shared_next_12_0, shared_next_12_1, shared_next_12_2, shared_next_12_3 },
    { shared_next_13_0, shared_next_13_1, shared_next_13_2, shared_next_13_3 },
};

int32_t water_shared_register(uint32_t role, uint32_t layer, GuestFn fn) {
    if (role >= WATER_SHARED_ROLE_COUNT || layer >= WATER_SHARED_LAYER_COUNT || !fn)
        return -3; /* InvalidArgument */
    if (!shared_chains[role].installed)
        return -6; /* DependencyFailed */
    GuestFn existing = shared_chains[role].layers[layer];
    if (existing == fn) return 0; /* Idempotent */
    if (existing != NULL) return -4; /* Conflict */
    shared_chains[role].layers[layer] = fn;
    return 0;
}

GuestFn water_shared_next_tramp(uint32_t role, uint32_t layer) {
    if (role >= WATER_SHARED_ROLE_COUNT || layer >= WATER_SHARED_LAYER_COUNT)
        return NULL;
    return shared_next_table[role][layer];
}

void water_shared_call_next(uint32_t role, uint32_t layer, Cpu *c) {
    if (role >= WATER_SHARED_ROLE_COUNT || layer >= WATER_SHARED_LAYER_COUNT || !c)
        return;
    shared_dispatch_from(role, layer + 1u, c);
}

/* -------------------------------------------------------------------------
 * 1 R4 resource mid-hook (WR02: 0x4E60DC, 0xB6D73C, 0xB6D770 retired to SDK BGM1):
 *   0x48C5EC shell_resource_site (family 230/231)
 * ------------------------------------------------------------------------- */
__attribute__((used, noinline))
static uint32_t shell_select_c(uint32_t request, uint32_t native_root) {
    return water_rt_select_shell(request, native_root);
}

/* 48C5EC is before the null-slot rejection, reference acquire, factory and
 * instance initializer. Consume the previously selected r7 and replay CMP/BEQ on both paths. */
__attribute__((naked)) static void water_shell_resource_site(void) {
    __asm__ volatile(
        "push {r0-r3,r12,lr}\n"
        "vpush {d0-d7}\n"
        "mov r0,r6\n"
        "mov r1,r7\n"
        "bl shell_select_c\n"
        "mov r7,r0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,r12,lr}\n"
        "cmp r7,#0\n"
        "ldreq pc,2f\n"
        "ldr pc,1f\n"
        "1: .word 0x0068c5f4\n"
        "2: .word 0x0068c698\n");
}

/* -------------------------------------------------------------------------
 * 2 cutscene camera router hooks (0x1C4AC LR=0x21B08, 0x1E95C mid-hook).
 * Keeps GU 0x21A90 recompiled (never hooks 0x21B00) for Shen Gaoren compat.
 * ------------------------------------------------------------------------- */
static void *water_camera_original;

__attribute__((used, noinline))
static void water_camera_event_c(uint32_t camera, uint32_t reset) {
    water_rt_dispatch_camera_event(camera, reset);
}

static uint32_t water_after_camera(uint32_t camera) {
    if ((uintptr_t)__builtin_return_address(0) == MAIN + 0x21b08u) {
        static bool observed;
        if (!observed) {
            observed = true;
            mhgu_guest_log("[Camera22] reached 21B08 after GU camera update");
        }
        water_camera_event_c(camera, 0u);
    }
    return ((uint32_t (*)(uint32_t))water_camera_original)(camera);
}

__attribute__((naked)) static void water_before_camera_clear(void) {
    __asm__ volatile(
        "push {r0-r3,r12,lr}\n"
        "vpush {d0-d7}\n"
        "mov r0,r4\n"
        "mov r1,#1\n"
        "bl water_camera_event_c\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,r12,lr}\n"
        "mov r6,#0\n"
        "str r6,[r4,#0x230]\n"
        "ldr pc,1f\n"
        "1: .word 0x21e964\n");
}

static bool shared_sites(bool commit) {
    /* 1. Preflight check 1 R4 shell mid-hook and 1 camera mid-hook (WR02: BGM via SDK BGM1) */
    static const struct {
        uint32_t rva, first, second;
        void (*detour)(void);
    } mid_sites[] = {
        { 0x48c5ecu, 0xe3570000u, 0x0a000028u, water_shell_resource_site },
        { 0x01e95cu, 0xe3a06000u, 0xe5846230u, water_before_camera_clear },
    };
    for (unsigned i = 0; i < sizeof(mid_sites) / sizeof(*mid_sites); i++) {
        uint32_t pc = MAIN + mid_sites[i].rva;
        if (rd32(pc) != mid_sites[i].first || rd32(pc + 4u) != mid_sites[i].second) {
            mhgu_guest_log("[WaterRuntime] mid-site occupied +%x\n", mid_sites[i].rva);
            return false;
        }
    }
    /* Camera 22 preflight: 21B00 must stay untouched, 1C4AC must be native */
    if (rd32(MAIN + 0x21b00u) != 0xe1a00004u || rd32(MAIN + 0x21b04u) != 0xebffea68u ||
        rd32(MAIN + 0x1c4acu) != 0xe5901098u || rd32(MAIN + 0x1c4b0u) != 0xe3500000u) {
        mhgu_guest_log("[WaterRuntime] camera 1C4AC/21B00 preflight mismatch\n");
        return false;
    }

    /* 2. Preflight check all 14 R3 shared function hooks */
    for (unsigned i = 0; i < WATER_SHARED_ROLE_COUNT; i++) {
        uint32_t pc = MAIN + shared_chains[i].rva;
        if (mhgu_guest_get(pc) != 0u) {
            mhgu_guest_log("[WaterRuntime] shared site occupied +%x\n", shared_chains[i].rva);
            return false;
        }
    }

    if (!commit) return true;
    /* 3. Install all 14 R3 shared hooks */
    for (unsigned i = 0; i < WATER_SHARED_ROLE_COUNT; i++) {
        uint32_t pc = MAIN + shared_chains[i].rva;
        /* ReactionComplete through TargetRefresh are monster-only roles.
         * Keep the shared camera, hunter, shell and cleanup chains intact. */
        uint32_t stub = (i >= 3u && i <= 9u)
            ? mhgu_guest_register_monster(shared_chains[i].name, shared_entries[i])
            : mhgu_guest_register(shared_chains[i].name, shared_entries[i]);
        if (!stub || !mhgu_guest_set(pc, stub)) {
            mhgu_guest_log("[WaterRuntime] failed shared install +%x\n", shared_chains[i].rva);
            return false;
        }
        shared_chains[i].stub = stub;
        shared_chains[i].installed = true;
    }

    /* Bind runtime's own Swim layer (layer 3) on ImpactCamera (1), HunterMain (10), and ShellBind (13) */
    shared_chains[1].layers[3] = water_swim_gl_camera_hook;
    shared_chains[10].layers[3] = water_swim_main_hook;
    shared_chains[13].layers[3] = water_swim_shell_bind_hook;

    /* 4. Install 4 R4 resource mid-hooks + 0x1E95C camera reset mid-hook */
    for (unsigned i = 0; i < sizeof(mid_sites) / sizeof(*mid_sites); i++) {
        uint32_t pc = MAIN + mid_sites[i].rva;
        void *detour = (void *)mid_sites[i].detour;
        ForgeHook hook = forge_hook_create((void *)(uintptr_t)pc, detour, NULL);
        if (hook.target != pc || rd32(pc) != 0xe51ff004u || rd32(pc + 4u) != (uintptr_t)detour) {
            mhgu_guest_log("[WaterRuntime] failed mid-site +%x\n", mid_sites[i].rva);
            return false;
        }
    }

    /* 5. Install 0x1C4AC camera hook with Forge original */
    {
        uint32_t pc = MAIN + 0x1c4acu;
        ForgeHook hook = forge_hook_create((void *)(uintptr_t)pc, (void *)water_after_camera, &water_camera_original);
        if (hook.target != pc || !water_camera_original ||
            rd32(pc) != 0xe51ff004u || rd32(pc + 4u) != (uintptr_t)water_after_camera) {
            mhgu_guest_log("[WaterRuntime] failed camera 1C4AC hook\n");
            return false;
        }
    }

    return true;
}

bool water_shared_preflight(void) { return shared_sites(false); }
bool water_shared_sites_install(void) { return shared_sites(true); }
