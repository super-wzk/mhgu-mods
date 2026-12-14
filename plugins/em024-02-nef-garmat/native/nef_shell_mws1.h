#ifndef NEF_SHELL_MWS1_H
#define NEF_SHELL_MWS1_H

/* Native MWS1 shell engine replacing all 9 uShellEmBase00 hooks and 0x169550.
 * Included after nef_hds_table.h, nef_a05_source.h, and basic/move05/move06/move07 helpers. */
#include "nef_hds_table.h"

typedef struct {
    float previous[3];
    float current[3];
    float radius;
    float duration;
    uint16_t power;
    uint16_t amount;
    uint32_t status_flags;
} NefMwsCapsule;
_Static_assert(sizeof(NefMwsCapsule) == 40, "WorldCapsuleSweep ABI");

extern uint32_t nef_mws_spawn_group(
    uint32_t actor, const uint8_t *hds_row, uint8_t hts_grp, uint32_t count, uint16_t serial);
extern uint8_t nef_mws_sweep_group(
    uint32_t actor, uint32_t id, const NefMwsCapsule *shapes, uint32_t count);
extern void nef_mws_cancel(uint32_t actor, uint32_t id);

#define NEF_MWS_CAP 64u

typedef struct {
    bool active;
    bool hit_active;
    bool finishing;
    uint8_t phase;
    uint8_t area;
    uint16_t sub;
    uint16_t pitch_u16;
    uint16_t yaw_u16;
    uint16_t roll_u16;
    uint16_t base_yaw;
    uint32_t spin;
    uint32_t owner;
    uint32_t channel;
    uint32_t hit_id;
    uint32_t fx[4];
    uint32_t pid[4];
    float base[3];
    float pos[3];
    float prev_pos[3];
    float vel[3];
    float acc[3];
    float scale;
    float life;
    float time;
    float clock;
    float delay_rem;
    float dur_rem;
} NefMwsShell;

static NefMwsShell g_mws_shells[NEF_MWS_CAP];

static void mws_rot_order4(
    const float in[3], uint16_t pitch_u16, uint16_t yaw_u16, uint16_t roll_u16, float out[3])
{
    const float k = 6.2831853071795864769f / 65536.0f;
    float p = (float)pitch_u16 * k;
    float y = (float)yaw_u16 * k;
    float r = (float)roll_u16 * k;
    float sp = sinf(p), cp = cosf(p);
    float sy = sinf(y), cy = cosf(y);
    float sr = sinf(r), cr = cosf(r);
    /* Ry(yaw) * Rx(pitch) * Rz(roll): matches GU 0x8A7DC4 order 4. */
    float x1 = in[0] * cr - in[1] * sr;
    float y1 = in[0] * sr + in[1] * cr;
    float z1 = in[2];
    float x2 = x1;
    float y2 = y1 * cp - z1 * sp;
    float z2 = y1 * sp + z1 * cp;
    out[0] = x2 * cy + z2 * sy;
    out[1] = y2;
    out[2] = -x2 * sy + z2 * cy;
}

static bool mws_pel_live(uint32_t h, uint32_t pid, uint32_t channel) {
    if (h < 0x10000u || !pid || channel < 0x10000u) return false;
    uint32_t got = read32(MAIN + 0x18394b0u);
    uint32_t mgr = got ? read32(got) : 0u;
    if (!mgr) return false;
    uint32_t id = read32(channel + 4u);
    uint32_t table = read32(mgr + 96u);
    uint32_t pel = (table && id < read32(mgr + 92u)) ? read32(table + id * 4u) : 0u;
    return pel && read32(h) == MAIN + 0x1731578u && read8(h + 48u) != 2u &&
        read32(h + 52u) == pel && read32(h + 64u) == 2u && read32(h + 436u) == pid;
}

static void mws_stop_pel(Cpu *c, uint32_t *h, uint32_t pid, uint32_t channel) {
    if (mws_pel_live(*h, pid, channel)) {
        guest_call4(c, RVA_EFX_STOP, *h, 0u, 0u, 0u);
        g_diag.pel_stop_cnt++;
    }
    *h = 0u;
}

static uint32_t mws_post_pel(
    Cpu *c, uint32_t owner, uint32_t pid,
    const float pos[3], const float deg[3], bool set_deg, float scale, bool set_scale, bool beam_req)
{
    if (!pid || read32(owner + 0xb624u) < 0x10000u) return 0u;
    uint32_t req = owner + 0xb640u;
    init_world_effect_req(c, owner, req, pos[0], pos[1], pos[2]);
    if (beam_req) write32(req + 8u, 3u);
    uint32_t flg = read32(req + 0x14u);
    if (set_deg) flg |= 2u;
    if (set_scale) flg |= 0x40000000u;
    write32(req + 0x14u, flg);
    if (set_deg) {
        writef32(req + 0x30u, deg[0]);
        writef32(req + 0x34u, deg[1]);
        writef32(req + 0x38u, deg[2]);
    }
    if (set_scale) {
        writef32(req + 0x40u, scale);
        writef32(req + 0x44u, scale);
        writef32(req + 0x48u, scale);
    }
    uint32_t h = guest_call4(c, RVA_POST_PEL_EFFECT, owner, 2u, pid, req);
    if (h >= 0x10000u) g_diag.pel_post_cnt++;
    return h;
}

static void mws_pose_effect(Cpu *c, uint32_t h, const NefMwsShell *s) {
    if (!h) return;
    float deg[3] = {
        (float)s->pitch_u16 * (360.0f / 65536.0f),
        (float)s->yaw_u16 * (360.0f / 65536.0f),
        (float)s->roll_u16 * (360.0f / 65536.0f),
    };
    a05_pose_world(c, h, s->pos, deg);
}

static void mws_retire_slot(Cpu *c, NefMwsShell *s) {
    if (!s->active) return;
    if (s->hit_id && s->owner) {
        nef_mws_cancel(s->owner, s->hit_id);
        s->hit_id = 0u;
    }
    for (unsigned i = 0u; i < 4u; i++) {
        if (s->fx[i] && c) mws_stop_pel(c, &s->fx[i], s->pid[i], s->channel);
        s->fx[i] = 0u;
        s->pid[i] = 0u;
    }
    memset(s, 0, sizeof(*s));
}

static void nef_mws_retire_all(Cpu *c, uint32_t owner) {
    for (unsigned i = 0u; i < NEF_MWS_CAP; i++) {
        if (!g_mws_shells[i].active) continue;
        if (owner == 0u || g_mws_shells[i].owner == owner) {
            mws_retire_slot(c, &g_mws_shells[i]);
        }
    }
}

static void mws_move06_pose(NefMwsShell *s, uint32_t owner, float frame) {
    float d = move06_distance(frame);
    float degrees = move06_angle(frame);
    if (s->sub == 10u || s->sub == 11u) degrees = -degrees;
    uint16_t a = (uint16_t)(int32_t)(degrees * 65536.0f / 360.0f + 0.5f);
    uint16_t yaw = read16(owner + 0xfecu);
    float arc = (float)a * (6.2831853071795864769f / 65536.0f);
    float root = (float)yaw * (6.2831853071795864769f / 65536.0f);
    float ax = sinf(arc) * d, az = cosf(arc) * d;
    s->pos[0] = readf32(owner + 0x40u) + cosf(root) * ax + sinf(root) * az;
    s->pos[1] = readf32(owner + 0x44u);
    s->pos[2] = readf32(owner + 0x48u) - sinf(root) * ax + cosf(root) * az;
    memcpy(s->prev_pos, s->pos, sizeof(s->pos));
    s->pitch_u16 = 0u;
    s->yaw_u16 = (uint16_t)(yaw + a);
    s->roll_u16 = 0u;
}

static bool mws_a05_terrain(Cpu *c, const NefMwsShell *s, const float prev[3], float *hit_y) {
    uint32_t got = read32(MAIN + 0x1839320u), mgr = got ? read32(got) : 0u;
    GuestFn fn = lookup(MAIN + 0x182f70u);
    if (!mgr || !fn) return false;
    Cpu saved = *c;
    uint32_t sp = (saved.r[13] - 128u) & ~15u;
    uint8_t old[128];
    memcpy(old, (void *)(GB + sp), 128u);
    memset((void *)(GB + sp), 0, 128u);
    for (unsigned i = 0u; i < 3u; i++) {
        writef32(sp + 32u + 4u * i, prev[i] - (i == 1u ? 200.0f : 0.0f));
        writef32(sp + 48u + 4u * i, s->pos[i] - (i == 1u ? 200.0f : 0.0f));
    }
    write32(sp, sp + 64u);
    write32(sp + 12u, 2u);
    write32(sp + 16u, 0xffffu);
    write32(sp + 20u, 0x400u);
    c->r[0] = mgr;
    c->r[1] = sp + 32u;
    c->r[2] = sp + 48u;
    c->r[3] = read8(s->owner + 0x1054u);
    c->r[13] = sp;
    c->pc = MAIN + 0x182f70u;
    bool outer = g_in_guest_call;
    g_in_guest_call = true;
    fn(c);
    g_in_guest_call = outer;
    bool hit = c->r[0] != 0u;
    if (hit) *hit_y = readf32(sp + 68u);
    *c = saved;
    memcpy((void *)(GB + sp), old, 128u);
    return hit;
}

static void spawn_nef_shell00_ex(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    float vx, float vy, float vz,
    uint16_t pitch_u16, uint16_t yaw_u16,
    float scale, float lifetime)
{
    if (!actor || sub_id < 6u || sub_id > 35u) return;
    NefMwsShell *s = NULL;
    for (unsigned i = 0u; i < NEF_MWS_CAP; i++) {
        if (!g_mws_shells[i].active) { s = &g_mws_shells[i]; break; }
    }
    if (!s) {
        mws_retire_slot(c, &g_mws_shells[0]);
        s = &g_mws_shells[0];
    }
    memset(s, 0, sizeof(*s));
    const NefSubHitSpec *spec = &kNefSubHit[sub_id];
    s->active = true;
    s->sub = (uint16_t)sub_id;
    s->owner = actor;
    s->channel = read32(actor + 0xb624u);
    s->area = read8(actor + 0x1054u);
    s->scale = (scale > 0.0f) ? scale : 1.0f;
    s->base[0] = wx; s->base[1] = wy; s->base[2] = wz;
    s->pos[0] = wx;  s->pos[1] = wy;  s->pos[2] = wz;
    s->prev_pos[0] = wx; s->prev_pos[1] = wy; s->prev_pos[2] = wz;
    s->vel[0] = vx;  s->vel[1] = vy;  s->vel[2] = vz;
    s->pitch_u16 = pitch_u16;
    s->yaw_u16 = yaw_u16;
    s->base_yaw = yaw_u16;
    s->delay_rem = (float)spec->delay;
    s->dur_rem = (float)spec->duration;
    s->hit_active = (spec->shape_count > 0u);

    float deg[3] = {
        (float)pitch_u16 * (360.0f / 65536.0f),
        (float)yaw_u16 * (360.0f / 65536.0f),
        0.0f,
    };

    if (sub_id == 6u) {
        s->life = (lifetime > 0.0f) ? lifetime : 200.0f;
        s->pid[0] = 2306u;
        s->fx[0] = mws_post_pel(c, actor, 2306u, s->pos, deg, true, s->scale, true, false);
    } else if (sub_id == 7u || sub_id == 8u || sub_id == 10u || sub_id == 11u) {
        mws_move06_pose(s, actor, 0.0f);
    } else if (sub_id == 9u) {
        s->phase = 0u;
        s->life = 60.0f; /* 60 half-dt -> 10 half-dt tail */
        s->pid[0] = NEF_MOVE07_PEL_SHELL;
        s->fx[0] = mws_post_pel(c, actor, NEF_MOVE07_PEL_SHELL, s->pos, deg, true, s->scale * 0.8f, true, false);
    } else if (sub_id == 12u || sub_id == 13u) {
        float wdeg[3] = { 0.0f, (float)yaw_u16 * (360.0f / 65536.0f), 0.0f };
        mws_post_pel(c, actor, sub_id == 12u ? 2317u : 2318u, s->pos, wdeg, true, 1.0f, false, false);
    } else if (sub_id >= 14u && sub_id <= 17u) {
        s->life = 100.0f; /* 100 half-dt cap */
        uint32_t pid = 2321u + (sub_id - 14u);
        s->pid[0] = pid;
        s->fx[0] = mws_post_pel(c, actor, pid, s->pos, deg, true, s->scale, true, false);
    } else if (sub_id >= 18u && sub_id <= 22u) {
        unsigned v = sub_id - 18u;
        s->hit_active = false; /* Rising stones cannot attack until frame 397 */
        s->pos[1] += a05_curve(a05_height[v], 3u, 0.0f);
        memcpy(s->prev_pos, s->pos, sizeof(s->pos));
        s->time = readf32(actor + 0x500u);
        s->life = 300.0f;
        s->pitch_u16 = (uint16_t)(int32_t)(a05_curve(a05_pitch[v], 4u, 0.0f) * (65536.0f / 360.0f) + 0.5f);
        s->yaw_u16 = (uint16_t)(s->base_yaw + 16384u);
        s->roll_u16 = (uint16_t)(move05_random() % 65535u);
        float sdeg[3] = {
            (float)s->pitch_u16 * (360.0f / 65536.0f),
            (float)s->yaw_u16 * (360.0f / 65536.0f),
            (float)s->roll_u16 * (360.0f / 65536.0f),
        };
        s->pid[0] = 2326u;
        s->fx[0] = mws_post_pel(c, actor, 2326u, s->pos, sdeg, true, 0.7f, true, false);
    } else if (sub_id >= 23u && sub_id <= 35u) {
        s->life = (sub_id == 30u) ? 126.0f
                : (sub_id == 32u || sub_id == 33u) ? 150.0f
                : (sub_id >= 31u) ? 90.0f
                : (sub_id == 26u || sub_id == 27u) ? 60.0f
                : 36.0f;
        if (sub_id == 32u || sub_id == 33u) s->hit_active = false;
        uint32_t pid = (sub_id == 24u) ? 2488u
                     : (sub_id == 23u || sub_id == 25u) ? 2489u
                     : (sub_id < 30u) ? (2484u + (uint32_t)(sub_id == 27u || sub_id == 29u))
                     : (sub_id == 32u || sub_id == 33u) ? (2495u + (uint32_t)(sub_id == 33u))
                     : 0u;
        s->pid[0] = pid;
        if (pid) {
            s->fx[0] = mws_post_pel(c, actor, pid, s->pos, deg, true, 1.0f, false, true);
        }
    }
    g_diag.shells_spawned++;
}

static void spawn_nef_shell00_angles(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    uint16_t pitch_u16, uint16_t yaw_u16,
    float scale, float lifetime)
{
    spawn_nef_shell00_ex(c, actor, sub_id, wx, wy, wz, 0.0f, 0.0f, 0.0f, pitch_u16, yaw_u16, scale, lifetime);
}

static void spawn_nef_shell00(
    Cpu *c, uint32_t actor, uint32_t sub_id,
    float wx, float wy, float wz,
    float vx, float vy, float vz,
    float scale, float lifetime)
{
    float horiz = sqrtf(vx * vx + vz * vz);
    uint16_t pitch_u16 = 0u;
    uint16_t yaw_u16 = read16(actor + 0xfecu);
    if (horiz > 0.01f || fabsf(vy) > 0.01f) {
        pitch_u16 = (uint16_t)(int32_t)floorf(atan2f(-vy, horiz) * (32768.0f / 3.1415926535f) + 0.5f);
        yaw_u16 = (uint16_t)(int32_t)floorf(atan2f(vx, vz) * (32768.0f / 3.1415926535f) + 0.5f);
    }
    spawn_nef_shell00_ex(c, actor, sub_id, wx, wy, wz, vx, vy, vz, pitch_u16, yaw_u16, scale, lifetime);
}

static void mws_submit_hitbox(NefMwsShell *s, float gdt, bool local) {
    if (!s->hit_active) return;
    const NefSubHitSpec *spec = &kNefSubHit[s->sub];
    if (spec->shape_count == 0u) { s->hit_active = false; return; }

    /* Exact XR delay admission rule (replaces 0x16919C / 0x169328 hooks). */
    bool xr_gate = (s->sub == 7u || s->sub == 8u || s->sub == 10u || s->sub == 11u ||
                    (s->sub >= 23u && s->sub <= 35u && s->sub != 32u && s->sub != 33u));
    if (s->delay_rem > 0.0f) {
        float old_d = s->delay_rem;
        s->delay_rem -= gdt;
        if (xr_gate && old_d - gdt > -2.0f) {
            if (s->delay_rem < 0.0f) s->delay_rem = 0.0f;
            return;
        }
        if (s->delay_rem < 0.0f) {
            s->dur_rem += s->delay_rem;
            s->delay_rem = 0.0f;
        } else {
            return;
        }
    }

    if (s->dur_rem <= 0.0f) {
        if (s->hit_id) { nef_mws_cancel(s->owner, s->hit_id); s->hit_id = 0u; }
        s->hit_active = false;
        return;
    }

    if (local) {
        if (!s->hit_id) {
            s->hit_id = nef_mws_spawn_group(
                s->owner, kNefHdsRows[spec->hds_idx], spec->hts_grp, spec->shape_count, 0xFFFFu);
        }
        if (s->hit_id) {
            uint32_t rec = read32(s->owner + 0x1428u);
            /* rec + 0x384 already holds quest attack_rate * (1.2 when raised via SDK attack_rate_bonus). */
            float rate = (rec >= 0x10000u) ? readf32(rec + 0x384u) : 1.0f;
            float raw_p = (float)spec->power * rate * spec->mv;
            uint16_t pwr = (raw_p > 32767.0f) ? 32767u : (raw_p < 1.0f ? 1u : (uint16_t)(raw_p + 0.5f));
            NefMwsCapsule caps[4];
            for (unsigned i = 0u; i < spec->shape_count; i++) {
                const NefHtsShape *sh = &spec->shapes[i];
                caps[i].duration = 1.0f;
                caps[i].power = pwr;
                caps[i].amount = spec->amount;
                caps[i].status_flags = spec->status_flags;
                caps[i].radius = sh->radius * s->scale;
                if (!sh->is_capsule) {
                    memcpy(caps[i].previous, s->prev_pos, 12u);
                    memcpy(caps[i].current, s->pos, 12u);
                } else {
                    float lp0[3] = { sh->p0[0], sh->p0[1], sh->p0[2] };
                    float lp1[3] = { sh->p1[0], sh->p1[1], sh->p1[2] };
                    float wp0[3], wp1[3];
                    mws_rot_order4(lp0, s->pitch_u16, s->yaw_u16, s->roll_u16, wp0);
                    mws_rot_order4(lp1, s->pitch_u16, s->yaw_u16, s->roll_u16, wp1);
                    for (unsigned k = 0u; k < 3u; k++) {
                        caps[i].previous[k] = s->pos[k] + wp0[k];
                        caps[i].current[k] = s->pos[k] + wp1[k];
                    }
                }
            }
            nef_mws_sweep_group(s->owner, s->hit_id, caps, spec->shape_count);
        }
    }

    s->dur_rem -= gdt;
    if (s->dur_rem <= 0.0f) {
        if (s->hit_id) { nef_mws_cancel(s->owner, s->hit_id); s->hit_id = 0u; }
        s->hit_active = false;
    }
}

static void nef_mws_tick_all(Cpu *c, uint32_t actor, float dt, bool local) {
    uint32_t clk_ptr = read32(MAIN + 0x2126764u);
    float gdt = clk_ptr ? readf32(clk_ptr + 104u) : dt;
    float half = dt * 0.5f;

    for (unsigned i = 0u; i < NEF_MWS_CAP; i++) {
        NefMwsShell *s = &g_mws_shells[i];
        if (!s->active || s->owner != actor) continue;

        bool owner_ok = move05_unit_live(actor) && read32(actor + 0xb624u) == s->channel;
        if (!owner_ok) {
            mws_retire_slot(c, s);
            continue;
        }

        unsigned sub = s->sub;
        bool retire = false;

        if (sub == 6u) {
            s->life -= dt;
            if (s->life <= 0.0f || !mws_pel_live(s->fx[0], 2306u, s->channel)) retire = true;
            else mws_submit_hitbox(s, gdt, local);
        } else if (sub == 7u || sub == 8u || sub == 10u || sub == 11u) {
            mws_move06_pose(s, actor, readf32(actor + 0x500u));
            mws_submit_hitbox(s, gdt, local);
            if (!s->hit_active) retire = true;
        } else if (sub == 9u) {
            s->life -= half;
            if (s->phase == 0u && s->life < 0.0f) {
                mws_stop_pel(c, &s->fx[0], s->pid[0], s->channel);
                s->phase = 2u;
                s->life = 10.0f;
            } else if (s->phase == 2u && s->life < 0.0f) {
                retire = true;
            }
            if (!retire && s->hit_active) mws_submit_hitbox(s, gdt, local);
        } else if (sub == 12u || sub == 13u) {
            memcpy(s->prev_pos, s->pos, 12u);
            for (unsigned k = 0u; k < 3u; k++) s->pos[k] += s->vel[k] * dt;
            mws_submit_hitbox(s, gdt, local);
            if (!s->hit_active) retire = true;
        } else if (sub >= 14u && sub <= 17u) {
            s->life -= half;
            mws_submit_hitbox(s, gdt, local);
            if (!s->hit_active || s->life < 0.0f) retire = true;
        } else if (sub >= 18u && sub <= 22u) {
            unsigned v = sub - 18u;
            if (s->finishing) {
                if (s->phase == 0u) {
                    for (unsigned k = 0u; k < 4u; k++) mws_stop_pel(c, &s->fx[k], s->pid[k], s->channel);
                    float sdeg[3] = {
                        (float)s->pitch_u16 * (360.0f / 65536.0f),
                        (float)s->yaw_u16 * (360.0f / 65536.0f),
                        (float)s->roll_u16 * (360.0f / 65536.0f),
                    };
                    s->pid[3] = 2329u;
                    s->fx[3] = mws_post_pel(c, actor, 2329u, s->pos, sdeg, true, 0.7f, true, false);
                    s->phase = 1u;
                }
                s->life -= half;
                if (s->life < 0.0f) retire = true;
            } else {
                s->time += readf32(actor + 0x50cu) * dt;
                s->pitch_u16 = (uint16_t)(int32_t)(a05_curve(a05_pitch[v], 4u, s->time) * (65536.0f / 360.0f) + 0.5f);
                float yaw = (float)s->base_yaw * (6.2831853071795864769f / 65536.0f);
                float sy = sinf(yaw), cy = cosf(yaw);
                if (s->phase < 2u) {
                    if (s->phase == 0u) {
                        s->phase = 1u;
                        float sdeg[3] = {
                            (float)s->pitch_u16 * (360.0f / 65536.0f),
                            (float)s->yaw_u16 * (360.0f / 65536.0f),
                            (float)s->roll_u16 * (360.0f / 65536.0f),
                        };
                        s->pid[1] = 2327u;
                        s->fx[1] = mws_post_pel(c, actor, 2327u, s->pos, sdeg, true, 0.7f, true, false);
                        s->pid[2] = 2330u;
                        s->fx[2] = mws_post_pel(c, actor, 2330u, s->pos, sdeg, true, 0.7f, true, false);
                    }
                    memcpy(s->pos, s->base, 12u);
                    float height = a05_curve(a05_height[v], 3u, s->time);
                    s->pos[1] += height;
                    if (height > 0.7f * 1050.0f * 0.5f) mws_stop_pel(c, &s->fx[2], 2330u, s->channel);
                    float ay = (float)(move05_random() % 65535u) * (6.2831853071795864769f / 65536.0f);
                    float az = (float)(move05_random() % 65535u) * (6.2831853071795864769f / 65536.0f);
                    s->pos[0] += 10.0f * cosf(ay) * cosf(az);
                    s->pos[1] += 10.0f * cosf(ay) * sinf(az);
                    s->pos[2] -= 10.0f * sinf(ay);
                    memcpy(s->prev_pos, s->pos, 12u);
                    if (s->time >= 397.0f) {
                        s->phase = 2u;
                        s->vel[0] = sy * 110.0f; s->vel[1] = 0.0f; s->vel[2] = cy * 110.0f;
                        s->acc[0] = 0.0f; s->acc[1] = -2.8f; s->acc[2] = 0.0f;
                        s->hit_active = true;
                        s->delay_rem = 0.0f;
                        s->dur_rem = 100.0f;
                    }
                } else {
                    s->dur_rem = 100.0f; /* Moving persistent stone refreshes duration */
                    float prev[3];
                    memcpy(prev, s->pos, 12u);
                    float step = (float)(int32_t)(half * 1000.0f) * 0.001f;
                    for (unsigned k = 0u; k < 3u; k++) {
                        s->pos[k] += s->vel[k] * step;
                        s->vel[k] += s->acc[k] * step;
                    }
                    if (s->vel[0] * s->acc[0] + s->vel[2] * s->acc[2] > 0.0f) {
                        s->vel[0] = s->vel[2] = 0.0f;
                    }
                    if (s->phase >= 3u) {
                        s->roll_u16 = (uint16_t)(s->roll_u16 + s->spin);
                        if (s->spin) s->spin = (s->spin < 9u) ? 0u : (s->spin - 9u);
                    }
                    float ground = 0.0f;
                    if (mws_a05_terrain(c, s, prev, &ground)) {
                        s->pos[1] = ground + 200.0f;
                        float sdeg[3] = {
                            (float)s->pitch_u16 * (360.0f / 65536.0f),
                            (float)s->yaw_u16 * (360.0f / 65536.0f),
                            (float)s->roll_u16 * (360.0f / 65536.0f),
                        };
                        if (s->phase == 2u) {
                            s->phase = 3u;
                            s->vel[1] = 35.0f;
                            s->spin = (uint16_t)(int32_t)(half * 3.0f * (65536.0f / 360.0f) + 0.5f);
                            s->acc[0] = -0.3f * sy; s->acc[1] = -2.8f; s->acc[2] = -0.3f * cy;
                            mws_post_pel(c, actor, 2331u, s->pos, sdeg, true, 0.7f, true, false);
                            move07_play_world_se(c, actor, 10092u, s->pos[0], s->pos[1], s->pos[2]);
                        } else if (s->phase == 3u) {
                            s->phase = 4u;
                            s->vel[1] = 15.0f;
                        } else if (s->phase == 4u) {
                            s->phase = 5u;
                            s->vel[1] = 0.0f;
                            s->acc[0] = -0.6f * sy; s->acc[1] = 0.0f; s->acc[2] = -0.6f * cy;
                            mws_stop_pel(c, &s->fx[1], 2327u, s->channel);
                            s->pid[1] = 2328u;
                            s->fx[1] = mws_post_pel(c, actor, 2328u, s->pos, sdeg, true, 0.7f, true, false);
                        }
                    }
                    memcpy(s->prev_pos, s->pos, 12u);
                    mws_submit_hitbox(s, gdt, local);
                }
                for (unsigned k = 0u; k < 2u; k++) {
                    if (mws_pel_live(s->fx[k], s->pid[k], s->channel)) mws_pose_effect(c, s->fx[k], s);
                }
                s->life -= half;
                if (s->life < 0.0f) {
                    s->finishing = true;
                    s->phase = 0u;
                    s->life = 30.0f;
                    s->hit_active = false;
                    if (s->hit_id) { nef_mws_cancel(s->owner, s->hit_id); s->hit_id = 0u; }
                }
            }
        } else if (sub == 32u || sub == 33u) {
            uint32_t pl = basic_local_player();
            if (s->phase) {
                s->life -= half;
                if (s->life < 0.0f) retire = true;
            } else if (!move05_unit_live(pl)) {
                s->phase = 1u; s->life = 10.0f;
                mws_stop_pel(c, &s->fx[0], s->pid[0], s->channel);
            } else if (read8(pl + 0x1054u) == s->area) {
                s->life -= half;
                if (s->life < 0.0f) {
                    s->phase = 1u; s->life = 10.0f;
                    mws_stop_pel(c, &s->fx[0], s->pid[0], s->channel);
                } else {
                    if ((unsigned)(s->clock / 30.0f) != (unsigned)(fmaxf(0.0f, s->clock - half) / 30.0f)) {
                        move07_play_world_se(c, actor, sub == 32u ? 10094u : 10095u,
                                             s->pos[0], s->pos[1], s->pos[2]);
                    }
                    s->clock += half;
                    g_basic_pull.owner = actor;
                    g_basic_pull.channel = s->channel;
                    memcpy(g_basic_pull.p, s->pos, 12u);
                    g_basic_pull.speed = (sub == 32u) ? 8.0f : 12.0f;
                    g_basic_pull.left = 2.0f;
                    g_basic_pull.area = s->area;
                }
            }
        } else if (sub == 30u) {
            if (read16(actor + 0x4b4u) != NEF_BASIC_M50 || s->life <= 0.0f) {
                retire = true;
            } else {
                float from[3], to[3], hit[3], bpos[3], bdeg[3];
                if (basic_beam_ray(actor, from, to)) {
                    if (g_basic_beam.actor == actor && g_basic_beam.channel == s->channel &&
                        g_basic_beam.epoch == g_nef.motion_epoch &&
                        mws_pel_live(g_basic_beam.stream, 2503u, s->channel) &&
                        basic_stream_pose(from, to, bpos, bdeg)) {
                        a05_pose_world(c, g_basic_beam.stream, bpos, bdeg);
                    }
                    unsigned land = 0u;
                    bool contact = basic_segment(c, actor, from, to, 0x10u, hit, &land);
                    memcpy(s->prev_pos, from, 12u);
                    memcpy(s->pos, to, 12u);
                    s->dur_rem = 99.0f;
                    mws_submit_hitbox(s, gdt, local);
                    unsigned family = (land & 0x406u) ? 1u : (land & 0x2080u) ? 2u : 0u;
                    uint32_t pid = (family == 2u) ? 2499u : (2486u + family);
                    float ydeg[3] = { 0.0f, (float)read16(actor + 0xfecu) * (360.0f / 65536.0f), 0.0f };
                    if (!contact) {
                        mws_stop_pel(c, &s->fx[0], s->pid[0], s->channel);
                        s->pid[0] = 0u;
                    } else {
                        bool first_contact = (s->pid[0] == 0u);
                        if (s->pid[0] != pid || !mws_pel_live(s->fx[0], s->pid[0], s->channel)) {
                            mws_stop_pel(c, &s->fx[0], s->pid[0], s->channel);
                            s->pid[0] = pid;
                            s->fx[0] = mws_post_pel(c, actor, pid, hit, ydeg, true, 1.0f, true, true);
                            if (first_contact) {
                                mws_post_pel(c, actor, 2500u + family, hit, ydeg, true, 1.0f, true, true);
                            }
                        }
                        if (mws_pel_live(s->fx[0], s->pid[0], s->channel)) {
                            basic_update_world_effect(c, s->fx[0], hit, ydeg);
                        }
                    }
                }
                s->life -= half;
            }
        } else if (sub == 31u || sub == 34u || sub == 35u) {
            mws_submit_hitbox(s, gdt, local);
            if (!s->hit_active) retire = true;
            if (sub == 31u) { s->life -= half; if (s->life < 0.0f) retire = true; }
        } else if (sub >= 23u && sub <= 29u) {
            if (s->phase) {
                s->life -= half;
                if (s->life < 0.0f) retire = true;
            } else {
                s->life -= half;
                float prev[3], hit[3];
                memcpy(prev, s->pos, 12u);
                memcpy(s->prev_pos, s->pos, 12u);
                bool contact = false;
                unsigned land = 0u;
                if (s->life >= 0.0f) {
                    for (unsigned k = 0u; k < 3u; k++) s->pos[k] += s->vel[k] * dt;
                    contact = basic_segment(c, actor, prev, s->pos, 0x30u, hit, &land);
                }
                if (s->life < 0.0f || contact) {
                    s->phase = 1u;
                    s->life = 10.0f;
                    s->hit_active = false;
                    if (s->hit_id) { nef_mws_cancel(s->owner, s->hit_id); s->hit_id = 0u; }
                    if (contact) {
                        memcpy(s->pos, hit, 12u);
                        memcpy(s->prev_pos, hit, 12u);
                        float hdeg[3] = {
                            (float)s->pitch_u16 * (360.0f / 65536.0f),
                            (float)s->yaw_u16 * (360.0f / 65536.0f),
                            0.0f,
                        };
                        uint32_t child;
                        if (sub <= 25u) {
                            mws_post_pel(c, actor, sub == 24u ? 2497u : 2498u, hit, hdeg, true, 1.0f, false, true);
                            child = (sub == 24u) ? 34u : 35u;
                            guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0xffffffffu, 5u, 0u);
                        } else {
                            unsigned raised = (sub == 27u || sub == 29u);
                            mws_post_pel(c, actor, 2493u + raised, hit, hdeg, true, 1.0f, false, true);
                            child = 32u + raised;
                        }
                        spawn_nef_shell00(c, actor, child, hit[0], hit[1], hit[2], 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
                    }
                    mws_stop_pel(c, &s->fx[0], s->pid[0], s->channel);
                } else {
                    mws_submit_hitbox(s, gdt, local);
                    if (mws_pel_live(s->fx[0], s->pid[0], s->channel)) mws_pose_effect(c, s->fx[0], s);
                }
            }
        }

        if (retire) {
            mws_retire_slot(c, s);
        }
    }
}

#endif
