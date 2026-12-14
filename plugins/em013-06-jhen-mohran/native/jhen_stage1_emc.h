/* jhen_stage1_emc.h: Verbatim MH3U v96 em_cmd00 Stage 1 action dispatcher.
 * Included by jhen_state_logic.h after JhenState, jhen_emc_query, and helpers.
 */
#pragma once

static inline uint32_t jhen_emc_query_cb(void *ctx, uint32_t query_id) {
    return jhen_emc_query((JhenState *)ctx, query_id, false);
}

static inline uint16_t jhen_yaw_toward_xz(float fx, float fz, float tx, float tz, uint16_t fallback) {
    float dx = tx - fx;
    float dz = tz - fz;
    if (dx * dx + dz * dz < 1.0f) return fallback;
    float rad = atan2f(dx, dz);
    if (rad < 0.0f) rad += 6.28318530718f;
    return (uint16_t)((uint32_t)(rad * (65536.0f / 6.28318530718f)) & 0xFFFFu);
}

static inline void jhen_stage1_finish_action(JhenState *s) {
    s->emc_action_active = false;
    s->s1_subphase = 0u;
    s->s1_step_timer = 0.0f;
    s->emc_action_timer = 0.0f;
    s->emc_submerged_rem = 0.0f;
    s->s1_vel_z = 0.0f;
    s->s1_rock_volley_mask = 0u;
    s->stage1_shot_emitted = false;
    s->stage1_sub_emitted = false;
    memset(&s->source_cruise, 0, sizeof(s->source_cruise));
    memset(&s->source_sand_action, 0, sizeof(s->source_sand_action));
}

/* Source 6/10 & 6/28 motor driven by verbatim EMC target_pos (em_mappos00). */
static inline bool jhen_stage1_source_cruise_emc(JhenState *s, float dt, bool fast) {
    JhenCruise *c = &s->source_cruise;
    memcpy(c->position, s->pos, sizeof(c->position)); /* live native record40 */
    if (c->phase == 0u) {
        c->yaw = s->yaw_u16;
        c->visual_height = s->breach_visual_height;
    }
    jhen_advance_clip_and_root(s, dt, false);
    JhenCruiseInput input = {
        .dt = dt * 60.f,
        .cursor = s->anim_frame,
        .fast = fast,
        .frame_gate = s->native_motion_driver ?
            !(s->native_motion_blend > 0.f) && s->native_motion_29c >= 30.f :
            s->anim_frame >= 30.f
    };
    if (c->phase == 1u && !input.frame_gate && c->visual_height != 630.f) {
        float elapsed = s->native_motion_driver ? s->native_motion_29c : s->anim_frame;
        if (elapsed > 0.f) {
            float rem_f = 30.f - elapsed;
            if (rem_f < 1.f) rem_f = 1.f;
            float delta = (630.f - c->visual_height) * (input.dt / rem_f);
            if ((c->visual_height < 630.f && c->visual_height + delta > 630.f) ||
                (c->visual_height > 630.f && c->visual_height + delta < 630.f))
                c->visual_height = 630.f;
            else
                c->visual_height += delta;
        }
    }
    memcpy(input.target, s->emc.target_pos, sizeof(input.target));
    JhenCruiseOutput output = jhen_cruise_step(c, &input);
    s->mode = 4u;
    s->action_cat = 6u;
    s->action_id = fast ? 28u : 10u;
    if (output.play_idle) jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 30, 1.f, false);
    memcpy(s->pos, c->position, sizeof(s->pos));
    s->yaw_u16 = c->yaw;
    s->yaw = (float)c->yaw * (6.283185307f / 65536.f);
    s->breach_visual_height = c->visual_height;
    s->source_visual_motion_gen = s->motion_gen;
    if (output.pair) {
        s->paired_motion_active = true;
        s->paired_motion = output.motion;
        s->paired_motion_gen++;
    }
    return output.done;
}

static inline float jhen_stage1_action_step_dt(uint8_t cat, uint8_t id, float rem) {
    if (cat == 6u) {
        /* JP96 024A9B48 consumes this actor update once. A short second
         * iteration must never redefine the cap on persistent velocity. */
        if (id == 10u || id == 28u) return rem;
        if (id == 1u || id == 2u || id == 3u || id == 4u || id == 5u ||
            id == 7u || id == 8u || id == 11u || id == 15u ||
            id == 16u || id == 17u || id == 19u || id == 20u || id == 21u ||
            id == 23u) {
            return rem;
        }
    }
    return (rem > (1.0f / 60.0f)) ? (1.0f / 60.0f) : rem;
}

/* Pull the next action from verbatim 3U em_cmd00 Stage 1 script (Group 0 Slot 1/5/8). */
static inline void jhen_stage1_emc_select_next(JhenState *s) {
    JhenEmcEnv env;
    memset(&env, 0, sizeof(env));
    env.stage_id = 6u;
    env.area = s->area;
    env.species = s->is_hallowed ? 85u : 25u;
    env.hp_percent = (s->max_hp > 0.0f) ? (uint8_t)((s->hp * 100.0f) / s->max_hp) : 100u;
    memcpy(env.pos, s->pos, sizeof(env.pos));
    memcpy(env.hunter_pos, s->hunter_pos_hint, sizeof(env.hunter_pos));
    env.hunter_in_sand_rescue = s->hunter_in_sand_rescue;
    env.species_query = jhen_emc_query_cb;
    env.ctx = s;

    JhenEmcAction act = jhen_emc_vm_next(&s->emc, &env);
    s->s1_step = s->emc.progress[0];
    if (act.valid) {
        jhen_stage1_finish_action(s);
        s->action_cat = act.cat;
        s->action_id = act.id;
        s->emc_action_active = true;
    }
}

static inline void jhen_stage1_emc_tick(JhenState *s, float dt) {
    if (s->area != 1u || s->result != JHEN_RESULT_ACTIVE) return;
    /* Source025ADDB0 consumes B4F only within the original GMV 500u radius.
     * The following 6/17 still runs when the destination has not been reached. */
    if (s->emc.area_commit_armed) {
        float dx=s->pos[0]-s->emc.target_pos[0];
        float dz=s->pos[2]-s->emc.target_pos[2];
        if (dx*dx+dz*dz <= 500.f*500.f) {
            s->phase2_transfer_requested = true;
            s->emc_stage1_completed = true;
        }
    }
    if (s->phase2_transfer_requested) return;

    /* Reaction ownership ends only at the actual native model end/wrap.
     * Native setter rejection is handled by tick_jhen_with_motion rollback. */
    if (s->facility_reaction && s->action_id == JHEN_REACT_BINDER_SAND) {
        if (!jhen_binder_step(s,dt)) return;
        jhen_stage1_finish_action(s);
    } else if (s->facility_reaction) {
        jhen_advance_clip_and_root(s,dt,false);
        if (!s->clip_ended) return;
        if (!s->facility_phase && s->facility_successor) {
            s->facility_phase=1;
            jhen_set_clip_ex(s,s->facility_successor,0,1.f,true);
            s->source_visual_motion_gen=s->motion_gen;
            return;
        }
        s->facility_reaction=false;
        s->belly_up_topple=false;
        jhen_stage1_finish_action(s);
    }

    /* Preserve the existing non-facility foreleg topple ownership. */
    if(s->topple_timer>0.f) {
        s->action_cat=10u;jhen_set_clip_ex(s,JHEN_CLIP_FLINCH_STAGGER,8,1.f,false);
        jhen_advance_clip_and_root(s,dt,false);return;
    }
    if (!s->emc_action_active) {
        jhen_stage1_emc_select_next(s);
        if (!s->emc_action_active) return;
    }

    float rem = dt;
    while (rem > 1e-6f) {
        if (!s->emc_action_active) {
            jhen_stage1_emc_select_next(s);
            if (!s->emc_action_active) break;
        }
        float sub_dt = jhen_stage1_action_step_dt(s->action_cat, s->action_id, rem);
        rem -= sub_dt;
        s->cruise_timer += sub_dt;
        s->s1_step_timer += sub_dt;
        float prev_f = s->anim_frame;
        float src_dt = sub_dt * 60.0f;       /* 1.0 per 60Hz frame */
        float half_dt = src_dt * 0.5f;       /* 0.5 per 60Hz frame (3U 30Hz velocity step) */
        s->mode = 4u;

        /* ==================== CAT 0: IDLE ==================== */
        if (s->action_cat == 0u) {
            jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 30, 1.0f, false);
            s->source_visual_motion_gen = s->motion_gen;
            jhen_advance_clip_and_root(s, sub_dt, false);
            jhen_stage1_finish_action(s);
            continue;
        }

        /* ==================== CAT 3: SHAKEOFF & CROSS-SHIP LEAP (exact 3U 0x024A89A8) ==================== */
        if (s->action_cat == 3u) {
            uint16_t dive_clip = (s->action_id == 1u) ? JHEN_CLIP_SHAKEOFF_B : JHEN_CLIP_SHAKEOFF_A;
            if (s->s1_subphase == 0u) {
                if (s->action_id == 2u) {
                    /* Exact 3U 0x024A89A8 param_2==2: clip 12 start=570, pos=(3295,0,5907), vh=-2553, phase 2 */
                    s->s1_subphase = 2u;
                    s->pos[0] = 3295.0f; s->pos[1] = 0.0f; s->pos[2] = 5907.0f;
                    s->breach_visual_height = -2553.0f;
                    jhen_set_clip_start(s, JHEN_CLIP_SHAKEOFF_A, 0, 570.0f, 1.0f, true);
                } else {
                    s->s1_subphase = 1u;
                    s->pos[1] = 0.0f;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, dive_clip, 100, 1.0f, true);
                }
                s->source_visual_motion_gen = s->motion_gen;
                continue;
            }
            if (s->s1_subphase <= 4u) {
                jhen_advance_clip_and_root(s, sub_dt, false);
                float vy = jhen_emc_eval_curve(jhen_3u_dive_y_e83c, s->anim_frame);
                float vx = jhen_emc_eval_curve(jhen_3u_dive_x_e8ac, s->anim_frame) * (s->action_id == 1u ? -1.0f : 1.0f);
                float vz = jhen_emc_eval_curve(jhen_3u_dive_z_e91c, s->anim_frame);
                float s_y = sinf(s->yaw), c_y = cosf(s->yaw);
                /* Exact 3U 0x024A89A8: curves integrate per LMT frame (src_dt = 1.0/60Hz frame):
                 * Proven by Cat 3/2 start (f=570): 630 + int(0..570) vy = -2571 (~ -2553) &
                 * 1801 + int(0..570) (-vz) = 5852 (~ 5907)!
                 * Phase 1: sink vh until < 0
                 * Phase 2: dip/rise vh under sand (-2685 -> 0) until >= 0 -> airborne phase 3!
                 * Phase 3: physical pos[1] arcs up to +5140 cleanly OVER the Dragonship until <= 0!
                 * Phase 4: plunge vh into opposite-side sand (X=-5965, vh=-1930) until clip ends! */
                s->pos[0] += (c_y * vx + s_y * vz) * src_dt;
                s->pos[2] += (-s_y * vx + c_y * vz) * src_dt;
                if (s->s1_subphase == 1u) {
                    s->pos[1] = 0.0f;
                    s->breach_visual_height += vy * src_dt;
                    if (s->breach_visual_height < 0.0f) s->s1_subphase = 2u;
                } else if (s->s1_subphase == 2u) {
                    s->pos[1] = 0.0f;
                    s->breach_visual_height += vy * src_dt;
                    if (s->breach_visual_height >= 0.0f) {
                        s->pos[1] = s->breach_visual_height;
                        s->breach_visual_height = 0.0f;
                        s->s1_subphase = 3u;
                    }
                } else if (s->s1_subphase == 3u) {
                    s->pos[1] += vy * src_dt;
                    s->breach_visual_height = 0.0f;
                    if (s->pos[1] <= 0.0f) {
                        s->breach_visual_height = s->pos[1];
                        s->pos[1] = 0.0f;
                        s->s1_subphase = 4u;
                    }
                } else {
                    s->pos[1] = 0.0f;
                    s->breach_visual_height += vy * src_dt;
                    if (s->breach_visual_height < JHEN_3U_SUBMERGED_Y) s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                }
                s->source_visual_motion_gen = s->motion_gen;
                if (s->clip_ended) {
                    s->s1_subphase = 5u;
                    s->pos[1] = 0.0f;
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    s->emc_action_timer = 90.0f; /* 3U DAT_100425D8 */
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 0, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                }
            } else {
                jhen_advance_clip_and_root(s, sub_dt, false);
                s->pos[1] = 0.0f;
                s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                s->source_visual_motion_gen = s->motion_gen;
                s->emc_action_timer -= half_dt;
                if (s->emc_action_timer <= 0.0f) {
                    jhen_stage1_finish_action(s);
                }
            }
            continue;
        }

        /* ==================== CAT 6: SAND MOVEMENT & SPECIALS (0x024AAF80) ==================== */
        if (s->action_cat == 6u) {
            switch (s->action_id) {
            case 0u: /* 0x024A8FDC: Surfaced idle sync */
                s->breach_visual_height = 630.0f;
                jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 30, 1.0f, false);
                s->source_visual_motion_gen = s->motion_gen;
                jhen_stage1_finish_action(s);
                break;

            case 1u: case 2u: case 3u: case 4u: case 5u: /* 0x024A90B0: Speed 2/1/4 rail glide */
                if (jhen_stage1_source_sand_action(s, s->action_id, s->emc.target_pos, sub_dt)) {
                    jhen_stage1_finish_action(s);
                }
                break;

            case 6u: case 25u: /* 0x024A932C: Sand swim & submerge (clip 2, 6/25 = 2.0x rate) */
                if (s->s1_subphase == 0u) {
                    float rate = (s->action_id == 25u) ? 2.0f : 1.0f;
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_SWIM, 30, rate, true);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                jhen_advance_clip_and_root(s, sub_dt, false);
                s->breach_visual_height += jhen_emc_eval_curve(jhen_3u_swim_e98c, s->anim_frame) * src_dt * s->motion_rate;
                if (s->breach_visual_height < JHEN_3U_SUBMERGED_Y) s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                s->source_visual_motion_gen = s->motion_gen;
                if (s->clip_ended) {
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    jhen_stage1_finish_action(s);
                }
                break;

            case 7u: /* 0x024A9440: Far-Desert Breach (clip 17 -> 32, preserves reached vh!) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->pos[1] = 0.0f;
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_BREACH, 0, 1.0f, true);
                    s->native_motion_ended = false;
                    s->native_motion_frame = 0.0f;
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                if (s->s1_subphase == 1u) {
                    jhen_advance_clip_and_root(s, sub_dt, false);
                    s->breach_visual_height = jhen_breach_height_step(s->breach_visual_height,
                        17u, s->anim_frame, s->motion_rate, src_dt);
                    if (s->clip_ended) {
                        s->s1_subphase = 2u;
                        jhen_set_clip_ex(s, JHEN_CLIP_FAR_BREACH_ARC, 0, 1.0f, true);
                    }
                } else {
                    jhen_advance_clip_and_root(s, sub_dt, false);
                    s->breach_visual_height = jhen_breach_height_step(s->breach_visual_height,
                        32u, s->anim_frame, s->motion_rate, src_dt);
                    if (s->clip_ended) {
                        /* Preserve reached height (e.g. 592.95) for Group 1 Slot 3 -> Cat 6/21! */
                        s->source_visual_motion_gen = s->motion_gen;
                        jhen_stage1_finish_action(s);
                        break;
                    }
                }
                s->source_visual_motion_gen = s->motion_gen;
                break;

            case 8u: case 17u: /* 0x024A9620: Submerged straight transit (30.0f / 90.0f) */
                {
                    float spd = (s->action_id == 17u) ? 90.0f : 30.0f;
                    if (s->s1_subphase == 0u) {
                        s->s1_subphase = 1u;
                        s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                        s->pos[1] = 0.0f;
                        float dx = s->emc.target_pos[0] - s->pos[0];
                        float dz = s->emc.target_pos[2] - s->pos[2];
                        s->emc_submerged_rem = sqrtf(dx * dx + dz * dz);
                        jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 0, 1.0f, false);
                        s->source_visual_motion_gen = s->motion_gen;
                        if (s->emc_submerged_rem < 1.0f) {
                            s->pos[0] = s->emc.target_pos[0];
                            s->pos[2] = s->emc.target_pos[2];
                            jhen_stage1_finish_action(s);
                        }
                        break;
                    }
                    jhen_advance_clip_and_root(s, sub_dt, false);
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    s->source_visual_motion_gen = s->motion_gen;
                    float dx = s->emc.target_pos[0] - s->pos[0];
                    float dz = s->emc.target_pos[2] - s->pos[2];
                    float dist = sqrtf(dx * dx + dz * dz);
                    float step = spd * half_dt;
                    if (dist <= step || s->emc_submerged_rem <= step || dist < 1.0f) {
                        s->pos[0] = s->emc.target_pos[0];
                        s->pos[1] = 0.0f;
                        s->pos[2] = s->emc.target_pos[2];
                        jhen_stage1_finish_action(s);
                    } else {
                        float inv = step / dist;
                        s->pos[0] += dx * inv;
                        s->pos[2] += dz * inv;
                        s->emc_submerged_rem -= step;
                    }
                }
                break;

            case 9u: case 16u: case 22u: case 24u: case 26u: case 29u: /* Submerged waits */
                if (s->action_id == 29u) {
                    s->emc.progress[0] = 250u;
                    jhen_stage1_finish_action(s);
                    break;
                }
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    if (s->action_id == 9u) s->emc_action_timer = 1.0f;
                    else if (s->action_id == 22u) s->emc_action_timer = 30.0f;
                    else if (s->action_id == 26u) s->emc_action_timer = 60.0f;
                    else if (s->action_id == 24u) s->emc_action_timer = 150.0f;
                    else s->emc_action_timer = 150.0f; /* 6/16 */
                    if ((s->action_id == 24u || s->action_id == 26u) && !s->emc_flag_215a)
                        s->showdown_notice_pending = true;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 0, 1.0f, false);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                jhen_advance_clip_and_root(s, sub_dt, false);
                s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                s->source_visual_motion_gen = s->motion_gen;
                s->emc_action_timer -= half_dt;
                if (s->emc_action_timer <= 0.0f) {
                    jhen_stage1_finish_action(s);
                }
                break;

            case 10u: case 28u: /* 0x024A9B44: Smooth Banking Approach Cruise (fast=false/true) */
                if (jhen_stage1_source_cruise_emc(s, sub_dt, s->action_id == 28u)) {
                    jhen_stage1_finish_action(s);
                }
                break;

            case 11u: /* 0x024AA168: Submerged instant orient to target yaw or target_pos */
                s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                s->pos[1] = 0.0f;
                if (s->emc.target_is_yaw) {
                    s->yaw_u16 = s->emc.target_yaw_u16;
                } else {
                    s->yaw_u16 = jhen_yaw_toward_xz(s->pos[0], s->pos[2],
                        s->emc.target_pos[0], s->emc.target_pos[2], s->yaw_u16);
                }
                s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
                jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 0, 1.0f, false);
                s->source_visual_motion_gen = s->motion_gen;
                jhen_stage1_finish_action(s);
                break;

            case 12u: /* 0x024AA254: Surfaced Shake / Quake Warning (clip 3, blend 60, no attack row) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_HIPCHECK, 60, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, false);
                if (s->clip_ended) {
                    jhen_stage1_finish_action(s);
                }
                break;

            case 13u: /* 0x024AA36C: Starboard Foreleg Slam (clip 11, blend 40, row 3, root-locked, no ship dmg) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_FORELEG_SLAM, 40, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 3u, 0u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, false);
                if (jhen_passed_frame(prev_f, s->anim_frame, 78.0f) && !s->stage1_shot_emitted) {
                    s->stage1_shot_emitted = true;
                    jhen_trigger_camera_quake(s, 14.0f, 0.8f);
                }
                if (s->clip_ended) jhen_stage1_finish_action(s);
                break;

            case 14u: /* 0x024AAF80 case 0xE: Tusk Boarding Dip (clip 8, blend 60, broken-tusk REC+0x976&0x3000 branch) */
                {
                    bool both_broken = ((s->vis_mask_976 & (JHEN_VIS_LEFT_TUSK | JHEN_VIS_RIGHT_TUSK)) ==
                                        (JHEN_VIS_LEFT_TUSK | JHEN_VIS_RIGHT_TUSK));
                    if (s->s1_subphase == 0u) {
                        s->s1_subphase = 1u;
                        s->breach_visual_height = 630.0f;
                        jhen_set_clip_ex(s, JHEN_CLIP_PORT_CHARGE, 60, 0.4f, true);
                        s->s1_vel_z = (both_broken ? -7.2f : -12.5f) * s->motion_rate;
                        s->source_visual_motion_gen = s->motion_gen;
                        break;
                    }
                    s->breach_visual_height = 630.0f;
                    s->source_visual_motion_gen = s->motion_gen;
                    jhen_advance_clip_and_root(s, sub_dt, false);
                    float f = s->anim_frame;
                    if (!both_broken) {
                        if (f >= 90.0f && f < 120.0f) {
                            s->s1_vel_z = -2.5f * s->motion_rate;
                        } else if (f >= 120.0f && f < 280.0f) {
                            s->s1_vel_z = 2.0f * s->motion_rate;
                            s->motion_rate = 0.3f;
                        } else if (f >= 280.0f && f < 450.0f) {
                            s->s1_vel_z = 0.0f;
                            s->motion_rate = 0.2f;
                        } else if (f >= 450.0f) {
                            s->s1_vel_z = 1.0f * s->motion_rate;
                            s->motion_rate = 0.4f;
                        }
                    } else {
                        if (f >= 90.0f && f < 450.0f) {
                            s->s1_vel_z = 0.0f;
                        } else if (f >= 450.0f) {
                            s->s1_vel_z = -4.4f * s->motion_rate;
                        }
                    }
                    /* 3U 0x025BDF90: move pos along local +Z rotated by yaw */
                    s->pos[0] += sinf(s->yaw) * s->s1_vel_z * half_dt;
                    s->pos[2] += cosf(s->yaw) * s->s1_vel_z * half_dt;
                    s->pos[1] = 0.0f;
                    if (s->clip_ended) jhen_stage1_finish_action(s);
                }
                break;

            case 15u: case 23u: /* 0x024AA860: Surfaced boarding wait (240t / 150t) */
                if (jhen_stage1_source_sand_action(s, s->action_id, NULL, sub_dt)) {
                    jhen_stage1_finish_action(s);
                }
                break;

            case 18u: /* 0x024AAAA8: Submerged Dive-Glide (clip 9, blend 30, vel_z=-6*rate, f>=572 vh-=-7*rate) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_TUSK_SWEEP, 30, 1.0f, true);
                    s->s1_vel_z = -6.0f * s->motion_rate;
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                jhen_advance_clip_and_root(s, sub_dt, false);
                if (s->anim_frame >= 572.0f) {
                    s->breach_visual_height += (-7.0f * s->motion_rate) * half_dt;
                    if (s->breach_visual_height < JHEN_3U_SUBMERGED_Y) {
                        s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    }
                }
                if (s->anim_frame >= 2.0f) {
                    s->pos[0] += sinf(s->yaw) * s->s1_vel_z * half_dt;
                    s->pos[2] += cosf(s->yaw) * s->s1_vel_z * half_dt;
                    s->pos[1] = 0.0f;
                }
                s->source_visual_motion_gen = s->motion_gen;
                if (s->clip_ended) {
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    jhen_stage1_finish_action(s);
                }
                break;

            case 19u: /* 0x024AAC4C: Surfaced smooth turn (0x40 per source tick) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 30, 1.0f, false);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                jhen_advance_clip_and_root(s, sub_dt, false);
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                {
                    uint16_t tyaw = s->emc.target_is_yaw
                        ? s->emc.target_yaw_u16
                        : jhen_yaw_toward_xz(s->pos[0], s->pos[2],
                            s->emc.target_pos[0], s->emc.target_pos[2], s->yaw_u16);
                    int16_t dy = (int16_t)(tyaw - s->yaw_u16);
                    int32_t step = (int32_t)(64.0f * half_dt + 0.5f);
                    if (step < 1) step = 1;
                    if (dy > step) s->yaw_u16 = (uint16_t)(s->yaw_u16 + (uint16_t)step);
                    else if (dy < -step) s->yaw_u16 = (uint16_t)(s->yaw_u16 - (uint16_t)step);
                    else {
                        s->yaw_u16 = tyaw;
                        s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
                        jhen_stage1_finish_action(s);
                        break;
                    }
                    s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
                }
                break;

            case 20u: case 21u: /* 0x024AAD44: Smooth submerge (-10/t) / surface (+8/t) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_IDLE, 30, 1.0f, false);
                    s->source_visual_motion_gen = s->motion_gen;
                    /* Preserve exact reached height on phase 0 -> 1 handoff frame! */
                    break;
                }
                jhen_advance_clip_and_root(s, sub_dt, false);
                s->source_visual_motion_gen = s->motion_gen;
                if (s->action_id == 20u) {
                    s->breach_visual_height -= 10.0f * half_dt;
                    if (s->breach_visual_height <= -1500.0f) {
                        s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                        jhen_stage1_finish_action(s);
                    }
                } else {
                    s->breach_visual_height += 8.0f * half_dt;
                    if (s->breach_visual_height >= 630.0f) {
                        s->breach_visual_height = 630.0f;
                        jhen_stage1_finish_action(s);
                    }
                }
                break;

            case 27u: /* 0x024AAE6C: Sand Breath Charge / Side Roar (clip 43, blend 60, ends clip_ended) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_BREATH_CHARGE, 60, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, false);
                if (s->clip_ended) {
                    jhen_stage1_finish_action(s);
                }
                break;

            default:
                jhen_stage1_finish_action(s);
                break;
            }
            continue;
        }

        /* ==================== CAT 7: MAIN STAGE 1 ATTACKS (0x024AE554) ==================== */
        if (s->action_cat == 7u) {
            switch (s->action_id) {
            case 0u: case 15u: /* 0x024AB0D8: Starboard Broadside Body Check (clip 10/45, blend 100, row 1, G-rank dmg 50 @ f450) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, (s->action_id == 15u) ? JHEN_CLIP_STBD_BODY_ALT : JHEN_CLIP_BOW_LEAP,
                                     100, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 1u, 0u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, true);
                if (jhen_passed_frame(prev_f, s->anim_frame, 450.0f) && !s->stage1_shot_emitted) {
                    s->stage1_shot_emitted = true;
                    jhen_damage_ship(s, 50);
                    jhen_trigger_camera_quake(s, 16.0f, 0.9f);
                }
                if (s->clip_ended) jhen_stage1_finish_action(s);
                break;

            case 1u: case 16u: /* 0x024AB268: Broadside Side-Slam (clip 18/46, blend 100, rows 5+6 / 37+38, G-rank dmg 50 @ f200) */
                if (s->s1_subphase == 0u) {
                    bool alt = (s->action_id == 16u);
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, alt ? JHEN_CLIP_ROCK_VOLLEY_ALT : JHEN_CLIP_ROCK_VOLLEY,
                                     100, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, alt ? 37u : 5u, 8u);
                    jhen_request_attack_ex(s, 1u, alt ? 38u : 6u, 16u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, true);
                if (jhen_passed_frame(prev_f, s->anim_frame, 200.0f) && !s->stage1_shot_emitted) {
                    s->stage1_shot_emitted = true;
                    jhen_damage_ship(s, 50);
                    jhen_trigger_camera_quake(s, 9.0f, 0.55f);
                }
                if (s->clip_ended) jhen_stage1_finish_action(s);
                break;

            case 4u: /* 0x024ABA88: Port Lateral Broadside Ram (clip 29 -> 41 -> 42, row 7 flags=9, G-rank dmg 200 @ f148) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->pos[1] = 0.0f;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_PORT_RAM_START, 0, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 7u, 9u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, true);
                if (s->s1_subphase == 1u && s->clip_ended) {
                    s->s1_subphase = 2u;
                    jhen_set_clip_ex(s, JHEN_CLIP_PORT_RAM_MID, 0, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                } else if (s->s1_subphase == 2u && s->clip_ended) {
                    s->s1_subphase = 3u;
                    jhen_set_clip_ex(s, JHEN_CLIP_PORT_RAM_HIT, 0, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                } else if (s->s1_subphase == 3u) {
                    if (jhen_passed_frame(prev_f, s->anim_frame, 148.0f) && !s->stage1_shot_emitted) {
                        s->stage1_shot_emitted = true;
                        jhen_damage_ship(s, 200);
                        jhen_trigger_camera_quake(s, 22.0f, 1.2f);
                    }
                    if (s->clip_ended) jhen_stage1_finish_action(s);
                }
                break;

            case 5u: case 17u: /* 0x024ABCC8: Port Tusk Sweep (clip 4/47, blend 60, row 4/40, G-rank dmg 50 @ f400) */
                if (s->s1_subphase == 0u) {
                    bool alt = (s->action_id == 17u);
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, alt ? JHEN_CLIP_PORT_SWEEP_ALT : JHEN_CLIP_PORT_SWEEP_A,
                                     60, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, alt ? 40u : 4u, 0u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, true);
                if (jhen_passed_frame(prev_f, s->anim_frame, 400.0f) && !s->stage1_shot_emitted) {
                    s->stage1_shot_emitted = true;
                    jhen_damage_ship(s, 50);
                    jhen_trigger_camera_quake(s, 15.0f, 0.85f);
                }
                if (s->clip_ended) jhen_stage1_finish_action(s);
                break;

            case 6u: /* 0x024AE554 case 6: Bow Horizon Swim (clip 6 start=284) + Head-On Belly-Flip Leap (7->34->35->36->37->38) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->pos[0] = -10200.0f; s->pos[1] = 0.0f; s->pos[2] = -19000.0f;
                    s->yaw_u16 = 0x8000u;
                    s->yaw = 3.14159265f;
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    jhen_set_clip_start(s, JHEN_CLIP_HORIZON_SWIM, 0, 284.0f, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                if (s->s1_subphase == 1u) {
                    jhen_advance_clip_and_root(s, sub_dt, false);
                    s->pos[0] += 28.944445f * half_dt;
                    if (s->pos[0] > 220.0f) s->pos[0] = 220.0f;
                    int32_t next_yaw_i = (int32_t)((float)s->yaw_u16 - 91.0f * half_dt);
                    s->yaw_u16 = (uint16_t)(next_yaw_i & 0xFFFF);
                    s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
                    uint32_t uVar8 = (uint32_t)(next_yaw_i - 0x5B);
                    if (uVar8 > 0xFF49u) {
                        s->s1_subphase = 2u;
                        s->pos[0] = 220.0f; s->pos[1] = 0.0f; s->pos[2] = -19000.0f;
                        s->yaw_u16 = 0x0000u;
                        s->yaw = 0.0f;
                        jhen_set_clip_ex(s, JHEN_CLIP_BOW_CHARGE, 0, 1.0f, true);
                        jhen_request_attack_ex(s, 0u, 8u, 9u);
                        s->source_visual_motion_gen = s->motion_gen;
                        break;
                    }
                    s->breach_visual_height += ((630.0f - JHEN_3U_SUBMERGED_Y) / 180.0f) * half_dt;
                    if (s->breach_visual_height > 630.0f) s->breach_visual_height = 630.0f;
                    s->source_visual_motion_gen = s->motion_gen;
                } else {
                    static const uint16_t seq[6] = {
                        JHEN_CLIP_BOW_CHARGE, JHEN_CLIP_LEAP_RISE, JHEN_CLIP_LEAP_APEX,
                        JHEN_CLIP_LEAP_DESCEND, JHEN_CLIP_LEAP_SPLASH, JHEN_CLIP_LEAP_RECOVER
                    };
                    static const float init_rates[6] = { 1.0f, 1.0f, 1.2f, 1.2f, 1.5f, 1.5f };
                    uint8_t idx = (uint8_t)(s->s1_subphase - 2u);
                    s->breach_visual_height += ((630.0f - JHEN_3U_SUBMERGED_Y) / 180.0f) * half_dt;
                    if (s->breach_visual_height > 630.0f) s->breach_visual_height = 630.0f;
                    s->source_visual_motion_gen = s->motion_gen;
                    jhen_advance_clip_and_root(s, sub_dt, true);
                    if (idx == 2u && s->anim_frame >= 2.0f) s->motion_rate = 1.2f;
                    if (idx == 3u && s->anim_frame >= 12.0f) s->motion_rate = 1.5f;
                    if (idx == 4u && jhen_passed_frame(prev_f, s->anim_frame, 90.0f) && !s->stage1_shot_emitted) {
                        s->stage1_shot_emitted = true;
                        jhen_damage_ship(s, 200);
                        jhen_trigger_camera_quake(s, 26.0f, 1.35f);
                    }
                    if (s->clip_ended) {
                        if (idx + 1u < 6u) {
                            s->s1_subphase++;
                            jhen_set_clip_ex(s, seq[idx + 1u], 0, init_rates[idx + 1u], true);
                            s->source_visual_motion_gen = s->motion_gen;
                        } else {
                            s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                            jhen_stage1_finish_action(s);
                        }
                    }
                }
                break;

            case 20u: /* 0x024ADBA4: Port-Side Flank Charge & Belly-Flip Leap (pos=(-18500,0,-220), yaw=0x4000, row 8 flags=8) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->pos[0] = -18500.0f; s->pos[1] = 0.0f; s->pos[2] = -220.0f;
                    s->yaw_u16 = 0x4000u;
                    s->yaw = 1.57079632f;
                    jhen_set_clip_ex(s, JHEN_CLIP_BOW_CHARGE, 0, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 8u, 8u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                {
                    static const uint16_t seq[6] = {
                        JHEN_CLIP_BOW_CHARGE, JHEN_CLIP_LEAP_RISE, JHEN_CLIP_LEAP_APEX,
                        JHEN_CLIP_LEAP_DESCEND, JHEN_CLIP_LEAP_SPLASH, JHEN_CLIP_LEAP_RECOVER
                    };
                    static const float init_rates[6] = { 1.0f, 1.0f, 1.2f, 1.2f, 1.5f, 1.5f };
                    uint8_t idx = (uint8_t)(s->s1_subphase - 1u);
                    bool lock_root = (idx == 5u) || (idx == 4u && s->anim_frame >= 41.0f);
                    s->breach_visual_height += ((630.0f - JHEN_3U_SUBMERGED_Y) / 180.0f) * half_dt;
                    if (s->breach_visual_height > 630.0f) s->breach_visual_height = 630.0f;
                    s->source_visual_motion_gen = s->motion_gen;
                    jhen_advance_clip_and_root(s, sub_dt, !lock_root);
                    if (idx == 2u && s->anim_frame >= 2.0f) s->motion_rate = 1.2f;
                    if (idx == 3u && s->anim_frame >= 12.0f) s->motion_rate = 1.5f;
                    if (idx == 4u && jhen_passed_frame(prev_f, s->anim_frame, 90.0f) && !s->stage1_shot_emitted) {
                        s->stage1_shot_emitted = true;
                        jhen_damage_ship(s, 200);
                        jhen_trigger_camera_quake(s, 26.0f, 1.35f);
                    }
                    if (s->clip_ended) {
                        if (idx + 1u < 6u) {
                            s->s1_subphase++;
                            jhen_set_clip_ex(s, seq[idx + 1u], 0, init_rates[idx + 1u], true);
                            s->source_visual_motion_gen = s->motion_gen;
                        } else {
                            s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                            jhen_stage1_finish_action(s);
                        }
                    }
                }
                break;

            case 7u: case 21u: /* 0x024AC458 / 0x024AE064: Mirrored Transverse Cross-Ship Leap (clip 19->39->40, row 9 flags=9, G-rank dmg 100 @ f346) */
                if (s->s1_subphase == 0u) {
                    bool from_stbd = (s->action_id == 21u);
                    s->s1_subphase = 1u;
                    s->pos[0] = from_stbd ? 8000.0f : -8000.0f;
                    s->pos[1] = 0.0f;
                    s->pos[2] = 100.0f;
                    s->yaw_u16 = from_stbd ? 0xC000u : 0x4000u;
                    s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_CROSS_LEAP_START, 0, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 9u, 9u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, true);
                if (s->s1_subphase == 1u && s->clip_ended) {
                    s->s1_subphase = 2u;
                    jhen_set_clip_ex(s, JHEN_CLIP_CROSS_LEAP_ARC, 0, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                } else if (s->s1_subphase == 2u) {
                    if (jhen_passed_frame(prev_f, s->anim_frame, 346.0f) && !s->stage1_shot_emitted) {
                        s->stage1_shot_emitted = true;
                        jhen_damage_ship(s, 100);
                        jhen_trigger_camera_quake(s, 20.0f, 1.1f);
                    }
                    if (s->clip_ended) {
                        s->s1_subphase = 3u;
                        jhen_set_clip_ex(s, JHEN_CLIP_CROSS_LEAP_END, 0, 1.0f, true);
                        s->source_visual_motion_gen = s->motion_gen;
                    }
                } else if (s->s1_subphase == 3u && s->clip_ended) {
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    jhen_stage1_finish_action(s);
                }
                break;

            case 8u: case 11u: /* 0x024AC6D0: Fast 3-Rock Volley (clip 5, blend 60, row 25, 3 shots @ f140/f144/f148) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_ROCK_3, 60, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 25u, 0u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, false);
                /* 024AC6D0 uses the EMC target for 7/8's first rock.
                 * The other throws scatter around the three source points. */
                static const float frames[] = {140.f, 144.f, 148.f};
                static const float centers_z[] = {0.f, 2000.f, -3000.f};
                uint16_t seed = jhen_rock_seed(s);
                for (unsigned i = 0; i < 3; ++i) {
                    unsigned bit = 1u << i;
                    if (s->anim_frame < frames[i] || (s->s1_rock_volley_mask & bit)) continue;
                    s->s1_rock_volley_mask |= bit;
                    s->stage1_shot_emitted = true;
                    float target[3] = {0.f, 0.f, centers_z[i]};
                    if (i == 0u && s->action_id == 8u) {
                        const float *aim = s->emc.target_is_hunter ? s->hunter_pos_hint : s->emc.target_pos;
                        memcpy(target, aim, sizeof(target));
                    } else {
                        jhen_scatter_rock_target(target, 1000.f, seed);
                    }
                    jhen_emit_shell_target(s, JHEN_SHELL_014_ROCK, 0u, target);
                }
                if (s->clip_ended) jhen_stage1_finish_action(s);
                break;

            case 18u: /* 0x024AD488: Sand Sea Breath (clip 44, blend 30, row 39, no uShell051) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_SAND_BREATH, 30, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 39u, 0u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, false);
                if (s->clip_ended) jhen_stage1_finish_action(s);
                break;

            case 22u: /* 0x024AE2DC: Starboard Big Body-Slam (pos=(+8000,0,100), yaw=0xC000, clip 50->51->52, row 9 flags=9, Gong belly-topple target!) */
                if (s->s1_subphase == 0u) {
                    s->s1_subphase = 1u;
                    s->pos[0] = 8000.0f; s->pos[1] = 0.0f; s->pos[2] = 100.0f;
                    s->yaw_u16 = 0xC000u;
                    s->yaw = (float)s->yaw_u16 * (6.283185307f / 65536.0f);
                    s->breach_visual_height = 630.0f;
                    jhen_set_clip_ex(s, JHEN_CLIP_CRUSH_3U_A, 0, 1.0f, true);
                    jhen_request_attack_ex(s, 0u, 9u, 9u);
                    s->source_visual_motion_gen = s->motion_gen;
                    break;
                }
                s->breach_visual_height = 630.0f;
                s->source_visual_motion_gen = s->motion_gen;
                jhen_advance_clip_and_root(s, sub_dt, true);
                if (s->s1_subphase == 1u && s->clip_ended) {
                    s->s1_subphase = 2u;
                    jhen_set_clip_ex(s, JHEN_CLIP_CRUSH_3U_B, 0, 1.0f, true);
                    s->source_visual_motion_gen = s->motion_gen;
                } else if (s->s1_subphase == 2u) {
                    if (jhen_passed_frame(prev_f, s->anim_frame, 346.0f) && !s->stage1_shot_emitted) {
                        s->stage1_shot_emitted = true;
                        jhen_damage_ship(s, 100);
                        jhen_trigger_camera_quake(s, 24.0f, 1.25f);
                    }
                    if (s->clip_ended) {
                        s->s1_subphase = 3u;
                        jhen_set_clip_ex(s, JHEN_CLIP_CRUSH_3U_C, 0, 1.0f, true);
                        s->source_visual_motion_gen = s->motion_gen;
                    }
                } else if (s->s1_subphase == 3u && s->clip_ended) {
                    s->breach_visual_height = JHEN_3U_SUBMERGED_Y;
                    jhen_stage1_finish_action(s);
                }
                break;

            default:
                jhen_stage1_finish_action(s);
                break;
            }
            continue;
        }

        jhen_stage1_finish_action(s);
    }
}
