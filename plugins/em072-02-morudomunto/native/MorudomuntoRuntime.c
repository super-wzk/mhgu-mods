/* Morudomunto (em072_02, species 0x0248) pure MonsterBase::CommonLarge runtime.
 *
 * Zero Shagaru Magala (0xFBxxxx / 0xFCxxxx) runtime code calls or vtable fallbacks.
 *   - 2 global hooks: 0x12C2B0 & 0xB839A8 (kinsect 32 incremental row & 7-lang text).
 *   - 6 private CommonLarge vtable slots:
 *       10 (lateMove post-hunter snapshot), 11 (postMove pre-lateMove Stage-0 tar drag),
 *       119 (update), 132 (parts), 133 (EMC 0x6F cond), 247 (end action).
 *   - Projectiles (Black Rain spears, Tar->Spikes, Chest Fountain) run 100% on SDK particle::Bank + MWS1.
 */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "moru_state_logic.h"
#include "moru_action_table.h"
#include "insect.h"

/* Rust ARMv7 uses base AAPCS; GU 1.4 and this C unit use AAPCS-VFP. */
#define sinf   moru_sinf
#define cosf   moru_cosf
#define atan2f moru_atan2f
#define floorf moru_floorf
__attribute__((pcs("aapcs"))) float sinf(float), cosf(float), atan2f(float, float), floorf(float);
static inline float moru_sqrtf(float x) {
    float r;
    __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(x));
    return r;
}
#define sqrtf moru_sqrtf

typedef struct {
    uint32_t r[16];
    uint64_t fp[16];
} Cpu;

uint32_t g_main_base;
uint32_t moru_originals[2];
#define MAIN g_main_base
#define GU(t, rva) ((t)(MAIN + (rva)))

extern void moru_boundary_call(Cpu *, uint32_t);
extern uint32_t moru_current_quest(void);
extern void moru_track_spike(uint32_t key, uint32_t unit);
extern uint32_t moru_stop_spike(uint32_t key, uint32_t unit);
extern void moru_clear_spikes(void);
extern uint32_t moru_proj_emit(uint32_t route, const float pos[3], const uint16_t angles[3], uint32_t scale_bits);
extern void moru_proj_move(uint32_t unit, const float pos[3]);
extern void moru_proj_stop(uint32_t unit);
extern uint32_t moru_proj_spawn_hit(uint32_t owner, uint32_t kind, uint32_t serial);
extern int32_t moru_proj_sweep_hit(uint32_t owner, uint32_t id, uint32_t kind,
                                   const float prev[3], const float curr[3],
                                   uint32_t radius_bits, uint32_t duration_bits);
extern int32_t moru_proj_contact(uint32_t owner, uint32_t id);
extern void moru_proj_cancel(uint32_t owner, uint32_t id);

enum {
    MORU_QUEST_ID = 10011585u,
    MORU_SPECIES_ID = 0x248u,
    MORU_BONE_COUNT = 62u,

    /* CommonLarge parent vtable (read-only verification reference) */
    RVA_COMMON_LARGE_VT      = 0x1734d44u,

    /* Verified public GU 1.4 functions (uEnemy / sStage / sSound / sResource) */
    RVA_CEFFECTREQ_INIT      = 0x040b10u,
    RVA_SUBAREA_FLAG         = 0x0497ccu,
    RVA_UENEMY_POST_COM_PEL  = 0x06fe90u,
    RVA_UENEMY_POST_PEL      = 0x06ff74u,
    RVA_SET_PART_ROWS        = 0x071454u,
    RVA_WAIT_TIMER           = 0x072128u,
    RVA_COMMON_END_247       = 0x075224u,
    RVA_SET_AIR_MODE         = 0x0752ecu,
    RVA_DEFAULT_GRP10        = 0x076144u,
    RVA_DEFAULT_GRP11        = 0x076150u,
    RVA_REQ_ACTION_NEXT      = 0x076984u,
    RVA_SET_ACTION_NOW       = 0x076a58u,
    RVA_TURN_TO_TARGET       = 0x076cc4u,
    RVA_TURN_START           = 0x07a340u,
    RVA_TURN_STEP            = 0x07a364u,
    RVA_LAND_UPDATE          = 0x07b5f8u,
    RVA_STOP_MOVE            = 0x07bdd4u,
    RVA_ATTACK_EX            = 0x07dc2cu,
    RVA_ATTACK_FLAG          = 0x07e048u,
    RVA_CLEAR_ATTACKS        = 0x07e084u,
    RVA_CLEAR_STATUS_7FCBC   = 0x07fcbcu,
    RVA_SCHEDULE_EMC         = 0x082510u,
    RVA_DMG_DIR_9E97C        = 0x09e97cu,
    RVA_DMG_DIR_9E994        = 0x09e994u,
    RVA_REACTION_TABLE       = 0x0a134cu,
    RVA_SUB_MOT_AA418        = 0x0aa418u,
    RVA_SUB_MOT_AA5B4        = 0x0aa5b4u,
    RVA_COMMON_SLOT11        = 0x0ae368u,
    RVA_MOUNT_STEP           = 0x0af598u,
    RVA_SET_MOTION           = 0x0aff40u,
    RVA_SET_MOTION_LOOP      = 0x0affacu,
    RVA_SET_MOTION_PAIR      = 0x0b04b4u,
    RVA_MOTION_WINDOW        = 0x0b0a24u,
    RVA_MOTION_CROSSED       = 0x0b0a30u,
    RVA_IS_MOTION_END        = 0x0b0a84u,
    RVA_PART_MEAT_BASE       = 0x0bab88u,
    RVA_PART_MEAT_ALT        = 0x0babb8u,
    RVA_SET_TARGET_MODE      = 0x0bc8b0u,
    RVA_START_FLY_MODE       = 0x0bca40u,
    RVA_CHECK_LANDED         = 0x0bf5e8u,
    RVA_CLEAR_C0410          = 0x0c0410u,
    RVA_CAM_SHAKE_JOINT      = 0x0c24d8u,
    RVA_TARGET_REFRESH       = 0x0c46c8u,
    RVA_SELECT_DATASET       = 0x0c833cu,
    RVA_COMMON_SLOT10        = 0x0c9f38u,
    RVA_STAGE_RAYCAST        = 0x183ad0u,
    RVA_EFX_STOP             = 0x32a400u,
    RVA_SOUND_QUEUE          = 0x4efb98u,

    /* GU 1.4 static .rodata descriptors & singletons */
    RVA_SPLAYER_GOT          = 0x1838d80u,
    RVA_SSTAGE_GOT           = 0x1839320u,
    RVA_SENGINE_PTR          = 0x1896f5cu,
    RVA_TURN_DESC_2_1        = 0x17eb6d4u,
    RVA_TURN_DESC_2_2        = 0x17eb6dcu,

    /* PEL IDs & SDK projectile routes */
    AURA_SLOT_COUNT          = 3u,
    PEL_ID_COMMON_ROAR_WAVE  = 120u,
    PEL_ID_CRIMSON_BURST     = 2300u,
    PEL_ID_SPIKE_RAIN_SKY    = 2301u,

    ROUTE_SPEAR_IMPACT       = 0u, /* PEL 1    */
    ROUTE_TAR_POOL           = 1u, /* PEL 90   */
    ROUTE_STANDING_SPIKE     = 2u, /* PEL 91   */
    ROUTE_FALLING_SPEAR      = 3u, /* PEL 121  */
    ROUTE_CHEST_FOUNTAIN     = 4u, /* PEL 210  */
    ROUTE_SPIKE_EXIT         = 5u, /* PEL 2303 */

    PROJ_KIND_SH00           = 0u,
    PROJ_KIND_SH01           = 1u,
    PROJ_KIND_SH11           = 2u,

    /* Non-MSS sound request IDs in snd_em072_02.srqr */
    SE_RAIN                  = 10208u,
    SE_PRE_SKEWER            = 10209u,
    SE_SKEWER                = 10210u,
    SE_SKEWER_END            = 10213u,
    SE_WING_OPEN             = 10217u,
    SE_ANGER                 = 10222u,
};

static const uint16_t kMoruAuraPelIds[3][AURA_SLOT_COUNT] = {
    {   0u,    0u,    0u},
    {2100u, 2101u, 2102u},
    {2200u, 2201u, 2202u},
};

static inline bool writable_span(uint32_t a, size_t n) { return a >= 0x10000u && a <= UINT32_MAX - n; }
static inline uint32_t read32(uint32_t a) { return a >= 0x1000u ? *(volatile uint32_t *)a : 0u; }
static inline uint16_t read16(uint32_t a) { return a >= 0x1000u ? *(volatile uint16_t *)a : 0u; }
static inline uint8_t  read8(uint32_t a)  { return a >= 0x1000u ? *(volatile uint8_t *)a  : 0u; }
static inline float    readf32(uint32_t a) { return *(volatile float *)a; }
static inline void write8(uint32_t a, uint8_t x)   { *(volatile uint8_t *)a  = x; }
static inline void write16(uint32_t a, uint16_t x) { *(volatile uint16_t *)a = x; }
static inline void write32(uint32_t a, uint32_t x) { *(volatile uint32_t *)a = x; }
static inline void writef32(uint32_t a, float x)   { *(volatile float *)a    = x; }
static inline void write_bytes(uint32_t a, const void *v, size_t n) { memcpy((void *)a, v, n); }
static inline uint32_t f2u(float x) { uint32_t u; memcpy(&u, &x, 4); return u; }

/* ---- Direct GU 1.4 Hard-Float Callees ---- */
static inline void gu_set_motion(uint32_t a, uint32_t mot, float blend, float start) {
    GU(void (*)(uint32_t, uint32_t, float, float), RVA_SET_MOTION)(a, mot, blend, start);
}
static inline void gu_set_motion_loop(uint32_t a, uint32_t mot, float blend, float start) {
    GU(void (*)(uint32_t, uint32_t, float, float), RVA_SET_MOTION_LOOP)(a, mot, blend, start);
}
static inline void gu_set_motion_pair(uint32_t a, uint32_t m0, uint32_t m1, uint32_t flag, float blend, float s0, float s1) {
    GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t, float, float, float), RVA_SET_MOTION_PAIR)(a, m0, m1, flag, blend, s0, s1);
}
static inline uint32_t gu_is_motion_end(uint32_t a) {
    return GU(uint32_t (*)(uint32_t), RVA_IS_MOTION_END)(a);
}
static inline uint32_t gu_motion_window(uint32_t a, uint32_t mode, uint32_t out_ptr, float f0, float f1) {
    return GU(uint32_t (*)(uint32_t, uint32_t, uint32_t, float, float), RVA_MOTION_WINDOW)(a, mode, out_ptr, f0, f1);
}
static inline uint32_t gu_motion_crossed(uint32_t a, float frame) {
    return GU(uint32_t (*)(uint32_t, float), RVA_MOTION_CROSSED)(a, frame);
}
static inline void gu_set_target_mode(uint32_t a, uint32_t mode) {
    GU(void (*)(uint32_t, uint32_t), RVA_SET_TARGET_MODE)(a, mode);
}
static inline void gu_stop_move(uint32_t a) {
    GU(void (*)(uint32_t), RVA_STOP_MOVE)(a);
}
static inline void gu_turn_to_target(uint32_t a, uint32_t rate, uint32_t mode) {
    GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_TURN_TO_TARGET)(a, rate, mode);
}
static inline void gu_attack_flag(uint32_t a, uint32_t ch, uint32_t val) {
    GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_ATTACK_FLAG)(a, ch, val);
}
static inline uint32_t gu_attack_ex(uint32_t a, uint32_t ch, uint32_t htd, uint32_t mode) {
    return GU(uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_ATTACK_EX)(a, ch, htd, mode);
}
static inline void gu_cam_shake(uint32_t a, uint32_t joint, uint32_t kind, uint32_t arg3) {
    GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_CAM_SHAKE_JOINT)(a, joint, kind, arg3);
}
static inline void gu_req_action_next(uint32_t a, uint32_t grp, uint32_t slot, uint32_t arg3) {
    GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_REQ_ACTION_NEXT)(a, grp, slot, arg3);
}
static inline void gu_set_action_now(uint32_t a, uint32_t grp, uint32_t slot, uint32_t arg3) {
    GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_SET_ACTION_NOW)(a, grp, slot, arg3);
}
static inline void gu_start_fly_mode(uint32_t a, float height) {
    GU(void (*)(uint32_t, float), RVA_START_FLY_MODE)(a, height);
}
static inline uint32_t gu_check_landed(uint32_t a, float thresh) {
    return GU(uint32_t (*)(uint32_t, float), RVA_CHECK_LANDED)(a, thresh);
}
static inline void gu_efx_stop(uint32_t h, uint32_t force) {
    GU(void (*)(uint32_t, uint32_t), RVA_EFX_STOP)(h, force);
}

/* ---- Actor Instance & Projectile State ---- */
static uint32_t g_actor = 0u;
static uint32_t g_record = 0u;
static uint32_t g_stamp = 0u;
static int32_t  g_roster = -1;
static uint32_t g_generation = 0u;
static uint8_t  g_area = 0xFFu;

static MoruRuntimeState g_moru;
static MoruActionRuntime g_act_rt;
static MoruTarPoolTable g_tar_pools;
static uint32_t g_meat_actor = 0u;
static uint8_t  g_meat_ex_active = 0xFFu;
static uint32_t g_ult_shown_actor = 0u;
static uint16_t g_last_moru_mot = 0u;
static uint32_t g_roar_wave_efx = 0u;
static float    g_roar_wave_ttl_f = 0.0f;
static uint16_t g_spike_serial = 0x1000u;

static struct {
    uint32_t actor;
    uint8_t mode;
    uint8_t area;
    uint32_t handles[AURA_SLOT_COUNT];
} g_aura;

/* SDK Shell00: Falling 3D Black Rain Spears (75 max across 7:158) */
#define MORU_MAX_SPEARS 80u
typedef struct {
    bool active;
    uint8_t area;
    uint32_t unit;
    uint32_t hit_id;
    float x, y, z;
    float vx, vy, vz;
    float floor_y;
    float age;
    float life;
    uint16_t yaw;
} MoruSpear;
static MoruSpear g_spears[MORU_MAX_SPEARS];

/* SDK Shell01: Stage-0 Black-Fluid Tar (75f) -> Stage-1 Standing 3D Black Spikes (150f) -> Exit Burst (225f) */
#define MORU_MAX_SPIKES 64u
typedef struct {
    bool active;
    bool hardened;
    bool retry_exit;
    uint8_t area;
    uint32_t key;
    uint32_t unit_tar;
    uint32_t unit_spike;
    uint32_t hit_id;
    uint16_t serial;
    float x, y, z;
    float age;
    float rearm;
} MoruSpike;
static MoruSpike g_spikes[MORU_MAX_SPIKES];
static uint32_t g_next_spike_key = 1u;

/* SDK Shell11: Chest Sky Fountains (3 shots in 7:158) */
#define MORU_MAX_FOUNTAINS 8u
typedef struct {
    bool active;
    uint32_t unit;
    uint32_t hit_id;
    float x, y, z;
    float age;
} MoruFountain;
static MoruFountain g_fountains[MORU_MAX_FOUNTAINS];

static bool is_moru_actor(uint32_t actor) {
    return actor && actor == g_actor &&
           read16(actor + 0xb5f0u) == MORU_SPECIES_ID &&
           read16(actor + 0xb5f4u) == MORU_SPECIES_ID &&
           read32(actor + 0x490u) == MORU_BONE_COUNT;
}

static bool is_active_moru_quest(void) {
    return g_actor != 0u && moru_current_quest() == MORU_QUEST_ID && is_moru_actor(g_moru.actor);
}

static float read_unit_dt(uint32_t unit) {
    float dt = readf32(unit + 0x1cu);
    return (dt >= 0.02f && dt <= 4.0f) ? dt : 1.0f;
}

static bool moru_efx_alive(uint32_t eff) {
    if (eff < 0x10000u || !writable_span(eff, 0x10u)) return false;
    return ((read32(eff + 0xcu) & 7u) - 1u) < 2u;
}

static void moru_se_xyz(uint32_t actor, uint32_t request, const float xyz[3]) {
    if (!is_moru_actor(actor)) return;
    uint32_t engine = read32(MAIN + RVA_SENGINE_PTR);
    if (!engine) return;
    GU(void (*)(uint32_t, uint32_t, uint32_t, const float *, uint32_t, int32_t), RVA_SOUND_QUEUE)(
        engine, request, actor, xyz, read8(actor + 0x1054u), -2
    );
}

static void moru_se_actor(uint32_t actor, uint32_t request) {
    if (!is_moru_actor(actor)) return;
    float xyz[3] = { readf32(actor + 0x40u), readf32(actor + 0x44u), readf32(actor + 0x48u) };
    moru_se_xyz(actor, request, xyz);
}

static void wing_open_se(uint32_t actor, uint16_t mot, float prev, float cur) {
    unsigned frame;
    switch (mot) {
    case 0x23cu: case 0x23du: frame = 74u; break;
    case 0x23fu: case 0x240u: frame = 78u; break;
    case 0x242u: case 0x246u: frame = 160u; break;
    case 0x24du: case 0x24fu: frame = 148u; break;
    case 0x254u: frame = 179u; break;
    default: return;
    }
    if (prev < (float)frame && cur >= (float)frame) {
        moru_se_actor(actor, SE_WING_OPEN);
    }
}

/* Called synchronously from spikes.rs on GU particle release so handles never go stale. */
void moru_proj_unit_released(uint32_t unit) {
    if (!unit) return;
    for (unsigned i = 0u; i < MORU_MAX_SPEARS; i++) {
        if (g_spears[i].unit == unit) g_spears[i].unit = 0u;
    }
    for (unsigned i = 0u; i < MORU_MAX_SPIKES; i++) {
        if (g_spikes[i].unit_tar == unit) g_spikes[i].unit_tar = 0u;
        if (g_spikes[i].unit_spike == unit) g_spikes[i].unit_spike = 0u;
    }
    for (unsigned i = 0u; i < MORU_MAX_FOUNTAINS; i++) {
        if (g_fountains[i].unit == unit) g_fountains[i].unit = 0u;
    }
}

static void stop_all_projectiles(uint32_t owner) {
    for (unsigned i = 0u; i < MORU_MAX_SPEARS; i++) {
        if (!g_spears[i].active) continue;
        if (g_spears[i].hit_id && owner) moru_proj_cancel(owner, g_spears[i].hit_id);
        if (g_spears[i].unit) moru_proj_stop(g_spears[i].unit);
        memset(&g_spears[i], 0, sizeof(g_spears[i]));
    }
    for (unsigned i = 0u; i < MORU_MAX_SPIKES; i++) {
        if (!g_spikes[i].active) continue;
        if (g_spikes[i].hit_id && owner) moru_proj_cancel(owner, g_spikes[i].hit_id);
        if (g_spikes[i].unit_tar) moru_proj_stop(g_spikes[i].unit_tar);
        if (g_spikes[i].unit_spike) {
            if (!moru_stop_spike(g_spikes[i].key, g_spikes[i].unit_spike)) {
                moru_proj_stop(g_spikes[i].unit_spike);
            }
        }
        memset(&g_spikes[i], 0, sizeof(g_spikes[i]));
    }
    for (unsigned i = 0u; i < MORU_MAX_FOUNTAINS; i++) {
        if (!g_fountains[i].active) continue;
        if (g_fountains[i].hit_id && owner) moru_proj_cancel(owner, g_fountains[i].hit_id);
        if (g_fountains[i].unit) moru_proj_stop(g_fountains[i].unit);
        memset(&g_fountains[i], 0, sizeof(g_fountains[i]));
    }
    moru_tar_pools_clear(&g_tar_pools);
    moru_clear_spikes();
}

static void stop_moru_common_roar_wave(void) {
    if (g_roar_wave_efx != 0u) {
        if (moru_efx_alive(g_roar_wave_efx)) {
            gu_efx_stop(g_roar_wave_efx, 0u);
        }
        g_roar_wave_efx = 0u;
    }
    g_roar_wave_ttl_f = 0.0f;
}

static void stop_moru_aura(void) {
    for (unsigned k = 0u; k < AURA_SLOT_COUNT; k++) {
        uint32_t h = g_aura.handles[k];
        if (moru_efx_alive(h)) {
            gu_efx_stop(h, 1u);
        }
        g_aura.handles[k] = 0u;
    }
    g_aura.mode = MORU_AURA_OFF;
}

static void reset_actor_state(uint32_t actor, uint32_t stamp, int32_t roster) {
    uint32_t prev = g_actor;
    stop_all_projectiles(prev);
    stop_moru_common_roar_wave();
    stop_moru_aura();

    g_actor = actor;
    g_record = actor ? read32(actor + 0x1428u) : 0u;
    g_stamp = stamp;
    g_roster = roster;
    g_generation++;
    g_area = actor ? read8(actor + 0x1054u) : 0xFFu;

    memset(&g_moru, 0, sizeof(g_moru));
    memset(&g_act_rt, 0, sizeof(g_act_rt));
    memset(&g_aura, 0, sizeof(g_aura));
    g_aura.actor = actor;
    g_last_moru_mot = 0u;
    g_meat_actor = 0u;
    g_meat_ex_active = 0xFFu;
    g_ult_shown_actor = 0u;
}

/* ---- Terrain Raycast (exact 0xFBA2BC..0xFBA328 GU sStage::raycastFloor) ---- */
static bool probe_stage_floor(uint32_t actor, float wx, float ref_y, float wz, float *out_y) {
    uint32_t sstage_got = read32(MAIN + RVA_SSTAGE_GOT);
    uint32_t sstage = (sstage_got >= 0x10000u) ? read32(sstage_got) : 0u;
    if (sstage < 0x10000u) return false;
    uint8_t area = read8(actor + 0x1054u);
    uint8_t sub  = read8(actor + 0x1065u);
    uint32_t mask = (GU(uint32_t (*)(uint32_t, uint32_t), RVA_SUBAREA_FLAG)(area, sub) == 1u) ? 0x80u : 0u;
    float pos[4] = { wx, ref_y, wz, 0.0f };
    uint8_t hit = 0u;
    typedef float (*RaycastFn)(uint32_t, const float *, uint32_t, uint32_t, uint8_t *, uint32_t, uint32_t);
    float fy = GU(RaycastFn, RVA_STAGE_RAYCAST)(sstage, pos, 0u, area, &hit, 0u, mask);
    if (!hit) return false;
    if ((ref_y - fy) >= 1000.0f) return false;
    *out_y = fy;
    return true;
}

/* ---- Visual State, Material Anims, Hitzones, Aura & Roar Wave ---- */
static void sync_moru_material_anims(uint32_t actor) {
    uint32_t mat_arr = read32(actor + 0xf8u);
    uint32_t mat_cnt = read32(actor + 0xfcu);
    if (mat_arr < 0x10000u || mat_cnt == 0u || mat_cnt > 64u) return;
    if (read8(actor + 0x168u) == 0u) write8(actor + 0x168u, 1u);
    for (uint32_t i = 0u; i < mat_cnt; i++) {
        uint32_t mat_obj = read32(mat_arr + 4u * i);
        if (mat_obj < 0x10000u) continue;
        uint32_t mtype = (read32(mat_obj + 0x18u) >> 22) & 0xFFu;
        uint16_t want = 0xFFFFu;
        if (mtype == 60u) want = g_moru.mat60_anim;
        else if (mtype == 61u) want = g_moru.mat61_anim;
        else if (mtype == 62u || mtype == 63u) want = g_moru.mat62_anim;
        else continue;
        if (read32(mat_obj + 0x74u) < 0x10000u) continue;
        if (read16(mat_obj + 0x50u) != want) {
            write32(mat_obj + 0x50u, (uint32_t)want);
            write32(mat_obj + 0x54u, 0u);
        }
    }
}

static bool is_moru_roar_action(uint8_t cat, uint8_t act) {
    return (cat == 1u && (act == 0u || act == 3u || act == 8u || act == 9u || (act >= 20u && act <= 23u))) ||
           (cat == 13u && (act == 9u || act == 11u)) ||
           (cat == 16u);
}

static void refresh_moru_state(uint32_t actor, bool step_timers) {
    uint32_t rec = read32(actor + 0x1428u);
    if (rec < 0x10000u) return;

    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    uint8_t rage_state = read8(rec + 0x518u);

    int32_t cur_hp = (int32_t)read32(rec + 0x370u);
    int32_t ref_hp = (g_moru.actor == actor && g_moru.init_hp > cur_hp) ? g_moru.init_hp : cur_hp;
    bool low_hp = (cur_hp > 0) && (ref_hp > 0) && ((int64_t)cur_hp * 2 <= (int64_t)ref_hp);

    MoruActorInputs in;
    memset(&in, 0, sizeof(in));
    bool in_native_roar = (g_last_moru_mot == 0x0251u || g_last_moru_mot == 0x0252u) || is_moru_roar_action(cat, act);
    in.dt             = step_timers ? read_unit_dt(actor) : 0.0f;
    in.step_timers    = step_timers;
    in.enraged        = (rage_state == 1u);
    in.dead_or_sleep  = (read8(rec + 0x5d02u) != 0u) || (cat == 11u) || (cat == 14u);
    in.wing_attack    = moru_is_wing_mouth_action(cat, act) || in_native_roar;
    in.breath_attack  = (cat == 7u && (act == 8u || act == 9u || act == 42u || act == 44u || act == 49u ||
                                       act == 50u || act == 56u || act == 80u || act == 81u || act == 82u ||
                                       act == 86u || act == 88u || act == 91u));
    in.in_stage1_roar = (((cat == 7u && (act == 144u || act == 83u)) || g_last_moru_mot == 0x0251u)) && !low_hp;
    in.in_stage2_roar = (cat == 7u && act == 181u) || (g_last_moru_mot == 0x0252u) ||
                        (((cat == 7u && (act == 144u || act == 83u))) && low_hp);
    in.action_frame   = readf32(actor + 0x500u);
    in.head_broken    = (read8(rec + 0x3bcu + 12u * 0u) >= 1u);
    in.rclaw_broken   = (read8(rec + 0x3bcu + 12u * 3u) >= 1u);
    in.lclaw_broken   = (read8(rec + 0x3bcu + 12u * 4u) >= 1u);
    in.tail_broken    = ((read16(rec + 0x3b4u) & 1u) != 0u) || (read8(rec + 0x3bcu + 12u * 6u) >= 1u);
    in.cur_hp         = cur_hp;

    moru_state_step(&g_moru, actor, &in);
    write_bytes(actor + 0x110u, g_moru.vis, sizeof(g_moru.vis));
    sync_moru_material_anims(actor);

    if (in.dead_or_sleep || in.cur_hp <= 0) {
        stop_all_projectiles(actor);
        stop_moru_common_roar_wave();
    }
}

static void sync_moru_hitzones(uint32_t actor) {
    uint8_t want_ex = (g_moru.phase != MORU_PHASE_NORMAL) ? 1u : 0u;
    if (g_meat_actor == actor && g_meat_ex_active == want_ex) return;
    if (read32(actor + 0x75ecu) < 0x10000u) return;
    for (uint32_t row = 0u; row < 8u; row++) {
        if (want_ex) {
            GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_PART_MEAT_ALT)(actor, row, row);
        } else {
            GU(void (*)(uint32_t, uint32_t), RVA_PART_MEAT_BASE)(actor, row);
        }
    }
    g_meat_actor = actor;
    g_meat_ex_active = want_ex;
}

static void post_moru_one_shot_pel(uint32_t actor, uint16_t pel_id) {
    if (pel_id == 0u || read32(actor + 0xb624u) < 0x10000u) return;
    uint32_t req = actor + 0xb640u;
    write8(req + 0xcu, read8(actor + 0x1054u));
    GU(uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_UENEMY_POST_PEL)(actor, 2u, pel_id, req);
}

static void post_moru_common_roar_wave(uint32_t actor) {
    stop_moru_common_roar_wave();
    uint32_t cpel = read32(actor + 0x1358u);
    if (cpel >= 0x10000u) {
        uint32_t req = actor + 0xb640u;
        GU(void (*)(uint32_t), RVA_CEFFECTREQ_INIT)(req);
        write8(req + 0x0cu, read8(actor + 0x1054u));
        uint32_t h = GU(uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_UENEMY_POST_COM_PEL)(
            actor, 1u, PEL_ID_COMMON_ROAR_WAVE, req
        );
        if (h >= 0x10000u) {
            g_roar_wave_efx = h;
            g_roar_wave_ttl_f = 22.5f;
        }
    }
}

static void sync_moru_persistent_aura(uint32_t actor) {
    uint8_t area = read8(actor + 0x1054u);
    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    if (cat == 12u && act == 0xFFu) return;

    if (g_aura.actor != actor) {
        memset(&g_aura, 0, sizeof(g_aura));
        g_aura.actor = actor;
    }

    uint8_t want = g_moru.aura_mode;
    if (want > MORU_AURA_CRIMSON) want = MORU_AURA_OFF;
    if (want == MORU_AURA_OFF && g_aura.mode == MORU_AURA_OFF) return;

    if (want != MORU_AURA_OFF && g_aura.mode == want && g_aura.area == area) {
        bool all_live = true;
        for (unsigned k = 0u; k < AURA_SLOT_COUNT; k++) {
            if (!moru_efx_alive(g_aura.handles[k])) { all_live = false; break; }
        }
        if (all_live) return;
    }

    uint8_t old_mode = g_aura.mode;
    stop_moru_aura();

    if (want != MORU_AURA_OFF && read32(actor + 0xb624u) >= 0x10000u) {
        uint32_t req = actor + 0xb640u;
        write8(req + 0xcu, area);
        for (unsigned k = 0u; k < AURA_SLOT_COUNT; k++) {
            uint32_t pel_id = kMoruAuraPelIds[want][k];
            if (pel_id != 0u) {
                g_aura.handles[k] = GU(uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t), RVA_UENEMY_POST_PEL)(
                    actor, 2u, pel_id, req
                );
            }
        }
    }

    if (old_mode == MORU_AURA_OFF && want != MORU_AURA_OFF && g_aura.handles[0]) {
        moru_se_actor(actor, SE_ANGER);
    }
    g_aura.mode = want;
    g_aura.area = area;
}

static void queue_stage2_roar_if_pending(uint32_t actor) {
    if (!g_moru.pending_stage2_roar || g_moru.actor != actor) return;
    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    if (cat == 7u && act == 181u) return;
    if (cat <= 2u) {
        gu_set_action_now(actor, 7u, 181u, 0u);
    } else if (cat == 7u || cat == 4u) {
        if (read8(actor + 0x73e5u) == 0u || read8(actor + 0x73e6u) != 7u || read8(actor + 0x73e7u) != 181u) {
            gu_req_action_next(actor, 7u, 181u, 0u);
        }
    }
}

/* ---- Hunter Resolution ---- */
static uint32_t resolve_hunter_unit(unsigned idx) {
    if (idx >= 4u) return 0u;
    uint32_t splayer_va = read32(MAIN + RVA_SPLAYER_GOT);
    uint32_t splayer = (splayer_va >= 0x10000u) ? read32(splayer_va) : 0u;
    uint32_t pl = (splayer >= 0x10000u) ? read32(splayer + 0x1cu + 4u * idx) : 0u;
    if (pl < 0x10000u || read32(pl) < 0x10000u) return 0u;
    return pl;
}

static bool find_live_hunter_pos_in_area(uint8_t area, float *out_x, float *out_z) {
    for (unsigned i = 0u; i < 4u; i++) {
        uint32_t pl = resolve_hunter_unit(i);
        if (pl < 0x10000u) continue;
        if (read8(pl + 0x1054u) != area) continue;
        *out_x = readf32(pl + 0x40u);
        *out_z = readf32(pl + 0x48u);
        return true;
    }
    return false;
}

/* ---- SDK Projectiles: Black Rain Spears (Shell00), Tar->Spikes (Shell01), Chest Fountain (Shell11) ---- */

static void spawn_sky_black_rain_spear(uint32_t actor, float wx, float sky_y, float wz, uint16_t yaw_u16, float scale) {
    MoruSpear *sp = NULL;
    for (unsigned i = 0u; i < MORU_MAX_SPEARS; i++) {
        if (!g_spears[i].active) { sp = &g_spears[i]; break; }
    }
    if (!sp) return;

    uint32_t rec = read32(actor + 0x1428u);
    float my = (rec >= 0x10000u) ? readf32(rec + 0x44u) : (sky_y - 820.0f);
    float floor_y = my;
    probe_stage_floor(actor, wx, my + 200.0f, wz, &floor_y);

    float yaw_rad = (float)yaw_u16 * (6.283185307f / 65536.0f);
    float vx = sinf(yaw_rad) * 3.0f;
    float vy = -44.0f;
    float vz = cosf(yaw_rad) * 3.0f;
    float pos[3] = { wx, sky_y, wz };
    uint16_t ang[3] = { 0x8000u, yaw_u16, 0u };
    uint32_t unit = moru_proj_emit(ROUTE_FALLING_SPEAR, pos, ang, f2u(scale));
    uint32_t hit_id = moru_proj_spawn_hit(actor, PROJ_KIND_SH00, 0xFFFFu);

    memset(sp, 0, sizeof(*sp));
    sp->active = true;
    sp->area = read8(actor + 0x1054u);
    sp->unit = unit;
    sp->hit_id = hit_id;
    sp->x = wx; sp->y = sky_y; sp->z = wz;
    sp->vx = vx; sp->vy = vy; sp->vz = vz;
    sp->floor_y = floor_y;
    sp->age = 0.0f;
    sp->life = 26.0f;
    sp->yaw = yaw_u16;
}

static void fire_sky_black_rain_volley(uint32_t actor, uint32_t rec, float radius, float base_deg, bool include_hunter) {
    static const float kRadialSpearScales[4] = {1.05f, 1.35f, 1.55f, 1.75f};
    float mx = readf32(rec + 0x40u);
    float my = readf32(rec + 0x44u);
    float mz = readf32(rec + 0x48u);
    float sky_y = my + 820.0f;
    uint16_t mon_yaw = read16(rec + 0x54u);
    float mon_rad = (float)mon_yaw * (6.283185307f / 65536.0f);
    float ms = sinf(mon_rad);
    float mc = cosf(mon_rad);

    for (unsigned k = 0u; k < 4u; k++) {
        float ang = (base_deg + 90.0f * (float)k) * (3.1415926535f / 180.0f);
        float side_dist = sinf(ang) * radius;
        float fwd_dist  = cosf(ang) * radius;
        float wx = mx + ms * fwd_dist + mc * side_dist;
        float wz = mz + mc * fwd_dist - ms * side_dist;
        uint16_t spear_yaw = (uint16_t)(mon_yaw + (uint16_t)(k * 16384u));
        spawn_sky_black_rain_spear(actor, wx, sky_y, wz, spear_yaw, kRadialSpearScales[k]);
    }
    if (include_hunter) {
        float hx = readf32(rec + 0x1d0u);
        float hz = readf32(rec + 0x1d8u);
        find_live_hunter_pos_in_area(read8(actor + 0x1054u), &hx, &hz);
        spawn_sky_black_rain_spear(actor, hx, sky_y, hz, mon_yaw, 1.45f);
    }
}

static void spawn_chest_sky_fountain(uint32_t actor, uint32_t rec) {
    MoruFountain *fn = NULL;
    for (unsigned i = 0u; i < MORU_MAX_FOUNTAINS; i++) {
        if (!g_fountains[i].active) { fn = &g_fountains[i]; break; }
    }
    if (!fn) fn = &g_fountains[0];
    if (fn->active) {
        if (fn->hit_id) moru_proj_cancel(actor, fn->hit_id);
        if (fn->unit) moru_proj_stop(fn->unit);
    }
    float pos[3] = { readf32(rec + 0x40u), readf32(rec + 0x44u) + 180.0f, readf32(rec + 0x48u) };
    uint16_t ang[3] = { 0u, read16(rec + 0x54u), 0u };
    uint32_t unit = moru_proj_emit(ROUTE_CHEST_FOUNTAIN, pos, ang, f2u(1.25f));
    uint32_t hit_id = moru_proj_spawn_hit(actor, PROJ_KIND_SH11, 0xFFFFu);

    fn->active = true;
    fn->unit = unit;
    fn->hit_id = hit_id;
    fn->x = pos[0]; fn->y = pos[1]; fn->z = pos[2];
    fn->age = 0.0f;
}

static void spawn_ground_spike_at_rel(uint32_t actor, uint32_t rec, float trig_f, float side_dist, float fwd_dist) {
    if (gu_motion_crossed(actor, trig_f) != 1u) return;

    float mx = readf32(rec + 0x40u);
    float my = readf32(rec + 0x44u);
    float mz = readf32(rec + 0x48u);
    float rad = (float)read16(rec + 0x54u) * (6.283185307f / 65536.0f);
    float s = sinf(rad), co = cosf(rad);
    float wx = mx + fwd_dist * s + side_dist * co;
    float wz = mz + fwd_dist * co - side_dist * s;
    float floor_y = my;
    if (!probe_stage_floor(actor, wx, my, wz, &floor_y)) return;

    MoruSpike *slot = NULL;
    for (unsigned i = 0u; i < MORU_MAX_SPIKES; i++) {
        if (!g_spikes[i].active) { slot = &g_spikes[i]; break; }
    }
    if (!slot) {
        /* Recycle oldest slot cleanly without bursting */
        unsigned best = 0u;
        for (unsigned i = 1u; i < MORU_MAX_SPIKES; i++) {
            if (g_spikes[i].age > g_spikes[best].age) best = i;
        }
        slot = &g_spikes[best];
        moru_tar_pools_remove_at(&g_tar_pools, slot->area, slot->x, slot->z);
        if (slot->hit_id) moru_proj_cancel(actor, slot->hit_id);
        if (slot->unit_tar) moru_proj_stop(slot->unit_tar);
        if (slot->unit_spike && !moru_stop_spike(slot->key, slot->unit_spike)) {
            moru_proj_stop(slot->unit_spike);
        }
    }

    float pos[3] = { wx, floor_y, wz };
    uint16_t ang[3] = { 0u, read16(rec + 0x54u), 0u };
    uint32_t tar_unit = moru_proj_emit(ROUTE_TAR_POOL, pos, ang, f2u(1.0f));
    if (!tar_unit) return;

    uint8_t area = read8(actor + 0x1054u);
    memset(slot, 0, sizeof(*slot));
    slot->active = true;
    slot->area = area;
    slot->key = g_next_spike_key++;
    if (g_next_spike_key == 0u) g_next_spike_key = 1u;
    slot->unit_tar = tar_unit;
    slot->x = wx; slot->y = floor_y; slot->z = wz;
    slot->age = 0.0f;

    moru_se_xyz(actor, SE_PRE_SKEWER, pos);
    moru_tar_pools_spawn(&g_tar_pools, area, wx, floor_y, wz, MORU_TAR_POOL_STAGE0_FRAMES);
}

static void tick_black_spike_mine_rel(uint32_t actor, uint32_t rec, float cur_f, float trig_f, float fwd_dist, float side_dist) {
    if (cur_f >= trig_f - 12.0f && cur_f <= trig_f + 12.0f) {
        spawn_ground_spike_at_rel(actor, rec, trig_f, side_dist, fwd_dist);
    }
}

static void tick_black_spike_mine_at_hunter(uint32_t actor, uint32_t rec, float cur_f, float trig_f) {
    if (!(cur_f >= trig_f - 12.0f && cur_f <= trig_f + 12.0f)) return;
    float mx = readf32(rec + 0x40u);
    float mz = readf32(rec + 0x48u);
    float hx = readf32(rec + 0x1d0u);
    float hz = readf32(rec + 0x1d8u);
    find_live_hunter_pos_in_area(read8(actor + 0x1054u), &hx, &hz);
    float dx = hx - mx, dz = hz - mz;
    float rad = (float)read16(rec + 0x54u) * (6.283185307f / 65536.0f);
    float s = sinf(rad), co = cosf(rad);
    float fwd_dist  = dx * s + dz * co;
    float side_dist = dx * co - dz * s;
    spawn_ground_spike_at_rel(actor, rec, trig_f, side_dist, fwd_dist);
}

static void tick_ultimate_spike_ring(uint32_t actor, uint32_t rec, float cur_f, float trig_f, float radius, float base_deg) {
    if (!(cur_f >= trig_f - 12.0f && cur_f <= trig_f + 12.0f)) return;
    for (unsigned k = 0u; k < 4u; k++) {
        float ang = (base_deg + 90.0f * (float)k) * (3.1415926535f / 180.0f);
        float side_dist = sinf(ang) * radius;
        float fwd_dist  = cosf(ang) * radius;
        spawn_ground_spike_at_rel(actor, rec, trig_f, side_dist, fwd_dist);
    }
}

static void tick_ground_spike_wave_polar(uint32_t actor, uint32_t rec, float cur_f, float trig_f, float dist, float deg_offset) {
    float ang = deg_offset * (3.1415926535f / 180.0f);
    tick_black_spike_mine_rel(actor, rec, cur_f, trig_f, cosf(ang) * dist, sinf(ang) * dist);
}

static void tick_all_projectiles(uint32_t actor, float dt) {
    uint8_t cur_area = read8(actor + 0x1054u);
    uint16_t zero_ang[3] = { 0u, 0u, 0u };

    /* 1. Black Rain Spears (Shell00) */
    for (unsigned i = 0u; i < MORU_MAX_SPEARS; i++) {
        MoruSpear *sp = &g_spears[i];
        if (!sp->active) continue;
        if (sp->area != cur_area) {
            if (sp->hit_id) moru_proj_cancel(actor, sp->hit_id);
            if (sp->unit) moru_proj_stop(sp->unit);
            memset(sp, 0, sizeof(*sp));
            continue;
        }
        bool hit_target = false;
        if (sp->hit_id) {
            int32_t c = moru_proj_contact(actor, sp->hit_id);
            if (c >= 0 && c != 255) hit_target = true;
        }
        float prev[3] = { sp->x, sp->y, sp->z };
        sp->x += sp->vx * dt;
        sp->y += sp->vy * dt;
        sp->z += sp->vz * dt;
        sp->age += dt;
        float curr[3] = { sp->x, sp->y, sp->z };

        if (hit_target || sp->y <= sp->floor_y || sp->age >= sp->life) {
            if (sp->hit_id) moru_proj_cancel(actor, sp->hit_id);
            if (sp->unit) moru_proj_stop(sp->unit);
            float imp[3] = { sp->x, (sp->y < sp->floor_y) ? sp->floor_y : sp->y, sp->z };
            uint16_t imp_ang[3] = { 0u, sp->yaw, 0u };
            moru_proj_emit(ROUTE_SPEAR_IMPACT, imp, imp_ang, f2u(1.0f));
            memset(sp, 0, sizeof(*sp));
            continue;
        }
        if (sp->unit) moru_proj_move(sp->unit, curr);
        if (sp->hit_id) {
            moru_proj_sweep_hit(actor, sp->hit_id, PROJ_KIND_SH00, prev, curr, f2u(165.0f), f2u(sp->life));
        }
    }

    /* 2. Ground Tar Pools (75f) -> Standing 3D Black Spikes (150f) -> Exit Burst (225f) */
    for (unsigned i = 0u; i < MORU_MAX_SPIKES; i++) {
        MoruSpike *sp = &g_spikes[i];
        if (!sp->active) continue;
        if (sp->area != cur_area) {
            moru_tar_pools_remove_at(&g_tar_pools, sp->area, sp->x, sp->z);
            if (sp->hit_id) moru_proj_cancel(actor, sp->hit_id);
            if (sp->unit_tar) moru_proj_stop(sp->unit_tar);
            if (sp->unit_spike && !moru_stop_spike(sp->key, sp->unit_spike)) {
                moru_proj_stop(sp->unit_spike);
            }
            memset(sp, 0, sizeof(*sp));
            continue;
        }
        if (sp->retry_exit) {
            float pos[3] = { sp->x, sp->y, sp->z };
            moru_proj_emit(ROUTE_SPIKE_EXIT, pos, zero_ang, f2u(1.0f));
            memset(sp, 0, sizeof(*sp));
            continue;
        }

        sp->age += dt;

        /* Stage 0 -> Stage 1 hardening at 75.0f */
        if (!sp->hardened) {
            if (sp->age >= 75.0f) {
                moru_tar_pools_remove_at(&g_tar_pools, sp->area, sp->x, sp->z);
                if (sp->unit_tar) {
                    moru_proj_stop(sp->unit_tar);
                    sp->unit_tar = 0u;
                }
                float pos[3] = { sp->x, sp->y, sp->z };
                uint32_t su = moru_proj_emit(ROUTE_STANDING_SPIKE, pos, zero_ang, f2u(1.0f));
                if (!su) {
                    /* PEL 91 rejected at particle cap: terminate cleanly with zero invisible hitbox! */
                    memset(sp, 0, sizeof(*sp));
                    continue;
                }
                sp->hardened = true;
                sp->unit_spike = su;
                sp->serial = (uint16_t)(g_spike_serial += 0x1993u);
                if (sp->serial == 0xFFFFu) sp->serial = 1u;
                sp->hit_id = moru_proj_spawn_hit(actor, PROJ_KIND_SH01, sp->serial);
                moru_track_spike(sp->key, su);
                moru_se_xyz(actor, SE_SKEWER, pos);
                sp->rearm = 0.0f;
            } else if (sp->unit_tar) {
                moru_tar_pools_spawn(&g_tar_pools, sp->area, sp->x, sp->y, sp->z, 4.0f);
            }
        }

        /* Timed expiry at 225.0f (evaluated BEFORE contact check so exact landing on final tick bursts!) */
        if (sp->hardened && sp->age >= 225.0f) {
            if (sp->hit_id) {
                moru_proj_cancel(actor, sp->hit_id);
                sp->hit_id = 0u;
            }
            if (sp->unit_spike) {
                if (!moru_stop_spike(sp->key, sp->unit_spike)) {
                    moru_proj_stop(sp->unit_spike);
                }
                sp->unit_spike = 0u;
            }
            float pos[3] = { sp->x, sp->y, sp->z };
            uint32_t burst = moru_proj_emit(ROUTE_SPIKE_EXIT, pos, zero_ang, f2u(1.0f));
            moru_se_xyz(actor, SE_SKEWER_END, pos);
            if (!burst) {
                sp->hardened = false;
                sp->retry_exit = true;
            } else {
                memset(sp, 0, sizeof(*sp));
            }
            continue;
        }

        /* Stage 1 standing spike hitbox + 22.5f rearm after contact */
        if (sp->hardened && sp->age < 224.0f) {
            if (sp->hit_id && sp->rearm <= 0.0f) {
                int32_t c = moru_proj_contact(actor, sp->hit_id);
                if (c >= 0 && c != 255) {
                    sp->rearm = 22.5f;
                    moru_proj_cancel(actor, sp->hit_id);
                    sp->hit_id = 0u;
                }
            }
            if (sp->rearm > 0.0f) {
                sp->rearm -= dt;
                if (sp->rearm <= 0.0f) {
                    sp->rearm = 0.0f;
                    sp->serial = (uint16_t)(sp->serial + 0x1993u);
                    if (sp->serial == 0xFFFFu) sp->serial = 1u;
                    sp->hit_id = moru_proj_spawn_hit(actor, PROJ_KIND_SH01, sp->serial);
                }
            }
            if (sp->hit_id && sp->rearm <= 0.0f) {
                float p0[3] = { sp->x, sp->y + 60.0f, sp->z };
                moru_proj_sweep_hit(actor, sp->hit_id, PROJ_KIND_SH01, p0, p0, f2u(215.0f), f2u(150.0f));
            }
        }
    }

    /* 3. Chest Sky Fountains (Shell11) */
    for (unsigned i = 0u; i < MORU_MAX_FOUNTAINS; i++) {
        MoruFountain *fn = &g_fountains[i];
        if (!fn->active) continue;
        fn->age += dt;
        if (fn->age >= 30.0f) {
            if (fn->hit_id) moru_proj_cancel(actor, fn->hit_id);
            memset(fn, 0, sizeof(*fn));
            continue;
        }
        if (fn->hit_id) {
            float p0[3] = { fn->x, fn->y, fn->z };
            moru_proj_sweep_hit(actor, fn->hit_id, PROJ_KIND_SH11, p0, p0, f2u(165.0f), f2u(30.0f));
        }
    }
}

/* ---- Private CommonLarge Vtable Callbacks (6 slots: 10, 11, 119, 132, 133, 247) ---- */

/* Slot 11 (sUnit Pass 2, 0xC0759C): runs strictly after ALL uPlayerQuest::move (Pass 1)
 * and strictly before ALL uPlayerQuest::lateMove (Pass 3, 0x29C368), replacing the old
 * global 0x29C368 pre-hook with zero global player patch. */
static void on_post_move_11(uint32_t actor) {
    GU(void (*)(uint32_t), RVA_COMMON_SLOT11)(actor);
    if (!is_moru_actor(actor) || !is_active_moru_quest()) return;
    uint8_t moru_area = read8(actor + 0x1054u);
    for (unsigned s = 0u; s < 4u; s++) {
        uint32_t pl = resolve_hunter_unit(s);
        if (pl < 0x10000u || !writable_span(pl, 0x3300u)) continue;
        uint8_t pl_area = read8(pl + 0x1054u);
        uint32_t fsm    = read32(pl + 0x13c4u);
        uint16_t pl_cat = (fsm >= 0x10000u) ? (uint16_t)read8(fsm + 0x4d4u) : 0u;
        float cur_x = readf32(pl + 0x40u);
        float cur_y = readf32(pl + 0x44u);
        float cur_z = readf32(pl + 0x48u);
        if (pl_area == moru_area) {
            float drag_x = cur_x, drag_z = cur_z;
            if (moru_apply_tar_drag_step(&g_tar_pools, s, pl, pl_area, pl_cat,
                                         cur_x, cur_y, cur_z, &drag_x, &drag_z)) {
                float sx = drag_x - cur_x;
                float sz = drag_z - cur_z;
                writef32(pl + 0x40u, drag_x);
                writef32(pl + 0x48u, drag_z);
                if (read8(pl + 0x3274u) == 0u) {
                    writef32(pl + 0xe0u, readf32(pl + 0xe0u) + sx);
                    writef32(pl + 0xe8u, readf32(pl + 0xe8u) + sz);
                    uint32_t nbones = read32(pl + 0x490u);
                    uint32_t bbuf   = read32(pl + 0x494u);
                    if (nbones > 0u && nbones <= 256u && bbuf >= 0x10000u && writable_span(bbuf, nbones * 0xa0u)) {
                        for (uint32_t b = 0u; b < nbones; b++) {
                            uint32_t moff = bbuf + 0x40u + 0xa0u * b;
                            writef32(moff + 0u, readf32(moff + 0u) + sx);
                            writef32(moff + 8u, readf32(moff + 8u) + sz);
                        }
                    }
                }
            }
            bool add_active = (read8(pl + 0x3274u) == 0u && read8(pl + 0x1050u) != 0u);
            if (add_active && !moru_is_tar_immune_pl_action(pl_cat) &&
                moru_tar_pools_contains(&g_tar_pools, pl_area, readf32(pl + 0x40u), cur_y, readf32(pl + 0x48u))) {
                writef32(pl + 0x1040u, readf32(pl + 0x1040u) * MORU_TAR_DRAG_FACTOR);
                writef32(pl + 0x1048u, readf32(pl + 0x1048u) * MORU_TAR_DRAG_FACTOR);
                writef32(pl + 0x2fe0u, readf32(pl + 0x2fe0u) * MORU_TAR_DRAG_FACTOR);
                writef32(pl + 0x2fe8u, readf32(pl + 0x2fe8u) * MORU_TAR_DRAG_FACTOR);
            }
            /* Predict post-lateMove position for any hunter on move_line >= actor's line;
             * normal quest hunters (move_line 2 < 4) are refined with exact post-0x29C368
             * settled coordinates in on_late_move_10 immediately after 0x29C368 returns. */
            MoruHunterTarTrack *ht = &g_tar_pools.hunters[s];
            if (ht->valid && ht->player == pl) {
                float px = readf32(pl + 0x40u);
                float pz = readf32(pl + 0x48u);
                if (add_active) {
                    px += readf32(pl + 0x1040u) + readf32(pl + 0x2fe0u);
                    pz += readf32(pl + 0x1048u) + readf32(pl + 0x2fe8u);
                }
                ht->prev_x = px;
                ht->prev_z = pz;
            }
        } else {
            MoruHunterTarTrack *ht = &g_tar_pools.hunters[s];
            ht->player = pl; ht->area = pl_area; ht->valid = true;
            ht->prev_x = cur_x; ht->prev_z = cur_z;
        }
    }
}

/* Slot 10 (sUnit Pass 3, 0xC074F8): runs on move_line 4 strictly after normal quest
 * hunters' unhooked uPlayerQuest::lateMove (move_line 2, 0x29C368) completes. */
static void on_late_move_10(uint32_t actor) {
    GU(void (*)(uint32_t), RVA_COMMON_SLOT10)(actor);
    if (!is_moru_actor(actor) || !is_active_moru_quest()) return;
    uint32_t my_line = (read32(actor + 0x0cu) >> 3) & 0x7Fu;
    for (unsigned s = 0u; s < 4u; s++) {
        uint32_t pl = resolve_hunter_unit(s);
        if (pl < 0x10000u || !writable_span(pl + 0x40u, 12u)) continue;
        uint32_t pl_line = (read32(pl + 0x0cu) >> 3) & 0x7Fu;
        MoruHunterTarTrack *ht = &g_tar_pools.hunters[s];
        if (pl_line < my_line && ht->valid && ht->player == pl) {
            ht->prev_x = readf32(pl + 0x40u);
            ht->prev_z = readf32(pl + 0x48u);
        }
    }
}

/* Slot 119: runs before EMC A59FC on every active frame. */
static void on_update_119(uint32_t actor) {
    if (!is_moru_actor(actor)) return;
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u) {
        uint32_t is_alt = ((read8(rec + 0x1bau) | 2u) == 3u) ? 1u : 0u;
        GU(void (*)(uint32_t, uint32_t), RVA_SELECT_DATASET)(actor, is_alt);
    }
    float dt = read_unit_dt(actor);
    refresh_moru_state(actor, true);
    moru_tar_pools_tick(&g_tar_pools, dt);
    tick_all_projectiles(actor, dt);
    queue_stage2_roar_if_pending(actor);
    sync_moru_hitzones(actor);
    sync_moru_persistent_aura(actor);
    if (g_roar_wave_ttl_f > 0.0f) {
        g_roar_wave_ttl_f -= dt;
        if (g_roar_wave_ttl_f <= 0.0f) {
            stop_moru_common_roar_wave();
        }
    }
}

/* Slot 132: refreshes vis[4] + material anims and suppresses GU 72D34 overwrite via 71454(-1,-1,-1). */
static void on_parts_132(uint32_t actor) {
    if (!is_moru_actor(actor)) return;
    refresh_moru_state(actor, false);
    GU(void (*)(uint32_t, int32_t, int32_t, int32_t), RVA_SET_PART_ROWS)(actor, -1, -1, -1);
}

/* Slot 133: evaluates all 119 EMC 0x6F condition blocks + direct callers 0x9FDFC / 0xA1634. */
static uint32_t on_aicond_133(uint32_t actor, uint32_t cond_id) {
    if (!is_moru_actor(actor)) return 0u;
    uint32_t rec = read32(actor + 0x1428u);
    switch (cond_id) {
    case 0x1Eu: return (g_moru.phase == MORU_PHASE_RED) ? 1u : 0u;
    case 0x1Fu: return (g_moru.phase != MORU_PHASE_NORMAL) ? 1u : 0u;
    case 0x20u: return 0u;
    case 0x21u: return (rec >= 0x10000u && read8(rec + 0x3bcu + 12u * 3u) < 1u) ? 1u : 0u;
    case 0x22u: return (rec >= 0x10000u && read8(rec + 0x3bcu + 12u * 4u) < 1u) ? 1u : 0u;
    case 0x02u: return (rec >= 0x10000u) ? (uint32_t)read8(rec + 0x1bbu) : 0u;
    case 0x01u:
    case 0x04u: return 1u;
    default:    return 0u;
    }
}

/* Slot 247: ground vs airborne end-of-action split (called by resume_emc, A134C, 7A364). */
static void on_end_action_247(uint32_t actor) {
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u && read8(rec + 0x1bbu) != 0u) {
        gu_set_target_mode(actor, 0u);
        GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_SET_AIR_MODE)(actor, 1u, 5u);
        GU(void (*)(uint32_t, uint32_t), RVA_SCHEDULE_EMC)(actor, 0u);
        return;
    }
    GU(void (*)(uint32_t), RVA_COMMON_END_247)(actor);
}

static int bind_moru_vtable(uint32_t actor) {
    uint32_t *parent = (uint32_t *)(MAIN + RVA_COMMON_LARGE_VT);
    uint32_t *table  = *(uint32_t **)actor;
    if (!table || table == parent || table[5] == parent[5]) return 0;
    const struct { uint32_t slot; uint32_t fn; } slots[6] = {
        {  10u, (uint32_t)on_late_move_10 },
        {  11u, (uint32_t)on_post_move_11 },
        { 119u, (uint32_t)on_update_119 },
        { 132u, (uint32_t)on_parts_132 },
        { 133u, (uint32_t)on_aicond_133 },
        { 247u, (uint32_t)on_end_action_247 },
    };
    for (unsigned i = 0u; i < 6u; i++) {
        uint32_t cur = table[slots[i].slot];
        if (cur != parent[slots[i].slot] && cur != slots[i].fn) return 0;
    }
    for (unsigned i = 0u; i < 6u; i++) {
        if (table[slots[i].slot] != slots[i].fn) {
            __atomic_store_n(table + slots[i].slot, slots[i].fn, __ATOMIC_RELEASE);
        }
    }
    return 1;
}

/* ---- Action Helpers ---- */

static void arm_attack_pair(uint32_t actor, uint8_t htd0, uint8_t htd1, bool rearm) {
    if (htd0 != 0u) {
        if (rearm) gu_attack_flag(actor, 0u, 0u);
        gu_attack_ex(actor, 0u, (uint32_t)htd0, 0u);
    }
    if (htd1 != 0u) {
        if (rearm) gu_attack_flag(actor, 1u, 0u);
        gu_attack_ex(actor, 1u, (uint32_t)htd1, 0u);
    }
}

static uint32_t finish_custom_action(uint32_t actor) {
    if (g_moru.pending_stage2_roar && g_moru.actor == actor &&
        !(g_act_rt.cat == 7u && g_act_rt.act == 181u)) {
        gu_set_action_now(actor, 7u, 181u, 0u);
        return 0u;
    }
    if (g_act_rt.cat == 7u && (g_act_rt.act == 181u || g_act_rt.act == 144u) &&
        g_moru.phase == MORU_PHASE_RED && g_ult_shown_actor != actor) {
        g_ult_shown_actor = actor;
        gu_set_action_now(actor, 7u, 158u, 0u);
        return 0u;
    }
    return 1u;
}

static void tick_wing_slam_spike_mines(uint32_t actor, uint32_t rec, float cur_f, uint8_t cat, uint8_t act, uint8_t shake_f) {
    if (cat != 7u || shake_f == 0u) return;
    float tf = (float)shake_f;
    if (act == 159u || act == 38u || act == 41u) {
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 360.0f, -230.0f);
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 390.0f,    0.0f);
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 360.0f,  230.0f);
    } else if (act == 146u || act == 147u || act == 89u || act == 90u || act == 17u || act == 19u) {
        float side = (act == 146u || act == 89u || act == 17u) ? 160.0f : -160.0f;
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 480.0f, side);
        if (g_moru.phase != MORU_PHASE_NORMAL) {
            tick_black_spike_mine_rel(actor, rec, cur_f, tf, 680.0f, 0.0f);
        }
    } else if (act == 150u || act == 151u || act == 51u) {
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 500.0f, -150.0f);
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 500.0f,  150.0f);
    } else if (act == 141u || act == 142u || act == 160u || act == 93u || act == 148u || act == 149u ||
               act == 1u || act == 20u || act == 36u || act == 37u) {
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, 440.0f, 0.0f);
    } else if (act == 143u || act == 7u) {
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, -380.0f, -140.0f);
        tick_black_spike_mine_rel(actor, rec, cur_f, tf, -380.0f,  140.0f);
    }
}

/* ---- Group 10 (Reactions) & Group 11 (Death) Pure GU .rodata Table Dispatchers ---- */
static void dispatch_group10(uint32_t actor, uint32_t rec, uint8_t act) {
    uint8_t air = read8(rec + 0x1bbu);
    uint32_t tbl = 0u;
    uint32_t flag = 0u;
    switch (act) {
    case 7u: {
        uint32_t d = GU(uint32_t (*)(uint32_t), RVA_DMG_DIR_9E994)(actor);
        if (!air) {
            if (d == 4u) tbl = 0x17ec5f8u;
            else if (d == 1u || d == 2u || d == 3u || d == 5u) tbl = 0x17ec1d0u;
            else tbl = 0x17ec1c0u;
        } else {
            if (d == 4u) tbl = 0x17ec620u;
            else if (d == 1u || d == 2u || d == 3u || d == 5u) tbl = 0x17ec1f0u;
            else tbl = 0x17ec1e0u;
        }
        break;
    }
    case 8u:   tbl = air ? 0x17ec920u : 0x17ec8d0u; flag = 1u; break;
    case 15u:  tbl = 0x17ec400u; flag = 1u; break;
    case 20u: {
        uint32_t d = GU(uint32_t (*)(uint32_t), RVA_DMG_DIR_9E994)(actor);
        if (!air) {
            if (d == 3u || d == 7u) tbl = 0x17ec1d0u;
            else if (d == 5u) tbl = 0x17ec648u;
            else return;
        } else {
            if (d == 3u || d == 7u) tbl = 0x17ec620u;
            else if (d == 5u) tbl = 0x17ec1f0u;
            else return;
        }
        break;
    }
    case 27u:  tbl = air ? 0x17ec1e0u : 0x17ec1c0u; break;
    case 29u:  tbl = air ? 0x17ec250u : 0x17ec240u; break;
    case 30u:  tbl = 0x17ec260u; break;
    case 31u:  tbl = air ? 0x17ec280u : 0x17ec270u; break;
    case 32u: {
        uint32_t d = GU(uint32_t (*)(uint32_t), RVA_DMG_DIR_9E97C)(actor);
        if (!air) tbl = (d == 2u) ? 0x17ec4d0u : 0x17ec4b0u;
        else      tbl = (d == 2u) ? 0x17ec510u : 0x17ec4f0u;
        break;
    }
    case 37u:  tbl = 0x17ec880u; flag = 1u; break;
    case 42u:
    case 43u:
    case 112u:
    case 169u:
    case 197u: tbl = air ? 0x17ec2a0u : 0x17ec290u; break;
    case 68u:
    case 69u:  tbl = air ? 0x17ec430u : 0x17ec418u; break;
    case 82u:
    case 135u: tbl = 0x17ec1f0u; break;
    case 83u:  tbl = 0x17ec920u; flag = 1u; break;
    case 96u:  tbl = 0x17ec2b0u; break;
    case 97u:  tbl = 0x17ec2c0u; break;
    case 98u:  tbl = air ? 0x17ec2e0u : 0x17ec2d0u; break;
    case 99u:  tbl = 0x17ec2f0u; break;
    case 100u: tbl = 0x17ec300u; break;
    case 101u:
    case 102u: tbl = 0x17ec310u; break;
    case 110u: tbl = air ? 0x17ec330u : 0x17ec320u; break;
    case 114u: {
        uint32_t d = GU(uint32_t (*)(uint32_t), RVA_DMG_DIR_9E994)(actor);
        if (d == 6u) tbl = air ? 0x17ec230u : 0x17ec210u;
        else         tbl = 0x17ec220u;
        break;
    }
    case 144u: tbl = air ? 0x17ec590u : 0x17ec570u; break;
    case 148u: tbl = air ? 0x17ec1e0u : 0x17ec1c0u; break;
    case 150u: tbl = air ? 0x17ec920u : 0x17ec8d0u; flag = air ? 0u : 1u; break;
    case 155u: tbl = air ? 0x17ec350u : 0x17ec340u; break;
    case 157u: tbl = air ? 0x17ec800u : 0x17ec7c0u; flag = 1u; break;
    case 161u: tbl = 0x17ec530u; break;
    case 167u: tbl = air ? 0x17ec730u : 0x17ec6c8u; break;
    case 171u:
    case 173u: tbl = air ? 0x17ec390u : 0x17ec380u; break;
    case 175u: tbl = 0x17ec1e0u; break;
    case 180u: tbl = air ? 0x17ec1f0u : 0x17ec1d0u; break;
    case 181u: tbl = air ? 0x17ec920u : 0x17ec8d0u; flag = 1u; break;
    case 187u: tbl = air ? 0x17ec6a0u : 0x17ec670u; break;
    case 188u: tbl = air ? 0x17ec370u : 0x17ec360u; break;
    case 189u: tbl = 0x17ec448u; break;
    case 190u: tbl = 0x17ec460u; break;
    case 210u: tbl = air ? 0x17ec790u : 0x17ec760u; break;
    default:
        GU(void (*)(uint32_t), RVA_DEFAULT_GRP10)(actor);
        return;
    }
    GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_REACTION_TABLE)(actor, MAIN + tbl, flag);
}

static void dispatch_group11(uint32_t actor, uint8_t act) {
    stop_all_projectiles(actor);
    stop_moru_common_roar_wave();
    uint32_t tbl = 0u, flag = 0u;
    switch (act) {
    case 0u:  tbl = 0x17ec480u; flag = 0u; break;
    case 1u:  tbl = 0x17ec840u; flag = 1u; break;
    case 7u:  tbl = 0x17ec498u; flag = 0u; break;
    case 16u: tbl = 0x17ec3b0u; flag = 0u; break;
    case 18u: tbl = 0x17ec3d0u; flag = 0u; break;
    case 38u: tbl = 0x17ec5b0u; flag = 1u; break;
    default:
        GU(void (*)(uint32_t), RVA_DEFAULT_GRP11)(actor);
        return;
    }
    GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_REACTION_TABLE)(actor, MAIN + tbl, flag);
}

/* ---- Roar Execution Helper (shared by 1/0, 1/3, 1/8, 1/9, 1/20..23, 13/9, 13/11, 16/*) ---- */
static uint32_t run_moru_roar(uint32_t actor, uint32_t rec, uint8_t step0, float cur_f) {
    if (step0 == 0u) {
        write8(rec + 0x1a1u, 1u);
        write8(rec + 0x1bau, 0u);
        write8(rec + 0x1b9u, 1u);
        gu_set_target_mode(actor, 0u);
        gu_stop_move(actor);
        refresh_moru_state(actor, false);
        uint16_t mot = (g_moru.phase == MORU_PHASE_RED) ? 0x0252u : 0x0251u;
        g_last_moru_mot = mot;
        gu_set_motion(actor, mot, 6.0f, 0.0f);
        gu_attack_flag(actor, 0u, 0u);
        gu_attack_flag(actor, 1u, 0u);
        return 0u;
    }
    if (cur_f <= 25.0f) {
        gu_turn_to_target(actor, 0x140u, 0u);
    }
    if (!(g_act_rt.stage_flags & 1u) && cur_f >= 55.0f) {
        g_act_rt.stage_flags |= 1u;
        arm_attack_pair(actor, 8u, 0u, true);
        post_moru_common_roar_wave(actor);
        if (g_moru.phase == MORU_PHASE_RED) {
            post_moru_one_shot_pel(actor, PEL_ID_CRIMSON_BURST);
        }
        gu_cam_shake(actor, 0xFFFFFFFFu, 0u, 0u);
    }
    if (gu_is_motion_end(actor) == 1u) {
        return finish_custom_action(actor);
    }
    return 0u;
}

/* ---- Custom Combat Spec Executor (kMoruActionSpecs) ---- */
static uint32_t run_moru_spec(uint32_t actor, uint32_t rec, const MoruActionSpec *sp, uint8_t step0, float prev_f, float cur_f, float dt) {
    if (step0 == 0u) {
        write8(rec + 0x1a1u, 1u);
        g_act_rt.prev_f = 0.0f;
        write8(rec + 0x1bau, 0u);
        write8(rec + 0x1b9u, 1u);
        gu_set_target_mode(actor, 0u);
        gu_stop_move(actor);
        if (sp->cat == 7u && sp->act == 158u) {
            g_ult_shown_actor = actor;
        }
        refresh_moru_state(actor, false);

        uint16_t start_mot = sp->mot0;
        if (sp->kind == MORU_ACT_ROAR_TRANS && sp->mot1 != 0u && g_moru.phase == MORU_PHASE_RED) {
            start_mot = sp->mot1;
        }
        g_last_moru_mot = start_mot;
        gu_set_motion(actor, start_mot, 6.0f, 0.0f);
        gu_attack_flag(actor, 0u, 0u);
        gu_attack_flag(actor, 1u, 0u);
        arm_attack_pair(actor, sp->htd0_a, sp->htd0_b, false);
        return 0u;
    }

    if (step0 == 1u) wing_open_se(actor, sp->mot0, prev_f, cur_f);

    if (sp->kind == MORU_ACT_SINGLE || sp->kind == MORU_ACT_ROAR_TRANS) {
        if (sp->turn_rate != 0u && cur_f <= (float)sp->turn_end) {
            gu_turn_to_target(actor, sp->turn_rate, 0u);
        }
        if (sp->rearm_frame != 0u && !(g_act_rt.stage_flags & 1u) && cur_f >= (float)sp->rearm_frame) {
            g_act_rt.stage_flags |= 1u;
            arm_attack_pair(actor, sp->htd_mid_a, sp->htd_mid_b, true);
            if (sp->kind == MORU_ACT_ROAR_TRANS) {
                post_moru_common_roar_wave(actor);
                if (g_moru.phase == MORU_PHASE_RED) {
                    post_moru_one_shot_pel(actor, PEL_ID_CRIMSON_BURST);
                }
            }
        }
        tick_wing_slam_spike_mines(actor, rec, cur_f, sp->cat, sp->act, sp->shake_frame);
        if (sp->shake_frame != 0u && !(g_act_rt.stage_flags & 2u) && cur_f >= (float)sp->shake_frame) {
            g_act_rt.stage_flags |= 2u;
            uint32_t shake_kind = (sp->kind == MORU_ACT_ROAR_TRANS) ? 0u : 1u;
            gu_cam_shake(actor, 0xFFFFFFFFu, shake_kind, 0u);
        }
        if (gu_is_motion_end(actor) == 1u) {
            return finish_custom_action(actor);
        }
        return 0u;
    }

    if (sp->kind == MORU_ACT_BREATH) {
        if (cur_f >= 10.0f && cur_f <= (float)sp->turn_end) {
            gu_turn_to_target(actor, sp->turn_rate, 0u);
        }
        uint8_t act = sp->act;
        if (act == 9u || act == 82u || act == 49u) {
            tick_ground_spike_wave_polar(actor, rec, cur_f, 68.0f, 320.0f, 0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 78.0f, 580.0f, 0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 88.0f, 840.0f, 0.0f);
        } else if (act == 42u || act == 8u || act == 88u) {
            tick_ground_spike_wave_polar(actor, rec, cur_f,  94.0f, 350.0f, -24.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 104.0f, 640.0f, -24.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 134.0f, 380.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 144.0f, 690.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 174.0f, 350.0f,  24.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 184.0f, 640.0f,  24.0f);
        } else if (act == 50u || act == 80u || act == 91u || act == 56u) {
            tick_ground_spike_wave_polar(actor, rec, cur_f, 114.0f,  380.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 124.0f,  700.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 134.0f, 1020.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 148.0f,  420.0f, -22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 158.0f,  760.0f, -22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 198.0f,  420.0f,  22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 208.0f,  760.0f,  22.0f);
        } else {
            tick_ground_spike_wave_polar(actor, rec, cur_f, 114.0f,  380.0f, -22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 124.0f,  700.0f, -22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 134.0f, 1020.0f, -22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 148.0f,  420.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 158.0f,  760.0f,   0.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 198.0f,  420.0f,  22.0f);
            tick_ground_spike_wave_polar(actor, rec, cur_f, 208.0f,  760.0f,  22.0f);
        }
        if (gu_is_motion_end(actor) == 1u) {
            return finish_custom_action(actor);
        }
        return 0u;
    }

    if (sp->kind == MORU_ACT_SWOOP_3PART) {
        if (step0 == 1u) {
            if (sp->turn_rate != 0u && cur_f <= (float)sp->turn_end) {
                gu_turn_to_target(actor, sp->turn_rate, 0u);
            }
            if (cur_f >= 15.0f && gu_is_motion_end(actor) == 1u) {
                if (sp->loop_frames == 0u) {
                    write8(rec + 0x1a1u, 3u);
                    g_act_rt.stage_flags &= ~4u;
                    g_act_rt.prev_f = 0.0f;
                    g_last_moru_mot = sp->mot2;
                    gu_set_motion(actor, sp->mot2, 5.0f, 0.0f);
                    arm_attack_pair(actor, sp->htd_end_a, sp->htd_end_b, true);
                } else {
                    write8(rec + 0x1a1u, 2u);
                    g_act_rt.loop_elapsed = 0.0f;
                    g_act_rt.prev_f = 0.0f;
                    g_last_moru_mot = sp->mot1;
                    gu_set_motion_loop(actor, sp->mot1, 5.0f, 0.0f);
                    arm_attack_pair(actor, sp->htd_mid_a, sp->htd_mid_b, true);
                }
            }
            return 0u;
        }
        if (step0 == 2u) {
            g_act_rt.loop_elapsed += dt;
            gu_turn_to_target(actor, 0x90u, 0u);
            if (g_act_rt.loop_elapsed >= (float)sp->loop_frames) {
                write8(rec + 0x1a1u, 3u);
                g_act_rt.stage_flags &= ~4u;
                g_act_rt.prev_f = 0.0f;
                g_last_moru_mot = sp->mot2;
                gu_set_motion(actor, sp->mot2, 5.0f, 0.0f);
                arm_attack_pair(actor, sp->htd_end_a, sp->htd_end_b, true);
            }
            return 0u;
        }
        if (sp->shake_frame != 0u) {
            tick_black_spike_mine_rel(actor, rec, cur_f, 54.0f, 400.0f, 0.0f);
            tick_black_spike_mine_rel(actor, rec, cur_f, 54.0f, 700.0f, 0.0f);
            if (!(g_act_rt.stage_flags & 4u) && cur_f >= 54.0f) {
                g_act_rt.stage_flags |= 4u;
                gu_cam_shake(actor, 0xFFFFFFFFu, 2u, 0u);
            }
        }
        if (cur_f >= 15.0f && gu_is_motion_end(actor) == 1u) {
            return finish_custom_action(actor);
        }
        return 0u;
    }

    if (sp->kind == MORU_ACT_SKY_DIVE_3PART) {
        if (step0 == 1u) {
            if (cur_f <= 120.0f) {
                gu_turn_to_target(actor, sp->turn_rate, 0u);
            }
            if (cur_f >= 15.0f && gu_is_motion_end(actor) == 1u) {
                write8(rec + 0x1a1u, 3u);
                g_act_rt.stage_flags &= ~4u;
                g_act_rt.prev_f = 0.0f;
                g_last_moru_mot = sp->mot2;
                gu_set_motion(actor, sp->mot2, 6.0f, 0.0f);
                arm_attack_pair(actor, sp->htd_end_a, sp->htd_end_b, true);
            }
            return 0u;
        }
        if (sp->shake_frame != 0u) {
            float side = (sp->mot2 == 0x024Eu) ? -200.0f : 200.0f;
            tick_black_spike_mine_rel(actor, rec, cur_f, (float)sp->shake_frame, 360.0f, side);
            tick_black_spike_mine_rel(actor, rec, cur_f, (float)sp->shake_frame, 660.0f, 0.0f);
            if (!(g_act_rt.stage_flags & 4u) && cur_f >= (float)sp->shake_frame) {
                g_act_rt.stage_flags |= 4u;
                gu_cam_shake(actor, 0xFFFFFFFFu, 2u, 0u);
            }
        }
        if (cur_f >= 15.0f && gu_is_motion_end(actor) == 1u) {
            return finish_custom_action(actor);
        }
        return 0u;
    }

    if (sp->kind == MORU_ACT_ULTIMATE) {
        if (cur_f <= (float)sp->turn_end) {
            gu_turn_to_target(actor, sp->turn_rate, 0u);
        }
        if (!(g_act_rt.stage_flags & (1u << 0)) && cur_f >= 178.0f) {
            g_act_rt.stage_flags |= (1u << 0);
            arm_attack_pair(actor, sp->htd_mid_a, sp->htd_mid_b, true);
            post_moru_one_shot_pel(actor, PEL_ID_SPIKE_RAIN_SKY);
            spawn_chest_sky_fountain(actor, rec);
            gu_cam_shake(actor, 0xFFFFFFFFu, 1u, 0u);
        }
        if (!(g_act_rt.stage_flags & (1u << 1)) && cur_f >= 314.0f) {
            g_act_rt.stage_flags |= (1u << 1);
            arm_attack_pair(actor, sp->htd_mid_a, sp->htd_mid_b, true);
            post_moru_one_shot_pel(actor, PEL_ID_SPIKE_RAIN_SKY);
            spawn_chest_sky_fountain(actor, rec);
            gu_cam_shake(actor, 0xFFFFFFFFu, 1u, 0u);
        }
        if (!(g_act_rt.stage_flags & (1u << 2)) && cur_f >= 434.0f) {
            g_act_rt.stage_flags |= (1u << 2);
            arm_attack_pair(actor, sp->htd_mid_a, sp->htd_mid_b, true);
            post_moru_one_shot_pel(actor, PEL_ID_CRIMSON_BURST);
            post_moru_one_shot_pel(actor, PEL_ID_SPIKE_RAIN_SKY);
            spawn_chest_sky_fountain(actor, rec);
            gu_cam_shake(actor, 0xFFFFFFFFu, 2u, 0u);
        }
        tick_ultimate_spike_ring(actor, rec, cur_f, 434.0f, 360.0f, 45.0f);

        static const struct { float sky_f; float radius; float deg; bool track_hunter; } kSkyRainWaves[17] = {
            {465.0f,  460.0f,   0.0f, true },
            {495.0f,  820.0f,  45.0f, false},
            {520.0f,  420.0f,  15.0f, true },
            {530.0f,  920.0f,  60.0f, false},
            {535.0f, 1480.0f,  22.5f, false},
            {540.0f,  680.0f,  67.5f, true },
            {550.0f, 1220.0f,  35.0f, false},
            {555.0f, 1820.0f,  80.0f, false},
            {560.0f,  520.0f,   7.5f, true },
            {570.0f, 1060.0f,  52.5f, false},
            {575.0f, 1640.0f,  18.0f, false},
            {580.0f,  760.0f,  63.0f, true },
            {590.0f, 1340.0f,  28.0f, false},
            {595.0f, 1920.0f,  73.0f, false},
            {600.0f,  600.0f,  42.0f, true },
            {610.0f, 1140.0f,  87.0f, false},
            {615.0f, 1720.0f,  12.0f, true },
        };
        for (unsigned w = 0u; w < 17u; w++) {
            uint32_t bit = 1u << (8u + w);
            if (!(g_act_rt.stage_flags & bit) && cur_f >= kSkyRainWaves[w].sky_f) {
                g_act_rt.stage_flags |= bit;
                if (w == 0u) moru_se_actor(actor, SE_RAIN);
                fire_sky_black_rain_volley(actor, rec, kSkyRainWaves[w].radius, kSkyRainWaves[w].deg, kSkyRainWaves[w].track_hunter);
                if ((w % 3u) == 0u) {
                    post_moru_one_shot_pel(actor, PEL_ID_SPIKE_RAIN_SKY);
                    gu_cam_shake(actor, 0xFFFFFFFFu, 1u, 0u);
                }
            }
        }

        tick_ultimate_spike_ring(actor, rec, cur_f, 520.0f,  460.0f,  0.0f);
        tick_black_spike_mine_at_hunter(actor, rec, cur_f, 520.0f);
        tick_ultimate_spike_ring(actor, rec, cur_f, 535.0f,  840.0f, 45.0f);
        tick_ultimate_spike_ring(actor, rec, cur_f, 550.0f, 1180.0f, 22.5f);
        tick_black_spike_mine_at_hunter(actor, rec, cur_f, 550.0f);
        tick_ultimate_spike_ring(actor, rec, cur_f, 565.0f,  640.0f, 67.5f);
        tick_ultimate_spike_ring(actor, rec, cur_f, 580.0f,  980.0f, 15.0f);
        tick_black_spike_mine_at_hunter(actor, rec, cur_f, 580.0f);
        tick_ultimate_spike_ring(actor, rec, cur_f, 595.0f, 1380.0f, 52.5f);
        tick_ultimate_spike_ring(actor, rec, cur_f, 610.0f,  540.0f, 35.0f);
        tick_black_spike_mine_at_hunter(actor, rec, cur_f, 610.0f);

        if (!(g_act_rt.stage_flags & (1u << 6)) && cur_f >= 614.0f) {
            g_act_rt.stage_flags |= (1u << 6);
            arm_attack_pair(actor, sp->htd_end_a, 0u, true);
            gu_cam_shake(actor, 0xFFFFFFFFu, 2u, 0u);
        }
        if (gu_is_motion_end(actor) == 1u) {
            return finish_custom_action(actor);
        }
        return 0u;
    }

    return 1u;
}

/* ---- Peripheral Group Handlers (Groups 0, 1, 2, 3, 12, 13, 14, 16, 17) ---- */

static float dist_xz_to_target(uint32_t rec) {
    float dx = readf32(rec + 0x1d0u) - readf32(rec + 0x40u);
    float dz = readf32(rec + 0x1d8u) - readf32(rec + 0x48u);
    return sqrtf(dx * dx + dz * dz);
}

static uint32_t dispatch_peripheral(uint32_t actor, uint32_t rec, uint8_t cat, uint8_t act, uint8_t step0, float cur_f, float dt) {
    /* Group 17: Mount */
    if (cat == 17u) {
        GU(void (*)(uint32_t), RVA_MOUNT_STEP)(actor);
        return 0u;
    }
    /* Group 10: Reactions (flinch, break, trip, flash, trap, mount down) */
    if (cat == 10u) {
        dispatch_group10(actor, rec, act);
        return 0u;
    }
    /* Group 11: Death */
    if (cat == 11u) {
        dispatch_group11(actor, act);
        return 0u;
    }
    /* Group 14: Sleep / Capture wait */
    if (cat == 14u) {
        if (step0 == 0u) {
            write8(rec + 0x1a1u, 1u);
            gu_set_target_mode(actor, 0u);
            gu_stop_move(actor);
            g_last_moru_mot = 0x031Bu;
            gu_set_motion_loop(actor, 0x031Bu, 8.0f, 0.0f);
        }
        return 0u;
    }
    /* Roar actions across Groups 1, 13, 16 */
    if (is_moru_roar_action(cat, act)) {
        return run_moru_roar(actor, rec, step0, cur_f);
    }

    /* Group 0: Idle / Wait / Airborne Hover */
    if (cat == 0u) {
        if (act == 4u || act == 5u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_start_fly_mode(actor, 520.0f);
                g_last_moru_mot = 0x0107u;
                gu_set_motion_loop(actor, 0x0107u, 4.0f, 0.0f);
                g_act_rt.loop_elapsed = 0.0f;
                return 0u;
            }
            g_act_rt.loop_elapsed += dt;
            if (g_act_rt.loop_elapsed >= 45.0f) return 1u;
            return 0u;
        }
        if (act == 2u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x0317u;
                gu_set_motion(actor, 0x0317u, 18.0f, 0.0f);
                return 0u;
            }
            return (gu_is_motion_end(actor) == 1u) ? 1u : 0u;
        }
        if (act == 6u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x031Bu;
                gu_set_motion_loop(actor, 0x031Bu, 10.0f, 0.0f);
                return 0u;
            }
            return 0u;
        }
        /* 0/0, 0/1, default grounded idle */
        if (step0 == 0u) {
            write8(rec + 0x1a1u, 1u);
            gu_set_target_mode(actor, 0u);
            g_last_moru_mot = 0x0002u;
            gu_set_motion_loop(actor, 0x0002u, 10.0f, 0.0f);
            g_act_rt.loop_elapsed = 0.0f;
            return 0u;
        }
        g_act_rt.loop_elapsed += dt;
        if (g_act_rt.loop_elapsed >= 40.0f) return 1u;
        return 0u;
    }

    /* Group 1: Non-roar postures / threats / sleep-entry */
    if (cat == 1u) {
        if (act == 5u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x003Au;
                gu_set_motion_loop(actor, 0x003Au, 6.0f, 0.0f);
                return 0u;
            }
            GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_TARGET_REFRESH)(actor, 0u, 0u);
            if (gu_is_motion_end(actor) == 1u) {
                gu_set_target_mode(actor, 0u);
                GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_SET_AIR_MODE)(actor, 1u, 5u);
                GU(void (*)(uint32_t, uint32_t), RVA_SCHEDULE_EMC)(actor, 0u);
            }
            return 0u;
        }
        if (act == 6u || act == 7u) {
            GU(void (*)(uint32_t), RVA_CLEAR_STATUS_7FCBC)(actor);
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                uint16_t mot = (act == 6u) ? 0x0041u : 0x0042u;
                g_last_moru_mot = mot;
                gu_set_motion(actor, mot, 6.0f, 0.0f);
                return 0u;
            }
            if (act == 6u && gu_motion_window(actor, 2u, 0u, 26.0f, 55.0f) == 1u) {
                gu_turn_to_target(actor, 0x80u, 0u);
            }
            if (gu_is_motion_end(actor) == 1u) {
                gu_set_target_mode(actor, 0u);
                GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_SET_AIR_MODE)(actor, 1u, 5u);
                GU(void (*)(uint32_t, uint32_t), RVA_SCHEDULE_EMC)(actor, 0u);
            }
            return 0u;
        }
        if (act == 17u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x0317u;
                gu_set_motion_pair(actor, 0x0317u, 0x031Bu, 0u, 12.0f, 0.0f, 0.0f);
                GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t, float), RVA_SUB_MOT_AA418)(actor, 7u, 0xFFu, 0u, 0.0f);
                g_act_rt.loop_elapsed = 0.0f;
                return 0u;
            }
            g_act_rt.loop_elapsed += dt;
            if (g_act_rt.loop_elapsed >= 180.0f) return 1u;
            return 0u;
        }
        if (act == 18u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x0311u;
                gu_set_motion_pair(actor, 0x0311u, 0x0318u, 0x11u, 6.0f, 0.0f, 0.0f);
                return 0u;
            }
            return (gu_is_motion_end(actor) == 1u) ? 1u : 0u;
        }
        /* 1/1 (0x0002), 1/2 (0x0311), 1/12 (0x0317), 1/16 (0x0319), default */
        if (step0 == 0u) {
            write8(rec + 0x1a1u, 1u);
            gu_set_target_mode(actor, 0u);
            uint16_t mot = 0x0002u;
            float blend = 6.0f;
            if (act == 2u) mot = 0x0311u;
            else if (act == 12u) { mot = 0x0317u; blend = 18.0f; }
            else if (act == 16u) { mot = 0x0319u; blend = 4.0f; }
            g_last_moru_mot = mot;
            gu_set_motion(actor, mot, blend, 0.0f);
            if (act == 16u) {
                GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t, float), RVA_SUB_MOT_AA418)(actor, 3u, 0xFFu, 0u, 0.0f);
            }
            return 0u;
        }
        return (gu_is_motion_end(actor) == 1u) ? 1u : 0u;
    }

    /* Group 2: Turns (2/1, 2/2), Reposition (2/14, 2/27), Walk/Run/Chase */
    if (cat == 2u) {
        if (act == 1u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), RVA_TURN_START)(
                    actor, MAIN + RVA_TURN_DESC_2_1, 0u, 0x41u, 0u
                );
                return 0u;
            }
            if (GU(uint32_t (*)(uint32_t, uint32_t), RVA_TURN_STEP)(actor, MAIN + RVA_TURN_DESC_2_1) == 1u) {
                return finish_custom_action(actor);
            }
            return 0u;
        }
        if (act == 2u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                GU(void (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), RVA_TURN_START)(
                    actor, MAIN + RVA_TURN_DESC_2_2, 0u, 0x41u, 0u
                );
                return 0u;
            }
            if (GU(uint32_t (*)(uint32_t, uint32_t), RVA_TURN_STEP)(actor, MAIN + RVA_TURN_DESC_2_2) == 1u) {
                gu_set_target_mode(actor, 0u);
                GU(void (*)(uint32_t, uint32_t, uint32_t), RVA_SET_AIR_MODE)(actor, 1u, 5u);
                GU(void (*)(uint32_t, uint32_t), RVA_SCHEDULE_EMC)(actor, 0u);
            }
            return 0u;
        }
        if (act == 14u || act == 27u) {
            uint16_t mot = (act == 14u) ? 0x0009u : 0x005Du;
            float f0 = (act == 14u) ? 5.0f : 10.0f;
            uint32_t rate = (act == 14u) ? 0x1C7u : 0x222u;
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = mot;
                gu_set_motion(actor, mot, 6.0f, 0.0f);
                return 0u;
            }
            if (gu_motion_window(actor, 3u, 0u, f0, 55.0f) == 1u) {
                gu_turn_to_target(actor, rate, 0u);
            }
            if (gu_is_motion_end(actor) == 1u) {
                return finish_custom_action(actor);
            }
            return 0u;
        }
        if (act == 29u) {
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x0006u;
                gu_set_motion(actor, 0x0006u, 6.0f, 0.0f);
                return 0u;
            }
            return (gu_is_motion_end(actor) == 1u) ? finish_custom_action(actor) : 0u;
        }
        /* Walk / Run / Sprint chase actions (2/0, 2/3..6, 2/17, 2/30..32, 2/36, 2/48, etc.) */
        if (step0 == 0u) {
            write8(rec + 0x1a1u, 1u);
            write8(rec + 0x1bau, 0u);
            write8(rec + 0x1b9u, 1u);
            gu_set_target_mode(actor, 0u);
            uint16_t mot = 0x0006u;
            if (act == 5u || act == 36u || act == 6u || act == 17u) mot = 0x0008u;
            else if (act == 3u || act == 4u || act == 31u || act == 32u) mot = 0x0036u;
            g_last_moru_mot = mot;
            gu_set_motion_loop(actor, mot, 6.0f, 0.0f);
            g_act_rt.loop_elapsed = 0.0f;
            return 0u;
        }
        g_act_rt.loop_elapsed += dt;
        gu_turn_to_target(actor, 0x1A0u, 0u);
        float d = dist_xz_to_target(rec);
        float stop_dist = (act == 5u || act == 6u || act == 17u || act == 36u) ? 560.0f : 440.0f;
        float max_dur   = (act == 5u || act == 6u || act == 17u || act == 36u) ? 75.0f  : 55.0f;
        if ((g_act_rt.loop_elapsed >= 12.0f && d <= stop_dist) || g_act_rt.loop_elapsed >= max_dur) {
            return finish_custom_action(actor);
        }
        return 0u;
    }

    /* Group 3 & Group 12: Takeoff / Land / Drop-in Arrival */
    if (cat == 3u || cat == 12u) {
        if (cat == 3u && act == 5u) {
            /* Takeoff -> Hover (FB8BE4) */
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x0020u;
                gu_set_motion(actor, 0x0020u, 6.0f, 0.0f);
                return 0u;
            }
            if (gu_is_motion_end(actor) == 1u) {
                return 1u;
            }
            return 0u;
        }
        if (cat == 3u && act == 6u) {
            /* Airborne landing (FB8E4C) */
            if (step0 == 0u) {
                write8(rec + 0x1a1u, 1u);
                gu_set_target_mode(actor, 0u);
                g_last_moru_mot = 0x0023u;
                gu_set_motion(actor, 0x0023u, 6.0f, 0.0f);
                return 0u;
            }
            if (step0 == 1u) {
                if (gu_check_landed(actor, 60.0f) == 1u || gu_is_motion_end(actor) == 1u) {
                    write8(rec + 0x1a1u, 2u);
                    write8(rec + 0x1bbu, 0u);
                    g_last_moru_mot = 0x0022u;
                    gu_set_motion(actor, 0x0022u, 4.0f, 0.0f);
                }
                return 0u;
            }
            return (gu_is_motion_end(actor) == 1u) ? 1u : 0u;
        }
        /* Arrival / Drop-in landing (12/0, 12/1, 3/14, 3/20, and any other Group 3) */
        GU(void (*)(uint32_t), RVA_CLEAR_STATUS_7FCBC)(actor);
        GU(void (*)(uint32_t), RVA_CLEAR_C0410)(actor);
        if (step0 == 0u) {
            write8(rec + 0x1a1u, 1u);
            write8(rec + 0x990u, 1u);
            if (read8(rec + 0x1bbu) != 0u) {
                gu_start_fly_mode(actor, 520.0f);
                g_last_moru_mot = 0x0104u;
                gu_set_motion(actor, 0x0104u, 0.0f, 0.0f);
            } else {
                write8(rec + 0x1a1u, 3u);
                g_last_moru_mot = 0x0002u;
                gu_set_motion(actor, 0x0002u, 6.0f, 0.0f);
            }
            return 0u;
        }
        if (step0 == 1u) {
            if (gu_motion_window(actor, 1u, 0u, 10.0f, 60.0f) == 1u || gu_is_motion_end(actor) == 1u) {
                write8(rec + 0x1a1u, 2u);
                gu_stop_move(actor);
                writef32(rec + 0x14u, -97.2f);
            }
            return 0u;
        }
        if (step0 == 2u) {
            GU(void (*)(uint32_t), RVA_LAND_UPDATE)(actor);
            if (gu_check_landed(actor, 60.0f) == 1u) {
                gu_set_target_mode(actor, 0u);
                write8(rec + 0x1bbu, 0u);
                write8(rec + 0x1a1u, 3u);
                g_last_moru_mot = 0x0105u;
                gu_set_motion(actor, 0x0105u, 0.0f, 0.0f);
            }
            return 0u;
        }
        return (gu_is_motion_end(actor) == 1u) ? 1u : 0u;
    }

    /* Group 13: Eat / Fatigue */
    if (cat == 13u) {
        if (step0 == 0u) {
            write8(rec + 0x1a1u, 1u);
            gu_set_target_mode(actor, 0u);
            g_last_moru_mot = 0x0005u;
            gu_set_motion(actor, 0x0005u, 6.0f, 0.0f);
            return 0u;
        }
        return (gu_is_motion_end(actor) == 1u) ? 1u : 0u;
    }

    /* Safe fallback for any unexpected (cat, act): grounded wing-mouth sweep so monster NEVER stalls */
    if (step0 == 0u) {
        write8(rec + 0x1a1u, 1u);
        gu_set_target_mode(actor, 0u);
        gu_stop_move(actor);
        g_last_moru_mot = 0x023Eu;
        gu_set_motion(actor, 0x023Eu, 6.0f, 0.0f);
        arm_attack_pair(actor, 74u, 75u, false);
        return 0u;
    }
    return (gu_is_motion_end(actor) == 1u) ? finish_custom_action(actor) : 0u;
}

/* ---- SDK BehaviorHooks Entry Points (called from Rust lib.rs) ---- */

int32_t moru_birth(uint32_t actor, uint32_t stamp, int32_t roster) {
    if (!actor || !read32(actor + 0x1428u)) return 0;
    if (!bind_moru_vtable(actor)) return 0;
    reset_actor_state(actor, stamp, roster);
    return 1;
}

void moru_area_changed(uint32_t actor) {
    if (!actor || actor != g_actor) return;
    uint8_t area = read8(actor + 0x1054u);
    if (g_area == area) return;
    g_area = area;
    stop_all_projectiles(actor);
    stop_moru_common_roar_wave();
    memset(&g_act_rt, 0, sizeof(g_act_rt));
}

uint32_t moru_request(uint32_t actor, uint32_t group, uint32_t slot, uint32_t mode) {
    (void)actor;
    (void)mode;
    /* Preserve all EMC / GU requests cleanly; no Shagaru slot127 remaps needed since
     * our action table handles both original and alternate IDs directly! */
    return (group << 8) | slot;
}

uint32_t moru_accepts(uint32_t group, uint32_t slot) {
    if (group == 12u && slot == 255u) return 0u;
    return (group <= 17u) ? 1u : 0u;
}

uint32_t moru_tick(uint32_t actor, uint32_t stamp, int32_t roster, uint32_t local, uint32_t alive) {
    (void)local;
    (void)alive;
    uint32_t rec = read32(actor + 0x1428u);
    if (!actor || rec < 0x10000u) return 0u;

    /* Detect same-address actor rebuild or new quest generation */
    if (actor != g_actor || rec != g_record ||
        (roster >= 0 && g_roster >= 0 && stamp != g_stamp)) {
        if (!moru_birth(actor, stamp, roster)) return 0u;
    }
    if (roster >= 0) {
        g_roster = roster;
        g_stamp = stamp;
    }
    moru_area_changed(actor);

    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    uint8_t step0 = read8(rec + 0x1a1u);
    if (step0 == 255u || (cat == 12u && act == 255u)) return 0u;

    uint16_t serial = read16(actor + 0x73e8u);
    if (step0 == 0u || g_act_rt.actor != actor || g_act_rt.serial != serial ||
        g_act_rt.cat != cat || g_act_rt.act != act) {
        memset(&g_act_rt, 0, sizeof(g_act_rt));
        g_act_rt.actor = actor;
        g_act_rt.serial = serial;
        g_act_rt.cat = cat;
        g_act_rt.act = act;
        step0 = 0u;
    }

    float prev_f = g_act_rt.prev_f;
    float cur_f  = readf32(actor + 0x500u);
    float dt     = read_unit_dt(actor);
    g_act_rt.prev_f = cur_f;

    uint32_t done = 0u;
    const MoruActionSpec *sp = moru_find_action_spec(cat, act);
    if (sp) {
        done = run_moru_spec(actor, rec, sp, step0, prev_f, cur_f, dt);
    } else {
        done = dispatch_peripheral(actor, rec, cat, act, step0, cur_f, dt);
    }

    refresh_moru_state(actor, false);
    return done;
}

/* ---- 2 Minimal Global Hooks (0x12C2B0 & 0xB839A8 kinsect 32 incremental row & 7-lang text) ---- */

typedef uint32_t (*Fn4)(uint32_t, uint32_t, uint32_t, uint32_t);

static void hook_insect(Cpu *c) {
    uint32_t res = c->r[0];
    moru_boundary_call(c, moru_originals[0]);
    if (c->r[0] != 1u || read32(res + 0x64u) != 32u) return;
    uint32_t old = read32(res + 0x6cu);
    uint32_t block = ((Fn4)(MAIN + 0xec98cu))(33u * 56u + 8u, 16u, 0u, 0u);
    if (!block) return;
    write32(block, 56u); write32(block + 4u, 33u);
    memcpy((void *)(block + 8u), (void *)old, 32u * 56u);
    uint32_t rec = block + 8u + 32u * 56u;
    memset((void *)rec, 0, 56u);
    ((Fn4)(MAIN + 0xec9f4u))(rec, 0u, 0u, 0u);
    uint32_t reader[16] = { MAIN + 0x1787ad8u, 0u, (uint32_t)insect, 0u, sizeof insect, sizeof insect };
    ((Fn4)(MAIN + 0xed7d8u))(rec, (uint32_t)reader, 0u, 0u);
    if (reader[3] != 47u) { ((Fn4)(MAIN + 0xec9c8u))(block, 0u, 0u, 0u); return; }
    ((Fn4)(MAIN + 0xec9c8u))(old - 8u, 0u, 0u, 0u);
    write32(res + 0x6cu, block + 8u); write32(res + 0x64u, 33u);
}

static void hook_text(Cpu *c) {
    uint32_t res = c->r[0];
    moru_boundary_call(c, moru_originals[1]);
    if (c->r[0] != 1u || read32(res + 0x88u) != 32u || !read32(res + 0x8cu) || !read32(res + 0x98u)) return;
    const char *name = (const char *)read32(res + 0x8cu);
    for (unsigned i = 0u; i < sizeof "insectData"; i++) {
        if (name[i] != "insectData"[i]) return;
    }
    unsigned lang = 0u;
    const char *path = (const char *)(res + 8u);
    for (unsigned i = 0u; i <= 60u && path[i]; i++) {
        if (path[i] == '_') {
            for (unsigned j = 0u; j < 7u; j++) {
                if (!__builtin_memcmp(path + i + 1u, langs[j], 3u)) lang = j;
            }
        }
    }
    uint32_t rows = ((Fn4)read32(read32(res) + 0x40u))(res, 33u * 4u, 0u, 0u);
    if (!rows) return;
    memcpy((void *)rows, (void *)read32(res + 0x98u), 32u * 4u);
    write32(rows + 128u, (uint32_t)names[lang]);
    write32(res + 0x98u, rows);
    write32(res + 0x88u, 33u);
}

void moru_boundary_dispatch(Cpu *c, unsigned i) {
    static void (*const callbacks[2])(Cpu *) = {
        hook_insect,
        hook_text,
    };
    callbacks[i](c);
}
