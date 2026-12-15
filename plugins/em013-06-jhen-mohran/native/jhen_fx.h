/* jhen_fx.h: P03 native GU sEffect private bank (jhen\fx\bank, 29 3U em025 EFLs),
 * exact 3U 0x024B1AB4 frame-triggered FX & 26 camera shakes, 0x22350 camera quake hook,
 * and 0x024A701C dynamic sand scroll speed.
 *
 * Reuses Dire Miralis (dire_runtime_entry.h:772-958 & 1632-1668) GU 1.4 native transports.
 */
#pragma once

#include "jhen_fx_bank_gen.h"
#include "jhen_fx_table_gen.h"

/* Two charge and two release records must retain their own lifetime
 * slots even when all ordinary sand and shell slots are occupied. */
#define JHEN_FX_GENERAL_SLOTS 12u
#define JHEN_FX_POOL_MAX (JHEN_FX_GENERAL_SLOTS + 4u)

typedef struct JhenFxSlot {
    uint32_t parent;
    uint16_t record_id;
    bool follows_breath;
    bool has_draw;
    float remaining_ticks;
} JhenFxSlot;

typedef struct JhenFxRuntime {
    uint32_t resource;
    uint32_t bank;
    uint32_t scratch; /* 512B guest scratch: [0..63] path, [64..319] sEffect request */
    bool closing;
    uint8_t breath_pending;
    uint8_t sweep_contacts;
    uint16_t last_clip;
    uint32_t last_motion_gen;
    float prev_frame;
    float periodic_accum;
    uint32_t periodic_rr;
    uint32_t emitted_count;
    uint32_t shake_count;
    JhenFxSlot slots[JHEN_FX_POOL_MAX];
} JhenFxRuntime;

static JhenFxRuntime g_jhen_fx;

static void jhen_fx_untrack(uint32_t parent) {
    if (!parent) return;
    for (unsigned i = 0u; i < JHEN_FX_POOL_MAX; i++) {
        if (g_jhen_fx.slots[i].parent == parent) {
            g_jhen_fx.slots[i] = (JhenFxSlot){0};
        }
    }
}

static JhenFxSlot *jhen_fx_track(uint32_t parent, uint16_t record_id) {
    bool timed = record_id == JHEN_FX_100_SUPER_MOD_A || record_id == JHEN_FX_101_SUPER_MOD_B ||
                 record_id == JHEN_FX_104_SUPER_CHARGE_A || record_id == JHEN_FX_105_SUPER_CHARGE_B;
    unsigned first = timed ? JHEN_FX_GENERAL_SLOTS : 0u;
    unsigned end = timed ? JHEN_FX_POOL_MAX : JHEN_FX_GENERAL_SLOTS;
    for (unsigned i = first; i < end; i++) {
        if (g_jhen_fx.slots[i].parent == parent) return &g_jhen_fx.slots[i];
    }
    for (unsigned i = first; i < end; i++) {
        if (!g_jhen_fx.slots[i].parent) {
            g_jhen_fx.slots[i] = (JhenFxSlot){.parent = parent, .record_id = record_id};
            return &g_jhen_fx.slots[i];
        }
    }
    return NULL;
}

static bool jhen_fx_poll_bank(Cpu *cpu) {
    if (!cpu || g_jhen_fx.closing) return false;
    uint32_t manager = read32(MAIN + 0x2126A64u);
    uint32_t effects = read32(MAIN + 0x188A0D4u);
    if (manager < 0x10000u || effects < 0x10000u) return false;
    if (!g_jhen_fx.scratch) {
        g_jhen_fx.scratch = alloc_guest(512u);
        if (!g_jhen_fx.scratch) return false;
    }
    if (!g_jhen_fx.resource) {
        static const char bank_path[] = "jhen\\fx\\bank";
        write_bytes(g_jhen_fx.scratch, bank_path, sizeof(bank_path));
        uint32_t vt = read32(manager);
        uint32_t fn = (vt >= 0x10000u) ? read32(vt + 0x30u) : 0u;
        if (fn < MAIN) return false;
        uint32_t res = 0u;
        if (!guest_invoke4(cpu, fn - MAIN, manager, MAIN + 0x1889FDCu, g_jhen_fx.scratch, 1u, &res) || !res) {
            return false;
        }
        g_jhen_fx.resource = res;
    }
    if (read32(g_jhen_fx.resource) != MAIN + 0x175261Cu ||
        (read8(g_jhen_fx.resource + 0x50u) & 0x51u) != 1u) {
        return false;
    }
    if (!g_jhen_fx.bank) {
        uint32_t args[2] = {effects, g_jhen_fx.resource};
        uint32_t res = 0u;
        if (!guest_call(cpu, 0x3268D8u, args, 2u, NULL, 0u, &res) || !res) return false;
        uint32_t idx = read32(res + 4u);
        uint32_t cap = read32(effects + 0x5Cu);
        uint32_t tbl = read32(effects + 0x60u);
        if (idx >= cap || tbl < 0x10000u || read32(tbl + 4u * idx) != g_jhen_fx.resource) {
            uint32_t rel[2] = {effects, res};
            uint32_t ign = 0u;
            guest_call(cpu, 0x326C78u, rel, 2u, NULL, 0u, &ign);
            return false;
        }
        g_jhen_fx.bank = res;
        static uint32_t logged_bank = 0u;
        if (logged_bank != res && host_log) {
            logged_bank = res;
            host_log("[JhenFX] private bank ready res=0x%08x bank=0x%08x idx=%u\n",
                     g_jhen_fx.resource, g_jhen_fx.bank, idx);
        }
    }
    return true;
}

static bool jhen_fx_stop_parent(Cpu *cpu, uint32_t parent) {
    if (!cpu || parent < 0x10000u) return true;
    if (read32(parent) != MAIN + 0x1731578u) {
        jhen_fx_untrack(parent);
        return true;
    }
    uint32_t life = read32(parent + 12u) & 7u;
    if (life != 1u && life != 2u) {
        jhen_fx_untrack(parent);
        return true;
    }
    uint32_t args[2] = {parent, 1u};
    uint32_t res = 0u;
    guest_call(cpu, 0x32A400u, args, 2u, NULL, 0u, &res);
    uint32_t vt = read32(parent);
    uint32_t fn = (vt >= 0x10000u) ? read32(vt + 0x40u) : 0u;
    if (fn >= MAIN) {
        guest_call(cpu, fn - MAIN, &parent, 1u, NULL, 0u, &res);
    }
    jhen_fx_untrack(parent);
    return true;
}

static void jhen_fx_move_parent(uint32_t parent, const float pos[3]) {
    if (parent < 0x10000u || !pos) return;
    if (read32(parent) != MAIN + 0x1731578u) return;
    uint32_t life = read32(parent + 12u) & 7u;
    if (life != 1u && life != 2u) return;
    write_bytes(parent + 0x40u, pos, 12u);
}

static uint32_t jhen_fx_post(Cpu *cpu, uint32_t actor, uint16_t record_id,
                             const float pos[3], const float *deg_opt, const float scale[3]) {
    if (!cpu || actor < 0x10000u || record_id == 0u || record_id > JHEN_FX_RECORD_COUNT) return 0u;
    if (!jhen_fx_poll_bank(cpu)) return 0u;
    uint32_t vt = read32(actor);
    uint32_t ref_fn = (vt >= 0x10000u) ? read32(vt + 0x130u) : 0u;
    uint32_t owner_ref = 0u;
    if (ref_fn >= MAIN) {
        guest_call(cpu, ref_fn - MAIN, &actor, 1u, NULL, 0u, &owner_ref);
    }
    uint32_t req = g_jhen_fx.scratch + 64u;
    uint32_t res = 0u;
    if (!guest_call(cpu, 0x40B10u, &req, 1u, NULL, 0u, &res)) return 0u;

    write32(req + 208u, owner_ref);
    write32(req + 28u, read32(req + 28u) | 3u);
    write_bytes(req + 192u, pos ? pos : g_jhen.pos, 12u);
    write32(req + 204u, 0u);
    if (deg_opt) {
        write32(req + 20u, read32(req + 20u) | 2u);
        write_bytes(req + 48u, deg_opt, 12u);
        write32(req + 60u, 0u);
    }
    write32(req + 20u, read32(req + 20u) | 0x40000000u);
    write_bytes(req + 64u, scale, 12u);
    write32(req + 76u, 0u);

    uint32_t post[6] = {actor, g_jhen_fx.bank, 2u, (uint32_t)record_id, req, 0u};
    uint32_t parent = 0u;
    bool ok = guest_call(cpu, 0x53B500u, post, 6u, NULL, 0u, &parent);
    guest_call(cpu, 0x40B50u, &req, 1u, NULL, 0u, &res);
    if (ok && parent >= 0x10000u) {
        jhen_fx_track(parent, record_id);
        g_jhen_fx.emitted_count++;
        return parent;
    }
    return 0u;
}

static uint32_t jhen_fx_emit_record(Cpu *cpu, uint32_t actor, uint16_t record_id,
                                    const float pos[3], const float *degrees, float scale) {
    if (scale <= 0.f) scale = 1.f;
    const float scales[3] = {scale, scale, scale};
    return jhen_fx_post(cpu, actor, record_id, pos, degrees, scales);
}

static bool jhen_fx_bone_world_pos(uint16_t bone, float ox, float oy, float oz, float out[3]) {
    float m[16];
    if (jhen_back_matrix(bone, m)) {
        out[0] = m[0] * ox + m[4] * oy + m[8] * oz + m[12];
        out[1] = m[1] * ox + m[5] * oy + m[9] * oz + m[13];
        out[2] = m[2] * ox + m[6] * oy + m[10] * oz + m[14];
        return true;
    }
    out[0] = g_jhen.pos[0] + ox;
    out[1] = g_jhen.pos[1] + oy;
    out[2] = g_jhen.pos[2] + oz;
    return false;
}

typedef struct JhenBreathTransform {
    float point[3], degrees[3], scale[3];
} JhenBreathTransform;

static bool jhen_fx_breath_transform(Cpu *cpu, uint16_t record, float ticks,
                                     JhenBreathTransform *out) {
    float basis[16];
    if (!jhen_back_matrix(0x84u, basis)) return false;
    /* 3U 02371B60 follows mouth bone 0x84 with local (0,0,350).
     * 020D9480 samples table 1026D448 only for em025_100. */
    for (unsigned i = 0; i < 3; ++i)
        out->point[i] = basis[12 + i] + basis[8 + i] * 350.f;
    for (unsigned i = 0; i < 3; ++i) {
        float *axis = basis + 4 * i;
        float length = sqrtf(axis[0]*axis[0] + axis[1]*axis[1] + axis[2]*axis[2]);
        if (!(length > 0.f)) return false;
        for (unsigned j = 0; j < 3; ++j) axis[j] /= length;
        out->scale[i] = length;
    }
    if (record == JHEN_FX_100_SUPER_MOD_A)
        out->scale[2] *= 3.f * fminf(ticks / 16.f, 1.f);
    uint32_t matrix = g_jhen_fx.scratch + 320u, euler = matrix + 64u, result;
    write_bytes(matrix, basis, sizeof(basis));
    if (!guest_invoke4(cpu, 0x7C6778u, euler, matrix, 0u, 0u, &result)) return false;
    for (unsigned i = 0; i < 3; ++i) out->degrees[i] = readf32(euler + 4 * i) * 57.2957795f;
    return true;
}

static void jhen_fx_follow_breath(Cpu *cpu, JhenFxSlot *slot) {
    uint32_t parent = slot->parent;
    if (read32(parent) != MAIN + 0x1731578u ||
        ((read32(parent + 12u) & 7u) - 1u) >= 2u) {
        jhen_fx_untrack(parent);
        return;
    }
    JhenBreathTransform pose;
    if (!jhen_fx_breath_transform(cpu, slot->record_id, 100.f - slot->remaining_ticks, &pose)) return;

    /* GU spawns the children after posting. Update both the pending
     * attachment/parameters and the already constructed draw objects. */
    write_bytes(parent + 0x70u, pose.point, 12u);
    write_bytes(parent + 0x130u, pose.point, 12u);
    write_bytes(parent + 0xA0u, pose.degrees, 12u);
    write_bytes(parent + 0xB0u, pose.scale, 12u);
    write32(parent + 0x84u, read32(parent + 0x84u) | 0x40000002u);
    float radians[3];
    for (unsigned i = 0; i < 3; ++i) radians[i] = pose.degrees[i] * .01745329252f;
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t draw = read32(parent + 0x150u + i * 4u);
        if (!draw) continue;
        write_bytes(draw + 0x60u, pose.scale, 12u);
        write_bytes(draw + 0x240u, pose.point, 12u);
        if (read8(draw + 0x370u)) {
            write_bytes(draw + 0x320u, pose.scale, 12u);
            write_bytes(draw + 0x330u, pose.point, 12u);
            write_bytes(draw + 0x340u, radians, 12u);
        }
        if (!slot->has_draw && host_log)
            host_log("[JhenBreath] record=%u draw=0x%08x mouth=(%.0f,%.0f,%.0f)\n",
                     slot->record_id, draw, pose.point[0], pose.point[1], pose.point[2]);
        slot->has_draw = true;
    }
    uint32_t scratch = g_jhen_fx.scratch + 384u, result;
    write_bytes(scratch, pose.degrees, 12u);
    guest_invoke4(cpu, 0x32A4C4u, parent, scratch, 0u, 0u, &result);
    write_bytes(scratch, pose.point, 12u);
    guest_invoke4(cpu, 0x32A45Cu, parent, scratch, 0u, 0u, &result);
}

/* 3U 024AD554 emits these private-bank records from the action itself.
 * Bone 0xFF denotes the actor origin, with offsets in actor space. */
static void jhen_fx_showdown_breath(Cpu *cpu, uint32_t actor, float previous, float frame,
                                   const float yaw_deg[3]) {
    static const struct {
        float frame;
        uint16_t record;
        uint8_t bone;
        float offset[3];
        float scale, duration;
    } events[] = {
        { 500.f, JHEN_FX_105_SUPER_CHARGE_B, 0xFF, {0.f, 0.f, 0.f}, 1.f, 475.f },
        {1000.f, JHEN_FX_104_SUPER_CHARGE_A, 0xFF, {0.f, 0.f, 0.f}, 1.f, 225.f },
        {1485.f, JHEN_FX_106_SUPER_WAVE,     0xFF, {0.f, 100.f, 3000.f}, 0.8f, 0.f },
        {1494.f, JHEN_FX_107_SUPER_MOUTH,    0x84, {50.f, -200.f, 500.f}, 1.f, 0.f },
        {1504.f, JHEN_FX_107_SUPER_MOUTH,    0x84, {-100.f, -200.f, 100.f}, 1.f, 0.f },
    };
    for (unsigned i = 0; i < sizeof(events) / sizeof(events[0]); i++) {
        if (!(previous < events[i].frame && frame >= events[i].frame)) continue;
        const float *offset = events[i].offset;
        float pos[3];
        if (events[i].bone == 0xFFu) {
            float sy = sinf(g_jhen.yaw), cy = cosf(g_jhen.yaw);
            pos[0] = g_jhen.pos[0] + cy * offset[0] + sy * offset[2];
            pos[1] = g_jhen.pos[1] + offset[1];
            pos[2] = g_jhen.pos[2] - sy * offset[0] + cy * offset[2];
        } else if (!jhen_fx_bone_world_pos(events[i].bone, offset[0], offset[1], offset[2], pos)) {
            continue;
        }
        uint32_t parent = jhen_fx_emit_record(cpu, actor, events[i].record, pos, yaw_deg, events[i].scale);
        if (parent && events[i].duration > 0.f) {
            JhenFxSlot *slot = jhen_fx_track(parent, events[i].record);
            if (slot) slot->remaining_ticks = events[i].duration;
        }
    }
    if (previous < 1625.f && frame >= 1625.f) g_jhen_fx.breath_pending = 3u;
    if (!g_jhen_fx.breath_pending || !jhen_fx_poll_bank(cpu)) return;
    static const uint16_t release[] = {JHEN_FX_100_SUPER_MOD_A, JHEN_FX_101_SUPER_MOD_B};
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t bit = (uint8_t)(1u << i);
        if (!(g_jhen_fx.breath_pending & bit)) continue;
        JhenBreathTransform pose;
        if (!jhen_fx_breath_transform(cpu, release[i], (frame - 1625.f) * .5f, &pose)) return;
        uint32_t parent = jhen_fx_post(cpu, actor, release[i], pose.point, pose.degrees, pose.scale);
        if (!parent) continue;
        JhenFxSlot *slot = jhen_fx_track(parent, release[i]);
        if (slot) {
            slot->remaining_ticks = 100.f;
            slot->follows_breath = true;
        }
        g_jhen_fx.breath_pending &= (uint8_t)~bit;
        if (host_log)
            host_log("[JhenBreath] clip=%u frame=%.1f record=%u parent=0x%08x root=(%.0f,%.0f,%.0f)\n",
                     g_jhen.current_clip, frame, release[i], parent,
                     g_jhen.pos[0], g_jhen.pos[1], g_jhen.pos[2]);
    }
}

/* Runtime shake mapping. */
static void jhen_fx_trigger_3u_shake(uint16_t shake_id, uint16_t kind) {
    float amp = 22.0f;
    float dur = 0.55f;
    if (kind == 1u) {
        amp = 38.0f; dur = 1.05f; /* 0x025BE5AC heavy tremor (0xC6) */
    } else {
        switch (shake_id) {
        case 2u:    amp = 16.0f; dur = 0.40f; break;
        case 4u:    amp = 22.0f; dur = 0.55f; break;
        case 5u:    amp = 28.0f; dur = 0.75f; break;
        case 6u:    amp = 34.0f; dur = 0.90f; break;
        case 9u:    amp = 42.0f; dur = 1.25f; break;
        case 0x45u: amp = 24.0f; dur = 0.65f; break;
        case 0x46u: amp = 32.0f; dur = 0.85f; break;
        default:    amp = 18.0f; dur = 0.45f; break;
        }
    }
    jhen_trigger_camera_quake(&g_jhen, amp, dur);
    g_jhen_fx.shake_count++;
}

static void jhen_fx_tick(Cpu *cpu, uint32_t actor, float dt) {
    if (!cpu || actor < 0x10000u || !g_jhen_active || g_jhen.result != JHEN_RESULT_ACTIVE) return;
    if (intro_cam_still_owned()) return;

    for (unsigned i = 0; i < JHEN_FX_POOL_MAX; ++i) {
        JhenFxSlot *slot = &g_jhen_fx.slots[i];
        if (slot->remaining_ticks <= 0.f) continue;
        if (g_jhen.current_clip != JHEN_CLIP_S2_SAND_BREATH ||
            g_jhen_fx.last_motion_gen != g_jhen.motion_gen) {
            jhen_fx_stop_parent(cpu, slot->parent);
            continue;
        }
        slot->remaining_ticks -= dt * 30.f;
        if (slot->remaining_ticks <= 0.f) jhen_fx_stop_parent(cpu, slot->parent);
        else if (slot->follows_breath) jhen_fx_follow_breath(cpu, slot);
    }

    uint16_t clip = g_jhen.current_clip;
    float cur_f = g_jhen.anim_frame;
    float prev_f = g_jhen_fx.prev_frame;
    if (g_jhen_fx.last_motion_gen != g_jhen.motion_gen || g_jhen_fx.last_clip != clip || cur_f < prev_f) {
        prev_f = -1.0f;
        g_jhen_fx.last_motion_gen = g_jhen.motion_gen;
        g_jhen_fx.last_clip = clip;
        g_jhen_fx.breath_pending = 0u;
        g_jhen_fx.sweep_contacts = 0u;
        g_jhen_fx.periodic_accum = 0.0f;
    }
    g_jhen_fx.prev_frame = cur_f;
    g_jhen_fx.periodic_accum += dt;
    bool periodic_fire = false;
    if (g_jhen_fx.periodic_accum >= 1.50f) {
        g_jhen_fx.periodic_accum = 0.0f;
        periodic_fire = true;
    }

    float yaw_deg[3] = {0.0f, g_jhen.yaw * 57.2957795f, 0.0f};
    if (g_jhen.area == 2u && clip == JHEN_CLIP_S2_SAND_BREATH)
        jhen_fx_showdown_breath(cpu, actor, prev_f, cur_f, yaw_deg);

    /* 1. Drive all 3U 0x024B1AB4 frame-gated EFL events for current clip.
     * Throttle periodic sand vents to at most 1 round-robin emit per 1.50s
     * to prevent multi-bone full-screen alpha overdraw FPS drops on Jhen's back! */
    unsigned periodic_matches = 0u;
    unsigned sweep_index = 0u;
    int periodic_pick_idx = -1;
    for (unsigned i = 0u; i < JHEN_3U_FX_EVENT_COUNT; i++) {
        const Jhen3uFxEvent *ev = &g_jhen_3u_fx_events[i];
        if (ev->clip != clip) continue;
        /* JP96 024B1AB4 case 9: 024B174C/024B1798 latch seven pairs
         * of splashes and one final head burst independently. The table
         * merges the +/- offsets and does not encode the immersion test. */
        if (clip == JHEN_CLIP_TUSK_SWEEP && (ev->u039_id == 0x70u || ev->u039_id == 0x8Au)) {
            unsigned bit = 1u << sweep_index++;
            if (cur_f < ev->f0 || cur_f > ev->f1 || (g_jhen_fx.sweep_contacts & bit)) continue;
            bool burst = ev->u039_id == 0x8Au;
            float point[3];
            if (!jhen_fx_bone_world_pos(ev->bone, 0.f, 0.f, burst ? 800.f : 0.f, point) ||
                point[1] >= 0.f) continue;
            g_jhen_fx.sweep_contacts |= bit;
            for (unsigned side = 0; side < (burst ? 1u : 2u); ++side) {
                int turn = burst ? 0 : (side ? 0x0CCD : -0x0CCC);
                float angles[3] = {0.f, yaw_deg[1] + turn * (360.f / 65536.f), 0.f};
                jhen_fx_bone_world_pos(ev->bone, side ? -ev->ox : ev->ox, ev->oy, ev->oz, point);
                jhen_fx_emit_record(cpu, actor, jhen_fx_from_u039(ev->u039_id), point, angles, 1.f);
            }
            continue;
        }
        if (clip == JHEN_CLIP_TUSK_SWEEP && ev->u039_id == 0x5Bu) {
            float point[3];
            if (!jhen_fx_bone_world_pos(ev->bone, 0.f, 0.f, 0.f, point) || point[1] <= 0.f) continue;
        }
        bool is_periodic = (ev->flags & 1u) != 0u;
        if (is_periodic) {
            if (cur_f >= ev->f0 && cur_f <= ev->f1 && periodic_fire) {
                if (periodic_matches == (g_jhen_fx.periodic_rr % (periodic_matches + 1u))) {
                    periodic_pick_idx = (int)i;
                }
                periodic_matches++;
            }
            continue;
        }
        if (!(prev_f < ev->f0 && cur_f >= ev->f0)) continue;
        uint16_t rid = jhen_fx_from_u039(ev->u039_id);
        if (!rid) continue;
        float wpos[3];
        jhen_fx_bone_world_pos(ev->bone, ev->ox, ev->oy, ev->oz, wpos);
        jhen_fx_emit_record(cpu, actor, rid, wpos, (ev->flags & 2u) ? yaw_deg : NULL, 1.0f);
    }
    if (periodic_fire && periodic_pick_idx >= 0) {
        g_jhen_fx.periodic_rr++;
        const Jhen3uFxEvent *ev = &g_jhen_3u_fx_events[periodic_pick_idx];
        uint16_t rid = jhen_fx_from_u039(ev->u039_id);
        if (rid) {
            float wpos[3];
            jhen_fx_bone_world_pos(ev->bone, ev->ox, ev->oy, ev->oz, wpos);
            jhen_fx_emit_record(cpu, actor, rid, wpos, (ev->flags & 2u) ? yaw_deg : NULL, 1.0f);
        }
    }

    /* 2. Drive all 3U 0x024B1AB4 camera shakes & tremors */
    /* JP96 case 69 calls 024ACA6C twice, not the direct 021237DC
     * collected by gen_jhen_fx_table. 0212385C -> 0212357C takes the
     * origin at bone 13 projected onto the floor and table[1]=20 ticks. */
    if (clip == JHEN_CLIP_TOPPLE_DOWN &&
        (jhen_passed_frame(prev_f, cur_f, 160.f) || jhen_passed_frame(prev_f, cur_f, 252.f))) {
        jhen_fx_trigger_3u_shake(1u, 0u);
        JhenCameraQuake *q = &g_jhen.cam_quake;
        q->remaining_ticks = q->duration_ticks = 2.f * 20.f;
        jhen_fx_bone_world_pos(13u, 0.f, 0.f, 0.f, q->origin);
        q->origin[1] = g_jhen.pos[1];
    }
    for (unsigned i = 0u; i < JHEN_3U_SHAKE_EVENT_COUNT; i++) {
        const Jhen3uShakeEvent *sh = &g_jhen_3u_shake_events[i];
        if (sh->clip != clip) continue;
        if (prev_f < sh->f0 && cur_f >= sh->f0) {
            jhen_fx_trigger_3u_shake(sh->shake_id, sh->kind);
        }
    }

    /* 2b. Exact 3U 0x024B1AB8 case 0x2c (clip 44, Cat 7/18 dorsal shockwave blast) private-bank EFLs
     *     (0x02371B60 / 0x02371A54 — not captured by u039 scraper) + 0x025BE5AC on-back shake-off tremors. */
    if (clip == 44u) {
        float sy = sinf(g_jhen.yaw), cy = cosf(g_jhen.yaw);
        if (prev_f < 220.0f && cur_f >= 220.0f) {
            float p[3] = { g_jhen.pos[0] + sy * (-3000.0f), g_jhen.pos[1], g_jhen.pos[2] + cy * (-3000.0f) };
            jhen_fx_emit_record(cpu, actor, JHEN_FX_022_BREACH_M2, p, yaw_deg, 1.0f);
        }
        if (prev_f < 238.0f && cur_f >= 238.0f) {
            float p[3];
            jhen_fx_bone_world_pos(0x93u, 0.0f, 0.0f, 0.0f, p);
            jhen_fx_emit_record(cpu, actor, JHEN_FX_102_SUPER_RING, p, yaw_deg, 1.0f);
            jhen_fx_trigger_3u_shake(6u, 0u);
        }
        if (prev_f < 470.0f && cur_f >= 470.0f) {
            float p[3] = { g_jhen.pos[0] + sy * (-3500.0f), g_jhen.pos[1], g_jhen.pos[2] + cy * (-3500.0f) };
            jhen_fx_emit_record(cpu, actor, JHEN_FX_031_SAND_BURST, p, yaw_deg, 1.0f);
            jhen_fx_trigger_3u_shake(5u, 0u);
        }
    } else if (clip == 11u) {
        /* 3U 0x024AA36C Cat 6/13 back shake-off eject tremor at f78 (0x025BE5AC(0, 0x85)) */
        if (prev_f < 78.0f && cur_f >= 78.0f) {
            jhen_fx_trigger_3u_shake(0x85u, 1u);
        }
    } else if ((clip == 3u || clip == 43u) && periodic_fire) {
        /* 3U 0x024AA254 Cat 6/12 & 0x024AAE6C Cat 6/27 back shake-off warning tremors (0x025BE5AC(0, 200)) */
        bool on_back = false;
        for (unsigned i = 0u; i < 4u; i++) {
            if (g_back_riders[i].supported) { on_back = true; break; }
        }
        if (on_back) {
            jhen_fx_trigger_3u_shake(2u, 0u);
        }
    }
}

static void jhen_fx_close(Cpu *cpu) {
    g_jhen_fx.closing = true;
    for (unsigned i = 0u; i < JHEN_FX_POOL_MAX; i++) {
        if (g_jhen_fx.slots[i].parent) {
            if (cpu) jhen_fx_stop_parent(cpu, g_jhen_fx.slots[i].parent);
            else g_jhen_fx.slots[i] = (JhenFxSlot){0};
        }
    }
    if (cpu && g_jhen_fx.bank) {
        uint32_t effects = read32(MAIN + 0x188A0D4u);
        if (effects >= 0x10000u) {
            uint32_t args[2] = {effects, g_jhen_fx.bank};
            uint32_t res = 0u;
            guest_call(cpu, 0x326C78u, args, 2u, NULL, 0u, &res);
        }
        g_jhen_fx.bank = 0u;
    }
    if (cpu && g_jhen_fx.resource) {
        uint32_t res = 0u;
        guest_call(cpu, 0x887660u, &g_jhen_fx.resource, 1u, NULL, 0u, &res);
        g_jhen_fx.resource = 0u;
    }
    g_jhen_fx.closing = false;
    g_jhen_fx.last_clip = 0u;
    g_jhen_fx.breath_pending = 0u;
    g_jhen_fx.last_motion_gen = 0u;
    g_jhen_fx.prev_frame = -1.0f;
}

/* SDK PUR1 (mhgu_sdk::particle::observe_release @ 0x32A104):
 * uMhEffectEfl::~uMhEffectEfl (0x4201C) tail-calls cParticleUnit::~cParticleUnit (0x3289CC)
 * which unconditionally calls 0x32A104(parent). Replaces hook #62. */
void jhen_fx_on_release(uint32_t parent) {
    jhen_fx_untrack(parent);
}

#include "dahren_shakes.h"

/* 8315A0 / BFDED0 -> BFE9DC. The two producers share priority zero
 * and one slot. 4U replaces an equal-priority request in this case. */
static bool dh_shake_owner(void) {
    if (!g_jhen_active || !g_jhen.is_dahren || g_jhen.phase2_loading ||
        g_jhen.phase2_transfer_requested || g_jhen.result==JHEN_RESULT_FAIL_SHIP ||
        !is_dahren_quest() || !jhen_instance || g_jhen.actor_va!=jhen_instance ||
        read16(jhen_instance+0xb5f0)!=DAHREN_SPECIES) return false;
    uint32_t world=read32(MAIN+0x188ca48u);
    return world && read8(world+0x49)==g_jhen.area &&
           read8(jhen_instance+0x1054)==g_jhen.area;
}

static void dh_shake_request(unsigned code,int bone) {
    if (!dh_shake_owner()) return;
    float origin[3]={g_jhen.pos[0],g_jhen.pos[1],g_jhen.pos[2]};
    if (bone>=0) {
        float m[16];
        if (!jhen_back_matrix((unsigned)bone,m)) return;
        origin[0]=m[12];origin[2]=m[14];
    }
    if (dahren_4u_shake_start(&g_jhen.dah.shake,(uint8_t)code))
        memcpy(g_jhen.dah.shake_origin,origin,sizeof origin);
}

static void dh_shake_events(unsigned cat,unsigned id,unsigned clip,float prev,float frame,float delta) {
    /* Motion cursor is sampled before selecting a successor, committed after
     * acceptance. Never replay the outgoing action on an interrupt. */
    if (cat==7) {
        if ((id==0 || id==15) && prev<414 && frame>=414) dh_shake_request(0x86,-1);
        if ((id==1 || id==16) && prev<180 && frame>=180) dh_shake_request(0x89,-1);
        if (id==4 && clip==0x219 && prev<148 && frame>=148) dh_shake_request(0x86,-1);
        if (id==9 || id==13) {
            if (prev<660 && frame>=660) dh_shake_request(6,5);
            if (prev<680 && frame>=680) dh_shake_request(6,5);
        }
        if ((id==10 || id==14) && prev<326 && frame>=326) dh_shake_request(5,5);
    }
    bool walk=clip==0x33 || clip==0x35;
    float *clock=&g_jhen.dah.shake_interval;
    if (walk || clip==0x36) {
        *clock+=delta;
        if (*clock>4.f) {
            *clock=0.f;
            if (walk && ((frame>=10 && frame<=100) || (frame>=530 && frame<=630) ||
                         (frame>=1140 && frame<=1240))) dh_shake_request(7,100);
            if (clip==0x36 && frame>=2 && frame<=42) dh_shake_request(7,16);
            if (clip==0x36 && frame>=100 && frame<=160) dh_shake_request(7,20);
        }
    } else if (clip==0x334 && frame>=2 && frame<=240) {
        *clock+=delta;
        if (*clock>7.f) { *clock=0.f;dh_shake_request(2,5); }
    } else if (clip==0x302 && !(cat==13 && id==2) && frame>=300 && frame<=400)
        dh_shake_request(0x85,-1);
    if (walk && frame<prev) prev=126.f;
    for (unsigned i=0;i<sizeof dh_shakes/sizeof *dh_shakes;i++) {
        if (dh_shakes[i].clip>clip) break;
        if (dh_shakes[i].clip==clip && prev<dh_shakes[i].at && frame>=dh_shakes[i].at)
            dh_shake_request(dh_shakes[i].code,dh_shakes[i].bone);
    }
}

/* C46608: project into view space. GU 22358 and the facility's late
 * stack application are mutually exclusive, as for the other dragons. */
static void dh_apply_quake(uint32_t camera) {
    Dahren4uShake *q=&g_jhen.dah.shake;
    if (!(q->left>0.f) || camera<0x10000u) return;
    if (!dh_shake_owner()) { q->left=0.f;return; }
    float tick=readf32(camera+0x1c);
    if (!(tick>0.f) || !isfinite(tick)) return;
    float eye[3],target[3],v[3],dist2=0.f;
    for (unsigned i=0;i<3;i++) {
        eye[i]=readf32(camera+0x40+i*4);
        target[i]=readf32(camera+0x60+i*4);
        v[i]=target[i]-eye[i];
        float d=eye[i]-g_jhen.dah.shake_origin[i];
        dist2+=d*d;
    }
    float ratio=(q->left-tick)/q->total;
    Dahren4uOffset o=dahren_4u_shake_step(q,tick,sqrtf(dist2),
        ratio>0.f?sinf(1.57079632679f+3.14159265359f*ratio):0.f);
    if (o.first==0.f && o.second==0.f) return;
    float xz=sqrtf(v[0]*v[0]+v[2]*v[2]),len=sqrtf(xz*xz+v[1]*v[1]);
    if (!(xz>0.f) || !isfinite(len) || !isfinite(dist2)) return;
    float right[3]={v[2]/xz,0.f,-v[0]/xz};
    float up[3]={right[2]*v[1]/len,xz/len,-right[0]*v[1]/len};
    for (unsigned i=0;i<3;i++) {
        float offset=right[i]*o.first+up[i]*o.second;
        eye[i]+=offset;target[i]+=offset;
    }
    write_bytes(camera+0x40,eye,12);
    write_bytes(camera+0x60,target,12);
}

static void jhen_apply_camera_quake(uint32_t camera) {
    if (g_jhen.is_dahren) { dh_apply_quake(camera);return; }
    if (is_jhen_quest() && g_jhen_active &&
        g_jhen.cam_quake.active && !intro_cam_still_owned() && camera >= 0x10000u) {
        float step = readf32(camera + 0x1Cu);
        if (!(step >= 0.1f && step <= 6.0f)) step = 1.0f;
        g_jhen.cam_quake.remaining_ticks -= step;
        if (g_jhen.cam_quake.remaining_ticks <= 0.0f) {
            g_jhen.cam_quake.active = false;
            g_jhen.cam_quake.remaining_ticks = 0.0f;
        } else if (g_jhen.cam_quake.duration_ticks > 0.0f) {
            float eye[3], tgt[3];
            for (unsigned i = 0u; i < 3u; i++) {
                eye[i] = readf32(camera + 0x40u + 4u * i);
                tgt[i] = readf32(camera + 0x60u + 4u * i);
            }
            float dx = g_jhen.cam_quake.origin[0] - eye[0];
            float dy = g_jhen.cam_quake.origin[1] - eye[1];
            float dz = g_jhen.cam_quake.origin[2] - eye[2];
            float dist = sqrtf(dx * dx + dy * dy + dz * dz);
            float atten = (dist >= 18000.0f) ? 0.0f : (1.0f - dist / 18000.0f);
            float frac = g_jhen.cam_quake.remaining_ticks / g_jhen.cam_quake.duration_ticks;
            float delta = g_jhen.cam_quake.amplitude * frac * atten;
            if (((int)g_jhen.cam_quake.remaining_ticks >> 1) & 1) delta = -delta;
            eye[1] += delta;
            tgt[1] += delta;
            write_bytes(camera + 0x40u, eye, 12u);
            write_bytes(camera + 0x60u, tgt, 12u);
        }
    }
}

/* The facility view has its own final apply after the normal 220A4 call.
 * Consume the shake clock at exactly one of the two sites. */
static void hook_jhen_camera_quake(Cpu *cpu) {
    uint32_t camera = cpu->r[0];
    if (cpu->r[14] == MAIN + 0x220A8u && !jhen_facility_camera_on_top(camera))
        jhen_apply_camera_quake(camera);
    call_prev_or_orig(cpu, 63u);
}
