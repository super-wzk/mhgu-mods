/* jhen_intro.h: 3U original de059 Jhen Mohran intro cutscene & emergence.
 *
 * Reuses Dire Miralis (dire_intro.h) + mh3u-runtime (gu_camera_event.h) GU 1.4
 * native event-camera stack (0x162A8/0x1635C/0x149C0/0x1E954), hunter lock
 * (0x29B8E8), and HUD hide/restore (0x66601C -> 0x65CC0C/0x65CBE8).
 *
 * Drives verbatim 3U dcm_059 camera (2565f) + de059_em025_00 DMEM (9 records,
 * 16 actions, 960 6-axis Hermite curve keys, clips 17/32/1/2/31), supports
 * Start/+ or Enter/Space skip, and executes exact Cat 13/1 (0x024AEFC0) handoff
 * into Stage 1 em_cmd00 (mappos[14]=(5400,0,2700), yaw=0x8000, Cat 6/7 breach).
 */
#pragma once
#include "jhen_intro_dmem_gen.h"

#define RVA_HUD_UPDATE  0x66601Cu
#define RVA_HUD_SHOW    0x65CBE8u
#define RVA_HUD_HIDE    0x65CC0Cu

typedef struct JhenIntroRuntime {
    float clock;            /* 30Hz source demo clock; timeline = clock * 2.0f (0..2565) */
    float previous;
    uint32_t record;
    uint32_t action;
    uint32_t phase;         /* 0=init, 1=apply, 2=curve/wait, 10=done */
    bool visible;
    bool completed;
    bool handoff_pending;
    bool skip_armed;
    float pose_pos[3];
    uint32_t pose_angles[3];
    float pose_scale;
    uint32_t active_clip;
} JhenIntroRuntime;

static JhenIntroRuntime g_jhen_intro;
static struct {
    uint32_t root;
    uint32_t widgets[24];
    uint32_t visible;
} g_jhen_intro_hud;

/* Optional live gamepad Start/+ poll via already-loaded xinput1_4.dll (zero link dep). */
typedef struct JhenXInputGamepad {
    uint16_t wButtons;
    uint8_t  bLeftTrigger;
    uint8_t  bRightTrigger;
    int16_t  sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} JhenXInputGamepad;
typedef struct JhenXInputState {
    uint32_t dwPacketNumber;
    JhenXInputGamepad Gamepad;
} JhenXInputState;

static bool jhen_intro_skip_input_down(void) {return jhen_skip();}

static bool jhen_intro_sample_cam(float clock, JhenIntroCamKey *out) {
    float time = clock + clock;
    unsigned i = 0u;
    while (jhen_intro_cam_keys[i].time >= 0 && (float)jhen_intro_cam_keys[i].time < time) i++;
    if (jhen_intro_cam_keys[i].time < 0) return false;
    *out = jhen_intro_cam_keys[i];
    if (i && time != (float)out->time) {
        const JhenIntroCamKey *a = &jhen_intro_cam_keys[i - 1u];
        float denom = (float)(out->time - a->time);
        if (denom > 0.0f) {
            float t = (time - (float)a->time) / denom;
            for (unsigned k = 0u; k < 3u; k++) {
                out->eye[k]    = fmaf(out->eye[k]    - a->eye[k],    t, a->eye[k]);
                out->target[k] = fmaf(out->target[k] - a->target[k], t, a->target[k]);
            }
            out->roll = fmaf(out->roll - a->roll, t, a->roll);
            out->fov  = fmaf(out->fov  - a->fov,  t, a->fov);
        }
    }
    return true;
}

/* Exact 3U 0x227E184 -> 0x227D134 4096-bin roll-to-up camera record (dire_intro.h:255-272). */
static void jhen_intro_camera_record(const JhenIntroCamKey *p, float out[16]) {
    memset(out, 0, 64u);
    out[0] = p->fov;
    memcpy(out + 4, p->eye, 12u);
    memcpy(out + 8, p->target, 12u);
    float radians = -(p->roll * 0.01745329424738884f);
    float biased = fmaf(radians, 651.8986206054688f, 12582912.0f);
    uint32_t bits = 0u;
    memcpy(&bits, &biased, 4u);
    float angle = (float)(bits & 4095u) * 0.0015339807878856412f;
    float s = sinf(angle), c = cosf(angle), z[3], right[3], up[3];
    for (unsigned i = 0u; i < 3u; i++) z[i] = p->eye[i] - p->target[i];
    float len = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (len > 1e-6f) {
        for (unsigned i = 0u; i < 3u; i++) z[i] /= len;
    } else {
        z[0] = 0.0f; z[1] = 0.0f; z[2] = 1.0f;
    }
    float xz_len = sqrtf(z[0] * z[0] + z[2] * z[2]);
    if (xz_len > 1e-6f) {
        right[0] = z[2] / xz_len; right[1] = 0.0f; right[2] = -z[0] / xz_len;
    } else {
        right[0] = 1.0f; right[1] = 0.0f; right[2] = 0.0f;
    }
    up[0] = z[1] * right[2];
    up[1] = z[2] * right[0] - z[0] * right[2];
    up[2] = -z[1] * right[0];
    for (unsigned i = 0u; i < 3u; i++) out[12u + i] = fmaf(right[i], s, up[i] * c);
}

/* Exact 3U 0x205B814 single-precision Hermite curve evaluator (dire_intro.h:81-96). */
static float jhen_intro_curve(const JhenIntroCurveKey *k, uint32_t n, float t) {
    if (!k || n == 0u) return 0.0f;
    uint32_t i = 0u;
    while (i + 1u < n && (float)k[i + 1u].time <= t) i++;
    if (t <= (float)k[i].time || i + 1u == n) return k[i].value;
    float f13 = (float)k[i + 1u].time - (float)k[i].time;
    float f6 = t - (float)k[i].time, f11 = f6 * f6, f8 = 1.0f / f13;
    float f12 = f11 * f6;
    f13 = 3.0f * f11;
    float f9 = f8 * f8, f10 = f12 * f9;
    f12 = f13 * f9;
    f13 = f10 + f10;
    f9 = f11 * f8;
    f11 = f13 * f8;
    f13 = f10 - f9;
    f10 = f11 - f12;
    f12 = f12 - f11;
    f11 = f10 + 1.0f;
    f12 = k[i + 1u].value * f12;
    float f0 = f13 - f9;
    f12 = fmaf(k[i].value, f11, f12);
    f0 = f0 + f6;
    f0 = fmaf(k[i].outgoing, f0, f12);
    return fmaf(k[i + 1u].incoming, f13, f0);
}

/* Exact 3U 0x20FE1E4 degree-to-u16 angle conversion (dire_intro.h:97-102). */
static uint32_t jhen_intro_angle(float degrees) {
    float value = degrees < 0.0f ? degrees + 360.0f : degrees;
    value = value * 65536.0f;
    value = value / 360.0f;
    value = value + 0.5f;
    return (uint32_t)((int32_t)value) & 65535u;
}

static bool jhen_intro_due(float frame) {
    /* 3U 0x20FE0F0 truncates the half-frame threshold, not the clock. */
    return g_jhen_intro.clock >= (float)(int32_t)((float)(int16_t)(int32_t)frame * 0.5f);
}

static void jhen_intro_reset_state(bool wait_for_deck) {
    memset(&g_jhen_intro, 0, sizeof(g_jhen_intro));
    g_jhen_intro.pose_scale = 1.0f;
    g_jhen_intro.completed = !wait_for_deck;
    if (wait_for_deck) {
        mh3u_cam_begin_wait(&g_cam_owner, 0u);
    } else {
        mh3u_cam_release(&g_cam_owner);
    }
    g_cam_clock = 0.0f;
    g_cam_level = 0u;
    g_cam_applying = false;
}

static void jhen_intro_on_release(bool was_playing) {
    g_jhen_intro.completed = true;
    g_jhen_intro.visible = false;
    g_jhen_intro.skip_armed = false;
    if (was_playing && g_jhen_active && g_jhen.area == 1u && g_jhen.result == JHEN_RESULT_ACTIVE) {
        g_jhen_intro.handoff_pending = true;
    }
}

/* Execute exact 3U Cat 13/1 (0x024AEFC0) handoff cleanly into P01 Stage 1 em_cmd00. */
static void jhen_intro_apply_handoff(Cpu *cpu, uint32_t actor, uint32_t rec) {
    (void)cpu;
    g_jhen_intro.handoff_pending = false;
    if (!g_jhen_active || actor != g_jhen.actor_va || g_jhen.area != 1u || g_jhen.result != JHEN_RESULT_ACTIVE) {
        return;
    }
    float saved_max_hp = g_jhen.max_hp;
    float saved_hp = g_jhen.hp;
    float saved_ship_max = (float)g_jhen.ship_max_hp;
    int32_t saved_ship_hp = g_jhen.ship_hp;
    uint32_t saved_vis = g_jhen.vis_mask_976;
    uint8_t saved_enraged = g_jhen.enraged;
    uint8_t saved_parts[8];
    memcpy(saved_parts, g_jhen.part_breaks, sizeof(saved_parts));

    jhen_init_stage1_ship(&g_jhen, actor, saved_max_hp > 0.0f ? saved_max_hp : 35150.0f,
                          saved_ship_max > 0.0f ? saved_ship_max : 3000.0f);
    g_jhen.hp = saved_hp;
    g_jhen.ship_hp = saved_ship_hp;
    g_jhen.vis_mask_976 = saved_vis;
    g_jhen.enraged = saved_enraged;
    memcpy(g_jhen.part_breaks, saved_parts, sizeof(saved_parts));
    g_jhen.intro_phase = JHEN_INTRO_DONE;
    g_jhen.hunter_locked_by_intro = false;

    /* Restore 3U em025 species base scale (0x102185F8+8 = 1.0f) and neutral pitch/roll; seed wall-sweep history at mappos[14]. */
    float jhen_scale[4] = {1.0f, 1.0f, 1.0f, 0.0f};
    write_bytes(actor + 0x60u, jhen_scale, sizeof(jhen_scale));
    float init_pos[4] = {g_jhen.pos[0], g_jhen.pos[1], g_jhen.pos[2], 0.0f};
    if (rec >= 0x10000u) write_bytes(rec, init_pos, sizeof(init_pos));

    g_last_motion_gen = 0u;
    g_last_pair_gen = 0u;
    g_motion_transition_pending = false;
    g_jhen_mode_published = false;
    g_hunter_on_back = false;

    if (host_log) {
        host_log("[JhenMohranRuntime] de059 complete -> Cat 13/1 handoff to Stage 1 Cat 6/7 at (%.0f, %.0f, %.0f)\n",
                 g_jhen.pos[0], g_jhen.pos[1], g_jhen.pos[2]);
    }
}

/* Per-frame DMEM monster choreography step during active de059 playback. */
static void jhen_intro_monster_step(Cpu *cpu, uint32_t actor, uint32_t rec) {
    /* Suppress combat hitboxes during de059. */
    jhen_clear_attacks(&g_jhen);
    flush_jhen_attack_requests(cpu, actor, rec);

    if (g_jhen_intro.phase == 0u) {
        g_jhen_intro.phase = 1u;
        g_jhen_intro.record = 0u;
        g_jhen_intro.action = 0u;
        g_jhen_intro.visible = false;
        g_jhen_intro.pose_scale = 1.0f;
        g_jhen_intro.pose_pos[0] = 10000.0f;
        g_jhen_intro.pose_pos[1] = -10000.0f;
        g_jhen_intro.pose_pos[2] = 10000.0f;
        g_jhen_intro.pose_angles[0] = 0u;
        g_jhen_intro.pose_angles[1] = 0x8000u;
        g_jhen_intro.pose_angles[2] = 0u;
        g_jhen_intro.active_clip = 0u;
    }

    for (unsigned guard = 0u; guard < 16u && g_jhen_intro.phase < 3u; guard++) {
        if (g_jhen_intro.record >= JHEN_INTRO_RECORD_COUNT) {
            g_jhen_intro.phase = 10u;
            break;
        }
        const JhenIntroRecord *r = &jhen_intro_records[g_jhen_intro.record];
        if (g_jhen_intro.phase == 1u) {
            if (r->count > 0u) {
                const JhenIntroAction *a = &jhen_intro_actions[r->first + g_jhen_intro.action];
                if (g_jhen_intro.action == 0u && (r->flags & 4u) != 0u) {
                    g_jhen_intro.pose_scale = r->scale;
                }
                g_jhen_intro.visible = (a->flags != 0u);
                if (g_jhen_intro.visible && a->motion != 0u) {
                    float spd = (a->speed > 0.05f) ? a->speed : 1.0f;
                    int32_t bl = (int32_t)(a->blend * spd);
                    if (!guest_play_clip_native_ex(cpu, actor, (uint16_t)a->motion, bl, a->start, spd, true)) {
                        break; /* retry on next tick if native motion consumer rejected */
                    }
                    g_jhen_intro.active_clip = a->motion;
                }
                if (!(r->flags & 1u)) {
                    if (g_jhen_intro.visible) {
                        for (unsigned i = 0u; i < 3u; i++) {
                            if (a->position[i] != 65535.0f) g_jhen_intro.pose_pos[i] = a->position[i];
                            if (a->angles[i]   != 65535.0f) g_jhen_intro.pose_angles[i] = jhen_intro_angle(a->angles[i]);
                        }
                    } else {
                        g_jhen_intro.pose_pos[0] = 10000.0f;
                        g_jhen_intro.pose_pos[1] = -10000.0f;
                        g_jhen_intro.pose_pos[2] = 10000.0f;
                    }
                }
            } else {
                g_jhen_intro.visible = false;
                if ((r->flags & 4u) != 0u) g_jhen_intro.pose_scale = r->scale;
                g_jhen_intro.pose_pos[0] = 10000.0f;
                g_jhen_intro.pose_pos[1] = -10000.0f;
                g_jhen_intro.pose_pos[2] = 10000.0f;
            }
            g_jhen_intro.phase = 2u;
        }

        uint32_t next_rec = g_jhen_intro.record;
        uint32_t next_act = (r->count > 0u) ? (g_jhen_intro.action + 1u) : 0u;
        if (r->count == 0u || next_act >= r->count) {
            next_rec++;
            next_act = 0u;
        }
        if (next_rec >= JHEN_INTRO_RECORD_COUNT) break;

        const JhenIntroRecord *nr = &jhen_intro_records[next_rec];
        bool due = false;
        if (nr->count == 0u) {
            due = jhen_intro_due(nr->time - 1.0f);
        } else {
            float trig = jhen_intro_actions[nr->first + next_act].trigger;
            if (trig < 0.0f) {
                if (trig == -1.0f) due = (read8(actor + 0x4B6u) & 4u) != 0u;
                else due = jhen_intro_due(nr->time - 1.0f);
                if (due && trig == -3.0f) {
                    g_jhen_intro.phase = 10u;
                    g_jhen_intro.visible = false;
                    break;
                }
            } else {
                due = jhen_intro_due((nr->time + trig) - 1.0f);
            }
        }
        if (due) {
            g_jhen_intro.record = next_rec;
            g_jhen_intro.action = next_act;
            g_jhen_intro.phase = 1u;
        } else {
            break;
        }
    }

    if (g_jhen_intro.record < JHEN_INTRO_RECORD_COUNT) {
        const JhenIntroRecord *r = &jhen_intro_records[g_jhen_intro.record];
        if ((r->flags & 1u) != 0u) {
            float local_t = (g_jhen_intro.clock + g_jhen_intro.clock) - r->time;
            if (local_t < 0.0f) local_t = 0.0f;
            for (unsigned i = 0u; i < 3u; i++) {
                float v = jhen_intro_curve(r->curve[i], r->keys[i], local_t);
                if (v != 65535.0f) g_jhen_intro.pose_pos[i] = v;
                float d = jhen_intro_curve(r->curve[3u + i], r->keys[3u + i], local_t);
                if (d != 65535.0f) g_jhen_intro.pose_angles[i] = jhen_intro_angle(d);
            }
        }
    }

    /* Publish DMEM pose, full 3-axis angles, scale, root hold, and DMEM visibility. */
    float xyz_z0[4] = {g_jhen_intro.pose_pos[0], g_jhen_intro.pose_pos[1], g_jhen_intro.pose_pos[2], 0.0f};
    if (rec >= 0x10000u) {
        write_bytes(rec + 0x00u, xyz_z0, sizeof(xyz_z0));
        write_bytes(rec + 0x40u, xyz_z0, sizeof(xyz_z0));
        write_bytes(rec + 0x50u, g_jhen_intro.pose_angles, sizeof(g_jhen_intro.pose_angles));
        write8(rec + 0xEBu, 1u);
        write32(rec + 0x1A8u, read32(rec + 0x1A8u) | 0x8000u);
        uint32_t dummy = 0u;
        if (cpu) guest_invoke4(cpu, RVA_POSE_SYNC_CACHES, actor, 0u, 0u, 0u, &dummy);
    }
    write_bytes(actor + 0x40u, xyz_z0, 12u);
    float sc = (g_jhen_intro.pose_scale > 0.1f) ? g_jhen_intro.pose_scale : 1.0f;
    float scale_v[4] = {sc, sc, sc, 0.0f};
    write_bytes(actor + 0x60u, scale_v, sizeof(scale_v));
    writef32(actor + 0x13A0u, 1.0f); /* source D18=1 root hold during DMEM */
    write8(actor + 0x1054u, 1u);
    writef32(actor + 0x13F8u, 0.0f);
    write8(actor + 0x7548u, 2u);
    write8(actor + 0x73E0u, 13u); /* Cat 13 intro */
    write8(actor + 0x73E1u, 0u);  /* Action 0 demo */

    publish_jhen_visibility(cpu, actor);
}

/* 59: GU HUD update hook (0x66601C) -> hide widgets during de059, restore cleanly on exit. */
static void hook_jhen_intro_hud(Cpu *cpu) {
    uint32_t hud = cpu->r[0];
    uint32_t table = hud >= 0x10000u ? read32(hud + 0x34u) : 0u;
    uint32_t result = 0u;
    bool movie = intro_cam_still_owned();

    if (g_jhen_intro_hud.root && (!movie || g_jhen_intro_hud.root != hud)) {
        if (g_jhen_intro_hud.root == hud && read8(hud + 0xF0u) && table >= 0x10000u) {
            for (unsigned i = 0u; i < 24u; i++) {
                uint32_t w = g_jhen_intro_hud.widgets[i];
                if ((g_jhen_intro_hud.visible & (1u << i)) &&
                    read32(table + 4u * i) == w) {
                    guest_invoke4(cpu, RVA_HUD_SHOW, hud, i, 0u, 0u, &result);
                    /* Slot 17 is cUIOQuestMap (0x6657D0 / 0x61D794), which owns BOTH child maps
                     * cUIOWholeMap (+0x58) and cUIOEnlargeMap (+0x5C). 0x65CBE8 -> 0x56DF00
                     * recursively sends SHOW to every child in the subtree, turning BOTH maps on
                     * simultaneously while +0x50 (prev_mode) still equals +0x4C (cur_mode).
                     * Invalidating +0x50 = -1 (matching 0x666128) forces 0x61D794 to hide the
                     * inactive map and keep only the active map visible! */
                    if (i == 17u && w >= 0x10000u) {
                        write32(w + 0x50u, 0xFFFFFFFFu);
                    }
                }
            }
        }
        memset(&g_jhen_intro_hud, 0, sizeof(g_jhen_intro_hud));
    }

    call_prev_or_orig(cpu, 59u);

    if (movie && hud >= 0x10000u && table >= 0x10000u) {
        g_jhen_intro_hud.root = hud;
        for (unsigned i = 0u; i < 24u; i++) {
            uint32_t widget = read32(table + 4u * i);
            if (widget != g_jhen_intro_hud.widgets[i]) {
                g_jhen_intro_hud.widgets[i] = widget;
                g_jhen_intro_hud.visible &= ~(1u << i);
                if (widget >= 0x10000u && read8(widget + 0x18u)) {
                    g_jhen_intro_hud.visible |= (1u << i);
                }
            }
            guest_invoke4(cpu, RVA_HUD_HIDE, hud, i, 0u, 0u, &result);
        }
    }
}

/* Drive de059 camera acceptance, sampling, skip, and native stack application (inside 0x01DE34). */
static void jhen_intro_camera_tick(Cpu *cpu, uint32_t camera) {
    if (g_cam_owner.state == MH3U_CAM_PLAYING && !intro_cam_still_owned()) {
        release_intro_camera(cpu);
    }

    uint32_t manager = read32(MAIN + 0x184D750u);
    bool ours = is_jhen_quest() && g_jhen_active && g_jhen_native_inited &&
                g_jhen.area == 1u && g_jhen.result == JHEN_RESULT_ACTIVE &&
                manager >= 0x10000u && read32(manager + 0x54u) == camera;
    uint32_t stack = camera + 0x490u;

    if (ours && g_cam_owner.state == MH3U_CAM_WAITING && !g_jhen_intro.completed &&
        !read8(camera + 0x9B8u) && g_cam_scratch_guest >= 0x10000u) {
        uint32_t world = read32(MAIN + 0x188CA48u);
        uint32_t registry = read32(MAIN + 0x1885B58u);
        uint32_t hunter = 0u;
        bool local = registry >= 0x10000u &&
                     guest_invoke4(cpu, RVA_GET_LOCAL_HUNTER, registry, 0u, 0u, 0u, &hunter);
        if (world >= 0x10000u && read8(world + 0x49u) == 1u &&
            local && hunter >= 0x10000u && read8(hunter + 0x1054u) == 1u &&
            read32(camera + 0x85Cu) == hunter) {
            JhenIntroCamKey k0;
            float rec0[16];
            if (jhen_intro_sample_cam(0.0f, &k0)) {
                jhen_intro_camera_record(&k0, rec0);
                write_bytes(g_cam_scratch_guest, rec0, 64u);
                uint32_t push_args[3] = {stack, g_cam_scratch_guest, 0u};
                float push_blend[1] = {1.0f};
                uint32_t push_res = 0u;
                if (guest_call(cpu, RVA_CAM_STACK_PUSH, push_args, 3u, push_blend, 1u, &push_res) && push_res) {
                    g_cam_owner.hunter_ptr = hunter;
                    if (mh3u_cam_on_accept(&g_cam_owner, camera, stack, true)) {
                        g_cam_level = read32(stack + 0x39Cu);
                        g_cam_clock = 0.0f;
                        g_jhen_intro.clock = 0.0f;
                        g_jhen_intro.previous = 0.0f;
                        g_jhen_intro.record = 0u;
                        g_jhen_intro.action = 0u;
                        g_jhen_intro.phase = 0u;
                        g_jhen_intro.visible = false;
                        g_jhen_intro.pose_scale = 1.0f;
                        g_jhen_intro.skip_armed = false;
                        jhen_intro_request(&g_jhen);
                        jhen_intro_on_camera_accept(&g_jhen, true);
                        jhen_intro_audio(cpu, true);
                        if (host_log) {
                            host_log("[JhenMohranRuntime] de059 accepted native camera=%08x hunter=%08x area1 level=%u\n",
                                     camera, hunter, g_cam_level);
                        }
                    }
                }
            }
        }
    }

    if (ours && intro_cam_still_owned()) {
        /* Allow Start/+ or Enter/Space skip after 0.5s debounce (clock >= 15.0 = 30f @ 60Hz). */
        if (g_jhen_intro.clock >= 15.0f) {
            bool down = jhen_intro_skip_input_down();
            if (!down) {
                g_jhen_intro.skip_armed = true;
            } else if (g_jhen_intro.skip_armed) {
                if (host_log) {
                    host_log("[JhenMohranRuntime] de059 skipped by player at t=%.1f\n",
                             g_jhen_intro.clock * 2.0f);
                }
                release_intro_camera(cpu);
            }
        }

        if (intro_cam_still_owned()) {
            JhenIntroCamKey p;
            if (!jhen_intro_sample_cam(g_jhen_intro.clock, &p)) {
                release_intro_camera(cpu);
            } else {
                float cam_rec[16];
                jhen_intro_camera_record(&p, cam_rec);
                write_bytes(stack + 0x110u + 64u * g_cam_level, cam_rec, 64u);
            }
        }

        /* Even the final/skip frame applies the popped native stack to restore the player camera. */
        uint32_t apply_res = 0u;
        g_cam_applying = true;
        if (!guest_invoke4(cpu, RVA_CAM_APPLY, stack, camera, 0u, 0u, &apply_res)) {
            release_intro_camera(cpu);
        }
        g_cam_applying = false;

        if (intro_cam_still_owned()) {
            uint32_t core = read32(MAIN + 0x2126764u);
            float dt = 0.0f;
            if (core >= 0x10000u) dt = readf32(core + 104u);
            if (!(dt > 0.0f && dt <= 6.0f)) dt = readf32(g_jhen.actor_va + 0x1Cu);
            if (!(dt > 0.0f && dt <= 6.0f)) dt = 1.0f;
            g_jhen_intro.previous = g_jhen_intro.clock;
            g_jhen_intro.clock += dt * 0.5f;
            g_cam_clock = g_jhen_intro.clock;
        }
    }
}