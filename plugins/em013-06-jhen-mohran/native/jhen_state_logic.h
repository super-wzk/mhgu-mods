/* jhen_state_logic.h: current J001 controller and original resource tables.
 * The eleven-step choreography is synthetic. Production motion cursors and
 * completion now come from the native model; original EMC/action selection,
 * real boarding ground and sand rescue have not yet been implemented.
 *
 * Verified directly from MH3U v96 decompilation & binary assets (em025.runtime.lmt, em_cmd00, em_mappos00, scm006):
 *   - Motion & Root-Motion: 60fps LMT timeline + exact bone-255 3D root-motion curves (jhen_3u_tables_gen.h),
 *     paired with GU cModel::setMotion (0x954640) and actor+0xEE0 native root-history compensation (dire_engine_root.h).
 *   - Stage 1 (Dragonship, m06a01, area==1, actor.Y==0.0f sand sea):
 *       s1_step 0: Cat 6/0x07 Far-Desert Emergence & Breach Arc at mappos[14]=(5400,0,2700) (clip 17 -> 32)
 *       s1_step 1: Cat 6/0x0A Smooth Banking Approach Cruise (clip 16, accel/decel + 0x025AF794 smooth yaw)
 *       s1_step 2: Cat 7/0x01 Flying Rock Volley (clip 18) + Cat 6/0x03 Glide to Starboard Rail
 *       s1_step 3: Cat 7/0x00 Starboard Broadside Body Check (clip 10) + Cat 6/0x17 Boarding/Mining Window
 *       s1_step 4: Cat 6/0x0D Starboard Foreleg Slam (clip 11) + Cat 6/0x02 Pull-Out & Re-Align
 *       s1_step 5: Cat 3/0x00 Starboard Shakeoff & Sand Dive (clip 12, Y: 0 -> -1930)
 *       s1_step 6: Cat 6/0x08 Submerged Transit -> Cat 7/0x04 Port Lateral Broadside Ram (clip 29 -> 41 -> 42!)
 *       s1_step 7: Cat 6/0x03 Port Rail Align + Cat 7/0x05 Port Tusk Sweep (clip 4) + Boarding Window
 *       s1_step 8: Cat 6/0x0E Port Tusk Gore (clip 8, tusk-break check) + Cat 6/0x12 Sweep (clip 9) + Dive (clip 31)
 *       s1_step 9: Cat 7/0x07 Transverse Cross-Ship Leap from (-8000,0,100) yaw=0x4000 (clip 19 -> 39 -> 40!)
 *       s1_step 10:Cat 7/0x06 Distant Horizon Sweep (-10200,0,-19000)->(220,0,-19000) -> Head-On Bow Charge &
 *                  Midair Upside-Down Belly-Flip Overhead Leap (clip 7 -> 34 -> 35 -> 36 -> 37 -> 38!) -> loops to 1!
 *   - Stage 2 (Final Showdown, m06a02, area==2, actor.Y==0.0f desert floor, hipY==+1075):
 *       Driven by 0x024B8164 +X bands (<=5380, <=6500, >6500), using REAL Stage 2 crawl-walk clips 20 & 22
 *       (rootZ=+3963), Land 4-Rock Volley (clip 25), Mouth Roar Wave (clip 23), Sand Breath Sweep (clip 24),
 *       Wide Tusk Sweep (clip 28), and Cat 7/0x09 Ship Belly Crush (clip 14, Gong rear-up window f400..630, slam f680).
 */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "jhen_3u_tables_gen.h"
#include "dahren_presentation_reference.h"
#include "jhen_hallowed_gen.h"
#include "jhen_3u_emc_gen.h"
#include "jhen_breach_height.h"
#include "jhen_cruise.h"
#include "jhen_sand_action.h"
#include "jhen_emc_vm.h"

/* 3U rodata-0x10000000.bin verified constants */
#define JHEN_3U_LOCK_HP_PHASE1     0.20000000298023224f  /* DAT_10042530 (20% Stage 1 floor) */
#define JHEN_3U_UNLOCK_HP_PHASE2  (-1.0f)                /* DAT_1004284C (unlocked Stage 2) */
#define JHEN_3U_PHASE_HP_THRESH    0.5f                  /* DAT_1004252C (50% phase switch) */
#define JHEN_3U_SPAWN_Z            5400.0f               /* DAT_10042534 (mappos[14].x) */
#define JHEN_3U_MID_Z              2700.0f               /* DAT_10042538 (mappos[14].z) */
#define JHEN_3U_SUBMERGED_Y       (-1930.0f)             /* DAT_100425E8 submerged sand depth */
#define JHEN_3U_EMC_Z_HIGH         630.0f                /* DAT_100425D4 */
#define JHEN_3U_EMC_Z_ZERO         0.0f                  /* DAT_10042514 */
#define JHEN_3U_EMC_Z_LOW         (-1300.0f)             /* DAT_10042994 */
#define JHEN_3U_EMC_X_FAR          6500.0f               /* DAT_10042998 */
#define JHEN_3U_EMC_X_MID          5380.0f               /* DAT_10042700 */
#define JHEN_3U_EMC_X_NEG         (-3500.0f)             /* DAT_10042968 */

/* 3U 0x0218DA14 verified facility cooldowns (seconds) */
#define JHEN_CD_DRAGONATOR_SEC     600.0f  /* JP96 0218DA14 regular Jhen */
#define JHEN_CD_GONG_SEC           180.0f  /* JP96 0218DA14 */
#define JHEN_CD_BINDER_SEC         180.0f  /* JP96 0218DA14 */

/* 3U 0x024B84FC verified REC+0x976 part-break visibility bitmask */
#define JHEN_VIS_LEFT_TUSK         0x1000u /* part 0 */
#define JHEN_VIS_RIGHT_TUSK        0x2000u /* part 1 */
#define JHEN_VIS_RIGHT_SPINE       0x4000u /* part 7 rank >= 2 */
#define JHEN_VIS_LEFT_SPINE        0x8000u /* part 6 rank >= 2 */

/* 3U Cat 10 facility reaction IDs (0x024AE66C / 0x024B085C) */
#define JHEN_REACT_BINDER_LAND     0xBDu
#define JHEN_REACT_BINDER_SAND     0xBEu
#define JHEN_REACT_DRAGONATOR_LAND 0xF1u
#define JHEN_REACT_DRAGONATOR_SAND 0xF2u
#define JHEN_REACT_GONG_NORMAL     0xF3u
#define JHEN_REACT_GONG_BIG_LAND   0xF4u
#define JHEN_REACT_GONG_SAND       0xF5u
#define JHEN_REACT_GONG_BIG_SAND   0xF6u

/* Verified 3U clip slots in em025.runtime.lmt (classified by exact bone-0 hipY & bone-255 root curves!) */
#define JHEN_CLIP_SAND_IDLE        0x01u   /* 803f loop, hipY=0 (Submerged / Sand Idle) */
#define JHEN_CLIP_SAND_SWIM        0x02u   /* 1201f one-shot, hipY=0 (Cat 6/0x06,0x19 Sand Swim & Submerge) */
#define JHEN_CLIP_SAND_HIPCHECK    0x03u   /* 483f loop=180, hipY=0 (Cat 6/0x0C Starboard Hipcheck) */
#define JHEN_CLIP_PORT_SWEEP_A     0x04u   /* 701f one-shot, hipY=0 (Cat 7/0x05 Port Tusk Sweep) */
#define JHEN_CLIP_SAND_ROCK_3      0x05u   /* 281f one-shot, hipY=0 (Cat 7/0x08 Sand 3-Rock Toss) */
#define JHEN_CLIP_HORIZON_SWIM     0x06u   /* 503f loop, hipY=-630 (Cat 7/0x06 Distant Bow Horizon Swim) */
#define JHEN_CLIP_BOW_CHARGE       0x07u   /* 131f one-shot (Cat 7/0x06 & 0x14 Bow Head-On Charge) */
#define JHEN_CLIP_PORT_CHARGE      0x08u   /* 551f one-shot, hipY=0 (Cat 6/0x0E Port Tusk Gore) */
#define JHEN_CLIP_TUSK_SWEEP       0x09u   /* 951f one-shot, hipY=0 (Cat 6/0x12 Port Wide Tusk Sweep) */
#define JHEN_CLIP_BOW_LEAP         0x0Au   /* 865f one-shot, hipY=0 (Cat 7/0x00 Starboard Body Check) */
#define JHEN_CLIP_FORELEG_SLAM     0x0Bu   /* 951f one-shot, hipY=0 (Cat 6/0x0D Starboard Foreleg Slam) */
#define JHEN_CLIP_SHAKEOFF_A       0x0Cu   /* 1101f one-shot, hipY=0 (Cat 3/0x00 Starboard Shakeoff & Dive) */
#define JHEN_CLIP_SHOWDOWN_ENTRY   0x0Du   /* 403f loop, hipY=+1075 (Stage 2 Land Idle) */
#define JHEN_CLIP_S2_BELLY_CRUSH   0x0Eu   /* 1231f one-shot, hipY=+1075, rootZ=+1130 (Cat 7/0x09 Ship Belly Crush!) */
#define JHEN_CLIP_CRUISE_PORT      0x0Fu   /* 803f loop, hipY=0 (Port Banking Sand Cruise) */
#define JHEN_CLIP_CRUISE_STARBOARD 0x10u   /* 803f loop, hipY=0 (Starboard Banking Sand Cruise) */
#define JHEN_CLIP_SAND_BREACH      0x11u   /* 131f one-shot, rootZ=+3248 (Cat 6/0x07 Far-Desert Emergence) */
#define JHEN_CLIP_ROCK_VOLLEY      0x12u   /* 581f one-shot, hipY=0 (Cat 7/0x01 Sand Rock Volley) */
#define JHEN_CLIP_CROSS_LEAP_START 0x13u   /* 61f one-shot (Cat 7/0x07 Cross-Ship Leap Start) */
#define JHEN_CLIP_S2_WALK_A        0x14u   /* 1379f loop=126, hipY=+1075, rootZ=+3963 (Cat 2/0x00 Land Crawl-Walk!) */
#define JHEN_CLIP_WALK_FWD         0x14u   /* alias for Stage 2 Land Walk */
#define JHEN_CLIP_S2_IDLE_ALT      0x15u   /* 403f loop, hipY=+1075 */
#define JHEN_CLIP_S2_WALK_B        0x16u   /* 1379f loop=126, hipY=+1075, rootZ=+3957 (Cat 2/0x02 Land March!) */
#define JHEN_CLIP_MOUTH_ROAR_WAVE  0x17u   /* 651f one-shot, hipY=+1075, rootZ=+350 (Cat 7/0x02 Mouth Roar Wave) */
#define JHEN_CLIP_S2_TURN_LONG     0x18u   /* 1221f one-shot, hipY=+1075 (Cat 1/1-2 Stage 2 Turn) */
#define JHEN_CLIP_S2_ROCK_VOLLEY   0x19u   /* 861f one-shot, hipY=+1075 (Cat 7/0x03 Stage 2 4-Rock Volley) */
#define JHEN_CLIP_FLINCH_STAGGER   0x1Au   /* 251f one-shot, hipY=+1075, rootZ=-821 (Stage 2 Flinch / Gong Stagger) */
#define JHEN_CLIP_S2_TUSK_SWEEP    0x1Cu   /* 681f one-shot, hipY=+1075, rootZ=+314 (Cat 7/0x0A Land Tusk Sweep) */
#define JHEN_CLIP_PORT_RAM_START   0x1Du   /* 91f one-shot, rootZ=+2387 (Cat 7/0x04 Port Lateral Ram Start) */
#define JHEN_CLIP_SHAKEOFF_B       0x1Fu   /* 1101f one-shot, hipY=0 (Cat 3/0x00 Port Shakeoff & Dive) */
#define JHEN_CLIP_FAR_BREACH_ARC   0x20u   /* 519f one-shot, rootZ=+1360 (Cat 6/0x07 Far-Desert Breach Arc) */
#define JHEN_CLIP_LEAP_RISE        0x22u   /* 139f one-shot (Cat 7/0x06 Overhead Belly-Flip Rise) */
#define JHEN_CLIP_LEAP_APEX        0x23u   /* 129f one-shot (Cat 7/0x06 Overhead Belly-Flip Apex) */
#define JHEN_CLIP_LEAP_DESCEND     0x24u   /* 179f one-shot (Cat 7/0x06 Overhead Belly-Flip Midair Over Ship!) */
#define JHEN_CLIP_LEAP_SPLASH      0x25u   /* 139f one-shot (Cat 7/0x06 Overhead Belly-Flip Splashdown!) */
#define JHEN_CLIP_LEAP_RECOVER     0x26u   /* 73f one-shot  (Cat 7/0x06 Overhead Belly-Flip Submerge) */
#define JHEN_CLIP_CROSS_LEAP_ARC   0x27u   /* 1099f one-shot (Cat 7/0x07 Cross-Ship Transverse Leap Over Deck!) */
#define JHEN_CLIP_CROSS_LEAP_END   0x28u   /* 59f one-shot  (Cat 7/0x07 Cross-Ship Leap End) */
#define JHEN_CLIP_PORT_RAM_MID     0x29u   /* 129f one-shot, rootZ=+3395 (Cat 7/0x04 Port Lateral Ram Charge) */
#define JHEN_CLIP_PORT_RAM_HIT     0x2Au   /* 679f one-shot, rootZ=+3925 (Cat 7/0x04 Port Lateral Hull Impact!) */
#define JHEN_CLIP_BREATH_CHARGE    0x2Bu   /* 321f loop=80, hipY=0 (Cat 6/0x1B Sand Breath Charge) */
#define JHEN_CLIP_SAND_BREATH      0x2Cu   /* 649f one-shot, hipY=0 (Cat 7/0x12 Sand Breath Sweep) */
#define JHEN_CLIP_STBD_BODY_ALT    0x2Du   /* 865f one-shot, hipY=0 (Cat 7/0x0F Broadside Body Check Variant) */
#define JHEN_CLIP_ROCK_VOLLEY_ALT  0x2Eu   /* 581f one-shot, hipY=0 (Cat 7/0x10 Rock Volley Variant) */
#define JHEN_CLIP_PORT_SWEEP_ALT   0x2Fu   /* 701f one-shot, hipY=0 (Cat 7/0x11 Port Tusk Sweep Variant) */
#define JHEN_CLIP_CRUSH_3U_A       0x32u
#define JHEN_CLIP_CRUSH_3U_B       0x33u
#define JHEN_CLIP_CRUSH_3U_C       0x34u
#define JHEN_CLIP_CRUSH_A          101u
#define JHEN_CLIP_CRUSH_B          102u
#define JHEN_CLIP_CRUSH_C          103u
#define JHEN_CLIP_TOPPLE_DOWN      105u    /* 541f one-shot, hipY: 1094 -> 282 (Belly-Up Topple Crash) */
#define JHEN_CLIP_TOPPLE_UP        106u    /* 531f one-shot, hipY: 282 -> 1075 (Belly-Up Topple Stand Up) */
#define JHEN_CLIP_DEATH_SLAY       107u    /* 541f one-shot, 0x6B (3U Cat 11/0 0x024AECDC True Slay Collapse!) */
#define JHEN_CLIP_BELLY_TOPPLE     109u    /* 253f loop, hipY=281 (Belly-Up Topple Struggle Loop!) */
#define JHEN_CLIP_SAND_BOUND       111u    /* 915f loop=264, hipY=0 (Stage 1 Sand Binder Struggle Loop) */
#define JHEN_CLIP_BOUND_LOOP       112u    /* 915f loop=264, hipY=+1075 (Stage 2 Land Binder Struggle Loop) */
#define JHEN_CLIP_SAND_FLINCH      114u    /* 271f one-shot, hipY=0 (Stage 1 Sand Gong/Dragonator Flinch) */
#define JHEN_CLIP_S2_SAND_BREATH   200u    /* 2021f one-shot, 0xC8 (3U Cat 7/19 0x024AD554 Super Sand-Wave Breath!) */

/* Private STQR BGM sequence IDs (em013_06.arc, sound/bgm/battle/bgm_jhen) */
#define JHEN_BGM_SHIP_SEQ          0x9F4u  /* MQ_FIGHTD1 (Stage 1 Dragonship) */
#define JHEN_BGM_SHOWDOWN_SEQ      0x9F5u  /* MQ_FIGHTD2 (Stage 2 Final Showdown) */
#define JHEN_BGM_HERO_SEQ          0x9F6u  /* MQ_FIGHTEY (Proof of a Hero on Dragonator) */
#define JHEN_BGM_INTRO_SEQ         0x9F7u  /* de059 demo_59_bgm + demo_59_se */

/* Ship integrity baseline & Stage 1 deck reset geometry */
/* q_20314 objective 2: 0x2000 / 4 / 1000 -> JP96 021686E8. */
#define JHEN_SHIP_MAX_HP           1000
#define JHEN_SAND_FALL_Y_THRESH    45.0f
#define JHEN_DECK_RESET_X          0.0f
#define JHEN_DECK_RESET_Y          242.7f
#define JHEN_DECK_RESET_Z          100.0f
#define JHEN_DE059_FRAMES          2565u

typedef enum JhenShellKind {
    JHEN_SHELL_NONE     = 0,
    JHEN_SHELL_014_ROCK = 1,
    JHEN_SHELL_003_WAVE = 2,
    JHEN_SHELL_051_SAND = 3,
} JhenShellKind;

typedef enum JhenQuestResult {
    JHEN_RESULT_ACTIVE    = 0,
    JHEN_RESULT_SLAY      = 1,
    JHEN_RESULT_FAIL_SHIP = 3,
} JhenQuestResult;

typedef enum JhenIntroPhase {
    JHEN_INTRO_IDLE      = 0,
    JHEN_INTRO_REQUESTED = 1,
    JHEN_INTRO_ACCEPTED  = 2,
    JHEN_INTRO_DONE      = 3,
} JhenIntroPhase;

typedef struct JhenShellEvent {
    JhenShellKind kind;
    uint32_t bone_id;
    uint32_t sub_kind;
    uint32_t count;
    float origin[3];
    float target[3];
    uint32_t gu_sub_id;
    bool active;
} JhenShellEvent;

typedef struct JhenAttackRequest {
    uint8_t pending_clear;
    bool pending_start;
    uint8_t slot;
    uint8_t row;
    bool pending_slot[2];
    uint8_t slot_row[2];
    uint32_t slot_flags[2];
} JhenAttackRequest;

typedef struct JhenCameraQuake {
    bool active;
    float origin[3];
    float amplitude;
    float remaining_ticks; /* 60Hz ticks */
    float duration_ticks;
} JhenCameraQuake;

typedef struct JhenState {
    uint32_t actor_va;
    bool is_dahren;
    struct {
        uint8_t phase, command;
        bool triggered, unresolved, vent1, charged, impact_sound, announced, posture, siege_hit;
        uint8_t leap_count, stagger_rank, break_sounds, arm_part, flinch_part;
        bool commit_action, siege_sound, arm_event;
        uint32_t cabin_exit;
        uint32_t state_word;
        uint32_t sand_material,sand_clock,sand_frame;
        uint16_t from_yaw,turn_to,rock_seed;
        unsigned reaction;
        float left,lean,gong_timer,root_dx,root_dz;
        Dahren4uShake shake;
        float shake_origin[3],shake_interval;
    } dah;
    bool is_hallowed;          /* false = em013_06 (3U em025), true = em013_07 (3U em085) */
    uint8_t area;              /* 1 = m06a01 Dragonship, 2 = m06a02 Final Showdown */
    uint8_t mode;              /* 4/6 = sand sea (Stage 1), 0 = land showdown (Stage 2) */
    uint8_t enraged;
    uint8_t action_cat;
    uint8_t action_id;
    uint16_t current_clip;
    uint16_t desired_motion;
    int32_t motion_blend;      /* 3U blend duration in frames for 0x954640 */
    float motion_start_frame;  /* 3U start frame for 0x954640 (e.g. Cat 7/6 clip 6 = 284) */
    float motion_rate;         /* 3U playback rate (0.2f / 0.3f / 0.4f / 1.0f / 1.2f / 1.5f / 2.0f) */
    float anim_frame;          /* 60fps animation cursor within current_clip */
    bool clip_ended;           /* set when one-shot clip reaches frames - 1 */
    uint32_t motion_gen;       /* increments on each new clip start */
    /* Production reads these from GU's accepted primary channel. Pure
     * controller regression fixtures may keep native_motion_driver=false. */
    bool native_motion_driver;
    bool native_motion_sample_ready;
    uint16_t native_motion_clip;
    float native_motion_frame;
    bool native_motion_ended;
    float native_motion_29c, native_motion_blend;
    bool paired_motion_active;
    uint32_t paired_motion_gen;
    DirePairedMotion paired_motion;
    uint16_t vis_mask_976;     /* REC+0x976 part visibility mask */

    /* Stage 1 ship battle, back climbing, mining, sand speed & transition */
    bool back_collision_open;  /* 0x024B8040 dynamic back boarding window active */
    uint8_t mount_window;      /* 0x024A6B50: 0=none, 1=back, 2=tusks, 3=flank */
    uint8_t back_mining_mask;  /* record+0x845: 4 back mining nodes (0x0F in Stage 1, 0 in Stage 2) */
    uint8_t cruise_sector;     /* 0=far stbd, 1=stbd rail, 2=submerged, 3=port rail, 4=bow/cross leap */
    uint8_t s1_step;           /* 3U Stage 1 choreography step (0..10, loops 10 -> 1) */
    uint8_t s1_subphase;       /* multi-clip sub-stage within current s1_step */
    float s1_step_timer;       /* elapsed seconds in current s1_step / subphase */
    float cruise_speed;        /* smooth banking cruise velocity (0x024A9B44) */
    float cruise_timer;        /* total elapsed seconds in Stage 1 once hunter reaches deck */
    float breach_visual_height; /* original record70; never physical world Y */
    uint32_t source_visual_motion_gen; /* follows the accepted motion, not legacy step */
    JhenCruise source_cruise;
    JhenSandAction source_sand_action;
    JhenEmcVm emc;               /* verbatim 3U em_cmd00 bytecode VM */
    bool emc_action_active;      /* true while executing current (action_cat, action_id) */
    bool emc_stage1_completed;   /* true once Group 0 Slot 1 hits progress=250 -> op 3 [1,2] */
    float emc_action_timer;      /* source ticks remaining for Cat 6/9/16/22/24/26 & Cat 3 tail */
    float emc_submerged_rem;     /* remaining XZ distance for Cat 6/8 & 6/17 submerged transit */
    float hunter_pos_hint[3];    /* live hunter pos for op 1 [0,0,0] target select */
    float s1_vel_z;            /* 3U REC+0x2d8 local +Z velocity (Cat 6/14 & 6/18) */
    uint8_t s1_rock_volley_mask; /* bitmask for 3U Cat 7/8 & 7/11 3-rock frames 140/144/148 */
    bool stage1_shot_emitted;
    bool stage1_sub_emitted;

    /* Per-action state for the 3U land handlers. */
    uint8_t s2_subphase;
    float s2_walk_remaining;
    float s2_yaw_fraction;
    uint16_t s2_rock_seed;
    bool belly_up_topple;

    float sand_scroll_speed;
    bool phase2_ready_215c;
    bool phase2_transitioned;
    bool phase2_transfer_requested; /* GMV/B4F consumer, independent of half-HP flag */
    bool phase2_loading;           /* GU loader owns the scene until camera reset finishes */
    bool quick_breath;             /* Only the dedicated J001 breath preview sets this. */
    bool showdown_notice_pending;  /* acknowledged only by native HUD queue acceptance */
    uint32_t sand_fall_resets;
    bool mouth_carve_enabled;
    bool hero_bgm_triggered;
    float hero_bgm_delay;

    /* de059 intro event camera state (CE004 ownership contract) */
    JhenIntroPhase intro_phase;
    uint32_t intro_frame;
    bool hunter_locked_by_intro;

    float hp;
    float max_hp;
    float hp_floor_8c8;
    float pos[3];
    float prev_pos[3];         /* previous frame pos (for carrying hunter on Jhen's back!) */
    float yaw;
    uint16_t yaw_u16;

    /* Part flinch/break counters (0..7) */
    uint8_t part_breaks[8];

    /* Facility cooldowns & active states */
    bool facility_reaction;
    uint8_t facility_phase;
    uint16_t facility_successor;
    float cd_dragonator;
    float cd_gong;
    float cd_binder;
    float topple_timer;
    uint8_t topple_subphase;   /* 0=crash 105, 1=loop 109, 2=standup 106 */
    uint32_t last_reaction_table;

    /* Ship integrity & timer */
    int32_t ship_hp;
    int32_t ship_max_hp;
    float quest_time_remaining;
    JhenQuestResult result;

    /* Native combat hitboxes, camera quake & shell events */
    uint8_t emc_counter_2155;
    uint8_t emc_flag_215a;
    uint8_t emc_flag_21d0;
    uint32_t shell_spawn_count;
    uint32_t native_shell_dispatches;
    JhenShellEvent last_shell;
    JhenShellEvent shell_queue[8];
    uint8_t shell_queue_head;
    uint8_t shell_queue_tail;
    bool pending_shell_dispatch;
    JhenAttackRequest atk_req;
    JhenCameraQuake cam_quake;
    bool hunter_in_sand_rescue; /* 3U 028A276C for op75/6 */
} JhenState;

static inline uint16_t jhen_rock_seed(const JhenState *s) {
    return (uint16_t)(s->emc.rng_state >> 16) ^ (uint16_t)s->emc.steps_executed;
}

/* 025A2B24 case 0 uses the seed's high byte for yaw and low byte for radius. */
static inline void jhen_scatter_rock_target(float target[3], float radius, uint16_t seed) {
    float angle = (float)(seed & 0xff00u) * (6.283185307f / 65536.f);
    float distance = radius * (float)(seed & 0xffu) / 255.f;
    target[0] += sinf(angle) * distance;
    target[2] += cosf(angle) * distance;
}

static inline bool jhen_get_clip_meta(const JhenState *s, uint16_t clip,
                                      JhenClipMeta *out, const JhenRootKey **out_keys) {
    if (s && s->is_hallowed) {
        for (unsigned i = 0u; i < (unsigned)(sizeof(hallowed_clip_overrides) / sizeof(hallowed_clip_overrides[0])); i++) {
            if (hallowed_clip_overrides[i].clip_id == clip) {
                out->frames = hallowed_clip_overrides[i].frames;
                out->loop_frame = hallowed_clip_overrides[i].loop_frame;
                out->sample_off = hallowed_clip_overrides[i].sample_off;
                out->sample_cnt = hallowed_clip_overrides[i].sample_cnt;
                if (out_keys) *out_keys = &hallowed_root_keys[out->sample_off];
                return out->frames > 0u;
            }
        }
    }
    if (clip >= JHEN_LMT_SLOT_COUNT || jhen_clip_meta[clip].frames == 0u) return false;
    *out = jhen_clip_meta[clip];
    if (out_keys) *out_keys = &jhen_root_keys[out->sample_off];
    return true;
}

static inline bool jhen_sample_clip_root_for(const JhenState *s, uint16_t clip, float frame, float out_xyz[3]) {
    out_xyz[0] = 0.0f; out_xyz[1] = 0.0f; out_xyz[2] = 0.0f;
    JhenClipMeta m;
    const JhenRootKey *keys = NULL;
    if (!jhen_get_clip_meta(s, clip, &m, &keys) || m.sample_cnt == 0u || !keys) return false;
    if (frame <= (float)keys[0].frame) {
        out_xyz[0] = keys[0].xyz[0]; out_xyz[1] = keys[0].xyz[1]; out_xyz[2] = keys[0].xyz[2];
        return true;
    }
    uint16_t last = (uint16_t)(m.sample_cnt - 1u);
    if (frame >= (float)keys[last].frame) {
        out_xyz[0] = keys[last].xyz[0]; out_xyz[1] = keys[last].xyz[1]; out_xyz[2] = keys[last].xyz[2];
        return true;
    }
    uint16_t lo = 0u, hi = last;
    while (lo + 1u < hi) {
        uint16_t mid = (uint16_t)((lo + hi) >> 1);
        if ((float)keys[mid].frame <= frame) lo = mid; else hi = mid;
    }
    float f0 = (float)keys[lo].frame;
    float f1 = (float)keys[hi].frame;
    float t = (f1 > f0) ? ((frame - f0) / (f1 - f0)) : 0.0f;
    for (int c = 0; c < 3; c++) {
        out_xyz[c] = keys[lo].xyz[c] + (keys[hi].xyz[c] - keys[lo].xyz[c]) * t;
    }
    return true;
}

static inline bool jhen_clip_is_loop(uint16_t clip) {
    if (clip < JHEN_LMT_SLOT_COUNT && jhen_clip_meta[clip].frames > 0u) {
        return jhen_clip_meta[clip].loop_frame >= 0;
    }
    return false;
}

static inline void jhen_trigger_camera_quake(JhenState *s, float amp, float duration_sec) {
    s->cam_quake.active = true;
    s->cam_quake.origin[0] = s->pos[0];
    s->cam_quake.origin[1] = s->pos[1];
    s->cam_quake.origin[2] = s->pos[2];
    s->cam_quake.amplitude = amp;
    s->cam_quake.duration_ticks = duration_sec * 60.0f;
    s->cam_quake.remaining_ticks = s->cam_quake.duration_ticks;
}

static inline void jhen_request_attack_ex(JhenState *s, uint8_t slot, uint8_t row, uint32_t flags) {
    if (slot < 2u && row < (s->is_dahren ? 65u : JHEN_ATTACK_ROW_COUNT)) {
        s->atk_req.pending_start = true;
        s->atk_req.slot = slot;
        s->atk_req.row = row;
        s->atk_req.pending_slot[slot] = true;
        s->atk_req.slot_row[slot] = row;
        s->atk_req.slot_flags[slot] = flags;
    }
}

static inline void jhen_request_attack(JhenState *s, uint8_t slot, uint8_t row) {
    jhen_request_attack_ex(s, slot, row, 0u);
}

static inline void jhen_clear_attacks(JhenState *s) {
    s->atk_req.pending_clear = 3u;
    s->atk_req.pending_start = false;
    s->atk_req.pending_slot[0] = false;
    s->atk_req.pending_slot[1] = false;
}

static inline void jhen_clear_attack_slot(JhenState *s, unsigned slot) {
    s->atk_req.pending_clear |= (uint8_t)(1u << slot);
    s->atk_req.pending_slot[slot] = false;
}

static inline void jhen_set_clip_start(JhenState *s, uint16_t clip, int32_t blend_frames,
                                       float start_frame, float rate, bool force_restart) {
    float use_rate = (rate > 0.05f) ? rate : 1.0f;
    if (!force_restart && s->current_clip == clip) {
        s->motion_rate = use_rate;
        return;
    }
    s->current_clip = clip;
    s->desired_motion = clip;
    s->motion_blend = blend_frames;
    s->motion_start_frame = (start_frame >= 0.0f) ? start_frame : 0.0f;
    s->motion_rate = use_rate;
    s->anim_frame = s->motion_start_frame;
    s->clip_ended = false;
    s->motion_gen++;
    if (s->is_dahren) s->source_visual_motion_gen=s->motion_gen;
    s->paired_motion_active = false;
    jhen_clear_attacks(s);
}

static inline void jhen_set_clip_ex(JhenState *s, uint16_t clip, int32_t blend_frames, float rate, bool force_restart) {
    jhen_set_clip_start(s, clip, blend_frames, 0.0f, rate, force_restart);
}

/* Rotate local 3U root-motion delta by yaw_u16 (exact dire_engine_root_rotate Y-axis formula) */
static inline void jhen_rotate_root_delta_yaw(const float dl[3], uint16_t yaw_u16, float out_world[3]) {
    float rad = ((float)yaw_u16 * 6.2831854820251465f) * 0.0000152587890625f;
    float sy = sinf(rad), cy = cosf(rad);
    out_world[0] = cy * dl[0] + sy * dl[2];
    out_world[1] = dl[1];
    out_world[2] = cy * dl[2] - sy * dl[0];
}

/* Advance 60fps LMT animation cursor and apply exact 3U bone-255 3D root-motion displacement */
static inline void jhen_advance_clip_and_root(JhenState *s, float dt_sec, bool apply_root) {
    uint16_t clip = s->current_clip;
    JhenClipMeta meta;
    if (!jhen_get_clip_meta(s, clip, &meta, NULL)) return;
    const JhenClipMeta *m = &meta;
    float max_f = (float)(m->frames > 0u ? (m->frames - 1u) : 0u);
    float prev_f = s->anim_frame;
    float next_f;
    if (s->native_motion_driver) {
        /* A same-dispatch successor has not yet been consumed/updated by
         * the model. Never invent its first frame from actor dt. */
        if (!s->native_motion_sample_ready || s->native_motion_clip != clip) return;
        s->native_motion_sample_ready = false;
        next_f = s->native_motion_frame;
        s->clip_ended = s->native_motion_ended;
    } else {
        next_f = prev_f + dt_sec * 60.0f * s->motion_rate;
    }
    bool wrapped = false;

    if (s->native_motion_driver && next_f < prev_f && m->loop_frame >= 0) {
        if (apply_root && m->sample_cnt > 0u) {
            float p0[3], p1[3], dl[3], wd[3];
            if (jhen_sample_clip_root_for(s, clip, prev_f, p0) &&
                jhen_sample_clip_root_for(s, clip, max_f, p1)) {
                for (unsigned i=0; i<3; i++) dl[i]=p1[i]-p0[i];
                jhen_rotate_root_delta_yaw(dl, s->yaw_u16, wd);
                for (unsigned i=0; i<3; i++) s->pos[i]+=wd[i];
            }
        }
        prev_f = (float)m->loop_frame;
    }
    if (!s->native_motion_driver && next_f >= max_f) {
        if (m->loop_frame >= 0 && max_f > (float)m->loop_frame) {
            if (apply_root && m->sample_cnt > 0u) {
                float p0[3], p1[3], dl[3], wd[3];
                if (jhen_sample_clip_root_for(s, clip, prev_f, p0) &&
                    jhen_sample_clip_root_for(s, clip, max_f, p1)) {
                    dl[0] = p1[0] - p0[0]; dl[1] = p1[1] - p0[1]; dl[2] = p1[2] - p0[2];
                    jhen_rotate_root_delta_yaw(dl, s->yaw_u16, wd);
                    s->pos[0] += wd[0]; s->pos[1] += wd[1]; s->pos[2] += wd[2];
                }
            }
            float span = max_f - (float)m->loop_frame;
            next_f = (float)m->loop_frame + fmodf(next_f - (float)m->loop_frame, span);
            prev_f = (float)m->loop_frame;
            wrapped = true;
            /* Matches GU 0x951A80 (actor+0x4B6 bit 2) & 3U 0x025B9778: looping clips set end-bit on wrap! */
            s->clip_ended = true;
        } else {
            next_f = max_f;
            s->clip_ended = true;
        }
    } else if (!s->native_motion_driver && m->loop_frame >= 0) {
        s->clip_ended = false;
    }

    if (apply_root && m->sample_cnt > 0u && next_f > prev_f) {
        float p0[3], p1[3], dl[3], wd[3];
        if (jhen_sample_clip_root_for(s, clip, prev_f, p0) &&
            jhen_sample_clip_root_for(s, clip, next_f, p1)) {
            dl[0] = p1[0] - p0[0]; dl[1] = p1[1] - p0[1]; dl[2] = p1[2] - p0[2];
            jhen_rotate_root_delta_yaw(dl, s->yaw_u16, wd);
            s->pos[0] += wd[0]; s->pos[1] += wd[1]; s->pos[2] += wd[2];
        }
    }
    (void)wrapped;
    s->anim_frame = next_f;
}

static inline bool jhen_passed_frame(float prev_f, float cur_f, float gate_f) {
    return prev_f < gate_f && cur_f >= gate_f;
}

/* Exact 20-row 3U 0x10217E70 mesh-group visibility evaluator -> GU 128-bit actor+0x110 mask */
static inline void jhen_compute_visibility_128(const JhenState *s, uint32_t out_vis[4]) {
    out_vis[0] = 0u; out_vis[1] = 0u; out_vis[2] = 0u; out_vis[3] = 0u;
    #define JHEN_SET_GRP(g) do { out_vis[(g) >> 5] |= (1u << ((g) & 31u)); } while (0)
    JHEN_SET_GRP(0u);
    if ((s->vis_mask_976 & JHEN_VIS_RIGHT_TUSK) == 0u) JHEN_SET_GRP(1u); else JHEN_SET_GRP(2u);
    if ((s->vis_mask_976 & JHEN_VIS_LEFT_TUSK) == 0u)  JHEN_SET_GRP(3u); else JHEN_SET_GRP(4u);
    if (s->part_breaks[5] < 1u) JHEN_SET_GRP(5u); else JHEN_SET_GRP(6u);
    if (s->part_breaks[4] < 1u) JHEN_SET_GRP(7u); else JHEN_SET_GRP(8u);
    if ((s->vis_mask_976 & JHEN_VIS_LEFT_SPINE) == 0u)  JHEN_SET_GRP(9u);
    if ((s->vis_mask_976 & JHEN_VIS_RIGHT_SPINE) == 0u) JHEN_SET_GRP(10u);
    /* JP96 10217E70 / 10217840: groups 11..18 are ore candidates.
     * Keep the existing four playable sites. Binding never changes ore. */
    if (s->area == 1u) {
        for (uint32_t m = 0u; m < 4u; m++) {
            if (s->back_mining_mask & (1u << m)) {
                JHEN_SET_GRP(15u + m);
            }
        }
        JHEN_SET_GRP(19u);
    }
    #undef JHEN_SET_GRP
}

/* Initialize Stage 1 Dragonship battle: exact 3U 0x024A679C + em_mappos00[14] = (5400, 0, 2700), yaw=0x8000 */
static inline void jhen_init_stage1_ship(JhenState *s, uint32_t actor_va, float max_hp, float time_limit_sec) {
    bool was_hallowed = s->is_hallowed;
    memset(s, 0, sizeof(*s));
    s->actor_va = actor_va;
    s->is_hallowed = was_hallowed;
    s->area = 1u;
    s->mode = 6u;
    s->action_cat = 6u;
    s->action_id = 7u;
    s->hp = max_hp;
    s->max_hp = max_hp;
    s->hp_floor_8c8 = JHEN_3U_LOCK_HP_PHASE1;
    s->pos[0] = jhen_mappos_a1[14][0]; /* 5400.0f */
    s->pos[1] = 0.0f;                  /* exact 0x024A679C Y = 0.0f! */
    s->pos[2] = jhen_mappos_a1[14][2]; /* 2700.0f */
    memcpy(s->prev_pos, s->pos, sizeof(s->pos));
    s->yaw = 3.14159265f;
    s->yaw_u16 = 0x8000u;
    jhen_set_clip_ex(s, JHEN_CLIP_SAND_BREACH, 0, 1.0f, true);
    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
    s->source_visual_motion_gen = s->motion_gen;
    s->back_mining_mask = 0x0Fu;
    s->sand_scroll_speed = 1.0f;
    s->ship_hp = JHEN_SHIP_MAX_HP;
    s->ship_max_hp = JHEN_SHIP_MAX_HP;
    s->quest_time_remaining = time_limit_sec;
    s->result = JHEN_RESULT_ACTIVE;
    s->intro_phase = JHEN_INTRO_DONE;
    /* Initialize verbatim 3U em_cmd00 Group 0 Slot 1 right after progress=0's Cat 6/7 breach. */
    jhen_emc_vm_init(&s->emc, 0u, 1u, 1u, 0x5A17C3E9u);
    s->emc_action_active = true;
    s->hunter_pos_hint[0] = JHEN_DECK_RESET_X;
    s->hunter_pos_hint[1] = JHEN_DECK_RESET_Y;
    s->hunter_pos_hint[2] = JHEN_DECK_RESET_Z;
}

/* Initialize directly in Stage 2 Final Showdown (m06a02, area=2, mode=0, unlocked HP) */
static inline void jhen_init_showdown(JhenState *s, uint32_t actor_va, float max_hp, float time_limit_sec) {
    bool was_hallowed = s->is_hallowed;
    memset(s, 0, sizeof(*s));
    s->actor_va = actor_va;
    s->is_hallowed = was_hallowed;
    s->area = 2u;
    s->mode = 0u;
    s->action_cat = 2u;
    s->action_id = 0u;
    s->hp = max_hp;
    s->max_hp = max_hp;
    s->hp_floor_8c8 = JHEN_3U_UNLOCK_HP_PHASE2;
    memcpy(s->pos, jhen_mappos_a2[0], sizeof(s->pos));
    memcpy(s->prev_pos, s->pos, sizeof(s->pos));
    s->yaw = 1.57079632f;
    s->yaw_u16 = 0x4000u; /* facing +X toward parked Dragonship */
    jhen_set_clip_ex(s, JHEN_CLIP_SHOWDOWN_ENTRY, 0, 1.0f, true);
    s->mouth_carve_enabled = true;
    s->phase2_transitioned = true;
    s->ship_hp = JHEN_SHIP_MAX_HP;
    s->ship_max_hp = JHEN_SHIP_MAX_HP;
    s->quest_time_remaining = time_limit_sec;
    s->result = JHEN_RESULT_ACTIVE;
    s->intro_phase = JHEN_INTRO_DONE;
    jhen_emc_vm_init(&s->emc, 0u, 2u, 0u, 0x5A17C3E9u);
    s->hunter_pos_hint[0] = JHEN_DECK_RESET_X;
    s->hunter_pos_hint[1] = JHEN_DECK_RESET_Y;
    s->hunter_pos_hint[2] = JHEN_DECK_RESET_Z;
}

/* 3U 0x024B83B4 -> 0x02174768: Forced transition from Stage 1 (m06a01) to Stage 2 (m06a02) */
static inline bool jhen_transition_to_stage2(JhenState *s) {
    if (!s->phase2_transfer_requested || s->area != 1u) return false;
    s->area = 2u;
    s->mode = 0u;
    s->action_cat = 2u;
    s->action_id = 0u;
    s->hp_floor_8c8 = JHEN_3U_UNLOCK_HP_PHASE2;
    s->back_collision_open = false;
    s->mount_window = 0u;
    s->back_mining_mask = 0u;
    s->sand_scroll_speed = 0.0f;
    s->mouth_carve_enabled = true;
    /* GMV descriptor +8=0x0200, +10=0x4000: area2 mappos0/yaw.
     * The preview starts at the ship waypoint before the first area2 pose. */
    memcpy(s->pos, jhen_mappos_a2[s->quick_breath ? 3 : 0], sizeof(s->pos));
    memcpy(s->prev_pos, s->pos, sizeof(s->pos));
    s->yaw = 1.57079632f;
    s->yaw_u16 = 0x4000u;
    s->s2_subphase = 0u;
    s->topple_timer = 0.0f;
    s->facility_reaction = false;
    s->phase2_loading = true;
    s->phase2_transitioned = false;
    s->breach_visual_height = 0.f;
    s->emc.progress[0] = 0u;
    s->emc_action_active = false;
    jhen_clear_attacks(s);
    /* 024B83B4 sets clip13 before the destination EMC selects its first walk. */
    jhen_set_clip_ex(s, 13u, 0, 1.0f, true);
    s->source_visual_motion_gen = s->motion_gen;
    return true;
}

/* Exact 3U 0x024A701C -> 0x024A70D8 -> 0x02193754 dynamic Stage 1 sand scroll speed */
static inline float jhen_eval_sand_scroll_speed(const JhenState *s) {
    if (!s || s->area != 1u) return 0.0f;
    uint8_t p0 = s->emc.progress[0];
    if ((p0 >= 30u && p0 <= 59u) || (p0 >= 90u && p0 <= 92u)) return 0.5f;
    return 1.0f;
}

/* Exact 3U 0x024A6B50 -> 0x0235FA98 boarding red-arrow mode:
 *   0 = none
 *   1 = back boarding arrow (bone 141, local (780, -140+bob, -400))
 *   2 = both tusks (bone 4, local (+-380, 220+bob, 1950))
 *   3 = left tusk only (right tusk broken)
 *   4 = right tusk only (left tusk broken) */
/* Exact 3U 0x024A6B50 boarding arrow mode (0=none, 1=back, 2=both tusks, 3=left tusk, 4=right tusk).
 * Matches 3U 0x024A6B50 strictly:
 * - Back arrow (mode 1) requires BOTH boarding-progress window AND active Cat 6/15 (8s wait) or
 *   Cat 6/23 (5s wait), so it never lights up early while gliding in from mappos[17] and disappears
 *   the exact frame Cat 6/15 / 6/23 ends (before attacks or departure) and never shows at p0=250.
 * - Tusk arrows (modes 2/3/4) require Cat 6/14 + clip 8 + anim_frame < 290.0f + intact tusk(s). */
static inline uint8_t jhen_eval_mount_arrow_mode(const JhenState *s) {
    if (!s || s->area != 1u || s->result != JHEN_RESULT_ACTIVE) return 0u;
    if (s->current_clip == JHEN_CLIP_SHAKEOFF_A || s->current_clip == JHEN_CLIP_SHAKEOFF_B) return 0u;
    if (s->action_cat == 6u && s->action_id == 14u) {
        if (s->current_clip != JHEN_CLIP_PORT_CHARGE || s->anim_frame >= 290.0f) return 0u;
        uint16_t broken = s->vis_mask_976 & (JHEN_VIS_LEFT_TUSK | JHEN_VIS_RIGHT_TUSK);
        if (broken == 0u) return 2u;
        if (broken == JHEN_VIS_RIGHT_TUSK) return 3u;
        if (broken == JHEN_VIS_LEFT_TUSK) return 4u;
        return 0u;
    }
    if (s->action_cat == 6u && (s->action_id == 15u || s->action_id == 23u)) {
        uint8_t p0 = s->emc.progress[0];
        bool back_prog = (p0 >= 10u && p0 <= 18u) || (p0 >= 35u && p0 <= 39u) ||
                         (p0 >= 44u && p0 <= 51u) || (p0 >= 63u && p0 <= 71u) ||
                         (p0 >= 73u && p0 <= 82u);
        if (back_prog) return 1u;
    }
    return 0u;
}

/* 3U 0x024A6B50 mount window & 0x024B8040 dynamic back collision toggle (Stage 1) */
static inline void jhen_update_stage1_back_state(JhenState *s) {
    if (s->area != 1u) {
        s->back_collision_open = false;
        s->mount_window = 0u;
        s->sand_scroll_speed = 0.0f;
        return;
    }
    s->sand_scroll_speed = jhen_eval_sand_scroll_speed(s);
    if (s->breach_visual_height <= -1000.0f || s->pos[1] < -150.0f) {
        s->cruise_sector = 2u;
    } else if (s->action_cat == 7u && (s->action_id == 6u || s->action_id == 7u ||
                                       s->action_id == 20u || s->action_id == 21u)) {
        s->cruise_sector = 4u;
    } else if (s->pos[0] >= 400.0f) {
        s->cruise_sector = (s->pos[0] <= 2650.0f) ? 1u : 0u;
    } else if (s->pos[0] <= -400.0f) {
        s->cruise_sector = (s->pos[0] >= -4800.0f) ? 3u : 0u;
    }
    bool shaking_or_submerged = (s->current_clip == JHEN_CLIP_SHAKEOFF_A ||
                                 s->current_clip == JHEN_CLIP_SHAKEOFF_B ||
                                 s->pos[1] < -150.0f ||
                                 s->breach_visual_height < 450.0f);
    bool within_rail_reach = (s->cruise_sector == 1u && s->pos[0] <= 2650.0f) ||
                             (s->cruise_sector == 3u && s->pos[0] >= -4800.0f);
    bool alongside = within_rail_reach && !shaking_or_submerged;
    s->back_collision_open = alongside;
    s->mount_window = jhen_eval_mount_arrow_mode(s);
}

/* Legacy synthetic teleport. 02891B3C is general player initialization,
 * not the source sand-contact/rescue flow; see028A27B0 and6/34..3E. */
static inline bool jhen_check_sand_fall_reset(JhenState *s, float player_y, float out_pos[3]) {
    if ((s && s->area != 1u) || player_y > JHEN_SAND_FALL_Y_THRESH) return false;
    if (out_pos) {
        out_pos[0] = JHEN_DECK_RESET_X;
        out_pos[1] = JHEN_DECK_RESET_Y;
        out_pos[2] = JHEN_DECK_RESET_Z;
    }
    if (s) s->sand_fall_resets++;
    return true;
}

/* CE004-compliant de059 intro camera ownership state machine */
static inline void jhen_intro_request(JhenState *s) {
    if (s->intro_phase == JHEN_INTRO_IDLE) {
        s->intro_phase = JHEN_INTRO_REQUESTED;
        s->hunter_locked_by_intro = false;
    }
}

static inline void jhen_intro_on_camera_accept(JhenState *s, bool accepted) {
    if (s->intro_phase != JHEN_INTRO_REQUESTED) return;
    if (accepted) {
        s->intro_phase = JHEN_INTRO_ACCEPTED;
        s->intro_frame = 0u;
        s->hunter_locked_by_intro = true;
    } else {
        s->intro_phase = JHEN_INTRO_DONE;
        s->hunter_locked_by_intro = false;
    }
}

static inline void jhen_intro_release(JhenState *s) {
    s->intro_phase = JHEN_INTRO_DONE;
    s->hunter_locked_by_intro = false;
}

static inline uint32_t jhen_select_bgm_seq(const JhenState *s) {
    if (s->area == 2u && s->hero_bgm_triggered && s->hero_bgm_delay <= 0.f) return JHEN_BGM_HERO_SEQ;
    return (s->area == 1u) ? JHEN_BGM_SHIP_SEQ : JHEN_BGM_SHOWDOWN_SEQ;
}

/* Exact 3U uEm025::0x024B8164 (vtable slot 76) EMC species predicate */
static inline uint32_t jhen_emc_query(JhenState *s, uint32_t query_id, bool is_event_quest) {
    switch (query_id) {
    case 0: return s->enraged ? 1u : 0u;
    case 1: return s->emc_counter_2155 ? 1u : 0u;
    case 2: {
        /* 3U 0x024B8164 case 2 reads record+0x70 (breach_visual_height), NOT pos[2]!
         * 0: >= 630 (surfaced), 1: (0, 630) emerging, 2: (-1300, 0] diving, 3: <= -1300 submerged */
        float vh = s->breach_visual_height;
        if (JHEN_3U_EMC_Z_HIGH <= vh) return 0u;
        if (vh <= JHEN_3U_EMC_Z_ZERO) return (JHEN_3U_EMC_Z_LOW < vh) ? 2u : 3u;
        return 1u;
    }
    case 3: {
        float x = s->pos[0];
        if (JHEN_3U_EMC_X_FAR < x) return 2u;
        if (x <= JHEN_3U_EMC_X_MID) return 0u;
        return 1u;
    }
    case 4: return is_event_quest ? 1u : 0u;
    case 5: return s->emc_flag_215a ? 1u : 0u;
    case 6: return (JHEN_3U_EMC_X_NEG <= s->pos[0]) ? 0u : 1u;
    case 7:
        if (s->emc_flag_21d0 != 1u) { s->emc_flag_21d0 = 1u; return 0u; }
        return 1u;
    case 8: return (s->emc_flag_21d0 == 1u) ? 0u : 1u;
    default: return 0u;
    }
}

/* Exact 3U uEm025::0x024B84FC part-break visibility mask update */
static inline uint16_t jhen_on_part_break(JhenState *s, uint32_t part_id) {
    if (part_id < 8u) s->part_breaks[part_id]++;
    if (part_id == 0u) s->vis_mask_976 |= JHEN_VIS_LEFT_TUSK;
    else if (part_id == 1u) s->vis_mask_976 |= JHEN_VIS_RIGHT_TUSK;
    else if (part_id == 6u && s->part_breaks[6] >= 2u) s->vis_mask_976 |= JHEN_VIS_LEFT_SPINE;
    else if (part_id == 7u && s->part_breaks[7] >= 2u) s->vis_mask_976 |= JHEN_VIS_RIGHT_SPINE;
    return s->vis_mask_976;
}

static inline void jhen_emit_shell_target(JhenState *s, JhenShellKind kind, uint32_t sub_kind,
                                          const float target[3]) {
    JhenShellEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = kind;
    ev.sub_kind = sub_kind;
    ev.origin[0] = s->pos[0];
    ev.origin[1] = s->pos[1];
    ev.origin[2] = s->pos[2];
    if (target) {
        ev.target[0] = target[0];
        ev.target[1] = target[1];
        ev.target[2] = target[2];
    }
    ev.active = true;
    switch (kind) {
    case JHEN_SHELL_014_ROCK:
        ev.bone_id = 100u;
        ev.count = (sub_kind == 0u) ? 3u : 4u;
        ev.gu_sub_id = 0u;
        break;
    case JHEN_SHELL_003_WAVE:
        ev.bone_id = 4u;
        ev.count = 1u;
        ev.gu_sub_id = 1u;
        break;
    case JHEN_SHELL_051_SAND:
        ev.bone_id = 0x84u;
        ev.count = 1u;
        ev.gu_sub_id = 2u;
        break;
    default:
        ev.active = false;
        break;
    }
    if (ev.active) {
        s->last_shell = ev;
        uint8_t next_tail = (uint8_t)((s->shell_queue_tail + 1u) & 7u);
        if (next_tail != s->shell_queue_head) {
            s->shell_queue[s->shell_queue_tail] = ev;
            s->shell_queue_tail = next_tail;
        }
        s->pending_shell_dispatch = true;
        s->shell_spawn_count++;
    }
}

static inline bool jhen_pop_shell_event(JhenState *s, JhenShellEvent *out) {
    if (!s || !out || s->shell_queue_head == s->shell_queue_tail) {
        if (s) s->pending_shell_dispatch = false;
        return false;
    }
    *out = s->shell_queue[s->shell_queue_head];
    s->shell_queue_head = (uint8_t)((s->shell_queue_head + 1u) & 7u);
    s->pending_shell_dispatch = (s->shell_queue_head != s->shell_queue_tail);
    return true;
}

static inline void jhen_emit_shell(JhenState *s, JhenShellKind kind, uint32_t sub_kind) {
    jhen_emit_shell_target(s, kind, sub_kind, NULL);
}

/* 3U 0x025BA940 Hunting Gong big-topple vulnerability check */
static inline bool jhen_is_crush_clip(uint16_t clip) {
    return clip == JHEN_CLIP_S2_BELLY_CRUSH ||
           clip == JHEN_CLIP_CRUSH_A || clip == JHEN_CLIP_CRUSH_B || clip == JHEN_CLIP_CRUSH_C ||
           clip == JHEN_CLIP_CRUSH_3U_A || clip == JHEN_CLIP_CRUSH_3U_B || clip == JHEN_CLIP_CRUSH_3U_C ||
           clip == JHEN_CLIP_BOW_CHARGE || clip == JHEN_CLIP_LEAP_RISE || clip == JHEN_CLIP_CROSS_LEAP_ARC;
}

static inline JhenQuestResult jhen_damage_ship(JhenState *s, int32_t dmg) {
    if (s->result != JHEN_RESULT_ACTIVE || dmg <= 0) return s->result;
    /* This prospective motion step can still be rejected. Only the GU
     * quest consumer can commit damage and start the failure sequence. */
    s->ship_hp = (dmg < s->ship_hp) ? s->ship_hp - dmg : 0;
    return s->result;
}

static inline JhenQuestResult jhen_apply_monster_damage(JhenState *s, float dmg) {
    if (s->result != JHEN_RESULT_ACTIVE || dmg <= 0.0f) return s->result;
    s->hp -= dmg;
    if (s->hp_floor_8c8 >= 0.0f) {
        float floor_hp = s->max_hp * s->hp_floor_8c8;
        if (s->hp < floor_hp) s->hp = floor_hp;
    }
    s->phase2_ready_215c = s->max_hp > 0.f && s->hp / s->max_hp <= JHEN_3U_PHASE_HP_THRESH;
    if (s->hp <= 0.0f) {
        s->hp = 0.0f;
        s->result = JHEN_RESULT_SLAY;
        jhen_set_clip_ex(s, JHEN_CLIP_DEATH_SLAY, 10, 1.0f, true);
        s->action_cat = 11u;
        s->action_id = 0u;
    }
    return s->result;
}

/* JP96 024AE66C/025CF9C4. Cooldowns belong to accepted firing, reactions
 * to native contact; these helpers NEVER manufacture HP damage. */
static inline void jhen_begin_facility_reaction(JhenState *s,uint16_t id,uint32_t table,
                                               uint16_t clip,uint16_t successor,int blend) {
    jhen_clear_attacks(s);
    s->action_cat=10u;s->action_id=id;s->last_reaction_table=table;
    s->facility_reaction=true;s->facility_phase=0;s->facility_successor=successor;
    s->topple_timer=0;
    s->emc_action_active=false;
    jhen_set_clip_ex(s,clip,blend,1.f,true);
    if(s->area==1u)s->source_visual_motion_gen=s->motion_gen;
}
/* JP96 025C9E68 -> 024B8484 / 025C9C34 -> 024AE66C. The part
 * counters have already advanced when the species tests their parity. */
static inline void jhen_on_part_flinch(JhenState *s, unsigned part) {
    if (s->result != JHEN_RESULT_ACTIVE || s->phase2_loading ||
        s->phase2_transfer_requested || s->facility_reaction ||
        s->topple_timer > 0.f ||
        (s->emc_action_active && s->action_cat == 10u)) return;
    if (s->area == 1u && s->mode == 4u) {
        /* 1026CE54: command 16 sets REC+70, then clip 101. */
        s->breach_visual_height = JHEN_3U_EMC_Z_HIGH;
        jhen_begin_facility_reaction(s, 0x34u, 0x1026CE54u, 101u, 0u, 20);
        return;
    }
    if (s->area != 2u || s->mode != 0u) return;
    bool fall = (part == 2u || part == 3u) && !(s->part_breaks[part] & 1u);
    s->emc_action_active = true;
    s->action_cat = 10u;
    s->action_id = fall ? 0x58u + part : 0x17u + part;
    s->last_reaction_table = fall ? 0x1026D14Cu : part < 2u ? 0x1026D18Cu : 0x1026D13Cu;
    s->belly_up_topple = fall;
    s->s2_subphase = 0u;
    jhen_set_clip_ex(s, fall ? 105u : part < 2u ? 110u : 104u, part < 2u ? 10 : 20, 1.f, true);
}

static inline void jhen_clear_binding(JhenState *s) {
    if (s->facility_reaction && (s->action_id == JHEN_REACT_BINDER_SAND ||
                                 s->action_id == JHEN_REACT_BINDER_LAND)) {
        s->facility_reaction = false;
        s->facility_phase = 0u;
        s->facility_successor = 0u;
    }
}

static inline bool jhen_trigger_dragonator(JhenState *s) {
    if(s->result!=JHEN_RESULT_ACTIVE || (s->facility_reaction && s->action_id==JHEN_REACT_DRAGONATOR_SAND))return false;
    /* JP96 024B0998 -> 020B7B14 only accepts F1 in M06 area 2.
     * 020B3BE0 counts down 0x24 source ticks before selecting 0x60. */
    if (s->area == 2u && !s->hero_bgm_triggered) {
        s->hero_bgm_triggered = true;
        s->hero_bgm_delay = 36.f;
    }
    jhen_clear_binding(s);
    s->belly_up_topple=true;
    if(s->area==1u)jhen_begin_facility_reaction(s,JHEN_REACT_DRAGONATOR_SAND,0x1026CF1Cu,103,102,30);
    else {s->last_reaction_table=0x1026D13Cu;s->action_id=JHEN_REACT_DRAGONATOR_LAND;s->topple_timer=14.f;s->topple_subphase=0;}
    jhen_trigger_camera_quake(s,22.f,1.4f);return true;
}
static inline bool jhen_trigger_gong(JhenState *s) {
    if(s->result!=JHEN_RESULT_ACTIVE)return false;
    if(s->facility_reaction && (s->action_id==JHEN_REACT_GONG_SAND || s->action_id==JHEN_REACT_GONG_BIG_SAND))return false;
    jhen_clear_binding(s);
    bool big=jhen_is_crush_clip(s->current_clip);
    if(s->area!=1u) {
        s->belly_up_topple=big;s->topple_subphase=0;s->topple_timer=big?20.f:10.f;
        s->last_reaction_table=big?0x1026D0B4u:0x1026CE54u;
        jhen_set_clip_ex(s,big?JHEN_CLIP_TOPPLE_DOWN:JHEN_CLIP_FLINCH_STAGGER,8,1.f,true);return true;
    }
    s->belly_up_topple=big;
    /* Source121/120 are absent even in JP96 bank100. Use the source's
     * supported F6 non-press sequence103/102; never alias land109/114. */
    jhen_begin_facility_reaction(s,big?JHEN_REACT_GONG_BIG_SAND:JHEN_REACT_GONG_SAND,
        big?0x1026D014u:0x1026CE54u,big?103u:101u,big?102u:0u,big?30:20);
    jhen_trigger_camera_quake(s,14.f,.9f);return true;
}
/* JP96 024AEB54/80: 1026D104 -> CE34, D0D4, D0EC (sand);
 * 1026D1CC -> D19C, D1B4 (land). Cooldown is checked at the launcher,
 * never here: the projectile that started it still has to hit. */
static inline bool jhen_binder_eligible(const JhenState *s) {
    return s->result == JHEN_RESULT_ACTIVE && !s->phase2_loading &&
        ((s->area == 1u && !s->phase2_transfer_requested) || s->area == 2u) &&
        !(s->topple_timer > 0.f) && !s->belly_up_topple && !s->facility_reaction;
}

static inline bool jhen_bound(const JhenState *s) {
    return s->result == JHEN_RESULT_ACTIVE && !s->phase2_loading &&
        s->facility_reaction && !s->facility_phase && s->action_cat == 10u &&
        ((s->area == 1u && !s->phase2_transfer_requested && s->action_id == JHEN_REACT_BINDER_SAND) ||
         (s->area == 2u && s->action_id == JHEN_REACT_BINDER_LAND));
}

static inline bool jhen_trigger_binder(JhenState *s) {
    if (!jhen_binder_eligible(s)) return false;
    bool sand = s->area == 1u;
    if (sand) s->breach_visual_height = JHEN_3U_EMC_Z_HIGH;
    s->s2_subphase = 0u;
    jhen_begin_facility_reaction(s, sand ? JHEN_REACT_BINDER_SAND : JHEN_REACT_BINDER_LAND,
        sand ? 0x1026D104u : 0x1026D1CCu,
        sand ? JHEN_CLIP_SAND_BOUND : JHEN_CLIP_BOUND_LOOP, sand ? 114u : 113u, 10);
    return true;
}

/* Called inside tick_jhen_with_motion, after acceptance of the primary.
 * First end/wrap releases the ropes. A rejected successor rolls this back. */
static inline bool jhen_binder_step(JhenState *s, float dt) {
    float previous = s->anim_frame;
    jhen_advance_clip_and_root(s,dt,false);
    if (!s->clip_ended && (s->facility_phase || s->anim_frame >= previous)) return false;
    if (!s->facility_phase) {
        s->facility_phase = 1u;
        jhen_set_clip_ex(s,s->facility_successor,20,1.f,true);
        if (s->area == 1u) s->source_visual_motion_gen = s->motion_gen;
        return false;
    }
    s->facility_reaction = false;
    s->facility_phase = 0u;
    s->facility_successor = 0u;
    s->action_cat = s->action_id = 0u;
    s->emc_action_active = false;
    return true;
}

/* Smooth bounded velocity & angular-rate steering (3U 0x024A9B44 / 0x025AF794) */
static inline bool jhen_steer_toward(JhenState *s, float tx, float ty, float tz,
                                     float max_speed, uint16_t target_yaw_u16,
                                     uint16_t max_turn_per_sec, float dt) {
    float dx = tx - s->pos[0];
    float dy = ty - s->pos[1];
    float dz = tz - s->pos[2];
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    float step = max_speed * dt;
    bool arrived = false;
    if (dist <= step || dist < 1e-3f) {
        s->pos[0] = tx; s->pos[1] = ty; s->pos[2] = tz;
        arrived = true;
    } else {
        float inv = step / dist;
        s->pos[0] += dx * inv; s->pos[1] += dy * inv; s->pos[2] += dz * inv;
    }
    int16_t dyaw = (int16_t)(target_yaw_u16 - s->yaw_u16);
    float max_da_f = (float)max_turn_per_sec * dt;
    int32_t max_da = (int32_t)(max_da_f < 1.0f ? 1.0f : max_da_f);
    if (dyaw > max_da) s->yaw_u16 = (uint16_t)(s->yaw_u16 + (uint16_t)max_da);
    else if (dyaw < -max_da) s->yaw_u16 = (uint16_t)(s->yaw_u16 - (uint16_t)max_da);
    else s->yaw_u16 = target_yaw_u16;
    s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
    return arrived;
}

static inline void jhen_advance_s1_step(JhenState *s, uint8_t next_step) {
    s->s1_step = next_step;
    s->s1_subphase = 0u;
    s->s1_step_timer = 0.0f;
    s->stage1_shot_emitted = false;
    s->stage1_sub_emitted = false;
    if (next_step == 1u) memset(&s->source_cruise, 0, sizeof(s->source_cruise));
    memset(&s->source_sand_action, 0, sizeof(s->source_sand_action));
}

/* Source 6/2,6/3 movement and 6/23 wait. Targets/next requests still come
 * from the legacy scheduler below. No heading or arrival radius is invented. */
static inline bool jhen_stage1_source_sand_action(JhenState *s, unsigned action,
                                                 const float target[3], float dt) {
    JhenSandAction *motor=&s->source_sand_action;
    memcpy(motor->position,s->pos,sizeof(s->pos)); /* live native record40 */
    jhen_advance_clip_and_root(s,dt,false);
    JhenSandInput input={.dt=dt*60.f,.action=action,
        .blending=s->native_motion_driver ? s->native_motion_blend>0.f :
            s->anim_frame<(float)(s->motion_blend+2)};
    if (target) memcpy(input.target,target,sizeof(input.target));
    JhenSandOutput output=jhen_sand_action_step(motor,&input);
    s->mode=4; s->action_cat=6; s->action_id=(uint8_t)action;
    if (output.play_idle) jhen_set_clip_ex(s,JHEN_CLIP_SAND_IDLE,30,1.f,false);
    memcpy(s->pos,motor->position,sizeof(s->pos));
    s->breach_visual_height=motor->visual_height;
    s->source_visual_motion_gen=s->motion_gen;
    return output.done;
}

#include "jhen_stage1_emc.h"

/* Verbatim MH3U v96 em_cmd00 Stage 1 controller (replaces legacy 11-step scheduler). */
static inline void jhen_stage1_cruise_step(JhenState *s, float dt) {
    jhen_stage1_emc_tick(s, dt);
}

#include "jhen_stage2_emc.h"

static inline void jhen_stage2_showdown_step(JhenState *s, float dt) {
    if (s->area != 2u || s->result != JHEN_RESULT_ACTIVE || s->phase2_loading) return;

    if (s->facility_reaction && s->action_id == JHEN_REACT_BINDER_LAND) {
        jhen_binder_step(s,dt);
        return;
    }

    /* Multi-clip Belly-Up Topple (105 crash -> 109 loop -> 106 standup) or Flinch Stagger (26) */
    if (s->topple_timer > 0.0f) {
        s->emc_action_active = false;
        s->action_cat = 10u;
        if (s->belly_up_topple) {
            if (s->topple_subphase == 0u) {
                jhen_set_clip_ex(s, JHEN_CLIP_TOPPLE_DOWN, 8, 1.0f, false);
                jhen_advance_clip_and_root(s, dt, false);
                if (s->clip_ended) {
                    s->topple_subphase = 1u;
                    jhen_set_clip_ex(s, JHEN_CLIP_BELLY_TOPPLE, 6, 1.0f, true);
                }
            } else if (s->topple_subphase == 1u) {
                jhen_set_clip_ex(s, JHEN_CLIP_BELLY_TOPPLE, 6, 1.0f, false);
                jhen_advance_clip_and_root(s, dt, false);
                if (s->topple_timer <= 4.5f) {
                    s->topple_subphase = 2u;
                    jhen_set_clip_ex(s, JHEN_CLIP_TOPPLE_UP, 6, 1.0f, true);
                }
            } else {
                jhen_set_clip_ex(s, JHEN_CLIP_TOPPLE_UP, 6, 1.0f, false);
                jhen_advance_clip_and_root(s, dt, false);
            }
        } else {
            jhen_set_clip_ex(s, JHEN_CLIP_FLINCH_STAGGER, 8, 1.0f, false);
            jhen_advance_clip_and_root(s, dt, true); /* backs Jhen up -821 units! */
        }
        return;
    }

    jhen_showdown_combat_step(s, dt);
}

static inline void jhen_tick(JhenState *s, float dt) {
    if (dt <= 0.0f) return;
    memcpy(s->prev_pos, s->pos, sizeof(s->pos));
    if (s->hero_bgm_delay > 0.f)
        s->hero_bgm_delay = fmaxf(0.f, s->hero_bgm_delay - dt * 30.f);
    if (s->cam_quake.active) {
        s->cam_quake.remaining_ticks -= dt * 60.0f;
        if (s->cam_quake.remaining_ticks <= 0.0f) {
            s->cam_quake.active = false;
            s->cam_quake.remaining_ticks = 0.0f;
        }
    }
    if (s->result != JHEN_RESULT_ACTIVE) {
        if (s->result == JHEN_RESULT_SLAY) {
            jhen_advance_clip_and_root(s, dt, true);
        }
        return;
    }
    if (s->intro_phase == JHEN_INTRO_ACCEPTED) {
        s->intro_frame++;
        if (s->intro_frame >= JHEN_DE059_FRAMES) {
            jhen_intro_release(s);
        }
    }
    if (s->area == 1u) {
        jhen_stage1_cruise_step(s, dt);
        jhen_update_stage1_back_state(s);
    } else if (s->area == 2u) {
        jhen_stage2_showdown_step(s, dt);
    }
    if (s->topple_timer > 0.0f)  s->topple_timer  = (s->topple_timer > dt)  ? (s->topple_timer - dt)  : 0.0f;
    if (s->quest_time_remaining > 0.0f) {
        s->quest_time_remaining -= dt;
        if (s->quest_time_remaining <= 0.0f) {
            s->quest_time_remaining = 0.0f;
            /* GU owns timeout failure. The local animation clock cannot award a clear. */
        }
    }
}
