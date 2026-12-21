#include "WaterSwim.c"

enum { WATER_PACKET_GROUP = 0xc5a5 };

typedef struct {
    uint32_t site, next;
    Cpu *cpu;
} WaterContinuation;

static WaterContinuation continuation;
extern bool water_core_ready(void);
#define water_running water_core_ready()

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
    if (!water_running && native) arm_call_tramp((void *)(uintptr_t)native,&frame);
    else callback(&frame);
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
    return water_running && (owned(actor) || water_room_remote(actor));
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

/* C02: 29B8E8 runs in the interpreter because of 29BDA0 above. Direct BLs
 * inside 29B8E8 to 2806E0 / 29FEBC / 2E9720 / 2E91FC would bypass +0 entry
 * hooks whenever another plugin (e.g. Jhen Mohran) installs +8 mid-hooks
 * inside those four targets. Guarding the four call sites inside 29B8E8 keeps
 * water ownership intact while calling MAIN+target normally for all non-water
 * actors (including Jhen's sand rescue and vanilla land movement). */
#define WATER_MAIN_CALL_SITE(name, fn, rva, resume) \
    __attribute__((used, noinline)) \
    static void fn(uint32_t actor) { \
        if (water_running && (owned(actor) || water_room_remote(actor))) return; \
        ((void (*)(uint32_t))(uintptr_t)(MAIN + (rva)))(actor); \
    } \
    __attribute__((naked)) \
    static void name(void) { \
        __asm__ volatile( \
            "push {r4, lr}\n" \
            "mov r0, r4\n" \
            "bl " #fn "\n" \
            "pop {r4, lr}\n" \
            "ldr pc, 1f\n" \
            "1: .word " #resume "\n"); \
    }
WATER_MAIN_CALL_SITE(water_timed_site,       water_timed_site_call,       0x2806e0u, 0x0049bff4)
WATER_MAIN_CALL_SITE(water_terrain_site,     water_terrain_site_call,     0x2e9720u, 0x0049c208)
WATER_MAIN_CALL_SITE(water_slope_pitch_site, water_slope_pitch_site_call, 0x2e91fcu, 0x0049c234)

__attribute__((used, noinline))
static void water_floor_site_call(uint32_t actor) {
    if (owned(actor) || water_room_remote(actor)) return;
    ((void (*)(uint32_t))(uintptr_t)(MAIN + 0x29febcu))(actor);
}

/* At 29C014 GU executes `movne r0, r4; blne #0x29febc` right after
 * `ldrb r0, [r6]; cmp r0, #0`. Preserve the NE condition exactly. */
__attribute__((naked))
static void water_floor_site(void) {
    __asm__ volatile(
        "beq 1f\n"
        "push {r4, lr}\n"
        "mov r0, r4\n"
        "bl water_floor_site_call\n"
        "pop {r4, lr}\n"
        "1: ldr pc, 2f\n"
        "2: .word 0x0049c01c\n");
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
    if (!water_running || getter != MAIN + 0x53aad8 || joint != 8 ||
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
    if (!water_running || !owned(hunter) || s.area < 1 || s.area > 3 || u8(hunter + 0x1054) != s.area)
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

/* WR06-AB: Private instance vtable clones for hunter water shells (82 slots + 2-word RTTI prefix).
 * Bound via shared 0x4A1C84 Layer 3 after native binding executes once and before 0x48C648 init. */
enum { WATER_SHELL_VT_SLOTS = 82u };

typedef struct {
    uint32_t vt_rva, dtor0_rva, dtor1_rva, dti_rva, update_rva, finish_rva, init_rva;
    const char *drop_name, *free_name, *update_name, *init_name;
    GuestFn dtor_fn, update_fn, init_fn;
} WaterShellVtableSpec;

typedef struct {
    uint32_t buf[2 + WATER_SHELL_VT_SLOTS];
    uint32_t addr, drop_stub, free_stub;
} WaterShellVtable;

static bool water_shell_vtable_matches(const WaterShellVtableSpec *sp) {
    uint32_t base = MAIN + sp->vt_rva;
    return g_rd32(base - 8u) == 0u &&
           g_rd32(base - 4u) == 0u &&
           g_rd32(base + 0u * 4u) == MAIN + sp->dtor0_rva &&
           g_rd32(base + 1u * 4u) == MAIN + sp->dtor1_rva &&
           g_rd32(base + 5u * 4u) == MAIN + sp->dti_rva &&
           g_rd32(base + 9u * 4u) == MAIN + sp->update_rva &&
           g_rd32(base + 16u * 4u) == MAIN + sp->finish_rva &&
           g_rd32(base + 79u * 4u) == MAIN + sp->init_rva &&
           g_rd32(base + 80u * 4u) == MAIN + 0x4a2790u &&
           g_rd32(base + 81u * 4u) == MAIN + 0x3face4u &&
           g_rd32(base + 82u * 4u) == 0u &&
           g_rd32(base + 83u * 4u) == 0u;
}

static bool water_shell_vtable_init(WaterShellVtable *vt, const WaterShellVtableSpec *sp) {
    memcpy(vt->buf, (const void *)(uintptr_t)(MAIN + sp->vt_rva - 8u), sizeof(vt->buf));
    uint32_t drop_stub = mhgu_guest_register(sp->drop_name, sp->dtor_fn);
    uint32_t free_stub = mhgu_guest_register(sp->free_name, sp->dtor_fn);
    uint32_t update_stub = mhgu_guest_register(sp->update_name, sp->update_fn);
    uint32_t init_stub = mhgu_guest_register(sp->init_name, sp->init_fn);
    if (!drop_stub || !free_stub || !update_stub || !init_stub)
        return false;
    uint32_t *slots = vt->buf + 2;
    slots[0] = drop_stub;
    slots[1] = free_stub;
    slots[9] = update_stub;
    slots[79] = init_stub;
    vt->drop_stub = drop_stub;
    vt->free_stub = free_stub;
    vt->addr = (uint32_t)(uintptr_t)slots;
    return true;
}

/* Group A2: Hammer wave & Hunting Horn wave (family 36, vtable 0x0175FF94). */
enum { HM_WAVE_VT_RVA = 0x0175ff94u };
static WaterShellVtable hm_wave_vt;

static void water_hm_wave_dtor_hook(Cpu *c) {
    uint32_t object = c->r[0];
    uint32_t dtor = (c->pc == hm_wave_vt.drop_stub) ? 0x4698e8u : 0x4698ecu;
    WaterHmWave *w = water_hm_wave(object);
    if (w) memset(w, 0, sizeof *w);
    if (object && hm_wave_vt.addr && read32(object) == hm_wave_vt.addr)
        put32(object, MAIN + HM_WAVE_VT_RVA);
    mhgu_guest_original(c, MAIN + dtor);
}

static void water_hm_wave_priv_init_hook(Cpu *c) {
    uint32_t object = c->r[0];
    water_hm_wave_init_hook(c);
    if (c->r[0] != 1u || !water_hm_wave(object)) {
        if (object && hm_wave_vt.addr && read32(object) == hm_wave_vt.addr)
            put32(object, MAIN + HM_WAVE_VT_RVA);
    }
}

static void water_hm_wave_priv_update_hook(Cpu *c) {
    water_hm_wave_update_hook(c);
}

static const WaterShellVtableSpec hm_wave_vt_spec = {
    HM_WAVE_VT_RVA, 0x4698e8u, 0x4698ecu, 0x469a4cu, 0x469a18u, 0x4a247cu, 0x46991cu,
    "water_hm_wave_drop", "water_hm_wave_free", "water_hm_wave_update", "water_hm_wave_init",
    water_hm_wave_dtor_hook, water_hm_wave_priv_update_hook, water_hm_wave_priv_init_hook,
};

/* Group B1: Switch Axe discharge shell (family 46, kind 3/5, vtable 0x01760E4C). */
enum { SA_SHELL_VT_RVA = 0x01760e4cu };
static WaterShellVtable sa_shell_vt;

static void water_sa_shell_dtor_hook(Cpu *c) {
    uint32_t object = c->r[0];
    uint32_t dtor = (c->pc == sa_shell_vt.drop_stub) ? 0x4749f8u : 0x4749fcu;
    if (span(object, 0x15a8u) && water_sa_shell_scope(object))
        put32(object + 0x15a4u, 0u);
    if (object && sa_shell_vt.addr && read32(object) == sa_shell_vt.addr)
        put32(object, MAIN + SA_SHELL_VT_RVA);
    mhgu_guest_original(c, MAIN + dtor);
}

static void water_sa_shell_priv_init_hook(Cpu *c) {
    uint32_t object = c->r[0];
    water_sa_shell_init_hook(c);
    if (c->r[0] != 1u || !water_sa_shell_scope(object)) {
        if (span(object, 0x15a8u) && water_sa_shell_scope(object))
            put32(object + 0x15a4u, 0u);
        if (object && sa_shell_vt.addr && read32(object) == sa_shell_vt.addr)
            put32(object, MAIN + SA_SHELL_VT_RVA);
    }
}

static void water_sa_shell_priv_update_hook(Cpu *c) {
    water_sa_shell_update_hook(c);
}

static const WaterShellVtableSpec sa_shell_vt_spec = {
    SA_SHELL_VT_RVA, 0x4749f8u, 0x4749fcu, 0x474dd0u, 0x474d90u, 0x4a247cu, 0x474a2cu,
    "water_sa_shell_drop", "water_sa_shell_free", "water_sa_shell_update", "water_sa_shell_init",
    water_sa_shell_dtor_hook, water_sa_shell_priv_update_hook, water_sa_shell_priv_init_hook,
};

/* Group B2: Bow ordinary & arc-parent arrow (family 52, vtable 0x01761870). */
enum { BOW_PARENT_VT_RVA = 0x01761870u };
static WaterShellVtable bow_parent_vt;

static void water_bow_parent_dtor_hook(Cpu *c) {
    uint32_t object = c->r[0];
    uint32_t dtor = (c->pc == bow_parent_vt.drop_stub) ? 0x478400u : 0x47844cu;
    water_bow_native_forget_object(object);
    if (object && bow_parent_vt.addr && read32(object) == bow_parent_vt.addr)
        put32(object, MAIN + BOW_PARENT_VT_RVA);
    mhgu_guest_original(c, MAIN + dtor);
}

static void water_bow_parent_priv_init_hook(Cpu *c) {
    uint32_t object = c->r[0];
    water_bow_native_init_hook(c);
    if (c->r[0] != 1u || !water_bow_native_arrow(object)) {
        if (object && bow_parent_vt.addr && read32(object) == bow_parent_vt.addr)
            put32(object, MAIN + BOW_PARENT_VT_RVA);
    }
}

static void water_bow_parent_priv_update_hook(Cpu *c) {
    water_bow_native_update_hook(c);
}

static const WaterShellVtableSpec bow_parent_vt_spec = {
    BOW_PARENT_VT_RVA, 0x478400u, 0x47844cu, 0x47b8c4u, 0x47957cu, 0x47b5a0u, 0x4784b8u,
    "water_bow_parent_drop", "water_bow_parent_free", "water_bow_parent_update", "water_bow_parent_init",
    water_bow_parent_dtor_hook, water_bow_parent_priv_update_hook, water_bow_parent_priv_init_hook,
};

/* Group B3: Bow arc-child shell (family 53, WATER_BOW_ARC_CHILD, vtable 0x01761A08). */
enum { BOW_CHILD_VT_RVA = 0x01761a08u };
static WaterShellVtable bow_child_vt;

static void water_bow_child_dtor_hook(Cpu *c) {
    uint32_t object = c->r[0];
    uint32_t dtor = (c->pc == bow_child_vt.drop_stub) ? 0x47bb9cu : 0x47bba0u;
    water_bow_native_forget_object(object);
    if (object && bow_child_vt.addr && read32(object) == bow_child_vt.addr)
        put32(object, MAIN + BOW_CHILD_VT_RVA);
    mhgu_guest_original(c, MAIN + dtor);
}

static void water_bow_child_priv_init_hook(Cpu *c) {
    uint32_t object = c->r[0];
    water_bow_native_arc_init_hook(c);
    WaterBowNativeArrow *w = water_bow_native_arrow(object);
    if (c->r[0] != 1u || !w || w->kind != WATER_BOW_ARC_CHILD) {
        if (object && bow_child_vt.addr && read32(object) == bow_child_vt.addr)
            put32(object, MAIN + BOW_CHILD_VT_RVA);
    }
}

static void water_bow_child_priv_update_hook(Cpu *c) {
    water_bow_native_arc_update_hook(c);
}

static const WaterShellVtableSpec bow_child_vt_spec = {
    BOW_CHILD_VT_RVA, 0x47bb9cu, 0x47bba0u, 0x47c4dcu, 0x47bf88u, 0x47c48cu, 0x47bbd0u,
    "water_bow_child_drop", "water_bow_child_free", "water_bow_child_update", "water_bow_child_init",
    water_bow_child_dtor_hook, water_bow_child_priv_update_hook, water_bow_child_priv_init_hook,
};

extern void water_shared_call_next(uint32_t role, uint32_t layer, Cpu *c);

void water_swim_shell_bind_hook(Cpu *c) {
    uint32_t obj = c->r[0];
    uint32_t res = c->r[1];
    uint32_t req = c->r[6];
    uint32_t lr  = c->r[14];
    uint32_t bind_vt = 0u;
    if (lr == MAIN + 0x48c630u && obj && res && span(req, 16u)) {
        uint32_t family = u32(req + 4u);
        uint32_t orig_vt = read32(obj);
        if (family == 36u &&
            hm_wave_vt.addr &&
            hm_wave_pending &&
            req == hm_wave_pending &&
            u32(req + 12u) == hm_wave_owner &&
            orig_vt == MAIN + HM_WAVE_VT_RVA) {
            uint32_t manager = read32(MAIN + 0x1892550u);
            uint32_t expected_res = manager ? read32(manager + 0x1cu + 36u * 4u) : 0u;
            if (expected_res && res == expected_res)
                bind_vt = hm_wave_vt.addr;
        } else if (family == 46u &&
                   sa_shell_vt.addr &&
                   orig_vt == MAIN + SA_SHELL_VT_RVA) {
            uint32_t kind = u32(req + 8u);
            uint32_t owner = u32(req + 12u);
            if ((kind == 3u || kind == 5u) && owner &&
                (water_sa_scope(owner) || water_sa_net_remote(owner)))
                bind_vt = sa_shell_vt.addr;
        } else if (family == 52u &&
                   bow_parent_vt.addr &&
                   bow_native_pending &&
                   bow_native_pending->kind != WATER_BOW_ARC_CHILD &&
                   req == bow_native_request &&
                   u32(req + 12u) == bow_native_pending->owner &&
                   bow_native_roots[0] &&
                   res == bow_native_roots[0] &&
                   orig_vt == MAIN + BOW_PARENT_VT_RVA) {
            bind_vt = bow_parent_vt.addr;
        } else if (family == 53u &&
                   bow_child_vt.addr &&
                   bow_native_pending &&
                   bow_native_pending->kind == WATER_BOW_ARC_CHILD &&
                   req == bow_native_request &&
                   u32(req + 12u) == bow_native_pending->owner &&
                   bow_native_roots[1] &&
                   res == bow_native_roots[1] &&
                   orig_vt == MAIN + BOW_CHILD_VT_RVA) {
            bind_vt = bow_child_vt.addr;
        }
    }
    water_shared_call_next(13u, 3u, c);
    if (bind_vt)
        put32(obj, bind_vt);
}

/* These consumers have native virtual entries specific to their weapon.
 * The existing extreme NRO retains its own function entry and continuation. */
#define WATER_WEAPON_VIRTUAL(name, hook, rva) \
    static uint32_t name(uint32_t actor, uint32_t r1, uint32_t r2, uint32_t r3) { \
        if (!water_running || (!owned(actor) && !water_room_remote(actor))) \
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
    if (!water_running || (!owned(actor) && !water_room_remote(actor)))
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
    if (!water_running) return false;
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

extern bool dire_shore_style(uint32_t key);

static void *dire_land_original;

/* GU 2A84D8 can skip 2E7AA0 for a short step. Resolve the proposed XZ
 * before it samples either the cached or the live floor. five_coast_resolve
 * checks the active stage, area, owner and swim state again. */
__attribute__((used, noinline))
static void *dire_before_land(uint32_t actor) {
    if (!water_running || !actor || actor != local_actor || actor != five_player_coast.actor ||
        !five_player_coast.position_valid || !quest_is_m14() ||
        !dire_shore_style(five_player_coast.identity)) return dire_land_original;
    if (u16(actor + 0x2506) == GROUP && (u16(actor + 0x250a) & 0xff00) == 0x8000)
        five_coast_resolve(actor);
    return dire_land_original;
}

/* Keep r0 (actor), r1 (optional height output) and s0 (tolerance).
 * A function entry needs Forge's original. GU+2A84E0 has no guest entry. */
__attribute__((naked))
static void dire_land_site(void) {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "vpush {d0-d7}\n"
        "bl dire_before_land\n"
        "str r0, [sp, #80]\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3, r12, lr}\n"
        "bx r12\n");
}

/* 002 tainted_water_sequence.h. B0FFC4 is a null check followed by
 * a tail branch to B0EA4C. The animation delta lives in S0. */
typedef void (__attribute__((pcs("aapcs-vfp"))) *DirePattern)(uint32_t,float);
__attribute__((pcs("aapcs-vfp")))
static void dire_pattern_site(uint32_t material, float dt) {
    uint32_t set=u32(material+0x74);
    if (!set) return;
    DirePattern apply=(DirePattern)(uintptr_t)(MAIN+0xb0ea4c);
    uint32_t list=u32(set+0x10), slot=u16(material+0x50);
    if (list && slot<u32(list)) {
        uint32_t entry=u32(list+4+slot*4);
        if (entry && u32(entry+12)==0xbbbd9bd1u && u32(entry) &&
            water_running && quest_is_m14() && quest_active()) {
            float frame=f32(material+0x54), maximum=(float)u32(entry);
            if ((unsigned)frame) apply(material,0.f);
            frame+=dt*.25f;
            while (frame>maximum) frame-=maximum;
            putf(material+0x54,frame);
            return;
        }
    }
    apply(material,dt);
}


/* Only the private water managers own their clocks. All other callers go
 * through the live GU entry (including DE and the sand-ship observers).
 * DE reads [saved_regs+28] before dispatch. Replay LDR and tail-transfer
 * with the actual GU return PC. The following CMP/MOV stays native.
 * The old entry hooks are omitted by prepare_native.py. */
__attribute__((used,noinline))
static bool water_fac_owns(uint32_t manager) {
    if (!manager || !water_running || !quest_active()) return false;
    return (quest_is_a033() && manager == dragon.manager) ||
           (quest_is_m14() && manager == facility.manager);
}

__attribute__((used,noinline))
static uint32_t water_ready_2ed440_call(uint32_t actor,uint32_t b,uint32_t c,uint32_t d) {
    return call_water_frame(u_fac_ready,0x503b88,MAIN+0x503b88,actor,b,c,d,MAIN+0x2ed448,NULL);
}
__attribute__((naked)) static void water_ready_2ed440(void) {
    __asm__ volatile(
        "ldr r0,[r0]\n"
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "bl water_fac_owns\n"
        "cmp r0,#0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "ldreq lr,4f\n"
        "ldreq pc,3f\n"
        "bl water_ready_2ed440_call\n"
        "ldr lr,4f\n"
        "bx lr\n"
        "3: .word 0x703b88\n"
        "4: .word 0x4ed448\n");
}

__attribute__((used,noinline))
static uint32_t water_ready_60eec0_call(uint32_t actor,uint32_t b,uint32_t c,uint32_t d) {
    return call_water_frame(u_fac_ready,0x503b88,MAIN+0x503b88,actor,b,c,d,MAIN+0x60eec8,NULL);
}
__attribute__((naked)) static void water_ready_60eec0(void) {
    __asm__ volatile(
        "ldr r0,[r0]\n"
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "bl water_fac_owns\n"
        "cmp r0,#0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "ldreq lr,4f\n"
        "ldreq pc,3f\n"
        "bl water_ready_60eec0_call\n"
        "ldr lr,4f\n"
        "bx lr\n"
        "3: .word 0x703b88\n"
        "4: .word 0x80eec8\n");
}

__attribute__((used,noinline))
static uint32_t water_fire_2d950c_call(uint32_t actor,uint32_t b,uint32_t c,uint32_t d) {
    return call_water_frame(u_fac_fire,0x503bb0,MAIN+0x503bb0,actor,b,c,d,MAIN+0x2d9514,NULL);
}
__attribute__((naked)) static void water_fire_2d950c(void) {
    __asm__ volatile(
        "ldr r0,[r0]\n"
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "bl water_fac_owns\n"
        "cmp r0,#0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "ldreq lr,4f\n"
        "ldreq pc,3f\n"
        "bl water_fire_2d950c_call\n"
        "ldr lr,4f\n"
        "bx lr\n"
        "3: .word 0x703bb0\n"
        "4: .word 0x4d9514\n");
}

__attribute__((used,noinline))
static uint32_t water_fire_120f800_call(uint32_t actor,uint32_t b,uint32_t c,uint32_t d) {
    return call_water_frame(u_fac_fire,0x503bb0,MAIN+0x503bb0,actor,b,c,d,MAIN+0x120f808,NULL);
}
__attribute__((naked)) static void water_fire_120f800(void) {
    __asm__ volatile(
        "ldr r0,[r0]\n"
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "bl water_fac_owns\n"
        "cmp r0,#0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "ldreq lr,4f\n"
        "ldreq pc,3f\n"
        "bl water_fire_120f800_call\n"
        "ldr lr,4f\n"
        "bx lr\n"
        "3: .word 0x703bb0\n"
        "4: .word 0x140f808\n");
}

/* At 503C8C GU has pushed r4,r5,fp,lr and saved manager in r4.
 * The skipped water path used to return without running the GU clock. */
__attribute__((naked)) static void water_manager_mid(void) {
    __asm__ volatile(
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "mov r0,r4\n"
        "bl water_fac_owns\n"
        "cmp r0,#0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "movne r0,r4\n"
        "popne {r4,r5,fp,pc}\n"
        "ldr r0,[r0]\n"
        "ldr r1,[r0,#0x60]\n"
        "ldr pc,1f\n"
        "1: .word 0x703c94\n");
}

/* XR fire Rathalos takes 327BAC, Nef takes +8. At +16 r6 contains
 * the incoming r1. The registered effects only modify object data.
 * A null continuation consumes the old native_original call in
 * water_original; the actual native body runs here exactly once. */
__attribute__((noinline,used)) static void water50_colour(uint32_t obj,uint32_t desc,uint32_t c,uint32_t d) {
    if (water_running)
        (void)call_water_frame(water_room_fx_colour_hook,0x327bac,0,obj,desc,c,d,0,NULL);
}
__attribute__((naked)) static void water50_colour_mid(void) {
    __asm__ volatile(
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "mov r1,r6\n"
        "bl water50_colour\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "mov r4,r3\n"
        "mov r5,r2\n"
        "ldr pc,1f\n"
        "1: .word 0x527bc4\n");
}
/* The old GL handler only claims LR=2EF28C. Use that one call, and
 * leave the XR reaction chain at 2F147C intact. Decline keeps r0=actor
 * with the null continuation. The original caller tests r0 == 1. */
__attribute__((noinline,used)) static bool water50_guard(uint32_t actor,uint32_t reaction) {
    return water_running && actor>1 &&
        call_water_frame(water_gl_reaction_hook,0x2f147c,0,actor,reaction,0,0,MAIN+0x2ef28c,NULL)==1;
}
__attribute__((naked)) static void water50_gl_site(void) {
    __asm__ volatile(
        "mov r1,r5\n"
        "push {r0-r3,ip,lr}\n"
        "vpush {d0-d7}\n"
        "bl water50_guard\n"
        "cmp r0,#0\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3,ip,lr}\n"
        "ldr lr,1f\n"
        "movne r0,#1\n"
        "bxne lr\n"
        "ldr pc,2f\n"
        "1: .word 0x4ef28c\n"
        "2: .word 0x4f147c\n");
}
static const struct {
    uint32_t rva, first, second;
    void (*detour)(void);
} water_sites[] = {
    {0x327bbc, 0xe1a04003, 0xe1a05002, water50_colour_mid},
    {0x2ef284, 0xe1a01005, 0xeb00087b, water50_gl_site},
    {0x2ed440, 0xe5900000, 0xeb0859cf, water_ready_2ed440},
    {0x60eec0, 0xe5900000, 0xebfbd32f, water_ready_60eec0},
    {0x2d950c, 0xe5900000, 0xeb08a9a6, water_fire_2d950c},
    {0x120f800, 0xe5900000, 0xebcbd0e9, water_fire_120f800},
    {0x503c8c, 0xe5900000, 0xe5901060, water_manager_mid},
    {0xb0ffc4, 0xe5901074, 0xe3510000, (void (*)(void))dire_pattern_site},
    {0x2a84d8, 0xe92d4070, 0xed2d8b02, dire_land_site},
    {0x29bda0, 0xeb0149d8, 0xe2209001, water_incoming_site},
    {0x29bfec, 0xe1a00004, 0xebff91ba, water_timed_site},
    {0x29c014, 0x11a00004, 0x1b000fa7, water_floor_site},
    {0x29c200, 0xe1a00004, 0xeb013545, water_terrain_site},
    {0x29c22c, 0xe1a00004, 0xeb0133f1, water_slope_pitch_site},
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

bool hunter_sites_match(void) {
    if (!water_shell_vtable_matches(&hm_wave_vt_spec) ||
        !water_shell_vtable_matches(&sa_shell_vt_spec) ||
        !water_shell_vtable_matches(&bow_parent_vt_spec) ||
        !water_shell_vtable_matches(&bow_child_vt_spec))
        return false;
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
    if (!water_shell_vtable_init(&hm_wave_vt, &hm_wave_vt_spec) ||
        !water_shell_vtable_init(&sa_shell_vt, &sa_shell_vt_spec) ||
        !water_shell_vtable_init(&bow_parent_vt, &bow_parent_vt_spec) ||
        !water_shell_vtable_init(&bow_child_vt, &bow_child_vt_spec))
        return false;
    for (unsigned i=0; i<sizeof(hunter_virtuals)/sizeof(*hunter_virtuals); i++) {
        ForgePatch patch = forge_patch_create((void *)(uintptr_t)(MAIN + hunter_virtuals[i].rva),
            &hunter_virtuals[i].detour, sizeof(uintptr_t), true);
        if (!patch.enabled) return false;
    }
    for (unsigned i=0; i<sizeof(water_sites)/sizeof(*water_sites); i++) {
        uint32_t pc = MAIN + water_sites[i].rva;
        void *detour = (void *)water_sites[i].detour;
        void **original = water_sites[i].detour==dire_land_site ? &dire_land_original : NULL;
        ForgeHook hook = forge_hook_create((void *)(uintptr_t)pc, detour, original);
        if (original && (!*original || !hook.trampoline)) return false;
        if (hook.target != pc || g_rd32(pc) != 0xe51ff004 || g_rd32(pc+4) != (uintptr_t)detour)
            return false;
    }
    return true;
}

bool abyssal_hunter_install(void) {
    MhguHost host = {1, mhgu_guest_log, NULL, NULL, "Abyssal Water"};
    MhguEngineModule result = {0};
    if (!hunter_sites_match()) return false;
    if (!WaterSwim_entry(&host, &result)) return false;
    native_original = water_original;
    return install_hunter_sites();
}

/* Use the same m14 triangle lookup as the local hunter.  A dry ledge
 * can sit above the sea. Return unknown outside the classified footprint. */
int32_t water_rt_surface_query(const float *point, float *floor) {
    TaintedGround q = tainted_ground(point[0], point[1], point[2]);
    if (isfinite(q.land) && five_dry_point(point[0], point[2])) {
        *floor = q.land;
        return 1;
    }
    return !isfinite(q.land) && isfinite(q.bed) && isfinite(q.water) ? 0 : -1;
}

void water_swim_main_hook(Cpu *c) {
    main_hook(c);
}

void water_swim_gl_camera_hook(Cpu *c) {
    water_gl_camera_hook(c);
}

/* Frames borrow the GU call bridge; HCM1 owns all slot changes and dispatch. */
bool swim_matches(uint32_t a) {
    return water_running && a && a==s.actor && a==local_actor && s.actor_valid &&
        !s.fault && quest_active() && abyssal_water_weapon_allowed() && u8(a+0x1054)<4;
}
uint32_t swim_select(uint32_t a,uint16_t *value) {
    *value=0;
    if(s.swimming || !swim_matches(a) || s.camp_return_pending || forced(a) ||
       !eligible_group(u16(a+0x2506)) || !u32(a+0xf0))return 0;
    unsigned area=u8(a+0x1054);
    if(quest_is_m14()){
        if(area!=1 || water_item_action(a) || water_carve_action(a) || facility.lever)return 0;
        tainted_land_mode(a);
        if(!tainted_submerged(a))return 0;
        *value=s.shore_airborne?13:7;
    }
    return area!=0 || f32(a+0x44)<=0;
}
static void begin_swim(Cpu *c) {
    s.area=u8(s.actor+0x1054);s.resume_kind=NONE;
    unsigned clip=c->r[1],a=s.actor;
    float y=f32(a+0x44);
    if(clip==13){
        TaintedGround q=tainted_ground(f32(a+0x40),y,f32(a+0x48));
        if(!isfinite(q.water)){c->r[0]=0;return;}
        putf(a+0x44,q.water);
    }
    c->r[0]=enter_water_clip(clip,clip==13?2:clip==7?4:6);
    if(!c->r[0]){
        if(clip==13)putf(a+0x44,y);
        s.shore_clip=0;return;
    }
    s.shore_airborne=false;s.shore_clip=clip;
    if(clip){stop_water_velocity();orientation(a,0);}
}
bool swim_enter(uint32_t a,bool peer,uint16_t value) {
    return !peer && swim_matches(a) && private_action(a) && call_water(begin_swim,0,0,a,value,0);
}
bool swim_keep(uint32_t a,uint16_t group,uint16_t slot) {
    if(a!=s.actor || !s.actor_valid || s.fault || !s.swimming || s.camp_return_pending)return false;
    if(group==64)return s.area && (slot==26 || water_hurt_source(slot)!=~0u);
    if(group==32){
        if(!s.area || slot<3 || slot>5)return false;
        uint32_t eq=read32(a+0x13c4);
        unsigned type=eq?read32(eq+0x4d4)&255:255;
        return type==0 || type==1 || type==3 || type==9 || water_hbg_type(a);
    }
    if(water_item_action(a) || water_carve_action(a))return true;
    if(((hm.public_active || sns.public_active || ls.public_active || sa.public_active) && water_ls_public_owner()) ||
       (db.public_active && water_db_public_owner()) || (hh.public_active && water_hh_public_owner()) ||
       ((lance.public_active || gl.public_active || bow.public_active) && water_gl_public_owner()))return true;
    return eligible_group(group) && (s.resume_kind || s.native_item || s.native_carve ||
        s.evading || water_gs_active() || water_gl_active() || water_ls_active() || water_sns_active() ||
        water_db_active() || water_lance_active() || water_hm_active() || water_hh_active() ||
        water_sa_active() || water_bow_active() || water_lbg_active());
}
static void resume_pose(Cpu *c) {
    uint32_t a=s.actor,slot=s.resume_value,kind=s.resume_kind;
    float pitch=s.resume_pitch;int16_t target=s.resume_target;
    s.resume_kind=NONE;
    if(kind!=CONTINUE_RETURN)s.clip=~0u;
    switch(kind) {
#include "swim_guard_resume.inc"
    case COUNTER_RETURN:
        if(!water_lance_request(slot))s.fault=true;
        break;
    case HURT_RETURN:
        s.pitch=pitch;s.target_pitch=target;put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        if(!(slot?play(0,(float)slot):water_weapon_resume_drawn()))s.fault=true;
        break;
    case ITEM_RETURN:
        if(!enter_water_clip(0,6) || (slot && (!water_sns_bind() ||
            !water_sns_equipment(true) || !water_sns_idle())))s.fault=true;
        break;
    case CONTINUE_RETURN:break;
    default:c->r[0]=0;return;
    }
    c->r[0]=!s.fault;
}
bool swim_resume(uint32_t a,bool peer,uint16_t value) {
    if(peer || !swim_matches(a) || !private_action(a) || u8(a+0x1054)!=s.area)return false;
    if(!s.resume_kind)return swim_enter(a,false,0);
    return s.resume_actor==a && s.resume_area==s.area && call_water(resume_pose,0,0,a,0,0);
}
static void update_entry(Cpu *c) {
    uint32_t a=c->r[0];
    water_gl_heat_sync();
    if(private_action(a)) {
        put32(a+0x2500,u32(a+0x2500)&~1u);
        if(!s.dispatched){
            s.dispatched=true;
            if(!(quest_is_m14() && !s.shore_clip && facility_lever_tick()))swim_tick();
        }
        c->r[0]=0;
    } else if(s.resume_kind) {
        /* A rejected slot change leaves the native action live. Never repeat
           accounting or replay a completed guard on the next dispatch. */
        s.resume_kind=NONE;c->r[0]=UINT32_MAX-2;
    } else {
        if(water_item_action(a))s.native_item=true;
        retained_update(c);
    }
    if(s.fault || !s.swimming)c->r[0]=UINT32_MAX-2;
    else if(s.resume_kind)c->r[0]=UINT32_MAX-3;
}
uint32_t swim_update(uint32_t a,const SwimInput *input) {
    if(!swim_matches(a))return UINT32_MAX-2;
    swim_input=input;
    uint32_t result=call_water(update_entry,0,0,a,0,0);
    swim_input=NULL;
    return result;
}
static void stop_live(Cpu *c) {
    uint32_t a=c->r[0];
    swim_cancel_live();
    if(lbg.precision_camera_owned && lbg.precision_camera)
        putf(lbg.precision_camera+0x3c,lbg.precision_fov_before);
    lbg.precision_camera_owned=false;lbg.pose_camera=0;
    water_camera_actor=0;bow_local_camera=(WaterBowLocalCamera){0};
    water_giant_camera_reset();
    s.hurt_active=s.reaction_pending=s.faint_active=s.swimming=false;
    s.pitch=s.target_pitch=0;
    put32(a+0xfe8,0);orientation(a,0);stop_water_velocity();
    if(u8(a+0x2505)==2)*(uint8_t*)(GB+a+0x2505)=0;
    s.area=u8(a+0x1054);
    if(!quest_active())forget();
}
void swim_exit(uint32_t a,unsigned reason) {
    if(!a || a!=s.actor)return;
    s.resume_kind=NONE;s.shore_clip=0;s.shore_airborne=false;
    if(reason==5){ /* Retired: invalidate by identity only. */
        s.actor_valid=false;s.swimming=false;local_actor=0;water_camera_actor=0;
        return;
    }
    if(s.actor_valid)call_water(stop_live,0,0,a,0,0);
}
uint32_t swim_row(uint32_t actor,uint32_t index) {
    return call_water(water_gs_row_hook,0,0,actor,index,0);
}
float swim_factor(uint32_t actor,uint32_t contact) {
    if(actor!=s.actor || !contact || u8(contact+16)!=0)return -1;
    uint32_t bits;float factor;
    call_water_frame(water_sa_raw_hook,0,0,contact,0,0,0,0,&bits);
    memcpy(&factor,&bits,4);return factor;
}
static bool scope_aim(uint32_t a) {
    return owned(a) && !five_facility_camera_active() && lbg.pose_camera &&
        water_lbg_type(a) && lbg.precision.active;
}
typedef struct {float fov,radius,eye,target;} SwimLens;
static void aim_pose(uint32_t a,float *eye,float *target) {
    uint16_t body[]={u16(a+0xfe8),u16(a+0xfec),u16(a+0xff0)};
    float root[]={f32(a+0x40),f32(a+0x44),f32(a+0x48)};
    water_lbg_precision_pose(body,lbg.aim_tilt,root,eye,target);
}
void swim_lens(uint32_t a,float dt,SwimLens *lens) {
    if(!scope_aim(a))return;
    uint16_t raw=lbg.aim_dpad_actor==a?lbg.aim_dpad:u16(a+0x13f4);
    water_lbg_zoom_advance(&lbg.precision.zoom,water_lbg_zoom_controls(raw,u32(a+0x13fc)),dt*.5f,
        lbg.camera_control_blocked || lbg.hbg_ammo_menu || f32(a+0x1464)>0 || u32(a+0x1470));
    lens->fov=water_lbg_zoom_fov(&lbg.precision.zoom);
    float eye[3],target[3];aim_pose(a,eye,target);
    lens->target=target[1]-eye[1]+lens->eye;
    float dx=eye[0]-target[0],dz=eye[2]-target[2];
    lens->radius=sqrtf(dx*dx+dz*dz);
}
float swim_offset(uint32_t a,float dt,const float *eye) {
    (void)dt;if(!scope_aim(a))return 0;
    float desired[3],target[3];aim_pose(a,desired,target);
    return desired[1]-eye[1];
}
int32_t swim_yaw(uint32_t a) {
    return scope_aim(a)?(int32_t)u16(a+0xfec):-1;
}

#if 0 /* Previous multi-field network codec, retained for comparison only. */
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
    return result;
}

void abyssal_hunter_departure(uint32_t actor) {
    if (water_running && water_room_remote(actor)) {
        call_water(water_room_destroy_hook, 0x2b2928, 0, actor, 0, 0);
    }
}

#endif

void abyssal_hunter_particle_released(uint32_t unit) {
    if (water_running)
        call_water(water_room_fx_release_hook, 0x32a104, 0, unit, 0, 0);
}

bool water_rt_ballista_loading(void) {
    return water_running && facility.ballista_loading && quest_is_m14();
}
