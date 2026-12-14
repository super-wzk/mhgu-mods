/* moru_action_table.h: Deterministic Morudomunto (em152) unique action table & state machine.
 *
 * Maps all 57 custom/adapted EMC (cat, act) actions from em_cmd00..04.emc onto converted
 * LMT motions (Bank << 8 | Slot), HDE hitbox indices (68..137, including GU native Bleed 0x40),
 * 0mm-seamless airborne swoop & 3-part sky-crushing dive trajectories, 3D Black-Fluid/Spike breaths,
 * terrain-raycasted delayed Black-Spike ground pools, transformation roars, and 7:158 Ultimate.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum {
    MORU_ACT_SINGLE         = 0u, /* Grounded single clip -> optional mid-frame re-arm & delayed spike pool -> slot 247 */
    MORU_ACT_SWOOP_3PART    = 1u, /* Backjump takeoff (+511.1 root.y) -> airborne swoop loop -> grounded crash + spike pools */
    MORU_ACT_SKY_DIVE_3PART = 2u, /* B2[66->77->78] / B2[70->79->80]: Takeoff (+511.1) -> High Climb (+1105.6) -> 34m Sky Dive! */
    MORU_ACT_ROAR_TRANS     = 3u, /* Enrage / Stage-2 Liberation transformation roar (B2[81] / B2[82] / B2[83]) */
    MORU_ACT_ULTIMATE       = 4u, /* 7:158 B2[84] (756f) 5-wave arena-wide Black Spike Rain ultimate */
    MORU_ACT_BREATH         = 5u, /* 7:8 / 7:9 / 7:42 / 7:50 / 7:86 3D Black-Fluid/Spike breaths + delayed ground spike pools */
};

typedef struct MoruActionSpec {
    uint8_t cat;
    uint8_t act;
    uint8_t kind;          /* MORU_ACT_* */
    uint8_t mouth_open;    /* 1 = force wing-mouths open [101, 104] even in Normal phase (`2` = defer to roar frame) */
    uint16_t mot0;         /* Start / main motion (bank << 8 | slot) */
    uint16_t mot1;         /* Loop motion for 3-part swoop/glide */
    uint16_t mot2;         /* End motion for 3-part swoop/glide */
    uint16_t loop_frames;  /* Duration of mot1 loop stage in frames */
    uint16_t turn_rate;    /* u16 angle step per frame during [0 .. turn_end] */
    uint8_t turn_end;      /* Last frame of initial tracking window */
    uint8_t htd0_a;        /* Initial attackEx(slot 0) on mot0 (0 = none) */
    uint8_t htd0_b;        /* Initial attackEx(slot 1) on mot0 (0 = none) */
    uint16_t rearm_frame;  /* Frame on mot0 to re-arm hitboxes (0 = none) */
    uint8_t htd_mid_a;     /* Mid-clip re-arm slot 0 (SINGLE) OR mot1 loop slot 0 (3PART) */
    uint8_t htd_mid_b;     /* Mid-clip re-arm slot 1 (SINGLE) OR mot1 loop slot 1 (3PART) */
    uint8_t htd_end_a;     /* Finisher mot2 slot 0 (3PART) */
    uint8_t htd_end_b;     /* Finisher mot2 slot 1 (3PART) */
    uint8_t shake_frame;   /* Camera shake / ground spike pool trigger frame (0 = none) */
} MoruActionSpec;

typedef struct MoruActionRuntime {
    uint32_t actor;
    uint16_t serial;       /* actor + 0x73e8: detects restarts of identical (cat, act) */
    uint8_t cat;
    uint8_t act;
    float prev_f;          /* Previous tick motion frame for exact event-crossing detection */
    float loop_elapsed;
    uint32_t stage_flags;  /* 32-bit mask of fired mid-clip events (re-arms, shakes, shells, Black Rain waves) */
} MoruActionRuntime;

static const MoruActionSpec kMoruActionSpecs[] = {
    /* ---- Non-attack / Reposition / Roar Transitions (fixes missing roar anim & 4:30 invisible roar stun!) ---- */
    {0,   7, MORU_ACT_SINGLE,      1, 0x000Bu, 0,      0,        0, 0x180u, 35,   0,   0,   0,   0,   0,   0,   0,   0},
    {2,  72, MORU_ACT_SINGLE,      0, 0x0220u, 0,      0,        0, 0x1C0u, 35,   0,   0,   0,   0,   0,   0,   0,   0},
    {2,  73, MORU_ACT_SINGLE,      1, 0x000Bu, 0,      0,        0, 0x180u, 60,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  44, MORU_ACT_SINGLE,      0, 0x0220u, 0,      0,        0, 0x1C0u, 35,   0,   0,   0,   0,   0,   0,   0,   0},
    /* 4:30 (B2[83] 98f pre-ultimate warning stance in s60): NO roar stun hitbox so hunter is never stunned without roar! */
    {4,  30, MORU_ACT_SINGLE,      1, 0x0253u, 0,      0,        0, 0x140u, 25,   0,   0,   0,   0,   0,   0,   0,   0},
    /* 4:0..4:3 in MHXR em_cmd04 (s20: 4:1, s21: 4:2 4:3, s22: 4:3 4:2 before s26 Ultimate) are grounded step-turns
     * (B0[12]/B0[13] = 0x000C/0x000D, 97f), NOT roars! Mapping them as turns with htd=0 prevents unexpected roar-stuns! */
    {4,   0, MORU_ACT_SINGLE,      0, 0x000Cu, 0,      0,        0, 0x260u, 85,   0,   0,   0,   0,   0,   0,   0,   0},
    {4,   1, MORU_ACT_SINGLE,      0, 0x000Cu, 0,      0,        0, 0x260u, 85,   0,   0,   0,   0,   0,   0,   0,   0},
    {4,   2, MORU_ACT_SINGLE,      0, 0x000Cu, 0,      0,        0, 0x260u, 85,   0,   0,   0,   0,   0,   0,   0,   0},
    {4,   3, MORU_ACT_SINGLE,      0, 0x000Du, 0,      0,        0, 0x260u, 85,   0,   0,   0,   0,   0,   0,   0,   0},
    /* Combat / Enrage / Liberation Transformation Roars (7:83, 7:144, 7:181) play real Morudomunto Roar B2[81]/B2[82]!
     * Note: uEm072::slot127 (0xfb0fd0..0xfb1020) remaps 7:9/7:49 -> 7:82 and 7:50/7:56 -> 7:80, so 7:82 and 7:80
     * MUST be MORU_ACT_BREATH (NOT MORU_ACT_ROAR_TRANS!), preventing false roar-stuns during breath attacks! */
    {7,  83, MORU_ACT_ROAR_TRANS,  2, 0x0251u, 0x0252u,0,        0, 0x140u, 25,   0,   0,  55,   8,   0,   0,   0,  55},
    {7, 144, MORU_ACT_ROAR_TRANS,  2, 0x0251u, 0x0252u,0,        0, 0x140u, 25,   0,   0,  55,   8,   0,   0,   0,  55},
    {7, 181, MORU_ACT_ROAR_TRANS,  1, 0x0252u, 0x0252u,0,        0, 0x140u, 25,   0,   0,  55,   8,   0,   0,   0,  55},

    /* ---- 3D Black-Fluid / Spike Breaths (100% Morudomunto Bank-2 motions — includes slot127 remaps 7:80 & 7:82!) ---- */
    {7,   8, MORU_ACT_BREATH,      0, 0x0232u, 0,      0,        0, 0x190u, 48,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,   9, MORU_ACT_BREATH,      0, 0x0204u, 0,      0,        0, 0x190u, 34,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  82, MORU_ACT_BREATH,      0, 0x0204u, 0,      0,        0, 0x190u, 34,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  42, MORU_ACT_BREATH,      0, 0x0232u, 0,      0,        0, 0x190u, 48,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  50, MORU_ACT_BREATH,      0, 0x0206u, 0,      0,        0, 0x180u, 36,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  80, MORU_ACT_BREATH,      0, 0x0206u, 0,      0,        0, 0x180u, 36,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  81, MORU_ACT_BREATH,      0, 0x0206u, 0,      0,        0, 0x1B0u, 44,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  86, MORU_ACT_BREATH,      0, 0x0206u, 0,      0,        0, 0x1B0u, 44,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  88, MORU_ACT_BREATH,      0, 0x0232u, 0,      0,        0, 0x190u, 48,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  91, MORU_ACT_BREATH,      0, 0x0206u, 0,      0,        0, 0x180u, 36,   0,   0,   0,   0,   0,   0,   0,   0},

    /* ---- Residual Shagaru G-rank/counter slots mapped to Morudomunto Wing-Mouth Slams ---- */
    {7,  89, MORU_ACT_SINGLE,      1, 0x023Cu, 0,      0,        0, 0x180u, 50,  68,  69, 140,  70,   0,   0,   0, 156},
    {7,  90, MORU_ACT_SINGLE,      1, 0x023Du, 0,      0,        0, 0x180u, 50,  71,  72, 140,  73,   0,   0,   0, 156},
    {7,  93, MORU_ACT_SINGLE,      1, 0x023Eu, 0,      0,        0, 0x180u, 50,  74,  75,   0,   0,   0,   0,   0,  94},

    /* ---- 3-Part Right Wing-Mouth Backjump Takeoff -> Swooping Dive: B2[66 -> 67(single-pass) -> 68] (Bleed + Spikes) ---- */
    {7, 120, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u,  0, 0x180u, 90,  84,  85,   0,  86,  87,  98,  97, 215},
    {7, 121, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u, 19, 0x180u, 90,  84,  85,   0,  86,  87,  98,  97, 215},
    {7, 122, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u, 19, 0x1B0u,110,  84,  85,   0,  86,  87,  98,  97, 215},
    {7, 165, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u,  0, 0x2A0u,135,  84,  85,   0,  86,  87,  98,  97, 215},
    {7, 166, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u, 19, 0x2A0u,135,  84,  85,   0,  86,  87,  98,  97, 215},
    {7, 169, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u,  0, 0x300u,145,  84,  85,   0,  86,  87,  98,  97, 215},
    {7, 170, MORU_ACT_SWOOP_3PART, 1, 0x0242u, 0x0243u, 0x0244u, 19, 0x300u,145,  84,  85,   0,  86,  87,  98,  97, 215},

    /* ---- 3-Part Left Wing-Mouth Backjump Takeoff -> Swooping Dive: B2[70 -> 71(single-pass) -> 72] (Bleed + Spikes) ---- */
    {7, 123, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u,  0, 0x180u, 90,  88,  89,   0,  90,  91, 102, 101, 215},
    {7, 124, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u, 19, 0x180u, 90,  88,  89,   0,  90,  91, 102, 101, 215},
    {7, 125, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u, 19, 0x1B0u,110,  88,  89,   0,  90,  91, 102, 101, 215},
    {7, 167, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u,  0, 0x2A0u,135,  88,  89,   0,  90,  91, 102, 101, 215},
    {7, 168, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u, 19, 0x2A0u,135,  88,  89,   0,  90,  91, 102, 101, 215},
    {7, 171, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u,  0, 0x300u,145,  88,  89,   0,  90,  91, 102, 101, 215},
    {7, 172, MORU_ACT_SWOOP_3PART, 1, 0x0246u, 0x0247u, 0x0248u, 19, 0x300u,145,  88,  89,   0,  90,  91, 102, 101, 215},

    /* ---- 3-Part Backjump Takeoff -> Swooping Body Crash: B2[74 -> 75(single-pass) -> 76] ---- */
    {7,  35, MORU_ACT_SWOOP_3PART, 1, 0x024Au, 0x024Bu, 0x024Cu,  0, 0x1A0u, 95,  92,   0,   0,  94,   0, 131,   0, 160},
    {7, 126, MORU_ACT_SWOOP_3PART, 1, 0x024Au, 0x024Bu, 0x024Cu,  0, 0x1A0u, 95,  92,   0,   0,  94,   0, 131,   0, 160},
    {7, 130, MORU_ACT_SWOOP_3PART, 1, 0x024Au, 0x024Bu, 0x024Cu, 19, 0x1A0u, 95,  92,   0,   0,  94,   0, 131,   0, 160},
    {7, 134, MORU_ACT_SWOOP_3PART, 1, 0x024Au, 0x024Bu, 0x024Cu, 19, 0x1E0u,110,  92,   0,   0,  94,   0, 131,   0, 160},

    /* ---- Canonical 2-Part Ground-Crouch -> 3-Flap Sky Climb -> 34m Sky-Crushing Wing-Mouth Dive: B2[77->78] & B2[79->80] ----
     *      Raw MHXR em152_2.lmt proves B2[77/79]@f0 starts in grounded standing pose (-0.54, 0.84) at 0 u/f, crouches onto
     *      the ground at f32 (-200.9), and flaps 3 times straight up to 1105.6 / 1110.94 -> B2[78/80] 34m dive!
     *      Removing the horizontal B2[66/70] (+95 u/f) prefix eliminates 100% of mid-air sudden stops & pose snaps! */
    {7, 137, MORU_ACT_SKY_DIVE_3PART, 1, 0x024Du, 0, 0x024Eu, 0, 0x220u,110,   0,   0,   0,   0,   0, 107, 102,  96},
    {7, 139, MORU_ACT_SKY_DIVE_3PART, 1, 0x024Fu, 0, 0x0250u, 0, 0x220u,110,   0,   0,   0,   0,   0, 105,  98,  96},
    {7, 162, MORU_ACT_SKY_DIVE_3PART, 1, 0x024Du, 0, 0x024Eu, 0, 0x1F0u, 95,   0,   0,   0,   0,   0, 107, 102,  96},
    {7, 163, MORU_ACT_SKY_DIVE_3PART, 1, 0x024Fu, 0, 0x0250u, 0, 0x1F0u, 95,   0,   0,   0,   0,   0, 105,  98,  96},
    {7, 154, MORU_ACT_SKY_DIVE_3PART, 1, 0x024Du, 0, 0x024Eu, 0, 0x1E0u, 90,   0,   0,   0,   0,   0, 107, 102,  96},
    {7, 155, MORU_ACT_SKY_DIVE_3PART, 1, 0x024Fu, 0, 0x0250u, 0, 0x1E0u, 90,   0,   0,   0,   0,   0, 105,  98,  96},

    /* ---- Heavy Wing-Mouth Devour Slams, Behind-Tail Slam & Black-Fluid Backstep (Bleed + Delayed Black Spikes) ---- */
    {7, 146, MORU_ACT_SINGLE,      1, 0x023Cu, 0,      0,        0, 0x180u, 50,  68,  69, 140,  70,   0,   0,   0, 156},
    {7, 147, MORU_ACT_SINGLE,      1, 0x023Du, 0,      0,        0, 0x180u, 50,  71,  72, 140,  73,   0,   0,   0, 156},
    {7, 141, MORU_ACT_SINGLE,      1, 0x023Eu, 0,      0,        0, 0x180u, 50,  74,  75,   0,   0,   0,   0,   0,  94},
    {7, 142, MORU_ACT_SINGLE,      1, 0x023Eu, 0,      0,        0, 0x180u, 50,  74,  75,   0,   0,   0,   0,   0,  94},
    {7, 160, MORU_ACT_SINGLE,      1, 0x023Eu, 0,      0,        0, 0x180u, 50,  74,  75,   0,   0,   0,   0,   0,  94},
    {7, 150, MORU_ACT_SINGLE,      1, 0x023Fu, 0,      0,        0, 0x1A0u, 55,  76,  77, 165,  78,   0,   0,   0, 172},
    {7, 151, MORU_ACT_SINGLE,      1, 0x0240u, 0,      0,        0, 0x1A0u, 55,  79,  80, 165,  81,   0,   0,   0, 172},
    {7, 148, MORU_ACT_SINGLE,      1, 0x0241u, 0,      0,        0, 0x1A0u, 55,  82,  83,   0,   0,   0,   0,   0, 112},
    {7, 149, MORU_ACT_SINGLE,      1, 0x0241u, 0,      0,        0, 0x1A0u, 55,  82,  83,   0,   0,   0,   0,   0, 112},
    /* 7:143 (behind-hunter double tail whip/slam in s11/s61): B2[20] (0x0214, 325f) covers f16..36 (50), f110..135 (95), and f140..186 (51)! */
    {7, 143, MORU_ACT_SINGLE,      0, 0x0214u, 0,      0,        0, 0x160u, 45,  50,  95, 136,  51,   0,   0,   0, 115},
    {7, 159, MORU_ACT_SINGLE,      1, 0x0261u, 0,      0,        0, 0x1A0u, 55,  99, 135,   0,   0,   0,   0,   0,  68},
    {7,  38, MORU_ACT_SINGLE,      1, 0x0261u, 0,      0,        0, 0x1A0u, 55,  99, 135,   0,   0,   0,   0,   0,  68},

    /* ---- Signature Wing-Mouth Boxing Jab / Hook / Uppercut Combos (B2[86..94]) ---- */
    {7, 173, MORU_ACT_SINGLE,      1, 0x0256u, 0,      0,        0, 0x1E0u, 48, 111, 112,   0,   0,   0,   0,   0,  78},
    {7, 174, MORU_ACT_SINGLE,      1, 0x0257u, 0,      0,        0, 0x1E0u, 48, 113, 114,   0,   0,   0,   0,   0,  78},
    {7, 175, MORU_ACT_SINGLE,      1, 0x0258u, 0,      0,        0, 0x200u, 48, 115, 116,   0,   0,   0,   0,   0,  78},
    {7, 176, MORU_ACT_SINGLE,      1, 0x0259u, 0,      0,        0, 0x200u, 48, 117, 118,   0,   0,   0,   0,   0,  78},
    {7, 177, MORU_ACT_SINGLE,      1, 0x025Au, 0,      0,        0, 0x200u, 48, 119, 120,   0,   0,   0,   0,   0,  78},
    {7, 178, MORU_ACT_SINGLE,      1, 0x025Bu, 0,      0,        0, 0x200u, 48, 121, 122,   0,   0,   0,   0,   0,  78},
    {7, 179, MORU_ACT_SINGLE,      1, 0x025Du, 0,      0,        0, 0x220u, 55, 125, 126,   0,   0,   0,   0,   0,  78},
    {7, 180, MORU_ACT_SINGLE,      1, 0x025Eu, 0,      0,        0, 0x220u, 55, 127, 128,   0,   0,   0,   0,   0,  82},

    /* ---- Signature Ultimate 7:158: Standing Chest-Claw Black Spike Rain (B2[84], 756f) ---- */
    {7, 158, MORU_ACT_ULTIMATE,    1, 0x0254u, 0,      0,        0, 0x140u, 40, 131,   0, 178, 130, 132, 133,   0,   0},

    /* ---- Flash-Bomb (T8/S0) & Secondary Table (T5/S1) Slots Mapped to Morudomunto Attacks (zero Shagaru fallback) ---- */
    {7,   1, MORU_ACT_SINGLE,      1, 0x023Eu, 0,      0,        0, 0x100u, 25,  74,  75,   0,   0,   0,   0,   0,  94},
    {7,   7, MORU_ACT_SINGLE,      0, 0x0214u, 0,      0,        0, 0x100u, 25,  50,  95, 136,  51,   0,   0,   0, 115},
    {7,  17, MORU_ACT_SINGLE,      1, 0x023Cu, 0,      0,        0, 0x120u, 30,  68,  69, 140,  70,   0,   0,   0, 156},
    {7,  19, MORU_ACT_SINGLE,      1, 0x023Du, 0,      0,        0, 0x120u, 30,  71,  72, 140,  73,   0,   0,   0, 156},
    {7,  20, MORU_ACT_SINGLE,      1, 0x0241u, 0,      0,        0, 0x120u, 30,  82,  83,   0,   0,   0,   0,   0, 112},
    {7,  25, MORU_ACT_SINGLE,      1, 0x0256u, 0,      0,        0, 0x120u, 30, 111, 112,   0,   0,   0,   0,   0,  78},
    {7,  26, MORU_ACT_SINGLE,      1, 0x0257u, 0,      0,        0, 0x120u, 30, 113, 114,   0,   0,   0,   0,   0,  78},
    {7,  27, MORU_ACT_SINGLE,      1, 0x0258u, 0,      0,        0, 0x120u, 30, 115, 116,   0,   0,   0,   0,   0,  78},
    {7,  28, MORU_ACT_SINGLE,      1, 0x0259u, 0,      0,        0, 0x120u, 30, 117, 118,   0,   0,   0,   0,   0,  78},
    {7,  36, MORU_ACT_SINGLE,      1, 0x023Eu, 0,      0,        0, 0x120u, 30,  74,  75,   0,   0,   0,   0,   0,  94},
    {7,  37, MORU_ACT_SINGLE,      1, 0x0241u, 0,      0,        0, 0x120u, 30,  82,  83,   0,   0,   0,   0,   0, 112},
    {7,  39, MORU_ACT_SINGLE,      1, 0x025Au, 0,      0,        0, 0x120u, 30, 119, 120,   0,   0,   0,   0,   0,  78},
    {7,  40, MORU_ACT_SINGLE,      1, 0x025Bu, 0,      0,        0, 0x120u, 30, 121, 122,   0,   0,   0,   0,   0,  78},
    {7,  41, MORU_ACT_SINGLE,      1, 0x0261u, 0,      0,        0, 0x140u, 35,  99, 135,   0,   0,   0,   0,   0,  68},
    {7,  49, MORU_ACT_BREATH,      0, 0x0204u, 0,      0,        0, 0x140u, 30,   0,   0,   0,   0,   0,   0,   0,   0},
    {7,  51, MORU_ACT_SINGLE,      1, 0x023Fu, 0,      0,        0, 0x140u, 35,  76,  77, 165,  78,   0,   0,   0, 172},
    {7,  56, MORU_ACT_BREATH,      0, 0x0206u, 0,      0,        0, 0x140u, 30,   0,   0,   0,   0,   0,   0,   0,   0},
};

enum { MORU_ACTION_SPEC_COUNT = sizeof(kMoruActionSpecs) / sizeof(kMoruActionSpecs[0]) };

static inline const MoruActionSpec *moru_find_action_spec(uint8_t cat, uint8_t act) {
    for (unsigned i = 0; i < MORU_ACTION_SPEC_COUNT; i++) {
        if (kMoruActionSpecs[i].cat == cat && kMoruActionSpecs[i].act == act) {
            return &kMoruActionSpecs[i];
        }
    }
    return NULL;
}

static inline bool moru_is_wing_mouth_action(uint8_t cat, uint8_t act) {
    const MoruActionSpec *sp = moru_find_action_spec(cat, act);
    return sp != NULL && sp->mouth_open == 1u;
}
