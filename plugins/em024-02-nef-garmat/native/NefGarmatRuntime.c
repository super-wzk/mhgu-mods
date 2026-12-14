/* GU NEF-P1, ARMv7/Forge adapter. Keep the P1 action and FX controllers. */
#include <stdint.h>
#include "shell_key.h"
#include <stdbool.h>
#include <string.h>
#include "nef_source_motion_efx.h"
#define RVA_NEF_MODEL_DRAW 0xc90b50u
#define RVA_NEF_MODEL_SUBMIT 0x8826fcu
#define RVA_NEF_PARTICLE_COLOR 0x327bacu
#define RVA_COMMON_LARGE_VT      0x1734d44u
#define RVA_COMMON_SLOT10        0x0c9f38u
#define RVA_COMMON_SLOT11        0x0ae368u
#define RVA_COMMON_SLOT119       0x06d6f0u
#define RVA_COMMON_SLOT125       0x06d6f4u
#define RVA_COMMON_SLOT195       0x06c0d4u
#define RVA_COMMON_SLOT218       0x0c0528u
#define RVA_SET_MOTION           0x0aff40u
#define RVA_SET_SUB_MOTION       0x0b000cu
#define RVA_ATTACK_EX            0x07dc2cu
#define RVA_POST_PEL_EFFECT      0x06ff74u
#define RVA_CAM_SHAKE_JOINT      0x0c24d8u
#define RVA_EM_GET_75E4_VAL      0x06f6e8u
#define RVA_NEF_PART_HIT 0x9d6f8u
#define GB ((uintptr_t)0)
#define MAIN g_main_base
/* The plugin's Rust math exports and linked sqrtf use base AAPCS.
 * Keep hard-float for the GU bridges. Name sqrtf explicitly so the C
 * compiler cannot lower a builtin to an unannotated library call. */
#define NEF_MATH_ABI __attribute__((pcs("aapcs")))
extern NEF_MATH_ABI float nef_sqrt_abi(float) __asm__("sqrtf");
#define sqrtf nef_sqrt_abi
#define fabsf __builtin_fabsf
#define fminf __builtin_fminf
#define fmaxf __builtin_fmaxf
#define isfinite __builtin_isfinite
#define floorf nef_floorf
#define sinf nef_sinf
#define cosf nef_cosf
#define powf nef_powf
#define atan2f nef_atan2f
extern NEF_MATH_ABI float sinf(float),cosf(float),powf(float,float),atan2f(float,float),floorf(float);
typedef struct {uint32_t r[16];uint8_t simd[128];uint32_t pc,original_sp;} Cpu;
typedef void (*GuestFn)(Cpu *);
uint32_t g_main_base,nef_originals[10],nef_resume[10];
static uint32_t instance;
extern void nef_boundary_call(Cpu *,uint32_t);
static void invoke(Cpu *c){nef_boundary_call(c,c->pc);}
static GuestFn lookup(uint32_t addr){return addr ? invoke : NULL;}
enum {
    NEF_QUEST_ID            = 10010295u,
    NEF_SPECIES_ID          = 0x218u,
    NEF_VARIANT_ID          = 2u,     /* em024_02.arc */
    NEF_BGM_REQ_ID          = 0x9F3u, /* 2547: bgm_em120_NefGarmat.opus */

    /* Exclusive mot_em120_200 animations mounted at em024_00_2 slots 42..68 (0x022A..0x0244) */
    NEF_MOT_DISCOVERY       = 0x0004u, /* Discovery may only turn towards the hunter. */
    NEF_MOT_ENRAGE_ROAR     = 0x0005u, /* B0[5]:  257f non-looping enrage roar */
    NEF_MOT_GROUND_TAIL_WHIP= 0x0204u, /* B2[4]:  117f grounded wide tail whip (tmode=0, HDE 34+18!) */
    NEF_MOT_LUNGE_START     = 0x022Au, /* B2[42]: 252f lp=142 forward lunge windup */
    NEF_MOT_LUNGE_STRIKE    = 0x022Bu, /* B2[43]: 179f +3.16m forward crystal claw strike */
    NEF_MOT_NOVA_COMBO      = 0x022Cu, /* B2[44]: 455f Phase-2 signature crystal nova combo */
    NEF_MOT_BURST_CHARGE    = 0x022Du, /* B2[45]: 260f lp=140 stationary channel */
    NEF_MOT_BURST_RELEASE   = 0x022Eu, /* B2[46]: 275f stationary crystal eruption */
    NEF_MOT_PILLAR_START    = 0x022Fu, /* B2[47]: 184f lp=120 crystal pillar summon windup */
    NEF_MOT_PILLAR_RELEASE  = 0x0230u, /* B2[48]: 309f +1.45m crystal pillar sweep release */
    NEF_MOT_ARC_R_START     = 0x0231u, /* B2[49]: 158f lp=72 right arc charge windup */
    NEF_MOT_ARC_R_RUN       = 0x0232u, /* B2[50]: 249f +13.4m right curving charge */
    NEF_MOT_ARC_L_START     = 0x0233u, /* B2[51]: 158f lp=72 left arc charge windup */
    NEF_MOT_ARC_L_RUN       = 0x0234u, /* B2[52]: 249f +13.4m left curving charge */
    NEF_MOT_BEAM_START      = 0x0235u, /* B2[53]: 152f lp=102 beam charge start */
    NEF_MOT_BEAM_HOLD       = 0x0236u, /* B2[54]: 173f lp=110 beam sustained sweep */
    NEF_MOT_BEAM_END        = 0x0237u, /* B2[55]: 109f beam recovery */
    NEF_MOT_BACKHOP_START   = 0x0238u, /* B2[56]: 114f lp=76 long retreat backhop */
    NEF_MOT_BACKHOP_LAND    = 0x0239u, /* B2[57]: 187f backhop landing */
    NEF_MOT_RUINS_CHARGE    = 0x023Au, /* B2[58]: 222f lp=112 heavy crystal/ruins channel */
    NEF_MOT_RUINS_RELEASE   = 0x023Bu, /* B2[59]: 303f heavy crystal/ruins eruption */
    NEF_MOT_PHASE2_ROAR     = 0x023Cu, /* B2[60]: 375f Phase-2 crystal awakening transformation */
    NEF_MOT_AERIAL_TAKEOFF  = 0x023Du, /* B2[61]: 100f +12m vertical takeoff */
    NEF_MOT_AERIAL_HOVER    = 0x023Eu, /* B2[62]:   5f lp=0 high-altitude hover loop */
    NEF_MOT_AERIAL_DIVE     = 0x023Fu, /* B2[63]: 266f aerial dive slam & landing */

    /* Verified native GU 1.4 universal uEnemy callees (pinned from MorudomuntoRuntime.c & gu_main_flat.bin) */
    RVA_CEFFECTREQ_INIT        = 0x040b10u,
    RVA_UENEMY_POST_COMMON_PEL = 0x06fe90u,
    RVA_EFX_STOP               = 0x32a400u,
    RVA_SET_MOTION_SPEED       = 0x0b0870u, /* Verified uEnemy::setMotionSpeed(actor, s0=rate) @ 0x0b0870 -> 0x53a0f8 */
    RVA_SET_LAYER_MOTION       = 0x53a1c4u, /* native secondary sequence setter */
    RVA_IS_MOTION_END          = 0x0b0a84u,
    RVA_ATTACK_FLAG            = 0x07e048u,
    RVA_SET_TARGET_MODE        = 0x0bc8b0u,
    RVA_SET_EXTRA_Y            = 0x0bf7bcu, /* source 1007f1c88 -> native extra-Y producer */
    RVA_TURN_TO_TARGET         = 0x076cc4u,
    RVA_STOP_MOVE              = 0x07bdd4u,
    RVA_SET_ACTION_NOW         = 0x076a58u, /* Verified uEnemy::setActionNow(actor, cat, act) @ 0x076a58 */
    RVA_UENEMY_END_ACTION      = 0x075224u, /* Universal uEnemy::endAction */
    RVA_SPLAYER_GOT            = 0x1838d80u,
    /* Verified binary hex of shell\em\em024_00_shell00\em024_00_00 (0x4aa69872):
     *   mpArray[0] = (null, null, null, null) @ offset 942!
     *   mpArray[1..5] = ef001..ef005 / hit001..hit005 / sh001..sh005 @ offsets 1002..2098! */
    NEF_SH00_CRYSTAL_SPEAR     = 1u,        /* mpArray[1] ef001 -> PEL 2100 em120_040 flying 3D solid sapphire crystal spear */
    NEF_SH00_CRYSTAL_PILLAR    = 2u,        /* mpArray[2] ef002 -> PEL 2102 em120_091 standing 3D solid sapphire crystal pillar */
    NEF_SH00_CRYSTAL_BEAM      = 3u,        /* mpArray[3] ef003 -> PEL 2103 em120_907 crystal cluster */
    NEF_SH00_ANCIENT_RUIN      = 4u,        /* mpArray[4] ef004 -> PEL 2104 em120_905 12.8m 3D solid sandstone ancient ruin */
    NEF_SH00_SAND_BOULDER      = 5u,        /* mpArray[5] ef005 -> PEL 2107 em120_914 sandstone boulder */
    PEL_ID_COMMON_WORLD_SAND   = 12u,       /* em024_00c L1 id=12  -> cm202_002 world-positioned desert sand cloud (jnt=-1) */
    PEL_ID_COMMON_SAND_CLOUD   = 20u,       /* em024_00c L1 id=20  -> cm202_002 large desert sand/dust cloud (jnt=1) */
    PEL_ID_COMMON_ROAR_WAVE    = 90u,       /* em024_00c L1 id=90  -> cm202_050 head-mounted Elder Roar shockwave (jnt=4) */
    PEL_ID_COMMON_SLAM_BURST   = 130u,      /* em024_00c L1 id=130 -> cm202_022 heavy ground-slam dust burst (world) */
    PEL_ID_CRYSTAL_SHOCKWAVE   = 2105u,     /* em024_00u L2 id=2105 -> em120_014 Phase-2 sapphire awakening shockwave */
    PEL_ID_DESERT_SAND_BURST   = 2107u,     /* em024_00u L2 id=2107 -> cm202_022 world ground-slam sand burst */

    /* Native grounded tail whip HDE rows (em024_00_attackdata) */
    NEF_HDE_TAIL_WHIP_SUB      = 18u,       /* 0x0204 f0..38 / f40..78 secondary tail/body sweep (hts 10) */
    NEF_HDE_TAIL_WHIP_MAIN     = 34u,       /* 0x0204 f50..70 main wide tail whip (hts 11) */

    /* Dedicated Nef-Garmat HDE rows 37..48 (tools/convert_nef_combat_data.py):
     * 100% real-bone tight physical limb/body/tail capsules (max_r <= 250cm), ZERO invisible radial spheres! */
    NEF_HDE_PHASE2_ROAR        = 37u,       /* 0x023C f138..183: 14m Elder Dragon Roar (hts 16, ear-covering!) */
    NEF_HDE_TAIL_EXCAVATE      = 38u,       /* 0x022A f114..148: 5-capsule tail ground-stab into f142 loop (hts 22) */
    NEF_HDE_LUNGE_STRIKE       = 39u,       /* 0x022B f34..90:   dmg 54 tail-rip + forward lunge (hts 21) */
    NEF_HDE_ARC_CHARGE         = 40u,       /* 0x0232/34 f40..126: dmg 56 7-capsule curving rush (hts 21) */
    NEF_HDE_BODY_SLAM          = 41u,       /* 0x022E f130..158: dmg 60 heavy sky-rear body slam (hts 21) */
    NEF_HDE_CLAW_SLAP          = 42u,       /* 0x0230 f42..106:  dmg 52 foreclaw ground slap (hts 23) */
    NEF_HDE_TAIL_LOW_SWEEP     = 43u,       /* 0x0230 f42..96:   dmg 50 low sweeping tail (hts 24) */
    NEF_HDE_BACKHOP_TAIL       = 44u,       /* 0x0238 f28..62:   dmg 48 backhop forward tail-whip (hts 22) */
    NEF_HDE_RUINS_BODY_SLAM    = 45u,       /* 0x023B f162..192: dmg 58 physical body touchdown (hts 21) */
    NEF_HDE_NOVA_TAIL_RIP      = 46u,       /* 0x022C f96..148:  dmg 54 Nova tail-rip & slam 1 (hts 24) */
    NEF_HDE_NOVA_CLIMAX_SLAM   = 47u,       /* 0x022C f230..274: dmg 64 Nova climax body lunge (hts 21) */
    NEF_HDE_PHASE2_TAIL_WHIP   = 48u,       /* 0x023C f138..162: dmg 50 Phase-2 tail crystal excavation whip (hts 22) */
    NEF_HDE_SOURCE_TAIL        = 49u,       /* XR29: f60+12, source HTS13 */
    NEF_HDE_SOURCE_TAIL_BLUE   = 50u,       /* XR30: f60+12, source HTS14 */
    NEF_HDE_SOURCE_LAND        = 51u,       /* XR33: f0+12, source HTS15 */
    NEF_HDE_SOURCE_LAND_BLUE   = 52u,       /* XR34: f0+12, source HTS16 */
};

enum {
    NEF_PHASE_NORMAL   = 0u, /* Phase 1: Pure earthy-gold carapace, NO blue glow, NO tail crystal */
    NEF_PHASE_AWAKENED = 1u, /* Phase 2: Blue crystal seams + glowing neck spikes + tail-tip crystal */
};

typedef enum {
    NEF_CUST_NONE = 0,
    NEF_CUST_GROUND_TAIL_WHIP,
    NEF_CUST_PHASE2_TRANS,
    NEF_CUST_CRYSTAL_LUNGE,
    NEF_CUST_ARC_CHARGE_R,
    NEF_CUST_ARC_CHARGE_L,
    NEF_CUST_CRYSTAL_BURST,
    NEF_CUST_CRYSTAL_PILLAR,
    NEF_CUST_CRYSTAL_BEAM,
    NEF_CUST_RUINS_ERUPT,
    NEF_CUST_BACKHOP_RUINS,
    NEF_CUST_AERIAL_DIVE,
    NEF_CUST_NOVA_COMBO,
    /* Original paired-tail routes; separate showcase slots retained. */
    NEF_CUST_PREVIEW_222,
    NEF_CUST_PREVIEW_223,
    NEF_CUST_PREVIEW_224,
    NEF_CUST_PREVIEW_225,
    NEF_CUST_PREVIEW_226,
    NEF_CUST_SOURCE_TAIL08,
    NEF_CUST_SOURCE_A05,
    NEF_CUST_SOURCE_A14,
    NEF_CUST_SOURCE_A09,
    NEF_CUST_SOURCE_A03,
    NEF_CUST_SOURCE_BASIC,
    NEF_CUST_ROUTE,
    NEF_CUST_CRYSTAL_LOSS,
} NefCustomKind;


static void (*const host_log)(const char *, ...) = NULL;
static bool g_in_guest_call;
enum {
    NEF_CTRL_MANUAL_SHOWCASE = 0u, 
    NEF_CTRL_AUTO_CAROUSEL   = 1u, /* Auto-cycles #01 -> #17 -> #01 continuously */
    NEF_CTRL_NORMAL_AI       = 2u, /* XR ground requests on GU attack windows */
};

#define NEF_PEL_POOL_CAP 8u
typedef struct {
    uint32_t handle;
    float ttl;
} NefPelSlot;

typedef enum { TRIAL_OFF, TRIAL_REQUEST, TRIAL_TAIL } NefCrystalTrial;
typedef enum { CR_NONE, CR_AIR, CR_FLOOR, CR_HELD } NefCrystalState;
typedef struct {
    NefCrystalState state;
    uint32_t channel, holder, model, light, aura, mark;
    int remaining;
    bool pending;
    uint8_t area;
    float total,ground,flight;
    float start[3],target[3],pos[3];
    unsigned draw_events;
} NefCrystal;

/* Runtime state (reset per actor) */
typedef struct {
    uint32_t actor;
    int32_t init_hp;
    uint32_t part_damage[3];
    int32_t hirumi_damage;
    uint8_t hirumi_count;
    NefCrystal crystal;
    uint8_t broken;
    uint8_t break_rewards;
    bool hunt_key;
    bool trial_key;
    NefCrystalTrial crystal_trial;
    bool hunt_seeded, hunt_raised_once;
    float breath_cd, burst_cd, flight_cd;
    uint32_t hunt_rng[4];
    bool had_hp;
    bool defeated;
    uint16_t last_mot;              /* Tracked in hook_set_motion (actor+0x4fc is NOT 16-bit mot_id!) */
    uint32_t motion_epoch;
    float motion_start;
    uint8_t phase;                  /* NEF_PHASE_NORMAL (0) or NEF_PHASE_AWAKENED (1) */
    bool tail_crystal_attached;     /* Phase 2 grp=15 tail crystal (ready for Phase C tail-drop!) */
    bool pending_phase2_trans;      /* Triggers NEF_CUST_PHASE2_TRANS on next attack window */
    bool move05_raised;             /* XR +37b8; persists after 202, not the blue-tail phase */
    uint8_t move05_raise_step;      /* XR +37fc: A10 2 during200, 1 during202 until180 */
    bool roar_wave_emitted;
    uint32_t roar_fx_handle;
    float roar_fx_ttl;              /* native frames (30fps units), counts down via cUnit::mDeltaTime */
    NefPelSlot pel_pool[NEF_PEL_POOL_CAP]; /* multi-slot per-handle TTL pool so shockwave + sand never kill each other */
    uint32_t pel_pool_cursor;
    float exclusive_cd;             /* cooldown between exclusive Nef-Garmat attacks (30fps units) */
    uint32_t exclusive_idx;
    NefCustomKind last_kind;        /* prevents back-to-back repeat of the same exclusive move */
    uint16_t aerial_attack_serial;  /* tracks airborne hovering/cruise breath spear fan (once per serial) */
    bool pending_aerial_shot;       /* set when native Kushala attempts windball (175) or cruise breath (177) */
    float aerial_shot_cd;           /* dt-driven cooldown (30fps units) to prevent burst spam */
    float post_land_grace_cd;       /* smooth post-landing settle window so landing never snaps into next attack */
    uint32_t shell_log_cnt;
    uint8_t ctrl_mode;              /* NORMAL_AI for this plugin */
    bool manual_fire_pending;       /* Armed by F6/F7/F8 -> consumed immediately in hook_em024_slot125 */
    bool showcase_ever_fired;       /* Ensures pressing F8 ("Next") first still plays #01/17 instead of skipping #01! */
    uint8_t showcase_cursor;        /* 0..22 (#01..#23) */
    uint8_t key_edge_mask;          /* Edge-trigger bitmask for F6/Home, F7/PgUp, F8/PgDn, F9/End */
    uint32_t vis[4];                /* 128-bit cModel mesh-group visibility mask (actor + 0x110u) */
    bool last_synced_raised;
    bool has_rolled_serial;
    uint16_t last_rolled_serial;
    uint32_t spawn_set_id;
    uint32_t spawn_rev;
    bool spawn_bound;
} NefActorState;

typedef struct {
    bool valid;
    uint32_t req;
    uint32_t sub_id;
    float wx, wy, wz;
    float vx, vy, vz;
    float scale;
    float lifetime;
    uint16_t pitch_u16;
    uint16_t yaw_u16;
} NefSh00Spec;

/* Quantitative diagnostic & continuity verifier (logs objective ground-truth per move to log.txt!) */
#define NEF_DIAG_SHELL_SLOTS 32u
typedef struct {
    bool active;
    uint32_t sh;
    uint32_t sub_id;
    float target_life;
    float lived_frames;
    bool linger_reported;
} NefDiagShellSlot;

typedef struct {
    bool prev_pose_valid;
    float prev_rx, prev_ry, prev_rz;
    float prev_cgx, prev_cgy, prev_cgz;
    uint16_t prev_mot;
    float prev_frame;
    uint8_t prev_tmode;
    uint8_t prev_pl_cat;

    bool move_active;
    bool is_native_move;
    uint8_t native_cat;
    bool in_post_settle;
    float post_settle_rem;
    uint8_t move_slot_1based;       /* 1..17 (or 0 in normal AI) */
    uint16_t move_serial;
    const char *move_label;
    float move_dur_frames;
    float start_rx, start_ry, start_rz;
    float max_cg_step_cm;
    uint16_t max_step_mot;
    float max_step_frame;
    float max_post_end_step_cm;
    uint32_t snap_warn_cnt;
    uint32_t hde_arm_cnt;
    uint32_t pel_post_cnt;
    uint32_t pel_stop_cnt;
    uint32_t shells_spawned;
    uint32_t shells_ended;
    uint32_t shell_linger_warns;
    uint32_t hunter_react_cnt;
    uint32_t fx_draw_hits;
    uint32_t fx_sub_hits;
    uint32_t fx_sub_miss;
    uint32_t fx_pec_hits;
    uint32_t fx_pec_soil;
    NefDiagShellSlot shells[NEF_DIAG_SHELL_SLOTS];
} NefDiagState;

typedef struct {
    bool active;
    bool finished;
    bool aerial_mode;               /* Native vertical root / extra-Y ownership. */
    float aerial_timer, aerial_vx, aerial_vz;
    uint16_t owned_motion;
    uint16_t paired_motion;
    bool variant_control;
    float combat_frame;
    NefCustomKind kind;
    uint32_t actor;
    uint16_t serial;
    uint8_t cat;
    uint8_t act;
    uint8_t stage;
    uint8_t flags;
    float stage_elapsed;            /* dt-accumulated safeguard in 30fps frames */
    bool source_move05;
    bool source_move07;
    bool source_move08;
    bool source_a07;
    bool source_a09;
    bool source_a10;
    bool source_a03;
    bool source_basic;
    uint8_t source_a03_entry;
    bool source_move09;
    bool source_move14;
    bool source_move15;
    bool source_move16;
    bool source_a05;
    bool source_a14;
    bool source_a15;
    uint8_t hunt_macro,route_op,route_pos,route_entry,route[5];
    bool route_follow;
    uint32_t source_arc_channel; /* accepted arc resource owner; unload/rebind releases control */
} NefCustomActionRt;

static NefActorState g_nef;
static NefCustomActionRt g_act;
static NefDiagState g_diag;

/* Native EFL owns particles. The adapter owns only authored finite life and
 * attr bit1 motion-change Finish, with source IDs isolated from other users. */
typedef struct {
    uint32_t actor, epoch;
    uint16_t serial, motion;
    uint8_t cat, act;
    bool valid;
    float frame;
    uint64_t consumed;
    struct { uint32_t handle; float ttl; uint16_t motion, pel; uint8_t attr; } timed[NEF_SOURCE_FX_COUNT];
} NefSourceFxRt;
static NefSourceFxRt g_source_fx;
_Static_assert(NEF_SOURCE_FX_COUNT <= 64u, "source event bit set capacity");

/* Safe guest memory accessors */
static inline bool readable_span(uint32_t addr, size_t len) {
    return addr >= 0x10000u && (uint64_t)addr + len <= 0x100000000ULL;
}
static inline uint8_t read8(uint32_t a) { return readable_span(a, 1) ? *(const uint8_t *)(GB + a) : 0; }
static inline uint16_t read16(uint32_t a) { return readable_span(a, 2) ? *(const uint16_t *)(GB + a) : 0; }
static inline uint32_t read32(uint32_t a) { return readable_span(a, 4) ? *(const uint32_t *)(GB + a) : 0; }
static inline float readf32(uint32_t a) { return readable_span(a, 4) ? *(const float *)(GB + a) : 0.0f; }
static inline void write8(uint32_t a, uint8_t v) { if (readable_span(a, 1)) *(uint8_t *)(GB + a) = v; }
static inline void write16(uint32_t a, uint16_t v) { if (readable_span(a, 2)) *(uint16_t *)(GB + a) = v; }
static inline void write32(uint32_t a, uint32_t v) { if (readable_span(a, 4)) *(uint32_t *)(GB + a) = v; }
static inline void writef32(uint32_t a, float v) { if (readable_span(a, 4)) *(float *)(GB + a) = v; }

/* Full-FPS safe native delta time (30fps = 1.0, 60fps = 0.5, 120fps = 0.25, floor = 0.02f for up to 1500fps) */
static inline float get_unit_dt(uint32_t unit) {
    float dt = readf32(unit + 0x1cu);
    if (!(dt >= 0.02f && dt <= 4.0f)) return 1.0f;
    return dt;
}

int32_t nef_created(uint32_t actor);
static bool is_active_nef_quest(void) {
    uint32_t q=read32(MAIN+0x188ad90u),desc=q?read32(q+164):0;
    uint32_t sys=read32(MAIN+0x188ca48u);
    return desc && read32(desc+8)==NEF_QUEST_ID && read8(desc+16)==27 &&
           sys && read8(sys+72)==27;
}
static bool is_nef_actor(uint32_t actor) {
    return actor && actor==instance && is_active_nef_quest() &&
           read16(actor+0xb5f0)==NEF_SPECIES_ID && read16(actor+0xb5f4)==NEF_SPECIES_ID;
}
static void forward_original(Cpu *c, uint32_t rva);
/* Private nef_fx effect rendering parity with MHXR:
 * 1) XR 100E6E404..41C -> 100E24360 folds particle alpha into CBMaterial[3]
 *    (fTransparency), and XR 100E6E3F4 always draws EFL models in the sorted
 *    transparent depth-test-only pass (DSZTest). In GU C90B50, alpha == 255 with
 *    obj[151] == 0 shortcuts into opaque Pass 13 (gl_SampleMask[0], DSZTestWrite,
 *    and PS_MaterialStd omitting FColorModifier / CBPrimEflEmu -> pure white Decal!).
 *    Native GU effect models (62/65 in em024_00.arc, e.g. cm101_000) use
 *    FDiffuseVertexColorMD (0x5C0) + FEmissionConstantEflEmu (0x5EA) +
 *    $Globals.fEmissionColor=(1,1,1). With obj+604 == 0, 0xC90B50 natively
 *    writes CBModelAlpha = color.a/255 at 0xC91104, populates CBPrimEflEmu
 *    (slot 0x2AD) at 0xC9173C..0xC91920, binds FPrimitiveModifierEflEmu
 *    (0x813) at 0xC919C8 and FPrimiteveColorModifierEmu (0x815) at 0xC91F8C.
 * 2) cMaterialStd::vtable[+0x3c] (0xB1071C) binds FBruteForceLighting (0x8CF)
 *    into slot 0x569 (FLighting), which has ZERO IANonSkinBC effect shaders in
 *    sa/NX/root.arc (as does FBump 0x590 or FDiffuseNone 0x5C1), causing
 *    sub_BD993C to miss TMaterialStd and silently fall back to TMaterialDummy
 *    (pidx 1901, raw white albedo ignoring particle RGB/soil/alpha).
 *    Binding default FLighting (0x569, hash 0x00000569) into slot 0x569 hits
 *    real TMaterialStd EflEmu SPK shaders (pidx 1922/2630/820/3291/1063 and
 *    1218/2705/6269/3201/5961 across all stage fog modes); 0x87A0B8 undo pop
 *    restores slot 0x569.
 * 3) XR 1005DBFA8 -> 1005DCC88 -> 1005DD24C multiplies particles of units with
 *    (unit+0x43 & 0xF) == 2 by live stage primary soil color; GU generators
 *    dispatch uMHProofEffect draw-child vtable[+0x8c] (0x17317DC+0x8C -> 0x327BAC),
 *    which gates on [effect+0x210] && [effect+0x2e2]==1 before calling 0x3215C0.
 */
typedef struct {
    uint32_t renderer;
    bool active;
} NefModelAlphaDraw;
static NefModelAlphaDraw *g_model_alpha_draw;
static struct {
    uint32_t actor, channel, handle, stream, epoch, born, colored;
    bool logged_draw;
} g_basic_beam;

static uint32_t nef_mul_rgba8(uint32_t col, uint32_t mul) {
    uint32_t out = 0u;
    for (unsigned s = 0u; s < 32u; s += 8u) {
        uint32_t a = (col >> s) & 0xFFu;
        uint32_t b = (mul >> s) & 0xFFu;
        uint32_t v = (uint32_t)(((uint64_t)(a * b) * 0x80808081ULL) >> 39) & 0xFFu;
        out |= v << s;
    }
    return out;
}

/* cResource::cResource (0x608870b8) stores the 64-byte ASCII resource path at +8.
 * resident.arc preloads effect\pec\pec_000..pec_004 (hunter hitspark colors;
 * pec_000[0] = 0xFF65E1FF Thunder Yellow!) into sEffect before the stage loads
 * effect\pec\pec_m* (e.g. effect\pec\pec_m27d[0] = 0xFF3E5A6A Desert Sand).
 * Only stage pec_m* resources are valid terrain soil palettes; never fall back to pec_000. */
static bool nef_pec_is_stage_res(uint32_t res) {
    return res >= 0x10000u && readable_span(res + 8u, 16u) &&
           !memcmp((const void *)(GB + res + 8u), "effect\\pec\\pec_m", 16u);
}

static uint32_t nef_pec_res_entry0(uint32_t res) {
    if (!nef_pec_is_stage_res(res) || read32(res + 0x68u) == 0u) return 0u;
    uint32_t arr = read32(res + 0x74u);
    uint32_t ent = arr >= 0x10000u ? read32(arr) : 0u;
    return ent >= 0x10000u ? read32(ent + 8u) : 0u;
}

static uint32_t nef_pec_stage_entry0_rgba(uint32_t mgr, uint32_t cnt_off, uint32_t tab_off, uint32_t pref_idx, bool use_pref) {
    uint32_t pec_cnt = read32(mgr + cnt_off);
    uint32_t pec_tab = read32(mgr + tab_off);
    if (!pec_cnt || pec_cnt > 256u || pec_tab < 0x10000u) return 0u;
    if (use_pref && pref_idx < pec_cnt) {
        uint32_t c = nef_pec_res_entry0(read32(pec_tab + 4u * pref_idx));
        if (c != 0u) return c;
    }
    for (uint32_t idx = 0u; idx < pec_cnt; idx++) {
        uint32_t c = nef_pec_res_entry0(read32(pec_tab + 4u * idx));
        if (c != 0u) return c;
    }
    return 0u;
}

static uint32_t nef_stage_soil_rgba(uint32_t effect) {
    uint32_t slot = read32(MAIN + 0x18394b0u);
    uint32_t mgr = slot ? read32(slot) : 0u;
    if (mgr < 0x10000u) return 0u;
    /* Native GU 0x3215C0 (called by 0x327BAC with r2 = effect + 0x220) reads:
     *   [r2 + 0x97] = effect + 0x2b7, [r2 + 0xc4] = effect + 0x2e4 -> mgr + 0x20/+0x2c
     *   [r2 + 0xc3] = effect + 0x2e3, [r2 + 0xc4] = effect + 0x2e4 -> mgr + 0x48/+0x54 */
    bool has_pref = effect >= 0x10000u && read8(effect + 0x2b7u) != 0u;
    uint32_t pref_idx = has_pref ? read16(effect + 0x2e4u) : 0u;
    uint32_t c = nef_pec_stage_entry0_rgba(mgr, 0x20u, 0x2cu, pref_idx, has_pref);
    if (c != 0u) return c;
    c = nef_pec_stage_entry0_rgba(mgr, 0x34u, 0x40u, pref_idx, false);
    if (c != 0u) return c;
    bool has_pref2 = effect >= 0x10000u && read8(effect + 0x2e3u) != 0u;
    uint32_t pref_idx2 = has_pref2 ? read16(effect + 0x2e4u) : 0u;
    return nef_pec_stage_entry0_rgba(mgr, 0x48u, 0x54u, pref_idx2, has_pref2);
}

static void hook_nef_particle_color(Cpu *c) {
    if (is_active_nef_quest()) {
        uint32_t effect = c->r[0];
        uint32_t gen = c->r[1];
        uint32_t rgba_ptr = c->r[2];
        uint32_t count = c->r[3];
        uint32_t efl = effect >= 0x10000u ? read32(effect + 0xf4u) : 0u;
        if (host_log && g_basic_beam.handle && g_basic_beam.colored != 0x3fu &&
            effect && effect == read32(g_basic_beam.handle + 0x150u) &&
            read32(g_basic_beam.handle + 436u) == 2483u && gen && count && count <= 1024u &&
            readable_span(rgba_ptr, count * 4u)) {
            unsigned unit = read16(gen + 30u);
            if (unit < 6u && !(g_basic_beam.colored & (1u << unit))) {
                for (unsigned i = 0; i < count; ++i) {
                    uint32_t color = read32(rgba_ptr + 4u * i);
                    if (color >> 24) {
                        g_basic_beam.colored |= 1u << unit;
                        host_log("[Nef][A25] 907 particle color unit=%u rgba=%08x\n", unit, color);
                        break;
                    }
                }
            }
        }
        if (efl >= 0x10000u && readable_span(efl + 8u, 7u) &&
            !memcmp((const void *)(GB + efl + 8u), "nef_fx\\", 7u) &&
            gen >= 0x10000u && (read8(gen + 0x43u) & 0xFu) == 2u &&
            rgba_ptr >= 0x10000u && count > 0u && count <= 1024u &&
            readable_span(rgba_ptr, 4u * count)) {
            uint32_t soil = nef_stage_soil_rgba(effect);
            if (soil != 0u) {
                for (uint32_t i = 0u; i < count; i++) {
                    write32(rgba_ptr + 4u * i, nef_mul_rgba8(read32(rgba_ptr + 4u * i), soil));
                }
                g_diag.fx_pec_hits++;
                g_diag.fx_pec_soil = soil;
                return;
            }
        }
    }
    forward_original(c, RVA_NEF_PARTICLE_COLOR);
}

static void nef_renderer_bind_slot(uint32_t r, uint32_t slot, uint32_t def, uint32_t hash) {
    uint32_t slot_off = 516u + 8u * slot;
    if (def == 0u || read32(r + slot_off) == def) return;
    if ((read8(r + 84u) & 0x80u) != 0u) {
        uint32_t cnt = read32(r + 100u);
        uint32_t u = r + 199916u + 12u * cnt;
        write32(u, slot & 0x7FFFFFFFu);
        write32(u + 4u, read32(r + slot_off));
        write32(u + 8u, read32(r + slot_off + 4u));
        write32(r + 100u, cnt + 1u);
    }
    write32(r + slot_off, def);
    write32(r + slot_off + 4u, hash);
    uint32_t s344 = read32(r + 344u);
    write32(r + 340u, read32(r + 340u) | 3u);
    write32(r + 344u, s344);
}

/* C90380 -> C90B50 passes one 4x4 world matrix per mesh in r3.
 * A persistent EFL particle may still carry its original transform after
 * changing the emitter pose. Override only the two private em123 models.
 * C90380 ignores the result and returns zero after this call. */
static int crystal_draw_variant(uint32_t path) {
    static const char floor_path[]="nef_fx\\mod\\em\\em123\\em123_000";
    static const char held_path[]="nef_fx\\mod\\em\\em123\\em123_001";
    if(!readable_span(path,sizeof(floor_path)))return 0;
    const char *name=(const char *)(GB+path);
    if(!memcmp(name,floor_path,sizeof(floor_path)))return 1;
    if(!memcmp(name,held_path,sizeof(held_path)))return 2;
    return 0;
}
static void hook_nef_model_draw(Cpu *c) {
    NefModelAlphaDraw draw = {0};
    uint32_t obj = c->r[0];
    uint32_t model = obj >= 0x10000u ? read32(obj + 112u) : 0u;
    uint32_t sp = c->r[13];
    uint32_t color = read32(sp);       /* fifth integer argument (a5) */
    uint32_t restore=0;
    float saved[3];
    if (is_active_nef_quest() &&
        model >= 0x10000u && readable_span(model + 8u, 7u) &&
        !memcmp((const void *)(GB + model + 8u), "nef_fx\\", 7u) &&
        color >= 0x10000u) {
        int variant=crystal_draw_variant(model+8u);
        if(variant){
            NefCrystal *x=&g_nef.crystal;
            int wanted=x->state==CR_HELD?2:(x->state==CR_AIR || x->state==CR_FLOOR)?1:0;
            if(variant!=wanted){
                if(host_log && !(x->draw_events&16u)){
                    x->draw_events|=16u;
                    host_log("[NefCrystal] skip stale mesh variant=%d state=%u\n",variant,x->state);
                }
                c->r[0]=0;
                return;
            }
            if(readable_span(c->r[3],64u)){
                restore=c->r[3]+48u;
                memcpy(saved,(const void *)(GB+restore),sizeof(saved));
                memcpy((void *)(GB+restore),x->pos,sizeof(saved));
                unsigned bit=1u<<(unsigned)x->state;
                if(x->state==CR_HELD && x->total<2640.f)bit=32u;
                if(host_log && !(x->draw_events&bit)){
                    x->draw_events|=bit;
                    host_log("[NefCrystal] mesh state=%u variant=%d particle=(%.1f %.1f %.1f) draw=(%.1f %.1f %.1f)\n",
                             x->state,variant,saved[0],saved[1],saved[2],x->pos[0],x->pos[1],x->pos[2]);
                }
            }
        }
        draw.renderer = c->r[1];
        draw.active = true;
        g_diag.fx_draw_hits++;
    }
    NefModelAlphaDraw *parent = g_model_alpha_draw;
    g_model_alpha_draw = &draw;
    forward_original(c, RVA_NEF_MODEL_DRAW);
    if(restore)memcpy((void *)(GB+restore),saved,sizeof(saved));
    g_model_alpha_draw = parent;
}

static void hook_nef_model_submit(Cpu *c) {
    NefModelAlphaDraw *draw = g_model_alpha_draw;
    bool matched = draw && draw->active && draw->renderer == c->r[0];
    uint32_t r = c->r[0];
    /* 0xC938CC is the sole call to 0x8826FC inside 0xC90B50; do not depend on
     * static-recompiler LR (r14) writes on direct BL calls. */
    if (matched) {
        uint32_t defs = read32(r + 16u);
        if (defs >= 0x10000u) {
            /* Restore default FLighting (0x569) so IANonSkinBC EflEmu materials hit
             * real TMaterialStd shaders in sa/NX/root.arc instead of missing and
             * falling back to TMaterialDummy. 0x87A0B8 undo pop restores slot 0x569. */
            nef_renderer_bind_slot(r, 0x569u, read32(defs + 8u * 0x569u), 0x00000569u);
        }
        g_diag.fx_sub_hits++;
    }
    forward_original(c, RVA_NEF_MODEL_SUBMIT);
    if (matched && read32(r + 348u) == 0u) {
        g_diag.fx_sub_miss++;
    }
}

static uint32_t guest_call5(Cpu *c, uint32_t rva, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4) {
    if (!c || g_in_guest_call) return 0;
    GuestFn fn = lookup(MAIN + rva);
    if (!fn) return 0;
    Cpu saved = *c;
    bool used_sp = false;
    uint32_t sp = 0;
    uint8_t old_stack[32];
    if (saved.r[13] >= 0x11000u && readable_span((saved.r[13] - 32u) & ~15u, 32u)) {
        sp = (saved.r[13] - 32u) & ~15u;
        memcpy(old_stack, (const void *)(GB + sp), 32u);
        memset((void *)(GB + sp), 0, 32u);
        c->r[13] = sp;
        write32(sp,a4);
        used_sp = true;
    }
    c->r[0] = a0; c->r[1] = a1; c->r[2] = a2; c->r[3] = a3;
    c->pc = MAIN + rva;
    g_in_guest_call = true;
    fn(c);
    g_in_guest_call = false;
    uint32_t ret = c->r[0];
    *c = saved;
    if (used_sp) {
        memcpy((void *)(GB + sp), old_stack, 32u);
    }
    return ret;
}

static uint32_t guest_call4(Cpu *c,uint32_t rva,uint32_t a0,uint32_t a1,uint32_t a2,uint32_t a3) {
    return guest_call5(c,rva,a0,a1,a2,a3,0);
}
static void nef_hunt_recover(Cpu *c,uint32_t actor);
static void tick_nef_route(Cpu *c,uint32_t actor);
static void nef_record_motion(uint16_t mot, float start) {
    g_nef.last_mot = mot;
    g_nef.motion_epoch++;
    g_nef.motion_start = start;
    if (mot == NEF_MOT_DISCOVERY || mot == NEF_MOT_ENRAGE_ROAR || mot == 0x212u) {
        g_nef.roar_wave_emitted = false;
    }
    if (mot == 0x0009u || mot == 0x0022u || mot == 0x0206u || mot == NEF_MOT_BACKHOP_LAND || mot == NEF_MOT_AERIAL_DIVE) {
        g_nef.post_land_grace_cd = 32.0f;
    }
}

/* Exact verified SIMD ABI for uEnemy::setMotion / float-arg GU calls */
static bool guest_call_motion(Cpu *c, uint32_t rva, uint32_t a0, uint32_t a1, float f0, float f1) {
    if (!c || g_in_guest_call) return false;
    GuestFn fn = lookup(MAIN + rva);
    if (!fn) return false;
    Cpu saved = *c;
    if (saved.r[13] < 0x11000u) return false;
    uint32_t sp = (saved.r[13] - 32u) & ~15u;
    if (!readable_span(sp - 0x1000u, 0x1020u)) return false;

    bool track_mot = (rva == RVA_SET_MOTION || rva == 0x0affacu) && is_nef_actor(a0);
    bool allowed = false;
    if (track_mot) {
        uint32_t rec = read32(a0 + 0x1428u);
        allowed = rec >= 0x10000u && !(read8(rec + 0x1a8u) & 4u);
    }

    uint8_t old_stack[32];
    memcpy(old_stack, (const void *)(GB + sp), 32u);
    memset((void *)(GB + sp), 0, 32u);

    float f2 = 0.0f;
    c->r[0] = a0;
    c->r[1] = a1;
    c->r[2] = 0u;
    c->r[3] = 0u;
    memcpy(c->simd + 0, &f0, 4u);
    memcpy(c->simd + 4, &f1, 4u);
    memcpy(c->simd + 8, &f2, 4u);
    c->r[13] = sp;
    c->pc = MAIN + rva;
    g_in_guest_call = true;
    fn(c);
    g_in_guest_call = false;
    *c = saved;
    memcpy((void *)(GB + sp), old_stack, 32u);

    if (track_mot && allowed && read16(a0 + 0x4b4u) == (uint16_t)(a1 & 0xFFFFu)) {
        nef_record_motion((uint16_t)(a1 & 0xFFFFu), f1);
    }
    return true;
}

#include "nef_source_appearance.h"
#include "nef_hunt_data.h"
static void sync_nef_vis_mask(uint32_t actor) {
    if (!readable_span(actor + 0x110u, 16u)) return;
    /* XR 1002DA490 -> rec+B45 -> EBD mNodeAct -> 100AB31B4 model mask.
     * Keep source groups distinct: raising already has tail crystal/halo,
     * but torso glow/chest crystal/glowing mane wait for transition completion.
     * These masks describe intact parts/open eyes; part-damage is separate. */
    bool raised = g_nef.move05_raised || g_nef.phase == NEF_PHASE_AWAKENED;
    g_nef.vis[0] = !raised ? NEF_VIS_NORMAL :
        (g_nef.move05_raise_step == 1u ? NEF_VIS_RAISING :
         g_nef.move05_raise_step == 2u ? NEF_VIS_NORMAL : NEF_VIS_RAISED);
    for (unsigned i=0;i<3;i++) if (g_nef.broken & (1u<<i))
        g_nef.vis[0]=(g_nef.vis[0] & ~kNefBreak[i].hide) | kNefBreak[i].show;
    g_nef.vis[1] = 0u;
    g_nef.vis[2] = 0u;
    g_nef.vis[3] = 0u;
    if (g_nef.phase == NEF_PHASE_AWAKENED && !g_nef.tail_crystal_attached)
        g_nef.vis[0] &= ~((1u << 15) | (1u << 16));
    memcpy((void *)(GB + actor + 0x110u), g_nef.vis, sizeof(g_nef.vis));
}

/* GU em024_00 DTP[77..84] routes head to condition 1 and the
 * shared wing group to 2. Native thresholds are disabled for both.
 * Use 9D458 so its 5CBE once bit is
 * shared with 99F98 / 9D4F4.
 * Like Ceadeus, only regard the entry as delivered after list readback. */
static void nef_break_rewards(Cpu *c,uint32_t actor) {
    if (!g_nef.broken || g_in_guest_call || actor!=g_nef.actor) return;
    uint32_t q=read32(MAIN+0x188ad90u), rec=read32(actor+0x1428u);
    if (!q || !readable_span(q+0x564u,0x16au) || !readable_span(rec+0x5cbeu,1u)) return;
    uint32_t species=read16(actor+0xb5f0u);
    if (species!=NEF_SPECIES_ID) return;
    for (unsigned cond=1;cond<=2;cond++) {
        unsigned bit=1u<<cond;
        if ((g_nef.break_rewards&bit) || !(g_nef.broken & (cond==1?1u:6u))) continue;
        if (!(read8(rec+0x5cbeu)&bit) && read8(q+0x564u)<60u)
            guest_call4(c,0x9d458u,actor,cond,0u,0u);
        unsigned count=read8(q+0x564u);
        for (unsigned j=0;j<count && j<60u;j++) {
            uint32_t row=q+0x566u+j*6u;
            if (read16(row)==species && read8(row+2)==10u*(cond+1u) &&
                read8(row+3)>0 && read16(row+4)==0) {
                g_nef.break_rewards|=bit;
                if(host_log)host_log("[NefHunt] reward condition=%u group=%u count=%u\n",
                                     cond,read8(row+2),read8(row+3));
                break;
            }
        }
    }
}

/* Capture the actual BDD before the native part accumulator clobbers its
 * arguments. Its signed result includes GU defense and part modifiers.
 * The HP consumer and special part counters stay native. */
#define RVA_NEF_HP_HIT 0x9dd40u
static const uint8_t SIG_RVA_NEF_HP_HIT[16] = {0xf0,0x47,0x2d,0xe9,0x02,0x8b,0x2d,0xed,0x03,0x60,0xa0,0xe1,0x02,0xa0,0xa0,0xe1};
#define RVA_NEF_HUNTER_DAMAGE 0x2f0f04u
static const uint8_t SIG_RVA_NEF_HUNTER_DAMAGE[16] = {0xf0,0x4f,0x2d,0xe9,0x0c,0xd0,0x4d,0xe2,0x02,0x40,0xa0,0xe1,0x00,0xb0,0xa0,0xe3};
/* The HP and part consumers take separate signed inputs. GU 173A24,
 * 176AD0 and 174C0C keep their hit record in r6 across both calls. */
static uint32_t basic_local_player(void);
static bool crystal_bonus(Cpu *c,uint32_t actor,bool hp){
    NefCrystal *x=&g_nef.crystal;
    if(x->state!=CR_HELD || actor!=g_nef.actor || !is_nef_actor(actor) ||
       g_nef.defeated || x->holder!=basic_local_player())return false;
    if(read8(x->holder+0x1054u)!=x->area)return false;
    uint32_t lr=c->r[14]-MAIN,hit=c->r[6];
    bool cat=lr==(hp?0x1751a8u:0x175304u);
    if(!cat && lr!=(hp?0x174020u:0x17420cu) && lr!=(hp?0x177578u:0x177780u))return false;
    if(!readable_span(hit,116u) || read8(hit+109u)!=(cat?4u:1u))return false;
    /* Palico direct hits use type 3, hunter direct hits use type 0. */
    uint32_t owner=read32(hit+(read8(hit+16u)==(cat?3u:0u)?12u:112u));
    if(!owner || !readable_span(owner,0x1055u) || read8(owner+0x1054u)!=x->area)return false;
    if(owner==x->holder)return true;
    float r2=0.f;
    for(unsigned i=0;i<3;i++){
        float d=readf32(owner+64u+4*i)-readf32(x->holder+64u+4*i);
        r2+=d*d;
    }
    return r2<=1500.f*1500.f;
}
static void crystal_boost_hit(Cpu *c,unsigned arg){
    int v=(int16_t)c->r[arg];
    if(v>0 && crystal_bonus(c,c->r[0],arg==3))c->r[arg]=v>10922?32767u:(uint32_t)(v*3);
}
static void hook_nef_hp_hit(Cpu *c){
    crystal_boost_hit(c,3);
    forward_original(c,RVA_NEF_HP_HIT);
}
static void hook_nef_hunter_damage(Cpu *c){
    /* 2EE508 has finished its GU guard decision. 2F0F04 consumes the
     * local damage value before skills, survival checks and 2F0C9C. */
    uint32_t pl=c->r[0];
    if(g_nef.crystal.state==CR_HELD && pl==g_nef.crystal.holder && pl==basic_local_player() &&
       c->r[14]==MAIN+0x2eea94u && is_nef_actor(g_nef.actor) && !g_nef.defeated &&
       (int32_t)c->r[1]>0 && read8(pl+0x1054u)==g_nef.crystal.area)
        c->r[1]=c->r[1]<10u?1u:c->r[1]/10u;
    forward_original(c,RVA_NEF_HUNTER_DAMAGE);
}


static void hook_nef_part_hit(Cpu *c) {
    uint32_t actor=c->r[0], part=c->r[1], row=0;
    int index=-1;
    if (actor && actor==g_nef.actor && (part==0u || part==5u || part==2u) &&
        g_nef.init_hp>0 && is_nef_actor(actor)) {
        switch (c->r[14]-MAIN) {
        case 0x17420cu: row=c->r[11]; break;
        case 0x175304u: row=c->r[10]; break;
        case 0x177780u: row=read32(c->original_sp+0xd0u); break;
        }
        if (row && readable_span(row,10u) && read8(row+8u)==part)
            index=part==2u && read16(row)>=140u && read16(row)<=143u ? 3 : nef_break_index(part,read16(row));
    }
    crystal_boost_hit(c,2);
    forward_original(c,RVA_NEF_PART_HIT);
    int damage=(int16_t)c->r[0];
    if(index==3 && damage>0 && g_nef.ctrl_mode==NEF_CTRL_NORMAL_AI && g_nef.move05_raised &&
       g_nef.tail_crystal_attached && !g_nef.move05_raise_step && !g_nef.defeated){
        NefCrystal *x=&g_nef.crystal;
        if(x->state!=CR_NONE || x->pending)return;
        if(x->remaining<=0)x->remaining=g_nef.init_hp/20;
        x->remaining-=damage;
        /* A blocked loss must wait for another accepted crystal hit. */
        if(x->remaining<=0){
            uint32_t rec=read32(actor+0x1428u);
            if(x->remaining<=0)x->remaining=1;
            uint8_t cat=read8(actor+0x73e0u),act=read8(actor+0x73e1u);
            if(!(g_act.active && g_act.aerial_mode) && read8(rec+0x5cdcu)!=2u &&
               !(read8(rec+0x1a8u)&4u) && (cat<=3 || cat==7 || (cat==10 && act==7)))
                x->pending=true;
        }
        return;
    }

    if (index<0 || index>=3 || damage<=0 || (g_nef.broken & (1u<<index))) return;
    uint32_t total=(g_nef.part_damage[index]+=(uint32_t)damage);
    if ((uint64_t)total*100u >= (uint64_t)g_nef.init_hp*kNefBreak[index].percent) {
        g_nef.broken|=(uint8_t)(1u<<index);
        nef_break_rewards(c,actor);
        sync_nef_vis_mask(actor);
        if(host_log) host_log("[NefHunt] break slot=%d partDamage=%u maxHP=%d mask=%08x\n",
                              index,total,g_nef.init_hp,g_nef.vis[0]);
    }
}

/* XR em120/em_status00.ems mHirumiData. 20A4130 and 20B1FA8 truncate
 * the initial, increment and cap separately. mSubTime is zero. */
static int nef_hirumi_limit(int hp) {
    int limit=(int)(hp*0.15f)+g_nef.hirumi_count*(int)(hp*0.02f);
    int cap=(int)(hp*0.20f);
    return limit<cap ? limit : cap;
}

/* XR 20E3D44 pools part damage before 20B28D4. GU 0x0ADE48 calls 0x0A5900 -> 0x097DDC
 * once per batch; 0x0A590C invokes vtable[218] (+0x368) right before 0x097DDC and
 * 0x0ADE68 invokes vtable[195] (+0x30c, sole uEnemy caller) right after with r1 = r0.
 * Moving both halves onto em024_02's isolated cloned CommonLarge vtable eliminates the
 * global 0x097DEC hook with identical XR pooled-hirumi semantics. */
typedef struct {
    bool active;
    uint32_t actor;
    int hp, limit, left;
    int hit[6], before[6];
} NefHirumiBatch;
static NefHirumiBatch g_hirumi_batch;

static __attribute__((noinline)) void nef_on_pre_reaction_218(uint32_t actor) {
    enum { GROUPS=6, STOCK=958, STRIDE=12, HITS=1160 };
    uint32_t lr = (uint32_t)(uintptr_t)__builtin_return_address(0);
    ((void (*)(uint32_t))(MAIN + RVA_COMMON_SLOT218))(actor);
    if (lr != MAIN + 0x0a5918u) return;
    g_hirumi_batch.active = false;
    if (!actor || actor != g_nef.actor || g_nef.defeated || !is_nef_actor(actor)) return;
    if (read8(actor + 0x61a0u) != 0u || read8(actor + 0x7420u) == 0u) return;
    uint32_t rec = read32(actor + 0x1428u);
    int hp = (int32_t)read32(rec + 0x374u);
    if (hp <= 0 || read8(rec + 931u)) return;
    unsigned blocked = read8(rec + 933u);
    int sum = 0, lead = 0;
    for (int i = 0; i < GROUPS; i++) {
        int h = (blocked & (1u << i)) ? 0 : (int16_t)read16(rec + HITS + 2 * i);
        g_hirumi_batch.hit[i] = h;
        if (h <= 0) continue;
        sum += h;
        if (h > g_hirumi_batch.hit[lead]) lead = i;
    }
    if (!sum) return;
    int limit = nef_hirumi_limit(hp);
    int left = limit - g_nef.hirumi_damage;
    for (int i = 0; i < GROUPS; i++) {
        int h = g_hirumi_batch.hit[i];
        if (h <= 0) continue;
        int stock = left;
        if (i == lead) stock -= sum - h;
        else if (stock <= h) stock = h + 1;
        int b = stock < 1 ? 1 : (stock > 32767 ? 32767 : stock);
        g_hirumi_batch.before[i] = b;
        write16(rec + STOCK + STRIDE * i, (uint16_t)b);
    }
    g_hirumi_batch.actor = actor;
    g_hirumi_batch.hp = hp;
    g_hirumi_batch.limit = limit;
    g_hirumi_batch.left = left;
    g_hirumi_batch.active = true;
}

static __attribute__((noinline)) void nef_on_post_reaction_195(uint32_t actor, uint32_t reacted) {
    enum { GROUPS=6, STOCK=958, STRIDE=12 };
    if (g_hirumi_batch.active && g_hirumi_batch.actor == actor) {
        g_hirumi_batch.active = false;
        if (!g_nef.defeated && is_nef_actor(actor)) {
            uint32_t rec = read32(actor + 0x1428u);
            unsigned mask = read16(rec + 944u), reaction = read16(rec + 942u);
            int used = 0;
            int left = g_hirumi_batch.left;
            for (int i = 0; i < GROUPS; i++) {
                if (g_hirumi_batch.hit[i] <= 0) continue;
                int spent = g_hirumi_batch.before[i] - (int16_t)read16(rec + STOCK + STRIDE * i);
                if (mask & (1u << i)) used = left;
                else if (spent > 0) used += spent;
            }
            if (used >= left && reacted == 1u && (reaction == 3u || reaction == 37u)) {
                g_nef.hirumi_damage = 0;
                if (g_nef.hirumi_count < 10) ++g_nef.hirumi_count;
                if (host_log) host_log("[NefHunt] hirumi threshold=%d next=%d maxHP=%d part=%u reaction=%u\n",
                    g_hirumi_batch.limit, nef_hirumi_limit(g_hirumi_batch.hp), g_hirumi_batch.hp,
                    read8(rec + 946u), reaction);
            } else {
                g_nef.hirumi_damage += used >= left ? left - 1 : used;
            }
        }
    }
    ((void (*)(uint32_t, uint32_t))(MAIN + RVA_COMMON_SLOT195))(actor, reacted);
}

/* Direct zero-overhead joint world matrix reader verified from sub_6053AAD8 (0x53aad8) & MorudomuntoRuntime.c:1385:
 *   nbones = [actor+0x490], bbuf = [actor+0x494], bmap = [actor+0x498], j_idx = [bmap + joint_id] -> bbuf + 0x40 + 0xa0*j_idx! */
static bool get_nef_joint_world_pos(uint32_t actor, uint8_t joint_id, float *wx, float *wy, float *wz) {
    uint32_t nbones = read32(actor + 0x490u);
    uint32_t bbuf = read32(actor + 0x494u);
    uint32_t bmap = read32(actor + 0x498u);
    if (nbones > 0u && nbones <= 128u && bbuf >= 0x10000u && bmap >= 0x10000u && readable_span(bmap + joint_id, 1u)) {
        uint8_t j_idx = read8(bmap + joint_id);
        if (j_idx < nbones && readable_span(bbuf + 0xa0u * (uint32_t)j_idx, 0x50u)) {
            uint32_t moff = bbuf + 0x40u + 0xa0u * (uint32_t)j_idx;
            *wx = readf32(moff + 0u);
            *wy = readf32(moff + 4u);
            *wz = readf32(moff + 8u);
            if (*wx != 0.0f || *wy != 0.0f || *wz != 0.0f) return true;
        }
    }
    return false;
}

static uint8_t get_hunter_fsm_cat(uint32_t actor) {
    uint8_t area = read8(actor + 0x1054u);
    uint32_t sp_va = read32(MAIN + RVA_SPLAYER_GOT);
    uint32_t sp = (sp_va >= 0x10000u) ? read32(sp_va) : 0u;
    if (sp >= 0x10000u) {
        for (unsigned i = 0u; i < 4u; i++) {
            uint32_t pl = read32(sp + 0x1cu + 4u * i);
            if (pl < 0x10000u || read32(pl) < 0x10000u || read8(pl + 0x1054u) != area) continue;
            uint32_t fsm = read32(pl + 0x13c4u);
            if (fsm >= 0x10000u && readable_span(fsm + 0x4d4u, 1u)) return read8(fsm + 0x4d4u);
        }
    }
    return 0u;
}

static void get_nef_pos_and_yaw(uint32_t actor, float *mx, float *my, float *mz, float *yaw_rad);
static bool get_hunter_pos(uint32_t actor, float *ox, float *oy, float *oz);

static float dist3d_pts(float ax, float ay, float az, float bx, float by, float bz) {
    float dx = ax - bx, dy = ay - by, dz = az - bz;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static void diag_emit_move_report(uint32_t actor, const char *reason) {
    if (!g_diag.move_active && !g_diag.in_post_settle) return;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &rx, &ry, &rz, &yaw);
    const char *verdict = "CLEAN";
    if (g_diag.snap_warn_cnt > 0u || g_diag.max_post_end_step_cm > 165.0f) {
        verdict = "CHECK_SNAP";
    } else if (g_diag.shell_linger_warns > 0u) {
        verdict = "CHECK_SHELL_LINGER";
    }
    if (host_log) {
        host_log(
            "[NefDiag][REPORT] #%02u/17 (%s) end=%s dur=%.1ff root_disp=(%+.0f,%+.0f,%+.0f) "
            "max_cg_step=%.1fcm@0x%04x:%.0f post_end_step=%.1fcm "
            "hde=%u shells=%u/%u pels=%u/%u fx=%u/%u/%u(soil=0x%08x,miss=%u) hunter_react=%u VERDICT=%s\n",
            (unsigned)g_diag.move_slot_1based,
            g_diag.move_label ? g_diag.move_label : "AI",
            reason,
            g_diag.move_dur_frames,
            rx - g_diag.start_rx, ry - g_diag.start_ry, rz - g_diag.start_rz,
            g_diag.max_cg_step_cm, (unsigned)g_diag.max_step_mot, g_diag.max_step_frame,
            g_diag.max_post_end_step_cm,
            g_diag.hde_arm_cnt,
            g_diag.shells_spawned, g_diag.shells_ended,
            g_diag.pel_post_cnt, g_diag.pel_stop_cnt,
            g_diag.fx_draw_hits, g_diag.fx_sub_hits, g_diag.fx_pec_hits, g_diag.fx_pec_soil, g_diag.fx_sub_miss,
            g_diag.hunter_react_cnt,
            verdict
        );
    }
    g_diag.move_active = false;
    g_diag.in_post_settle = false;
    g_diag.post_settle_rem = 0.0f;
}

static void diag_begin_move(uint32_t actor, uint8_t slot_1based, const char *label, bool is_native, uint8_t nat_cat, uint16_t serial) {
    if (g_diag.move_active || g_diag.in_post_settle) {
        diag_emit_move_report(actor, "preempted");
    }
    float rx = 0.0f, ry = 0.0f, rz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &rx, &ry, &rz, &yaw);
    float cgx = rx, cgy = ry + 333.0f, cgz = rz;
    get_nef_joint_world_pos(actor, 0u, &cgx, &cgy, &cgz);
    float tx = rx, ty = ry, tz = rz;
    get_nef_joint_world_pos(actor, 144u, &tx, &ty, &tz);
    float hx = rx, hy = ry, hz = rz;
    get_hunter_pos(actor, &hx, &hy, &hz);

    g_diag.move_active = true;
    g_diag.is_native_move = is_native;
    g_diag.native_cat = nat_cat;
    g_diag.in_post_settle = false;
    g_diag.post_settle_rem = 0.0f;
    g_diag.move_slot_1based = slot_1based;
    g_diag.move_serial = serial;
    g_diag.move_label = label;
    g_diag.move_dur_frames = 0.0f;
    g_diag.start_rx = rx; g_diag.start_ry = ry; g_diag.start_rz = rz;
    g_diag.max_cg_step_cm = 0.0f;
    g_diag.max_step_mot = g_nef.last_mot;
    g_diag.max_step_frame = 0.0f;
    g_diag.max_post_end_step_cm = 0.0f;
    g_diag.snap_warn_cnt = 0u;
    g_diag.hde_arm_cnt = 0u;
    g_diag.pel_post_cnt = 0u;
    g_diag.pel_stop_cnt = 0u;
    g_diag.shells_spawned = 0u;
    g_diag.shells_ended = 0u;
    g_diag.shell_linger_warns = 0u;
    g_diag.hunter_react_cnt = 0u;
    g_diag.fx_draw_hits = 0u;
    g_diag.fx_sub_hits = 0u;
    g_diag.fx_sub_miss = 0u;
    g_diag.fx_pec_hits = 0u;
    g_diag.fx_pec_soil = 0u;

    if (host_log) {
        host_log(
            "[NefDiag][START] %s | phase=%u vis=%08x root=(%.0f,%.0f,%.0f) cg=(%.0f,%.0f,%.0f) "
            "hunter_dist=%.0fcm tail_dist=%.0fcm\n",
            label ? label : "NormalAI_Move",
            (unsigned)g_nef.phase, g_nef.vis[0],
            rx, ry, rz, cgx, cgy, cgz,
            dist3d_pts(cgx, cgy, cgz, hx, hy, hz),
            dist3d_pts(tx, ty, tz, hx, hy, hz)
        );
    }
}

static void diag_enter_post_settle(uint32_t actor) {
    (void)actor;
    if (g_diag.move_active) {
        g_diag.move_active = false;
        g_diag.in_post_settle = true;
        g_diag.post_settle_rem = 15.0f; /* Monitor 15 frames of return-to-idle transition for end snaps! */
    }
}

static void diag_log_stage(uint32_t actor, uint8_t new_stage, uint32_t next_mot, float prev_f, float speed, uint32_t tmode) {
    if (!host_log) return;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &rx, &ry, &rz, &yaw);
    float cgx = rx, cgy = ry + 333.0f, cgz = rz;
    get_nef_joint_world_pos(actor, 0u, &cgx, &cgy, &cgz);
    host_log(
        "[NefDiag][STAGE] #%02u stage->%u mot=0x%04x@%.1f -> 0x%04x@0.0 speed=%.2f tmode=%u cg=(%.0f,%.0f,%.0f)\n",
        (unsigned)g_diag.move_slot_1based, (unsigned)new_stage,
        (unsigned)g_nef.last_mot, prev_f, next_mot, speed, tmode, cgx, cgy, cgz
    );
}

static void diag_log_hde_arm(uint32_t actor, uint32_t slot, uint32_t hde_id, uint32_t flags, const char *src) {
    g_diag.hde_arm_cnt++;
    if (!host_log) return;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &rx, &ry, &rz, &yaw);
    float cgx = rx, cgy = ry + 333.0f, cgz = rz;
    get_nef_joint_world_pos(actor, 0u, &cgx, &cgy, &cgz);
    float tx = rx, ty = ry, tz = rz;
    get_nef_joint_world_pos(actor, 144u, &tx, &ty, &tz);
    float hx = rx, hy = ry, hz = rz;
    get_hunter_pos(actor, &hx, &hy, &hz);
    host_log(
        "[NefDiag][HDE-ARM] src=%s slot=%u hde=%u flags=0x%x mot=0x%04x@%.1f dist_cg=%.0fcm dist_tail=%.0fcm\n",
        src, slot, hde_id, flags, (unsigned)g_nef.last_mot, readf32(actor + 0x500u),
        dist3d_pts(cgx, cgy, cgz, hx, hy, hz), dist3d_pts(tx, ty, tz, hx, hy, hz)
    );
}

/* Verified in gu_main_flat.bin (0x07dc2c & 0xdfa4d4): RVA_ATTACK_EX(actor, slot, hde_id, atk_flags)! */
static void arm_nef_hitbox(Cpu *c, uint32_t actor, uint8_t hde0, uint8_t hde1, uint32_t atk_flags, bool rearm) {
    if (hde0 != 0u) {
        if (rearm) guest_call4(c, RVA_ATTACK_FLAG, actor, 0u, 0u, 0u);
        guest_call4(c, RVA_ATTACK_EX, actor, 0u, (uint32_t)hde0, atk_flags);
        diag_log_hde_arm(actor, 0u, (uint32_t)hde0, atk_flags, "nef");
    }
    if (hde1 != 0u) {
        if (rearm) guest_call4(c, RVA_ATTACK_FLAG, actor, 1u, 0u, 0u);
        guest_call4(c, RVA_ATTACK_EX, actor, 1u, (uint32_t)hde1, atk_flags);
        diag_log_hde_arm(actor, 1u, (uint32_t)hde1, atk_flags, "nef");
    }
}

static void disarm_nef_hitboxes(Cpu *c, uint32_t actor) {
    guest_call4(c, RVA_ATTACK_FLAG, actor, 0u, 0u, 0u);
    guest_call4(c, RVA_ATTACK_FLAG, actor, 1u, 0u, 0u);
}

static void restore_nef_ground_physics(Cpu *c, uint32_t actor) {
    if (g_act.variant_control) {
        if (g_act.paired_motion && read16(actor+0x5f4u)==g_act.paired_motion) {
            guest_call_motion(c, RVA_SET_LAYER_MOTION, actor, 0xffffu, 0.0f, 0.0f);
            writef32(actor + 1272u, 1.0f);
            writef32(actor + 1592u, 0.0f);
        }
        g_act.variant_control = false;
        g_act.paired_motion = 0u;
    }
    if (!g_act.aerial_mode) return;
    g_act.aerial_mode = false;
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u && readable_span(rec, 0x200u)) {
        write8(rec + 1468u, 0u);
        guest_call_motion(c, RVA_SET_EXTRA_Y, actor, 0u, 0.0f, 0.0f);
        guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
    }
}

/* XR 1007e434c..1007e448c; GU's implicit 5*dt/linear .1 decay differs.
 * An explicit native extra-Y write keeps the source decay in this action only. */
static float nef_aerial_decay_y(float y, float dt) {
    if (fabsf(y) > 100.0f) return y * powf(0.9f, dt);
    if (y > 10.0f) return fmaxf(-10.0f, y - 10.0f * dt);
    if (y < -10.0f) return fminf(10.0f, y + 10.0f * dt);
    return 0.0f;
}

static inline void set_nef_motion_speed(Cpu *c, uint32_t actor, float rate) {
    /* Verified in sub_60DFC734 / sub_60DFD784 -> sub_600B0870(actor, s0=rate):
     * writes rec+0x398 AND actor+0x50c while scaling blend timing cleanly! */
    /* XR virtual +4e0 (1002e36a4) participates in the final motion clock:
     * HDE row45 before the persistent raise, row40 afterwards. */
    if (actor == g_nef.actor)
        rate *= g_nef.move05_raised ? NEF_XR_SPEED_RAISED : NEF_XR_SPEED_NORMAL;
    guest_call_motion(c, RVA_SET_MOTION_SPEED, actor, 0u, rate, 0.0f);
}

static void end_nef_custom_action(Cpu *c, uint32_t actor) {
    disarm_nef_hitboxes(c, actor);
    restore_nef_ground_physics(c, actor);
    set_nef_motion_speed(c, actor, 1.0f);
    g_act.active = false;
    g_act.kind = NEF_CUST_NONE;
    g_act.finished = true;
    diag_enter_post_settle(actor);
}

/* Emit GU universal roar wave (em024_00c L1 id=90 cm202_050) with initialized cEffectReq. */
static uint32_t emit_nef_roar_wave(Cpu *c, uint32_t actor) {
    uint32_t req = actor + 0xb640u;
    guest_call4(c, RVA_CEFFECTREQ_INIT, req, 0, 0, 0);
    uint8_t area = read8(actor + 0x1054u);
    write8(req + 0x0cu, area);
    uint32_t h = guest_call4(c, RVA_UENEMY_POST_COMMON_PEL, actor, 1u, PEL_ID_COMMON_ROAR_WAVE, req);
    if (h >= 0x10000u) {
        g_diag.pel_post_cnt++;
        if (host_log) host_log("[NefDiag][PEL-POST] list=1 id=%u h=%08x mot=0x%04x@%.1f\n",
                               (unsigned)PEL_ID_COMMON_ROAR_WAVE, h, (unsigned)g_nef.last_mot, readf32(actor + 0x500u));
    }
    return h;
}

static void stop_roar_wave_if_active(Cpu *c) {
    if (g_nef.roar_fx_handle) {
        uint32_t old_h = g_nef.roar_fx_handle;
        guest_call4(c, RVA_EFX_STOP, g_nef.roar_fx_handle, 0, 0, 0);
        g_nef.roar_fx_handle = 0;
        g_nef.roar_fx_ttl = 0.0f;
        g_diag.pel_stop_cnt++;
        if (host_log) host_log("[NefDiag][PEL-STOP] roar_wave h=%08x OK\n", old_h);
    }
}

static void track_nef_pel_handle(Cpu *c, uint32_t h, float ttl_frames) {
    if (h < 0x10000u) return;
    unsigned slot_idx = NEF_PEL_POOL_CAP;
    for (unsigned i = 0u; i < NEF_PEL_POOL_CAP; i++) {
        if (g_nef.pel_pool[i].handle == 0u) {
            slot_idx = i;
            break;
        }
    }
    if (slot_idx >= NEF_PEL_POOL_CAP) {
        slot_idx = g_nef.pel_pool_cursor++ % NEF_PEL_POOL_CAP;
        if (g_nef.pel_pool[slot_idx].handle) {
            uint32_t old_h = g_nef.pel_pool[slot_idx].handle;
            guest_call4(c, RVA_EFX_STOP, old_h, 0u, 0u, 0u);
            g_diag.pel_stop_cnt++;
            if (host_log) host_log("[NefDiag][PEL-STOP] pel[%u] h=%08x OK\n", slot_idx, old_h);
        }
    }
    g_nef.pel_pool[slot_idx].handle = h;
    g_nef.pel_pool[slot_idx].ttl = ttl_frames;
}

static void tick_nef_pel_pool(Cpu *c, float dt) {
    for (unsigned i = 0u; i < NEF_PEL_POOL_CAP; i++) {
        if (!g_nef.pel_pool[i].handle) continue;
        g_nef.pel_pool[i].ttl -= dt;
        if (g_nef.pel_pool[i].ttl <= 0.0f) {
            uint32_t old_h = g_nef.pel_pool[i].handle;
            guest_call4(c, RVA_EFX_STOP, old_h, 0u, 0u, 0u);
            g_nef.pel_pool[i].handle = 0u;
            g_nef.pel_pool[i].ttl = 0.0f;
            g_diag.pel_stop_cnt++;
            if (host_log) host_log("[NefDiag][PEL-STOP] pel[%u] h=%08x OK\n", i, old_h);
        }
    }
}

static bool source_fx_same_action(uint32_t actor) {
    return g_source_fx.valid && g_source_fx.actor == actor && g_act.active &&
        g_act.actor == actor && g_act.serial == g_source_fx.serial &&
        read16(actor + 0x73e8u) == g_source_fx.serial &&
        read8(actor + 0x73e0u) == g_source_fx.cat &&
        read8(actor + 0x73e1u) == g_source_fx.act;
}

static bool source_fx_handle_live(unsigned i) {
    uint32_t h = g_source_fx.timed[i].handle;
    /* +436 is the native PEL id, NOT a generation counter. Every source post
     * below retires any earlier reference to a reused address before tracking. */
    return h >= 0x10000u && read32(h) == MAIN + 0x1731578u &&
        read32(h + 436u) == g_source_fx.timed[i].pel &&
        read8(h + 48u) != 2u && read32(h + 52u) != 0u;
}

static void stop_source_fx_slot(Cpu *c, unsigned i) {
    if (source_fx_handle_live(i) && !g_in_guest_call && lookup(MAIN + RVA_EFX_STOP)) {
        /* All current source flags omit hard-kill bit10. GU 0x32a400(h, 0) calls
         * vtable[+0x9c] -> child[+0x128] (uEffect::finish) to stop emission and
         * preserve already emitted particles for smooth fade-out; arg1=1 hard-kills. */
        guest_call4(c, RVA_EFX_STOP, g_source_fx.timed[i].handle, 0u, 0u, 0u);
        g_diag.pel_stop_cnt++;
    }
    memset(&g_source_fx.timed[i], 0, sizeof(g_source_fx.timed[i]));
}

static void tick_source_fx_life(Cpu *c, uint32_t actor, float dt) {
    if (g_source_fx.actor != actor || read32(actor + 0xb624u) < 0x10000u) {
        memset(&g_source_fx, 0, sizeof(g_source_fx));
        return; /* native owner/resource destruction owns its children */
    }
    for (unsigned i = 0; i < NEF_SOURCE_FX_COUNT; i++) {
        if (!g_source_fx.timed[i].handle) continue;
        if (!source_fx_handle_live(i)) {
            memset(&g_source_fx.timed[i], 0, sizeof(g_source_fx.timed[i]));
            continue;
        }
        bool changed = (g_source_fx.timed[i].attr & 2u) &&
            read16(actor + 0x4b4u) != g_source_fx.timed[i].motion;
        if (g_source_fx.timed[i].ttl > 0.0f) {
            g_source_fx.timed[i].ttl -= dt;
            if (g_source_fx.timed[i].ttl <= 0.0f) changed = true;
        }
        if (changed) stop_source_fx_slot(c, i);
    }
    if (!source_fx_same_action(actor)) g_source_fx.valid = false;
}

static void basic_motion_fx(Cpu *c,uint32_t actor);
static void tick_source_motion_fx(Cpu *c, uint32_t actor) {
    basic_motion_fx(c,actor);
    if (g_in_guest_call) return; /* setMotion's nested callback cannot post. */
    tick_source_fx_life(c, actor, 0.0f); /* Finish attr37 on the accepted change */
    if (!g_act.active || g_act.actor != actor ||
        g_act.serial != read16(actor + 0x73e8u) ||
        g_act.cat != read8(actor + 0x73e0u) || g_act.act != read8(actor + 0x73e1u)) {
        tick_source_fx_life(c, actor, 0.0f);
        return;
    }
    float frame = readf32(actor + 0x500u);
    uint16_t motion = g_nef.last_mot;
    if (!(frame >= 0.0f) || motion < 0x022au || motion > 0x0244u) return;
    bool same_action = source_fx_same_action(actor);
    bool new_motion = !same_action || g_source_fx.epoch != g_nef.motion_epoch ||
        g_source_fx.motion != motion;
    bool rewound = !new_motion && frame < g_source_fx.frame;
    if (!same_action) tick_source_fx_life(c, actor, 0.0f);
    if (new_motion || rewound) {
        g_source_fx.consumed = 0u;
        /* Explicit start offsets and natural loop starts skip the part of the
         * animation that was not played. Late resource readiness does not. */
        float start = rewound ? frame : g_nef.motion_start;
        for (unsigned i = 0; i < NEF_SOURCE_FX_COUNT; i++)
            if (kNefSourceFx[i].motion == motion && kNefSourceFx[i].frame < start)
                g_source_fx.consumed |= UINT64_C(1) << i;
        g_source_fx.actor = actor;
        g_source_fx.serial = g_act.serial;
        g_source_fx.cat = g_act.cat;
        g_source_fx.act = g_act.act;
        g_source_fx.epoch = g_nef.motion_epoch;
        g_source_fx.motion = motion;
        g_source_fx.valid = true;
    }
    g_source_fx.frame = frame;
    /* The native poster reads actor+b624. Wait on its real producer; never
     * manufacture a ready root or mark pending records consumed while waiting. */
    if (read32(actor + 0xb624u) < 0x10000u ||
        !lookup(MAIN + RVA_CEFFECTREQ_INIT) || !lookup(MAIN + RVA_POST_PEL_EFFECT)) return;
    for (unsigned i = 0; i < NEF_SOURCE_FX_COUNT; i++) {
        const NefSourceFx *e = &kNefSourceFx[i];
        uint64_t bit = UINT64_C(1) << i;
        /* XR 100066838 reads primary sequence (100ab18e0), and calls
         * 100ab1270 with channel=0. The blend layer does not post another XFS
         * stream. Its authored records remain available, not double emitted. */
        if (e->motion != motion || e->frame > frame || (g_source_fx.consumed & bit)) continue;
        uint32_t req = actor + 0xb640u;
        guest_call4(c, RVA_CEFFECTREQ_INIT, req, 0u, 0u, 0u);
        write8(req + 0x0cu, read8(actor + 0x1054u));
        /* Release the previous owned occurrence before the factory can reuse
         * its address; native one-shot completion needs no adapter action. */
        stop_source_fx_slot(c, i);
        uint32_t h = guest_call4(c, RVA_POST_PEL_EFFECT, actor, 2u, e->pel, req);
        /* A native rejection is an attempted occurrence, not a perpetual retry
         * or an owned handle. New playback/loop epochs may attempt it again. */
        g_source_fx.consumed |= bit;
        if (h < 0x10000u) continue;
        g_diag.pel_post_cnt++;
        /* Native GU motion notices would also terminate attr04/34, unlike XR.
         * Keep the owner ref (+320); detach only sequence notices (+404). */
        if (read32(h) == MAIN + 0x1731578u) write32(h + 404u, 0u);
        for (unsigned k = 0; k < NEF_SOURCE_FX_COUNT; k++)
            if (g_source_fx.timed[k].handle == h)
                memset(&g_source_fx.timed[k], 0, sizeof(g_source_fx.timed[k]));
        if (e->life > 0.0f || (e->attr & 2u)) {
            g_source_fx.timed[i].handle = h;
            g_source_fx.timed[i].ttl = e->life;
            g_source_fx.timed[i].motion = motion;
            g_source_fx.timed[i].pel = e->pel;
            g_source_fx.timed[i].attr = e->attr;
        }
    }
}

/* Setup cEffectReq with exact world coordinates verified from Efx_exc (sub_604A1D34):
 *   req + 0x0c = area, req + 0x1c |= 1u, req + 0xc0..0xc8 = (wx, wy, wz)! */
static void init_world_effect_req(Cpu *c, uint32_t actor, uint32_t req, float wx, float wy, float wz) {
    guest_call4(c, RVA_CEFFECTREQ_INIT, req, 0u, 0u, 0u);
    write8(req + 0x0cu, read8(actor + 0x1054u));
    write32(req + 0x1cu, read32(req + 0x1cu) | 1u);
    writef32(req + 0xc0u, wx);
    writef32(req + 0xc4u, wy);
    writef32(req + 0xc8u, wz);
    write32(req + 0xccu, 0u);
}

static void emit_nef_crystal_shockwave(Cpu *c, uint32_t actor) {
    if (read32(actor + 0xb624u) < 0x10000u) return;
    uint32_t req = actor + 0xb640u;
    float mx, my, mz, yaw;
    get_nef_pos_and_yaw(actor, &mx, &my, &mz, &yaw);
    if (g_act.kind == NEF_CUST_PHASE2_TRANS ||
        (g_act.kind == NEF_CUST_NOVA_COMBO && g_act.stage == 0u)) {
        float ty;
        if (!get_nef_joint_world_pos(actor, 144u, &mx, &ty, &mz)) return;
    }
    init_world_effect_req(c, actor, req, mx, my + 8.0f, mz);
    uint32_t h = guest_call4(c, RVA_POST_PEL_EFFECT, actor, 2u, PEL_ID_CRYSTAL_SHOCKWAVE, req);
    if (h >= 0x10000u) {
        track_nef_pel_handle(c, h, 24.0f);
        g_diag.pel_post_cnt++;
        if (host_log) host_log("[NefDiag][PEL-POST] list=2 id=%u h=%08x ttl=24.0f mot=0x%04x@%.1f\n",
                               (unsigned)PEL_ID_CRYSTAL_SHOCKWAVE, h, (unsigned)g_nef.last_mot, readf32(actor + 0x500u));
    }
}

/* Private cm202_002 contains only terrain-independent sand layers. World placement
 * is required: chest-joint PEL 20 is unrelated to a tail/ground impact. */
static void emit_nef_desert_sand_burst_at(Cpu *c, uint32_t actor, float bx, float by, float bz) {
    uint32_t req = actor + 0xb640u;

    init_world_effect_req(c, actor, req, bx, by, bz);
    uint32_t h2 = guest_call4(c, RVA_UENEMY_POST_COMMON_PEL, actor, 1u, PEL_ID_COMMON_WORLD_SAND, req);
    if (h2 >= 0x10000u) {
        track_nef_pel_handle(c, h2, 26.0f);
        g_diag.pel_post_cnt++;
        if (host_log) host_log("[NefDiag][PEL-POST] list=1 id=%u h=%08x pos=(%.0f,%.0f,%.0f) mot=0x%04x@%.1f\n",
                               (unsigned)PEL_ID_COMMON_WORLD_SAND, h2, bx, by, bz, (unsigned)g_nef.last_mot, readf32(actor + 0x500u));
    }
}

static void emit_nef_desert_sand_burst(Cpu *c, uint32_t actor) {
    float mx = 0.0f, my = 0.0f, mz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &mx, &my, &mz, &yaw);
    emit_nef_desert_sand_burst_at(c, actor, mx + sinf(yaw) * 180.0f, my + 12.0f, mz + cosf(yaw) * 180.0f);
}

static void emit_nef_tail_sand_burst(Cpu *c, uint32_t actor) {
    float mx = 0.0f, my = 0.0f, mz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &mx, &my, &mz, &yaw);
    float tx, ty, tz;
    if (!get_nef_joint_world_pos(actor, 144u, &tx, &ty, &tz)) return;
    emit_nef_desert_sand_burst_at(c, actor, tx, my + 12.0f, tz);
    if (g_nef.phase == NEF_PHASE_AWAKENED && read32(actor + 0xb624u) >= 0x10000u) {
        uint32_t req = actor + 0xb640u;
        init_world_effect_req(c, actor, req, tx, my + 8.0f, tz);
        uint32_t h = guest_call4(c, RVA_POST_PEL_EFFECT, actor, 2u, 2101u, req);
        track_nef_pel_handle(c, h, 24.0f);
    }
}

static void get_nef_pos_and_yaw(uint32_t actor, float *mx, float *my, float *mz, float *yaw_rad) {
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u && readable_span(rec, 0x60u)) {
        float rx = readf32(rec + 0x40u);
        float ry = readf32(rec + 0x44u);
        float rz = readf32(rec + 0x48u);
        if (rx != 0.0f || ry != 0.0f || rz != 0.0f) {
            *mx = rx; *my = ry; *mz = rz;
            *yaw_rad = (float)read16(rec + 0x54u) * (6.283185307f / 65536.0f);
            return;
        }
    }
    *mx = readf32(actor + 0x40u);
    *my = readf32(actor + 0x44u);
    *mz = readf32(actor + 0x48u);
    *yaw_rad = (float)read16(actor + 0xfecu) * (6.283185307f / 65536.0f);
}

static bool get_hunter_pos(uint32_t actor, float *ox, float *oy, float *oz) {
    uint8_t area = read8(actor + 0x1054u);
    uint32_t sp_va = read32(MAIN + RVA_SPLAYER_GOT);
    uint32_t sp = (sp_va >= 0x10000u) ? read32(sp_va) : 0u;
    if (sp >= 0x10000u) {
        for (unsigned i = 0u; i < 4u; i++) {
            uint32_t pl = read32(sp + 0x1cu + 4u * i);
            if (pl < 0x10000u || read32(pl) < 0x10000u) continue;
            if (read8(pl + 0x1054u) != area) continue;
            *ox = readf32(pl + 0x40u);
            *oy = readf32(pl + 0x44u);
            *oz = readf32(pl + 0x48u);
            return true;
        }
    }
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u && readable_span(rec, 0x1e0u)) {
        *ox = readf32(rec + 0x1d0u);
        *oy = readf32(rec + 0x1d4u);
        *oz = readf32(rec + 0x1d8u);
        return true;
    }
    return false;
}

static void spawn_nef_shell00_ex(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    float vx, float vy, float vz,
    uint16_t pitch_u16, uint16_t yaw_u16,
    float scale, float lifetime);
static void spawn_nef_shell00_angles(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    uint16_t pitch_u16, uint16_t yaw_u16,
    float scale, float lifetime);
static void spawn_nef_shell00(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    float vx, float vy, float vz,
    float scale, float lifetime);
static void nef_mws_retire_all(Cpu *c, uint32_t owner);
static void nef_mws_tick_all(Cpu *c, uint32_t actor, float dt, bool local);

static void spawn_aimed_crystal_fan(Cpu *c, uint32_t actor, uint32_t sub_id, int count, float spread_rad, float speed, float scale, float life) {
    float mx = 0.0f, my = 0.0f, mz = 0.0f, mon_yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &mx, &my, &mz, &mon_yaw);
    float origin_x = mx, origin_y = my + 185.0f, origin_z = mz;
    bool mouth_origin = sub_id == NEF_SH00_CRYSTAL_BEAM;
    if (mouth_origin && !get_nef_joint_world_pos(actor, 4u, &origin_x, &origin_y, &origin_z)) return;
    float hx = mx + sinf(mon_yaw) * 600.0f, hy = my + 40.0f, hz = mz + cosf(mon_yaw) * 600.0f;
    get_hunter_pos(actor, &hx, &hy, &hz);
    float base_yaw = atan2f(hx - origin_x, hz - origin_z);
    float spawn_y = origin_y;
    float dy = (hy + 95.0f) - spawn_y;
    float dist_xz = sqrtf((hx - origin_x) * (hx - origin_x) + (hz - origin_z) * (hz - origin_z));
    float dist_3d = sqrtf(dist_xz * dist_xz + dy * dy);
    float horiz_speed = speed;
    float vy = -0.35f;
    if (dist_3d > 80.0f) {
        vy = speed * (dy / dist_3d);
        /* Keep gentle trajectory above sloping sand dunes so 3D rocks/ruins/spears never stub into sand early! */
        if (vy < -1.10f) vy = -1.10f;
        if (vy > speed * 0.14f) vy = speed * 0.14f;
        float h2 = speed * speed - vy * vy;
        horiz_speed = (h2 > 1.0f) ? sqrtf(h2) : speed * 0.5f;
    }
    for (int i = 0; i < count; i++) {
        float off_ang = (count > 1) ? (((float)i - 0.5f * (float)(count - 1)) * spread_rad) : 0.0f;
        float yaw = base_yaw + off_ang;
        float dx = sinf(yaw);
        float dz = cosf(yaw);
        spawn_nef_shell00(
            c, actor, sub_id,
            mouth_origin ? origin_x : mx + dx * 240.0f, spawn_y,
            mouth_origin ? origin_z : mz + dz * 240.0f,
            dx * horiz_speed, vy, dz * horiz_speed,
            scale, life
        );
    }
}

static void spawn_ground_crystal_pillars(Cpu *c, uint32_t actor, int count, float base_dist) {
    /* Fair, telegraphed 3D sapphire crystal pillar eruption radiating from Nef-Garmat's slam/tail! */
    float mx = 0.0f, my = 0.0f, mz = 0.0f, mon_yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &mx, &my, &mz, &mon_yaw);
    float hx = mx + sinf(mon_yaw) * 500.0f, hy = my, hz = mz + cosf(mon_yaw) * 500.0f;
    get_hunter_pos(actor, &hx, &hy, &hz);
    float base_yaw = atan2f(hx - mx, hz - mz);
    int n = (count < 1) ? 1 : count;
    for (int i = 0; i < n; i++) {
        float ang = base_yaw + ((n > 1) ? (((float)i - 0.5f * (float)(n - 1)) * 0.62f) : 0.0f);
        float dist = base_dist + (float)(i % 2) * 140.0f;
        /* em120_001.mod AABB verified: y in [-5.2, +60.7] -> pivot is at exact ground base y=0!
         * Spawn rooted on terrain (my + 0.0f, vy = 0.0f) for 38f matching the 38f shell lifetime (eo+4 is terrain mask)! */
        spawn_nef_shell00(
            c, actor, NEF_SH00_CRYSTAL_PILLAR,
            mx + sinf(ang) * dist, my, mz + cosf(ang) * dist,
            0.0f, 0.0f, 0.0f, 1.35f, 38.0f
        );
    }
}

/* BGM delegated to GU native stage selector (matching Moru CL02; private opus/stqr kept on disk). */

/* ==================== 2. Nef-Garmat Phase Transformation & Exclusive Combat Hooks ==================== */

#define NEF_SHOWCASE_COUNT 31u


static void basic_player_pull(Cpu *c,uint32_t player);
static void crystal_player_late(Cpu *c,uint32_t pl);
static void basic_pull_tick(uint32_t actor,float dt);

#include "nef_basic_source.h"
#include "nef_move05_runtime.h"
#include "nef_move06_runtime.h"
#include "nef_move07_runtime.h"
static bool emit_nef_source_impact_group(Cpu *c, uint32_t actor, bool tail, bool blue);
#include "nef_move08_runtime.h"
#include "nef_move09_runtime.h"
#include "nef_move14_runtime.h"
#include "nef_move15_runtime.h"
#include "nef_move16_runtime.h"
#include "nef_a05_runtime.h"
#include "nef_a14_runtime.h"
#include "nef_a15_runtime.h"
#include "nef_a09_runtime.h"
#include "nef_a10_runtime.h"
#include "nef_a03_runtime.h"
static uint16_t nef_hunt_yaw(uint32_t rec) {
    float dx=readf32(rec+0x1d0u)-readf32(rec+0x40u);
    float dz=readf32(rec+0x1d8u)-readf32(rec+0x48u);
    return (uint16_t)((int32_t)(atan2f(dx,dz)*10430.f+.5f)-read16(rec+0x54u));
}
static void nef_hunt_air_continue(Cpu *c,uint32_t actor);
/* A07 uses the paired-tail executor. Only its requested entry is PREVIEW_224. */
static bool nef_accepted_kind(NefCustomKind kind) {
    if (kind==NEF_CUST_PREVIEW_224)
        return g_act.kind==NEF_CUST_SOURCE_TAIL08 && g_act.source_a07;
    return g_act.kind==kind;
}
#include "nef_basic_runtime.h"
#include "nef_crystal_runtime.h"
#include "nef_shell_mws1.h"
#include "nef_common_large.h"

static void diag_tick_frame(uint32_t actor, float dt) {
    uint32_t rec = read32(actor + 0x1428u);
    float rx = 0.0f, ry = 0.0f, rz = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &rx, &ry, &rz, &yaw);
    float cgx = rx, cgy = ry + 333.0f, cgz = rz;
    get_nef_joint_world_pos(actor, 0u, &cgx, &cgy, &cgz);
    float cur_f = readf32(actor + 0x500u);
    uint8_t tmode = (rec >= 0x10000u && readable_span(rec + 0x1bau, 1u)) ? read8(rec + 0x1bau) : 0u;
    uint8_t pl_cat = get_hunter_fsm_cat(actor);

    /* 1. Continuous rendered Pelvis CG & Root step/snap monitor across ALL frames (including post-move idle!) */
    if (g_diag.prev_pose_valid) {
        float d_cg = dist3d_pts(cgx, cgy, cgz, g_diag.prev_cgx, g_diag.prev_cgy, g_diag.prev_cgz);
        float d_root = dist3d_pts(rx, ry, rz, g_diag.prev_rx, g_diag.prev_ry, g_diag.prev_rz);
        float norm_dt = (dt >= 0.25f) ? dt : 0.25f;
        float step_per_30f = d_cg / norm_dt;
        if (g_diag.move_active) {
            if (step_per_30f > g_diag.max_cg_step_cm) {
                g_diag.max_cg_step_cm = step_per_30f;
                g_diag.max_step_mot = g_nef.last_mot;
                g_diag.max_step_frame = cur_f;
            }
        } else if (g_diag.in_post_settle) {
            if (step_per_30f > g_diag.max_post_end_step_cm) {
                g_diag.max_post_end_step_cm = step_per_30f;
            }
        }
        if (step_per_30f > 165.0f) {
            if (g_diag.move_active || g_diag.in_post_settle) g_diag.snap_warn_cnt++;
            if (host_log) {
                host_log(
                    "[NefDiag][SNAP-WARN] #%02u mot=0x%04x@%.1f -> 0x%04x@%.1f | step=%.1fcm/f (raw_cg=%.1fcm raw_root=%.1fcm) "
                    "cg=(%.0f,%.0f,%.0f)->(%.0f,%.0f,%.0f) tmode=%u->%u\n",
                    (unsigned)g_diag.move_slot_1based,
                    (unsigned)g_diag.prev_mot, g_diag.prev_frame,
                    (unsigned)g_nef.last_mot, cur_f,
                    step_per_30f, d_cg, d_root,
                    g_diag.prev_cgx, g_diag.prev_cgy, g_diag.prev_cgz,
                    cgx, cgy, cgz,
                    (unsigned)g_diag.prev_tmode, (unsigned)tmode
                );
            }
        }
    }
    g_diag.prev_pose_valid = true;
    g_diag.prev_rx = rx; g_diag.prev_ry = ry; g_diag.prev_rz = rz;
    g_diag.prev_cgx = cgx; g_diag.prev_cgy = cgy; g_diag.prev_cgz = cgz;
    g_diag.prev_mot = g_nef.last_mot;
    g_diag.prev_frame = cur_f;
    g_diag.prev_tmode = tmode;

    /* 2. Hunter damage / ear-cover / knockback FSM reaction detector */
    if (pl_cat != g_diag.prev_pl_cat) {
        if ((g_diag.move_active || g_diag.in_post_settle) && pl_cat >= 2u) {
            g_diag.hunter_react_cnt++;
            if (host_log) {
                float hx = rx, hy = ry, hz = rz;
                get_hunter_pos(actor, &hx, &hy, &hz);
                host_log("[NefDiag][HUNTER-REACT] #%02u pl_cat=%u->%u mot=0x%04x@%.1f dist_cg=%.0fcm\n",
                         (unsigned)g_diag.move_slot_1based, (unsigned)g_diag.prev_pl_cat, (unsigned)pl_cat,
                         (unsigned)g_nef.last_mot, cur_f, dist3d_pts(cgx, cgy, cgz, hx, hy, hz));
            }
        }
        g_diag.prev_pl_cat = pl_cat;
    }

    /* 3. Observe native shell expiration; diagnostics never mutate lifetime. */
    for (unsigned si = 0u; si < NEF_DIAG_SHELL_SLOTS; si++) {
        NefDiagShellSlot *sl = &g_diag.shells[si];
        if (!sl->active) continue;
        sl->lived_frames += dt;
        bool alive = (sl->sh >= 0x10000u && readable_span(sl->sh, 0x1630u) && read8(sl->sh + 4u) == 1u);
        if (!alive) {
            sl->active = false;
            g_diag.shells_ended++;
            if (host_log) {
                host_log("[NefDiag][SHELL-END] sub=%u sh=%08x lived=%.1ff (target=%.0ff) CLEAN\n",
                         sl->sub_id, sl->sh, sl->lived_frames, sl->target_life);
            }
        } else if (!sl->linger_reported && sl->lived_frames > sl->target_life + 25.0f) {
            sl->linger_reported = true;
            g_diag.shell_linger_warns++;
            if (host_log) {
                host_log("[NefDiag][SHELL-LINGER-WARN] sub=%u sh=%08x lived=%.1ff > target=%.0ff (observation only)\n",
                         sl->sub_id, sl->sh, sl->lived_frames, sl->target_life);
            }
        }
    }

    /* 4. Native move completion & 15-frame post-end settle scorecard timer */
    if (g_diag.move_active) {
        g_diag.move_dur_frames += dt;
        if (g_diag.is_native_move) {
            uint8_t cur_cat = read8(actor + 0x73e0u);
            uint16_t cur_ser = read16(actor + 0x73e8u);
            if (cur_cat != g_diag.native_cat || cur_ser != g_diag.move_serial) {
                diag_enter_post_settle(actor);
            }
        }
    } else if (g_diag.in_post_settle) {
        g_diag.post_settle_rem -= dt;
        if (g_diag.post_settle_rem <= 0.0f) {
            diag_emit_move_report(actor, "completed");
        }
    }
}

/* A lethal hit can precede GU's next action dispatch. Do not let a
 * still-matching serial tick another attack, or replace the death motion. */
static bool nef_defeated(Cpu *c,uint32_t actor,uint32_t rec) {
    if (actor!=g_nef.actor || rec<0x10000u) return false;
    if ((int32_t)read32(rec+0x370u)>0) {g_nef.had_hp=true;return false;}
    if (!g_nef.had_hp) return false;
    if (!g_nef.defeated) {
        g_nef.defeated=true;
        crystal_clear(c,actor,false);
        g_nef.manual_fire_pending=false;
        g_nef.pending_phase2_trans=false;
        g_nef.pending_aerial_shot=false;
        if (g_basic_beam.actor==actor) basic_stop_beam(c,read32(actor+0xb624u));
        if (g_act.active && g_act.actor==actor) {
            move07_release(c,actor);
            move15_release(c,actor);
            a05_release(c,actor);
            disarm_nef_hitboxes(c,actor);
            restore_nef_ground_physics(c,actor);
            set_nef_motion_speed(c,actor,1.0f);
            g_act.active=false;
            g_act.kind=NEF_CUST_NONE;
        }
        if(g_move05.owner==actor)move05_forget(c);
        if(g_nef.roar_fx_handle)stop_roar_wave_if_active(c);
        tick_source_fx_life(c,actor,0.f);
    }
    return true;
}

/* A first command can reach 125 before the regular slot119 update.
 * Share initialization only. Slot119 remains the sole hunt clock. */
static void nef_begin_hunt(uint32_t actor) {
    if (g_nef.actor != actor) {
        memset(&g_move05, 0, sizeof(g_move05));
        memset(&g_move07, 0, sizeof(g_move07));
        memset(&g_move15, 0, sizeof(g_move15));
        memset(&g_a05, 0, sizeof(g_a05));
        memset(&g_source_fx, 0, sizeof(g_source_fx));
        memset(&g_basic_beam, 0, sizeof(g_basic_beam));
        memset(&g_nef, 0, sizeof(g_nef));
        memset(&g_act, 0, sizeof(g_act));
        memset(&g_diag, 0, sizeof(g_diag));
        g_nef.actor = actor;
        g_nef.burst_cd=3600.f;
        g_nef.phase = NEF_PHASE_NORMAL;
        g_nef.tail_crystal_attached = false;
        g_nef.pending_phase2_trans = false;
        g_nef.exclusive_cd = 20.0f;
        g_nef.ctrl_mode = NEF_CTRL_NORMAL_AI;
        g_nef.crystal_trial=TRIAL_OFF;
    }
}

static void nef_sync_attack_rate(Cpu *c, uint32_t actor) {
    if (g_nef.actor != actor) return;
    if (g_nef.move05_raised != g_nef.last_synced_raised) {
        g_nef.last_synced_raised = g_nef.move05_raised;
        guest_call4(c, 0x0c0528u, actor, 0u, 0u, 0u);
    }
}

uint8_t nef_is_raised(uint32_t actor) {
    return (actor && actor == g_nef.actor && g_nef.move05_raised) ? 1u : 0u;
}

static void nef_tick_timers(Cpu *c, uint32_t actor, uint32_t rec, float dt, bool local) {
    nef_begin_hunt(actor);
    nef_break_rewards(c, actor);
    if (nef_defeated(c, actor, rec)) {
        nef_mws_retire_all(c, actor);
        basic_fx_life(c, actor, dt);
        basic_motion_fx(c, actor);
        sync_nef_vis_mask(actor);
        return;
    }
    tick_move05_objects(c, actor, dt);
    basic_pull_tick(actor, dt);
    if (g_nef.roar_fx_handle) {
        g_nef.roar_fx_ttl -= dt;
        if (g_nef.roar_fx_ttl <= 0.0f) {
            stop_roar_wave_if_active(c);
        }
    }
    tick_nef_pel_pool(c, dt);
    tick_source_fx_life(c, actor, dt);
    basic_fx_life(c, actor, dt);
    if (g_nef.exclusive_cd > 0.0f) g_nef.exclusive_cd -= dt;
    if (g_nef.aerial_shot_cd > 0.0f) g_nef.aerial_shot_cd -= dt;
    if (g_nef.post_land_grace_cd > 0.0f) g_nef.post_land_grace_cd -= dt;

    if (rec >= 0x10000u && readable_span(rec, 0x520u)) {
        g_nef.init_hp = (int32_t)read32(rec + 0x374u);
    }
    g_nef.breath_cd = fmaxf(0.0f, g_nef.breath_cd - dt);
    g_nef.flight_cd = fmaxf(0.0f, g_nef.flight_cd - dt);
    if (g_nef.move05_raised) g_nef.burst_cd = fmaxf(0.0f, g_nef.burst_cd - dt);
    crystal_tick(c, actor, dt);
    nef_mws_tick_all(c, actor, dt, local);
    move05_suppress_rage(c, actor);
    diag_tick_frame(actor, dt);
}



static bool can_safe_backhop(uint32_t actor) {
    /* Forlorn Citadel (m27) Arena 1 spans roughly Z=-2600..+5200, X=-2600..+1600 (center ~(-560, +1300)). */
    float ax = 0.0f, ay = 0.0f, az = 0.0f, yaw = 0.0f;
    get_nef_pos_and_yaw(actor, &ax, &ay, &az, &yaw);
    float dx = ax - (-560.0f);
    float dz = az - 1300.0f;
    return (dx * dx + dz * dz) <= (2200.0f * 2200.0f);
}



static void start_nef_custom_action(Cpu *c, uint32_t actor, uint32_t rec, NefCustomKind kind, uint16_t serial, uint8_t cat, uint8_t act) {
    if(kind==NEF_CUST_SOURCE_BASIC){start_basic(c,actor,rec,serial,cat,act);return;}
    if(kind==NEF_CUST_SOURCE_A03){start_a03(c,actor,rec,serial,cat,act);return;}
    if(kind==NEF_CUST_NOVA_COMBO){start_a10(c,actor,rec,serial,cat,act);return;}
    if(kind==NEF_CUST_SOURCE_A09){start_a09(c,actor,rec,serial,cat,act);return;}
    if(kind==NEF_CUST_PREVIEW_224 || kind==NEF_CUST_PREVIEW_225 || kind==NEF_CUST_PREVIEW_226) {
        start_tail_pair(c,actor,rec,serial,cat,act,true);return;
    }
    if(kind==NEF_CUST_AERIAL_DIVE) {start_a15(c,actor,rec,serial,cat,act);return;}
    if (kind == NEF_CUST_SOURCE_A14) {start_a14(c,actor,rec,serial,cat,act);return;}
    if (kind == NEF_CUST_SOURCE_A05) {start_a05(c,actor,rec,serial,cat,act);return;}
    if (kind == NEF_CUST_BACKHOP_RUINS) {
        start_move16(c,actor,rec,serial,cat,act);return;
    }
    if (kind == NEF_CUST_RUINS_ERUPT) {
        start_move15(c,actor,rec,serial,cat,act);return;
    }
    if (kind == NEF_CUST_CRYSTAL_BEAM) {
        start_move14(c, actor, rec, serial, cat, act);
        return;
    }
    if (kind == NEF_CUST_PHASE2_TRANS) {
        start_move09(c, actor, rec, serial, cat, act);
        return;
    }
    if (kind == NEF_CUST_SOURCE_TAIL08) {
        start_move08(c, actor, rec, serial, cat, act);
        return;
    }
    if (kind == NEF_CUST_ARC_CHARGE_R || kind == NEF_CUST_ARC_CHARGE_L) {
        start_move06(c, actor, rec, serial, cat, act, kind);
        return;
    }
    if (kind == NEF_CUST_CRYSTAL_LUNGE) {
        start_move05(c, actor, rec, serial, cat, act);
        return;
    }
    if (kind == NEF_CUST_CRYSTAL_BURST) {
        start_move07(c, actor, rec, serial, cat, act);
        return;
    }
    memset(&g_act, 0, sizeof(g_act));
    g_act.active = true;
    g_act.aerial_mode = false;
    g_act.kind = kind;
    g_act.actor = actor;
    g_act.serial = serial;
    g_act.cat = cat;
    g_act.act = act;
    g_act.stage = 0u;
    g_act.flags = 0u;
    g_act.stage_elapsed = 0.0f;

    write8(rec + 0x1a1u, 1u);
    /* Grounded entry starts at native mode0. The accepted aerial entry below
     * acquires mode3 and replaces its host float offset with source baseData. */
    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
    guest_call4(c, RVA_STOP_MOVE, actor, 0u, 0u, 0u);
    disarm_nef_hitboxes(c, actor);

    uint32_t mot0 = NEF_MOT_LUNGE_START;
    float speed0 = 1.55f;
    switch (kind) {
        case NEF_CUST_GROUND_TAIL_WHIP: mot0 = NEF_MOT_GROUND_TAIL_WHIP; speed0 = 1.05f; break;
        case NEF_CUST_CRYSTAL_LUNGE:  mot0 = NEF_MOT_LUNGE_START;   speed0 = 1.55f; break;
        case NEF_CUST_CRYSTAL_PILLAR: mot0 = NEF_MOT_PILLAR_START;  speed0 = 1.55f; break;

        case NEF_CUST_RUINS_ERUPT:    mot0 = NEF_MOT_RUINS_CHARGE;  speed0 = 1.55f; break;
        case NEF_CUST_BACKHOP_RUINS:  mot0 = NEF_MOT_BACKHOP_START; speed0 = 1.20f; break;
        case NEF_CUST_NOVA_COMBO:     mot0 = NEF_MOT_LUNGE_START;   speed0 = 1.55f; break;
        case NEF_CUST_AERIAL_DIVE: mot0 = NEF_MOT_AERIAL_TAKEOFF; speed0 = 1.0f; break;
        case NEF_CUST_PREVIEW_222:
        case NEF_CUST_PREVIEW_223:
        case NEF_CUST_PREVIEW_224:
        case NEF_CUST_PREVIEW_225:
        case NEF_CUST_PREVIEW_226:
            /* Original routes: 205 -> (222 + 223), 224 -> (225 + 226).
             * The old five isolated previews split simultaneous channels. */
            mot0 = kind <= NEF_CUST_PREVIEW_223 ? NEF_MOT_PILLAR_START : 0x0242u;
            speed0 = 1.0f;
            break;
        default: break;
    }
    /* Smooth 8.0f blend from standing/turning idle (b0 == (0,333,0) matches Stage-0 f0 == (0,333,0) within 0..1.6mm!) */
    uint32_t epoch = g_nef.motion_epoch;
    guest_call_motion(c, RVA_SET_MOTION, actor, mot0,
        (kind == NEF_CUST_AERIAL_DIVE || kind >= NEF_CUST_PREVIEW_222) ? 4.0f : 8.0f, 0.0f);
    if (kind == NEF_CUST_AERIAL_DIVE || kind >= NEF_CUST_PREVIEW_222) {
        /* Native sequence consumer must accept before acquiring air control. */
        if (g_nef.motion_epoch == epoch || read16(actor + 0x4b4u) != mot0) {
            g_act.active = false;
            g_act.kind = NEF_CUST_NONE;
            write8(rec + 0x1a1u, 0u);
            return;
        }
        g_act.owned_motion = (uint16_t)mot0;
    }
    if (kind >= NEF_CUST_PREVIEW_222 && kind <= NEF_CUST_PREVIEW_226) {
        g_act.variant_control = true;
        g_act.combat_frame = -1.0f;
    }
    if (kind == NEF_CUST_AERIAL_DIVE) {
          /* Both natives use mode3 and rec+460 for their model float offset.
           * Replace GU's constructed Kushala offset with the original EBD
           * scalar (580), registered at source baseData+178. */
          guest_call4(c, RVA_SET_TARGET_MODE, actor, 3u, 0u, 0u);
          writef32(rec + 460u, NEF_AERIAL_FLOAT_OFFSET);
          write8(rec + 1468u, 1u);
        g_act.aerial_mode = true;
        float tx = readf32(rec + 0x240u), tz = readf32(rec + 0x248u);
        float dx = tx - readf32(rec + 0x40u), dz = tz - readf32(rec + 0x48u);
        float dist = sqrtf(dx*dx + dz*dz);
        float speed = fminf(dist / 49.0f, 40.0f);
        float inv = dist < 1.1920929e-7f ? 1.0f : 1.0f / dist;
        g_act.aerial_vx = dx * inv * speed;
        g_act.aerial_vz = dz * inv * speed;
    }
    set_nef_motion_speed(c, actor, speed0);
    /* Arm Stage-0 HDE rows whose (start_f, dur_f) live in Stage 0! */
    if (kind == NEF_CUST_GROUND_TAIL_WHIP) {
        /* 0x0204 (117f) in grounded tmode=0: slot 0 = HDE 34 main wide tail whip (f50..70), slot 1 = HDE 18 (f0..38)! */
        arm_nef_hitbox(c, actor, NEF_HDE_TAIL_WHIP_MAIN, NEF_HDE_TAIL_WHIP_SUB, 0u, true);
    } else if (kind == NEF_CUST_CRYSTAL_LUNGE || kind == NEF_CUST_NOVA_COMBO) {
        /* 0x022A: tail plunges deep into sand @ f140..215 (tail_y = -264cm)! */
        arm_nef_hitbox(c, actor, NEF_HDE_TAIL_EXCAVATE, 0u, 0u, true);
    } else if (kind == NEF_CUST_BACKHOP_RUINS) {
        /* 0x0238: tail whips forward (tail_z = +813cm @ f40) as Nef-Garmat leaps back! */
        arm_nef_hitbox(c, actor, NEF_HDE_BACKHOP_TAIL, 0u, 0u, true);
    }
    if (host_log) {
        host_log("[NefGarmatRuntime] start exclusive kind=%u mot=0x%04x (phase=%u act=%u:%u)\n",
                 (unsigned)kind, mot0, (unsigned)g_nef.phase, (unsigned)cat, (unsigned)act);
    }
}

/* Source 1002df428 / 1002e1188 code-side effects. Native defaults, complete
 * group masks and original dependencies are used; no guessed shell ID. */
static bool emit_nef_source_impact_group(Cpu *c, uint32_t actor, bool tail, bool blue) {
    if (read32(actor + 0xb624u) < 0x10000u) return false;
    uint32_t req = actor + 0xb640u;
    guest_call4(c, RVA_CEFFECTREQ_INIT, req, 0u, 0u, 0u);
    write8(req + 0x0cu, read8(actor + 0x1054u));
    if (tail) {
        float tx, ty, tz, bx, by, bz;
        if (!get_nef_joint_world_pos(actor,144u,&tx,&ty,&tz) ||
            !get_nef_joint_world_pos(actor,143u,&bx,&by,&bz)) return false;
        uint32_t rec = read32(actor + 0x1428u);
        /* XR follow1/relation2 freezes an identity basis at joint144;
         * its offset then places the result at root Y. GU follow1 means aim
         * at the joint instead, so reuse the verified world request path. */
        init_world_effect_req(c,actor,req,tx,readf32(rec + 0x44u),tz);
        write32(req + 0x14u, read32(req + 0x14u) | 2u);
        float yaw = atan2f(tx-bx,tz-bz) + 3.14159265358979323846f;
        /* The actual pose caller 6031D92C converts request degrees to radians
         * before 60321694; do not infer the wire unit from that leaf. */
        writef32(req + 0x34u, yaw * (180.0f / 3.14159265358979323846f));
    }
    uint32_t pid = 2300u + (tail ? 0u : 2u) + blue;
    uint32_t h = guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,pid,req);
    if (h >= 0x10000u) g_diag.pel_post_cnt++;
    return true; /* rejection consumes this occurrence; no permanent retry */
}
static bool emit_nef_source_impact(Cpu *c, uint32_t actor, bool tail) {
    return emit_nef_source_impact_group(c, actor, tail, g_nef.phase == NEF_PHASE_AWAKENED);
}

static void tick_nef_custom_action(Cpu *c, uint32_t actor) {
    if(g_act.kind==NEF_CUST_CRYSTAL_LOSS){crystal_reaction(c,actor);return;}
    if (g_act.kind==NEF_CUST_ROUTE){tick_nef_route(c,actor);return;}
    if (g_act.source_move05) { tick_move05(c, actor); return; }
    if (g_act.source_move07) { tick_move07(c, actor); return; }
    if (g_act.source_move08) { tick_move08(c, actor); return; }
    if (g_act.source_move09) { tick_move09(c, actor); return; }
    if(g_act.source_basic){tick_basic(c,actor);return;}
    if(g_act.source_a03){tick_a03(c,actor);return;}
    if(g_act.source_a10){tick_a10(c,actor);return;}
    if(g_act.source_a09){tick_a09(c,actor);return;}
    if (g_act.source_move14) { tick_move14(c, actor); return; }
    if (g_act.source_move15) { tick_move15(c, actor); return; }
    if (g_act.source_move16) { tick_move16(c, actor); return; }
    if (g_act.source_a05) { tick_a05(c, actor); return; }
    if (g_act.source_a14) { tick_a14(c, actor); return; }
    if (g_act.source_a15) { tick_a15(c, actor); return; }
    if (g_act.kind == NEF_CUST_ARC_CHARGE_R || g_act.kind == NEF_CUST_ARC_CHARGE_L) { tick_move06(c, actor); return; }
    float cur_f = readf32(actor + 0x500u);
    float dt = get_unit_dt(actor);
    g_act.stage_elapsed += dt;
    bool mot_end = (cur_f >= 15.0f) && (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u);

    /* ALL multi-stage transitions wait until exact (frames - 4) where b0 matches Stage+1 frame 0 within 2mm! */
    switch (g_act.kind) {
        case NEF_CUST_AERIAL_DIVE: {
            uint32_t rec = read32(actor + 0x1428u);
            if (g_act.stage == 0u) {
                  write8(rec + 1468u, 1u); /* XR 1007f2544, including exit tick */
                if (cur_f >= 50.0f) {
                    /* XR 1007f6e80: world-XZ translation, native frame delta. */
                    writef32(rec + 0x40u, readf32(rec + 0x40u) + g_act.aerial_vx * dt);
                    writef32(rec + 0x48u, readf32(rec + 0x48u) + g_act.aerial_vz * dt);
                }
                if (mot_end) {
                    uint32_t epoch = g_nef.motion_epoch;
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_AERIAL_HOVER, 4.0f, 0.0f);
                    if (g_nef.motion_epoch != epoch && read16(actor + 0x4b4u) == NEF_MOT_AERIAL_HOVER) {
                        g_act.owned_motion = NEF_MOT_AERIAL_HOVER;
                        g_act.stage = 1u;
                        g_act.aerial_timer = 4.0f;
                    }
                }
            } else if (g_act.stage == 1u) {
                  /* XR state11 no longer sets rec+430. GU 600A5198 has already
                   * cleared its equivalent rec+1468; BF340 fits after the model.
                   * Keep native mode3 and its source float offset until the
                   * source timer requests landing mode0. */
                guest_call_motion(c, RVA_SET_EXTRA_Y, actor, 0u,
                    g_act.aerial_timer * 0.25f * 1196.71728515625f, 0.0f);
                g_act.aerial_timer = fmaxf(0.0f, g_act.aerial_timer - dt);
                if (g_act.aerial_timer <= 0.0f) {
                    uint32_t epoch = g_nef.motion_epoch;
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_AERIAL_DIVE, 0.0f, 0.0f);
                    if (g_nef.motion_epoch != epoch && read16(actor + 0x4b4u) == NEF_MOT_AERIAL_DIVE) {
                        g_act.owned_motion = NEF_MOT_AERIAL_DIVE;
                        g_act.stage = 2u;
                        arm_nef_hitbox(c,actor,g_nef.phase == NEF_PHASE_AWAKENED ?
                            NEF_HDE_SOURCE_LAND_BLUE : NEF_HDE_SOURCE_LAND,0u,0u,true);
                          guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                          /* Preserve this tick's explicit extra-Y. Source mode0
                           * does not clear it when accepting motion221. */
                    }
                }
              } else {
                  if (!(g_act.flags & 1u) && cur_f >= 2.0f && emit_nef_source_impact(c,actor,false))
                      g_act.flags |= 1u;
                  guest_call_motion(c, RVA_SET_EXTRA_Y, actor, 0u,
                      nef_aerial_decay_y(readf32(rec + 0x5cu), dt), 0.0f);
                  if (mot_end) end_nef_custom_action(c, actor);
            }
            break;
        }
        case NEF_CUST_PREVIEW_222:
        case NEF_CUST_PREVIEW_223:
        case NEF_CUST_PREVIEW_224:
        case NEF_CUST_PREVIEW_225:
        case NEF_CUST_PREVIEW_226: {
            if (g_act.stage == 0u) {
                /* Source turn window (70,96], 2 degrees/source frame. */
                float before = g_act.combat_frame;
                float span = fmaxf(0.0f, fminf(cur_f,96.0f)-fmaxf(before,70.0f));
                if (span > 0.0f) {
                    /* 60076CC4 reads the real target producer rec+1D0 and
                     * writes rec+54; C27CC later copies it to displayed yaw.
                     * Its limiter already multiplies actor dt. */
                    uint32_t limit=(uint32_t)(2.0f*span/dt*65536.0f/360.0f+0.5f);
                    guest_call4(c,RVA_TURN_TO_TARGET,actor,limit,32768u,0u);
                }
                float t=fminf(1.0f,fmaxf(0.0f,(cur_f-120.0f)/63.0f));
                set_nef_motion_speed(c,actor,1.0f+0.3999999761581421f*t);
                g_act.combat_frame=cur_f;
                if (cur_f >= 183.0f) {
                    uint16_t primary=g_act.kind <= NEF_CUST_PREVIEW_223 ? 0x0240u : 0x0243u;
                    uint32_t epoch=g_nef.motion_epoch;
                    guest_call_motion(c,RVA_SET_MOTION,actor,primary,4.0f,0.0f);
                    if (g_nef.motion_epoch != epoch && read16(actor+0x4b4u)==primary) {
                        g_act.owned_motion=primary;
                        guest_call_motion(c,RVA_SET_LAYER_MOTION,actor,primary+1u,4.0f,0.0f);
                        if (read16(actor+0x5f4u) != primary+1u) {
                            end_nef_custom_action(c,actor); break;
                        }
                        g_act.paired_motion=primary+1u;
                        g_act.stage=1u;g_act.combat_frame=-1.0f;
                        set_nef_motion_speed(c,actor,1.0f);
                        writef32(actor+0x64cu,1.399999976158142f);
                        arm_nef_hitbox(c,actor,g_nef.phase == NEF_PHASE_AWAKENED ?
                            NEF_HDE_SOURCE_TAIL_BLUE : NEF_HDE_SOURCE_TAIL,0u,0u,true);
                    }
                }
            } else {
                writef32(actor+0x64cu,cur_f < 34.0f ? 1.399999976158142f : 1.0f);
                if (cur_f < 48.0f) {
                    uint32_t rec=read32(actor+0x1428u);
                    float dx=readf32(rec+0x1d0u)-readf32(rec+0x40u);
                    float dz=readf32(rec+0x1d8u)-readf32(rec+0x48u);
                    uint16_t angle=(uint16_t)(int32_t)floorf(atan2f(dx,dz)*(32768.0f/3.14159265358979323846f)+0.5f);
                    float weight=1.0f+((float)(uint16_t)(angle-read16(rec+0x54u))-18204.0f)/-18205.0f;
                    weight=g_act.kind <= NEF_CUST_PREVIEW_223 ? fminf(0.6f,fmaxf(0.0f,weight)) :
                        fminf(1.0f,fmaxf(0.4f,weight));
                    writef32(actor+1272u,weight);writef32(actor+1592u,1.0f-weight);
                }
                if (!(g_act.flags & 1u) && cur_f >= 62.0f && emit_nef_source_impact(c,actor,true))
                    g_act.flags |= 1u;
                if (mot_end) end_nef_custom_action(c,actor);
            }
            break;
        }
        case NEF_CUST_GROUND_TAIL_WHIP:
            /* 0x0204 (117f) grounded tail whip (tmode=0): real HDE 34 + HDE 18, desert sand sweep dust @ f48! */
            if (!(g_act.flags & 1u) && cur_f >= 48.0f) {
                g_act.flags |= 1u;
                emit_nef_desert_sand_burst(c, actor);
                guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 1u, 0u);
            }
            if (!(g_act.flags & 2u) && cur_f >= 82.0f) {
                g_act.flags |= 2u;
                disarm_nef_hitboxes(c, actor);
            }
            if (mot_end || cur_f >= 115.0f || g_act.stage_elapsed >= 160.0f) {
                end_nef_custom_action(c, actor);
            }
            break;


        case NEF_CUST_CRYSTAL_PILLAR:
            /* 0x022F (exact loop=120: b0=(-1.1,291.3,-18.4)) -> 0x0230 (0.0mm match, endPos=(+57,0,+146)!): */
            if (g_act.stage == 0u) {
                if (cur_f <= 105.0f) guest_call4(c, RVA_TURN_TO_TARGET, actor, 3u, 0u, 0u);
                if (cur_f >= 120.0f || g_act.stage_elapsed >= 180.0f) {
                    diag_log_stage(actor, 1u, NEF_MOT_PILLAR_RELEASE, cur_f, 1.15f, 0u);
                    g_act.stage = 1u;
                    g_act.stage_elapsed = 0.0f;
                    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_PILLAR_RELEASE, 4.0f, 0.0f);
                    set_nef_motion_speed(c, actor, 1.15f);
                    arm_nef_hitbox(c, actor, NEF_HDE_CLAW_SLAP, NEF_HDE_TAIL_LOW_SWEEP, 0u, true);
                }
            } else {
                if (!(g_act.flags & 1u) && cur_f >= 51.0f) {
                    g_act.flags |= 1u;
                    emit_nef_desert_sand_burst(c, actor);
                    if (g_nef.phase == NEF_PHASE_AWAKENED) {
                        spawn_aimed_crystal_fan(c, actor, NEF_SH00_CRYSTAL_SPEAR, 3, 0.28f, 46.0f, 1.30f, 42.0f);
                    } else {
                        spawn_aimed_crystal_fan(c, actor, NEF_SH00_SAND_BOULDER, 1, 0.0f, 42.0f, 1.75f, 46.0f);
                    }
                    guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 2u, 0u);
                }
                if (!(g_act.flags & 2u) && cur_f >= 110.0f) {
                    g_act.flags |= 2u;
                    disarm_nef_hitboxes(c, actor);
                }
                if (!(g_act.flags & 4u) && cur_f >= 135.0f) {
                    g_act.flags |= 4u;
                    if (g_nef.phase == NEF_PHASE_AWAKENED) {
                        spawn_ground_crystal_pillars(c, actor, 2, 340.0f);
                        emit_nef_crystal_shockwave(c, actor);
                        guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 1u, 0u);
                    }
                }
                if (mot_end || cur_f >= 307.0f || g_act.stage_elapsed >= 360.0f) {
                    g_nef.exclusive_cd = 65.0f;
                    end_nef_custom_action(c, actor);
                }
            }
            break;

        case NEF_CUST_RUINS_ERUPT:
            /* 0x023A (exact loop=112: b0=(120.9,365.9,-23.5)) -> 0x023B (f0=(121.8,366.3,-21.7), 1.8mm match!): */
            if (g_act.stage == 0u) {
                if (cur_f <= 100.0f) guest_call4(c, RVA_TURN_TO_TARGET, actor, 3u, 0u, 0u);
                if (cur_f >= 112.0f || g_act.stage_elapsed >= 180.0f) {
                    diag_log_stage(actor, 1u, NEF_MOT_RUINS_RELEASE, cur_f, 1.15f, 0u);
                    g_act.stage = 1u;
                    g_act.stage_elapsed = 0.0f;
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_RUINS_RELEASE, 4.0f, 0.0f);
                    set_nef_motion_speed(c, actor, 1.15f);
                    arm_nef_hitbox(c, actor, NEF_HDE_RUINS_BODY_SLAM, 0u, 0u, true);
                }
            } else {
                if (!(g_act.flags & 1u) && cur_f >= 90.0f) {
                    g_act.flags |= 1u;
                    spawn_aimed_crystal_fan(c, actor, NEF_SH00_ANCIENT_RUIN, 1, 0.0f, 38.0f, 0.90f, 46.0f);
                }
                if (!(g_act.flags & 4u) && cur_f >= 169.0f) {
                    g_act.flags |= 4u;
                    spawn_ground_crystal_pillars(c, actor, 2, 360.0f);
                    emit_nef_desert_sand_burst(c, actor);
                    emit_nef_crystal_shockwave(c, actor);
                    guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 2u, 0u);
                }
                if ((g_act.flags & 4u) && !(g_act.flags & 2u) && cur_f >= 198.0f) {
                    g_act.flags |= 2u;
                    disarm_nef_hitboxes(c, actor);
                }
                if (mot_end || cur_f >= 301.0f || g_act.stage_elapsed >= 360.0f) {
                    g_nef.exclusive_cd = 68.0f;
                    end_nef_custom_action(c, actor);
                }
            }
            break;

        case NEF_CUST_BACKHOP_RUINS:
            /* 0x0238 (114f: jumps back f76..112 -> play to f111!) -> rebased 0x0239 (b255(0)==0, play to f184
             * where b0==(0,333,0)!) -> 0x023A (cut at exact loop=112!) -> 0x023B (303f): ZERO teleport, 100% grounded! */
            if (g_act.stage == 0u) {
                if (mot_end || cur_f >= 111.0f || g_act.stage_elapsed >= 180.0f) {
                    diag_log_stage(actor, 1u, NEF_MOT_BACKHOP_LAND, cur_f, 1.25f, 0u);
                    g_act.stage = 1u;
                    g_act.stage_elapsed = 0.0f;
                    disarm_nef_hitboxes(c, actor);
                    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_BACKHOP_LAND, 4.0f, 0.0f);
                    set_nef_motion_speed(c, actor, 1.25f);
                }
            } else if (g_act.stage == 1u) {
                if (cur_f >= 120.0f) guest_call4(c, RVA_TURN_TO_TARGET, actor, 4u, 0u, 0u);
                if (mot_end || cur_f >= 184.0f || g_act.stage_elapsed >= 230.0f) {
                    diag_log_stage(actor, 2u, NEF_MOT_RUINS_CHARGE, cur_f, 1.55f, 0u);
                    g_act.stage = 2u;
                    g_act.stage_elapsed = 0.0f;
                    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_RUINS_CHARGE, 6.0f, 0.0f);
                    set_nef_motion_speed(c, actor, 1.55f);
                }
            } else if (g_act.stage == 2u) {
                if (cur_f <= 100.0f) guest_call4(c, RVA_TURN_TO_TARGET, actor, 3u, 0u, 0u);
                if (cur_f >= 112.0f || g_act.stage_elapsed >= 180.0f) {
                    diag_log_stage(actor, 3u, NEF_MOT_RUINS_RELEASE, cur_f, 1.15f, 0u);
                    g_act.stage = 3u;
                    g_act.stage_elapsed = 0.0f;
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_RUINS_RELEASE, 4.0f, 0.0f);
                    set_nef_motion_speed(c, actor, 1.15f);
                    arm_nef_hitbox(c, actor, NEF_HDE_RUINS_BODY_SLAM, 0u, 0u, true);
                }
            } else {
                if (!(g_act.flags & 1u) && cur_f >= 90.0f) {
                    g_act.flags |= 1u;
                    spawn_aimed_crystal_fan(c, actor, NEF_SH00_ANCIENT_RUIN, 1, 0.0f, 38.0f, 0.90f, 46.0f);
                    spawn_aimed_crystal_fan(c, actor, NEF_SH00_CRYSTAL_SPEAR, 2, 0.42f, 46.0f, 1.30f, 42.0f);
                }
                if (!(g_act.flags & 4u) && cur_f >= 169.0f) {
                    g_act.flags |= 4u;
                    emit_nef_desert_sand_burst(c, actor);
                    emit_nef_crystal_shockwave(c, actor);
                    guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 2u, 0u);
                }
                if ((g_act.flags & 4u) && !(g_act.flags & 2u) && cur_f >= 198.0f) {
                    g_act.flags |= 2u;
                    disarm_nef_hitboxes(c, actor);
                }
                if (mot_end || cur_f >= 301.0f || g_act.stage_elapsed >= 360.0f) {
                    g_nef.exclusive_cd = 72.0f;
                    end_nef_custom_action(c, actor);
                }
            }
            break;

        case NEF_CUST_NOVA_COMBO:
            /* 0x022A (exact loop=142, 1.5mm match!) -> 0x022C (455f, endPos=(-47,0,+369) with grounded targetMode=0!): */
            if (g_act.stage == 0u) {
                if (cur_f <= 125.0f) guest_call4(c, RVA_TURN_TO_TARGET, actor, 3u, 0u, 0u);
                if (!(g_act.flags & 8u) && cur_f >= 122.0f) {
                    g_act.flags |= 8u;
                    emit_nef_tail_sand_burst(c, actor);
                    emit_nef_crystal_shockwave(c, actor);
                    guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 1u, 0u);
                }
                if (cur_f >= 142.0f || g_act.stage_elapsed >= 200.0f) {
                    diag_log_stage(actor, 1u, NEF_MOT_NOVA_COMBO, cur_f, 1.15f, 0u);
                    emit_nef_tail_sand_burst(c, actor);
                    g_act.stage = 1u;
                    g_act.flags = 0u;
                    g_act.stage_elapsed = 0.0f;
                    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_NOVA_COMBO, 4.0f, 0.0f);
                    set_nef_motion_speed(c, actor, 1.15f);
                    arm_nef_hitbox(c, actor, NEF_HDE_NOVA_TAIL_RIP, NEF_HDE_NOVA_CLIMAX_SLAM, 0u, true);
                }
            } else {
                if (!(g_act.flags & 1u) && cur_f >= 130.0f) {
                    g_act.flags |= 1u;
                    spawn_ground_crystal_pillars(c, actor, 2, 320.0f);
                    emit_nef_desert_sand_burst(c, actor);
                    emit_nef_crystal_shockwave(c, actor);
                    guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 1u, 0u);
                }
                if (!(g_act.flags & 2u) && cur_f >= 238.0f) {
                    g_act.flags |= 2u;
                    spawn_ground_crystal_pillars(c, actor, 3, 360.0f);
                    spawn_aimed_crystal_fan(c, actor, NEF_SH00_CRYSTAL_SPEAR, 3, 0.34f, 48.0f, 1.30f, 42.0f);
                    emit_nef_desert_sand_burst(c, actor);
                    emit_nef_crystal_shockwave(c, actor);
                    guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0u, 2u, 0u);
                }
                if (!(g_act.flags & 4u) && cur_f >= 280.0f) {
                    g_act.flags |= 4u;
                    disarm_nef_hitboxes(c, actor);
                }
                if (mot_end || cur_f >= 452.0f || g_act.stage_elapsed >= 480.0f) {
                    g_nef.exclusive_cd = 72.0f;
                    end_nef_custom_action(c, actor);
                }
            }
            break;

        default:
            end_nef_custom_action(c, actor);
            break;
    }
}

#include "nef_hunt_runtime.h"

void nef_on_spawn(uint32_t actor, uint32_t set_id, uint32_t revision, uint8_t area) {
    (void)area;
    if (!actor) return;
    if (instance != actor ||
        (g_nef.spawn_bound && (g_nef.spawn_set_id != set_id || g_nef.spawn_rev != revision))) {
        nef_created(actor);
    }
    nef_begin_hunt(actor);
    g_nef.spawn_set_id = set_id;
    g_nef.spawn_rev = revision;
    g_nef.spawn_bound = true;
    uint32_t rec = read32(actor + 0x1428u);
    if (rec >= 0x10000u && readable_span(rec, 0x520u)) {
        g_nef.init_hp = (int32_t)read32(rec + 0x374u);
    }
    sync_nef_vis_mask(actor);
}

void nef_on_area(uint32_t actor, uint8_t area) {
    (void)area;
    if (!actor || actor != instance) return;
    uint32_t scratch[160] __attribute__((aligned(16)));
    Cpu cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r[13] = (uint32_t)(scratch + 144);
    nef_mws_retire_all(&cpu, actor);
}

void nef_retire_if_absent(uint32_t active_actor) {
    if (instance && instance != active_actor) {
        nef_created(0u);
    }
}

static void nef_finish_action_125(Cpu *c, uint32_t actor, uint32_t rec, uint8_t cat, bool local) {
    if (!local) return;
    if (cat == 13u) {
        /* 0x082538 returns 0 while cat == 13; hand spawn exit through universal endAction. */
        guest_call4(c, RVA_UENEMY_END_ACTION, actor, 0u, 0u, 0u);
    } else {
        /* Schedule EMC immediately inside 0x0A59FC (0x0A5B7C -> 0x82ddc -> 0x0A5BD0)
         * so the next action starts on the SAME frame before 0x0A5E74/0x0A6084/0x0A649C,
         * preserving exact pose continuity without flashing 0:1 idle or wrapping old clips. */
        write8(rec + 0x1a1u, 255u);
        guest_call4(c, 0x082510u, actor, 0u, 0u, 0u);
    }
}

/* Isolated CommonLarge cloned vtable slot 119 (0x0ADE84, pre-0x0A59FC):
 * single per-frame clock for timers, MWS1 projectiles, crystal, and vis mask. */
static __attribute__((noinline)) void nef_on_update_119(uint32_t actor) {
    if (!is_nef_actor(actor)) {
        ((void (*)(uint32_t))(MAIN + RVA_COMMON_SLOT119))(actor);
        return;
    }
    uint32_t rec = read32(actor + 0x1428u);
    if (rec < 0x10000u || !readable_span(rec, 0x200u)) return;

    uint32_t scratch[160] __attribute__((aligned(16)));
    Cpu cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r[13] = (uint32_t)(scratch + 144);
    Cpu *c = &cpu;
    bool local = (read8(actor + 0x7420u) != 0u);

    uint16_t cur_mot = read16(actor + 0x4b4u);
    if (cur_mot != g_nef.last_mot) {
        nef_record_motion(cur_mot, 0.0f);
    }

    float dt = get_unit_dt(actor);
    nef_tick_timers(c, actor, rec, dt, local);
    nef_sync_attack_rate(c, actor);
    sync_nef_vis_mask(actor);
}

/* Isolated CommonLarge cloned vtable slot 125 (0x0A5CB8 inside 0x0A59FC, pre-0x0A6084):
 * runs Nef's CommonLarge outer dispatcher & XR action executors BEFORE root-motion,
 * animation blend capture (0x95123c), and skeleton pose evaluation (0x0A6298/0x0A649C).
 * Zero Kushala (0xDF****) calls or +0xCAC0 reads. */
static __attribute__((noinline)) void nef_on_action_125(uint32_t actor) {
    if (!is_nef_actor(actor)) {
        ((void (*)(uint32_t))(MAIN + RVA_COMMON_SLOT125))(actor);
        return;
    }
    uint32_t rec = read32(actor + 0x1428u);
    if (rec < 0x10000u || !readable_span(rec, 0x200u)) return;

    uint32_t scratch[160] __attribute__((aligned(16)));
    Cpu cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r[13] = (uint32_t)(scratch + 144);
    Cpu *c = &cpu;

    nef_begin_hunt(actor);
    uint8_t cat = read8(actor + 0x73e0u);
    uint8_t act = read8(actor + 0x73e1u);
    uint16_t serial = read16(actor + 0x73e8u);
    bool local = (read8(actor + 0x7420u) != 0u);

    if (g_nef.defeated) {
        if (cat == 11u) nef_dispatch_group11(c, actor, act);
        nef_sync_attack_rate(c, actor);
        sync_nef_vis_mask(actor);
        return;
    }

    g_act.finished = false;
    uint8_t done = 0u;

    if (local && crystal_begin_break(c, actor, rec, cat, act, serial)) {
        if (g_act.finished) nef_finish_action_125(c, actor, rec, cat, local);
        nef_sync_attack_rate(c, actor);
        sync_nef_vis_mask(actor);
        return;
    }

    /* Continue active custom action; auto-release immediately if interrupted by flinch/trip/mount/death. */
    if (g_act.active) {
        bool preview = g_act.kind >= NEF_CUST_PREVIEW_222 && g_act.kind <= NEF_CUST_PREVIEW_226;
        bool owns_motion = !preview || read16(actor + 0x4b4u) == g_act.owned_motion;
        if (preview && g_act.paired_motion)
            owns_motion = owns_motion && read16(actor + 0x5f4u) == g_act.paired_motion;
        if (g_act.kind == NEF_CUST_AERIAL_DIVE)
            owns_motion = read16(actor + 0x4b4u) == g_act.owned_motion;
        if (g_act.kind==NEF_CUST_ROUTE || g_act.kind==NEF_CUST_CRYSTAL_LOSS || g_act.source_basic || g_act.source_a03 || g_act.source_a10 || g_act.source_a09 || g_act.source_move05 || g_act.source_move07 || g_act.source_move09 || g_act.source_move14 || g_act.source_move15 || g_act.source_move16 || g_act.source_a05 || g_act.source_a14 || g_act.source_a15 || (g_act.kind == NEF_CUST_ARC_CHARGE_R || g_act.kind == NEF_CUST_ARC_CHARGE_L))
            owns_motion = read16(actor + 0x4b4u) == g_act.owned_motion;
        if (g_act.kind==NEF_CUST_ROUTE || g_act.kind==NEF_CUST_CRYSTAL_LOSS || g_act.source_basic || g_act.source_a03 || g_act.source_a10 || g_act.source_a09 || g_act.source_move05 || g_act.source_move07 || g_act.source_move08 || g_act.source_move09 || g_act.source_move14 || g_act.source_move15 || g_act.source_move16 || g_act.source_a05 || g_act.source_a14 || g_act.source_a15 || g_act.kind == NEF_CUST_ARC_CHARGE_R || g_act.kind == NEF_CUST_ARC_CHARGE_L)
            owns_motion = owns_motion && move05_unit_live(actor) &&
                read32(actor+0xb624u)==g_act.source_arc_channel;
        if (g_act.source_move08) {
            owns_motion = owns_motion && read16(actor + 0x4b4u) == g_act.owned_motion;
            if (g_act.paired_motion)
                owns_motion = owns_motion && read16(actor + 0x5f4u) == g_act.paired_motion;
        }
        if (move05_unit_live(actor) && read32(actor+0xb624u)>=0x10000u &&
            g_act.actor == actor && g_act.serial == serial && g_act.cat == cat && g_act.act == act && owns_motion) {
            tick_source_motion_fx(c, actor);
            tick_nef_custom_action(c, actor);
            tick_source_motion_fx(c, actor);
            if (g_act.finished && read8(actor + 0x73e0u) == cat &&
                read8(actor + 0x73e1u) == act && read16(actor + 0x73e8u) == serial) {
                nef_finish_action_125(c, actor, rec, cat, local);
            }
            nef_sync_attack_rate(c, actor);
            sync_nef_vis_mask(actor);
            return;
        }
        move05_release(c, actor);
        move07_release(c, actor);
        move15_release(c, actor);
        a05_release(c, actor);
        disarm_nef_hitboxes(c, actor);
        restore_nef_ground_physics(c, actor);
        set_nef_motion_speed(c, actor, 1.0f);
        g_act.active = false;
        g_act.kind = NEF_CUST_NONE;
        if (g_basic_beam.actor == actor) basic_stop_beam(c, read32(actor + 0xb624u));
        tick_source_fx_life(c, actor, 0.0f);
        if (g_diag.move_active) diag_emit_move_report(actor, "interrupted");
    }

    uint8_t step0 = read8(rec + 0x1a1u);
    if (step0 == 255u) {
        if (local && read8(actor + 0x72f0u) == 0u && readf32(actor + 0x7300u) <= 0.0f) {
            guest_call4(c, RVA_UENEMY_END_ACTION, actor, 0u, 0u, 0u);
        }
        return;
    }

    bool xr_window = (cat == 7u) || (cat == 4u && act == 0u);
    if (xr_window) {
        if (!local) {
            basic_motion_fx(c, actor);
            nef_sync_attack_rate(c, actor);
            sync_nef_vis_mask(actor);
            return;
        }
        if (step0 == 0u && (!g_nef.has_rolled_serial || g_nef.last_rolled_serial != serial)) {
            g_nef.has_rolled_serial = true;
            g_nef.last_rolled_serial = serial;
            if ((int32_t)read32(rec + 0x370u) <= 0 || !move05_unit_live(actor) ||
                read32(actor + 0xb624u) < 0x10000u) {
                /* Wait for real resource bind; emit idle motion 2 instead of stalling. */
                done = nef_dispatch_outer(c, actor, rec, 0u, 1u);
            } else {
                bool air = (cat == 7u && act == 9u && read8(rec + 0x1bau) == 3u);
                bool started = false;
                for (unsigned attempt = 0u; attempt < 8u && !started; ++attempt) {
                    g_act.finished = false;
                    uint8_t macro = 0u;
                    NefCustomKind picked = nef_hunt_select(rec, (uint16_t)(serial + attempt), &macro, air, attempt == 0u);
                    if (picked == NEF_CUST_ROUTE) {
                        nef_route_start(c, actor, macro, serial, cat, act, false, air);
                        if (g_act.active) {
                            started = true;
                        }
                    } else if (picked != NEF_CUST_NONE) {
                        diag_begin_move(actor, 0u, "XR_Ground", false, cat, serial);
                        start_nef_custom_action(c, actor, rec, picked, serial, cat, act);
                        if (g_act.active && nef_accepted_kind(picked) &&
                            g_act.actor == actor && g_act.serial == serial) {
                            nef_hunt_accept(macro);
                            started = true;
                        } else {
                            end_nef_custom_action(c, actor);
                        }
                    }
                }
                if (!started) {
                    done = 1u;
                }
            }
        } else if (!g_act.active) {
            done = 1u;
        }
    } else {
        done = nef_dispatch_outer(c, actor, rec, cat, act);
    }

    if (!g_act.active) basic_motion_fx(c, actor);
    if ((done || g_act.finished) && read8(actor + 0x73e0u) == cat &&
        read8(actor + 0x73e1u) == act && read16(actor + 0x73e8u) == serial) {
        nef_finish_action_125(c, actor, rec, cat, local);
    }
    nef_sync_attack_rate(c, actor);
    sync_nef_vis_mask(actor);
}

/* Isolated CommonLarge cloned vtable slots 11 (postMove) & 10 (lateMove):
 * replace the old global 0x29C370 player lateMove hook with zero global player patch. */
static __attribute__((noinline)) void nef_on_post_move_11(uint32_t actor) {
    ((void (*)(uint32_t))(MAIN + RVA_COMMON_SLOT11))(actor);
    if (g_nef.actor && !is_active_nef_quest()) {
        nef_created(0u);
        return;
    }
    if (!is_nef_actor(actor)) return;
    uint32_t scratch[160] __attribute__((aligned(16)));
    Cpu cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r[13] = (uint32_t)(scratch + 144);
    nef_move05_post_move_hunters(&cpu, actor);
}

static __attribute__((noinline)) void nef_on_late_move_10(uint32_t actor) {
    ((void (*)(uint32_t))(MAIN + RVA_COMMON_SLOT10))(actor);
    if (!is_nef_actor(actor)) return;
    uint32_t scratch[160] __attribute__((aligned(16)));
    Cpu cpu;
    memset(&cpu, 0, sizeof(cpu));
    cpu.r[13] = (uint32_t)(scratch + 144);
    nef_move05_late_move_hunters(&cpu, actor);
}

static int bind_nef_vtable(uint32_t actor) {
    if (!actor || !readable_span(actor, 4u)) return 0;
    uint32_t *parent = (uint32_t *)(MAIN + RVA_COMMON_LARGE_VT);
    uint32_t *table  = *(uint32_t **)actor;
    if (!table || table == parent || table[5] == parent[5]) return 0;
    const struct { uint32_t slot; uint32_t fn; } slots[6] = {
        {  10u, (uint32_t)nef_on_late_move_10 },
        {  11u, (uint32_t)nef_on_post_move_11 },
        { 119u, (uint32_t)nef_on_update_119 },
        { 125u, (uint32_t)nef_on_action_125 },
        { 195u, (uint32_t)nef_on_post_reaction_195 },
        { 218u, (uint32_t)nef_on_pre_reaction_218 },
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

uint32_t nef_action_request(uint32_t actor, uint8_t group, uint8_t slot) {
    uint8_t out_slot = slot;
    if (is_nef_actor(actor)) {
        uint32_t rec = read32(actor + 0x1428u);
        if (rec >= 0x10000u && readable_span(rec, 0x380u)) {
            /* Combat turn remap (uEm024 slot 127 @ 0xDF2440): 2:2 -> 2:3 when engaged,
             * avoiding slow patrol walk (mot 6) / patrol turns (mot 10/11) before attacks. */
            if (group == 2u && slot == 2u && read8(rec + 0x2c0u) == 1u) {
                out_slot = 3u;
            } else if (group == 2u && slot == 0u) {
                int32_t cur_hp = (int32_t)read32(rec + 0x370u);
                int32_t max_hp = (int32_t)read32(rec + 0x374u);
                if (max_hp > 0 && cur_hp * 100 <= max_hp * 20) {
                    out_slot = 1u;
                }
            }
        }
    }
    return ((uint32_t)group << 8) | (uint32_t)out_slot;
}

int32_t nef_created(uint32_t actor) {
    if (instance && instance != actor) {
        nef_mws_retire_all(NULL, instance);
    } else if (!actor) {
        nef_mws_retire_all(NULL, 0u);
    }
    instance = actor;
    memset(&g_basic_fx, 0, sizeof g_basic_fx);
    memset(&g_basic, 0, sizeof g_basic);
    memset(&g_basic_pull, 0, sizeof g_basic_pull);
    memset(&g_nef, 0, sizeof g_nef);
    memset(&g_act, 0, sizeof g_act);
    memset(&g_move05, 0, sizeof g_move05);
    memset(&g_move07, 0, sizeof g_move07);
    memset(&g_move15, 0, sizeof g_move15);
    memset(&g_a05, 0, sizeof g_a05);
    memset(&g_basic_beam, 0, sizeof g_basic_beam);
    memset(&g_source_fx, 0, sizeof g_source_fx);
    memset(g_mws_shells, 0, sizeof g_mws_shells);
    memset(&g_hirumi_batch, 0, sizeof g_hirumi_batch);
    memset(g_pull_frame, 0, sizeof g_pull_frame);
    return actor ? bind_nef_vtable(actor) : 1;
}

static void forward_original(Cpu *c, uint32_t rva) {
    uint32_t target;
    switch (rva) {
    case 0xc90b50u: target = nef_originals[0]; break;
    case 0x8826fcu: target = nef_originals[1]; break;
    case 0x327bacu: target = nef_originals[2]; break;
    case 0x2f0f04u: target = nef_originals[3]; break;
    case RVA_NEF_HP_HIT:
    case RVA_NEF_PART_HIT: target = MAIN + rva; break;
    default: __builtin_trap();
    }
    nef_boundary_call(c, target);
}

void nef_boundary_dispatch(Cpu *c, unsigned i) {
    uint32_t scratch[96] __attribute__((aligned(16)));
    c->original_sp = c->r[13];
    memcpy(scratch + 88, (void *)c->original_sp, 32);
    c->r[13] = (uint32_t)(scratch + 88);
    switch (i) {
    case 0u: hook_nef_model_draw(c); break;
    case 1u: hook_nef_model_submit(c); break;
    case 2u: hook_nef_particle_color(c); break;
    case 3u: hook_nef_hunter_damage(c); break;
    case 4u: c->r[14] = MAIN + 0x174020u; hook_nef_hp_hit(c); break;
    case 5u: c->r[14] = MAIN + 0x1751a8u; hook_nef_hp_hit(c); break;
    case 6u: c->r[14] = MAIN + 0x177578u; hook_nef_hp_hit(c); break;
    case 7u:
        if (!is_nef_actor(c->r[0])) { c->r[14] = MAIN + 0x174204u; break; }
        c->r[3] = c->r[7]; c->r[14] = MAIN + 0x17420cu;
        hook_nef_part_hit(c); break;
    case 8u:
        if (!is_nef_actor(c->r[0])) { c->r[14] = MAIN + 0x1752fcu; break; }
        c->r[3] = c->r[11]; c->r[14] = MAIN + 0x175304u;
        hook_nef_part_hit(c); break;
    case 9u:
        if (!is_nef_actor(c->r[5])) { c->r[14] = MAIN + 0x177778u; break; }
        c->r[0] = c->r[5]; c->r[14] = MAIN + 0x177780u;
        hook_nef_part_hit(c); break;
    }
}
