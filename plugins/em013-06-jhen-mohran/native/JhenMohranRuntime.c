#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "gu_camera_event.h"
#include "jhen_state_logic.h"
#include "jhen_map_source.h"
#include "jhen_back_ground.h"
#include "jhen_cabin_camera.h"

typedef struct { uint32_t r[16]; uint8_t simd[128]; } Cpu;
typedef void (*GuestFn)(Cpu *);
uint32_t jhen_resume[87];
uint32_t g_main_base, jhen_originals[87], jhen_instance;
extern void jhen_boundary_call(Cpu *,uint32_t);
#define MAIN g_main_base
#define GB 0u
#define LONG int32_t
#define InterlockedIncrement(p) (++*(p))
enum {

    JHEN_QUEST_ID            = 10011498u,
    JHEN_HALLOWED_QUEST_ID   = 10011499u,
    JHEN_HALLOWED_SPECIES    = 0x070Du,
    JHEN_HOST_STAGE          = 56u,
    JHEN_HALLOWED_STAGE      = 57u,
    JHEN_STAGE_FOLDER        = 56u,    /* private arc/stage/m56d & map_com/m56.arc (0 arcmerge!) */
    JHEN_HOST_SPEC           = 13u,    /* em013 */
    JHEN_ENEMY_SUB           = 10u,     /* private arc/enemy/em013_10.arc */
    JHEN_BONE_COUNT          = 44u,    /* 3U em025 skeletal bone count */
    MAP_NAME_MARKER          = 0x7FFFFFFEu,
    SHOWDOWN_NOTICE_MARKER   = 0x7FFFFFFDu,
    SHIP_NOTICE_MARKER       = 0x7FFFFFFCu,
    SHIP_INFO_MARKER         = 0x7FFFFFFBu,
    BINDER_WAIT_MARKER       = 0x7FFFFFFAu,
    BINDER_READY_MARKER      = 0x7FFFFFF9u,
    MONSTER_NAME_TABLE       = 3u,
    SPECIES13_REGISTRY_IDX   = 117u,

    /* CommonLarge (uFestaEnemy) vtable slots & verified GU 1.4 hook RVAs */
    RVA_QUEST_UNLOCK_CHECK   = 0x3B2174u, /* 0 */
    RVA_BUILD_ARC_PATH       = 0x15339Cu, /* 1 */
    RVA_QUEST_NAME_LIST      = 0x614778u, /* 2 (unused) */
    RVA_QUEST_NAME_INFO      = 0x614898u, /* 3 (unused) */
    RVA_QUEST_NAME_BOARD     = 0x55BC4Cu, /* 4 (unused) */
    RVA_QUEST_NAME_TEXT      = 0xB84114u, /* 5 */
    RVA_INITIAL_SPAWN        = 0x3AD988u, /* 6 (unused) */

    RVA_COMMON_INIT          = 0x0C9EB0u, /* 8: CommonLarge slot 6 -> 0xAD59C */
    RVA_COMMON_DESTROY       = 0x0C9E80u, /* 9: CommonLarge slot 1 deleting dtor */
    RVA_COMMON_SPAWN         = 0x06D6ECu, /* 10: CommonLarge slot 118 */
    RVA_COMMON_DISPATCH      = 0x06D6F4u, /* 13: CommonLarge slot 125 */
    RVA_COMMON_PRESENTATION  = 0x06BF28u, /* 16: CommonLarge slot 132 */
    RVA_UENEMY_AI_THINK      = 0x082DDCu, /* 18 */
    RVA_UENEMY_FLOOR_SNAP    = 0x0BF340u, /* 19 */
    RVA_UENEMY_SLOPE_SNAP    = 0x0BE010u, /* 20 */

    RVA_FACILITY_EVENT       = 0x09A828u, /* 21 */
    RVA_APPLY_PARTS          = 0x072D34u, /* 22 */
    RVA_SYNC_VISIBILITY      = 0x0723D4u, /* 23 */
    RVA_SHELL_COMMON_DTOR    = 0x43B488u, /* 24 */
    RVA_SHIP_NOTICE     = 0x3AEAB8u, /* 25 */

    RVA_UCAMERA_UPDATE       = 0x01DE34u, /* 26 */
    RVA_CAM_APPLY            = 0x0149C0u, /* 27 */
    RVA_CAM_EVENT_RESET      = 0x01E954u, /* 28 */
    RVA_UPLAYER_UPDATE       = 0x29B8E8u, /* 29 */
    RVA_UPLAYERQUEST_LATEMOVE = 0x29C368u, /* 30 */
    RVA_MAP_UI_UPDATE        = 0x61BAA0u, /* 33 */
    RVA_MAP_AREA_ICONS       = 0x61CACCu, /* 34 */
    RVA_MAP_WHOLE_ICONS      = 0x61BDE8u, /* 35 */
    RVA_MSS_COMMAND          = 0x4D74F8u, /* 36: MSS isolation & 3D bone audio */
    RVA_MODEL_FINAL_BLEND    = 0x950F50u, /* 37: source2277B00 after virtualA4 */
    RVA_PLAYER_GROUND_QUERY  = 0x2E8B04u, /* 38: real grounded/airborne callers (2A84D8, 2AD6FC) */
    RVA_PLAYER_GROUND_QUERY2 = 0x2E8C24u, /* 60: jump/ledge-drop/aerial landing ground query (16 callers) */
    RVA_STAGE_GROUND_ACTOR   = 0x18192Cu, /* 61: shared stage ground raycast for 2E846C/2E8B04/2E8C24 */
    RVA_STAGE_GROUND_POINT   = 0x1813BCu, /* 71: point/lookahead ground raycast for 2A81DC (R-sprint cliff check) & 29FEBC */

    /* Verified native GU callees */
    RVA_GET_CURRENT_AREA     = 0x04971Cu, /* sStage::getCurrentArea() */
    RVA_UENEMY_BIND_MODEL    = 0x06F250u, /* uEnemy::bindModelAndInitCommon(actor) */
    RVA_ZERO_VELOCITY        = 0x07BDD4u, /* uEnemy::zeroVelocityAndAccel(actor) */
    RVA_ATTACK_EX            = 0x07DC2Cu, /* uEnemy::registerAttackEx(actor, slot, row, flags) */
    RVA_AI_ACTION_NOTIFY     = 0x082D8Cu, /* uEnemy::notifyActionTransition(actor, 0, 0) */
    RVA_CARVE_CREATE         = 0x0ABA9Cu, /* uEnemy::spawnCarvePoint(actor, idx, 1, 0) */
    RVA_CARVE_DESTROY        = 0x0AC840u, /* uEnemy::destroyCarveHandle(actor, &handle) */
    RVA_IS_MOTION_END        = 0x0B0A84u, /* uEnemy::isPrimaryMotionEnd(actor) */
    RVA_MODEL_BONE_MATRIX    = 0x0C1628u, /* uEnemy::getBoneWorldMatrix(actor, bone_id) */
    RVA_POSE_SYNC_CACHES     = 0x0C27CCu, /* sync record+0x40/+0x50 -> actor+0x1370 & angle caches */
    RVA_CAM_STACK_PUSH       = 0x0162A8u,
    RVA_CAM_STACK_POP        = 0x01635Cu,
    RVA_SRESOURCE_FIND_ARC   = 0x152C68u,
    RVA_ENEMY_ARC_REQUEST    = 0x15334Cu,
    RVA_GET_LOCAL_HUNTER     = 0x276278u,
    RVA_SOUND_WORLD_PLAY     = 0x4EE980u, /* sSound::playWorldRequest(mgr, 11, res, req, owner, pos, owner) */
    RVA_GUI_VISIBLE          = 0x56E530u,
    RVA_GUI_TEX_RECT         = 0x56EEC8u,
    RVA_RNG_NEXT             = 0x7CC110u,
    RVA_SET_DRAW_ELIGIBLE    = 0x8881D0u,
    RVA_MODEL_SET_MOTION     = 0x954640u, /* cModel::setMotion(actor, ch, clip, flags, s0=dur, s1=start, s2=rate) */
    RVA_SRQR_TYPE_INFO       = 0xB68308u, /* rSoundRequest::getTypeInfo() */

    JHEN_HOOK_COUNT          = 87u,
};

static void (*const host_log)(const char *fmt, ...)=0;
static _Alignas(16) unsigned char scratch[16384];
static uint32_t used;
static uint32_t alloc_guest(uint32_t n) {
    n=(n+15u)&~15u;
    if (used+n>sizeof scratch) return 0;
    used+=n;
    return (uint32_t)(scratch+used-n);
}
static JhenState g_jhen;
static bool g_jhen_active = false;
static const bool g_quick_showdown=false;
static const bool g_quick_breath=false;
static uint32_t g_guest_call_depth = 0u;
static uint32_t g_last_motion_gen = 0u;
static uint32_t g_last_pair_gen = 0u;
static bool g_motion_transition_pending = false;
static uint32_t g_motion_transition_base = 0u;
static bool g_death_handed_off = false;
static bool g_death_corpse_ready = false;
static int32_t g_death_carve_handles[4] = {-1, -1, -1, -1};
static uint32_t g_jhen_gen = 0u;
static uint32_t g_jhen_set_id = 0u;
static uint32_t g_jhen_revision = 0u;
static uint8_t g_discovered_area = 0xFFu;
static uint32_t g_init_actor = 0u;
static bool g_jhen_arc_requested = false;
static bool g_jhen_common_ready = false;
static bool g_jhen_native_inited = false;
static bool g_jhen_mode_published = false;
static uint32_t g_jhen_native_init_res = 1u;
static volatile LONG g_pending_logs = 0;
extern uint8_t jhen_scene_is_quest(void);

/* Guest scratch, audio SRQR resource, camera & boarding state */
static uint32_t g_map_name_guest = 0u;
static uint32_t g_monster_name_guest = 0u;
static uint32_t g_showdown_notice_guest = 0u;
static uint32_t g_ship_strings; /* two persistent 80-byte UTF-8 buffers */
static uint32_t g_cam_scratch_guest = 0u; /* 512B guest scratch: [0..63] cam, [64..79] map rect, [128..255] audio path/pos */
static uint32_t g_audio_resource = 0u;
static JhenCabinCamera g_cabin_camera;
static uint32_t g_cabin_scope, g_cabin_player, g_cabin_last_camera, g_cabin_last_player;
static bool g_hunter_on_back = false;
typedef struct {
    uint32_t player, character, actor;
    unsigned bone;
    bool supported;
    bool ground_cache_owned;
    float height;
    float matrix[16];
} JhenBackRider;
static JhenBackRider g_back_riders[4];
static volatile LONG g_unlock_logs = 0;
static volatile LONG g_redirect_logs = 0;

static inline uint8_t read8(uint32_t va) {
    return (va >= 0x10000u) ? *(const volatile uint8_t *)(uintptr_t)(GB + va) : 0u;
}
static inline uint16_t read16(uint32_t va) {
    uint16_t v = 0u;
    if (va >= 0x10000u) memcpy(&v, (const void *)(uintptr_t)(GB + va), 2u);
    return v;
}
static inline uint32_t read32(uint32_t va) {
    uint32_t v = 0u;
    if (va >= 0x10000u) memcpy(&v, (const void *)(uintptr_t)(GB + va), 4u);
    return v;
}
static inline float readf32(uint32_t va) {
    uint32_t u = read32(va);
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}
static inline void write8(uint32_t va, uint8_t v) {
    if (va >= 0x10000u) *(volatile uint8_t *)(uintptr_t)(GB + va) = v;
}
static inline void write16(uint32_t va, uint16_t v) {
    if (va >= 0x10000u) memcpy((void *)(uintptr_t)(GB + va), &v, 2u);
}
static inline void write32(uint32_t va, uint32_t v) {
    if (va >= 0x10000u) memcpy((void *)(uintptr_t)(GB + va), &v, 4u);
}
static inline void writef32(uint32_t va, float f) {
    uint32_t u = 0u;
    memcpy(&u, &f, sizeof(u));
    write32(va, u);
}
static inline void write_bytes(uint32_t va, const void *src, size_t len) {
    if (src && len && va >= 0x10000u) memcpy((void *)(uintptr_t)(GB + va), src, len);
}

static inline uint32_t read32_safe(uint32_t p) {return read32(p);}
static inline void call_prev_or_orig(Cpu *cpu, uint32_t i) {
    jhen_boundary_call(cpu,jhen_originals[i]);
}
static bool guest_call(Cpu *cpu, uint32_t rva, const uint32_t *args, unsigned nargs,
                       const float *fp, unsigned nf, uint32_t *out) {
    if (!cpu || nargs>12 || nf>3 || !rva) return false;
    Cpu call={0}; uint32_t spill[8]={0};
    for(unsigned i=0;i<nargs;i++) {
        if(i<4)call.r[i]=args[i];else spill[i-4]=args[i];
    }
    call.r[13]=(uint32_t)spill;
    if(nf)memcpy(call.simd,fp,4*nf);
    jhen_boundary_call(&call,MAIN+rva);
    if(out)*out=call.r[0];
    return true;
}
static bool guest_invoke4(Cpu *cpu, uint32_t rva, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t *out_r0) {
    uint32_t args[4] = {a0, a1, a2, a3};
    return guest_call(cpu, rva, args, 4u, NULL, 0u, out_r0);
}

/* Exact Dire-Miralis (dire_engine_playback.h) native cModel::setMotion (0x954640) player — NEVER Fatalis 0xAFDA4! */
static bool guest_play_clip_native_ex(Cpu *cpu, uint32_t actor, uint16_t clip,
                                      int32_t blend_frames, float start_frame,
                                      float rate, bool hold_root) {
    if (!cpu || actor < 0x10000u || clip == 0u) return false;

    uint32_t channels = read32(actor + 0x4A4u);
    if (channels > 8u) channels = 1u;
    uint32_t res = 0u;
    for (uint32_t ch = 1u; ch < channels; ch++) {
        uint32_t c_args[4] = {actor, ch, 0xFFFFu, 0u};
        float c_fp[3] = {0.0f, 0.0f, 1.0f};
        guest_call(cpu, RVA_MODEL_SET_MOTION, c_args, 4u, c_fp, 3u, &res);
    }
    float use_rate = (rate > 0.05f) ? rate : 1.0f;
    uint32_t flags = hold_root ? 1u : 0u;
    uint32_t mag = (uint32_t)blend_frames;
    if (blend_frames < 0) {
        flags |= 2u;
        mag = 0u - mag;
    }
    float dur = (float)(int32_t)mag;
    if (dur > 0.0f) dur = (dur + 2.0f) / use_rate;
    uint32_t args[4] = {actor, 0u, (uint32_t)clip, flags};
    float fp[3] = {dur, start_frame, use_rate};
    /* GU 954640 returns zero for a missing bank/animation/model and clears
     * the channel to FFFF. A completed call alone does not accept a motion. */
    if (!guest_call(cpu, RVA_MODEL_SET_MOTION, args, 4u, fp, 3u, &res) ||
        !res || read16(actor + 0x4B4u) != clip) return false;
    writef32(actor + 0x4F8u, 1.0f);
    writef32(actor + 0x638u, 0.0f);
    return true;
}

static bool guest_play_clip_native(Cpu *cpu, uint32_t actor, uint16_t clip, int32_t blend_frames, float rate) {
    /* Source024A9440 refreshes D18=1 throughout BOTH emergence clips;
     * 22777B8 therefore sets the model's root-hold bit before updating it.
     * Let GU retain that same bit while these clips run. Clearing EE0 later
     * does not undo a position already written by native954A68. The next
     * accepted non-emergence motion restores its ordinary model flags. */
    bool hold_root = (g_jhen.area == 1u && g_jhen.action_cat == 6u && g_jhen.action_id == 7u &&
                      (clip == JHEN_CLIP_SAND_BREACH || clip == JHEN_CLIP_FAR_BREACH_ARC));
    return guest_play_clip_native_ex(cpu, actor, clip, blend_frames, g_jhen.motion_start_frame, rate, hold_root);
}

static bool accept_jhen_motion(Cpu *cpu, uint32_t actor) {
    if (!g_jhen.desired_motion) return false;
    if (g_last_motion_gen != g_jhen.motion_gen ||
        read16(actor + 0x4B4u) != g_jhen.desired_motion) {
        if (!guest_play_clip_native(cpu, actor, g_jhen.desired_motion,
                                    g_jhen.motion_blend, g_jhen.motion_rate)) return false;
        g_last_motion_gen = g_jhen.motion_gen;
        g_last_pair_gen = 0u;
    } else {
        /* 3U 0x025B93D8 -> 0x02278ADC: live mid-clip speed sync on GU cModel ch0+0x5C (actor+0x50C),
         * used by Cat 6/14 (0.4 -> 0.3 -> 0.2 -> 0.4) and Cat 7/6 & 7/20 clip 36 (1.2 -> 1.5). */
        float want_rate = (g_jhen.motion_rate > 0.05f) ? g_jhen.motion_rate : 1.0f;
        float cur_rate = readf32(actor + 0x50Cu);
        if (fabsf(cur_rate - want_rate) > 1e-4f) {
            float blend_total = readf32(actor + 0x4F0u);
            float blend_rem = readf32(actor + 0x4F4u);
            if (cur_rate > 0.05f && blend_total > 0.0f && blend_rem > 0.0f) {
                float scale = cur_rate / want_rate;
                writef32(actor + 0x4F0u, blend_total * scale);
                writef32(actor + 0x4F4u, blend_rem * scale);
            }
            writef32(actor + 0x50Cu, want_rate);
        }
    }
    if (g_jhen.paired_motion_active) {
        /* 25B91CC semantics without 60Hz integer-cursor micro-jitter:
         * Bind channel 1 ONCE when the paired clip changes (using continuous
         * primary float cursor), and on subsequent frames ONLY update layer
         * weights & rate so GU blends smoothly without snapping ch1 backwards! */
        const DirePairedMotion *pair = &g_jhen.paired_motion;
        float want_rate = (g_jhen.motion_rate > 0.05f) ? g_jhen.motion_rate : 1.0f;
        if (read16(actor + 0x5F4u) != pair->clip) {
            float start_f = g_jhen.native_motion_sample_ready ? g_jhen.native_motion_frame : (float)pair->start;
            uint32_t args[4] = {actor, 1u, pair->clip, 0u}, result = 0u;
            float fp[3] = {0.f, start_f, want_rate};
            if (!guest_call(cpu, RVA_MODEL_SET_MOTION, args, 4u, fp, 3u, &result) || !result ||
                read16(actor + 0x5F4u) != pair->clip) return false;
        } else if (fabsf(readf32(actor + 0x64Cu) - want_rate) > 1e-4f) {
            writef32(actor + 0x64Cu, want_rate);
        }
        writef32(actor + 0x4F8u, pair->primary);
        writef32(actor + 0x638u, pair->secondary);
        g_last_pair_gen = g_jhen.paired_motion_gen;
    } else if (read16(actor + 0x5F4u) != 0xFFFFu && fabsf(readf32(actor + 0x638u)) > 1e-4f) {
        writef32(actor + 0x4F8u, 1.0f);
        writef32(actor + 0x638u, 0.0f);
    }
    return true;
}

/* Do not commit a controller step whose new motion was rejected. This also
 * covers transitions within a step, not just the clip requested at spawn.
 * The state controller is pure; native attacks are flushed only afterwards. */
static bool tick_jhen_with_motion(Cpu *cpu, uint32_t actor, float dt) {
    /* A failed successor may clear the native channel. Retrying the old
     * clip first restarts it on every update. Recompute the uncommitted
     * step against current HP/parts/reaction inputs, then retry its request
     * directly. Never retain a whole prospective state across updates. */
    bool retry = g_motion_transition_pending &&
                 g_motion_transition_base == g_jhen.motion_gen;
    g_motion_transition_pending = false;
    if (!retry && !accept_jhen_motion(cpu, actor)) return false;
    /* Source25B9400/25B9778 correspond to GU primary500/4B6.bit2.
     * They are produced by the native model update, independently of actor
     * dt. The real consumer check covers its delayed sampling pipeline. */
    g_jhen.native_motion_driver = true;
    if (!retry || read16(actor + 0x4B4u) == g_jhen.desired_motion) {
        g_jhen.native_motion_sample_ready = true;
        g_jhen.native_motion_clip = read16(actor + 0x4B4u);
        g_jhen.native_motion_frame = readf32(actor + 0x500u);
        g_jhen.native_motion_ended = (read8(actor + 0x4B6u) & 4u) != 0u;
        g_jhen.native_motion_29c = readf32(actor + 0x4FCu);
        g_jhen.native_motion_blend = readf32(actor + 0x4F4u);
    }
    JhenState before = g_jhen;
    jhen_tick(&g_jhen, dt);
    if (accept_jhen_motion(cpu, actor)) return true;
    g_motion_transition_pending = g_jhen.motion_gen != before.motion_gen ||
                                 g_jhen.paired_motion_gen != before.paired_motion_gen;
    g_motion_transition_base = before.motion_gen;
    g_jhen = before;
    if (read16(actor + 0x4B4u) != g_jhen.desired_motion)
        g_last_motion_gen = 0u; /* only a rejected PRIMARY invalidates that channel */
    return false;
}

/* Exact Dire-Miralis (dire_combat_native.h) body attack slot clear & 0x7DC2C capsule/sphere activation */
static volatile LONG g_attack_logs = 0;
static void flush_jhen_attack_requests(Cpu *cpu, uint32_t actor, uint32_t rec) {
    if (rec < 0x10000u) return;
    if (g_jhen.atk_req.pending_clear) {
        uint8_t clear = g_jhen.atk_req.pending_clear;
        g_jhen.atk_req.pending_clear = 0u;
        for (uint32_t i = 0u; i < 2u; i++) {
            if (!(clear & (1u << i))) continue;
            write8(rec + 0x998u + 0xB8u * i + 5u, 0u);
            write16(rec + 0xB0Cu + 2u * i, 0u);
        }
    }
    if (g_jhen.atk_req.pending_start) {
        g_jhen.atk_req.pending_start = false;
        for (uint8_t slot = 0u; slot < 2u; slot++) {
            if (!g_jhen.atk_req.pending_slot[slot]) continue;
            uint8_t row = g_jhen.atk_req.slot_row[slot];
            uint32_t flags = g_jhen.atk_req.slot_flags[slot];
            g_jhen.atk_req.pending_slot[slot] = false;
            if (cpu && row < JHEN_ATTACK_ROW_COUNT) {
                uint32_t res = 0u;
                if (guest_invoke4(cpu, RVA_ATTACK_EX, actor, (uint32_t)slot, (uint32_t)row, flags, &res) && res) {
                    const JhenAttackExtension *ext = &jhen_attack_extensions[row];
                    uint32_t slot_va = rec + 0x998u + 0xB8u * (uint32_t)slot;
                    /* Preserve GU 0x168D2C native default -100.0f at slot+0x64 when no extension exists! */
                    if (ext->scalar25 != 0.0f) writef32(slot_va + 0x64u, ext->scalar25);
                    if (ext->scalar26 != 0.0f) writef32(slot_va + 0x68u, ext->scalar26);
                    if (ext->tail[0] || ext->tail[1] || ext->tail[2]) {
                        write_bytes(slot_va + 0x57u, ext->tail, 3u);
                    }
                }
                if (InterlockedIncrement(&g_attack_logs) <= 8 && host_log) {
                    uint32_t slot_va = rec + 0x998u + 0xB8u * (uint32_t)slot;
                    host_log("[JhenAttack] clip=%u slot=%u row=%u flags=0x%x res=%u hde=%08x hts=%08x active=%u area=%u sc64=%.1f\n",
                             (unsigned)read16(actor + 0x4B4u), (unsigned)slot, (unsigned)row, flags, res,
                             read32(actor + 0x75D4u), read32(actor + 0x75DCu),
                             (unsigned)read8(slot_va + 5u), (unsigned)read8(slot_va + 7u),
                             readf32(slot_va + 0x64u));
                }
            }
        }
    }
}

static uint32_t active_quest_id(void) {
    uint32_t q = read32(MAIN + 0x188AE38u);
    uint32_t id = q ? read32(q + 0xD68u) : 0u;
    if (!id) {
        q = read32(MAIN + 0x188AD90u);
        id = q ? read32(q + 0xE0u) : 0u;
    }
    return id;
}

static bool g_jhen_is_hallowed = false;

static inline bool is_jhen_quest_id(uint32_t id) {
    return id == JHEN_QUEST_ID || id == JHEN_HALLOWED_QUEST_ID;
}

static inline bool is_hallowed_quest(void) {
    uint32_t q=read32(MAIN+0x188AD90u);
    uint32_t desc=q ? read32(q+164u) : 0;
    if(desc) return read32(desc+8u)==JHEN_HALLOWED_QUEST_ID;
    return active_quest_id()==JHEN_HALLOWED_QUEST_ID;
}

static inline bool is_jhen_quest(void) {
    uint32_t q=read32(MAIN+0x188AD90u);
    uint32_t desc=q ? read32(q+164u) : 0;
    if(desc) return is_jhen_quest_id(read32(desc+8u));
    return is_jhen_quest_id(active_quest_id());
}


// GU 5009E4, after SDK 152960. The original aMap02 object is not the
// stage scheduler. Leave its facility vtable and the shared lookup alone.
// CRC32 without final xor, over the actual day ARC member path, no extension.
static const uint32_t jhen_prop_crc[3][5] = {
    {0x6145a47fu, 0u, 0u, 0u, 0u},
    {0x454bc13bu, 0x324cf1adu, 0xab45a017u, 0xdc429081u, 0x42260522u},
    {0x29596ef7u, 0x5e5e5e61u, 0xc7570fdbu, 0xb0503f4du, 0u},
};
extern void jhen_prop_report(uint32_t area, uint32_t slot, uint32_t hit);
static uint32_t jhen_cached_asset(uint32_t hash,uint32_t type);
uint32_t jhen_missing_prop(uint32_t slot) {
    if (slot < 1 || slot > 5 || !is_jhen_quest()) return 0;
    uint32_t world = read32(MAIN + 0x188ca48u);
    if (!world || read8(world + 0x48) != 2) return 0;
    uint32_t area = read8(world + 0x49);
    if (area >= 3) return 0;
    uint32_t hash = (is_hallowed_quest() ? jhen_prop_crc_night : jhen_prop_crc)[area][slot-1];
    if (!hash) return 0;
    uint32_t asset=jhen_cached_asset(hash,0x4c0db839u);
    jhen_prop_report(area,slot,asset != 0);
    return asset;
}
static uint32_t jhen_cached_asset(uint32_t hash,uint32_t type) {
    uint32_t cache = read32(MAIN + 0x2126a64u);
    uint32_t lookup = cache ? read32(read32(cache) + 0x38u) : 0;
    typedef uint32_t (*Find)(uint32_t,uint32_t,uint32_t,uint32_t);
    uint32_t object = lookup ? ((Find)lookup)(cache,lookup,hash,type) : 0;
    return object;
}

static inline bool is_jhen_quest_record(uint32_t rec) {
    if (rec < 0x1000u || !is_jhen_quest_id(read32(rec + 8u))) return false;
    uint8_t st = read8(rec + 0x10u);
    return st == JHEN_HOST_STAGE || st == JHEN_HALLOWED_STAGE;
}

static inline bool is_jhen_host_candidate(uint32_t actor) {
    if (actor < 0x10000u || !is_jhen_quest()) return false;
    uint16_t k = read16(actor+0xB5F0u);
    return actor==jhen_instance && (k==0x0A0Du || k==JHEN_HALLOWED_SPECIES);
}

static inline bool is_jhen_actor(uint32_t actor) {
    if (!is_jhen_host_candidate(actor)) return false;
    uint32_t bones = read32(actor + 0x490u);
    return bones == JHEN_BONE_COUNT || (g_jhen_active && actor == g_jhen.actor_va);
}

static uint8_t query_current_stage_area(Cpu *cpu) {
    uint32_t area = 0u;
    if (cpu &&
        guest_invoke4(cpu, RVA_GET_CURRENT_AREA, 0u, 0u, 0u, 0u, &area)) {
        return (uint8_t)area;
    }
    uint32_t pm = read32(MAIN + 0x1885B58u);
    uint32_t lh = pm >= 0x10000u ? read32(pm + 0x1Cu) : 0u;
    if (lh >= 0x10000u) return read8(lh + 0x1054u);
    return g_jhen_active ? g_jhen.area : 0u;
}

/* 3U25AC54C -> GU BC8B0: select the metadata collision vector and reset
 * the ordinary air variant as well as changing mode. Mode6's GU-specific
 * buried/floor-contact semantics are not used for the pending source spawn;
 * this adapter starts at the actual source breach entry's mode4. */
static void publish_jhen_physical_mode(Cpu *cpu, uint32_t actor, uint32_t rec) {
    if (!cpu || g_jhen.result != JHEN_RESULT_ACTIVE ||
        (g_jhen.mode != 4u && g_jhen.mode != 0u)) return;
    if (!g_jhen_mode_published || read8(rec + 0x1BAu) != g_jhen.mode) {
        uint32_t result = 0u;
        if (guest_invoke4(cpu, 0xBC8B0u, actor, g_jhen.mode, 0u, 0u, &result) &&
            result == rec && read8(rec + 0x1BAu) == g_jhen.mode)
            g_jhen_mode_published = true;
    }
}

/* Direct ship battle. Shared boarding, sand and facility helpers may
 * query the demo state, but this build has no de059 producer. */
static inline bool intro_cam_still_owned(void) { return false; }
static void publish_jhen_visibility(Cpu *cpu, uint32_t actor);
static void publish_jhen_pose_and_visibility(Cpu *cpu, uint32_t actor) {
    uint32_t rec = read32(actor + 0x1428u);
    float xyz_z0[4] = {g_jhen.pos[0], g_jhen.pos[1], g_jhen.pos[2], 0.0f};
    uint32_t angles[3] = {0u, (uint32_t)g_jhen.yaw_u16, 0u};
    if (rec >= 0x10000u) {
        publish_jhen_physical_mode(cpu, actor, rec);
        /* A5198 already captured previous record40 in record00. A71AC
         * sweeps from that previous position to record40. Never collapse
         * the segment here; initialize history only when binding. */
        write_bytes(rec + 0x40u, xyz_z0, sizeof(xyz_z0));
        write_bytes(rec + 0x50u, angles, sizeof(angles));
        write8(rec + 0xEBu, g_jhen.area);
        write32(rec + 0x1A8u, read32(rec + 0x1A8u) | 0x8000u);
        uint32_t dummy = 0u;
        if (cpu) guest_invoke4(cpu, RVA_POSE_SYNC_CACHES, actor, 0u, 0u, 0u, &dummy);
    }
    /* Publish controller-owned source world position. EE0 is the current
     * native displacement, not history; compensation belongs at its producer. */
    write_bytes(actor + 0x40u, xyz_z0, 12u);
    /* Source024A9440 refreshes D18 every dispatch, not just on SetMotion.
     * GU's real enemy caller71A40 recomputes4BC.bit0 from13A0 at71D6C
     * before951168. Without this producer it clears the setter's bit on
     * the very next frame (the old leaf-only model check missed that).
     * 13A0 is a frame timer consumed by53AA84;1 is the source hold value. */
    bool hold_breach_root = g_jhen.area == 1u && g_jhen.action_cat == 6u &&
        g_jhen.action_id == 7u &&
        (g_jhen.desired_motion == JHEN_CLIP_SAND_BREACH ||
         g_jhen.desired_motion == JHEN_CLIP_FAR_BREACH_ARC);
    writef32(actor + 0x13A0u, hold_breach_root ? 1.f : 0.f);
    if (readf32(actor + 0x60u) < 0.1f) {
        /* 3U 0x025A681C -> 0x025A5F7C: em025 species base_scale = 1.0f (0x102185F8+8) * quest size 1.0f. */
        float jhen_scale[4] = {1.0f, 1.0f, 1.0f, 0.0f};
        write_bytes(actor + 0x60u, jhen_scale, sizeof(jhen_scale));
    }
    write8(actor + 0x1054u, g_jhen.area);
    writef32(actor + 0x13F8u, 0.0f);
    write8(actor + 0x7548u, 2u);

    publish_jhen_visibility(cpu, actor);
}

static void publish_jhen_parts(uint32_t actor, uint32_t rec) {
    uint32_t vis[4];
    jhen_compute_visibility_128(&g_jhen, vis);
    write_bytes(actor + 0x110u, vis, sizeof(vis));
    /* 3U REC+976 -> GU REC+3B4. The original BDD tests the upper
     * nibble independently of the rendered mesh visibility. */
    if (rec >= 0x10000u) {
        uint16_t bits = read16(rec + 0x3B4u);
        write16(rec + 0x3B4u, (bits & 0x0FFFu) | g_jhen.vis_mask_976);
    }
}

static uint8_t jhen_should_draw(uint32_t actor, uint8_t cur_area) {
    bool awaiting_submerged_clip = (g_jhen.area == 1u &&
        (g_jhen.desired_motion == JHEN_CLIP_PORT_RAM_START ||
         g_jhen.desired_motion == JHEN_CLIP_CROSS_LEAP_START ||
         g_jhen.desired_motion == JHEN_CLIP_CRUSH_3U_A ||
         g_jhen.desired_motion == JHEN_CLIP_HORIZON_SWIM ||
         g_jhen.desired_motion == JHEN_CLIP_BOW_CHARGE) &&
        read16(actor + 0x4B4u) != g_jhen.desired_motion);
    bool submerged_idle =
        g_jhen.current_clip == JHEN_CLIP_SAND_IDLE &&
        g_jhen.desired_motion == JHEN_CLIP_SAND_IDLE &&
        g_jhen.breach_visual_height <= -1900.0f;
    bool submerged_hidden = (g_jhen.area == 1u &&
        (g_jhen.pos[1] <= -1200.0f || submerged_idle)) || awaiting_submerged_clip;
    return cur_area == g_jhen.area && !submerged_hidden;
}

// GU A5F7C calls virtual +354 after replacing 139C and immediately stores
// the hard-float return in actor+158. Only the SDK's 060D copy gets this
// callback. Return the original fade on all other paths, including death.
extern void jhen_draw_report(uint32_t where, uint32_t motion, uint32_t flags,
                             uint32_t mask, uint32_t scale, uint32_t alpha,
                             uint32_t x, uint32_t y, uint32_t z);
static uint32_t jhen_samples;
extern void jhen_status(uint32_t kind,uint32_t id,uint32_t a,uint32_t b,uint32_t c,uint32_t d);
static bool jhen_target_rescuing(uint32_t p);
static void jhen_facility_ballista_stream_tick(Cpu *cpu);
#include "jhen_draw_trace.h"
float jhen_model_opacity(uint32_t actor) {
    typedef float (*NativeOpacity)(uint32_t);
    float alpha = ((NativeOpacity)(MAIN+0x6c1acu))(actor);
    if (actor != jhen_instance || !g_jhen_active || actor != g_jhen.actor_va ||
        g_jhen.result != JHEN_RESULT_ACTIVE || g_death_handed_off ||
        !is_jhen_host_candidate(actor)) return alpha;
    uint32_t rec = read32(actor + 0x1428u);
    if (!rec || read8(rec + 0x5D02u)) return alpha;
    uint8_t area = ((uint32_t (*)(void))(MAIN+RVA_GET_CURRENT_AREA))();
    uint8_t before = read8(actor + 0x139cu);
    uint8_t draw = jhen_should_draw(actor,area);
    write8(actor + 0x139cu, draw);
    // A5E74 also replaces the controller's actor scale before this call.
    // The port uses em025 metadata scale 1 and q20314 fixed size 1.
    uint32_t scale = read32(actor + 0x60u);
    if (draw && !(readf32(actor + 0x60u) >= 0.1f)) {
        for (unsigned i=0;i<3;i++) writef32(actor+0x60u+i*4u,1.f);
    }
    uint32_t sample = area == g_jhen.area ? (draw ? 1u : 2u) : 4u;
    if (draw && !before) sample |= 8u;
    if (draw && !(alpha > 0.f)) sample |= 16u;
    /* Sample the first visible combat clip after the opening breach and
     * the first rock throw, even if their draw bits match the deck entry. */
    if (area == 1 && g_jhen.area == 1 && draw && read16(actor+0x4b4u) != JHEN_CLIP_SAND_BREACH)
        sample |= 32u;
    if (area == 1 && g_jhen.area == 1 && g_jhen.action_cat == 7u && g_jhen.action_id == 8u)
        sample |= 64u;
    if (g_jhen.area == 2) sample <<= 8;
    if (sample & ~jhen_samples) {
        jhen_samples |= sample;
        union {float f; uint32_t u;} original={alpha};
        jhen_draw_report((area<<24)|(g_jhen.area<<16)|(before<<8)|draw,
            (g_jhen.desired_motion<<16)|read16(actor+0x4b4u),
            read32(actor+12),read32(actor+0x110u),scale,original.u,
            read32(actor+0x40),read32(actor+0x44),read32(actor+0x48));
    }
    // A live, fully surfaced source actor has no donor entrance fade.
    // Keep positive fades and the original controller's hidden phases.
    return draw && !(alpha > 0.f) ? 1.f : alpha;
}

static void publish_jhen_visibility(Cpu *cpu, uint32_t actor) {
    uint32_t rec = read32(actor + 0x1428u);
    publish_jhen_parts(actor, rec);
    uint8_t cur_area = query_current_stage_area(cpu);
    uint8_t draw = jhen_should_draw(actor,cur_area);
    write8(actor + 0x139Cu, draw);
    if (cpu) {
        uint32_t dummy = 0u;
        guest_invoke4(cpu, RVA_SET_DRAW_ELIGIBLE, actor, (uint32_t)draw, 0u, 0u, &dummy);
    }
    if (cur_area == g_jhen.area && rec >= 0x10000u && g_discovered_area != g_jhen.area) {
        write8(rec + 0x2C0u, 1u);
        write32(rec + 0x2C4u, 0u);
        write8(rec + 0x2BFu, 0u);
        g_discovered_area = g_jhen.area;
        if (host_log) {
            host_log("[JhenMohranRuntime] uEm025 visible & discovered in area %u (pos=%.0f,%.0f,%.0f)\n",
                     (unsigned)g_jhen.area, g_jhen.pos[0], g_jhen.pos[1], g_jhen.pos[2]);
        }
    }
}

static bool try_bind_jhen_actor(Cpu *cpu, uint32_t actor) {
    if (!is_jhen_host_candidate(actor)) return false;
    if (g_jhen_active && g_jhen.actor_va == actor) return true;

    uint32_t bones = read32(actor + 0x490u);
    uint32_t rec = read32(actor + 0x1428u);
    if (bones != JHEN_BONE_COUNT || rec < 0x10000u) return false;

    int32_t native_hp = (int32_t)read32(rec + 0x370u);
    float max_hp = (native_hp > 1000) ? (float)native_hp : 35150.0f;
    g_jhen.is_hallowed = g_jhen_is_hallowed || (read16(actor + 0xB5F0u) == JHEN_HALLOWED_SPECIES);
    uint8_t spawn_area = read8(actor + 0x1054u);
    if (spawn_area == 2u) {
        jhen_init_showdown(&g_jhen, actor, max_hp, 3000.0f);
        if (g_quick_breath) {
            memcpy(g_jhen.pos, jhen_mappos_a2[3], sizeof(g_jhen.pos));
            memcpy(g_jhen.prev_pos, g_jhen.pos, sizeof(g_jhen.pos));
        }
    } else {
        jhen_init_stage1_ship(&g_jhen, actor, max_hp, 3000.0f);
        if (g_quick_showdown) {
            /* Group 0 Slot 1 progress 91 follows the swim to mappos[26]
             * and the turn to 0x4000. Resume before the final 7/7 leap. */
            g_jhen.emc.progress[0] = 91u;
            g_jhen.emc_action_active = false;
            g_jhen.action_id = 9u;
            memcpy(g_jhen.pos, jhen_mappos_a1[26], sizeof(g_jhen.pos));
            memcpy(g_jhen.prev_pos, g_jhen.pos, sizeof(g_jhen.pos));
            g_jhen.yaw_u16 = 0x4000u;
            g_jhen.yaw = 1.57079632f;
            jhen_set_clip_ex(&g_jhen, JHEN_CLIP_SAND_IDLE, 0, 1.0f, true);
            g_jhen.source_visual_motion_gen = g_jhen.motion_gen;
        }
    }
    g_jhen.quick_breath = g_quick_breath;
    /* jhen_init_stage1_ship already owns the 6/7 breach at mappos[14].
     * Stay on its normal cabin gate. No demo wait, warp or reinitialization. */
    g_jhen_active = true;
    g_jhen_mode_published = false;
    float initial_position[4] = {g_jhen.pos[0], g_jhen.pos[1], g_jhen.pos[2], 0.f};
    write_bytes(rec, initial_position, sizeof initial_position);
    g_last_motion_gen = 0u;
    g_motion_transition_pending = false;
    g_death_handed_off = false;
    g_death_corpse_ready = false;
    for (unsigned i = 0u; i < 4u; i++) g_death_carve_handles[i] = -1;
    g_discovered_area = 0xFFu;
    g_hunter_on_back = false;
    publish_jhen_pose_and_visibility(cpu, actor);
    if (cpu && g_jhen.desired_motion != 0u &&
        guest_play_clip_native(cpu, actor, g_jhen.desired_motion, g_jhen.motion_blend, g_jhen.motion_rate)) {
        g_last_motion_gen = g_jhen.motion_gen;
    }
    if (host_log) {
        host_log("[JhenMohranRuntime] uEm025 bound & initialized (actor=0x%08x, bones=%u, max_hp=%.0f, area=%u, scale=%.2f)\n",
                 actor, bones, g_jhen.max_hp, (unsigned)g_jhen.area, readf32(actor + 0x60u));
    }
    return true;
}

/* ---------------- Dire-Miralis MSS Audio Isolation & 3D Bone Sound ---------------- */

static bool poll_jhen_audio_srqr(Cpu *cpu) {
    uint32_t mgr = read32(MAIN + 0x2126A64u);
    if (!mgr || !g_cam_scratch_guest || !cpu) return false;
    if (!g_audio_resource) {
        const char *bank_path = (g_jhen_is_hallowed || is_hallowed_quest())
            ? "sound\\se\\em\\em013_07\\snd_em013_07"
            : "sound\\se\\em\\em013_10\\snd_em013_10";
        uint32_t path_va = g_cam_scratch_guest + 128u;
        write_bytes(path_va, bank_path, strlen(bank_path) + 1u);
        uint32_t vtbl = read32(mgr);
        uint32_t fn_va = vtbl ? read32(vtbl + 0x30u) : 0u;
        uint32_t srqr_type = 0u;
        if (fn_va <= MAIN || !guest_invoke4(cpu, RVA_SRQR_TYPE_INFO, 0u, 0u, 0u, 0u, &srqr_type) || !srqr_type) {
            return false;
        }
        if (!guest_invoke4(cpu, fn_va - MAIN, mgr, srqr_type, path_va, 1u, &g_audio_resource) || !g_audio_resource) {
            return false;
        }
    }
    return (read32(g_audio_resource + 0x50u) & 17u) == 1u;
}

static void play_jhen_world_sound(Cpu *cpu, uint32_t owner, uint32_t req_id, const float pos[3]) {
    uint32_t smgr = read32(MAIN + 0x1896F5Cu);
    if (!smgr || req_id == UINT32_MAX || !g_cam_scratch_guest || !poll_jhen_audio_srqr(cpu)) return;
    uint32_t pos_va = g_cam_scratch_guest + 208u;
    write_bytes(pos_va, pos, 12u);
    uint32_t args[7] = {smgr, 8u, g_audio_resource, req_id, owner, pos_va, owner};
    uint32_t res = 0u;
    guest_call(cpu, RVA_SOUND_WORLD_PLAY, args, 7u, NULL, 0u, &res);
}

static bool query_jhen_bone_pos(Cpu *cpu, uint32_t owner, uint32_t bone_id, float out_pos[3]) {
    if (!cpu || bone_id >= 255u) return false;
    uint32_t args[2] = {owner, bone_id};
    uint32_t mat_va = 0u;
    if (!guest_call(cpu, RVA_MODEL_BONE_MATRIX, args, 2u, NULL, 0u, &mat_va) || mat_va < 0x10000u) return false;
    out_pos[0] = readf32(mat_va + 48u);
    out_pos[1] = readf32(mat_va + 52u);
    out_pos[2] = readf32(mat_va + 56u);
    return isfinite(out_pos[0]) && isfinite(out_pos[1]) && isfinite(out_pos[2]);
}

/* SDK mhgu::BattleBgmV1 (BBG1) dynamic phase query on game thread.
 * 0 = Native (non-Jhen quest), 1 = Ship (0x09F4), 2 = Showdown (0x09F5), 3 = Hero (0x09F6).
 * GU's sSound update (0x4E5ABC -> 0x4E5B00 -> 0x4E60D4 -> 0x4E5C5C) polls this callback
 * every frame while battle BGM is active and stops/switches the track when the sequence changes. */
uint32_t jhen_bgm_phase(void) {
    if (!jhen_scene_is_quest() || !is_jhen_quest()) return 0u;
    if (!g_jhen_active) return 1u;
    uint32_t seq = jhen_select_bgm_seq(&g_jhen);
    if (seq == JHEN_BGM_HERO_SEQ) return 3u;
    if (seq == JHEN_BGM_SHOWDOWN_SEQ) return 2u;
    return 1u;
}

/* ---------------- Hook Implementations (0 .. 36) ---------------- */

/* One continuous Dragonship. GU 3ACB74 loads questPlus before the actor
 * appears. Phase 1 uses +1772 for both the damage and zero-HP checks.
 * Phase 3 is unsuitable here: 3A0644 would grant a clear on timeout. */
static uint32_t jhen_ship_quest(void) {
    uint32_t q = read32(MAIN + 0x188AD90u);
    return q >= 0x10000u && read32(q + 0xE0u) == JHEN_QUEST_ID ? q : 0u;
}

static void jhen_ship_commit(Cpu *cpu) {
    uint32_t q = jhen_ship_quest();
    if (!q || read8(q + 0x50u) != 2u || g_jhen.result != JHEN_RESULT_ACTIVE) return;
    if (!read8(q + 0x1776u)) {
        uint32_t bundle = read32(q + 0xACu);
        uint32_t plus = bundle ? read32(bundle + 0x3Cu) : 0u, row = 0u;
        if (!plus || !guest_invoke4(cpu, 0x39C660u, plus, 0, 0, 0, &row) ||
            !row || read16(row + 0x12u) != JHEN_SHIP_MAX_HP) return;
        /* Only select the active fort. Never refill on area change/rebind. */
        if (!guest_invoke4(cpu, 0x3AEA24u, q, 0, 0, 1, NULL)) return;
    }
    if (read8(q + 0x1776u) != 1u) return;
    int32_t hp = read16(q + 0x1772u);
    if (hp > g_jhen.ship_hp) {
        uint32_t blocked = 0;
        if (!guest_invoke4(cpu, 0x3A5ED0u, q, 1, 1, 0, &blocked) || blocked ||
            !guest_invoke4(cpu, 0x3A5ED0u, q, 0, 1, 0, &blocked) || blocked) return;
        if (!guest_invoke4(cpu, 0x3AEC00u, q, (uint32_t)(hp - g_jhen.ship_hp), 0, 0, NULL)) return;
        hp = read16(q + 0x1772u);
    }
    g_jhen.ship_hp = hp;
    if (!hp) {
        /* GU 3A029C -> 3A0320 -> 3A5870 owns actual failure and return. */
        g_jhen.result = JHEN_RESULT_FAIL_SHIP;
        jhen_clear_attacks(&g_jhen);
        jhen_clear_binding(&g_jhen);
    }
}

/* 25: GU's fort notification callback, invoked after the native subtraction.
 * r0 quest, r1 old first-fort HP, r3 new first-fort HP. All non-J001
 * notifications, including sync with no damage, retain the original path. */
static void hook_ship_notice(Cpu *cpu) {
    uint32_t q = cpu->r[0], hp = cpu->r[3];
    if (q && g_ship_strings && g_jhen_active && q == jhen_ship_quest() &&
        read8(q + 0x1776u) == 1u && hp < cpu->r[1] && hp == read16(q + 0x1772u)) {
        // 02175320 / 0217544C and GU 3AEAB8: one notice on entry
        // to the lowest band crossed, including hits skipping a band.
        uint32_t before=cpu->r[1],limit=hp==0 ? 0 : hp<=100 ? 100 : hp<=300 ? 300 : 500;
        bool notify=hp<=limit && before>limit;
        jhen_status(3,g_jhen.action_id,g_jhen.action_cat,before,hp,notify);
        if(!notify) {cpu->r[0]=0xffffu; return;}
        char msg[80];
        if(hp){
            unsigned n=hp/10u;
            memcpy(msg,"击龙船剩余耐久度：",sizeof("击龙船剩余耐久度："));
            char *s=msg+strlen(msg);
            if(n>=10)*s++='0'+n/10;
            *s++='0'+n%10;
            *s++='%'; *s=0;
        } else memcpy(msg,"击龙船已被破坏！",sizeof("击龙船已被破坏！"));
        write_bytes(g_ship_strings, msg, strlen(msg)+1u);
        uint32_t ticket = 0;
        if (guest_invoke4(cpu, 0x65DD68u, 1u, SHIP_NOTICE_MARKER, 0u, 0u, &ticket) &&
            ticket != UINT32_MAX) {
            cpu->r[0] = ticket;
            return;
        }
    }
    call_prev_or_orig(cpu, 25u);
}

/* 3U 024A9860/025ADDB0/024B83B4 -> GU HUD and scene loader transports.
 * Never move the hunter here: 69FB68 -> 6A0BCC -> 5004FC/2778CC owns
 * the installed SIS arrival, then camera reset, then retirement of 4A/4B. */
static void jhen_service_showdown_transfer(Cpu *cpu) {
    if (!g_jhen_active || !is_jhen_quest() || g_jhen.result != JHEN_RESULT_ACTIVE) return;
    uint32_t registry=read32(MAIN+0x1885B58u), player=0u;
    if (!registry || !guest_invoke4(cpu,RVA_GET_LOCAL_HUNTER,registry,0,0,0,&player) || player<0x10000u) return;
    if (g_jhen.showdown_notice_pending && g_showdown_notice_guest) {
        uint32_t ticket=UINT32_MAX;
        if (guest_invoke4(cpu,0x65DD68u,1u,SHOWDOWN_NOTICE_MARKER,0u,0u,&ticket) && ticket!=UINT32_MAX) {
            g_jhen.showdown_notice_pending=false;
            g_jhen.emc_flag_215a=1u;
        }
    }
    uint32_t world=read32(MAIN+0x188CA48u), stage=read32(MAIN+0x18977A0u);
    if (!world || !stage) return;
    uint8_t pending=read8(world+0x4Au), previous=read8(world+0x4Bu);
    if (g_jhen.phase2_loading) {
        if (pending==0xFFu && previous==0xFFu) {
            if (read8(world+0x49u)==2u && read8(player+0x1054u)==2u && query_current_stage_area(cpu)==2u) {
                g_jhen.phase2_loading=false;
                g_jhen.phase2_transitioned=true;
                /* JP96 02174768 -> 0218E684 resets facilities on area arrival. */
                g_jhen.cd_dragonator = g_jhen.cd_gong = g_jhen.cd_binder = 0.f;
                jhen_emc_vm_init(&g_jhen.emc, 0u, 2u, 0u, g_jhen.emc.rng_state);
                if (host_log) host_log("[JhenTransition] native arrival and camera reset completed, area=2\n");
            } else {
                /* A native cancellation retires the same fields without an
                 * arrival. Resume the submerged request, never fake completion. */
                g_jhen.area=1u;
                g_jhen.mode=6u;
                g_jhen.action_cat=6u;
                g_jhen.action_id=17u;
                g_jhen.emc.progress[0]=250u;
                g_jhen.phase2_loading=false;
                g_jhen.hp_floor_8c8=JHEN_3U_LOCK_HP_PHASE1;
                memcpy(g_jhen.pos,g_jhen.emc.target_pos,sizeof(g_jhen.pos));
                memcpy(g_jhen.prev_pos,g_jhen.pos,sizeof(g_jhen.pos));
                g_jhen.breach_visual_height=JHEN_3U_SUBMERGED_Y;
                jhen_set_clip_ex(&g_jhen,JHEN_CLIP_SAND_IDLE,0,1.f,true);
                g_jhen.source_visual_motion_gen=g_jhen.motion_gen;
            }
        }
        return;
    }
    if (!g_jhen.phase2_transfer_requested || !g_jhen.emc_flag_215a || g_jhen.area!=1u ||
        pending!=0xFFu || previous!=0xFFu || (read32(stage+0x1A4u)&14u)) return;
    uint8_t from=read8(world+0x49u);
    if (from>1u || read8(player+0x1054u)!=from) return;
    /* Installed m56 SIS has variant0 arrivals in area2 from both cabin0 and
     * deck1. Check the actual loaded destination, not merely its ARC file. */
    uint32_t info=read32(stage+0x388u+2u*4u), count=info?read32(info+0xCCu):0u;
    bool arrival=false;
    for (uint32_t i=0; i<count; ++i) {
        uint32_t row=0u;
        if (guest_invoke4(cpu,0x4FC6B4u,info,i,0,0,&row) && row &&
            read8(row+32u)==0u && read8(row+33u)==from) { arrival=true;break; }
    }
    if (!arrival) return;
    /* Exact 50005C publication. The loader consumes bit1 and performs the
     * real unload/load, native hunter arrival and camera ownership reset. */
    write8(world+0x4Au,2u);
    write8(world+0x51u,0u);
    write32(stage+0x1A4u,read32(stage+0x1A4u)|2u);
    if (jhen_transition_to_stage2(&g_jhen)) {
        g_hunter_on_back=false;
        for (unsigned i=0;i<4;i++) g_back_riders[i].supported=false;
        g_motion_transition_pending=false;
        if (host_log) host_log("[JhenTransition] GMV Group2 completed; native area%u -> 2 requested (HP=%.0f/%.0f)\n",from,g_jhen.hp,g_jhen.max_hp);
    }
}

/* 8: CommonLarge slot 6 init (0xC9EB0 -> 0xAD59C) with staged async archive gate.
 * 0x6F250 -> vtable[82] (0x7051C) is idempotent once actor+0x7652 is set, so gating here
 * prevents 0xAD59C from running before em013_10.arc finishes async decompression without
 * double-initializing the model. */
static void hook_em013_init(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (!is_jhen_host_candidate(actor)) {
        call_prev_or_orig(cpu, 8u);
        return;
    }
    if (g_init_actor != actor) {
        g_init_actor = actor;
        g_jhen_arc_requested = false;
        g_jhen_common_ready = false;
        g_jhen_native_inited = false;
        g_jhen_native_init_res = 1u;
        g_audio_resource = 0u;
        g_pending_logs = 0;
    }
    if (!g_jhen_native_inited) {
        uint32_t r=0;
        if (!g_jhen_common_ready) {
            if (!guest_invoke4(cpu, RVA_UENEMY_BIND_MODEL, actor, 0u, 0u, 0u, &r) || !r) {
                goto pending;
            }
            g_jhen_common_ready = true;
        }
        if (!read8(actor + 0x7652u) || !read32(actor + 0xFCu) || !read32(actor + 0xF04u) ||
            !read32(actor + 0x1428u) || read32(actor + 0x490u) != JHEN_BONE_COUNT) {
            goto pending;
        }
        call_prev_or_orig(cpu, 8u);
        g_jhen_native_init_res = cpu->r[0];
        g_jhen_native_inited = true;
    }
    try_bind_jhen_actor(cpu, actor);
    cpu->r[0] = g_jhen_native_init_res;
    return;

pending:
    write32(actor + 12u, (read32(actor + 12u) & ~7u) | 1u);
    cpu->r[0] = 0u;
    if (InterlockedIncrement(&g_pending_logs) <= 3 && host_log) {
        host_log("[JhenMohranRuntime] waiting for async em013_%02u.arc decompression in init (actor=0x%08x)\n",
                 (unsigned)JHEN_ENEMY_SUB, actor);
    }
}

/* 9: CommonLarge slot 1 deleting dtor (0xC9E80 -> 0xC9D98 + free) */
static void jhen_fx_tick(Cpu *cpu, uint32_t actor, float dt);
static void jhen_fx_close(Cpu *cpu);
static void jhen_facility_close(Cpu *cpu);
static void jhen_shells_flush_queue(Cpu *cpu, uint32_t actor);
static void jhen_shells_tick(Cpu *cpu, uint32_t actor, float dt);
static void jhen_shells_close(Cpu *cpu);
static void jhen_bm_tick(Cpu *cpu, uint32_t actor, float dt);
static void jhen_bm_close(Cpu *cpu);
static void jhen_mouth_update(Cpu *cpu, bool open);
static void jhen_back_qcache_invalidate(void);

/* 097DDC may exhaust several parts in one pass. Publish every changed
 * part, but only REC+3B2 selects a reaction for the current damage pass. */
static uint32_t jhen_sync_parts(uint32_t actor, uint32_t rec) {
    uint32_t changed = 0u;
    for (unsigned p = 0; p < 8u; ++p) {
        uint8_t rank = read8(rec + 0x3BCu + 12u*p);
        if (rank <= g_jhen.part_breaks[p]) continue;
        changed |= 1u << p;
        do { jhen_on_part_break(&g_jhen, p); } while (g_jhen.part_breaks[p] < rank);
    }
    if (changed) {
        jhen_back_qcache_invalidate();
        publish_jhen_parts(actor, rec);
    }
    return changed;
}

static void jhen_destroy_death_carves(Cpu *cpu, uint32_t actor) {
    uint32_t rec = (actor >= 0x10000u) ? read32(actor + 0x1428u) : 0u;
    for (unsigned i = 0u; i < 4u; i++) {
        if (g_death_carve_handles[i] >= 0 && cpu && actor >= 0x10000u) {
            uint32_t handle_val = (uint32_t)g_death_carve_handles[i];
            if (g_cam_scratch_guest >= 0x10000u) {
                uint32_t slot_va = g_cam_scratch_guest + 256u;
                write32(slot_va, handle_val);
                guest_invoke4(cpu, RVA_CARVE_DESTROY, actor, slot_va, 0u, 0u, NULL);
            }
        }
        g_death_carve_handles[i] = -1;
    }
    if (rec >= 0x10000u) {
        write32(rec + 0x5D38u, 0xFFFFFFFFu);
    }
}

static void hook_em013_destroy(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (actor == g_init_actor) {
        g_init_actor = 0u;
        g_jhen_arc_requested = false;
        g_jhen_common_ready = false;
        g_jhen_native_inited = false;
    }
    if (g_jhen_active && actor == g_jhen.actor_va) {
        jhen_destroy_death_carves(cpu, actor);
        jhen_bm_close(cpu);
        jhen_shells_close(cpu);
        jhen_fx_close(cpu);
        jhen_facility_close(cpu);
        for (unsigned i=0;i<4;i++) g_back_riders[i].supported=false;
        jhen_back_qcache_invalidate();
        memset(&g_jhen, 0, sizeof(g_jhen));
        g_jhen_active = false;
        g_jhen_mode_published = false;
        g_last_motion_gen = 0u;
        g_motion_transition_pending = false;
        g_death_handed_off = false;
        g_death_corpse_ready = false;
        g_discovered_area = 0xFFu;
        g_audio_resource = 0u;
        g_hunter_on_back = false;
    }
    if (actor == jhen_instance) {
        jhen_instance = 0u;
    }
    /* Hand back to CommonLarge deleting dtor (0xC9E80 -> 0xC9D98 + free) exactly once.
     * BBG1 .stqr resources are owned by mhgu-sdk-runtime and must never be released here. */
    call_prev_or_orig(cpu, 9u);
}

/* 10: CommonLarge slot 118 spawn (0x6D6EC) */
static void hook_em013_spawn(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (!is_jhen_host_candidate(actor)) {
        call_prev_or_orig(cpu, 10u);
        return;
    }
    if (try_bind_jhen_actor(cpu, actor)) {
        publish_jhen_pose_and_visibility(cpu, actor);
    }
    cpu->r[0] = 0u;
}

/* Spawn all body carve zones (type == 0) defined in em013_10_dtbparts (actor+0x75F0)
 * using GU's universal 0xABA9C(actor, idx, 1, 0), storing handle 0 in CommonLarge's
 * standard rec+0x5D38 slot and tracking all handles locally (zero Fatalis +0xCAC0). */
static void jhen_spawn_death_carves(Cpu *cpu, uint32_t actor, uint32_t rec) {
    uint32_t parts_res = read32(actor + 0x75F0u);
    uint8_t count = (parts_res >= 0x10000u) ? read8(parts_res + 0x8Eu) : 0u;
    uint32_t entries = (parts_res >= 0x10000u) ? read32(parts_res + 0x6Cu) : 0u;
    unsigned spawned = 0u;
    if (count > 0u && entries >= 0x10000u) {
        for (uint32_t i = 0u; i < (uint32_t)count && spawned < 4u; i++) {
            if (read8(entries + i * 12u) != 0u) continue;
            uint32_t handle = 0xFFFFFFFFu;
            if (guest_invoke4(cpu, RVA_CARVE_CREATE, actor, i, 1u, 0u, &handle) &&
                handle != 0xFFFFFFFFu) {
                g_death_carve_handles[spawned] = (int32_t)handle;
                if (spawned == 0u && rec >= 0x10000u) {
                    write32(rec + 0x5D38u, handle);
                }
                spawned++;
            }
        }
    }
    jhen_status(30u, spawned, (uint32_t)g_death_carve_handles[0],
                (uint32_t)g_death_carve_handles[1], count, 0u);
}

/* 13: CommonLarge slot 125 dispatch (0x6D6F4) -> Per-frame 3U uEm025 Stage 1 & Stage 2 driver */
static void hook_em013_dispatch(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (!is_jhen_host_candidate(actor)) {
        call_prev_or_orig(cpu, 13u);
        return;
    }
    if (!try_bind_jhen_actor(cpu, actor)) {
        cpu->r[0] = 0u;
        return;
    }

    uint32_t rec = read32(actor + 0x1428u);
    if (rec < 0x10000u) {
        cpu->r[0] = 0u;
        return;
    }

    /* Original handlers operate on the same record40 that native wall
     * response updates after the model task. Feed that accepted physical
     * result into the next motor step EXCEPT during Cat 3 cross-ship leap
     * (3U 0x024A89A8 sets rec+0x8ad |= 7 wall-ignore!) or submerged transits
     * (Cat 6/8, 6/17, vh <= -900) so the ship hull never blocks Jhen from
     * crossing to the opposite side! */
    bool ignore_wall = (g_jhen.action_cat == 3u) ||
                       (g_jhen.action_cat == 6u && (g_jhen.action_id == 8u || g_jhen.action_id == 17u)) ||
                       (g_jhen.breach_visual_height <= -900.0f);
    if (g_jhen.result == JHEN_RESULT_ACTIVE && !ignore_wall) {
        float accepted[3];
        for (unsigned i = 0; i < 3; i++)
            accepted[i] = readf32(rec + 0x40u + 4u*i);
        if (g_jhen.area == 2u && g_jhen.emc_action_active &&
            g_jhen.action_cat == 2u && g_jhen.action_id != 4u) {
            /* 025BBA04 also counts the accepted position minus the previous
             * position. The walk has already counted its authored root step,
             * so add the native correction in the same facing direction. */
            g_jhen.s2_walk_remaining -=
                (accepted[0] - g_jhen.pos[0]) * sinf(g_jhen.yaw) +
                (accepted[2] - g_jhen.pos[2]) * cosf(g_jhen.yaw);
        }
        memcpy(g_jhen.pos, accepted, sizeof(accepted));
    }

    write32(actor + 0x1408u, read32(actor + 0x1408u) & ~4u);

    /* Sync real GU rage & part break counters */
    g_jhen.enraged = (read8(rec + 0x518u) == 1u) ? 1u : 0u;
    jhen_sync_parts(actor, rec);

    /* Bidirectional HP sync between native rec+0x370 (weapon/ballista hits) & g_jhen.hp (native facilities included) */
    int32_t cur_hp = (int32_t)read32(rec + 0x370u);
    if ((float)cur_hp > g_jhen.max_hp) {
        g_jhen.max_hp = (float)cur_hp;
        g_jhen.hp = (float)cur_hp;
    } else if ((float)cur_hp < g_jhen.hp) {
        g_jhen.hp = (float)cur_hp;
    } else if ((int32_t)g_jhen.hp < cur_hp) {
        cur_hp = (int32_t)g_jhen.hp;
        write32(rec + 0x370u, (uint32_t)(cur_hp > 0 ? cur_hp : 0));
    }

    if (g_jhen.area == 1u) {
        int32_t floor_hp = (int32_t)(g_jhen.max_hp * JHEN_3U_LOCK_HP_PHASE1);
        if (cur_hp < floor_hp) {
            cur_hp = floor_hp;
            write32(rec + 0x370u, (uint32_t)cur_hp);
        }
        g_jhen.hp = (float)cur_hp;
        g_jhen.phase2_ready_215c = g_jhen.max_hp > 0.f &&
            g_jhen.hp/g_jhen.max_hp <= JHEN_3U_PHASE_HP_THRESH;
    } else {
        g_jhen.hp = (float)(cur_hp > 0 ? cur_hp : 0);
        if (g_jhen.result != JHEN_RESULT_FAIL_SHIP && (cur_hp <= 0 || read8(rec + 0x5D02u) != 0u)) {
            jhen_mouth_update(cpu, false);
            g_jhen.result = JHEN_RESULT_SLAY;
            jhen_clear_binding(&g_jhen);
            write8(actor + 0x73E0u, 11u);
            write8(actor + 0x73E1u, 0u);
            if (!g_death_handed_off) {
                g_motion_transition_pending = false;
                jhen_clear_attacks(&g_jhen);
                flush_jhen_attack_requests(cpu, actor, rec);
                write8(rec + 0x1A1u, 1u);
                guest_invoke4(cpu, 0xBC8B0u, actor, 0u, 0u, 0u, NULL);
                guest_invoke4(cpu, RVA_ZERO_VELOCITY, actor, 0u, 0u, 0u, NULL);
                guest_invoke4(cpu, RVA_AI_ACTION_NOTIFY, actor, 0u, 0u, 0u, NULL);
                if (g_jhen.desired_motion != JHEN_CLIP_DEATH_SLAY)
                    jhen_set_clip_ex(&g_jhen, JHEN_CLIP_DEATH_SLAY, 10, 1.0f, true);
                g_death_handed_off = accept_jhen_motion(cpu, actor);
                if (!g_death_handed_off) {
                    publish_jhen_pose_and_visibility(cpu, actor);
                    cpu->r[0] = 0u;
                    return;
                }
                g_death_corpse_ready = false;
                for (unsigned i = 0u; i < 4u; i++) g_death_carve_handles[i] = -1;
                jhen_status(29u, 0u, (uint32_t)read8(rec + 0x5D02u),
                            read32(actor + 0x1404u), (uint32_t)cur_hp, 0u);
            }
            if (!g_death_corpse_ready) {
                float death_frames = readf32(actor + 0x1Cu);
                if (!(death_frames >= 0.1f && death_frames <= 6.0f)) death_frames = 1.0f;
                tick_jhen_with_motion(cpu, actor, death_frames * (1.0f / 60.0f));
                publish_jhen_pose_and_visibility(cpu, actor);
                uint32_t motion_end = 0u;
                bool ended = g_jhen.clip_ended ||
                    (guest_invoke4(cpu, RVA_IS_MOTION_END, actor, 0u, 0u, 0u, &motion_end) &&
                     motion_end == 1u);
                if (ended) {
                    g_death_corpse_ready = true;
                    write8(rec + 0x1A1u, 2u);
                    /* Universal GU corpse settle (0xA16FC): disable hitbox/collision &
                     * arm 0xA5B44 -> rec+0x528 = 1 so corpse and quest clear complete cleanly. */
                    write32(actor + 0x1404u, read32(actor + 0x1404u) | 6u);
                    guest_invoke4(cpu, RVA_ZERO_VELOCITY, actor, 0u, 0u, 0u, NULL);
                    jhen_spawn_death_carves(cpu, actor, rec);
                }
            } else {
                write32(actor + 0x1404u, read32(actor + 0x1404u) | 6u);
                publish_jhen_pose_and_visibility(cpu, actor);
            }
            cpu->r[0] = 0u;
            return;
        }
    }

    /* GU actor+0x1C is in 60Hz LMT animation frames (1.0 at 60fps, 2.0 at 30fps) -> convert to real seconds */
    float unit_frames = readf32(actor + 0x1Cu);
    if (!(unit_frames >= 0.1f && unit_frames <= 6.0f)) unit_frames = 1.0f;
    float dt = unit_frames * (1.0f / 60.0f);

    /* Sync live local hunter world position for 3U 0x024AC6D0 Cat 7/8 rock-throw targeting
     * (and EMC target queries) — previously stayed frozen at initial deck center (0, 242.7, 100)! */
    {
        uint32_t pmgr = read32(MAIN + 0x1885B58u);
        uint32_t local_p = 0u;
        g_jhen.hunter_in_sand_rescue = false;
        if (pmgr >= 0x10000u &&
            guest_invoke4(cpu, RVA_GET_LOCAL_HUNTER, pmgr, 0u, 0u, 0u, &local_p) &&
            local_p >= 0x10000u && read8(local_p + 0x1054u) == g_jhen.area) {
            g_jhen.hunter_in_sand_rescue = jhen_target_rescuing(local_p);
            float hx = readf32(local_p + 0x40u);
            float hy = readf32(local_p + 0x44u);
            float hz = readf32(local_p + 0x48u);
            if (isfinite(hx) && isfinite(hy) && isfinite(hz)) {
                g_jhen.hunter_pos_hint[0] = hx;
                g_jhen.hunter_pos_hint[1] = hy;
                g_jhen.hunter_pos_hint[2] = hz;
            }
        }
    }

    /* Hold Stage 1 poised at mappos[14] while hunter prepares inside Dragonship Cabin (area 0) */
    uint8_t cur_area = query_current_stage_area(cpu);
    if (!(g_jhen.area == 1u && g_jhen.cruise_timer == 0.0f && cur_area == 0u)) {
        if (!tick_jhen_with_motion(cpu, actor, dt)) {
            /* A missing or reset motion must not leave the previous attack
             * active while its animation and controller are held. */
            jhen_clear_attacks(&g_jhen);
            flush_jhen_attack_requests(cpu, actor, rec);
            publish_jhen_pose_and_visibility(cpu, actor);
            cpu->r[0] = 0u;
            return;
        }
    }

    jhen_measure_cruise(actor,unit_frames);
    jhen_facility_ballista_stream_tick(cpu);
    jhen_ship_commit(cpu);
    jhen_service_showdown_transfer(cpu);
    jhen_shells_flush_queue(cpu, actor);
    jhen_shells_tick(cpu, actor, dt);
    jhen_fx_tick(cpu, actor, dt);
    jhen_bm_tick(cpu, actor, dt);

    write8(actor + 0x73E0u, g_jhen.area == 2u || g_jhen.action_cat ? g_jhen.action_cat : 1u);
    write8(actor + 0x73E1u, g_jhen.area == 2u || g_jhen.action_id ? g_jhen.action_id : 1u);

    /* Play desired bank-0 em025 LMT clip via native cModel::setMotion (0x954640) */
    accept_jhen_motion(cpu, actor);

    /* Flush body attack clear & 0x7DC2C capsule/sphere hitbox registrations */
    flush_jhen_attack_requests(cpu, actor, rec);
    publish_jhen_pose_and_visibility(cpu, actor);
    cpu->r[0] = 0u;
}

/* 16: CommonLarge slot 132 presentation (0x6BF28) */
static void hook_em013_presentation(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (is_jhen_host_candidate(actor)) {
        if (g_jhen_active && actor == g_jhen.actor_va) {
            /* Species material callback (vtable528), not a world-pose
             * producer. Its scheduler may run separately from dispatch. */
            publish_jhen_visibility(cpu, actor);
        }
        cpu->r[0] = 0u;
        return;
    }
    call_prev_or_orig(cpu, 16u);
}

/* Source controller already advances either the authored motor or the source
 * bone255 track. Native954A68 must still sample every channel, retain its
 * root/quaternion caches and feed local blend/FK, but must not add a second
 * world displacement. Compensate at the actual producer BEFORE local/FK,
 * rather than snapping actor40 back during a later presentation callback.
 * Native death takeover and all other actors retain ordinary root ownership. */
static void hook_jhen_model_root(Cpu *cpu) {
    uint32_t actor=cpu->r[0];
    bool owns=g_jhen_active && actor==g_jhen.actor_va && is_jhen_actor(actor) &&
        g_jhen.result==JHEN_RESULT_ACTIVE &&
        g_last_motion_gen==g_jhen.motion_gen && read16(actor+0x4B4u)==g_jhen.desired_motion;
    float position[3];
    if(owns)for(unsigned i=0;i<3;i++)position[i]=readf32(actor+0x40u+4u*i);
    call_prev_or_orig(cpu,50u);
    if(owns)write_bytes(actor+0x40u,position,sizeof position);
}
#include "jhen_bloom.h"

#include "jhen_actor_lights.h"

/* GU's real local-matrix caller runs final blend before world FK. Reuse
 * Dire's source2277B00 insertion point: offset actor+A4 only AFTER the
 * retained blend. Never modify actor40/record40 or integrate it as root.
 * Every local rebuild re-creates A0, so repeated rebuilds do not accumulate. */
static float jhen_sand_visual(uint32_t p);
static void hook_model_final_blend(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    bool owns = g_jhen_active && actor == g_jhen.actor_va && is_jhen_actor(actor) &&
        g_jhen.area == 1u &&
        g_jhen.result == JHEN_RESULT_ACTIVE &&
        g_jhen.source_visual_motion_gen == g_jhen.motion_gen &&
        read16(actor + 0x4B4u) == g_jhen.desired_motion &&
        g_last_motion_gen == g_jhen.motion_gen;
    call_prev_or_orig(cpu, 37u);
    float sand_visual=jhen_sand_visual(actor);
    if (sand_visual!=0.f) writef32(actor+0xA4u,readf32(actor+0xA4u)+sand_visual);
    if (owns) {
        /* Source 0x025AD3CC: actor_scale / em025 metadata+8 (0x102185F8+8 = 1.0f, NOT em020 0x10215A0C+8 = 2.0f).
         * actor+0x60 has already been produced by the common pose stage. */
        float factor = readf32(actor + 0x60u);
        writef32(actor + 0xA4u, fmaf(g_jhen.breach_visual_height,
                                  factor, readf32(actor + 0xA4u)));
    }
}

/* Bypass GU's outer EMC interpreter (0x82DDC) unconditionally for Jhen (0x0A0D) across
 * spawn, combat, transition, death, and ship failure so slot 37 em013_00_cmdtbl is never
 * executed on any production path; all action selection comes from Jhen's 3U EMC VM. */
static void hook_uenemy_ai_think(Cpu *cpu) {
    if (is_jhen_host_candidate(cpu->r[0])) {
        cpu->r[0] = 0u;
        return;
    }
    call_prev_or_orig(cpu, 18u);
}

static void hook_uenemy_floor_snap(Cpu *cpu) {
    if (is_jhen_host_candidate(cpu->r[0])) { cpu->r[0] = 0u; return; }
    call_prev_or_orig(cpu, 19u);
}

static void hook_uenemy_slope_snap(Cpu *cpu) {
    if (is_jhen_host_candidate(cpu->r[0])) { cpu->r[0] = 0u; return; }
    call_prev_or_orig(cpu, 20u);
}

#include "jhen_facilities.h"
/*21: the production caller writes rec3AE; r1 is not an argument. */
static void hook_facility_event(Cpu *cpu) {
    uint32_t a=cpu->r[0];
    if(is_jhen_actor(a) && g_jhen_active) {
        uint32_t rec=read32(a+0x1428u);
        if(g_facility.damage_scope) {
            /* Native97DDC reached its final9A828 consumer. This includes
             * the valid zero-damage gong, but excludes its early rejects.
             * If a facility delivered the killing blow in Stage 2 (HP==0),
             * let native 0x9A828 complete GU's slay transition & quest clear! */
            g_facility.damage_consumed=true;
            if(g_jhen.area==2u && rec>=0x10000u &&
               (read32(rec+0x370u)==0u || read8(rec+0x5D02u)!=0u)) {
                call_prev_or_orig(cpu,21u);
                return;
            }
            cpu->r[0]=0;return;
        }
        unsigned code=read16(rec+0x3AEu);
        if(code==23u || code==32u) {jhen_trigger_binder(&g_jhen);return;}
        if(code==24u || code==34u) {jhen_trigger_dragonator(&g_jhen);return;}
        /* shell017 type3 is identified by the incoming raw class35 in97DDC. */
    }
    call_prev_or_orig(cpu,21u);
}

/* 22: uEnemy::applyPartsState (0x072D34) */
static void hook_apply_parts(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    if (is_jhen_actor(actor) && g_jhen_active) {
        /* r1 indexes the host mesh table, never a damage event. */
        publish_jhen_parts(actor, read32(actor + 0x1428u));
        return;
    }
    call_prev_or_orig(cpu, 22u);
}

/* 23: uEnemy::syncModelVisibility (0x0723D4) */
static void hook_sync_visibility(Cpu *cpu) {
    uint32_t actor = cpu->r[0];
    call_prev_or_orig(cpu, 23u);
    if (is_jhen_actor(actor) && g_jhen_active) {
        publish_jhen_parts(actor, read32(actor + 0x1428u));
    }
}

/* 24: Public shell destructor (0x43B488) */
static void hook_shell_common_dtor(Cpu *cpu) {
    uint32_t shell = cpu->r[0];
    if (g_jhen_active && g_jhen.last_shell.active) {
        g_jhen.last_shell.active = false;
    }
    call_prev_or_orig(cpu, 24u);
    jhen_facility_destroyed(shell);
}

/* 26: native base camera lifecycle. Source227FAA8 performs collision and
 * ground correction at the final follow boundary below. Do not move its eye
 * afterwards using an invented siege zoom/lift or a world-height clamp. */
static void hook_ucamera_update(Cpu *cpu) {
    uint32_t camera = cpu->r[0];
    call_prev_or_orig(cpu, 26u);
    jhen_facility_camera_tick(cpu,camera);
}

/* 39: ordinary player follow entry. Preserve its scope across native calls. */
static void hook_cabin_follow(Cpu *cpu) {
    uint32_t camera=cpu->r[0], prev=g_cabin_scope, prev_player=g_cabin_player;
    uint32_t mgr=read32(MAIN+0x184D750u);
    uint32_t player=camera>=0x10000u ? read32(camera+0x85Cu) : 0u;
    bool eligible=is_jhen_quest() && mgr && read32(mgr+0x54u)==camera &&
        player>=0x10000u && read8(player+0x1054u)==0u && !read8(camera+0x9B8u);
    float xyz[3]={0.f,0.f,0.f};
    if (eligible) for(unsigned i=0;i<3;i++) xyz[i]=readf32(player+0x40u+4*i);
    eligible=eligible && jhen_cabin_contains(xyz);
    if (!eligible || camera!=g_cabin_last_camera || player!=g_cabin_last_player)
        g_cabin_camera.active=false;
    if (eligible) { g_cabin_last_camera=camera;g_cabin_last_player=player; }
    g_cabin_scope=eligible ? camera : 0u;g_cabin_player=player;
    call_prev_or_orig(cpu,39u);
    g_cabin_scope=prev;g_cabin_player=prev_player;
}

/* JP96 227FAA8 ground camera: 2131654/2131218 selects at eyeY+50,
 * then keeps eye at floor+parameter20 (80), only within 1000 of floor.
 * This storage is independent of the asynchronous rescue motion request. */
static uint32_t g_jhen_camera_scratch;
static void jhen_sand_apply_camera(uint32_t camera, uint32_t player, float floor);
static void jhen_camera_ground(Cpu *cpu,uint32_t camera) {
    uint32_t manager=read32(MAIN+0x184D750u);
    if (!is_jhen_quest() || !manager || read32(manager+0x54u)!=camera ||
        read8(camera+0x9B8u)) return;
    uint32_t player=read32(camera+0x85Cu);
    if (player<0x10000u || read8(player+0x1054u)!=1u) return;
    uint32_t world=read32(MAIN+0x21270E0u),result=0;
    if (!world) return;
    if (!g_jhen_camera_scratch) g_jhen_camera_scratch=alloc_guest(256u);
    if (!g_jhen_camera_scratch) return;
    uint32_t point=g_jhen_camera_scratch,out=point+16u,contact=point+32u;
    float eye_y=readf32(camera+0x44u);
    float reference[4]={readf32(camera+0x40u),eye_y+50.f,readf32(camera+0x48u),0.f};
    write_bytes(point,reference,sizeof(reference));
    if (!guest_invoke4(cpu,0x181EF0u,world,contact,0,0,&result)) return;
    /* Flag2 suppresses GU's extra100: the source reference already has50. */
    uint32_t args[]={world,point,point,1u,out,contact,0u,0u,2u};
    if (!guest_call(cpu,0x1819B8u,args,9u,NULL,0u,&result) || result!=1u) return;
    float floor=readf32(out);
    if (isfinite(floor) && eye_y<floor+80.f && floor-eye_y<1000.f)
        writef32(camera+0x44u,floor+80.f);
    jhen_sand_apply_camera(camera, player, floor);
}

/* 40: GU virtual+58, retained scene collision consumes the authored pose. */
static void hook_cabin_collision(Cpu *cpu) {
    uint32_t camera=cpu->r[0];
    // Main owns 26E64. Its tail call passes the camera's own eye/target.
    // The other 26934 callers supply independent buffers.
    if (!is_jhen_quest() || cpu->r[2]!=camera+0x40 || cpu->r[3]!=camera+0x60) {
        call_prev_or_orig(cpu,40u);
        return;
    }
    bool in_cabin = (camera && camera==g_cabin_scope);
    float eye[3]={0.f,0.f,0.f},target[3]={0.f,0.f,0.f};
    if (in_cabin) {
        float xyz[3];
        for(unsigned i=0;i<3;i++)xyz[i]=readf32(g_cabin_player+0x40u+4*i);
        jhen_cabin_pose(&g_cabin_camera,xyz,eye,target);
        write_bytes(camera+0x40u,eye,12u);write_bytes(camera+0x60u,target,12u);
        uint16_t pitch=(uint16_t)(int)(jhen_cabin_pitch*(65536.f/360.f)+.5f);
        uint16_t yaw=(uint16_t)(int)(jhen_cabin_yaw*(65536.f/360.f)+.5f);
        for(unsigned i=0;i<3;i++) {write32(camera+0x9D8u+8*i,pitch);write32(camera+0x9DCu+8*i,yaw);}
    }
    call_prev_or_orig(cpu,40u);
    /* 3U m06a00-a-cam is an open box without stairwell ceiling; GU 0x026E64
     * collides against w00 stairwell beams and zooms right into the hunter's
     * back while climbing the cabin stairs. Keep the clamped scm006 eye. */
    if (in_cabin) {
        write_bytes(camera+0x40u,eye,12u);
    }
    jhen_camera_ground(cpu,camera);
}

/* 27: Event camera consumer (0x0149C0) */
static void hook_cam_apply(Cpu *cpu) {
    if(jhen_facility_camera_record_owned() && !g_facility_camera.applying &&
       read32(g_facility_camera.camera+0x490u+0x39Cu)==g_facility_camera.level &&
       cpu->r[0]==g_facility_camera.camera+0x490u && cpu->r[1]==g_facility_camera.camera) {
        cpu->r[0]=0;return;
    }
    call_prev_or_orig(cpu, 27u);
}

/* 28: Event camera reset (0x01E954) */
static void hook_cam_event_reset(Cpu *cpu) {
    if(cpu->r[0]==g_facility_camera.camera)jhen_facility_camera_release(cpu);
    call_prev_or_orig(cpu, 28u);
}

/* 29: uPlayer::update (0x29B8E8) */
static JhenBackRider *jhen_back_rider(uint32_t player, bool create) {
    JhenBackRider *empty = NULL;
    uint32_t character = read32(player + 0x13C4u);
    for (unsigned i=0;i<4;i++) {
        JhenBackRider *r=&g_back_riders[i];
        if (r->player == player) {
            if (r->character != character) {
                memset(r,0,sizeof(*r)); r->player=player; r->character=character;
            }
            return r;
        }
        if (!r->player) empty=r;
        else if (!r->supported && !r->ground_cache_owned && !empty) empty=r;
    }
    if (!create || !empty) return NULL;
    memset(empty,0,sizeof(*empty)); empty->player=player; empty->character=character;
    return empty;
}

/* Same bone-ID lookup as GU C1628, including the live remap table. Missing
 * bones must not fall back to the actor root for a standable surface. */
static bool jhen_back_matrix(unsigned bone, float out[16]) {
    uint32_t actor=g_jhen.actor_va, map=read32(actor+0x498u), joints=read32(actor+0x494u);
    if (map<0x10000u || joints<0x10000u || bone>=255) return false;
    unsigned ordinal=read8(map+bone);
    if (ordinal==255 || ordinal>=read32(actor+0x490u)) return false;
    memcpy(out, (const void *)(uintptr_t)(GB + joints + 160u*ordinal + 16u), 64u);
    for (unsigned i=0;i<16;i++) if (!isfinite(out[i])) return false;
    return true;
}

typedef struct JhenBackBoneCache {
    bool valid;
    uint32_t actor;
    unsigned clip;
    float frame, sampled, root_pos[3];
    uint8_t slot_by_bone[256]; /* 0 = uncached, 1..32 = 1-based index, 255 = missing */
    uint8_t count;
    float mats[32][16];
} JhenBackBoneCache;
static JhenBackBoneCache g_back_bcache;

static bool jhen_back_matrix_cached(unsigned bone, float out[16]) {
    if (bone >= 255u) return false;
    if (g_back_bcache.valid) {
        uint8_t s = g_back_bcache.slot_by_bone[bone];
        if (s == 255u) return false;
        if (s >= 1u && s <= 32u) {
            memcpy(out, g_back_bcache.mats[s - 1u], 64u);
            return true;
        }
        if (g_back_bcache.count < 32u) {
            if (!jhen_back_matrix(bone, g_back_bcache.mats[g_back_bcache.count])) {
                g_back_bcache.slot_by_bone[bone] = 255u;
                return false;
            }
            uint8_t idx = ++g_back_bcache.count;
            g_back_bcache.slot_by_bone[bone] = idx;
            memcpy(out, g_back_bcache.mats[idx - 1u], 64u);
            return true;
        }
    }
    return jhen_back_matrix(bone, out);
}

static bool jhen_back_eligible(uint32_t player) {
    return is_jhen_quest() && g_jhen_active && g_jhen_native_inited &&
        read32(g_jhen.actor_va+0xF04u) &&
        read16(g_jhen.actor_va+0x4B4u)!=0xFFFFu &&
        read8(player+0x1054u)==g_jhen.area;
}

typedef struct JhenBackQueryCache {
    bool valid;
    bool hit;
    uint32_t player;
    uint32_t actor;
    unsigned clip;
    float frame;
    float sampled;
    float actor_pos[3];
    float player_pos[3];
    bool already_on_back;
    float height;
    unsigned bone;
    float matrix[16];
} JhenBackQueryCache;
static JhenBackQueryCache g_back_qcache;
static void jhen_back_qcache_invalidate(void) { g_back_qcache.valid = false; g_back_bcache.valid = false; }

static bool jhen_back_ray_set(const JhenBackSet *set, const float origin[3], float distance,
                              float min_ny, float *height, unsigned *bone, float matrix[16]) {
    bool hit = false;
    unsigned last_bone = UINT32_MAX;
    float m[16];
    for (unsigned i = 0; i < set->count; i++) {
        const JhenBackPolygon *p = &set->p[i];
        if (last_bone != p->bone) {
            if (!jhen_back_matrix_cached(p->bone, m)) continue;
            last_bone = p->bone;
        }
        float v[6][3];
        for (unsigned j = 0; j < p->count; j++) jhen_back_transform(m, p->v[j], v[j]);
        for (unsigned j = 0; j + 2 < p->count; j++) {
            float y;
            if (jhen_back_triangle_slope(v[j], v[j + 1], v[j + 2], origin, distance, min_ny, &y) &&
                (!hit || y > *height)) {
                hit = true;
                *height = y;
                *bone = p->bone;
                memcpy(matrix, m, 64);
            }
        }
    }
    return hit;
}

static bool jhen_back_query_at(uint32_t player, float px, float py, float pz,
                               float up_override, float dist_override, bool use_qcache,
                               float *height, unsigned *bone, float matrix[16]) {
    if (!jhen_back_eligible(player)) return false;
    float root_m[16];
    float rx = g_jhen.pos[0], ry = g_jhen.pos[1], rz = g_jhen.pos[2];
    if (jhen_back_matrix(1u, root_m)) {
        rx = root_m[12]; ry = root_m[13]; rz = root_m[14];
    }
    /* Fast XZ bounding reject against live bone-1 world pos (12000u covers 1x & 2x scale safely) */
    if (fabsf(px - rx) > 12000.f || fabsf(pz - rz) > 12000.f) return false;
    unsigned clip = read16(g_jhen.actor_va + 0x4B4u);
    float frame = readf32(g_jhen.actor_va + 0x4FCu), sampled = readf32(g_jhen.actor_va + 0x500u);
    JhenBackRider *cur_rider = jhen_back_rider(player, false);
    bool already_on_back = cur_rider && cur_rider->supported;
    /* Deduplicate repeated queries within the exact same player/live-bone pose (e.g. 0x2E8B04 -> 0x18192C) */
    if (use_qcache && g_back_qcache.valid && g_back_qcache.player == player && g_back_qcache.actor == g_jhen.actor_va &&
        g_back_qcache.clip == clip && g_back_qcache.frame == frame && g_back_qcache.sampled == sampled &&
        g_back_qcache.already_on_back == already_on_back &&
        g_back_qcache.player_pos[0] == px && g_back_qcache.player_pos[1] == py && g_back_qcache.player_pos[2] == pz &&
        g_back_qcache.actor_pos[0] == rx && g_back_qcache.actor_pos[1] == ry &&
        g_back_qcache.actor_pos[2] == rz) {
        if (g_back_qcache.hit) {
            *height = g_back_qcache.height;
            *bone = g_back_qcache.bone;
            memcpy(matrix, g_back_qcache.matrix, 64);
        }
        return g_back_qcache.hit;
    }

    if (!g_back_bcache.valid || g_back_bcache.actor != g_jhen.actor_va ||
        g_back_bcache.clip != clip || g_back_bcache.frame != frame || g_back_bcache.sampled != sampled ||
        g_back_bcache.root_pos[0] != rx || g_back_bcache.root_pos[1] != ry || g_back_bcache.root_pos[2] != rz) {
        g_back_bcache.valid = true;
        g_back_bcache.actor = g_jhen.actor_va;
        g_back_bcache.clip = clip;
        g_back_bcache.frame = frame;
        g_back_bcache.sampled = sampled;
        g_back_bcache.root_pos[0] = rx; g_back_bcache.root_pos[1] = ry; g_back_bcache.root_pos[2] = rz;
        memset(g_back_bcache.slot_by_bone, 0, sizeof(g_back_bcache.slot_by_bone));
        g_back_bcache.count = 0u;
    }

    const JhenBackSet *set = &jhen_back_sets[jhen_back_set(g_jhen.area, clip, frame, sampled, g_jhen.vis_mask_976)];
    bool hit = false;
    if (set->count > 0u) {
        float factor = readf32(g_jhen.actor_va + 0x1Cu) * 0.5f;
        float up = (up_override > 0.f) ? up_override : (factor < 1.f ? 60.f : 60.f * factor);
        float distance = (dist_override < 0.f) ? dist_override : (factor < 1.f ? -120.f : -60.f - up);
        float min_ny = 0.65f;
        if (already_on_back) {
            if (up_override <= 0.f && up < 120.f) up = 120.f;
            if (dist_override >= 0.f) distance = -320.f;
            min_ny = 0.45f;
        }
        float origin[3] = {px, py + up, pz};
        hit = jhen_back_ray_set(set, origin, distance, min_ny, height, bone, matrix);
        /* While already grounded on Jhen's back, bridge dorsal polygon seams (28u -> 48u rings)
         * so fast R-sprinting across curved spine segments never drops to sand Y=0 and triggers
         * GU's sprint ledge-jump! */
        if (!hit && already_on_back && read8(player + 0x2505u) != 2u) {
            static const float seam_off[8][2] = {
                {28.f, 0.f}, {-28.f, 0.f}, {0.f, 28.f}, {0.f, -28.f},
                {48.f, 0.f}, {-48.f, 0.f}, {0.f, 48.f}, {0.f, -48.f}
            };
            for (unsigned k = 0u; k < 8u && !hit; k++) {
                float sorig[3] = {px + seam_off[k][0], py + up, pz + seam_off[k][1]};
                hit = jhen_back_ray_set(set, sorig, distance, min_ny, height, bone, matrix);
            }
        }
    }
    if (use_qcache) {
        g_back_qcache.valid = true;
        g_back_qcache.hit = hit;
        g_back_qcache.player = player;
        g_back_qcache.actor = g_jhen.actor_va;
        g_back_qcache.clip = clip;
        g_back_qcache.frame = frame;
        g_back_qcache.sampled = sampled;
        g_back_qcache.already_on_back = already_on_back;
        g_back_qcache.player_pos[0] = px; g_back_qcache.player_pos[1] = py; g_back_qcache.player_pos[2] = pz;
        g_back_qcache.actor_pos[0] = rx; g_back_qcache.actor_pos[1] = ry; g_back_qcache.actor_pos[2] = rz;
        if (hit) {
            g_back_qcache.height = *height;
            g_back_qcache.bone = *bone;
            memcpy(g_back_qcache.matrix, matrix, 64);
        }
    }
    return hit;
}

static bool jhen_back_query(uint32_t player, float *height, unsigned *bone, float matrix[16]) {
    if (!jhen_back_eligible(player)) return false;
    float px = readf32(player + 0x40u), py = readf32(player + 0x44u), pz = readf32(player + 0x48u);
    return jhen_back_query_at(player, px, py, pz, 0.f, 0.f, true, height, bone, matrix);
}

static bool jhen_back_is_player(uint32_t actor) {
    if (actor < 0x10000u) return false;
    uint32_t manager = read32(MAIN + 0x1885B58u);
    if (manager >= 0x10000u) {
        for (unsigned i = 0u; i < 4u; i++) {
            if (read32(manager + 0x1Cu + 4u * i) == actor) return true;
        }
    }
    for (unsigned i = 0u; i < 4u; i++) {
        if (g_back_riders[i].player == actor) return true;
    }
    return false;
}

static void jhen_back_apply_override(Cpu *cpu, uint32_t player, uint32_t out_height,
                                     uint32_t out_contact, bool allow_downhill_snap) {
    if (!player || !out_height) return;
    JhenBackRider *prev_r = jhen_back_rider(player, false);
    bool was_supported = prev_r && prev_r->supported;
    float height = 0.f, matrix[16];
    unsigned bone = 0u;
    bool hit = jhen_back_query(player, &height, &bone, matrix);
    JhenBackRider *r = jhen_back_rider(player, hit);
    if (hit && r && (cpu->r[0] != 1u || height >= readf32(out_height))) {
        writef32(out_height, height);
        /* GU sub_2E846C:79 triggers ledge-jump (sub_602A01D8, especially when R-sprinting
         * via sub_282F58(0x1800000000)) whenever player_y - floor > 30.0!
         * When running/sprinting downhill on Jhen's curved spine, snap player_y directly to the
         * continuous back polygon so neither sub_2E846C nor next-frame jhen_back_carry drops support. */
        if (allow_downhill_snap && was_supported && read8(player + 0x2505u) != 2u) {
            float py = readf32(player + 0x44u);
            float drop = py - height;
            if (drop > 16.0f && drop <= 220.0f) {
                writef32(player + 0x44u, height);
            }
        }
        /* Clear sand surface (1) and stage hazard flag (+3) from any lower
         * stage hit beneath Jhen's back so the hunter stands on solid rock. */
        if (out_contact >= 0x10000u) {
            write8(out_contact, 0u);
            write8(out_contact + 3u, 0u);
        }
        cpu->r[0] = 1u;
        r->supported = true;
        r->actor = g_jhen.actor_va;
        r->bone = bone;
        r->height = height;
        r->ground_cache_owned = true;
        memcpy(r->matrix, matrix, 64u);
    } else if (r) {
        r->supported = false;
    }
}

/* 38: GU placement (2AD6FC) and airborne landing (2A84D8)
 * call this consumer. Their native collision acceptance, landing virtuals,
 * action transitions and pose synchronization remain in control. */
static void hook_player_ground_query(Cpu *cpu) {
    uint32_t player = cpu->r[0], out = cpu->r[1], contact = cpu->r[2];
    JhenBackRider *r = jhen_back_rider(player, false);
    /* The native positional cache has no moving-bone identity. A previous
     * monster height must never become a static floor when its table closes. */
    if (r && r->ground_cache_owned) {
        write8(player + 0x2ED0u, 0u);
    }
    call_prev_or_orig(cpu, 38u);
    if (r && cpu->r[0] == 1u) r->ground_cache_owned = false;
    jhen_back_apply_override(cpu, player, out, contact, false);
}

/* 60: GU jump / ledge-drop / aerial-landing ground query (0x2E8C24, 16 callers).
 * Without this hook, jumping onto Jhen's back pins Y via 0x2E8B04 while 0x2E8C24
 * still sees sand at Y=0 and refuses to exit the airborne jump state. */
static void hook_player_ground_query_2(Cpu *cpu) {
    uint32_t player = cpu->r[0], out = cpu->r[1];
    JhenBackRider *r = jhen_back_rider(player, false);
    if (r && r->ground_cache_owned) {
        write8(player + 0x2ED0u, 0u);
    }
    call_prev_or_orig(cpu, 60u);
    if (r && cpu->r[0] == 1u) r->ground_cache_owned = false;
    jhen_back_apply_override(cpu, player, out, 0u, false);
}

/* 61: Shared GU stage ground query (0x18192C) called by 0x2E846C (every-frame
 * floor height/fall check), 0x2E8B04, and 0x2E8C24. Keeps 0x2E846C from
 * overwriting player+0x10F0 with sand Y=0 and forcing airborne/fall every frame. */
static bool jhen_sand_owned(uint32_t p);
static void hook_stage_ground_actor(Cpu *cpu) {
    uint32_t actor = cpu->r[1];
    uint32_t sp = cpu->r[13];
    uint32_t out_height = (sp >= 0x10000u) ? read32(sp + 4u) : 0u;
    uint32_t out_contact = (sp >= 0x10000u) ? read32(sp + 8u) : 0u;
    /* Replaced #45 (0x2E8474) so 0x2E846C stays native and never bypasses EG01 @ 0x18192C:
     * while private sand rescue owns this hunter, report current Y as exact floor so 0x2E846C
     * preserves sinking/pulling Y without snapping to Y=0 or triggering fall transitions. */
    if (is_jhen_quest() && jhen_sand_owned(actor) && out_height >= 0x10000u) {
        writef32(out_height, readf32(actor + 0x44u));
        if (out_contact >= 0x10000u) {
            static const uint32_t default_contact[12] = {
                0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x3F800000u, 0u, 0u
            };
            write_bytes(out_contact, default_contact, sizeof(default_contact));
        }
        cpu->r[0] = 1u;
        return;
    }
    /* Fast path when hunter is already standing on Jhen's back well clear of the
     * Dragonship hull (|X| > 780, where the stage below is only flat Y=0 sand):
     * resolve directly from Jhen's cached dorsal polygons and skip the expensive
     * ARM-interpreted 0x1819B8 stage BVH raycast (eliminates on-back FPS drops!). */
    if (g_jhen_active && is_jhen_quest() && jhen_back_is_player(actor) && out_height >= 0x10000u) {
        JhenBackRider *r = jhen_back_rider(actor, false);
        if (r && r->supported && fabsf(readf32(actor + 0x40u)) > 780.0f) {
            float height = 0.f, matrix[16];
            unsigned bone = 0u;
            if (jhen_back_query(actor, &height, &bone, matrix) && height > 120.0f) {
                if (out_contact >= 0x10000u) {
                    /* Match GU sub_60181EF0 default contact layout (28B zero + up normal at +32) */
                    static const uint32_t default_contact[12] = {
                        0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x3F800000u, 0u, 0u
                    };
                    write_bytes(out_contact, default_contact, sizeof(default_contact));
                }
                cpu->r[0] = 0u;
                jhen_back_apply_override(cpu, actor, out_height, out_contact, true);
                return;
            }
        }
    }
    call_prev_or_orig(cpu, 61u);
    if (g_jhen_active && is_jhen_quest() && jhen_back_is_player(actor)) {
        jhen_back_apply_override(cpu, actor, out_height, out_contact, true);
    }
}

/* 71: GU point/lookahead stage ground raycast (0x1813BC), called by 0x2A81DC
 * (60u forward R-sprint cliff/ledge lookahead used by 0x2A8384/0x2A83FC/0x2A8458 -> 0x2E9D54)
 * and 0x29FEBC (aerial landing). Without this hook, 0x2A81DC hits the sand sea at Y=0 every
 * frame while sprinting on Jhen's back, tricking GU into launching continuous sprint cliff-jumps! */
static void hook_stage_ground_point(Cpu *cpu) {
    uint32_t actor = cpu->r[1];
    uint32_t pos_ptr = cpu->r[2];
    uint32_t sp = cpu->r[13];
    uint32_t out_hit_ptr = (sp >= 0x10000u) ? read32(sp + 4u) : 0u;
    uint32_t out_contact = (sp >= 0x10000u) ? read32(sp + 16u) : 0u;
    if (g_jhen_active && is_jhen_quest() && jhen_back_is_player(actor) && pos_ptr >= 0x10000u) {
        JhenBackRider *r = jhen_back_rider(actor, false);
        float qx = readf32(pos_ptr), qy = readf32(pos_ptr + 4u), qz = readf32(pos_ptr + 8u);
        if (r && r->supported && isfinite(qx) && isfinite(qy) && isfinite(qz) && fabsf(qx) > 780.0f) {
            float height = 0.f, matrix[16];
            unsigned bone = 0u;
            if (jhen_back_query_at(actor, qx, qy, qz, 60.f, -620.f, false, &height, &bone, matrix) &&
                height > 120.0f) {
                memcpy(cpu->simd, &height, 4u);
                if (out_hit_ptr >= 0x10000u) write8(out_hit_ptr, 1u);
                if (out_contact >= 0x10000u) {
                    static const uint32_t default_contact[12] = {
                        0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x3F800000u, 0u, 0u
                    };
                    write_bytes(out_contact, default_contact, sizeof(default_contact));
                }
                cpu->r[0] = 0u;
                return;
            }
        }
    }
    call_prev_or_orig(cpu, 71u);
    if (!g_jhen_active || !is_jhen_quest() || !jhen_back_is_player(actor) || pos_ptr < 0x10000u) return;
    float qx = readf32(pos_ptr), qy = readf32(pos_ptr + 4u), qz = readf32(pos_ptr + 8u);
    if (!isfinite(qx) || !isfinite(qy) || !isfinite(qz)) return;
    float height = 0.f, matrix[16];
    unsigned bone = 0u;
    /* 0x2A81DC passes qy = player.y + 300.0; span [qy - 560, qy + 60] so Jhen's back is always reached. */
    if (!jhen_back_query_at(actor, qx, qy, qz, 60.f, -620.f, false, &height, &bone, matrix)) return;
    uint8_t orig_hit = (out_hit_ptr >= 0x10000u) ? read8(out_hit_ptr) : 0u;
    float orig_s0 = 0.f;
    memcpy(&orig_s0, cpu->simd, 4u);
    if (!orig_hit || height >= orig_s0) {
        memcpy(cpu->simd, &height, 4u);
        if (out_hit_ptr >= 0x10000u) write8(out_hit_ptr, 1u);
        if (out_contact >= 0x10000u) {
            write8(out_contact, 0u);
            write8(out_contact + 3u, 0u);
        }
    }
}

static void jhen_back_carry(uint32_t player) {
    JhenBackRider *r=jhen_back_rider(player,false);
    if (!r) return;
    if (r->ground_cache_owned) write8(player + 0x2ED0u, 0u);
    if (!r->supported) return;
    float current[16], local[3], world[3];
    float point[3]={readf32(player+0x40u),readf32(player+0x44u),readf32(player+0x48u)};
    unsigned set=jhen_back_set(g_jhen.area,read16(g_jhen.actor_va+0x4B4u),
                               readf32(g_jhen.actor_va+0x4FCu),readf32(g_jhen.actor_va+0x500u),g_jhen.vis_mask_976);
    /* Query success precedes landing acceptance. GU's real consumer must
     * have snapped physical Y and committed its floor cache before carry. */
    /* Query success precedes landing acceptance: never carry an airborne hunter
     * whose physical Y has not matched native floor cache (+0x10F0 within 12u),
     * while allowing grounded R-sprint slope steps up to 36u from previous r->height. */
    float floor_cache = readf32(player + 0x10F0u);
    float height_tol = (read8(player + 0x2505u) != 2u && fabsf(point[1] - floor_cache) <= 12.0f) ? 36.0f : 12.0f;
    if (!jhen_back_eligible(player) || r->actor!=g_jhen.actor_va || !jhen_back_sets[set].count ||
        fabsf(point[1]-floor_cache)>12.0f ||
        fabsf(point[1]-r->height)>height_tol || fabsf(floor_cache-r->height)>height_tol ||
        !jhen_back_matrix(r->bone,current) || !jhen_back_local(r->matrix,point,local)) {
        r->supported=false; return;
    }
    jhen_back_transform(current,local,world);
    for (unsigned i=0;i<3;i++) {
        writef32(player+0x40u+4*i,world[i]);
        writef32(player+0x1000u+4*i,readf32(player+0x1000u+4*i)+world[i]-point[i]);
    }
    memcpy(r->matrix,current,64);
    r->height=world[1];
    writef32(player+0x10F0u,world[1]);
}

#include "jhen_sand_rescue.h"

/* 028AFD84 dispatches 6/34, 3E, 3D and 36 respectively (hex).
 * Only report the SDK controller's accepted clips, never proximity or height. */
static bool jhen_target_rescuing(uint32_t p) {
    bool owned=!g_sand.restoring && jhen_sand_owned(p);
    uint32_t state=owned ? (1u+g_sand.phase) | (g_sand_rope_resource?256u:0) | (g_sand_rope_model?512u:0) : 0;
    if(state!=g_facility.rope_state) {
        g_facility.rope_state=state;
        jhen_status(4,g_sand.phase,state,g_sand_rope_resource,g_sand_rope_model,0);
    }
    return owned &&
           (g_sand.phase==JHEN_SAND_SINK || g_sand.phase==JHEN_SAND_RESCUE ||
            g_sand.phase==JHEN_SAND_PULL || g_sand.phase==JHEN_SAND_CLIMB);
}

static void hook_uplayer_update(Cpu *cpu) {
    uint32_t player = cpu->r[0];
    jhen_sand_prepare(cpu, player);
    g_back_qcache.valid = false;
    jhen_back_carry(player);
    call_prev_or_orig(cpu, 29u);
    /* Folded from removed hook #30 (uPlayerQuest::lateMove): */
    jhen_service_showdown_transfer(cpu);
    if (!is_jhen_quest() || player < 0x10000u) return;
    if (read8(player + 0x1054u) != 1u) {
        g_hunter_on_back = false;
        return;
    }
    JhenBackRider *rider = jhen_back_rider(player, false);
    g_hunter_on_back = rider && rider->supported;
}

/* 53A984 calls virtual76 (local blend) then virtual80 (world FK).
 * The source late effect reads bone0 world after that handoff, not from
 * the earlier hunter logic update29B8E8. */
static void hook_jhen_model_world(Cpu *cpu) {
    uint32_t model=cpu->r[0];
    call_prev_or_orig(cpu,57u);
    if (g_sand.player && g_sand.player==model) jhen_rope_update(cpu);
}

/* 33, 34, 35: Real 3U m06 Stage-Split HUD Minimap */
static void hook_map_ui_update(Cpu *cpu) {
    uint32_t ui = cpu->r[0];
    bool ours = ui >= 0x10000u && is_jhen_quest();
    call_prev_or_orig(cpu, 33u);
    if (!ours) return;
    uint32_t group = read32(ui + 0x9Cu);
    uint32_t crop  = read32(ui + 0xA4u);
    uint32_t full  = read32(ui + 0xA8u);
    if (group == UINT32_MAX || crop == UINT32_MAX || full == UINT32_MAX) return;
    uint32_t dummy = 0u;
    guest_invoke4(cpu, RVA_GUI_VISIBLE, ui, group, crop, 0u, &dummy);
    guest_invoke4(cpu, RVA_GUI_VISIBLE, ui, group, full, 1u, &dummy);

    if (g_cam_scratch_guest >= 0x10000u) {
        uint8_t cur_area = query_current_stage_area(cpu);
        bool is_showdown = (cur_area == 2u) || (g_jhen_active && g_jhen.area == 2u);
        float rect[4] = {
            is_showdown ? 256.0f : 0.0f,
            0.0f,
            is_showdown ? 512.0f : 256.0f,
            256.0f,
        };
        uint32_t rect_va = g_cam_scratch_guest + 64u;
        write_bytes(rect_va, rect, sizeof(rect));
        guest_invoke4(cpu, RVA_GUI_TEX_RECT, ui, group, full, rect_va, &dummy);
    }
}

static void project_jhen_minimap_xy(Cpu *cpu, bool whole, uint32_t hook_idx) {
    uint32_t ui  = cpu->r[0];
    uint32_t in  = cpu->r[1];
    uint32_t out = cpu->r[2];
    uint32_t area = whole ? cpu->r[3] : (ui >= 0x10000u ? read32(ui + 0x98u) : 99u);
    bool ours = ui >= 0x10000u && in >= 0x10000u && out >= 0x10000u &&
                area < 3u && is_jhen_quest();
    float xyz[3] = {0.0f, 0.0f, 0.0f};
    if (ours) {
        xyz[0] = readf32(in + 0u);
        xyz[1] = readf32(in + 4u);
        xyz[2] = readf32(in + 8u);
    }
    call_prev_or_orig(cpu, hook_idx);
    if (!ours || !isfinite(xyz[0]) || !isfinite(xyz[2])) return;

    const float *a = jhen_map_areas[area];
    float xy[2];
    if (whole) {
        xy[0] = (xyz[0] + a[0] - jhen_map_bounds[2]) * 256.0f / jhen_map_bounds[0] - 128.0f;
        xy[1] = (xyz[2] + a[1] - jhen_map_bounds[3]) * 256.0f / jhen_map_bounds[1] - 128.0f;
    } else {
        const float *v = jhen_map_area_views[area];
        xy[0] = (xyz[0] + a[0] - v[0]) * 256.0f / v[2] - 128.0f;
        xy[1] = (xyz[2] + a[1] - v[1]) * 256.0f / v[3] - 128.0f;
    }
    write_bytes(out, xy, sizeof(xy));
}

static void hook_map_area_icons(Cpu *cpu)  { project_jhen_minimap_xy(cpu, false, 34u); }
static void hook_map_whole_icons(Cpu *cpu) { project_jhen_minimap_xy(cpu, true,  35u); }

/* 36: MSS Command Evaluator (0x4D74F8) -> Exact Dire-Miralis MSS isolation (blocks Fatalis VIB13 3.17s rumble!) */
static void hook_mss_command(Cpu *cpu) {
    uint32_t slot = cpu->r[0];
    uint32_t comp = cpu->r[1];
    uint32_t cmd  = cpu->r[2];
    if (!comp || !cmd || read8(cmd + 1u) != 1u || slot > 4u) {
        call_prev_or_orig(cpu, 36u);
        return;
    }
    uint32_t owner = read32(comp + 356u);
    if (!is_jhen_host_candidate(owner)) {
        call_prev_or_orig(cpu, 36u);
        return;
    }
    /* Isolate Jhen Mohran 100% from donor Fatalis SRQR / VIB13 rumbles / species offsets! */
    if (!is_jhen_actor(owner) || !g_jhen_active) {
        cpu->r[0] = 0u;
        return;
    }
    uint32_t channel = read32(comp + 48u + 4u * slot);
    if (channel > 4u) { cpu->r[0] = 0u; return; }
    uint32_t sel = read32(comp + 336u + 4u * channel);
    uint32_t res = sel ? read32(sel + 100u) : 0u;
    if (!res || read8(res + 11u) != 1u) { cpu->r[0] = 0u; return; }

    uint32_t op = read8(cmd);
    uint32_t argc = read8(cmd + 2u);
    uint32_t p = cmd + 4u * argc + 4u;

    if (op == 0x40u) {
        uint32_t query = read32(p), cond = read32(p + 4u), skip = read32(p + 8u);
        /* JP96 020C6230 -> 024B9218 -> 025D22C4 / 025D22D0.
         * The two queries in em025.mss are demo active / demo inactive. */
        bool demo = intro_cam_still_owned();
        uint32_t val = query == 1u ? demo : query == 2u && !demo;
        bool do_skip = (val == 0u) ? (cond == 1u) : (cond == 0u);
        if (do_skip) {
            write32(comp + 360u, 0u);
            write32(comp + 364u, skip);
            write32(comp + 12u, read32(comp + 12u) | 8u);
        }
        cpu->r[0] = val;
        return;
    }

    int sound_id = -1;
    uint32_t bone = 0xFFFFu;
    unsigned mode = 0u;
    if (op == 0x5Cu || op == 0x62u) {
        sound_id = (int16_t)read16(p);
        bone = read16(p + 4u);
    } else if (op == 0x5Eu) {
        int16_t id0 = (int16_t)read16(p), id_alt = (int16_t)read16(p + 8u);
        bone = read16(p + 2u);
        mode = read16(p + 4u);
        uint32_t rand_en = read8(p + 6u);
        int8_t p0 = (int8_t)read8(p + 7u), p1 = (int8_t)read8(p + 10u);
        if (rand_en != 1u) {
            sound_id = id0;
        } else {
            uint32_t rval = 0u, rng_arg = MAIN + 0x191EBB8u;
            if (guest_call(cpu, RVA_RNG_NEXT, &rng_arg, 1u, NULL, 0u, &rval)) {
                int roll = (int)(rval & 7u);
                if (roll < (int)p0) sound_id = id0;
                else if (roll < (int)p0 + (int)p1) sound_id = id_alt;
            }
        }
    } else if (op == 0x60u || op == 0x63u) {
        sound_id = (int16_t)read16(p);
        bone = read16(p + 2u);
        mode = op == 0x60u ? 2u : read16(p + 4u);
    }

    if (sound_id >= 0) {
        /* JP96 020C635C/020C65E8, GU 4F1974. Queue monster class
         * 8 directly, bypassing Fatalis' request-ID remapping. Mode
         * 2 follows the bone throughout playback. Mode 0 snapshots it. */
        if (mode == 2u && bone < 255u && poll_jhen_audio_srqr(cpu)) {
            uint32_t mgr = read32(MAIN + 0x1896F5Cu), res0;
            uint32_t args[] = {mgr, 8u, g_audio_resource, (uint32_t)sound_id, owner, owner, bone};
            if (mgr && guest_call(cpu, 0x4EEA18u, args, 7u, NULL, 0u, &res0)) {
                cpu->r[0] = 0u;
                return;
            }
        }
        float pos[3];
        if (bone == 0xFFFFu || !query_jhen_bone_pos(cpu, owner, bone, pos)) {
            pos[0] = g_jhen.pos[0];
            pos[1] = g_jhen.pos[1];
            pos[2] = g_jhen.pos[2];
        }
        play_jhen_world_sound(cpu, owner, (uint32_t)sound_id, pos);
    }
    cpu->r[0] = 0u;
}

#include "jhen_fx.h"
#include "jhen_shells.h"
#include "jhen_boarding_and_mining.h"

static bool ensure_guest_allocations(void) {
    if (!g_ship_strings) {
        g_ship_strings = alloc_guest(160u);
        if (!g_ship_strings) return false;
    }
    if (!g_showdown_notice_guest) {
        static const char notice[] = "即将进入决战场地。";
        g_showdown_notice_guest=alloc_guest((uint32_t)sizeof(notice));
        if (!g_showdown_notice_guest) return false;
        write_bytes(g_showdown_notice_guest,notice,sizeof(notice));
    }
    if (!g_map_name_guest) {
        static const char map_utf8[] = "\xe5\xa4\xa7\xe6\xb2\x99\xe6\xbc\xa0";
        g_map_name_guest = alloc_guest((uint32_t)sizeof(map_utf8));
        if (!g_map_name_guest) return false;
        write_bytes(g_map_name_guest, map_utf8, sizeof(map_utf8));
    }
    if (!g_monster_name_guest) {
        static const char mon_utf8[] = "\xe5\xb3\xaf\xe5\xb1\xb1\xe9\xbe\x99";
        g_monster_name_guest = alloc_guest((uint32_t)sizeof(mon_utf8));
        if (!g_monster_name_guest) return false;
        write_bytes(g_monster_name_guest, mon_utf8, sizeof(mon_utf8));
    }
    if (!g_cam_scratch_guest) {
        g_cam_scratch_guest = alloc_guest(512u);
        if (!g_cam_scratch_guest) return false;
    }
    return true;
}


static void hook_quest_name_text(Cpu *cpu) {
    /* Native type1 HUD: 5B3FC4 -> 55BAC0(2,2,index) -> B84114.
     * This path passes the index straight to lookup, without a format-table
     * subscript. Keep the private marker out of cross-generation message IDs. */
    if (g_ship_strings && (cpu->r[1] == SHIP_NOTICE_MARKER || cpu->r[1] == SHIP_INFO_MARKER)) {
        cpu->r[0] = g_ship_strings + (cpu->r[1] == SHIP_INFO_MARKER ? 80u : 0u);
        return;
    }
    if (cpu->r[1] == BINDER_WAIT_MARKER || cpu->r[1] == BINDER_READY_MARKER) {
        static const char wait[] = "拘束弹正在冷却。";
        static const char ready[] = "拘束弹可以再次使用了。";
        cpu->r[0]=(uint32_t)(uintptr_t)(cpu->r[1]==BINDER_WAIT_MARKER ? wait : ready);
        return;
    }
    if (cpu->r[1] == SHOWDOWN_NOTICE_MARKER && g_showdown_notice_guest && is_jhen_quest()) {
        cpu->r[0] = g_showdown_notice_guest;
        return;
    }
    if (cpu->r[1] == MAP_NAME_MARKER && g_map_name_guest) {
        cpu->r[0] = g_map_name_guest;
        return;
    }
    call_prev_or_orig(cpu, 5u);
}
/* Same resource and ownership as 002 hook_nando_load. The 3U JP v96
 * quest 11498 uses row 115 at (*101F9C08)+115*32. Never replace a
 * retail row or assume the next index if another plugin appended one. */
static unsigned jhen_other_row;
static void jhen_difficulty_load(Cpu *c) {
    static const float values[8]={6.f,10.f,.7f,1.8f,1.8f,1.3f,1.f,1.3f};
    uint32_t res=c->r[0];
    call_prev_or_orig(c,0);
    if(c->r[0]!=1)return;
    uint32_t count=read32(res+0x68),old=read32(res+0x64);
    jhen_other_row=0;
    if(!old || count<141 || count>255)return;
    for(unsigned i=141;i<count;i++) {
        if(!memcmp((void*)(GB+old+32*i),values,32)){jhen_other_row=i;return;}
    }
    /* 58B00 allocates with 7AF3A0, 58C38 releases via 7AF3E4. */
    typedef uint32_t (*Allocate)(uint32_t);
    typedef void (*Release)(uint32_t);
    uint32_t data=((Allocate)(uintptr_t)(MAIN+0x7af3a0))((count+1)*32);
    if(!data)return;
    memcpy((void*)(GB+data),(void*)(GB+old),count*32);
    memcpy((void*)(GB+data+count*32),values,32);
    write32(res+0x64,data); write32(res+0x68,count+1);
    jhen_other_row=count;
    ((Release)(uintptr_t)(MAIN+0x7af3e4))(old);
}

static void jhen_nando_hook(Cpu *c) {
    /* 493AC/493CC -> 68498 or manager vtable +38. r0 is the manager,
     * r1 selects HP, attack or other. 68470 clamps 141 to 140. */
    uint32_t column=c->r[1];
    call_prev_or_orig(c,1);
    if(column!=2 || c->r[0]!=140 || !jhen_other_row)return;
    uint32_t live=read32(MAIN+0x188ad90), desc=live?read32(live+164):0;
    if(desc && is_jhen_quest_record(desc) &&
       (read16(desc+28)==0x0A0D || read16(desc+28)==JHEN_HALLOWED_SPECIES))
        c->r[0]=jhen_other_row;
}

// Map 56 is carried by aMap02. Copy the live table, including the
// predecessor's facility callbacks, only for this quest's own map.
extern const uint32_t jhen_boundary_entries[92];
void jhen_map_instance(uint32_t obj,uint32_t vt) {
    static uint32_t copy[2+15];
    if (vt!=MAIN+0x172f2ccu || !is_jhen_quest())return;
    memcpy(copy,(void *)(vt-8u),sizeof(copy));
    jhen_originals[79]=copy[2+8];
    copy[2+8]=jhen_boundary_entries[79];
    write32(obj,(uint32_t)&copy[2]);
}
void jhen_on_leave_quest(void) {
    if (!jhen_instance && !g_jhen_active && !g_init_actor) return;
    jhen_instance = 0u;
    g_init_actor = 0u;
    g_jhen_arc_requested = false;
    g_jhen_common_ready = false;
    g_jhen_native_inited = false;
    g_jhen_mode_published = false;
    g_jhen_active = false;
    g_last_motion_gen = 0u;
    g_motion_transition_pending = false;
    g_death_handed_off = false;
    g_death_corpse_ready = false;
    for (unsigned i = 0u; i < 4u; i++) {
        g_death_carve_handles[i] = -1;
        g_back_riders[i].supported = false;
        g_back_riders[i].ground_cache_owned = false;
    }
    jhen_back_qcache_invalidate();
    g_discovered_area = 0xFFu;
    g_audio_resource = 0u;
    g_hunter_on_back = false;
    g_jhen_is_hallowed = false;
    memset(&g_jhen, 0, sizeof(g_jhen));
}

void jhen_created(uint32_t a, uint32_t set_id, uint32_t revision, uint32_t is_hallowed) {
    /* Reset per-instance state cleanly on same-address rebuild or quest retry. */
    g_jhen_gen++;
    g_jhen_set_id = set_id;
    g_jhen_revision = revision;
    jhen_samples = 0u;
    jhen_instance = a;
    g_jhen_is_hallowed = (is_hallowed != 0u);
    g_init_actor = 0u;
    g_jhen_arc_requested = false;
    g_jhen_common_ready = false;
    g_jhen_native_inited = false;
    g_jhen_mode_published = false;
    g_jhen_active = false;
    g_last_motion_gen = 0u;
    g_motion_transition_pending = false;
    g_death_handed_off = false;
    g_death_corpse_ready = false;
    for (unsigned i = 0u; i < 4u; i++) {
        g_death_carve_handles[i] = -1;
        g_back_riders[i].supported = false;
        g_back_riders[i].ground_cache_owned = false;
    }
    jhen_back_qcache_invalidate();
    g_discovered_area = 0xFFu;
    g_audio_resource = 0u;
    g_hunter_on_back = false;
    memset(&g_jhen, 0, sizeof(g_jhen));
    g_jhen.is_hallowed = g_jhen_is_hallowed;
    memset(&jhen_first_cruise, 0, sizeof(jhen_first_cruise));
}
bool jhen_prepare(void){return ensure_guest_allocations();}
void jhen_boundary_dispatch(Cpu *cpu,unsigned i){
    static const GuestFn dispatch[87]={
        [0]=jhen_difficulty_load,
        [1]=jhen_nando_hook,
        [5]=hook_quest_name_text,
        [8]=hook_em013_init,
        [9]=hook_em013_destroy,
        [10]=hook_em013_spawn,
        [13]=hook_em013_dispatch,
        [16]=hook_em013_presentation,
        [18]=hook_uenemy_ai_think,
        [19]=hook_uenemy_floor_snap,
        [20]=hook_uenemy_slope_snap,
        [21]=hook_facility_event,
        [22]=hook_apply_parts,
        [23]=hook_sync_visibility,
        [24]=hook_shell_common_dtor,
        [25]=hook_ship_notice,
        [26]=hook_ucamera_update,
        [27]=hook_cam_apply,
        [28]=hook_cam_event_reset,
        [29]=hook_uplayer_update,
        [33]=hook_map_ui_update,
        [34]=hook_map_area_icons,
        [35]=hook_map_whole_icons,
        [36]=hook_mss_command,
        [37]=hook_model_final_blend,
        [38]=hook_player_ground_query,
        [39]=hook_cabin_follow,
        [40]=hook_cabin_collision,
        [53]=hook_jhen_bloom_draw,
        [43]=hook_jhen_sand_timed,
        [44]=hook_jhen_sand_floor,
        [46]=hook_jhen_sand_terrain,
        [47]=hook_jhen_sand_yaw,
        [48]=hook_jhen_sand_slope,
        [49]=hook_jhen_sand_destroy,
        [50]=hook_jhen_model_root,
        [54]=hook_jhen_actor_light_update,
        [55]=hook_jhen_light_constants,
        [56]=hook_jhen_light_delete,
        [57]=hook_jhen_model_world,
        [58]=hook_jhen_sand_prompt,
        [60]=hook_player_ground_query_2,
        [61]=hook_stage_ground_actor,
        [63]=hook_jhen_camera_quake,
        [64]=hook_jhen_shell_public_res,
        [68]=hook_jhen_shell_contact,
        [70]=hook_jhen_area_exit_check,
        [71]=hook_stage_ground_point,
        [73]=hook_jhen_facility_map,
        [74]=hook_jhen_ballista_setup,
        [75]=hook_jhen_facility_init,
        [76]=hook_jhen_facility_motion,
        [77]=hook_jhen_facility_ready,
        [78]=hook_jhen_facility_fire,
        [79]=hook_jhen_facility_clock,
        [80]=hook_jhen_facility_damage,
        [81]=hook_jhen_facility_contact,
        [82]=hook_jhen_cannon_fire,
        [83]=hook_jhen_facility_hunter_motion,
        [84]=hook_jhen_cannon_shell_init,
        [85]=hook_jhen_ballista_fire,
        [86]=hook_jhen_ballista_mount,
    };
    dispatch[i](cpu);
}
