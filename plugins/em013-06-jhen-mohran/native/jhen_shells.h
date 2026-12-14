/* jhen_shells.h: 3U monster shell families (uShell014 flying rocks with spinning 3U
 * em025_000 rock uModel + em025_011 trail + em025_010/012 impact, uShell003 mouth
 * roar wave, uShell051 sand breath wave) driven through SDK MWS1
 * (mhgu_sdk::monster::world::{WorldShellAttack, WorldCapsuleSweep}).
 * Eliminates class-231 carrier & hooks #65/#66/#67/#69.
 */
#pragma once

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define JHEN_SHELL_POOL_MAX 16u

typedef struct JhenMwsCapsule {
    float previous[3];
    float current[3];
    float radius;
    float duration;
    uint16_t power;
    uint16_t amount;
    uint32_t status_flags;
} JhenMwsCapsule;
_Static_assert(sizeof(JhenMwsCapsule) == 40, "WorldCapsuleSweep ABI");

extern uint8_t jhen_mws_preload(void);
extern uint32_t jhen_mws_spawn_one(
    uint32_t actor, const uint8_t *hds_row, uint8_t hts_grp, uint16_t serial);
extern uint8_t jhen_mws_sweep_one(
    uint32_t actor, uint32_t id, const JhenMwsCapsule *shape);
extern void jhen_mws_cancel(uint32_t actor, uint32_t id);

/* Exact 56-byte HDS rows 0..4 parsed from em013_06.arc -> jhen\shell\shl_hitdata. */
static const uint8_t kJhenShellHdsRows[5][56] = {
    /* 0: v0_rock_s1 (power=80, react=2, r=200) */
    {
        0x00,0x00,0x63,0x00,0x50,0x00,0x02,0x00,0x40,0x00,0x00,0x28,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x0a,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    },
    /* 1: v1_rock_s2 (power=80, react=2, r=200) */
    {
        0x00,0x00,0x63,0x00,0x50,0x00,0x02,0x00,0x40,0x00,0x00,0x28,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x01,0x00,0x00,0x0a,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    },
    /* 2: v2_wave_003 (power=0, react=0x15 roar, r=600) */
    {
        0x00,0x00,0x0a,0x00,0x00,0x00,0x15,0x00,0x10,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x00,0x00,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    },
    /* 3: v3_sand_051a (power=120, react=3, r=750) */
    {
        0x00,0x00,0x63,0x00,0x78,0x00,0x03,0x00,0x00,0x01,0x00,0x32,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x01,0x00,0x00,0x19,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    },
    /* 4: v4_sand_051b (power=120, react=3, r=1200) */
    {
        0x00,0x00,0x63,0x00,0x78,0x00,0x03,0x00,0x00,0x01,0x00,0x32,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x01,0x00,0x00,0x19,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
    }
};

/* Exact group radii parsed from em013_06.arc -> jhen\shell\shl_hitsize. */
static const float kJhenShellHtsRadius[5] = {
    200.0f, 200.0f, 600.0f, 750.0f, 1200.0f
};
static const uint16_t kJhenShellBasePower[5] = {
    80u, 80u, 0u, 120u, 120u
};

typedef struct JhenActiveShell {
    bool active;
    bool retiring;        /* 1-frame post-impact grace so GU consumes final sweep before cancel */
    uint32_t hit_id;      /* SDK MWS1 attack handle */
    uint32_t owner;       /* monster actor VA */
    uint32_t model;       /* native GU uModel for visible 3U em025_000 flying rock */
    uint32_t trail_fx;    /* native GU uMhEffectEfl for em025_011 flight trail */
    JhenShellKind kind;
    uint32_t variant;     /* 0..4 in shl_hitdata / shl_hitsize */
    uint16_t serial;
    float pos[3];
    float prev_pos[3];
    float vel[3];         /* units per 30Hz tick (exact 3U 0x027E4D64 clock) */
    float rot[3];         /* radians */
    float spin[3];        /* radians per 30Hz tick */
    float scale;
    float impact_y;
    float ticks_left;     /* 30Hz ticks remaining */
    bool hit_ship_deck;
} JhenActiveShell;

typedef struct JhenShellRuntime {
    uint32_t rock_res;    /* jhen\fx\rock_000 rModel */
    uint32_t scratch;     /* 512B guest scratch */
    uint16_t next_serial;
    JhenActiveShell slots[JHEN_SHELL_POOL_MAX];
    uint32_t spawned_total;
    uint32_t rock_spawned;
    uint32_t rock_impacts;
} JhenShellRuntime;

static JhenShellRuntime g_jhen_shells;

/* Pure 3U 0x027E4D64 ballistic solver */
static inline void jhen_solve_rock_ballistics(const float start[3], const float target[3],
                                              float out_vel[3], float *out_flight_ticks) {
    float dx = target[0] - start[0];
    float dy = target[1] - start[1];
    float dz = target[2] - start[2];
    float dist_xz = sqrtf(dx * dx + dz * dz);
    int ticks_i = (int)(dist_xz / 150.0f);
    if (ticks_i < 40) ticks_i = 40;
    float T = (float)ticks_i;
    /* Exact 3U 0x027E4D64: gravity = -8.0 per 30Hz tick -> y(T) = y0 + vy*T - 4*T^2 = ty */
    out_vel[0] = dx / T;
    out_vel[1] = (dy + 4.0f * T * T) / T;
    out_vel[2] = dz / T;
    if (out_flight_ticks) *out_flight_ticks = T;
}

static inline void jhen_step_rock_ballistics(float pos[3], float vel[3], float ticks_30hz) {
    pos[0] += vel[0] * ticks_30hz;
    pos[1] += vel[1] * ticks_30hz - 4.0f * ticks_30hz * ticks_30hz;
    pos[2] += vel[2] * ticks_30hz;
    vel[1] -= 8.0f * ticks_30hz;
}

static inline bool jhen_point_over_dragonship(const float pos[3]) {
    return (pos[0] >= -760.0f && pos[0] <= 760.0f &&
            pos[2] >= -2600.0f && pos[2] <= 2700.0f);
}

static bool jhen_shells_virtual(Cpu *cpu, uint32_t obj, unsigned off,
                                uint32_t b, uint32_t c, uint32_t d, uint32_t *r) {
    if (!obj || obj < 0x10000u) return false;
    uint32_t vt = read32(obj);
    uint32_t fn = (vt >= 0x10000u) ? read32(vt + off) : 0u;
    return fn >= MAIN && guest_invoke4(cpu, fn - MAIN, obj, b, c, d, r);
}

static bool jhen_shells_prepare_rock_model(Cpu *cpu) {
    if (!cpu) return false;
    uint32_t mgr = read32(MAIN + 0x2126A64u);
    if (mgr < 0x10000u) return false;
    if (!g_jhen_shells.scratch) {
        g_jhen_shells.scratch = alloc_guest(512u);
        if (!g_jhen_shells.scratch) return false;
    }
    if (!g_jhen_shells.rock_res) {
        static const char rock_path[] = "jhen\\fx\\rock_000";
        write_bytes(g_jhen_shells.scratch + 128u, rock_path, sizeof(rock_path));
        uint32_t r = 0u;
        if (!jhen_shells_virtual(cpu, mgr, 48u, MAIN + 0x21251C8u, g_jhen_shells.scratch + 128u, 1u, &r) || !r) {
            return false;
        }
        g_jhen_shells.rock_res = r;
    }
    return (read32(g_jhen_shells.rock_res + 0x50u) & 1u) != 0u;
}

static uint32_t jhen_shells_spawn_rock_model(Cpu *cpu, uint32_t owner, const float pos[3], float scale) {
    if (!jhen_shells_prepare_rock_model(cpu)) return 0u;
    uint32_t mgr = read32(MAIN + 0x2126F48u);
    uint32_t model = 0u, r = 0u;
    uint32_t area_id = (owner >= 0x10000u) ? (uint32_t)read8(owner + 4180u) : 1u;
    if (mgr < 0x10000u) return 0u;
    if (!guest_invoke4(cpu, 0x539820u, 4976u, 16u, 0u, 0u, &model) || model < 0x10000u) return 0u;
    if (!guest_invoke4(cpu, 0x53985Cu, model, 8u, 0u, 0u, &r)) return 0u;
    uint32_t args[5] = {mgr, model, 19u, MAIN + 0x162B858u, 1u};
    if (!guest_call(cpu, 0x3EA218u, args, 5u, NULL, 0u, &r)) return 0u;
    if (!jhen_shells_virtual(cpu, model, 164u, area_id, 0u, 0u, &r) ||
        !jhen_shells_virtual(cpu, model, 88u, g_jhen_shells.rock_res, 0u, 0u, &r)) {
        jhen_shells_virtual(cpu, model, 64u, 0u, 0u, 0u, &r);
        return 0u;
    }
    write32(model + 0x100u, 4u);
    uint32_t vis[4] = {0xFFFFFFFFu, 0u, 0u, 0u};
    write_bytes(model + 0x110u, vis, sizeof(vis));
    write_bytes(model + 0x40u, pos, 12u);
    writef32(model + 0x4Cu, 0.0f);
    writef32(model + 0x60u, scale);
    writef32(model + 0x64u, scale);
    writef32(model + 0x68u, scale);
    jhen_shells_virtual(cpu, model, 76u, 0u, 0u, 0u, &r);
    jhen_shells_virtual(cpu, model, 80u, 0u, 0u, 0u, &r);
    return model;
}

static void jhen_shells_sync_rock_model(Cpu *cpu, JhenActiveShell *s) {
    if (!s || s->model < 0x10000u) return;
    if (read32(s->model) != MAIN + 0x176BBE0u || ((read32(s->model + 12u) & 7u) - 1u) >= 2u) {
        s->model = 0u;
        return;
    }
    uint32_t r = 0u;
    float rot4[4] = {s->rot[0], s->rot[1], s->rot[2], 0.0f};
    write_bytes(g_jhen_shells.scratch + 256u, rot4, sizeof(rot4));
    guest_invoke4(cpu, 0x8A7DC4u, s->model, g_jhen_shells.scratch + 256u, 0u, 0u, &r);
    write_bytes(s->model + 0x40u, s->pos, 12u);
    writef32(s->model + 0x4Cu, 0.0f);
    writef32(s->model + 0x60u, s->scale);
    writef32(s->model + 0x64u, s->scale);
    writef32(s->model + 0x68u, s->scale);
    jhen_shells_virtual(cpu, s->model, 76u, 0u, 0u, 0u, &r);
    jhen_shells_virtual(cpu, s->model, 80u, 0u, 0u, 0u, &r);
}

static void jhen_shells_cleanup_visuals(Cpu *cpu, JhenActiveShell *s) {
    if (!s) return;
    if (s->model >= 0x10000u) {
        if (cpu && read32(s->model) == MAIN + 0x176BBE0u && ((read32(s->model + 12u) & 7u) - 1u) < 2u) {
            uint32_t r = 0u;
            jhen_shells_virtual(cpu, s->model, 64u, 0u, 0u, 0u, &r);
        }
        s->model = 0u;
    }
    if (s->trail_fx >= 0x10000u) {
        if (cpu) jhen_fx_stop_parent(cpu, s->trail_fx);
        else jhen_fx_untrack(s->trail_fx);
        s->trail_fx = 0u;
    }
}

static uint16_t jhen_shells_scaled_power(uint32_t actor, uint32_t variant) {
    if (variant >= 5u) return 0u;
    uint16_t base_p = kJhenShellBasePower[variant];
    if (base_p == 0u) return 0u; /* matches GU 0x4A2984: power < 1 skips scaling (roar wave) */
    uint32_t rec = (actor >= 0x10000u) ? read32(actor + 0x1428u) : 0u;
    float rate = (rec >= 0x10000u) ? readf32(rec + 0x384u) : 1.0f;
    if (!isfinite(rate) || rate <= 0.0f) rate = 1.0f;
    int scaled = (int)((float)base_p * rate);
    if (scaled < 1) scaled = 1;
    if (scaled > 32767) scaled = 32767;
    return (uint16_t)scaled;
}

static bool jhen_shells_submit_one(Cpu *cpu, uint32_t actor, const JhenActiveShell *tmpl) {
    if (!cpu || actor < 0x10000u || !tmpl || tmpl->variant >= 5u) return false;
    JhenActiveShell *slot = NULL;
    for (unsigned i = 0u; i < JHEN_SHELL_POOL_MAX; i++) {
        if (!g_jhen_shells.slots[i].active) {
            slot = &g_jhen_shells.slots[i];
            break;
        }
    }
    if (!slot) return false;

    uint16_t ser = ++g_jhen_shells.next_serial;
    if (ser == 0u || ser == 0xFFFFu) ser = 1u, g_jhen_shells.next_serial = 1u;

    *slot = *tmpl;
    slot->active = true;
    slot->retiring = false;
    slot->owner = actor;
    slot->serial = ser;
    slot->hit_id = jhen_mws_spawn_one(actor, kJhenShellHdsRows[slot->variant], (uint8_t)slot->variant, ser);

    if (slot->kind == JHEN_SHELL_014_ROCK) {
        slot->model = jhen_shells_spawn_rock_model(cpu, actor, slot->pos, slot->scale);
        slot->trail_fx = jhen_fx_emit_record(cpu, actor, JHEN_FX_011_ROCK_FLY_TRAIL, slot->pos, NULL, slot->scale);
        if (g_jhen_shells.rock_spawned < 4u && host_log) {
            host_log("[JhenShell-MWS1] rock spawned hit_id=%u model=0x%08x trail=0x%08x pos=(%.0f,%.0f,%.0f)\n",
                     slot->hit_id, slot->model, slot->trail_fx, slot->pos[0], slot->pos[1], slot->pos[2]);
        }
    }
    g_jhen_shells.spawned_total++;
    g_jhen.native_shell_dispatches++;
    return true;
}

static void jhen_shells_dispatch_event(Cpu *cpu, uint32_t actor, const JhenShellEvent *ev) {
    if (!cpu || actor < 0x10000u || !ev || !ev->active) return;

    if (ev->kind == JHEN_SHELL_014_ROCK) {
        /* Exact 3U 0x027E4D64: start at bone 100 + (0, 300, 0). */
        float start[3];
        jhen_fx_bone_world_pos(100u, 0.f, 0.f, 0.f, start);
        start[1] += 300.f;
        float base_tgt[3] = {ev->target[0], ev->target[1], ev->target[2]};
        bool showdown = g_jhen.area == 2u;
        if (showdown && ev->sub_kind == 2u) {
            const uint8_t bones[] = {4u, 3u, 0u, 0u};
            const float offsets[] = {380.f, 200.f, 200.f, 0.f};
            bool aim_at_hunter = false;
            for (unsigned i = 0; i < 4; ++i) {
                float point[3];
                jhen_fx_bone_world_pos(bones[i], 0.f, 0.f, offsets[i], point);
                float dx = g_jhen.hunter_pos_hint[0] - point[0];
                float dy = g_jhen.hunter_pos_hint[1] - point[1];
                float dz = g_jhen.hunter_pos_hint[2] - point[2];
                float distance_sq = dx * dx + dy * dy + dz * dz;
                aim_at_hunter |= i == 3u ? distance_sq < 36000000.f : distance_sq > 1000000.f;
            }
            if (aim_at_hunter) memcpy(base_tgt, g_jhen.hunter_pos_hint, sizeof(base_tgt));
        } else if (!showdown && ev->sub_kind != 0u) {
            uint32_t local_p = 0u;
            if (guest_invoke4(cpu, RVA_GET_LOCAL_HUNTER, read32(MAIN + 0x1885B58u), 0u, 0u, 0u, &local_p) &&
                local_p >= 0x10000u) {
                base_tgt[0] = readf32(local_p + 0x40u);
                base_tgt[1] = readf32(local_p + 0x44u);
                base_tgt[2] = readf32(local_p + 0x48u);
            } else if (g_jhen.area == 1u) {
                base_tgt[0] = 0.0f; base_tgt[1] = 242.7f; base_tgt[2] = 0.0f;
            }
        }
        static const float spread_x[4] = {0.0f, -340.0f, 340.0f, 0.0f};
        static const float spread_z[4] = {0.0f, 280.0f, -280.0f, 420.0f};
        unsigned count = (!showdown && ev->sub_kind != 0u) ? 4u : 1u;
        for (unsigned k = 0u; k < count; k++) {
            float tgt[3] = {base_tgt[0], base_tgt[1], base_tgt[2]};
            if (count > 1u) {
                tgt[0] += spread_x[k];
                tgt[2] += spread_z[k];
            }
            JhenActiveShell tmpl;
            memset(&tmpl, 0, sizeof(tmpl));
            tmpl.kind = JHEN_SHELL_014_ROCK;
            tmpl.variant = (g_jhen.area == 1u) ? 0u : 1u;
            memcpy(tmpl.pos, start, 12u);
            memcpy(tmpl.prev_pos, start, 12u);
            float probe[3] = {tgt[0], fmaxf(start[1], tgt[1]) + 300.f, tgt[2]};
            unsigned surface;
            tmpl.hit_ship_deck = !showdown && jhen_point_over_dragonship(tgt);
            tmpl.impact_y = tmpl.hit_ship_deck ? 242.7f : 0.f;
            if (jhen_sand_probe(cpu, probe, false, &tmpl.impact_y, &surface))
                tmpl.hit_ship_deck = surface == 35u;
            float flight_ticks = 40.0f;
            jhen_solve_rock_ballistics(start, tgt, tmpl.vel, &flight_ticks);
            tmpl.scale = showdown && ev->sub_kind ? 1.f : 1.5f;
            tmpl.ticks_left = flight_ticks + 45.f;
            unsigned sidx = (g_jhen_shells.rock_spawned + k) & 3u;
            tmpl.spin[0] = 0.14f + 0.03f * (float)sidx;
            tmpl.spin[1] = 0.19f - 0.02f * (float)sidx;
            tmpl.spin[2] = 0.11f;
            if (jhen_shells_submit_one(cpu, actor, &tmpl)) {
                g_jhen_shells.rock_spawned++;
            }
        }
    } else if (ev->kind == JHEN_SHELL_003_WAVE) {
        float start[3];
        bool showdown = g_jhen.area == 2u && ev->sub_kind == 9u;
        float scale = 1.f;
        if (showdown) {
            jhen_fx_bone_world_pos(4u, ev->target[0], ev->target[1], ev->target[2], start);
            scale = ev->target[1] == -840.f ? 6.8f : 4.f;
        } else {
            jhen_fx_bone_world_pos(4u, 0.f, 0.f, 400.f, start);
        }
        float fwd_x = sinf(g_jhen.yaw), fwd_z = cosf(g_jhen.yaw);
        JhenActiveShell tmpl;
        memset(&tmpl, 0, sizeof(tmpl));
        tmpl.kind = JHEN_SHELL_003_WAVE;
        tmpl.variant = 2u;
        memcpy(tmpl.pos, start, 12u);
        memcpy(tmpl.prev_pos, start, 12u);
        tmpl.vel[0] = fwd_x * 48.0f;
        tmpl.vel[1] = 0.0f;
        tmpl.vel[2] = fwd_z * 48.0f;
        tmpl.scale = scale;
        tmpl.ticks_left = 36.f;
        if (!showdown) {
            jhen_fx_emit_record(cpu, actor, JHEN_FX_050_ROAR_RING, start, NULL, 1.f);
            jhen_fx_emit_record(cpu, actor, JHEN_FX_090_WAVE_BURST, start, NULL, 1.f);
            jhen_trigger_camera_quake(&g_jhen, 16.0f, 0.6f);
        }
        jhen_shells_submit_one(cpu, actor, &tmpl);
    } else if (ev->kind == JHEN_SHELL_051_SAND) {
        jhen_trigger_camera_quake(&g_jhen, 22.0f, 0.9f);
        for (unsigned v = 3u; v <= 4u; v++) {
            float start[3];
            jhen_fx_bone_world_pos(0x84u, 0.0f, v == 3u ? -300.0f : 0.0f,
                                   v == 3u ? 350.0f : 600.0f, start);
            JhenActiveShell tmpl;
            memset(&tmpl, 0, sizeof(tmpl));
            tmpl.kind = JHEN_SHELL_051_SAND;
            tmpl.variant = v;
            memcpy(tmpl.pos, start, 12u);
            memcpy(tmpl.prev_pos, start, 12u);
            tmpl.scale = 1.f;
            tmpl.ticks_left = 100.f;
            jhen_shells_submit_one(cpu, actor, &tmpl);
        }
    }
}

static void jhen_shells_flush_queue(Cpu *cpu, uint32_t actor) {
    if (!cpu || actor < 0x10000u || !g_jhen_active) return;
    /* Keep rock model & HTS resource pre-warmed once Jhen is live */
    jhen_mws_preload();
    jhen_shells_prepare_rock_model(cpu);

    JhenShellEvent ev;
    while (jhen_pop_shell_event(&g_jhen, &ev)) {
        jhen_shells_dispatch_event(cpu, actor, &ev);
    }
}

static void jhen_shells_tick(Cpu *cpu, uint32_t actor, float dt) {
    if (!cpu || actor < 0x10000u) return;
    float ticks_30 = dt * 30.0f;
    if (!(ticks_30 > 0.0f && ticks_30 <= 6.0f)) ticks_30 = 0.5f;

    uint32_t life = read32(actor + 12u) & 7u;
    bool owner_ok = g_jhen_active && g_jhen.result == JHEN_RESULT_ACTIVE && (life == 1u || life == 2u);

    for (unsigned i = 0u; i < JHEN_SHELL_POOL_MAX; i++) {
        JhenActiveShell *s = &g_jhen_shells.slots[i];
        if (!s->active) continue;
        if (s->owner != actor || s->retiring || !owner_ok) {
            jhen_shells_cleanup_visuals(cpu, s);
            if (s->hit_id) jhen_mws_cancel(s->owner, s->hit_id);
            *s = (JhenActiveShell){0};
            continue;
        }

        memcpy(s->prev_pos, s->pos, 12u);
        bool impacted = false;

        if (s->kind == JHEN_SHELL_014_ROCK) {
            jhen_step_rock_ballistics(s->pos, s->vel, ticks_30);
            s->rot[0] += s->spin[0] * ticks_30;
            s->rot[1] += s->spin[1] * ticks_30;
            s->rot[2] += s->spin[2] * ticks_30;
            s->ticks_left -= ticks_30;
            jhen_shells_sync_rock_model(cpu, s);
            if (s->trail_fx) jhen_fx_move_parent(s->trail_fx, s->pos);

            bool deck = s->hit_ship_deck;
            float floor_y = s->impact_y;
            if (s->vel[1] < 0.f && s->pos[1] < floor_y + 800.f) {
                float probe[3] = {s->pos[0], fmaxf(s->prev_pos[1], floor_y), s->pos[2]};
                unsigned surface;
                if (jhen_sand_probe(cpu, probe, false, &floor_y, &surface))
                    deck = surface == 35u;
            }
            if (s->pos[1] <= floor_y || s->ticks_left <= 0.f) {
                if (s->pos[1] < floor_y && s->prev_pos[1] > floor_y) {
                    float fraction = (s->prev_pos[1] - floor_y) / (s->prev_pos[1] - s->pos[1]);
                    for (unsigned k = 0; k < 3; ++k)
                        s->pos[k] = s->prev_pos[k] + fraction * (s->pos[k] - s->prev_pos[k]);
                }
                uint16_t imp_fx = deck ? JHEN_FX_010_ROCK_HIT_SHIP : JHEN_FX_012_ROCK_HIT_SAND;
                jhen_fx_emit_record(cpu, s->owner, imp_fx, s->pos, NULL, s->scale);
                jhen_trigger_camera_quake(&g_jhen, 16.0f, 0.35f);
                g_jhen_shells.rock_impacts++;
                impacted = true;
            }
        } else if (s->kind == JHEN_SHELL_051_SAND) {
            jhen_fx_bone_world_pos(0x84u, 0.f, s->variant == 3u ? -300.f : 0.f,
                                   s->variant == 3u ? 350.f : 600.f, s->pos);
            s->ticks_left -= ticks_30;
            impacted = s->ticks_left <= 0.f;
        } else if (s->kind == JHEN_SHELL_003_WAVE) {
            for (unsigned k = 0; k < 3; ++k) s->pos[k] += s->vel[k] * ticks_30;
            s->ticks_left -= ticks_30;
            impacted = s->ticks_left <= 0.f;
        }

        if (!s->hit_id && s->variant < 5u) {
            s->hit_id = jhen_mws_spawn_one(
                s->owner, kJhenShellHdsRows[s->variant], (uint8_t)s->variant, s->serial);
        }
        if (s->hit_id && s->variant < 5u) {
            JhenMwsCapsule cap;
            memcpy(cap.previous, s->prev_pos, 12u);
            memcpy(cap.current, s->pos, 12u);
            cap.radius = kJhenShellHtsRadius[s->variant];
            cap.duration = 1.0f;
            cap.power = jhen_shells_scaled_power(s->owner, s->variant);
            cap.amount = 0u;
            cap.status_flags = 0u;
            jhen_mws_sweep_one(s->owner, s->hit_id, &cap);
        }

        if (impacted) {
            /* Hide visuals now, keep MWS1 handle alive through this frame's GU scan. */
            jhen_shells_cleanup_visuals(cpu, s);
            s->retiring = true;
        }
    }
}

static void jhen_shells_close(Cpu *cpu) {
    for (unsigned i = 0u; i < JHEN_SHELL_POOL_MAX; i++) {
        JhenActiveShell *s = &g_jhen_shells.slots[i];
        if (!s->active) continue;
        jhen_shells_cleanup_visuals(cpu, s);
        if (s->hit_id) jhen_mws_cancel(s->owner, s->hit_id);
        *s = (JhenActiveShell){0};
    }
    if (cpu && g_jhen_shells.rock_res) {
        uint32_t res = 0u;
        guest_call(cpu, 0x887660u, &g_jhen_shells.rock_res, 1u, NULL, 0u, &res);
        g_jhen_shells.rock_res = 0u;
    }
}

/* Hook #64: 0x48C418 (sResource lookup for Jhen ballista turret models only) */
bool jhen_ballista_scope(void) {
    return is_jhen_quest() && g_facility.ballista_scope && g_facility.ballista_lookup < 2u;
}
static void hook_jhen_shell_public_res(Cpu *cpu) {
    if (jhen_ballista_scope()) {
        unsigned part = g_facility.ballista_lookup++;
        unsigned side = read32(g_facility.ballista_scope + 5540u) == 1u;
        uint32_t res = jhen_ballista_asset(side * 2 + part);
        uint32_t retained = 0;
        if (res && !guest_invoke4(cpu, 0x887648u, res, 0, 0, 0, &retained)) res = 0;
        cpu->r[0] = res;
        return;
    }
    call_prev_or_orig(cpu, 64u);
}

/* Hook #68: 0x4A2368 (facility Dragonator/Gong hit shell endpoints only) */
static void hook_jhen_shell_contact(Cpu *cpu) {
    jhen_facility_endpoints(cpu->r[0]);
    call_prev_or_orig(cpu, 68u);
}
