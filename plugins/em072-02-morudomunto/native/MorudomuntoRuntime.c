/* 002 ARM production controller. GU owns uShellEmBase00/01, the PELs,
 * the impact definitions and their disposal. Never cast SDK handles to units. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "moru_state_logic.h"
#include "moru_action_table.h"
#include "insect.h"
// Rust ARMv7 uses base AAPCS. Only GU callees use AAPCS-VFP.
#define sinf moru_sinf
#define cosf moru_cosf
#define atan2f moru_atan2f
#define floorf moru_floorf
__attribute__((pcs("aapcs"))) float sinf(float),cosf(float),atan2f(float,float),floorf(float);
#define sqrtf __builtin_sqrtf
#define GB 0u
typedef struct { uint32_t r[16]; uint64_t fp[16]; } Cpu;
uint32_t g_main_base, moru_originals[24];
#define MAIN g_main_base
extern void moru_boundary_call(Cpu *,uint32_t);
static void (*const host_log)(const char *, ...)=0;
enum {
    MORU_QUEST_ID=10011585, MORU_SPECIES_ID=0x248, MORU_BONE_COUNT=62,
    RVA_INSECT=0x12c2b0, RVA_TEXT=0xb839a8,
    RVA_UEM072_UPDATE_119       = 0xfb199cu,
    RVA_UEM072_ACTION_125       = 0xfb28f8u,
    RVA_UEM072_PARTS_132        = 0xfc2af4u,
    RVA_UEM072_AICOND_133       = 0xfc14b4u,
    RVA_UENEMY_APPLY_PARTS      = 0x072d34u,
    RVA_SPIKE_CHILD             = 0xfc528cu,
    RVA_SHAGARU_MINE_PLANT      = 0xfc3764u, /* Master Shagaru frenzy mine planter called by 22 shared actions */
    RVA_SHAGARU_MINE_CAT2       = 0xfb7c00u, /* Cat-2 movement Shagaru frenzy mine planter */
    RVA_SHAGARU_MINE_CAT3       = 0xfb83dcu, /* Cat-3 damage Shagaru frenzy mine planter */
    RVA_SET_MOTION              = 0x0aff40u, /* Intercepts unmapped C++ discovery/rage roar motions -> 0x0251/0x0252 */
    RVA_SET_SUB_MOTION          = 0x0b000cu, /* Blocks 0x005f nonexistent sub-motion overwrite on 1:20/21 roar */
    RVA_USHELLEM01_INIT         = 0x3fb104u, /* Configures uShellEmBase01 2-stage liquid pool (75f) -> 3D Black Spikes (150f) */
    RVA_USHELLEM01_MOVE         = 0x3fbb30u, /* Tracks Stage-0 liquid tar slowdown & Stage-1 standing spike Bleed hitbox! */
    RVA_USHELLEM01_FINISH       = 0x3fbed0u, /* Prevents onHit (0x3fc140) from destroying standing 3D Black Spikes early! */
    RVA_UPLAYERQUEST_LATEMOVE   = 0x29c368u, /* Applies 0.25x viscous Black-Fluid drag on uPlayerQuest::lateMove (vt+0x28 across all 15 weapons)! */
    RVA_SHELL00_INIT            = 0x3f97ecu, /* Sets exact 3D position, velocity & downward spear axis on uShellEmBase00! */
    /* Verified native uEnemy / uEm071 / uShell callees (gu_main_flat.bin & mhgugame.dll dispatch table) */
    RVA_CEFFECTREQ_INIT            = 0x040b10u, /* Native cEffectReq::init(req) — resets flags/parentModel so 0x06fe90 binds actor model */
    RVA_UENEMY_POST_COMMON_PEL     = 0x06fe90u, /* actor+0x1358 (em072_00c): GU universal roar shockwave L1 id=120 (cm202_050) */
    RVA_UENEMY_POST_PEL            = 0x06ff74u,
    RVA_EFX_STOP                   = 0x32a400u,
    RVA_USHELLEM_STOP_EFX          = 0x43bcc4u, /* uShellEm::stopEfx(sh, eff, force_kill): validates eff & calls 0x32a400 */
    RVA_UEM072_END_247             = 0xfb28a4u,
    RVA_SELECT_DATASET             = 0x0c833cu, /* Only non-frenzy call in uEm072::slot119 prologue (0xfb19dc) */
    RVA_SET_MOTION_LOOP            = 0x0affacu,
    RVA_IS_MOTION_END              = 0x0b0a84u,
    RVA_ATTACK_EX                  = 0x07dc2cu,
    RVA_ATTACK_FLAG                = 0x07e048u,
    RVA_SET_TARGET_MODE            = 0x0bc8b0u,
    RVA_TURN_TO_TARGET             = 0x076cc4u,
    RVA_STOP_MOVE                  = 0x07bdd4u,
    RVA_PART_MEAT_BASE             = 0x0bab88u,
    RVA_PART_MEAT_ALT              = 0x0babb8u,
    RVA_CAM_SHAKE_JOINT            = 0x0c24d8u,
    RVA_START_FLY_MODE             = 0x0bca40u,
    RVA_ENABLE_GRAVITY             = 0x0bf7bcu,
    RVA_SPAWN_GROUND_SPIKE_MINE    = 0xfba184u, /* shell01[1] stationary terrain-raycasted Black-Fluid Pool -> 3D Black Spikes! */
    RVA_REQ_ACTION_NEXT            = 0x076984u,
    RVA_SET_ACTION_NOW             = 0x076a58u,
    RVA_RAND_U16                   = 0x16b920u,
    RVA_SHELL00_ALLOC              = 0x3f94a8u, /* 0x30-byte uShellEmBase00::cSetupParamEmBase00 allocator (3D free-space spear!) */
    RVA_SHELL11_ALLOC              = 0x3faf28u, /* 0x40-byte uShellEmBase01::cSetupParamEmBase01 allocator */
    RVA_SHELL_REGISTER             = 0x48c4f0u, /* Native shell manager registration & launch */

    /* Verified MHGURecomp GOT slots from gu_main_flat.bin literal pools (0xfb1d54, 0xfbdc70, 0xfba4b8..0xfba504) */
    RVA_SPLAYER_GOT             = 0x1838d80u, /* read32(read32(MAIN + 0x1838d80)) -> sPlayer* (word=0x01885b58 @ 0x276748) */
    RVA_RAND_MGR_PTR            = 0x1838d9cu, /* read32(read32(MAIN + 0x1838d9c)) -> sRandom* */
    RVA_SHELL_MGR_PTR           = 0x1838da0u, /* read32(read32(MAIN + 0x1838da0)) -> sShellMgr* */
    RVA_SHELL00_VT_GOT          = 0x183cd28u, /* read32(MAIN + 0x183cd28) + 8 -> uShellEmBase00::cSetupParamEmBase00 vtable */
    RVA_SHELL11_VT_GOT          = 0x183cd48u, /* read32(MAIN + 0x183cd48) + 8 -> uShellEmBase01::cSetupParamEmBase01 vtable */

    AURA_SLOT_COUNT         = 3u,
    PEL_ID_COMMON_ROAR_WAVE = 120u,     /* GU universal monster roar shockwave (em072_00c L1 id=120 -> cm202_050, verified in em071_00_0.psl slot 0x1F) */
    PEL_ID_CRIMSON_BURST    = 2300u,
    PEL_ID_SPIKE_RAIN_SKY   = 2301u,    /* em152_017 Giant 7.9m 3D Black Spike skyward/falling curtain */
    SHELL00_BREATH_CENTER   = 0u,       /* 3D free-space Black-Fluid spear (em072_00_00_sh000: PEL 0 -> PEL 1 Bleed) */
    SHELL00_BREATH_SIDE     = 1u,       /* 3D free-space side Black-Fluid spear (em072_00_00_sh001: PEL 60 -> PEL 61 Bleed) */
    SHELL00_SKY_RAIN_SPEAR  = 2u,       /* 86-deg overhead Sky-Falling 3.5m 3D Black Spear (em072_00_00_sh002: PEL 121 -> PEL 1 Bleed)! */
    SHELL11_CHEST_FOUNTAIN  = 4u,       /* Upward chest-claw Black-Fluid sky fountain (em072_00_11_sh004 -> PEL 210 em152_004) */
};

static const uint16_t kMoruAuraPelIds[3][AURA_SLOT_COUNT] = {
    {   0u,    0u,    0u}, /* MORU_AURA_OFF */
    {2100u, 2101u, 2102u}, /* MORU_AURA_BLACK_BLUE: em152_090 + em152_080 (jnt 2, 151, 161) */
    {2200u, 2201u, 2202u}, /* MORU_AURA_CRIMSON:    em152_090_sp + em152_082_sp (jnt 2, 151, 161) */
};

static MoruRuntimeState g_moru;
static MoruActionRuntime g_act_rt;
static MoruTarPoolTable g_tar_pools;
static uint8_t g_last_logged_mask = 0xFFu;
static uint32_t g_meat_actor = 0u;
static uint8_t g_meat_ex_active = 0xFFu;
static uint32_t g_ult_shown_actor = 0u; /* Tracks one-time guaranteed 7:158 Ultimate showcase after first 7:181 roar */
static uint32_t g_act_log_count = 0u;
static bool g_in_guest_call = false;
static uint16_t g_last_moru_mot = 0u;

static struct {
    uint32_t actor;
    uint8_t mode;
    uint8_t area;
    uint32_t handles[AURA_SLOT_COUNT];
    uint32_t log_count;
} g_aura;

#define MORU_SH00_RING_CAP 64u
typedef struct {
    bool valid;
    bool is_sky_spear;
    uint32_t req;
    float wx, wy, wz;
    float vx, vy, vz;
    float lifetime;
} MoruSh00LaunchSpec;
static MoruSh00LaunchSpec g_sh00_ring[MORU_SH00_RING_CAP];
static unsigned g_sh00_ring_cursor = 0u;

#define MORU_SPIKE_SHELL_CAP 64u
typedef struct {
    uint32_t sh, setup;
    float rearm_countdown;
    uint16_t fadeout_frames;
    bool hardened, retry_exit;
} MoruSpikeShellTracker;
static MoruSpikeShellTracker g_spike_shells[MORU_SPIKE_SHELL_CAP];
extern void moru_track_spike(uint32_t sh, uint32_t unit);
extern uint32_t moru_stop_spike(uint32_t sh, uint32_t unit);
extern void moru_clear_spikes(void);


static uint32_t instance;
static inline bool writable_span(uint32_t a,size_t n){return a>=0x10000 && a<=UINT32_MAX-n;}
static inline uint32_t read32(uint32_t a){return a>=0x1000?*(volatile uint32_t*)a:0;}
static inline uint16_t read16(uint32_t a){return a>=0x1000?*(volatile uint16_t*)a:0;}
static inline uint8_t read8(uint32_t a){return a>=0x1000?*(volatile uint8_t*)a:0;}
static inline float readf32(uint32_t a){return *(volatile float*)a;}
static inline void write8(uint32_t a,uint8_t x){*(volatile uint8_t*)a=x;}
static inline void write16(uint32_t a,uint16_t x){*(volatile uint16_t*)a=x;}
static inline void write32(uint32_t a,uint32_t x){*(volatile uint32_t*)a=x;}
static inline void writef32(uint32_t a,float x){*(volatile float*)a=x;}
static inline void write_bytes(uint32_t a,const void *v,size_t n){memcpy((void*)a,v,n);}
typedef uint32_t (*Fn)(uint32_t,uint32_t,uint32_t,uint32_t);
static bool guest_invoke4(Cpu *c,uint32_t rva,uint32_t a,uint32_t b,uint32_t d,uint32_t e,uint32_t *out){
    if(g_in_guest_call)return false;
    g_in_guest_call=true;
    uint32_t spill[8]={0};
    Cpu frame={.r={a,b,d,e,[13]=(uint32_t)spill}};
    moru_boundary_call(&frame,MAIN+rva);
    *out=frame.r[0];
    g_in_guest_call=false;
    return true;
}
static bool guest_invoke_motion3(Cpu *c,uint32_t rva,uint32_t a,uint32_t b,float x,float y,float z){
    if(g_in_guest_call)return false;
    g_in_guest_call=true;
    uint32_t spill[8]={0};
    Cpu frame={.r={a,b,[13]=(uint32_t)spill}};
    float args[]={x,y,z};
    memcpy(frame.fp,args,sizeof args);
    moru_boundary_call(&frame,MAIN+rva);
    g_in_guest_call=false;
    return true;
}
static bool current_quest(void){
    uint32_t q=read32(read32(MAIN+0x1838d28));
    return q && read32(q+0xe0)==MORU_QUEST_ID;
}
static bool is_moru_actor(uint32_t actor){
    return actor && actor==instance && read16(actor+0xb5f0)==MORU_SPECIES_ID &&
        read16(actor+0xb5f4)==MORU_SPECIES_ID && read32(actor+0x490)==MORU_BONE_COUNT;
}
static void forward_original(Cpu *c,uint32_t site){
    switch(site){
    case RVA_UEM072_UPDATE_119: moru_boundary_call(c,moru_originals[0]); break;
    case RVA_UEM072_ACTION_125: moru_boundary_call(c,moru_originals[1]); break;
    case RVA_UEM072_PARTS_132: moru_boundary_call(c,moru_originals[2]); break;
    case RVA_UEM072_AICOND_133: moru_boundary_call(c,moru_originals[3]); break;
    case RVA_UENEMY_APPLY_PARTS: moru_boundary_call(c,moru_originals[4]); break;
    case RVA_SHAGARU_MINE_PLANT: moru_boundary_call(c,moru_originals[6]); break;
    case RVA_SHAGARU_MINE_CAT2: moru_boundary_call(c,moru_originals[7]); break;
    case RVA_SHAGARU_MINE_CAT3: moru_boundary_call(c,moru_originals[8]); break;
    // AFF40 is MOV r2,#0 / B AFDA4, never run a relocated relative branch.
    case RVA_SET_MOTION: c->r[2]=0; moru_boundary_call(c,MAIN+0xafda4); break;
    case RVA_SET_SUB_MOTION: moru_boundary_call(c,moru_originals[10]); break;
    case RVA_USHELLEM01_INIT: moru_boundary_call(c,moru_originals[11]); break;
    case RVA_USHELLEM01_MOVE: moru_boundary_call(c,moru_originals[12]); break;
    case RVA_USHELLEM01_FINISH: moru_boundary_call(c,moru_originals[13]); break;
    case RVA_UPLAYERQUEST_LATEMOVE: moru_boundary_call(c,moru_originals[14]); break;
    case RVA_SHELL00_INIT: moru_boundary_call(c,moru_originals[15]); break;
    case RVA_SPIKE_CHILD: moru_boundary_call(c,moru_originals[16]); break;
    case RVA_ATTACK_EX: moru_boundary_call(c,moru_originals[17]); break;
    case RVA_CAM_SHAKE_JOINT: moru_boundary_call(c,moru_originals[19]); break;
    case RVA_INSECT: moru_boundary_call(c,moru_originals[22]); break;
    case RVA_TEXT: moru_boundary_call(c,moru_originals[23]); break;
    }
}
static bool guest_invoke_motion(Cpu *c, uint32_t rva, uint32_t a0, uint32_t a1, float f0, float f1) {
    return guest_invoke_motion3(c, rva, a0, a1, f0, f1, 0.0f);
}

static uint32_t sync_moru_material_anims(uint32_t actor) {
    uint32_t mat_arr = read32(actor + 0xf8u);
    uint32_t mat_cnt = read32(actor + 0xfcu);
    if (mat_arr < 0x10000u || mat_cnt == 0u || mat_cnt > 64u) return 0u;

    if (read8(actor + 0x168u) == 0u) {
        write8(actor + 0x168u, 1u);
    }

    uint32_t matched = 0u;
    for (uint32_t i = 0; i < mat_cnt; i++) {
        uint32_t mat_obj = read32(mat_arr + 4u * i);
        if (mat_obj < 0x10000u) continue;
        uint32_t mtype = (read32(mat_obj + 0x18u) >> 22) & 0xFFu;
        uint16_t want = 0xFFFFu;
        if (mtype == 60u) want = g_moru.mat60_anim;
        else if (mtype == 61u) want = g_moru.mat61_anim;
        else if (mtype == 62u || mtype == 63u) want = g_moru.mat62_anim;
        else continue;

        if (read32(mat_obj + 0x74u) < 0x10000u) continue;
        matched++;

        uint16_t cur = read16(mat_obj + 0x50u);
        if (cur != want) {
            write32(mat_obj + 0x50u, (uint32_t)want);
            write32(mat_obj + 0x54u, 0u);
        }
    }
    return matched;
}

static float read_unit_dt(uint32_t unit) {
    float dt = readf32(unit + 0x1cu);
    return (dt >= 0.02f && dt <= 4.0f) ? dt : 1.0f;
}

static void refresh_moru_state(uint32_t actor, bool tick_timers) {
    uint32_t rec = read32(actor + 0x1428u);
    if (rec < 0x10000u) return;

    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    uint8_t rage_state = read8(rec + 0x518u);
    float dt = tick_timers ? read_unit_dt(actor) : 0.0001f;

    int32_t cur_hp = (int32_t)read32(rec + 0x370u);
    int32_t ref_hp = (g_moru.actor == actor && g_moru.init_hp > cur_hp) ? g_moru.init_hp : cur_hp;
    bool low_hp = (cur_hp > 0) && (ref_hp > 0) && ((int64_t)cur_hp * 2 <= (int64_t)ref_hp);

    MoruActorInputs in;
    memset(&in, 0, sizeof(in));
    bool in_native_roar = (g_last_moru_mot == 0x0251u || g_last_moru_mot == 0x0252u) ||
                          (cat == 1u && act >= 20u && act <= 23u) ||
                          (cat == 13u && (act == 9u || act == 11u)) ||
                          (cat == 16u);
    in.dt             = dt;
    in.enraged        = (rage_state == 1u);
    in.dead_or_sleep  = (read8(rec + 0x5d02u) != 0u) || (cat == 11u) || (cat == 14u);
    in.wing_attack    = moru_is_wing_mouth_action(cat, act) || in_native_roar;
    in.breath_attack  = (cat == 7u && (act == 8u || act == 9u || act == 42u || act == 44u || act == 50u || act == 80u || act == 81u || act == 82u || act == 86u || act == 88u || act == 91u));
    in.in_stage1_roar = (((cat == 7u && (act == 144u || act == 83u)) || g_last_moru_mot == 0x0251u)) && !low_hp;
    in.in_stage2_roar = (cat == 7u && act == 181u) || (g_last_moru_mot == 0x0252u) || (((cat == 7u && (act == 144u || act == 83u))) && low_hp);
    in.action_frame   = readf32(actor + 0x500u);
    in.head_broken    = (read8(rec + 0x3bcu + 12u * 0u) >= 1u);
    in.rclaw_broken   = (read8(rec + 0x3bcu + 12u * 3u) >= 1u);
    in.lclaw_broken   = (read8(rec + 0x3bcu + 12u * 4u) >= 1u);
    in.tail_broken    = ((read16(rec + 0x3b4u) & 1u) != 0u) || (read8(rec + 0x3bcu + 12u * 6u) >= 1u);
    in.cur_hp         = cur_hp;

    moru_state_step(&g_moru, actor, &in);
    write_bytes(actor + 0x110u, g_moru.vis, sizeof(g_moru.vis));
    uint32_t matched_mats = sync_moru_material_anims(actor);

    uint8_t summary = (uint8_t)((g_moru.phase & 3u) |
                                (in.head_broken  ? 0x04u : 0u) |
                                (in.rclaw_broken ? 0x08u : 0u) |
                                (in.lclaw_broken ? 0x10u : 0u) |
                                (in.tail_broken  ? 0x20u : 0u) |
                                (in.dead_or_sleep ? 0x40u : 0u));
    if (summary != g_last_logged_mask) {
        g_last_logged_mask = summary;
        if (host_log) {
            host_log("[MorudomuntoRuntime] phase=%u trans=%u aura=%u rage=%u hp=%d/%d mats=%u breaks(H=%u,R=%u,L=%u,T=%u) sleep_dead=%u vis=%08x_%08x\n",
                     (unsigned)g_moru.phase, (unsigned)g_moru.trans_kind, (unsigned)g_moru.aura_mode, (unsigned)rage_state,
                     in.cur_hp, g_moru.init_hp, (unsigned)matched_mats,
                     in.head_broken ? 1u : 0u, in.rclaw_broken ? 1u : 0u,
                     in.lclaw_broken ? 1u : 0u, in.tail_broken ? 1u : 0u,
                     in.dead_or_sleep ? 1u : 0u, g_moru.vis[0], g_moru.vis[3]);
        }
    }
}

static void queue_stage2_roar_if_pending(Cpu *c, uint32_t actor) {
    if (!g_moru.pending_stage2_roar || g_moru.actor != actor) return;
    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    if (cat == 7u && act == 181u) return;

    uint32_t dummy = 0u;
    if (cat <= 2u) {
        guest_invoke4(c, RVA_SET_ACTION_NOW, actor, 7u, 181u, 0u, &dummy);
    } else if (cat == 7u || cat == 4u) {
        if (read8(actor + 0x73e5u) == 0u || read8(actor + 0x73e6u) != 7u || read8(actor + 0x73e7u) != 181u) {
            guest_invoke4(c, RVA_REQ_ACTION_NEXT, actor, 7u, 181u, 0u, &dummy);
        }
    }
}

static void sync_moru_hitzones(Cpu *c, uint32_t actor) {
    uint8_t want_ex = (g_moru.phase != MORU_PHASE_NORMAL) ? 1u : 0u;
    if (g_meat_actor == actor && g_meat_ex_active == want_ex) return;
    if (read32(actor + 0x75ecu) < 0x10000u) return;

    uint32_t dummy = 0u;
    for (uint32_t row = 0u; row < 8u; row++) {
        if (want_ex) {
            guest_invoke4(c, RVA_PART_MEAT_ALT, actor, row, row, 0u, &dummy);
        } else {
            guest_invoke4(c, RVA_PART_MEAT_BASE, actor, row, 0u, 0u, &dummy);
        }
    }
    g_meat_actor = actor;
    g_meat_ex_active = want_ex;
    if (host_log) {
        host_log("[MorudomuntoRuntime] hitzones -> %s (phase=%u)\n",
                 want_ex ? "mMeatEx (softened crown/wing-mouths/forelegs/tail)" : "mMeat (armored normal)",
                 (unsigned)g_moru.phase);
    }
}

static bool moru_efx_alive(uint32_t eff) {
    if (eff < 0x10000u || !writable_span(eff, 0x10u)) return false;
    return ((read32(eff + 0xcu) & 7u) - 1u) < 2u;
}

static void post_moru_one_shot_pel(Cpu *c, uint32_t actor, uint16_t pel_id) {
    if (pel_id == 0u || read32(actor + 0xb624u) < 0x10000u) return;
    uint32_t req = actor + 0xb640u;
    write8(req + 0xcu, read8(actor + 0x1054u));
    uint32_t h = 0u;
    guest_invoke4(c, RVA_UENEMY_POST_PEL, actor, 2u, pel_id, req, &h);
}

static bool g_native_roar_armed = false;
static uint32_t g_roar_wave_efx = 0u;
static float g_roar_wave_ttl_f = 0.0f;

static void stop_moru_common_roar_wave(Cpu *c) {
    if (g_roar_wave_efx != 0u) {
        if (moru_efx_alive(g_roar_wave_efx)) {
            uint32_t dummy = 0u;
            guest_invoke4(c, RVA_EFX_STOP, g_roar_wave_efx, 0u, 0u, 0u, &dummy);
        }
        g_roar_wave_efx = 0u;
    }
    g_roar_wave_ttl_f = 0.0f;
}

static void post_moru_common_roar_wave(Cpu *c, uint32_t actor) {
    stop_moru_common_roar_wave(c);
    uint32_t cpel = read32(actor + 0x1358u);
    uint32_t h = 0u;
    if (cpel >= 0x10000u) {
        /* Verified from GU 1.4 sub_6006FE90, sub_60040B10 & em071_00_0.psl slot 0x1F:
         * Reset cEffectReq at actor+0xb640, write current area to req+0x0c, and post em072_00c L1 id=120 (cm202_050)
         * so 0x06fe90 sets req+0x1c|=2 & req+0xd0=actor->getModel() to spawn GU universal roar shockwave! */
        uint32_t req = actor + 0xb640u;
        uint32_t init_ret = 0u;
        guest_invoke4(c, RVA_CEFFECTREQ_INIT, req, 0u, 0u, 0u, &init_ret);
        write8(req + 0x0cu, read8(actor + 0x1054u));
        guest_invoke4(c, RVA_UENEMY_POST_COMMON_PEL, actor, 1u, PEL_ID_COMMON_ROAR_WAVE, req, &h);
        if (h >= 0x10000u) {
            g_roar_wave_efx = h;
            g_roar_wave_ttl_f = 22.5f; /* 22.5 native 30fps frames = 0.75s at any FPS (30/60/120/144/240+), matching PSL 0x1F */
        }
    }
    if (host_log && g_act_log_count < 96u) {
        g_act_log_count++;
        host_log("[MorudomuntoRuntime] common roar wave id=%u cpel=%08x handle=%08x (cat=%u act=%u mot=0x%03x)\n",
                 (unsigned)PEL_ID_COMMON_ROAR_WAVE, cpel, h,
                 (unsigned)read8(actor + 0x73e0u), (unsigned)read8(actor + 0x73e1u),
                 (unsigned)g_last_moru_mot);
    }
}

static void suppress_shagaru_frenzy_controllers(uint32_t actor) {
    uint32_t fctrl = read32(actor + 0xcac0u);
    if (fctrl >= 0x10000u && writable_span(fctrl, 0x100u)) {
        write8(fctrl + 0x00u, 0xFFu);
        write8(fctrl + 0x40u, 0xFFu);
        write8(fctrl + 0x82u, 1u); /* Disables passive hunter Frenzy Virus aura check at 0xfb1cd8 */
        write32(fctrl + 0x84u, 0u);
        write8(fctrl + 0xd4u, 0u);
        writef32(fctrl + 0x30u, 999999.0f);
        writef32(fctrl + 0x70u, 999999.0f);
        writef32(fctrl + 0xd0u, 999999.0f);
        writef32(fctrl + 0xf4u, 999999.0f);
        writef32(fctrl + 0xf8u, 999999.0f);
    }
    if (read8(actor + 0xb7d2u) != 0u) {
        write8(actor + 0xb7d2u, 0u);
    }
}

static bool is_active_moru_quest(void) {
    return instance && current_quest() && is_moru_actor(g_moru.actor);
}

/* Non-MSS requests in em152. GU 3FDED0 passes area and -2 on the stack.
 * 4EFB98 copies XYZ immediately and retains the actor's SRQR at +128C.
 * The combined SRQR uses 10000 + XR request id, not a wave key. */
enum {
    SE_RAIN = 10208, SE_PRE_SKEWER = 10209, SE_SKEWER = 10210,
    SE_SKEWER_END = 10213, SE_WING_OPEN = 10217, SE_ANGER = 10222,
};
static void moru_se(uint32_t actor, uint32_t request, uint32_t xyz) {
    if (!is_moru_actor(actor)) return;
    uint32_t engine = read32(MAIN + 0x1896f5cu);
    if (!engine) return;
    typedef void (*Queue)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, int32_t);
    ((Queue)(MAIN + 0x4efb98u))(engine, request, actor, xyz, read8(actor + 0x1054u), -2);
}

/* Match the actual B2 clip, since several GU requests share one XR motion.
 * The 179 and 605 checks in XR 144 both require the same unopened arm. */
static void wing_open_se(uint32_t actor, uint16_t mot, float prev, float cur) {
    unsigned frame;
    switch (mot) {
    case 0x23c: case 0x23d: frame = 74; break;
    case 0x23f: case 0x240: frame = 78; break;
    case 0x242: case 0x246: frame = 160; break;
    case 0x24d: case 0x24f: frame = 148; break;
    case 0x254: frame = 179; break;
    default: return;
    }
    if (prev < frame && cur >= frame) moru_se(actor, SE_WING_OPEN, actor + 0x40u);
}

static uint32_t resolve_hunter_unit(unsigned idx) {
    if (idx >= 4u) return 0u;
    /* Exact MHGURecomp 0xfb1d50..0xfb1d74: splayer = *(*(MAIN + 0x1838d80)), pl = *(splayer + 0x1c + 4*idx) */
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

static void tick_moru_tar_puddle_timers(uint32_t actor) {
    if (g_moru.actor != actor) {
        moru_tar_pools_clear(&g_tar_pools);
        return;
    }
    float dt = read_unit_dt(actor);
    moru_tar_pools_tick(&g_tar_pools, dt);
}

static void sync_moru_persistent_aura(Cpu *c, uint32_t actor) {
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

    if (want == MORU_AURA_OFF && g_aura.mode == MORU_AURA_OFF) {
        return;
    }
    bool any_dead = false;
    if (want != MORU_AURA_OFF && g_aura.mode == want && g_aura.area == area) {
        for (unsigned k = 0; k < AURA_SLOT_COUNT; k++) {
            if (!moru_efx_alive(g_aura.handles[k])) {
                any_dead = true;
                break;
            }
        }
        if (!any_dead) return;
    }

    uint8_t old_mode = g_aura.mode;
    for (unsigned k = 0; k < AURA_SLOT_COUNT; k++) {
        uint32_t h = g_aura.handles[k];
        if (moru_efx_alive(h)) {
            uint32_t dummy = 0u;
            guest_invoke4(c, RVA_EFX_STOP, h, 1u, 0u, 0u, &dummy);
        }
        g_aura.handles[k] = 0u;
    }

    if (want != MORU_AURA_OFF && read32(actor + 0xb624u) >= 0x10000u) {
        uint32_t req = actor + 0xb640u;
        write8(req + 0xcu, area);
        for (unsigned k = 0; k < AURA_SLOT_COUNT; k++) {
            uint32_t h = 0u;
            uint32_t pel_id = kMoruAuraPelIds[want][k];
            if (pel_id != 0u && guest_invoke4(c, RVA_UENEMY_POST_PEL, actor, 2u, pel_id, req, &h)) {
                g_aura.handles[k] = h;
            }
        }
    }

    /* XR emUniqueEffectMove: one attack sound on entry, never on handle refresh. */
    if (old_mode == MORU_AURA_OFF && want != MORU_AURA_OFF && g_aura.handles[0])
        moru_se(actor, SE_ANGER, actor + 0x40u);
    g_aura.mode = want;
    g_aura.area = area;
    if (host_log && g_aura.log_count < 32u) {
        g_aura.log_count++;
        host_log("[MorudomuntoRuntime] aura %u -> %u (area=%u handles=%08x,%08x,%08x)\n",
                 (unsigned)old_mode, (unsigned)want, (unsigned)area,
                 g_aura.handles[0], g_aura.handles[1], g_aura.handles[2]);
    }
}

/* ---- 3D Free-Space Flying Breaths & Overhead Sky-Falling Black Spears (uShellEmBase00, ZERO ground mines!) ---- */

static void spawn_flying_shell00(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    float vx, float vy, float vz,
    float scale, float lifetime
) {
    uint32_t launcher = read32(actor + 0xcac4u);
    uint32_t sh_mgr = read32(read32(MAIN + RVA_SHELL_MGR_PTR));
    uint32_t vt_base = read32(MAIN + RVA_SHELL00_VT_GOT);
    if (launcher == 0u || launcher >= 0x19cu || sh_mgr < 0x10000u || vt_base < 0x10000u) return;

    uint32_t req = 0u;
    if (!guest_invoke4(c, RVA_SHELL00_ALLOC, 0x30u, 0x10u, 0u, 0u, &req) || req < 0x10000u || !writable_span(req, 0x30u)) {
        return;
    }
    /* Exact 0xfbdc58..0xfbdcf4 cSetupParamEmBase00 layout */
    memset((void *)(GB + req), 0, 0x30u);
    write32(req + 0x00u, vt_base + 8u);
    write32(req + 0x04u, launcher);
    write32(req + 0x08u, sub_id);
    write32(req + 0x0cu, actor);
    writef32(req + 0x10u, wx);
    writef32(req + 0x14u, wy);
    writef32(req + 0x18u, wz);
    writef32(req + 0x20u, scale);
    writef32(req + 0x24u, scale);
    writef32(req + 0x28u, scale);
    write8(req + 0x2cu, 0u);
    write16(req + 0x2eu, 0xFFFFu);

    MoruSh00LaunchSpec *slot = &g_sh00_ring[g_sh00_ring_cursor % MORU_SH00_RING_CAP];
    g_sh00_ring_cursor++;
    slot->valid = true;
    slot->is_sky_spear = (sub_id == SHELL00_SKY_RAIN_SPEAR);
    slot->req = req;
    slot->wx = wx;
    slot->wy = wy;
    slot->wz = wz;
    slot->vx = vx;
    slot->vy = vy;
    slot->vz = vz;
    slot->lifetime = lifetime;

    uint32_t dummy = 0u;
    guest_invoke4(c, RVA_SHELL_REGISTER, sh_mgr, req, 0u, 0u, &dummy);
}

/* Spawns Morudomunto's upward chest-tear Black-Fluid sky fountain (cShellEm072_11 sh004, exact 0xfba4b0..0xfba57c ABI). */
static void spawn_chest_sky_fountain(Cpu *c, uint32_t actor, uint32_t rec) {
    uint32_t launcher = read32(actor + 0xcad0u);
    uint32_t sh_mgr = read32(read32(MAIN + RVA_SHELL_MGR_PTR));
    uint32_t rnd_mgr = read32(read32(MAIN + RVA_RAND_MGR_PTR));
    uint32_t vt_base = read32(MAIN + RVA_SHELL11_VT_GOT);
    if (launcher == 0u || launcher >= 0x19cu || sh_mgr < 0x10000u || vt_base < 0x10000u) return;

    uint32_t rand_seed = 0u;
    if (rnd_mgr >= 0x10000u) {
        guest_invoke4(c, RVA_RAND_U16, rnd_mgr, 0u, 0u, 0u, &rand_seed);
    }
    uint32_t sh = 0u;
    if (!guest_invoke4(c, RVA_SHELL11_ALLOC, 0x40u, 0x10u, 0u, 0u, &sh) || sh < 0x10000u || !writable_span(sh, 0x40u)) {
        return;
    }
    memset((void *)(GB + sh), 0, 0x40u);
    write32(sh + 0x00u, vt_base + 8u);
    write32(sh + 0x04u, launcher);
    write32(sh + 0x08u, SHELL11_CHEST_FOUNTAIN);
    write32(sh + 0x0cu, actor);
    writef32(sh + 0x10u, readf32(rec + 0x40u));
    writef32(sh + 0x14u, readf32(rec + 0x44u) + 180.0f);
    writef32(sh + 0x18u, readf32(rec + 0x48u));
    writef32(sh + 0x20u, 1.25f);
    writef32(sh + 0x24u, 1.25f);
    writef32(sh + 0x28u, 1.25f);
    write32(sh + 0x30u, read32(actor + 0xfe8u));
    write32(sh + 0x34u, read32(actor + 0xfecu));
    write32(sh + 0x38u, read32(actor + 0xff0u));
    write16(sh + 0x3cu, (uint16_t)rand_seed);

    uint32_t dummy = 0u;
    guest_invoke4(c, RVA_SHELL_REGISTER, sh_mgr, sh, 0u, 0u, &dummy);
}

/* Spawns a high-altitude Sky-Falling 3D Black Spear (uShellEmBase00 sh002: PEL 121 -> PEL 1 Bleed)
 * at (world_x, sky_y, world_z) plunging straight down (-Y) with MHXR em_actiontune00.fup scale variance [0.8..1.8]! */
static void spawn_sky_black_rain_spear(Cpu *c, uint32_t actor, float world_x, float sky_y, float world_z, uint16_t yaw_u16, float scale) {
    float yaw_rad = (float)yaw_u16 * (6.283185307f / 65536.0f);
    float vx = sinf(yaw_rad) * 3.0f;
    float vy = -44.0f;
    float vz = cosf(yaw_rad) * 3.0f;
    spawn_flying_shell00(c, actor, SHELL00_SKY_RAIN_SPEAR, world_x, sky_y, world_z, vx, vy, vz, scale, 26.0f);
}

static void fire_sky_black_rain_volley(Cpu *c, uint32_t actor, uint32_t rec, float radius, float base_deg, bool include_hunter) {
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
        float fwd_dist = cosf(ang) * radius;
        float wx = mx + ms * fwd_dist + mc * side_dist;
        float wz = mz + mc * fwd_dist - ms * side_dist;
        uint16_t spear_yaw = (uint16_t)(mon_yaw + (uint16_t)(k * 16384u));
        spawn_sky_black_rain_spear(c, actor, wx, sky_y, wz, spear_yaw, kRadialSpearScales[k]);
    }
    if (include_hunter) {
        float hx = readf32(rec + 0x1d0u);
        float hz = readf32(rec + 0x1d8u);
        find_live_hunter_pos_in_area(read8(actor + 0x1054u), &hx, &hz);
        spawn_sky_black_rain_spear(c, actor, hx, sky_y, hz, mon_yaw, 1.45f);
    }
}

/* Invokes native uEm072::spawnGroundMineAtMotionFrame (0xfba184: r0=actor, r1=0, s0=trig_frame, s1=side, s2=fwd).
 * Tar slowdown pools are registered ONLY in hook_ushellem01_init after 0xfba184's frame-gate & terrain raycast accept!
 */
static void tick_black_spike_mine_rel(Cpu *c, uint32_t actor, uint32_t rec, float prev_f, float cur_f, float trig_f, float fwd_dist, float side_dist) {
    (void)rec;
    (void)prev_f;
    if (cur_f >= trig_f - 12.0f && cur_f <= trig_f + 12.0f) {
        guest_invoke_motion3(c, RVA_SPAWN_GROUND_SPIKE_MINE, actor, 0u, trig_f, side_dist, fwd_dist);
    }
}

static void tick_black_spike_mine_at_hunter(Cpu *c, uint32_t actor, uint32_t rec, float prev_f, float cur_f, float trig_f) {
    (void)prev_f;
    if (!(cur_f >= trig_f - 12.0f && cur_f <= trig_f + 12.0f)) return;
    float mx = readf32(rec + 0x40u);
    float mz = readf32(rec + 0x48u);
    float hx = readf32(rec + 0x1d0u);
    float hz = readf32(rec + 0x1d8u);
    find_live_hunter_pos_in_area(read8(actor + 0x1054u), &hx, &hz);
    float dx = hx - mx;
    float dz = hz - mz;
    float rad = (float)read16(rec + 0x54u) * (6.283185307f / 65536.0f);
    float s = sinf(rad);
    float co = cosf(rad);
    float fwd_dist = dx * s + dz * co;
    float side_dist = dx * co - dz * s;
    guest_invoke_motion3(c, RVA_SPAWN_GROUND_SPIKE_MINE, actor, 0u, trig_f, side_dist, fwd_dist);
}

static void tick_ultimate_spike_ring(Cpu *c, uint32_t actor, uint32_t rec, float prev_f, float cur_f, float trig_f, float radius, float base_deg) {
    (void)rec;
    (void)prev_f;
    if (!(cur_f >= trig_f - 12.0f && cur_f <= trig_f + 12.0f)) return;
    for (unsigned k = 0u; k < 4u; k++) {
        float ang = (base_deg + 90.0f * (float)k) * (3.1415926535f / 180.0f);
        float side_dist = sinf(ang) * radius;
        float fwd_dist = cosf(ang) * radius;
        guest_invoke_motion3(c, RVA_SPAWN_GROUND_SPIKE_MINE, actor, 0u, trig_f, side_dist, fwd_dist);
    }
}

static void tick_ground_spike_wave_polar(
    Cpu *c, uint32_t actor, uint32_t rec,
    float prev_f, float cur_f, float trig_f,
    float dist, float deg_offset
) {
    float ang = deg_offset * (3.1415926535f / 180.0f);
    float fwd_dist = cosf(ang) * dist;
    float side_dist = sinf(ang) * dist;
    tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, trig_f, fwd_dist, side_dist);
}

/* ---- Phase 2C + 2D Custom Action Dispatcher (uEm072::slot125 0xfb28f8) ---- */

static void arm_attack_pair(Cpu *c, uint32_t actor, uint8_t htd0, uint8_t htd1, bool rearm) {
    uint32_t dummy = 0u;
    if (htd0 != 0u) {
        if (rearm) guest_invoke4(c, RVA_ATTACK_FLAG, actor, 0u, 0u, 0u, &dummy);
        guest_invoke4(c, RVA_ATTACK_EX, actor, 0u, (uint32_t)htd0, 0u, &dummy);
    }
    if (htd1 != 0u) {
        if (rearm) guest_invoke4(c, RVA_ATTACK_FLAG, actor, 1u, 0u, 0u, &dummy);
        guest_invoke4(c, RVA_ATTACK_EX, actor, 1u, (uint32_t)htd1, 0u, &dummy);
    }
}

static bool guest_is_motion_end(Cpu *c, uint32_t actor) {
    uint32_t r0 = 0u;
    if (!guest_invoke4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u, &r0)) return true;
    return r0 == 1u;
}

static void guest_end_action(Cpu *c, uint32_t actor, uint32_t rec) {
    (void)rec;
    uint32_t dummy = 0u;
    if (g_moru.pending_stage2_roar && g_moru.actor == actor &&
        !(g_act_rt.cat == 7u && g_act_rt.act == 181u)) {
        /* Seamlessly chain finished attack into 7:181 Stage-2 Crimson Liberation Roar! */
        guest_invoke4(c, RVA_SET_ACTION_NOW, actor, 7u, 181u, 0u, &dummy);
        return;
    }
    if (g_act_rt.cat == 7u && (g_act_rt.act == 181u || g_act_rt.act == 144u) &&
        g_moru.phase == MORU_PHASE_RED && g_ult_shown_actor != actor) {
        /* Guarantee one cinematic showcase of 7:158 Standing Chest-Claw Black Rain right after Stage-2 roar! */
        g_ult_shown_actor = actor;
        guest_invoke4(c, RVA_SET_ACTION_NOW, actor, 7u, 158u, 0u, &dummy);
        return;
    }
    guest_invoke4(c, RVA_UEM072_END_247, actor, 0u, 0u, 0u, &dummy);
}

static void tick_wing_slam_spike_mines(Cpu *c, uint32_t actor, uint32_t rec, float prev_f, float cur_f, uint8_t cat, uint8_t act, uint8_t shake_f) {
    if (cat != 7u || shake_f == 0u) return;
    float tf = (float)shake_f;
    if (act == 159u || act == 38u) {
        /* 7:159 (B2[97]): Scatter 3 bubbling Black-Fluid pools -> Hardening Black Spikes as Morudomunto leaps back! */
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 360.0f, -230.0f);
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 390.0f,    0.0f);
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 360.0f,  230.0f);
    } else if (act == 146u || act == 147u || act == 89u || act == 90u) {
        /* B2[60/61] Two-stage Wing-Mouth Slam leaves delayed Black-Fluid spike pool at impact! */
        float side = (act == 146u || act == 89u) ? 160.0f : -160.0f;
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 480.0f, side);
        if (g_moru.phase != MORU_PHASE_NORMAL) {
            tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 680.0f, 0.0f);
        }
    } else if (act == 150u || act == 151u) {
        /* B2[63/64] Heavy Wing-Mouth Devour Crush spawns twin delayed Black-Fluid spike pools! */
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 500.0f, -150.0f);
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 500.0f,  150.0f);
    } else if (act == 141u || act == 142u || act == 160u || act == 93u || act == 148u || act == 149u) {
        /* B2[62/65] Wide Wing-Mouth Ground Sweep leaks a Black-Fluid tar pool along the sweep arc! */
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, 440.0f, 0.0f);
    } else if (act == 143u) {
        /* 7:143 (B2[20] Behind-Tail Slam): leaks twin Black-Fluid tar pools behind Morudomunto! */
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, -380.0f, -140.0f);
        tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, tf, -380.0f,  140.0f);
    }
}

static bool run_moru_custom_action(Cpu *c, uint32_t actor) {
    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    const MoruActionSpec *sp = moru_find_action_spec(cat, act);
    if (!sp) {
        if (cat == 7u && g_act_rt.serial != 0xFFFEu && host_log && g_act_log_count < 96u) {
            g_act_log_count++;
            host_log("[MorudomuntoRuntime] WARN unmapped cat7 act %u:%u fell through to native!\n",
                     (unsigned)cat, (unsigned)act);
        }
        g_act_rt.serial = (cat == 7u) ? 0xFFFEu : 0xFFFFu;
        return false;
    }

    uint32_t rec = read32(actor + 0x1428u);
    if (rec < 0x10000u) return false;

    uint16_t serial = read16(actor + 0x73e8u);
    uint8_t step0 = read8(rec + 0x1a1u);

    if (step0 == 0u || g_act_rt.actor != actor || g_act_rt.serial != serial ||
        g_act_rt.cat != cat || g_act_rt.act != act) {
        memset(&g_act_rt, 0, sizeof(g_act_rt));
        g_act_rt.actor = actor;
        g_act_rt.serial = serial;
        g_act_rt.cat = cat;
        g_act_rt.act = act;
        step0 = 0u;
    }

    uint32_t dummy = 0u;
    float prev_f = g_act_rt.prev_f;
    float cur_f = readf32(actor + 0x500u);
    float dt = read_unit_dt(actor);

    /* Step 0: Start motion & arm initial hitboxes */
    if (step0 == 0u) {
        write8(rec + 0x1a1u, 1u);
        g_act_rt.prev_f = 0.0f;
        /* Ensure grounded terrain-following stays cleanly active (vertical height is baked into b0.y!) */
        write8(rec + 0x1bau, 0u);
        write8(rec + 0x1b9u, 1u);
        guest_invoke4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u, &dummy);
        guest_invoke4(c, RVA_STOP_MOVE, actor, 0u, 0u, 0u, &dummy);

        if (cat == 7u && act == 158u) {
            g_ult_shown_actor = actor;
        }
        refresh_moru_state(actor, false);

        uint16_t start_mot = sp->mot0;
        if (sp->kind == MORU_ACT_ROAR_TRANS && sp->mot1 != 0u && g_moru.phase == MORU_PHASE_RED) {
            start_mot = sp->mot1;
        }

        g_last_moru_mot = start_mot;
        guest_invoke_motion(c, RVA_SET_MOTION, actor, (uint32_t)start_mot, 6.0f, 0.0f);
        /* Disarm both hitbox slots cleanly on action entry before arming initial hitboxes! */
        guest_invoke4(c, RVA_ATTACK_FLAG, actor, 0u, 0u, 0u, &dummy);
        guest_invoke4(c, RVA_ATTACK_FLAG, actor, 1u, 0u, 0u, &dummy);
        arm_attack_pair(c, actor, sp->htd0_a, sp->htd0_b, false);

        if (host_log && g_act_log_count < 96u) {
            g_act_log_count++;
            host_log("[MorudomuntoRuntime] start act %u:%u -> mot=0x%03x (phase=%u htd=%u,%u)\n",
                     (unsigned)cat, (unsigned)act, (unsigned)start_mot,
                     (unsigned)g_moru.phase, (unsigned)sp->htd0_a, (unsigned)sp->htd0_b);
        }
        return true;
    }

    if (step0 == 1u) wing_open_se(actor, sp->mot0, prev_f, cur_f);
    g_act_rt.prev_f = cur_f;

    /* Kind 0 / 3: Grounded Single Clip & Transformation Roars */
    if (sp->kind == MORU_ACT_SINGLE || sp->kind == MORU_ACT_ROAR_TRANS) {
        if (sp->turn_rate != 0u && cur_f <= (float)sp->turn_end) {
            guest_invoke4(c, RVA_TURN_TO_TARGET, actor, (uint32_t)sp->turn_rate, 0u, 0u, &dummy);
        }
        if (sp->rearm_frame != 0u && !(g_act_rt.stage_flags & 1u) && cur_f >= (float)sp->rearm_frame) {
            g_act_rt.stage_flags |= 1u;
            arm_attack_pair(c, actor, sp->htd_mid_a, sp->htd_mid_b, true);
            if (sp->kind == MORU_ACT_ROAR_TRANS) {
                post_moru_common_roar_wave(c, actor);
                if (g_moru.phase == MORU_PHASE_RED) {
                    post_moru_one_shot_pel(c, actor, PEL_ID_CRIMSON_BURST);
                }
            }
        }
        tick_wing_slam_spike_mines(c, actor, rec, prev_f, cur_f, cat, act, sp->shake_frame);
        if (sp->shake_frame != 0u && !(g_act_rt.stage_flags & 2u) && cur_f >= (float)sp->shake_frame) {
            g_act_rt.stage_flags |= 2u;
            /* Use short shake (type 0) on roar so controller rumble matches 0x2A Small Roar instead of 3.5s Large Roar! */
            uint32_t shake_kind = (sp->kind == MORU_ACT_ROAR_TRANS) ? 0u : 1u;
            guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, shake_kind, 0u, &dummy);
        }
        if (guest_is_motion_end(c, actor)) {
            guest_end_action(c, actor, rec);
        }
        return true;
    }

    /* Kind 5: Canonical MHXR Ground-Erupting 3D Black-Spike Wave Moves (7:8, 7:9, 7:42, 7:50, 7:80, 7:82, 7:86, 7:88, 7:91)
     * Verified from MHXR em_actiontune00.fup (distances 200->400->600 / 400->650->550) & Gore/Shagaru 0xfba670/0xfbd764/0xfbe31c:
     * Morudomunto sends staggered Ground Black-Fluid -> 3D Black-Spike waves (地刺) erupting along the floor — ZERO aerial missiles! */
    if (sp->kind == MORU_ACT_BREATH) {
        if (cur_f >= 10.0f && cur_f <= (float)sp->turn_end) {
            guest_invoke4(c, RVA_TURN_TO_TARGET, actor, (uint32_t)sp->turn_rate, 0u, 0u, &dummy);
        }
        if (act == 9u || act == 82u) {
            /* 7:9 / 7:82 (B2[4], 181f): Advancing 3-step forward Ground Black-Spike Line (d = 320 -> 580 -> 840) */
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 68.0f, 320.0f, 0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 78.0f, 580.0f, 0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 88.0f, 840.0f, 0.0f);
        } else if (act == 42u || act == 8u || act == 88u) {
            /* 7:42 / 7:8 / 7:88 (B2[50], 361f): Sweeping Left -> Center -> Right 3-Lane Ground Black-Spike Fan */
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f,  94.0f, 350.0f, -24.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 104.0f, 640.0f, -24.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 134.0f, 380.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 144.0f, 690.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 174.0f, 350.0f,  24.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 184.0f, 640.0f,  24.0f);
        } else if (act == 50u || act == 80u || act == 91u) {
            /* 7:50 / 7:80 / 7:91 (B2[6], 325f): Center -> Left -> Right Advancing Ground Black-Spike Barrage */
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 114.0f,  380.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 124.0f,  700.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 134.0f, 1020.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 148.0f,  420.0f, -22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 158.0f,  760.0f, -22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 198.0f,  420.0f,  22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 208.0f,  760.0f,  22.0f);
        } else {
            /* 7:86 (B2[6], 325f): Wide Left -> Center -> Right Advancing Ground Black-Spike Barrage */
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 114.0f,  380.0f, -22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 124.0f,  700.0f, -22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 134.0f, 1020.0f, -22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 148.0f,  420.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 158.0f,  760.0f,   0.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 198.0f,  420.0f,  22.0f);
            tick_ground_spike_wave_polar(c, actor, rec, prev_f, cur_f, 208.0f,  760.0f,  22.0f);
        }
        if (guest_is_motion_end(c, actor)) {
            guest_end_action(c, actor, rec);
        }
        return true;
    }

    /* Kind 1: B2[66->67->68] / B2[70->71->72] / B2[74->75->76] Backjump Takeoff -> Swoop -> Crash
     * Vertical arc (314.7 -> 780 -> 511.1 -> 314.0) is baked directly into hip bone b0.y with root.y = 0,
     * so actor pos.y stays on the real sloped terrain with smooth crossfades and ZERO mid-air stops! */
    if (sp->kind == MORU_ACT_SWOOP_3PART) {
        if (step0 == 1u) {
            if (sp->turn_rate != 0u && cur_f <= (float)sp->turn_end) {
                guest_invoke4(c, RVA_TURN_TO_TARGET, actor, (uint32_t)sp->turn_rate, 0u, 0u, &dummy);
            }
            if (cur_f >= 15.0f && guest_is_motion_end(c, actor)) {
                if (sp->loop_frames == 0u) {
                    write8(rec + 0x1a1u, 3u);
                    g_act_rt.stage_flags &= ~4u;
                    g_act_rt.prev_f = 0.0f;
                    g_last_moru_mot = sp->mot2;
                    guest_invoke_motion(c, RVA_SET_MOTION, actor, (uint32_t)sp->mot2, 5.0f, 0.0f);
                    arm_attack_pair(c, actor, sp->htd_end_a, sp->htd_end_b, true);
                } else {
                    write8(rec + 0x1a1u, 2u);
                    g_act_rt.loop_elapsed = 0.0f;
                    g_act_rt.prev_f = 0.0f;
                    g_last_moru_mot = sp->mot1;
                    guest_invoke_motion(c, RVA_SET_MOTION_LOOP, actor, (uint32_t)sp->mot1, 5.0f, 0.0f);
                    arm_attack_pair(c, actor, sp->htd_mid_a, sp->htd_mid_b, true);
                }
            }
            return true;
        }
        if (step0 == 2u) {
            g_act_rt.loop_elapsed += dt;
            guest_invoke4(c, RVA_TURN_TO_TARGET, actor, 0x90u, 0u, 0u, &dummy);
            if (g_act_rt.loop_elapsed >= (float)sp->loop_frames) {
                write8(rec + 0x1a1u, 3u);
                g_act_rt.stage_flags &= ~4u;
                g_act_rt.prev_f = 0.0f;
                g_last_moru_mot = sp->mot2;
                guest_invoke_motion(c, RVA_SET_MOTION, actor, (uint32_t)sp->mot2, 5.0f, 0.0f);
                arm_attack_pair(c, actor, sp->htd_end_a, sp->htd_end_b, true);
            }
            return true;
        }
        if (sp->shake_frame != 0u) {
            tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, 54.0f, 400.0f, 0.0f);
            tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, 54.0f, 700.0f, 0.0f);
            if (!(g_act_rt.stage_flags & 4u) && cur_f >= 54.0f) {
                g_act_rt.stage_flags |= 4u;
                guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 2u, 0u, &dummy);
            }
        }
        if (cur_f >= 15.0f && guest_is_motion_end(c, actor)) {
            guest_end_action(c, actor, rec);
        }
        return true;
    }

    /* Kind 2: Canonical 2-Part Ground-Crouch -> 3-Flap Sky Climb -> 34m Dive: B2[77->78] & B2[79->80] (7:154/155/137/139/162/163)
     * convert_lmt.py bakes 0.00mm-exact hip height continuity: B2[77/79]@f0=314.70 (ground) -> f32=113.83 (crouch) ->
     * f192=1105.60/1110.94 -> B2[78/80]@f0=1105.60/1110.94 -> f354=314.35/314.47, with ZERO horizontal rush or mid-air stop! */
    if (sp->kind == MORU_ACT_SKY_DIVE_3PART) {
        if (step0 == 1u) {
            if (cur_f <= 120.0f) {
                guest_invoke4(c, RVA_TURN_TO_TARGET, actor, (uint32_t)sp->turn_rate, 0u, 0u, &dummy);
            }
            if (cur_f >= 15.0f && guest_is_motion_end(c, actor)) {
                write8(rec + 0x1a1u, 3u);
                g_act_rt.stage_flags &= ~4u;
                g_act_rt.prev_f = 0.0f;
                g_last_moru_mot = sp->mot2;
                guest_invoke_motion(c, RVA_SET_MOTION, actor, (uint32_t)sp->mot2, 6.0f, 0.0f);
                arm_attack_pair(c, actor, sp->htd_end_a, sp->htd_end_b, true);
            }
            return true;
        }
        if (sp->shake_frame != 0u) {
            float side = (sp->mot2 == 0x024Eu) ? -200.0f : 200.0f;
            tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, (float)sp->shake_frame, 360.0f, side);
            tick_black_spike_mine_rel(c, actor, rec, prev_f, cur_f, (float)sp->shake_frame, 660.0f, 0.0f);
            if (!(g_act_rt.stage_flags & 4u) && cur_f >= (float)sp->shake_frame) {
                g_act_rt.stage_flags |= 4u;
                guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 2u, 0u, &dummy);
            }
        }
        if (cur_f >= 15.0f && guest_is_motion_end(c, actor)) {
            guest_end_action(c, actor, rec);
        }
        return true;
    }

    /* Kind 4: 7:158 B2[84] (756f) Canonical Two-Phase Standing Chest-Claw ->「黒い雨」(Black Rain) Ultimate!
     *   - Phase A (f178, f314, f434): Upright 仁王立 chest-tears spraying Black Fluid high into the sky (PEL 2301)
     *     + close-range chest burst hitboxes (130, 132) + Crimson Burst @ f434.
     *   - Phase B (em_actiontune00.fup exact frames 520..615): Continuous arena-wide + hunter-tracking「黒い雨」(Black Rain)
     *     pouring down from the sky across r=400..1450, coating the arena in viscous Black-Fluid tar pools (0.35x slow)
     *     that harden into 3D metal spikes (Bleed), concluding with f614 landing slam (133)!
     */
    if (sp->kind == MORU_ACT_ULTIMATE) {
        if (cur_f <= (float)sp->turn_end) {
            guest_invoke4(c, RVA_TURN_TO_TARGET, actor, (uint32_t)sp->turn_rate, 0u, 0u, &dummy);
        }

        /* Phase A: 3 Upright Chest-Claw Skyward Sprays (f178, f314, f434) launching 3D Black-Fluid sky fountains! */
        if (!(g_act_rt.stage_flags & (1u << 0)) && cur_f >= 178.0f) {
            g_act_rt.stage_flags |= (1u << 0);
            arm_attack_pair(c, actor, sp->htd_mid_a, sp->htd_mid_b, true);
            post_moru_one_shot_pel(c, actor, PEL_ID_SPIKE_RAIN_SKY);
            spawn_chest_sky_fountain(c, actor, rec);
            guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 1u, 0u, &dummy);
        }
        if (!(g_act_rt.stage_flags & (1u << 1)) && cur_f >= 314.0f) {
            g_act_rt.stage_flags |= (1u << 1);
            arm_attack_pair(c, actor, sp->htd_mid_a, sp->htd_mid_b, true);
            post_moru_one_shot_pel(c, actor, PEL_ID_SPIKE_RAIN_SKY);
            spawn_chest_sky_fountain(c, actor, rec);
            guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 1u, 0u, &dummy);
        }
        if (!(g_act_rt.stage_flags & (1u << 2)) && cur_f >= 434.0f) {
            g_act_rt.stage_flags |= (1u << 2);
            arm_attack_pair(c, actor, sp->htd_mid_a, sp->htd_mid_b, true);
            post_moru_one_shot_pel(c, actor, PEL_ID_CRIMSON_BURST);
            post_moru_one_shot_pel(c, actor, PEL_ID_SPIKE_RAIN_SKY);
            spawn_chest_sky_fountain(c, actor, rec);
            guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 2u, 0u, &dummy);
        }
        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 434.0f, 360.0f, 45.0f);

        /* Overhead Sky-Falling「黒い雨」(Black Rain) Downpour aligned to MHXR em_actiontune00.fup (+520..+612):
         *   - 2 buildup salvos right after the 3rd chest tear (f465, f495)
         *   - All 15 canonical MHXR Phase-B salvos [520,530,535,540,550,555,560,570,575,580,590,595,600,610,615]
         *     spanning inner/mid/outer radii 420..1920 (~20m) with 1.05x..1.75x spear scale variance (75 solid 3D spears)! */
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
                /* One rain bed on entry, not a request for every spear. */
                if (w == 0u) moru_se(actor, SE_RAIN, actor + 0x40u);
                fire_sky_black_rain_volley(c, actor, rec, kSkyRainWaves[w].radius, kSkyRainWaves[w].deg, kSkyRainWaves[w].track_hunter);
                if ((w % 3u) == 0u) {
                    post_moru_one_shot_pel(c, actor, PEL_ID_SPIKE_RAIN_SKY);
                    guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 1u, 0u, &dummy);
                }
            }
        }

        /* 7 staggered Black Rain ground-impact salvos matching em_actiontune00.fup [520..615] */
        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 520.0f,  460.0f,  0.0f);
        tick_black_spike_mine_at_hunter(c, actor, rec, prev_f, cur_f, 520.0f);

        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 535.0f,  840.0f, 45.0f);

        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 550.0f, 1180.0f, 22.5f);
        tick_black_spike_mine_at_hunter(c, actor, rec, prev_f, cur_f, 550.0f);

        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 565.0f,  640.0f, 67.5f);

        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 580.0f,  980.0f, 15.0f);
        tick_black_spike_mine_at_hunter(c, actor, rec, prev_f, cur_f, 580.0f);

        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 595.0f, 1380.0f, 52.5f);

        tick_ultimate_spike_ring(c, actor, rec, prev_f, cur_f, 610.0f,  540.0f, 35.0f);
        tick_black_spike_mine_at_hunter(c, actor, rec, prev_f, cur_f, 610.0f);

        /* Landing slam (f614) */
        if (!(g_act_rt.stage_flags & (1u << 6)) && cur_f >= 614.0f) {
            g_act_rt.stage_flags |= (1u << 6);
            arm_attack_pair(c, actor, sp->htd_end_a, 0u, true);
            guest_invoke4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 2u, 0u, &dummy);
        }
        if (guest_is_motion_end(c, actor)) {
            guest_end_action(c, actor, rec);
        }
        return true;
    }

    return false;
}

/* ---- Hook Entry Points ---- */

static void hook_uem072_update_119(Cpu *c) {
    uint32_t actor = c->r[0];
    if (!is_moru_actor(actor)) {
        forward_original(c, RVA_UEM072_UPDATE_119);
        return;
    }
    /* Execute ONLY uEm072::slot119's dataset-sync prologue (0xfb19b8..0xfb19dc: selectDataSet) and
     * completely skip 0xfb19e0..0xfb2404 (passive hunter Frenzy Virus infection + frenzy puddles + random mines)! */
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u) {
        uint32_t is_alt = ((read8(rec + 0x1bau) | 2u) == 3u) ? 1u : 0u;
        uint32_t dummy = 0u;
        guest_invoke4(c, RVA_SELECT_DATASET, actor, is_alt, 0u, 0u, &dummy);
    }
    suppress_shagaru_frenzy_controllers(actor);
    refresh_moru_state(actor, true);
    tick_moru_tar_puddle_timers(actor);
    queue_stage2_roar_if_pending(c, actor);
    sync_moru_hitzones(c, actor);
    sync_moru_persistent_aura(c, actor);
    /* Frame-locked trigger for hook_set_motion remapped native roars (1:3 / 1:20 / 16:x):
     * Wait for actual LMT animation frame cur_f >= 55.0f (same roar peak frame as MORU_ACT_ROAR_TRANS
     * in moru_action_table.h) instead of raw 60fps tick count, so shockwave stays FPS-independent! */
    if (g_native_roar_armed) {
        if (g_last_moru_mot != 0x0251u && g_last_moru_mot != 0x0252u) {
            g_native_roar_armed = false;
        } else {
            float cur_f = readf32(actor + 0x500u);
            if (cur_f >= 55.0f) {
                g_native_roar_armed = false;
                post_moru_common_roar_wave(c, actor);
            }
        }
    }
    if (g_roar_wave_ttl_f > 0.0f) {
        g_roar_wave_ttl_f -= read_unit_dt(actor);
        if (g_roar_wave_ttl_f <= 0.0f) {
            stop_moru_common_roar_wave(c);
        }
    }
}

static void hook_uplayerquest_latemove(Cpu *c) {
    uint32_t pl = c->r[0];
    unsigned matched_slot = 0xFFu;
    if (is_active_moru_quest() && pl >= 0x10000u && writable_span(pl, 0x3300u)) {
        for (unsigned s = 0u; s < 4u; s++) {
            if (resolve_hunter_unit(s) == pl) {
                matched_slot = s;
                break;
            }
        }
        if (matched_slot < 4u) {
            uint8_t moru_area = read8(g_moru.actor + 0x1054u);
            uint8_t pl_area = read8(pl + 0x1054u);
            uint32_t fsm = read32(pl + 0x13c4u);
            uint16_t pl_act_cat = (fsm >= 0x10000u) ? (uint16_t)read8(fsm + 0x4d4u) : 0u;
            float cur_x = readf32(pl + 0x40u);
            float cur_y = readf32(pl + 0x44u);
            float cur_z = readf32(pl + 0x48u);
            if (pl_area == moru_area) {
                float drag_x = cur_x;
                float drag_z = cur_z;
                /* Damp horizontal displacement integrated during uPlayerQuest::move (vt+0x24 = 0x29b65c:
                 * walk 0x2c0314, sprint 0x2c0b54, weapon root-motion 0x53a5bc) before lateMove runs! */
                if (moru_apply_tar_drag_step(&g_tar_pools, matched_slot, pl, pl_area, pl_act_cat,
                                             cur_x, cur_y, cur_z, &drag_x, &drag_z)) {
                    float sx = drag_x - cur_x;
                    float sz = drag_z - cur_z;
                    writef32(pl + 0x40u, drag_x);
                    writef32(pl + 0x48u, drag_z);
                    /* When [pl+0x3274] == 0, skeleton calc (vt+0xc8) already ran at 0x29c24c in vt+0x24;
                     * apply Capcom's exact 0x29c6cc..0x29c758 bone-matrix translation shift so mesh matches [pl+0x40..0x48]! */
                    if (read8(pl + 0x3274u) == 0u) {
                        writef32(pl + 0xe0u, readf32(pl + 0xe0u) + sx);
                        writef32(pl + 0xe8u, readf32(pl + 0xe8u) + sz);
                        uint32_t nbones = read32(pl + 0x490u);
                        uint32_t bbuf = read32(pl + 0x494u);
                        if (nbones > 0u && nbones <= 256u && bbuf >= 0x10000u && writable_span(bbuf, nbones * 0xa0u)) {
                            for (uint32_t b = 0u; b < nbones; b++) {
                                uint32_t moff = bbuf + 0x40u + 0xa0u * b;
                                writef32(moff + 0u, readf32(moff + 0u) + sx);
                                writef32(moff + 8u, readf32(moff + 8u) + sz);
                            }
                        }
                    }
                }
                /* Also scale lateMove's own +0x1040/+0x2fe0 additive channels when [pl+0x3274]==0 && [pl+0x1050]!=0 (0x29c628..0x29c6a8) */
                if (read8(pl + 0x3274u) == 0u && read8(pl + 0x1050u) != 0u &&
                    !moru_is_tar_immune_pl_action(pl_act_cat) &&
                    moru_tar_pools_contains(&g_tar_pools, pl_area, readf32(pl + 0x40u), cur_y, readf32(pl + 0x48u))) {
                    writef32(pl + 0x1040u, readf32(pl + 0x1040u) * MORU_TAR_DRAG_FACTOR);
                    writef32(pl + 0x1048u, readf32(pl + 0x1048u) * MORU_TAR_DRAG_FACTOR);
                    writef32(pl + 0x2fe0u, readf32(pl + 0x2fe0u) * MORU_TAR_DRAG_FACTOR);
                    writef32(pl + 0x2fe8u, readf32(pl + 0x2fe8u) * MORU_TAR_DRAG_FACTOR);
                }
            } else {
                MoruHunterTarTrack *ht = &g_tar_pools.hunters[matched_slot];
                ht->player = pl;
                ht->area = pl_area;
                ht->valid = true;
                ht->prev_x = cur_x;
                ht->prev_z = cur_z;
            }
        }
    }
    forward_original(c, RVA_UPLAYERQUEST_LATEMOVE);
    if (matched_slot < 4u && writable_span(pl + 0x40u, 12u) && g_tar_pools.hunters[matched_slot].valid) {
        g_tar_pools.hunters[matched_slot].prev_x = readf32(pl + 0x40u);
        g_tar_pools.hunters[matched_slot].prev_z = readf32(pl + 0x48u);
    }
}

static void hook_shell00_init(Cpu *c) {
    uint32_t sh = c->r[0];
    uint32_t req = c->r[1];
    MoruSh00LaunchSpec matched = {0};
    if (is_active_moru_quest() && sh >= 0x10000u && req >= 0x10000u) {
        for (unsigned i = 0u; i < MORU_SH00_RING_CAP; i++) {
            if (g_sh00_ring[i].valid && g_sh00_ring[i].req == req && read32(req + 0x0cu) == g_moru.actor) {
                matched = g_sh00_ring[i];
                g_sh00_ring[i].valid = false;
                break;
            }
        }
    }
    forward_original(c, RVA_SHELL00_INIT);
    if (matched.valid && c->r[0] != 0u && writable_span(sh, 0x1660u)) {
        writef32(sh + 0x40u, matched.wx);
        writef32(sh + 0x44u, matched.wy);
        writef32(sh + 0x48u, matched.wz);
        writef32(sh + 0x1000u, matched.wx);
        writef32(sh + 0x1004u, matched.wy);
        writef32(sh + 0x1008u, matched.wz);
        writef32(sh + 0x1010u, matched.vx);
        writef32(sh + 0x1014u, matched.vy);
        writef32(sh + 0x1018u, matched.vz);
        writef32(sh + 0x1020u, 0.0f);
        writef32(sh + 0x1024u, 0.0f);
        writef32(sh + 0x1028u, 0.0f);
        float horiz = sqrtf(matched.vx * matched.vx + matched.vz * matched.vz);
        uint16_t pitch_u16 = (uint16_t)(int32_t)floorf(atan2f(-matched.vy, horiz) * (32768.0f / 3.1415926535f) + 0.5f);
        uint16_t yaw_u16   = (uint16_t)(int32_t)floorf(atan2f(matched.vx, matched.vz) * (32768.0f / 3.1415926535f) + 0.5f);
        if (matched.is_sky_spear) {
            /* em152_000.mod sharp spike tips point along +Y; lock pitch auto-update (0x3fa5a4 bit 0x40)
             * and rotate 180 deg around X (0x8000) so solid 3D Black Spears plunge tip-first straight down (-Y)! */
            write8(sh + 0x15e8u, (uint8_t)(read8(sh + 0x15e8u) | 0x40u));
            write32(sh + 0xfe8u, 0x8000u);
        } else {
            write32(sh + 0xfe8u, (uint32_t)pitch_u16);
        }
        write32(sh + 0xfecu, (uint32_t)yaw_u16);
        write32(sh + 0xff0u, 0u);
        writef32(sh + 0x15fcu, matched.lifetime);
        writef32(sh + 0x162cu, matched.lifetime);
        write32(sh + 0x15e0u, 0xFFFFFFFFu);
    }
}

static MoruSpikeShellTracker *find_spike_tracker(uint32_t sh) {
    for (unsigned i = 0u; i < MORU_SPIKE_SHELL_CAP; i++) {
        if (g_spike_shells[i].sh == sh) return &g_spike_shells[i];
    }
    return NULL;
}

static MoruSpikeShellTracker *alloc_spike_tracker(uint32_t sh) {
    for (unsigned i = 0u; i < MORU_SPIKE_SHELL_CAP; i++) {
        if (g_spike_shells[i].sh == 0u) {
            memset(&g_spike_shells[i], 0, sizeof(g_spike_shells[i]));
            g_spike_shells[i].sh = sh;
            return &g_spike_shells[i];
        }
    }
    memset(&g_spike_shells[0], 0, sizeof(g_spike_shells[0]));
    g_spike_shells[0].sh = sh;
    return &g_spike_shells[0];
}

static void hook_ushellem01_init(Cpu *c) {
    uint32_t sh = c->r[0];
    uint32_t req = c->r[1];
    /* GU recycles the shell object, including across monster types. */
    MoruSpikeShellTracker *previous = find_spike_tracker(sh);
    if (previous) memset(previous, 0, sizeof(*previous));
    bool is_moru_ground_spike = false;
    if (is_active_moru_quest() && sh >= 0x10000u && req >= 0x10000u) {
        uint32_t launcher = read32(req + 0x04u);
        uint32_t sh01_launcher = read32(g_moru.actor + 0xcac8u);
        if (sh01_launcher != 0u && launcher == sh01_launcher && read8(req + 8u) == 1u && read32(req + 0x0cu) == g_moru.actor) {
            is_moru_ground_spike = true;
        }
    }
    forward_original(c, RVA_USHELLEM01_INIT);
    if (is_moru_ground_spike && c->r[0] != 0u && writable_span(sh, 0x1660u) && read8(sh + 0x04u) == 1u) {
        alloc_spike_tracker(sh)->setup = req;
        /* Enable native 0x3fc010 Stage-0 -> Stage-1 EFX transition (bit 0x20 @ +0x15ec), keep +0x15ed bit 0 OFF
         * so 0x3fbd04 never auto-rearms an invisible hitbox, and configure 75f Stage-0 liquid pool + 150f Stage-1 3D spikes! */
        write8(sh + 0x15ecu, (uint8_t)(read8(sh + 0x15ecu) | 0x20u));
        write8(sh + 0x15edu, (uint8_t)(read8(sh + 0x15edu) & (uint8_t)~0x01u));
        if (readf32(sh + 0x13bcu) < 0.5f) {
            writef32(sh + 0x13bcu, 1.0f);
        }
        writef32(sh + 0x140cu, -100.0f);
        writef32(sh + 0x1614u, 225.0f);
        writef32(sh + 0x1618u, 0.0f);
        writef32(sh + 0x1404u, 75.0f);
        writef32(sh + 0x1408u, 150.0f);
        if (read32(sh + 0x1624u) != 0u) {
            moru_se(g_moru.actor, SE_PRE_SKEWER, sh + 0x40u);
            moru_tar_pools_spawn(&g_tar_pools, read8(sh + 0x1054u),
                                 readf32(sh + 0x40u), readf32(sh + 0x44u), readf32(sh + 0x48u),
                                 MORU_TAR_POOL_STAGE0_FRAMES);
        }
    }
}

static void stop_spike_layers(uint32_t sh) {
    typedef uint32_t (*StopEfx)(uint32_t, uint32_t, uint32_t);
    for (uint32_t off = 0x1624u; off <= 0x162cu; off += 4u) {
        uint32_t eff = read32(sh + off);
        if (eff) {
            ((StopEfx)(MAIN + RVA_USHELLEM_STOP_EFX))(sh, eff, 1u);
            write32(sh + off, 0u);
        }
    }
}

static MoruSpikeShellTracker *owned_spike(uint32_t sh) {
    if (!writable_span(sh, 0x1660u) || !is_active_moru_quest()) return NULL;
    MoruSpikeShellTracker *tr = find_spike_tracker(sh);
    if (tr && (read32(sh + 0x136cu) != tr->setup ||
               read32(tr->setup + 12u) != g_moru.actor)) {
        memset(tr, 0, sizeof(*tr));
        return NULL;
    }
    return tr;
}

/* Oroshi's post_pillar_main, using the same GU shell request ABI as 3FC010.
 * Submit while the mine is still live. GU 3FBB30 owns the resulting +1630
 * handle through state FE and releases the shell when all four layers end. */
static uint32_t post_spike_exit(uint32_t sh) {
    static const uint32_t exit_pair[2] = {0u, 2303u};
    typedef uint32_t (*Request)(uint32_t);
    typedef void (*Context)(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,int);
    typedef uint32_t (*Post)(uint32_t,const uint32_t *,uint32_t);
    _Alignas(16) uint32_t storage[56] = {0};
    uint32_t req = (uint32_t)storage;
    ((Request)(MAIN + RVA_CEFFECTREQ_INIT))(req);
    uint32_t model = ((Request)read32(read32(sh) + 304u))(sh);
    ((Context)(MAIN + 0x4a1d34u))(sh, req, model, 0, read8(sh + 0x1054u), sh + 0x40u, -1);
    uint32_t handle = ((Post)(MAIN + 0x4a1e50u))(sh, exit_pair, req);
    ((Request)(MAIN + 0x40b50u))(req);
    return handle;
}

static void hook_ushellem01_finish(Cpu *c) {
    uint32_t sh = c->r[0];
    MoruSpikeShellTracker *tr = owned_spike(sh);
    if (!tr) {
        forward_original(c, RVA_USHELLEM01_FINISH);
        return;
    }
    bool forced = c->r[1] != 0u;
    bool active = read8(sh + 4u) == 1u;
    bool timed = false;
    if (!forced && active && tr->hardened) {
        float age = readf32(sh + 0x1618u);
        float life = readf32(sh + 0x1614u);
        /* 3FBCB4 and 3FC140 both tail-call slot 82 with zero. Never
         * suppress owner loss, even when a standing layer is still live. */
        typedef uint32_t (*OwnerLive)(uint32_t);
        if (((OwnerLive)(MAIN + 0x4a1ba4u))(sh)) {
            if (age < life && read32(sh + 0x162cu) != 0u) {
                if (tr->rearm_countdown <= 0.0f) tr->rearm_countdown = 22.5f;
                return;
            }
            timed = age >= life;
        }
    }
    moru_tar_pools_remove_at(&g_tar_pools, read8(sh + 0x1054u),
                             readf32(sh + 0x40u), readf32(sh + 0x48u));
    write8(sh + 0x13adu, 0u);
    if (forced || !active) {
        if (forced) memset(tr, 0, sizeof(*tr));
        forward_original(c, RVA_USHELLEM01_FINISH);
        return;
    }
    tr->hardened = false;
    tr->rearm_countdown = 0.0f;
    tr->fadeout_frames = timed ? 0u : 36u;
    if (timed) {
        /* XR Shell053 23910E0 stops the standing model before 2391180
         * posts fragments. Keep GU's stop for the other two layers and
         * for a missing observer. Do not stop a released handle twice. */
        uint32_t standing = read32(sh + 0x162cu);
        if (standing && moru_stop_spike(sh, standing))
            write32(sh + 0x162cu, 0u);
        stop_spike_layers(sh);
        uint32_t burst = post_spike_exit(sh);
        uint32_t saved = read32(sh + 0x15d4u);
        write32(sh + 0x15d4u, 0u);
        forward_original(c, RVA_USHELLEM01_FINISH);
        write32(sh + 0x15d4u, saved);
        write32(sh + 0x1630u, burst);
        tr->retry_exit = !burst;
        moru_se(g_moru.actor, SE_SKEWER_END, sh + 0x40u);
        return;
    }
    forward_original(c, RVA_USHELLEM01_FINISH);
}

static void hook_ushellem01_move(Cpu *c) {
    uint32_t sh = c->r[0];
    MoruSpikeShellTracker *tr = owned_spike(sh);
    /* 40978 may reject a request at the particle limit. Retry only a
     * rejected burst, before FE can recycle the shell, without replaying SE. */
    if (tr && tr->retry_exit && read8(sh + 4u) == 0xfeu) {
        tr->retry_exit = false;
        typedef uint32_t (*OwnerLive)(uint32_t);
        if (!read32(sh + 0x1630u) && ((OwnerLive)(MAIN + 0x4a1ba4u))(sh))
            write32(sh + 0x1630u, post_spike_exit(sh));
    }
    forward_original(c, RVA_USHELLEM01_MOVE);
    if (!tr || tr->sh != sh) return;

    uint8_t st = read8(sh + 0x04u);
    if (st != 1u) {
        /* A rejected burst retains only the retry, never the old model. */
        if (st == 0xFEu && tr->retry_exit) return;
        if (st == 0xFEu && tr->fadeout_frames > 0u) {
            bool any_efx = (read32(sh + 0x1624u) != 0u) || (read32(sh + 0x1628u) != 0u) || (read32(sh + 0x162cu) != 0u);
            if (any_efx && --tr->fadeout_frames == 0u) stop_spike_layers(sh);
            if (any_efx && tr->fadeout_frames) return;
        }
        memset(tr, 0, sizeof(*tr));
        return;
    }

    /* GU uses >life. An exact landing on the last tick must also take
     * the same finish path, before a contact can end the shell silently. */
    if (tr->hardened && readf32(sh + 0x1618u) >= readf32(sh + 0x1614u)) {
        Cpu finish = *c;
        finish.r[0] = sh;
        finish.r[1] = 0u;
        hook_ushellem01_finish(&finish);
        return;
    }

    if (!tr->hardened) {
        if (read32(sh + 0x15d0u) == 0u) {
            /* Native 0x3fc010 executed the Stage-0 -> Stage-1 transition: end Stage-0 tar drag immediately! */
            moru_tar_pools_remove_at(&g_tar_pools, read8(sh + 0x1054u),
                                     readf32(sh + 0x40u), readf32(sh + 0x48u));
            if (read32(sh + 0x162cu) != 0u) {
                tr->hardened = true;
                moru_track_spike(sh, read32(sh + 0x162cu));
                moru_se(g_moru.actor, SE_SKEWER, sh + 0x40u);
                tr->rearm_countdown = 0u;
            } else {
                /* PEL 91 was rejected / failed to spawn: clear +0x15ed bit 0 & +0x13ad and terminate shell immediately! */
                write8(sh + 0x15edu, (uint8_t)(read8(sh + 0x15edu) & (uint8_t)~0x01u));
                write8(sh + 0x13adu, 0u);
                memset(tr, 0, sizeof(*tr));
                uint32_t dummy = 0u;
                guest_invoke4(c, RVA_USHELLEM01_FINISH, sh, 1u, 0u, 0u, &dummy);
                return;
            }
        } else if (read32(sh + 0x1624u) != 0u) {
            /* Stage 0 (frames 0..74): keep tar slowdown refreshed at the shell's raycasted world position */
            moru_tar_pools_spawn(&g_tar_pools, read8(sh + 0x1054u),
                                 readf32(sh + 0x40u), readf32(sh + 0x44u), readf32(sh + 0x48u), 4.0f);
        }
    }

    if (tr->hardened && readf32(sh + 0x1408u) > 1.0f && readf32(sh + 0x1618u) < 224.0f) {
        if (readf32(sh + 0x13bcu) < 0.5f) {
            writef32(sh + 0x13bcu, 1.0f);
        }
        writef32(sh + 0x140cu, -100.0f);
        write8(sh + 0x13adu, 1u);
        if (tr->rearm_countdown > 0.0f) {
            tr->rearm_countdown -= read_unit_dt(sh);
            if (tr->rearm_countdown <= 0.0f) {
                tr->rearm_countdown = 0.0f;
                write8(sh + 0x13aeu, 0u);
                write16(sh + 0x13dcu, (uint16_t)(read16(sh + 0x13dcu) + 0x1993u));
            }
        }
    }
}

static void hook_shagaru_mine_plant(Cpu *c) {
    if (is_moru_actor(c->r[0])) return;
    forward_original(c, RVA_SHAGARU_MINE_PLANT);
}

static void hook_shagaru_mine_cat2(Cpu *c) {
    if (is_moru_actor(c->r[0])) return;
    forward_original(c, RVA_SHAGARU_MINE_CAT2);
}

static void hook_shagaru_mine_cat3(Cpu *c) {
    if (is_moru_actor(c->r[0])) return;
    forward_original(c, RVA_SHAGARU_MINE_CAT3);
}

/* FC520C calls this Em072 Shell00 child producer on impact. The caller
 * ignores r0 and continues its own impact effects at FC5224. Block only
 * Shagaru children from our spears, before a request is allocated. */
static void hook_spike_child(Cpu *c) {
    typedef uint32_t (*Owner)(uint32_t);
    if (is_active_moru_quest() &&
        ((Owner)(MAIN + 0x4a1b6cu))(c->r[0]) == g_moru.actor) {
        c->r[0] = 0;
        return;
    }
    forward_original(c, RVA_SPIKE_CHILD);
}

static void hook_attack_ex(Cpu *c) {
    uint32_t actor = c->r[0];
    if (!g_in_guest_call && is_moru_actor(actor)) {
        uint32_t htd_idx = c->r[2];
        /* Rows 8 and 9 are the ONLY roar-stun hitboxes (react=0x2B). Never allow any native C++ caller
         * to roar-stun the hunter unless Morudomunto is actually playing its roar motion 0x0251 or 0x0252! */
        if ((htd_idx == 8u || htd_idx == 9u) &&
            g_last_moru_mot != 0x0251u && g_last_moru_mot != 0x0252u) {
            c->r[0] = 0u;
            return;
        }
    }
    forward_original(c, RVA_ATTACK_EX);
}

/* Slot 78 also handles common PELs. Only 6FF74 returns at 70014.
 * Preserve the request and context on the stack through moru_boundary_call. */
static void hook_post_efx(Cpu *c) {
    if (c->r[14] == MAIN + 0x70014u && !g_in_guest_call && is_moru_actor(c->r[0])) {
        c->r[0] = 0;
        return;
    }
    moru_boundary_call(c, moru_originals[18]);
}

static void hook_cam_shake_joint(Cpu *c) {
    uint32_t actor = c->r[0];
    if (!g_in_guest_call && is_moru_actor(actor) &&
        (g_last_moru_mot == 0x0251u || g_last_moru_mot == 0x0252u)) {
        /* Clamp native 1:3 Shagaru Large Roar camera shake/rumble (3500ms) down to type 0u! */
        c->r[2] = 0u;
    }
    forward_original(c, RVA_CAM_SHAKE_JOINT);
}

static void hook_set_motion(Cpu *c) {
    uint32_t actor = c->r[0];
    if (!g_in_guest_call && is_moru_actor(actor)) {
        uint8_t cat = read8(actor + 0x73e0u);
        uint8_t act = read8(actor + 0x73e1u);
        uint16_t mot = (uint16_t)(c->r[1] & 0xFFFFu);
        /* 0xfb553c (cat 2 discovery roar) and 0xfc122c (cat 16 native enrage roar) both set actor+0xb5f8=3 and pass mot=0x0005,
         * while 0xfb5794 passes mot=0x001f, 0xfb5bdc passes mot=0x005c, and 0xfbeee4 passes mot=0x0402! */
        bool is_roar_0005 = (mot == 0x0005u) &&
                            (read8(actor + 0xb5f8u) == 3u || cat == 16u ||
                             (cat == 1u && act >= 20u && act <= 23u) ||
                             (cat == 13u && (act == 9u || act == 11u)));
        bool is_native_roar_act = (cat == 1u && act >= 20u && act <= 23u) ||
                                  (cat == 13u && (act == 9u || act == 11u)) ||
                                  (cat == 16u);
        bool is_broken_roar_mot = is_roar_0005 ||
                                  (mot == 0x001bu || mot == 0x001cu || mot == 0x001fu ||
                                   mot == 0x005cu || mot == 0x005fu ||
                                   mot == 0x0402u || mot == 0x040cu || mot == 0x0418u);
        if ((is_native_roar_act && mot != 0x0002u) || is_broken_roar_mot) {
            uint16_t roar_mot = (g_moru.phase == MORU_PHASE_RED) ? 0x0252u : 0x0251u;
            c->r[1] = roar_mot;
            g_last_moru_mot = roar_mot;
            g_native_roar_armed = true;
            if (host_log && g_act_log_count < 96u) {
                g_act_log_count++;
                host_log("[MorudomuntoRuntime] remap native roar %u:%u mot 0x%03x -> 0x%03x\n",
                         (unsigned)cat, (unsigned)act, (unsigned)mot, (unsigned)roar_mot);
            }
        }
        g_last_moru_mot = (uint16_t)(c->r[1] & 0xFFFFu);
        refresh_moru_state(actor, false);
    }
    forward_original(c, RVA_SET_MOTION);
}

static void hook_set_sub_motion(Cpu *c) {
    uint32_t actor = c->r[0];
    if (is_moru_actor(actor) && (c->r[1] & 0xFFFFu) == 0x005fu) {
        /* Prevent 0xfb5c4c (1:20/21 discovery roar) from overwriting B2[81/82] with nonexistent B0[95]! */
        c->r[0] = 0u;
        return;
    }
    forward_original(c, RVA_SET_SUB_MOTION);
}

static void hook_uem072_action_125(Cpu *c) {
    uint32_t actor = c->r[0];
    if (!is_moru_actor(actor)) {
        forward_original(c, RVA_UEM072_ACTION_125);
        return;
    }
    if (run_moru_custom_action(c, actor)) {
        refresh_moru_state(actor, false);
        return;
    }
    /* Only during retail action dispatch, hide the four Em072 launchers
     * set by FB0664. 48C4F0 disposes of invalid requests via slot 1.
     * Custom Shell00/01/11 and FBA184 run with the real launcher IDs. */
    uint32_t launchers[4];
    for (unsigned i = 0; i < 4; ++i) {
        launchers[i] = read32(actor + 0xcac4u + 4*i);
        write32(actor + 0xcac4u + 4*i, 0x19du);
    }
    forward_original(c, RVA_UEM072_ACTION_125);
    if (instance == actor)
        write_bytes(actor + 0xcac4u, launchers, sizeof launchers);
}

static void hook_uem072_parts_132(Cpu *c) {
    uint32_t actor = c->r[0];
    forward_original(c, RVA_UEM072_PARTS_132);
    if (is_moru_actor(actor)) {
        refresh_moru_state(actor, false);
    }
}

static void hook_uem072_aicond_133(Cpu *c) {
    uint32_t actor = c->r[0];
    uint32_t cond_id = c->r[1];
    if (is_moru_actor(actor)) {
        if (cond_id == 0x1Eu) {
            c->r[0] = (g_moru.phase == MORU_PHASE_RED) ? 1u : 0u;
            return;
        }
        if (cond_id == 0x1Fu) {
            c->r[0] = (g_moru.phase != MORU_PHASE_NORMAL) ? 1u : 0u;
            return;
        }
        if (cond_id == 0x20u) {
            c->r[0] = 0u;
            return;
        }
        if (cond_id == 0x21u) {
            uint32_t rec = read32(actor + 0x1428u);
            c->r[0] = (rec >= 0x10000u && read8(rec + 0x3bcu + 12u * 3u) < 1u) ? 1u : 0u;
            return;
        }
        if (cond_id == 0x22u) {
            uint32_t rec = read32(actor + 0x1428u);
            c->r[0] = (rec >= 0x10000u && read8(rec + 0x3bcu + 12u * 4u) < 1u) ? 1u : 0u;
            return;
        }
    }
    forward_original(c, RVA_UEM072_AICOND_133);
}

static void hook_uenemy_apply_parts(Cpu *c) {
    uint32_t actor = c->r[0];
    if (!is_moru_actor(actor)) {
        forward_original(c, RVA_UENEMY_APPLY_PARTS);
        return;
    }
    if (actor != g_moru.actor) forward_original(c, RVA_UENEMY_APPLY_PARTS);
    /* The last apply call at 6F634 returns directly to the model sync. */
    if (c->r[14] == MAIN + 0x6f638u) refresh_moru_state(actor, false);
}

static void hook_parts_end(Cpu *c) {
    /* Retail slot 107 is BX LR. With no parts controller 6F5EC skips
     * 72D34 entirely, so this is the last callback before 723D4. */
    uint32_t actor = c->r[0];
    if (!read32(actor + 0x1420u) && is_moru_actor(actor)) refresh_moru_state(actor, false);
}

void moru_created(uint32_t actor) {
    instance=actor;
    memset(&g_moru,0,sizeof g_moru);
    memset(&g_act_rt,0,sizeof g_act_rt);
    memset(&g_aura,0,sizeof g_aura);
    memset(g_sh00_ring,0,sizeof g_sh00_ring);
    moru_clear_spikes();
    memset(g_spike_shells,0,sizeof g_spike_shells);
    moru_tar_pools_clear(&g_tar_pools);
    g_last_moru_mot=g_meat_actor=g_ult_shown_actor=g_roar_wave_efx=g_sh00_ring_cursor=0;
    g_native_roar_armed=false;
    g_in_guest_call=false;
    g_last_logged_mask=0xff;
    g_act_log_count=0;
    g_roar_wave_ttl_f=0;
    g_meat_ex_active=0xff;
}
void moru_retired(uint32_t actor){
    if(instance==actor) moru_created(0);
}
/* Both original destructors replace the private table before calling
 * the base destructor. Retire first and preserve the GU return value. */
static void hook_destroy(Cpu *c) {
    moru_retired(c->r[0]);
    moru_boundary_call(c, moru_originals[20]);
}
static void hook_delete(Cpu *c) {
    moru_retired(c->r[0]);
    moru_boundary_call(c, moru_originals[21]);
}
// Import just 002's additional rInsectData row and its text, after GU parsed the resource.
static void hook_insect(Cpu *c){
    uint32_t res=c->r[0];
    forward_original(c,RVA_INSECT);
    if(c->r[0]!=1 || read32(res+0x64)!=32)return;
    uint32_t old=read32(res+0x6c);
    uint32_t block=((Fn)(MAIN+0xec98c))(33*56+8,16,0,0);
    if(!block)return;
    write32(block,56);write32(block+4,33);
    memcpy((void*)(block+8),(void*)old,32*56);
    uint32_t rec=block+8+32*56;
    memset((void*)rec,0,56);
    ((Fn)(MAIN+0xec9f4))(rec,0,0,0);
    uint32_t reader[16]={MAIN+0x1787ad8,0,(uint32_t)insect,0,sizeof insect,sizeof insect};
    ((Fn)(MAIN+0xed7d8))(rec,(uint32_t)reader,0,0);
    if(reader[3]!=47){((Fn)(MAIN+0xec9c8))(block,0,0,0);return;}
    ((Fn)(MAIN+0xec9c8))(old-8,0,0,0);
    write32(res+0x6c,block+8);write32(res+0x64,33);
}
static void hook_text(Cpu *c){
    uint32_t res=c->r[0];
    forward_original(c,RVA_TEXT);
    if(c->r[0]!=1 || read32(res+0x88)!=32 || !read32(res+0x8c) || !read32(res+0x98))return;
    const char *name=(const char*)read32(res+0x8c);
    for(int i=0;i<sizeof "insectData";i++)if(name[i]!="insectData"[i])return;
    unsigned lang=0;
    const char *path=(const char*)(res+8);
    for(int i=0;i<=60 && path[i];i++)if(path[i]=='_'){
        for(int j=0;j<7;j++)if(!__builtin_memcmp(path+i+1,langs[j],3))lang=j;
    }
    uint32_t rows=((Fn)read32(read32(res)+0x40))(res,33*4,0,0);
    if(!rows)return;
    memcpy((void*)rows,(void*)read32(res+0x98),32*4);
    write32(rows+128,(uint32_t)names[lang]);write32(res+0x98,rows);write32(res+0x88,33);
}
void moru_boundary_dispatch(Cpu *c,unsigned i){
    static void (*const callbacks[])(Cpu*)={
        hook_uem072_update_119,
        hook_uem072_action_125,
        hook_uem072_parts_132,
        hook_uem072_aicond_133,
        hook_uenemy_apply_parts,
        hook_parts_end,
        hook_shagaru_mine_plant,
        hook_shagaru_mine_cat2,
        hook_shagaru_mine_cat3,
        hook_set_motion,
        hook_set_sub_motion,
        hook_ushellem01_init,
        hook_ushellem01_move,
        hook_ushellem01_finish,
        hook_uplayerquest_latemove,
        hook_shell00_init,
        hook_spike_child,
        hook_attack_ex,
        hook_post_efx,
        hook_cam_shake_joint,
        hook_destroy,
        hook_delete,
        hook_insect,
        hook_text
    };
    callbacks[i](c);
}
