/* Abyssal Lagiacrus (0x022E) WR01 content bridge.
 *
 * - Owns CommonLarge private vtable slots (0, 1, 6, 116, 118, 119, 125, 127,
 *   130, 132, 168, 282), private shell_owner/shell_root[2], and 15 exclusive hooks.
 * - Submits its 8 shared role callbacks (75224, 82DDC, 97DDC, AFDA4, BE010,
 *   C46C8, 3FBCB4, 4D74F8) to mhgu-water-runtime via LAYER_ABYSSAL (2).
 * - Does NOT install 0x48C5E8, 0x4E60DC, 0xB6D73C, or 0xB6D770 (owned by
 *   mhgu-water-runtime) and does NOT reference Ceadeus or Dire symbols. */
#include "WaterAbyssal.c"

extern int32_t water_content_register_shared(uint32_t role, uint32_t layer, GuestFn fn);

typedef void (*MonsterDestructor)(uint32_t);

static MonsterDestructor saved_destructors[2];
static uint32_t destroying_actor;
static Cpu *destructor_frame;

/* CommonLarge (uFestaEnemy, 0x1734D44) private vtable slots for Abyssal 022E.
 * Slots 79 (0xCA22C), 123 (bx lr), and 124 (bx lr) already match on CommonLarge.
 * Slot 5 (getDTI) is SDK-owned and never touched. */
typedef struct {
    unsigned slot;
    uint32_t cl_rva;
    const char *name;
    GuestFn fn;
    uint32_t stub;
} AbyssalPrivateSlot;

static void ab_cl_slot282_hook(Cpu *c) {
    uint32_t actor = c->r[0], query = c->r[1];
    original(c, MAIN + 0xb1d1cu);
    if (!private_actor(actor)) return;
    uint32_t res = c->r[0];
    if (query == 0x4au) {
        if (ab_direct_electrical_state(actor) != 0u) res |= 1u;
    } else if (query == 0x4cu) {
        if (u8(actor + 0x73e0u) == 7u) {
            uint8_t act = u8(actor + 0x73e1u);
            if (act == 0x3bu || act == 0x18u) res = 1u;
        }
    }
    c->r[0] = res;
}

/* JP96 25AF960 resolves the selected hunter again for the head. GU C2884
 * also resolves it, but C29FC branches back to C292C and overwrites that
 * position with the movement slot. Share GU's own roster / eligibility checks
 * with the turn snapshot. Never persist an actor pointer across frames. */
static uint32_t ab_live_hunter(uint32_t actor, uint32_t rec) {
    if (!mixed_is_a033() || u8(rec + 0x230) != 1) return 0;
    typedef uint32_t (*Resolve)(uint32_t, uint32_t, uint32_t);
    typedef uint32_t (*Query)(uint32_t);
    uint32_t hunter = ((Resolve)(uintptr_t)(MAIN + 0xc2eb4u))(
        actor, u8(rec + 0x232), u8(rec + 0x234));
    if (!hunter || ((Query)(uintptr_t)read32(read32(hunter) + 0x88))(hunter) != 1 ||
        ((Query)(uintptr_t)(MAIN + 0x49240u))(u8(hunter + 0x1051)) != 0 ||
        u8(actor + 0x1054) != u8(hunter + 0x1054)) return 0;
    return hunter;
}

/* AE1FC calls the private no-op after terrain and C27CC, before AE218.
 * Use A79F8's explicit pivot/target input only for the current update.
 * A53F4 clears it each tick. Leave the 3U action flags, weighted GU angle
 * update, bone callback and both movement slots untouched. */
static void ab_cl_neck_input(Cpu *c) {
    uint32_t actor = c->r[0];
    if (actor != ab.actor || !private_actor(actor) || u8(actor + 0x7548) != 1 ||
        u8(actor + 0x7549)) return;
    uint32_t rec = read32(actor + RECORD);
    if (!rec || rec != ab.record || (int32_t)read32(rec + 0x370) <= 0) return;
    uint32_t hunter = ab_live_hunter(actor, rec);
    if (!hunter) return;
    /* Same first type-1 row as A7A44 and JP96 10212340. */
    uint32_t parts = read32(actor + 0x75f0);
    if (!parts || !u8(parts + 0x8d)) return;
    uint32_t row = read32(parts + 0x68);
    if (!row || u8(row + 4) != 1) return;
    typedef uint32_t (*Joint)(uint32_t, uint32_t);
    uint32_t pivot = ((Joint)(uintptr_t)(MAIN + 0x53ab30u))(actor, read32(row));
    if (!pivot) return;
    memcpy((void *)(GB + actor + 0x7550), (void *)(GB + pivot), 12);
    memcpy((void *)(GB + actor + 0x7560), (void *)(GB + hunter + 0x40), 12);
    put32(actor + 0x7570, read32(actor + 0x1394));
    *(uint8_t *)(GB + actor + 0x7549) = 1;
}

static AbyssalPrivateSlot ab_cl_slots[] = {
    {6,   0x0c9eb0u, "abyssal_cl_init",         mixed_init_hook,                0},
    {116, 0x0a3e98u, "abyssal_cl_presentation", mixed_native_presentation_hook, 0},
    {118, 0x06d6ecu, "abyssal_cl_spawn",        mixed_spawn_hook,               0},
    {119, 0x06d6f0u, "abyssal_cl_species",      mixed_species_hook,             0},
    {125, 0x06d6f4u, "abyssal_cl_dispatch",     mixed_dispatch_hook,            0},
    {127, 0x06d6f8u, "abyssal_cl_variant",      ab_variant_hook,                0},
    {130, 0x06bf20u, "abyssal_cl_frame",        mixed_frame_hook,               0},
    {132, 0x06bf28u, "abyssal_cl_parts",        mixed_parts_hook,               0},
    {168, 0x06c01cu, "abyssal_cl_neck_input",   ab_cl_neck_input,               0},
    {282, 0x0b1d1cu, "abyssal_cl_cond282",      ab_cl_slot282_hook,             0},
};
#define AB_CL_SLOT_COUNT (sizeof ab_cl_slots / sizeof ab_cl_slots[0])

/* Private shell roots owned and released by Abyssal; queried by framework 0x48C5E8. */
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

typedef struct {
    uint32_t status; /* 0 = Unclaimed, 1 = Pending, 2 = Ready */
    uint32_t root;
} WaterShellResult;

/* Registered with mhgu-water-runtime (priority 30) for 0x48C5E8 family 230/231. */
void abyssal_shell_provider(uint32_t actor, uint32_t family, uint32_t request, WaterShellResult *out) {
    (void)request;
    out->status = 0u;
    out->root = 0u;
    if (!actor || family < 230u || family > 231u) return;
    if (actor == shell_owner) {
        uint32_t root = shell_root[family - 230u];
        if (root && (u32(root + 0x50u) & 0x51u) == 1u) {
            out->status = 2u;
            out->root = root;
        } else {
            out->status = 1u; /* Claimed, wait for resource ready; never fall through */
        }
        return;
    }
    if (actor == mx.actor && mx.phase == MX_WATER) {
        uint32_t root = mx.resources[13u + family - 230u];
        out->status = root ? 2u : 1u;
        out->root = root;
    }
}

static void private_cleanup_original(Cpu *cpu, uint32_t site) {
    if (cpu == destructor_frame &&
        (site == MAIN + 0xea24c0u || site == MAIN + 0xc9d98u || site == MAIN + 0xc9e80u))
        return;
    mhgu_guest_original(cpu, site);
}

static void cleanup_actor(uint32_t actor) {
    Cpu cpu = {0};
    uint32_t stack[544] = {0};
    cpu.r[0] = actor;
    cpu.r[13] = (uint32_t)(uintptr_t)&stack[512];
    Cpu *saved_cpu = active_cpu, *saved_frame = destructor_frame;
    bool saved_in_call = in_call;
    active_cpu = &cpu;
    destructor_frame = &cpu;
    in_call = false;
    mixed_destroy_hook(&cpu);
    in_call = saved_in_call;
    destructor_frame = saved_frame;
    active_cpu = saved_cpu;
}

static void destroy_actor(uint32_t actor, unsigned slot) {
    if (destroying_actor == actor) {
        saved_destructors[slot](actor);
        return;
    }
    uint32_t previous = destroying_actor;
    destroying_actor = actor;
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
    destroying_actor = previous;
}

static void destroy_in_place(uint32_t actor) { destroy_actor(actor, 0); }
static void destroy_and_free(uint32_t actor) { destroy_actor(actor, 1); }

static bool abyssal_vtable_bound(uint32_t actor) {
    uint32_t vt = read32(actor);
    if (!vt || vt == MAIN + 0x1734d44u) return false;
    MonsterDestructor *v = (MonsterDestructor *)(uintptr_t)vt;
    return v[0] == destroy_in_place && v[1] == destroy_and_free;
}

bool abyssal_monster_bind_vtable(uint32_t actor) {
    uint32_t vt_addr = read32(actor);
    if (!vt_addr || vt_addr == MAIN + 0x1734d44u || vt_addr == MAIN + 0x17cab40u)
        return false;
    uint32_t *vtable = (uint32_t *)(uintptr_t)vt_addr;
    if (vtable[0] == (uint32_t)(uintptr_t)destroy_in_place &&
        vtable[1] == (uint32_t)(uintptr_t)destroy_and_free) {
        for (unsigned i = 0; i < AB_CL_SLOT_COUNT; i++) {
            if (!ab_cl_slots[i].stub || vtable[ab_cl_slots[i].slot] != ab_cl_slots[i].stub)
                return false;
        }
        return true;
    }
    if (vtable[0] != MAIN + 0x0c9d98u || vtable[1] != MAIN + 0x0c9e80u)
        return false;
    for (unsigned i = 0; i < AB_CL_SLOT_COUNT; i++) {
        if (!ab_cl_slots[i].stub || vtable[ab_cl_slots[i].slot] != MAIN + ab_cl_slots[i].cl_rva)
            return false;
    }
    saved_destructors[0] = (MonsterDestructor)(uintptr_t)vtable[0];
    saved_destructors[1] = (MonsterDestructor)(uintptr_t)vtable[1];
    for (unsigned i = 0; i < AB_CL_SLOT_COUNT; i++)
        vtable[ab_cl_slots[i].slot] = ab_cl_slots[i].stub;
    vtable[0] = (uint32_t)(uintptr_t)destroy_in_place;
    vtable[1] = (uint32_t)(uintptr_t)destroy_and_free;
    return true;
}

/* Register Abyssal's 8 shared callbacks with mhgu-water-runtime at LAYER_ABYSSAL (2). */
static bool abyssal_register_shared_roles(void) {
    static const struct {
        uint32_t role;
        GuestFn fn;
    } shared[] = {
        { 3u,  mixed_reaction_completion_hook }, /* 0x075224 ReactionComplete */
        { 4u,  mixed_ai_hook                  }, /* 0x082DDC AiDecision */
        { 6u,  mixed_damage                   }, /* 0x097DDC MonsterDamage */
        { 7u,  mixed_bootstrap_motion_hook    }, /* 0x0AFDA4 BootstrapMotion */
        { 8u,  mixed_slope_hook               }, /* 0x0BE010 SlopeOrientation */
        { 9u,  five_shore_target              }, /* 0x0C46C8 TargetRefresh */
        { 11u, mixed_area208_tick_hook        }, /* 0x3FBCB4 ShellTick */
        { 12u, mixed_sound_command_hook       }, /* 0x4D74F8 SoundCommand */
    };
    for (unsigned i = 0; i < sizeof(shared) / sizeof(*shared); i++) {
        if (water_content_register_shared(shared[i].role, 2u, shared[i].fn) != 0)
            return false;
    }
    return true;
}

static bool abyssal_shell230_vtable_init(void) {
    if (read32(MAIN + 0x017cbb40u) != MAIN + 0x00ead998u ||
        read32(MAIN + 0x017cbb50u) != MAIN + 0x003fa560u)
        return false;
    uint32_t slot84 = mhgu_guest_register("abyssal_shell230_contact", mixed_shell_mouth_contact_hook);
    uint32_t slot88 = mhgu_guest_register("abyssal_shell230_motion", mixed_shell_source_motion_hook);
    if (!slot84 || !slot88) return false;
    memcpy(ab_shell230_vtable_buf, (const void *)(uintptr_t)(MAIN + 0x017cb9f0u - 8u), sizeof ab_shell230_vtable_buf);
    ab_shell230_vtable_buf[2u + 84u] = slot84;
    ab_shell230_vtable_buf[2u + 88u] = slot88;
    ab_shell230_vtable_addr = (uint32_t)(uintptr_t)&ab_shell230_vtable_buf[2u];
    return true;
}

bool abyssal_monster_install(bool enable_five_wave) {
    ab_five_wave_enabled = enable_five_wave;
    MhguHost host = {1, mhgu_guest_log, NULL, NULL, "Abyssal Lagiacrus"};
    MhguEngineModule result = {0};
    if (!WaterAbyssal_entry(&host, &result)) return false;
    original = private_cleanup_original;
    for (unsigned i = 0; i < AB_CL_SLOT_COUNT; i++) {
        ab_cl_slots[i].stub = mhgu_guest_register(ab_cl_slots[i].name, ab_cl_slots[i].fn);
        if (!ab_cl_slots[i].stub) return false;
    }
    if (!abyssal_shell230_vtable_init()) return false;
    return abyssal_register_shared_roles();
}

/* Invoked from ce_floor_site (0xBF348) so Abyssal 022E retains 3U's 360*scale
 * underwater seabed clearance and post-collision pitch relaxation without
 * reclaiming Yama's 0xBF340 entry. */
bool abyssal_apply_water_floor(uint32_t actor) {
    if (!actor || actor != ab.actor || !private_actor(actor)) return false;
    uint32_t rec = read32(actor + RECORD);
    if (rec && u8(rec + 442) == 2 && !u8(rec + 1468)) {
        float before = f32(rec + 68), ground = f32(rec + 1460);
        float scale = f32(rec + 428) * f32(rec + 432);
        float min_y = u32(rec + 1456) == 1u ? (360.f * scale + ground) : ground;
        float after = before <= min_y ? min_y : before;
        memcpy((void *)(GB + rec + 68), &after, 4);
    }
#if WATER_ABYSSAL_NATURAL_ACTIONS
    if (ab.record && !ab.water_pitch_hold &&
        u8(ab.record + 442) >= 1 && u8(ab.record + 442) <= 4 && f32(ab.actor + 0x1c) > 0.f) {
        put32(ab.record + 80, ab_shell_relax_pitch(u16(ab.record + 80), f32(ab.actor + 0x1c)));
    }
#endif
    return true;
}

/* The SDK owns vtable[133]. EMC 0x6f only consumes the selector and r0 result. */
int32_t ab_emc_query(uint32_t actor, uint32_t selector) {
    Cpu frame = {0};
    frame.r[0] = actor;
    frame.r[1] = selector;
    mixed_natural_query_hook(&frame);
    return (int32_t)frame.r[0];
}
