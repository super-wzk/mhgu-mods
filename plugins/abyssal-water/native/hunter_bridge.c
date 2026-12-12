/* The 002 controller supplies the swimmers, attack banks, and packet codecs.
 * The SDK owns the five shared action/net entries and passes its continuation
 * for the duration of each call. */
#include "WaterSwim.c"

enum { WATER_PACKET_GROUP = 0xc5a5 };

typedef struct {
    uint32_t site, next;
    Cpu *cpu;
} WaterContinuation;

static WaterContinuation continuation;
static bool water_running;

static void water_original(Cpu *cpu, uint32_t site) {
    if (continuation.cpu == cpu && site == continuation.site) {
        if (continuation.next) {
            arm_call_tramp((void *)(uintptr_t)continuation.next, cpu);
        }
        return;
    }
    mhgu_guest_original(cpu, site);
}

static uint32_t call_water_frame(GuestFn callback, uint32_t site, uint32_t native,
                            uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3, uint32_t lr, uint32_t *fp) {
    Cpu frame = {0};
    uint32_t stack[544] = {0};
    frame.r[0] = r0;
    frame.r[1] = r1;
    frame.r[2] = r2;
    frame.r[3] = r3;
    frame.r[14] = lr;
    frame.r[13] = (uint32_t)(uintptr_t)&stack[512];
    WaterContinuation old_continuation = continuation;
    Cpu *old_cpu = active_cpu;
    bool old_in_call = in_call;
    continuation = (WaterContinuation){MAIN + site, native, &frame};
    active_cpu = &frame;
    in_call = false;
    callback(&frame);
    active_cpu = old_cpu;
    in_call = old_in_call;
    continuation = old_continuation;
    if (fp) memcpy(fp, frame.simd, 4);
    return frame.r[0];
}

static uint32_t call_water4(GuestFn callback, uint32_t site, uint32_t native,
                            uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3) {
    return call_water_frame(callback, site, native, r0, r1, r2, r3, 0, NULL);
}

static uint32_t call_water(GuestFn callback, uint32_t site, uint32_t native,
                           uint32_t r0, uint32_t r1, uint32_t r2) {
    return call_water4(callback, site, native, r0, r1, r2, 0);
}

__attribute__((used, noinline))
static bool skip_hunter_height(uint32_t actor) {
    return owned(actor) || water_room_remote(actor);
}

__attribute__((naked))
static void hunter_height(void) {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "vpush {d0-d7}\n"
        "bl skip_hunter_height\n"
        "cmp r0, #0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3, r12, lr}\n"
        "movne r0, #0\n"
        "bxne lr\n"
        "ldr pc, 1f\n"
        "1: .word 0x004e846c\n");
}

__attribute__((used, noinline))
static uint32_t water_incoming_call(uint32_t actor, uint32_t r1, uint32_t r2, uint32_t r3) {
    return call_water4(incoming_hook, 0x2ee508, MAIN + 0x2ee508, actor, r1, r2, r3);
}

/* At 29BDA0 GU calls the live 2EE508 entry, then negates its result into
 * r9. Keep both operations. This leaves Yama's 2EE508 hook on the call path. */
__attribute__((naked))
static void water_incoming_site(void) {
    __asm__ volatile(
        "push {r4, lr}\n"
        "bl water_incoming_call\n"
        "eor r9, r0, #1\n"
        "pop {r4, lr}\n"
        "ldr pc, 1f\n"
        "1: .word 0x0049bda8\n");
}

__attribute__((used, noinline))
static void weapon_parts_call(uint32_t model, uint32_t r1, uint32_t r2, uint32_t r3) {
    call_water4(water_weapon_parts_hook, 0x94e2a4, MAIN + 0x94e2a4, model, r1, r2, r3);
}

#define WATER_PARTS_SITE(name, displaced, resume) \
    __attribute__((naked)) static void name(void) { \
        __asm__ volatile("push {r4, lr}\n" "bl weapon_parts_call\n" \
                         "pop {r4, lr}\n" displaced "\nldr pc, 1f\n" \
                         "1: .word " #resume "\n"); \
    }
WATER_PARTS_SITE(weapon_parts_hunter, "ldr r0, [r4]", 0x00506e88)
WATER_PARTS_SITE(weapon_parts_model, "ldr r0, [r4, #12]", 0x00b4e274)
WATER_PARTS_SITE(weapon_parts_model_flags, "ldr r0, [r4, #12]", 0x00b4e498)

__attribute__((used, noinline))
static uint32_t water_muzzle_call(uint32_t actor, uint32_t joint, uint32_t getter, uint32_t r3) {
    if (getter != MAIN + 0x53aad8 || joint != 8 ||
        !(water_gl_scope(actor) || water_net_remote_gl(actor)))
        return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))(uintptr_t)getter)(actor,joint,getter,r3);
    return call_water_frame(water_gl_muzzle_hook, 0x53aad8, getter, actor, joint,
                            getter, r3, MAIN + 0x475c88, NULL);
}

__attribute__((naked)) static void water_muzzle_site(void) {
    __asm__ volatile("push {r4, lr}\n" "bl water_muzzle_call\n"
                     "pop {r4, lr}\n" "ldr r1, [r0]\n"
                     "ldr pc, 1f\n" "1: .word 0x00675c8c\n");
}

__attribute__((used, noinline))
static bool water_contact_threshold(uint32_t hunter, uint32_t hit) {
    if (!owned(hunter) || s.area < 1 || s.area > 3 || u8(hunter + 0x1054) != s.area)
        return false;
    unsigned element = u32(hit + 64) & 0xd4u;
    return element == 0x10 || element == 0x40;
}

/* These mid-function sites replace just the two loads. The original
 * comparisons consume r1/r2, and all live flags and floating registers survive. */
#define WATER_THRESHOLD_SITE(name, hunter, hit, resume) \
    __attribute__((naked)) static void name(void) { \
        __asm__ volatile("ldr r1, [r0]\nldr r2, [r2]\n" \
                         "push {r0-r3, r12, lr}\n" "vpush {d0-d7}\n" \
                         "mrs r12, APSR\n" "push {r12, lr}\n" \
                         "mov r0, " hunter "\nmov r1, " hit "\n" \
                         "bl water_contact_threshold\n" "cmp r0, #0\n" \
                         "movne r1, #10\nmovne r2, #20\n" \
                         "strne r1, [sp, #76]\nstrne r2, [sp, #80]\n" \
                         "pop {r12, lr}\nmsr APSR_nzcvqg, r12\n" \
                         "vpop {d0-d7}\npop {r0-r3, r12, lr}\n" \
                         "ldr pc, 1f\n1: .word " #resume "\n"); \
    }
WATER_THRESHOLD_SITE(water_threshold_first, "r11", "r4", 0x0037678c)
WATER_THRESHOLD_SITE(water_threshold_second, "r10", "r8", 0x0037949c)

static void hammer_wave_destroy(uint32_t wave) {
    call_water(water_hm_wave_destroy_hook, 0x47c68c, MAIN + 0x47c68c, wave, 0, 0);
}

static void facility_map_init(uint32_t facility) {
    call_water(u_fac_map_init, 0x1f90, MAIN + 0x1f90, facility, 0, 0);
}

/* These consumers have native virtual entries specific to their weapon.
 * The existing extreme NRO retains its own function entry and continuation. */
#define WATER_WEAPON_VIRTUAL(name, hook, rva) \
    static uint32_t name(uint32_t actor, uint32_t r1, uint32_t r2, uint32_t r3) { \
        if (!owned(actor) && !water_room_remote(actor)) \
            return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))(MAIN+rva))(actor,r1,r2,r3); \
        return call_water4(hook, rva, MAIN+rva, actor, r1, r2, r3); \
    }
WATER_WEAPON_VIRTUAL(weapon_db_contact, water_db_damage_hook, 0x11bad38)
WATER_WEAPON_VIRTUAL(weapon_db_clock, water_db_clock_hook, 0x11c11d0)
WATER_WEAPON_VIRTUAL(weapon_db_status, water_db_presentation_hook, 0x11c12ec)
WATER_WEAPON_VIRTUAL(weapon_gl_heat, water_gl_heat_tick_hook, 0x11aa34c)
WATER_WEAPON_VIRTUAL(weapon_ls_level, water_ls_level_hook, 0x119ed98)
WATER_WEAPON_VIRTUAL(weapon_sa_clock, water_sa_clock_hook, 0x11a75f8)

__attribute__((used, noinline))
static uint32_t weapon_bow_string_call(uint32_t model, uint32_t actor) {
    if (!owned(actor) && !water_room_remote(actor))
        return ((uint32_t (*)(uint32_t,uint32_t))(MAIN+0x308b3c))(model, actor);
    return call_water(water_bow_string_hook, 0x308b3c, MAIN+0x308b3c, model, actor, 0);
}

/* GU calls 308B3C only when the existing NE condition is true. */
__attribute__((naked)) static void weapon_bow_string_site(void) {
    __asm__ volatile("beq 1f\npush {r4, lr}\nbl weapon_bow_string_call\n"
                     "pop {r4, lr}\n1: movw r0, #0x13d9\n"
                     "ldr pc, 2f\n2: .word 0x00507874\n");
}

__attribute__((used, noinline))
static bool weapon_gl_skip_heat(uint32_t actor) {
    if (water_net_remote_gl(actor)) {
        water_net_remote_heat(actor);
        return true;
    }
    if (!water_gl_scope(actor)) return false;
    water_gl_heat_begin();
    return true;
}

/* The land plugin's trampoline executes the two original prologue words.
 * The GU body is reached only after that plugin delegates to native heat. */
__attribute__((naked)) static void weapon_gl_add_heat_site(void) {
    __asm__ volatile("push {r0-r3, r12, lr}\nvpush {d0-d7}\n"
                     "bl weapon_gl_skip_heat\ncmp r0, #0\n"
                     "vpop {d0-d7}\npop {r0-r3, r12, lr}\n"
                     "movne r0, #0\npopne {r4-r6, pc}\n"
                     "mov r5, r1\nmov r6, r2\n"
                     "ldr pc, 1f\n1: .word 0x013aa490\n");
}

static const struct {
    uint32_t rva, first, second;
    void (*detour)(void);
} water_sites[] = {
    {0x29bda0, 0xeb0149d8, 0xe2209001, water_incoming_site},
    {0x306e80, 0xeb191d07, 0xe5940000, weapon_parts_hunter},
    {0x94e26c, 0xeb00000c, 0xe594000c, weapon_parts_model},
    {0x94e490, 0xebffff83, 0xe594000c, weapon_parts_model_flags},
    {0x475c84, 0xe12fff32, 0xe5901000, water_muzzle_site},
    {0x176784, 0xe5901000, 0xe5922000, water_threshold_first},
    {0x179494, 0xe5901000, 0xe5922000, water_threshold_second},
    {0x30786c, 0x1b0004b2, 0xe30103d9, weapon_bow_string_site},
    {0x11aa488, 0xe1a05001, 0xe1a06002, weapon_gl_add_heat_site},
};

static const struct {
    uint32_t rva, expected;
    uintptr_t detour;
} hunter_virtuals[] = {
    {0x1749df0, 0x2e846c, (uintptr_t)hunter_height},
    {0x1761ba0, 0x47c68c, (uintptr_t)hammer_wave_destroy},
    {0x172f290, 0x1f90, (uintptr_t)facility_map_init},
    {0x174fa78, 0x11bad38, (uintptr_t)weapon_db_contact},
    {0x174f79c, 0x11c11d0, (uintptr_t)weapon_db_clock},
    {0x174f944, 0x11c12ec, (uintptr_t)weapon_db_status},
    {0x174e5f8, 0x11aa34c, (uintptr_t)weapon_gl_heat},
    {0x174d774, 0x119ed98, (uintptr_t)weapon_ls_level},
    {0x174dd20, 0x11a75f8, (uintptr_t)weapon_sa_clock},
};

static bool hunter_sites_match(void) {
    for (unsigned i=0; i<sizeof(hunter_virtuals)/sizeof(*hunter_virtuals); i++) {
        if (g_rd32(MAIN + hunter_virtuals[i].rva) != MAIN + hunter_virtuals[i].expected)
            return false;
    }
    for (unsigned i=0; i<sizeof(water_sites)/sizeof(*water_sites); i++) {
        uint32_t pc = MAIN + water_sites[i].rva;
        if (g_rd32(pc) != water_sites[i].first || g_rd32(pc+4) != water_sites[i].second)
            return false;
    }
    return true;
}

static bool install_hunter_sites(void) {
    for (unsigned i=0; i<sizeof(hunter_virtuals)/sizeof(*hunter_virtuals); i++) {
        ForgePatch patch = forge_patch_create((void *)(uintptr_t)(MAIN + hunter_virtuals[i].rva),
            &hunter_virtuals[i].detour, sizeof(uintptr_t), true);
        if (!patch.enabled) return false;
    }
    for (unsigned i=0; i<sizeof(water_sites)/sizeof(*water_sites); i++) {
        uint32_t pc = MAIN + water_sites[i].rva;
        void *detour = (void *)water_sites[i].detour;
        ForgeHook hook = forge_hook_create((void *)(uintptr_t)pc, detour, NULL);
        if (hook.target != pc || g_rd32(pc) != 0xe51ff004 || g_rd32(pc+4) != (uintptr_t)detour)
            return false;
    }
    return true;
}

bool abyssal_hunter_install(void) {
    MhguHost host = {1, mhgu_guest_log, NULL, NULL, "Abyssal Water"};
    MhguEngineModule result = {0};
    if (!hunter_sites_match()) return false;
    water_running = WaterSwim_entry(&host, &result);
    if (water_running) {
        native_original = water_original;
        water_running = install_hunter_sites();
    }
    return water_running;
}

static void poll_entry(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (actor != s.actor || !s.actor_valid || s.fault || s.camp_return_pending ||
        forced(actor) || !eligible_group(u16(actor + 0x2506)) ||
        (int16_t)u16(actor + 0x13d6) <= 0) return;
    acquire_initial_water(actor);
    if (quest_is_a033()) {
        unsigned area = u8(actor + 0x1054);
        if (area < 4 && (area != 0 || f32(actor + 0x44) <= 0)) enter_water();
    }
}

void abyssal_hunter_poll(uint32_t actor) {
    if (water_running && quest_active()) call_water(poll_entry, 0, 0, actor, 0, 0);
}

uint32_t abyssal_hunter_dispatch(uint32_t actor, uint32_t native) {
    if (!water_running || !quest_active()) return UINT32_MAX;
    uint32_t result = call_water(dispatch_hook, 0x282da8, native, actor, 0, 0);
    if (actor == s.actor && (s.fault || (int16_t)u16(actor + 0x13d6) <= 0 ||
        (!s.swimming && !s.reaction_pending && !s.hurt_active && !private_action(actor)))) {
        abyssal_handoff_release(actor);
    }
    return result;
}

uint32_t abyssal_hunter_weapon_dispatch(uint32_t actor, uint32_t native) {
    if (!water_running || !quest_active()) return UINT32_MAX;
    return call_water(weapon_hook, 0x2b8178, native, actor, 0, 0);
}

uint32_t abyssal_hunter_pack(uint32_t packet, uint32_t actor, uint32_t flags, uint32_t native) {
    uint32_t result = call_water(water_room_pack_hook, 0x1fed90, native, packet, actor, flags);
    if (quest_active() && span(packet, 0x98) && u16(packet + 0x36) == GROUP &&
        (u16(packet + 0x38) & 0x8000)) {
        *(uint16_t *)(GB + packet + 0x36) = WATER_PACKET_GROUP;
    }
    return result;
}

bool abyssal_hunter_owns_packet(uint32_t actor, uint16_t group, uint16_t slot) {
    return water_running && group == WATER_PACKET_GROUP && (slot & 0x8000) &&
           quest_active() && actor != local_actor && span(actor, 0x3400);
}

uint32_t abyssal_hunter_unpack(uint32_t packet, uint32_t actor, uint32_t native) {
    *(uint16_t *)(GB + packet + 0x36) = GROUP;
    uint32_t result = call_water(water_room_receive_hook, 0x1ff308, native, packet, actor, 0);
    *(uint16_t *)(GB + packet + 0x36) = WATER_PACKET_GROUP;
    if (private_action(actor) && water_room_remote(actor)) abyssal_handoff_commit(actor);
    return result;
}

void abyssal_hunter_departure(uint32_t actor) {
    if (water_running && water_room_remote(actor)) {
        call_water(water_room_destroy_hook, 0x2b2928, 0, actor, 0, 0);
    }
}

static void destroy_water(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    water_room_destroy_hook(cpu);
    if (actor == s.actor) forget();
}

void abyssal_hunter_destroy(uint32_t actor) {
    if (water_running && (actor == s.actor || water_room_remote(actor))) {
        call_water(destroy_water, 0x2b2928, 0, actor, 0, 0);
    }
}

uint64_t abyssal_hunter_shared_call(uint32_t site, uint32_t native,
                                   uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3) {
    GuestFn callback;
    uint32_t output;
    switch (site) {
    case 0x26e64: callback = shore_camera_collision_hook; break;
    case 0x255cc: callback = water_lbg_camera_manual_hook; break;
    case 0x2a8a88: callback = water_gs_row_hook; break;
    case 0x282624: callback = water_gl_fx_anchor_hook; break;
    case 0x16db68: callback = water_gl_hitstop_hook; break;
    case 0x169548:
        if (!native) return 0;
        call_water_frame(water_sa_raw_hook, site, native, r0, r1, r2, r3, 0, &output);
        return (1ull << 32) | output;
    default: return 0;
    }
    output = call_water4(callback, site, native, r0, r1, r2, r3);
    return (1ull << 32) | output;
}

void abyssal_hunter_particle_released(uint32_t unit) {
    if (water_running)
        call_water(water_room_fx_release_hook, 0x32a104, 0, unit, 0, 0);
}
