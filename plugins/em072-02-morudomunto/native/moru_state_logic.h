/* moru_state_logic.h: Pure, deterministic Morudomunto (em152) state-to-model, transition & glow rules.
 *
 * Verified against MHXR em152 source assets:
 *   - em152.mod: 42 meshes across groups 0..5, 10..21 (18..21 = per-part glow shells), 100..105 (wing arms/mouths)
 *   - em152.mrl: Mat[11] (mtype 60, body/limb glow, 9 anims) & Mat[12] (mtype 61, chest/neck glow, 8 anims)
 *     including authored one-shot transitions:
 *       * normal_to_ikari (80f), ikari_to_normal (120f), normal_to_sp (60f), ikari_to_sp (100f), sp_to_normal (80f)
 *   - em_baseData00.ebd mBuiBreakData: 4 breakable parts (Head=0, RightForeclaw=3, LeftForeclaw=4, Tail=6/sever)
 *   - em_status00.ems mIkariData: mVitalRate=0.5 (50% HP threshold for Stage-2 Crimson-Red Liberation Glow)
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum {
    MORU_PHASE_NORMAL = 0u,  /* Closed wing-arms, golden-orange eyes, vein glow OFF */
    MORU_PHASE_BLUE   = 1u,  /* Enraged (>50% HP, 1st rage): open blood-red wing-mouths, red eyes, icy-blue breathing glow */
    MORU_PHASE_RED    = 2u,  /* Deep Enrage / Liberation (<=50% HP or 2nd+ rage): open wing-mouths, red eyes, crimson-red glow */

    MORU_AURA_OFF        = 0u, /* Sleep / Death: persistent lightning-mist OFF */
    MORU_AURA_BLACK_BLUE = 1u, /* Normal & Stage-1: persistent Black-Indigo Mist + Electric Blue Lightning (em152_090 + em152_080) */
    MORU_AURA_CRIMSON    = 2u, /* Stage-2 Liberation: persistent Dark-Red Mist + Crimson-Red Lightning (em152_100 + em152_080) */

    MORU_TRANS_NONE           = 0u,
    MORU_TRANS_NORMAL_TO_BLUE = 1u, /* 80f: Mat[11]=1, Mat[12]=1, Mat[62]=1 */
    MORU_TRANS_BLUE_TO_NORMAL = 2u, /* 120f: Mat[11]=3, Mat[12]=3, Mat[62]=3 (glow shells stay visible until 0) */
    MORU_TRANS_NORMAL_TO_RED  = 3u, /* 60f: Mat[11]=4, Mat[12]=5, Mat[62]=4 */
    MORU_TRANS_BLUE_TO_RED    = 4u, /* 100f: Mat[11]=5, Mat[12]=5, Mat[62]=4 */
    MORU_TRANS_RED_TO_NORMAL  = 5u, /* 80f: Mat[11]=8, Mat[12]=7, Mat[62]=6 (glow shells stay visible until 0) */
};

typedef struct MoruActorInputs {
    float dt;               /* Frame delta (defaults to 1.0f if <= 0) */
    bool step_timers;       /* True ONLY on once-per-frame slot 119 tick; false on visual sync */
    bool enraged;           /* *(u8 *)(rec + 0x518) == 1 (0x08172c uEnemy::isAngry) */
    bool dead_or_sleep;     /* *(u8 *)(rec + 0x5d02) != 0 || cat == 11 || cat == 14 || (cat == 4 && act == 2) */
    bool wing_attack;       /* Active wing-mouth attack animation / action */
    bool breath_attack;     /* Active breath attack action (triggers Mat[12] "breath" anim 4 in Stage 1) */
    bool in_stage1_roar;    /* Currently executing 7:144 (B2[81]) Stage-1 Transformation Roar */
    bool in_stage2_roar;    /* Currently executing 7:181 (B2[82]) Stage-2 Liberation Roar */
    float action_frame;     /* Current motion frame on actor + 0x500 */
    bool head_broken;       /* part_cnt[0] >= 1 */
    bool rclaw_broken;      /* part_cnt[3] >= 1 */
    bool lclaw_broken;      /* part_cnt[4] >= 1 */
    bool tail_broken;       /* (sever_mask & 1) || part_cnt[6] >= 1 */
    int32_t cur_hp;         /* *(s32 *)(rec + 0x370) */
} MoruActorInputs;

typedef struct MoruRuntimeState {
    uint32_t actor;
    int32_t init_hp;
    uint32_t enrage_count;
    bool prev_enraged;
    bool pending_stage2_roar; /* True when HP <= 50% crossed in Stage 1; waits for 7:181 roar instead of mid-swing pop */
    uint8_t phase;            /* MORU_PHASE_NORMAL / BLUE / RED */
    uint8_t aura_mode;        /* MORU_AURA_OFF / BLACK_BLUE / CRIMSON */
    uint8_t trans_kind;       /* MORU_TRANS_* */
    float trans_frames_left;  /* Remaining frames of active MRL one-shot transition animation */
    uint32_t vis[4];          /* 128-bit group_visible bitmask written to actor + 0x110 */
    uint16_t mat60_anim;      /* Target anim index on Mat[11] (mtype 60: full body/crown/claw/tail glow veins) */
    uint16_t mat61_anim;      /* Target anim index on Mat[12] (mtype 61: chest/neck glow veins) */
    uint16_t mat62_anim;      /* Target anim index on Mat[5]/Mat[7] (mtype 62/63: wing-mouth inner glow) */
} MoruRuntimeState;

static inline void moru_set_group_bit(uint32_t vis[4], unsigned grp) {
    if (grp < 128u) {
        vis[grp >> 5] |= (1u << (grp & 31u));
    }
}

static inline void moru_state_reset(MoruRuntimeState *st, uint32_t actor, int32_t cur_hp) {
    memset(st, 0, sizeof(*st));
    st->actor = actor;
    st->init_hp = (cur_hp > 0) ? cur_hp : 1;
}

static inline void moru_start_transition(MoruRuntimeState *st, uint8_t kind, float frames) {
    st->trans_kind = kind;
    st->trans_frames_left = frames;
}

static inline void moru_state_step(MoruRuntimeState *st, uint32_t actor, const MoruActorInputs *in) {
    if (st->actor != actor || st->init_hp <= 0) {
        moru_state_reset(st, actor, in->cur_hp);
    } else if (in->cur_hp > st->init_hp) {
        st->init_hp = in->cur_hp;
    }

    if (in->step_timers && st->trans_frames_left > 0.0f) {
        float dt = (in->dt > 0.0f && in->dt <= 4.0f) ? in->dt : 1.0f;
        st->trans_frames_left -= dt;
        if (st->trans_frames_left <= 0.0f) {
            st->trans_frames_left = 0.0f;
            st->trans_kind = MORU_TRANS_NONE;
        }
    }

    if (in->enraged && !st->prev_enraged) {
        st->enrage_count += 1u;
    }
    st->prev_enraged = in->enraged;

    uint8_t prev_phase = st->phase;

    /* 1. Determine phase & start authored MRL one-shot transitions on phase edges */
    if (in->dead_or_sleep || in->cur_hp <= 0) {
        st->phase = MORU_PHASE_NORMAL;
        st->pending_stage2_roar = false;
        st->trans_kind = MORU_TRANS_NONE;
        st->trans_frames_left = 0.0f;
    } else if (!in->enraged) {
        st->pending_stage2_roar = false;
        st->phase = MORU_PHASE_NORMAL;
        if (prev_phase == MORU_PHASE_BLUE) {
            moru_start_transition(st, MORU_TRANS_BLUE_TO_NORMAL, 120.0f);
        } else if (prev_phase == MORU_PHASE_RED) {
            moru_start_transition(st, MORU_TRANS_RED_TO_NORMAL, 80.0f);
        }
    } else {
        bool low_hp = (in->cur_hp > 0) && ((int64_t)in->cur_hp * 2 <= (int64_t)st->init_hp);
        bool want_red = low_hp || (st->enrage_count >= 2u);

        if (prev_phase == MORU_PHASE_NORMAL) {
            st->pending_stage2_roar = false;
            if (want_red) {
                st->phase = MORU_PHASE_RED;
                moru_start_transition(st, MORU_TRANS_NORMAL_TO_RED, 60.0f);
            } else {
                st->phase = MORU_PHASE_BLUE;
                moru_start_transition(st, MORU_TRANS_NORMAL_TO_BLUE, 80.0f);
            }
        } else if (prev_phase == MORU_PHASE_BLUE && want_red) {
            /* Do NOT pop from Blue -> Crimson mid-swing when HP crosses 50%!
             * Queue 7:181 (B2[82] Stage-2 Liberation Roar) and advance on 7:181 entry.
             */
            if (in->in_stage2_roar) {
                st->pending_stage2_roar = false;
                st->phase = MORU_PHASE_RED;
                moru_start_transition(st, MORU_TRANS_BLUE_TO_RED, 100.0f);
            } else {
                st->pending_stage2_roar = true;
                st->phase = MORU_PHASE_BLUE;
            }
        }
    }

    /* 2. Select MRL animation indices (one-shot fade transition first, then steady loop) */
    if (st->trans_kind == MORU_TRANS_NORMAL_TO_BLUE && st->trans_frames_left > 0.0f) {
        st->mat60_anim = 1u; /* normal_to_ikari (80f: 0 -> 0.6) */
        st->mat61_anim = 1u; /* normal_to_ikari (80f: 0 -> 0.6) */
        st->mat62_anim = 1u; /* normal_to_ikari (80f: 0 -> 0.85) */
    } else if (st->trans_kind == MORU_TRANS_BLUE_TO_NORMAL && st->trans_frames_left > 0.0f) {
        st->mat60_anim = 3u; /* ikari_to_normal (120f: 0.6 -> 0) */
        st->mat61_anim = 3u; /* ikari_to_normal (120f: 0.6 -> 0) */
        st->mat62_anim = 3u; /* ikari_to_normal (120f: 0.85 -> 0) */
    } else if (st->trans_kind == MORU_TRANS_NORMAL_TO_RED && st->trans_frames_left > 0.0f) {
        st->mat60_anim = 4u; /* normal_to_sp (60f: 0 -> 4.0 crimson) */
        st->mat61_anim = 5u; /* sp_loop smooth crimson */
        st->mat62_anim = 4u; /* ikari_to_sp crimson fade-in */
    } else if (st->trans_kind == MORU_TRANS_BLUE_TO_RED && st->trans_frames_left > 0.0f) {
        st->mat60_anim = 5u; /* ikari_to_sp (100f: blue -> dark @ 24f -> 4.0 crimson @ 100f) */
        st->mat61_anim = 5u; /* sp_loop smooth crimson */
        st->mat62_anim = 4u; /* ikari_to_sp (100f) */
    } else if (st->trans_kind == MORU_TRANS_RED_TO_NORMAL && st->trans_frames_left > 0.0f) {
        st->mat60_anim = 8u; /* sp_to_normal (80f: 4.0 -> 0) */
        st->mat61_anim = 7u; /* sp_to_normal (80f: 1.5 -> 0) */
        st->mat62_anim = 6u; /* sp_to_normal (80f: 2.2 -> 0) */
    } else if (st->phase == MORU_PHASE_RED) {
        st->mat60_anim = 6u; /* sp_loop [4.0, 0.0, 0.0, 1.0] */
        st->mat61_anim = 5u; /* sp_loop smooth HDR crimson [2.4..4.0, 0, 0, 1.0] */
        st->mat62_anim = 5u; /* sp_loop crimson wing-mouth inner glow */
    } else if (st->phase == MORU_PHASE_BLUE) {
        st->mat60_anim = 2u; /* ikari [0.6 -> 1.5 -> 0.6] */
        st->mat61_anim = in->breath_attack ? 4u : 2u; /* steady breathing (2); neck flash (4) ONLY during breath! */
        st->mat62_anim = 2u; /* ikari wing-mouth inner glow */
    } else {
        st->mat60_anim = 0u;
        st->mat61_anim = 0u;
        st->mat62_anim = 0u;
    }

    /* 3. Persistent Lightning-Mist Body Aura (switches to Crimson at f44 roar climax if in Stage-2 roar) */
    if (in->dead_or_sleep || in->cur_hp <= 0) {
        st->aura_mode = MORU_AURA_OFF;
    } else if (st->phase == MORU_PHASE_RED) {
        bool pre_roar_handoff = !in->in_stage2_roar &&
                                ((st->trans_kind == MORU_TRANS_NORMAL_TO_RED && st->trans_frames_left > 56.0f) ||
                                 (st->trans_kind == MORU_TRANS_BLUE_TO_RED && st->trans_frames_left > 96.0f));
        if ((in->in_stage2_roar && in->action_frame < 44.0f) || pre_roar_handoff) {
            st->aura_mode = MORU_AURA_BLACK_BLUE;
        } else {
            st->aura_mode = MORU_AURA_CRIMSON;
        }
    } else {
        st->aura_mode = MORU_AURA_BLACK_BLUE;
    }

    bool cooling_down = (st->phase == MORU_PHASE_NORMAL) &&
                        (st->trans_kind == MORU_TRANS_BLUE_TO_NORMAL || st->trans_kind == MORU_TRANS_RED_TO_NORMAL) &&
                        (st->trans_frames_left > 0.0f);
    bool glow_on = (st->phase != MORU_PHASE_NORMAL) || cooling_down;

    /* During Stage-1 entrance roar 7:144 (B2[81]), keep wing-arms closed for the first 28 frames
     * so the twin Wing-Mouths visibly unfurl as Morudomunto spreads its wings for the roar!
     */
    bool mouths_open = (st->phase != MORU_PHASE_NORMAL) || in->wing_attack;
    if (st->phase == MORU_PHASE_BLUE && in->in_stage1_roar && in->action_frame < 28.0f && !in->wing_attack) {
        mouths_open = false;
    }

    uint32_t v[4] = {0u, 0u, 0u, 0u};

    /* Group 0: Main body, shoulder hair, wing membranes, crown base (always ON) */
    moru_set_group_bit(v, 0u);

    /* Groups 1 & 2: Full-body & chest/neck glow vein shells */
    if (glow_on) {
        moru_set_group_bit(v, 1u);
        moru_set_group_bit(v, 2u);
    }

    /* Groups 3, 4, 5: Eyelid cap (sleep/death) vs Normal golden-orange eyes vs Enraged red eyes */
    if (in->dead_or_sleep) {
        moru_set_group_bit(v, 3u);
    } else if (st->phase != MORU_PHASE_NORMAL) {
        moru_set_group_bit(v, 5u);
    } else {
        moru_set_group_bit(v, 4u);
    }

    /* Crown Horns: intact [10] + glow [18] vs broken stump [11] */
    if (in->head_broken) {
        moru_set_group_bit(v, 11u);
    } else {
        moru_set_group_bit(v, 10u);
        if (glow_on) moru_set_group_bit(v, 18u);
    }

    /* Club Tail Tip: intact [12] + glow [19] vs broken/chipped stump [13] */
    if (in->tail_broken) {
        moru_set_group_bit(v, 13u);
    } else {
        moru_set_group_bit(v, 12u);
        if (glow_on) moru_set_group_bit(v, 19u);
    }

    /* Left Foreclaw: intact [14] + glow [20] vs broken stump [15] */
    if (in->lclaw_broken) {
        moru_set_group_bit(v, 15u);
    } else {
        moru_set_group_bit(v, 14u);
        if (glow_on) moru_set_group_bit(v, 20u);
    }

    /* Right Foreclaw: intact [16] + glow [21] vs broken stump [17] */
    if (in->rclaw_broken) {
        moru_set_group_bit(v, 17u);
    } else {
        moru_set_group_bit(v, 16u);
        if (glow_on) moru_set_group_bit(v, 21u);
    }

    /* Twin Wing-Arms [100, 103] <-> Open Blood-Red Wing-Mouths [101, 104] + Inner Glow [102, 105] */
    if (mouths_open) {
        moru_set_group_bit(v, 101u);
        moru_set_group_bit(v, 104u);
        if (glow_on) {
            moru_set_group_bit(v, 102u);
            moru_set_group_bit(v, 105u);
        }
    } else {
        moru_set_group_bit(v, 100u);
        moru_set_group_bit(v, 103u);
    }

    memcpy(st->vis, v, sizeof(v));
}

/* ---- Liquid Black-Fluid Pool (Stage-0 Tar Slowdown before 3D Black-Spike Eruption) ----
 * Canonical MHXR behavior: freshly spilled ground Black Fluid acts like heavy viscous tar for 80 frames
 * (matching em072_00_01_sh001 Stage-0 duration), greatly slowing hunter walk/run speed (0.35x) when stepped in,
 * while evade rolls / sidesteps / panic dives (PL_ACTION 5, 6, 7, 8, 28) escape at 1.0x full speed!
 */
enum {
    MORU_MAX_TAR_POOLS = 48u,
};

#define MORU_TAR_POOL_STAGE0_FRAMES 75.0f
#define MORU_TAR_POOL_RADIUS        240.0f
#define MORU_TAR_DRAG_FACTOR        0.25f

typedef struct MoruTarPool {
    bool active;
    uint8_t area;
    float x;
    float y;
    float z;
    float frames_left;
} MoruTarPool;

typedef struct MoruHunterTarTrack {
    uint32_t player;
    uint8_t area;
    bool valid;
    float prev_x;
    float prev_z;
} MoruHunterTarTrack;

typedef struct MoruTarPoolTable {
    uint32_t next_slot;
    MoruTarPool pools[MORU_MAX_TAR_POOLS];
    MoruHunterTarTrack hunters[4];
} MoruTarPoolTable;

static inline void moru_tar_pools_clear(MoruTarPoolTable *tab) {
    memset(tab, 0, sizeof(*tab));
}

static inline void moru_tar_pools_spawn(MoruTarPoolTable *tab, uint8_t area, float x, float y, float z, float frames) {
    if (!tab || frames <= 0.0f) return;
    /* Refresh existing pool at the same coordinates (supports per-frame live cShellEm072_01 Stage-0 tracking) */
    for (unsigned i = 0u; i < MORU_MAX_TAR_POOLS; i++) {
        if (!tab->pools[i].active || tab->pools[i].area != area) continue;
        float dx = tab->pools[i].x - x;
        float dz = tab->pools[i].z - z;
        if (dx * dx + dz * dz < 1600.0f) {
            tab->pools[i].x = x;
            tab->pools[i].y = y;
            tab->pools[i].z = z;
            if (frames > tab->pools[i].frames_left) {
                tab->pools[i].frames_left = frames;
            }
            return;
        }
    }
    unsigned idx = tab->next_slot % MORU_MAX_TAR_POOLS;
    for (unsigned i = 0u; i < MORU_MAX_TAR_POOLS; i++) {
        if (!tab->pools[i].active) {
            idx = i;
            break;
        }
    }
    tab->pools[idx].active = true;
    tab->pools[idx].area = area;
    tab->pools[idx].x = x;
    tab->pools[idx].y = y;
    tab->pools[idx].z = z;
    tab->pools[idx].frames_left = frames;
    tab->next_slot = (idx + 1u) % MORU_MAX_TAR_POOLS;
}

static inline void moru_tar_pools_remove_at(MoruTarPoolTable *tab, uint8_t area, float x, float z) {
    if (!tab) return;
    for (unsigned i = 0u; i < MORU_MAX_TAR_POOLS; i++) {
        if (!tab->pools[i].active || tab->pools[i].area != area) continue;
        float dx = tab->pools[i].x - x;
        float dz = tab->pools[i].z - z;
        if (dx * dx + dz * dz < 1600.0f) {
            tab->pools[i].active = false;
            tab->pools[i].frames_left = 0.0f;
        }
    }
}

static inline void moru_tar_pools_tick(MoruTarPoolTable *tab, float dt) {
    if (!tab) return;
    float step = (dt > 0.0f && dt <= 4.0f) ? dt : 1.0f;
    for (unsigned i = 0u; i < MORU_MAX_TAR_POOLS; i++) {
        if (!tab->pools[i].active) continue;
        tab->pools[i].frames_left -= step;
        if (tab->pools[i].frames_left <= 0.0f) {
            tab->pools[i].active = false;
            tab->pools[i].frames_left = 0.0f;
        }
    }
}

static inline bool moru_tar_pools_contains(const MoruTarPoolTable *tab, uint8_t area, float px, float py, float pz) {
    if (!tab) return false;
    const float r2 = MORU_TAR_POOL_RADIUS * MORU_TAR_POOL_RADIUS;
    for (unsigned i = 0u; i < MORU_MAX_TAR_POOLS; i++) {
        const MoruTarPool *p = &tab->pools[i];
        if (!p->active || p->frames_left <= 0.0f || p->area != area) continue;
        float dy = py - p->y;
        if (dy < -240.0f || dy > 240.0f) continue;
        float dx = px - p->x;
        float dz = pz - p->z;
        if (dx * dx + dz * dz <= r2) {
            return true;
        }
    }
    return false;
}

static inline bool moru_is_tar_immune_pl_action(uint16_t pl_act) {
    /* Exact uPlayer FSM evade/dive categories verified from 0x27c804..0x27c818:
     *   read8(read32(pl + 0x13c4u) + 0x4d4u): 4=roll, 5=sidestep, 6=panic dive! */
    return pl_act == 4u || pl_act == 5u || pl_act == 6u;
}

/* Computes dragged hunter XZ position when stepping through an active Stage-0 liquid Black-Fluid pool.
 * Returns true if movement drag was applied and writes dragged (out_x, out_z).
 */
static inline bool moru_apply_tar_drag_step(
    MoruTarPoolTable *tab,
    unsigned slot_idx,
    uint32_t player_id,
    uint8_t area,
    uint16_t pl_act,
    float cur_x,
    float cur_y,
    float cur_z,
    float *out_x,
    float *out_z
) {
    if (!tab || slot_idx >= 4u || player_id == 0u || !out_x || !out_z) return false;
    MoruHunterTarTrack *ht = &tab->hunters[slot_idx];
    *out_x = cur_x;
    *out_z = cur_z;

    if (!ht->valid || ht->player != player_id || ht->area != area) {
        ht->player = player_id;
        ht->area = area;
        ht->valid = true;
        ht->prev_x = cur_x;
        ht->prev_z = cur_z;
        return false;
    }

    float dx = cur_x - ht->prev_x;
    float dz = cur_z - ht->prev_z;
    /* Ignore large teleports/spawns (> 80 units in a single tick) */
    if (dx * dx + dz * dz > 6400.0f || (dx == 0.0f && dz == 0.0f)) {
        ht->prev_x = cur_x;
        ht->prev_z = cur_z;
        return false;
    }

    if (!moru_is_tar_immune_pl_action(pl_act) && moru_tar_pools_contains(tab, area, cur_x, cur_y, cur_z)) {
        *out_x = ht->prev_x + dx * MORU_TAR_DRAG_FACTOR;
        *out_z = ht->prev_z + dz * MORU_TAR_DRAG_FACTOR;
        ht->prev_x = *out_x;
        ht->prev_z = *out_z;
        return true;
    }

    ht->prev_x = cur_x;
    ht->prev_z = cur_z;
    return false;
}
