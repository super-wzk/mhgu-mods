/* MH3U v96 land actions reached by em_cmd00 Group 0 Slots 2, 3 and 4.
 * Playback, frame crossings and displacement use the shared model driver. */
#pragma once

static void jhen_showdown_steer(JhenState *s, uint16_t target, float units) {
    s->s2_yaw_fraction += units;
    int step = (int)s->s2_yaw_fraction;
    s->s2_yaw_fraction -= (float)step;
    int difference = (int16_t)(target - s->yaw_u16);
    if (difference > step) difference = step;
    if (difference < -step) difference = -step;
    s->yaw_u16 = (uint16_t)(s->yaw_u16 + difference);
    s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.f);
}

/* 024A74FC, the enraged variants align with the ship's centerline. */
static void jhen_showdown_align_ship(JhenState *s, float source_ticks) {
    jhen_showdown_steer(s, 0x4000u, 4.f * source_ticks);
    float dz = 49.f - s->pos[2];
    float step = 0.1f * source_ticks;
    s->pos[2] += fmaxf(-step, fminf(step, dz));
}

static void jhen_showdown_start_walk(JhenState *s) {
    float dx = s->emc.target_pos[0] - s->pos[0];
    float dz = s->emc.target_pos[2] - s->pos[2];
    s->s2_walk_remaining = hypotf(dx, dz);
    /* 024A7B0C/024A80E8 use clip20 (2/0, 2/2, 2/5), 024A8438 uses clip22 (2/3, 2/6).
     * Hallowed Jhen (species 85) runs clip22 rush at 1.3f (DAT_10042574). */
    bool fast_walk = (s->action_id == 3u || s->action_id == 6u);
    uint16_t clip = fast_walk ? JHEN_CLIP_S2_WALK_B : JHEN_CLIP_S2_WALK_A;
    float rate = (s->is_hallowed && fast_walk) ? 1.3f : 1.0f;
    jhen_set_clip_ex(s, clip, 100, rate, true);
}

/* Frame gates from 024A7B0C and 024A8438, including per-slot cancellation. */
static void jhen_showdown_walk_hits(JhenState *s, float previous) {
    typedef struct { uint16_t frame; uint8_t slot; int8_t row; } WalkHit;
    static const WalkHit clip20[] = {
        {70,0,15}, {112,1,13}, {170,1,-1}, {178,0,-1}, {600,0,14},
        {668,1,12}, {780,0,-1}, {804,1,-1}, {1210,0,15}, {1316,1,13},
    };
    static const WalkHit clip22[] = {
        {70,0,19}, {98,1,17}, {172,0,-1}, {172,1,-1}, {590,0,18},
        {680,1,16}, {780,0,-1}, {806,1,-1}, {1200,0,19}, {1310,1,17},
    };
    const WalkHit *events = s->current_clip == JHEN_CLIP_S2_WALK_B ? clip22 : clip20;
    for (unsigned i = 0; i < sizeof(clip20) / sizeof(clip20[0]); ++i) {
        if (!jhen_passed_frame(previous, s->anim_frame, (float)events[i].frame)) continue;
        unsigned slot = events[i].slot;
        if (events[i].row < 0) jhen_clear_attack_slot(s, slot);
        else jhen_request_attack_ex(s, slot, (uint8_t)events[i].row, 3u);
    }
}

static bool jhen_showdown_walk(JhenState *s, float dt) {
    float previous = s->anim_frame;
    float x = s->pos[0], z = s->pos[2], y = s->pos[1];
    uint16_t target = jhen_yaw_toward_xz(x, z, s->emc.target_pos[0], s->emc.target_pos[2], s->yaw_u16);
    /* 025BBA04 -> 025AF794(yaw, 1), half an angle unit per 60 Hz frame. */
    jhen_showdown_steer(s, target, dt * 30.f);
    jhen_advance_clip_and_root(s, dt, true);
    s->pos[1] = y;
    jhen_showdown_walk_hits(s, previous);
    s->s2_walk_remaining -= (s->pos[0] - x) * sinf(s->yaw) + (s->pos[2] - z) * cosf(s->yaw);
    /* 2/0 walks until the remaining projected distance is exhausted.
     * Near-ship 2/2 and 2/3 complete at clip end; Hallowed 2/5 and 2/6 run 2 cycles. */
    if (s->s2_walk_remaining <= 0.f) return true;
    if (s->action_id != 0u && s->clip_ended) {
        if ((s->action_id == 5u || s->action_id == 6u) && s->s2_subphase == 0u) {
            s->s2_subphase = 1u;
            bool fast_walk = (s->action_id == 6u);
            jhen_set_clip_ex(s, fast_walk ? JHEN_CLIP_S2_WALK_B : JHEN_CLIP_S2_WALK_A,
                             100, (s->is_hallowed && fast_walk) ? 1.3f : 1.0f, true);
            return false;
        }
        return true;
    }
    return false;
}

static void jhen_showdown_rock(JhenState *s, float x, float z, float radius, uint16_t seed, unsigned variant) {
    float local[3] = {x, 0.f, z};
    float target[3];
    jhen_rotate_root_delta_yaw(local, s->yaw_u16, target);
    for (unsigned i = 0; i < 3; i++) target[i] += s->pos[i];
    /* 025A2B24 case0 scatters the landing point using the action seed. */
    jhen_scatter_rock_target(target, radius, seed);
    jhen_emit_shell_target(s, JHEN_SHELL_014_ROCK, variant, target);
}

static void jhen_showdown_tusk_rocks(JhenState *s) {
    uint16_t seed = s->s2_rock_seed;
    /* The first kind-1 rock resolves the source's bone tests after FK. */
    jhen_showdown_rock(s, 0.f, 6000.f, 2000.f, seed, 2u);
    jhen_showdown_rock(s, 2000.f, 4000.f, 1500.f, (uint16_t)((seed + 0x157e7u) >> 4), 1u);
    jhen_showdown_rock(s, -2000.f, 4000.f, 1500.f, (uint16_t)((seed + 0x27eadu) >> 5), 1u);
}

static void jhen_showdown_start_action(JhenState *s) {
    s->s2_subphase = 0u;
    s->s2_yaw_fraction = 0.f;
    s->s2_rock_seed = jhen_rock_seed(s);
    uint8_t id = s->action_id;
    switch (s->action_cat) {
    case 0: /* 025BFE7C maps 0/255 to land idle. */
        jhen_set_clip_ex(s, JHEN_CLIP_SHOWDOWN_ENTRY, 30, 1.f, false);
        break;
    case 1: /* 024A7AB8 */
        if (id <= 2u) jhen_set_clip_ex(s, id == 0u ? 21u : JHEN_CLIP_S2_TURN_LONG, 30, 1.f, id != 0u);
        else if (id == 3u) {
            s->emc_action_timer = 150.f;
            jhen_set_clip_ex(s, JHEN_CLIP_SHOWDOWN_ENTRY, 30, 1.f, false);
        } else {
            jhen_set_clip_ex(s, id == 4u ? 26u : 27u, 20, 1.f, true);
            if (id == 4u) {
                jhen_request_attack(s, 0u, 20u);
                jhen_request_attack(s, 1u, 21u);
            }
        }
        break;
    case 2: /* 024A88F0 */
        if (id == 4u) {
            jhen_set_clip_ex(s, 26u, 20, 1.f, true);
            jhen_request_attack(s, 0u, 20u);
            jhen_request_attack(s, 1u, 21u);
        } else {
            jhen_showdown_start_walk(s);
        }
        break;
    case 7: /* 024AE554 */
        switch (id) {
        case 2: case 12:
            jhen_set_clip_ex(s, JHEN_CLIP_MOUTH_ROAR_WAVE, 30, 1.f, true);
            jhen_request_attack_ex(s, 0u, 33u, 8u);
            break;
        case 3:
            jhen_set_clip_ex(s, JHEN_CLIP_S2_ROCK_VOLLEY, 30, 1.f, true);
            jhen_request_attack(s, 0u, 23u);
            jhen_request_attack(s, 1u, 31u);
            break;
        case 9: case 13:
            jhen_set_clip_ex(s, JHEN_CLIP_S2_BELLY_CRUSH, 30, 1.f, true);
            jhen_request_attack_ex(s, 0u, 10u, 8u);
            jhen_request_attack_ex(s, 1u, 22u, 24u);
            break;
        case 10: case 14:
            jhen_set_clip_ex(s, JHEN_CLIP_S2_TUSK_SWEEP, 30, 1.f, true);
            jhen_request_attack(s, 0u, 27u);
            jhen_request_attack_ex(s, 1u, 35u, 8u);
            break;
        case 19: {
            /* JP96 024AD620 requests 200/0. Its initial neck keys match
             * idle 13, but 23 ends in the other stance. GU coalesces the
             * pending land return with this request. Carry that return's
             * blend (024A72E8 / 024A74AC) into the new pose without ever
             * submitting an intermediate idle or delaying frame zero. */
            bool neutral = s->current_clip == JHEN_CLIP_SHOWDOWN_ENTRY ||
                           s->current_clip == JHEN_CLIP_S2_SAND_BREATH;
            jhen_set_clip_ex(s, JHEN_CLIP_S2_SAND_BREATH, neutral ? 0 : 30, 1.f, true);
            break;
        }
        }
        break;
    }
}

static void jhen_showdown_attack(JhenState *s, float dt) {
    float previous = s->anim_frame;
    float source_ticks = dt * 30.f;
    uint8_t id = s->action_id;
    if (id == 13u || id == 14u) jhen_showdown_align_ship(s, source_ticks);
    float y = s->pos[1];
    jhen_advance_clip_and_root(s, dt, id != 12u && id != 13u);
    s->pos[1] = y;
    float frame = s->anim_frame;
    /* JP96 G rank: 024AB62C / 024ACDA4 / 024AD0CC / 024ADB44. */
    switch (id) {
    case 2: case 12:
        if (jhen_passed_frame(previous, frame, 200.f)) {
            jhen_request_attack_ex(s, 0u, 2u, 24u);
            jhen_request_attack_ex(s, 1u, 30u, 24u);
        }
        if (jhen_passed_frame(previous, frame, 250.f) && s->pos[0] > 5000.f)
            jhen_damage_ship(s, 50);
        if (jhen_passed_frame(previous, frame, 266.f)) jhen_request_attack_ex(s, 1u, 34u, 16u);
        break;
    case 3: /* 024AE554: three shell calls at distinct targets. */
        if (jhen_passed_frame(previous, frame, 516.f)) jhen_showdown_rock(s, 0.f, 4000.f, 0.f, 0u, 0u);
        if (jhen_passed_frame(previous, frame, 518.f))
            jhen_showdown_rock(s, 0.f, 8000.f, 1000.f, (uint16_t)((s->s2_rock_seed + 0x27eadu) >> 5), 0u);
        if (jhen_passed_frame(previous, frame, 520.f)) {
            float rock_target[3] = { 9642.f, 0.f, 0.f };
            jhen_scatter_rock_target(rock_target, 1000.f, s->s2_rock_seed);
            jhen_emit_shell_target(s, JHEN_SHELL_014_ROCK, 0u, rock_target);
        }
        if (jhen_passed_frame(previous, frame, 700.f)) jhen_request_attack(s, 0u, 24u);
        break;
    case 9: case 13:
        if (jhen_passed_frame(previous, frame, 650.f)) jhen_request_attack_ex(s, 0u, 11u, 16u);
        if (jhen_passed_frame(previous, frame, 680.f)) {
            const float offset[3] = {0.f, -840.f, -480.f};
            jhen_emit_shell_target(s, JHEN_SHELL_003_WAVE, 9u, offset);
            if (s->pos[0] > 5200.f) jhen_damage_ship(s, 100);
        }
        break;
    case 10: case 14:
        if (jhen_passed_frame(previous, frame, 290.f)) jhen_request_attack_ex(s, 1u, 28u, 16u);
        if (jhen_passed_frame(previous, frame, 326.f)) {
            const float offset[3] = {0.f, -800.f, 400.f};
            jhen_emit_shell_target(s, JHEN_SHELL_003_WAVE, 9u, offset);
            if (s->pos[0] > 5380.f) jhen_damage_ship(s, 50);
        }
        if (jhen_passed_frame(previous, frame, 330.f)) jhen_showdown_tusk_rocks(s);
        break;
    case 19:
        if (jhen_passed_frame(previous, frame, 1620.f)) {
            jhen_clear_attacks(s);
            jhen_request_attack(s, 0u, 41u);
        }
        if (jhen_passed_frame(previous, frame, 1630.f)) {
            jhen_emit_shell(s, JHEN_SHELL_051_SAND, 2u);
            jhen_damage_ship(s, 100);
        }
        break;
    }
}

static void jhen_showdown_select(JhenState *s) {
    if (s->quick_breath) {
        /* Only replace selection. The production dispatch, root motion,
         * terminal sample, setter/retry and all attack events stay live.
         * Walk back to the ship between pairs instead of resetting X. */
        if (s->current_clip == JHEN_CLIP_S2_SAND_BREATH &&
            s->pos[0] < jhen_mappos_a2[3][0]) {
            memcpy(s->emc.target_pos, jhen_mappos_a2[3], sizeof(s->emc.target_pos));
            s->action_cat = 2u;
            s->action_id = 2u;
        } else {
            s->action_cat = 7u;
            s->action_id = s->current_clip == JHEN_CLIP_MOUTH_ROAR_WAVE ? 19u : 2u;
        }
        s->emc_action_active = true;
        jhen_showdown_start_action(s);
        return;
    }
    JhenEmcEnv env = {
        .stage_id = 6u, .area = 2u, .species = s->is_hallowed ? 85u : 25u, .quest_rank = 3u,
        .hp_percent = (uint8_t)(s->hp * 100.f / s->max_hp),
        .species_query = jhen_emc_query_cb, .ctx = s,
    };
    memcpy(env.pos, s->pos, sizeof(env.pos));
    memcpy(env.hunter_pos, s->hunter_pos_hint, sizeof(env.hunter_pos));
    JhenEmcAction action = jhen_emc_vm_next(&s->emc, &env);
    if (!action.valid) {
        /* Dispatch a pending return only when EMC has no successor. */
        if (s->action_id == 0u && s->action_cat <= 1u)
            jhen_set_clip_ex(s, s->action_cat ? 21u : JHEN_CLIP_SHOWDOWN_ENTRY, 30, 1.f, false);
        return;
    }
    s->action_cat = action.cat;
    s->action_id = action.cat == 0u && action.id == 255u ? 0u : action.id;
    s->emc_action_active = true;
    jhen_showdown_start_action(s);
}

/* GU publishes end before the sampled channel reaches the terminal pose. */
static bool jhen_showdown_clip_finished(const JhenState *s) {
    JhenClipMeta clip;
    if (!jhen_get_clip_meta(s, s->current_clip, &clip, NULL)) return s->clip_ended;
    return s->clip_ended && (clip.loop_frame >= 0 ||
                             s->anim_frame >= (float)(clip.frames - 1u));
}

static void jhen_showdown_combat_step(JhenState *s, float dt) {
    if (!s->emc_action_active) {
        jhen_showdown_select(s);
        return;
    }

    bool complete;
    if (s->action_cat == 10u) {
        /* 1026D14C: 105, set timer to 450 source ticks, 109 with
         * end condition 4 (timer), then 106 until model completion. */
        jhen_advance_clip_and_root(s, dt, false);
        if (s->current_clip == JHEN_CLIP_BELLY_TOPPLE) {
            s->emc_action_timer -= dt * 30.f;
            if ((int)s->emc_action_timer <= 0)
                jhen_set_clip_ex(s, JHEN_CLIP_TOPPLE_UP, 30, 1.f, true);
            return;
        }
        if (!jhen_showdown_clip_finished(s)) return;
        if (s->current_clip == JHEN_CLIP_TOPPLE_DOWN) {
            s->emc_action_timer = 450.f;
            jhen_set_clip_ex(s, JHEN_CLIP_BELLY_TOPPLE, 10, 1.f, true);
            return;
        }
        s->belly_up_topple = false;
        s->action_cat = s->action_id = 0u;
        s->emc_action_active = false;
        return;
    } else if (s->action_cat == 7u) {
        jhen_showdown_attack(s, dt);
        complete = jhen_showdown_clip_finished(s);
    } else if (s->action_cat == 2u && s->action_id != 4u) {
        complete = jhen_showdown_walk(s, dt);
    } else {
        float previous = s->anim_frame, y = s->pos[1];
        if (s->action_cat == 1u && s->action_id == 1u) jhen_showdown_align_ship(s, dt * 30.f);
        bool root = s->action_cat != 0u && s->action_id != 1u;
        jhen_advance_clip_and_root(s, dt, root);
        s->pos[1] = y;
        complete = jhen_showdown_clip_finished(s);
        if (s->action_cat == 1u && (s->action_id == 1u || s->action_id == 2u)) {
            if (jhen_passed_frame(previous, s->anim_frame, 350.f)) jhen_request_attack_ex(s, 0u, 26u, 5u);
            if (jhen_passed_frame(previous, s->anim_frame, 550.f)) {
                jhen_request_attack(s, 0u, 29u);
                jhen_request_attack(s, 1u, 32u);
            }
        } else if (s->action_cat == 1u && s->action_id == 3u) {
            s->emc_action_timer -= dt * 30.f;
            complete = s->emc_action_timer <= 0.f;
        } else if (s->action_cat == 2u && s->action_id == 4u && !s->s2_subphase && complete) {
            s->s2_subphase = 1u;
            jhen_set_clip_ex(s, 27u, 20, 1.f, true);
            complete = false;
        }
    }
    if (!complete) return;
    /* 024A8438 and 024AB428 return via 024A7410 (1/0). 024A80E8
     * and the rock volley use 025B55F4 (0/0). Both request another
     * EMC decision via 025A3F18. 025A47B0 sets the action bytes and
     * 024B085C handles the change without playing a motion. Do not
     * submit a one-update idle pose before the next dispatch. */
    bool land_return = (s->action_cat == 2u && (s->action_id == 3u || s->action_id == 6u)) ||
                       (s->action_cat == 7u && (s->action_id == 2u || s->action_id == 12u));
    if (s->action_cat == 2u || s->action_cat == 7u) {
        s->action_cat = land_return ? 1u : 0u;
        s->action_id = 0u;
        jhen_clear_attacks(s);
    }
    s->emc_action_active = false;
}
