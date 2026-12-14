#pragma once
/* MH3U-faithful underwater 3D monster pushbox for WaterSwim.dll (11582 & 11503).
 *
 * Pure geometry/synthesis helpers above `#ifndef WATER_PUSHBOX_GEOM_ONLY` are
 * compiled directly into both WaterSwim.dll and the host-side geometry test.
 */
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

enum {
    WATER_PUSH_MAX_CONTACTS = 3u,
    WATER_PUSH_BONE_HEAD    = 4u,
    WATER_PUSH_BONE_FOOT_L  = 16u,
    WATER_PUSH_BONE_FOOT_R  = 19u,
};

#define WATER_PUSH_PLAYER_RADIUS  40.0f
#define WATER_PUSH_FALLBACK_Y_OFF (-50.0f)
#define WATER_PUSH_LEN_EPS        0.001f
#define WATER_PUSH_NORM_EPS       1.1920929e-7f
#define WATER_PUSH_MAX_STEP       120.0f
#define WATER_PUSH_MAX_TOTAL      160.0f
#define WATER_PUSH_MAX_Y_REL      480.0f
#define WATER_PUSH_BONE_MAX_DIST  300.0f

typedef struct {
    float p0[3];
    float p1[3];
    float radius;
    bool  is_capsule;
} WaterPushCapsule;

typedef struct {
    float    sum[3];
    float    max_len2;
    unsigned count;
} WaterPushAccum;

static inline bool water_push_vec3_finite(const float v[3]) {
    return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

static inline float water_push_dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline float water_push_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline void water_push_sub3(float out[3], const float a[3], const float b[3]) {
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

static inline void water_push_fallback_perp(const float axis[3], float out[3]) {
    /* Deterministic unit vector perpendicular to `axis` (or +X if degenerate). */
    float ax = fabsf(axis[0]), ay = fabsf(axis[1]), az = fabsf(axis[2]);
    if (ax + ay + az <= 1e-6f) {
        out[0] = 1.0f; out[1] = 0.0f; out[2] = 0.0f;
        return;
    }
    float ref[3] = {0.0f, 1.0f, 0.0f};
    if (ay > 0.9f * sqrtf(ax * ax + ay * ay + az * az)) {
        ref[0] = 1.0f; ref[1] = 0.0f; ref[2] = 0.0f;
    }
    /* cross(axis, ref) */
    out[0] = axis[1] * ref[2] - axis[2] * ref[1];
    out[1] = axis[2] * ref[0] - axis[0] * ref[2];
    out[2] = axis[0] * ref[1] - axis[1] * ref[0];
    float len = sqrtf(water_push_dot3(out, out));
    if (len > 1e-6f) {
        out[0] /= len; out[1] /= len; out[2] /= len;
    } else {
        out[0] = 1.0f; out[1] = 0.0f; out[2] = 0.0f;
    }
}

/* MH3U 0x0213c148 player 3D push capsule construction.
 * M = 0.5*(bone19 + bone16) + push_accum, H = bone4 + push_accum.
 * Endpoints inset by r = 40.0f along dir = normalize(H - M).
 * Degenerates cleanly to sphere at (player.x, player.y - 50, player.z), r = 40
 * when bones are unavailable/invalid or |H - M| <= 0.001f. */
static inline void water_push_build_player_capsule(
    const float player_pos[3],
    const float push_accum[3],
    bool bones_valid,
    const float bone4[3],
    const float bone16[3],
    const float bone19[3],
    WaterPushCapsule *out)
{
    out->radius = WATER_PUSH_PLAYER_RADIUS;
    out->is_capsule = false;

    if (bones_valid &&
        water_push_vec3_finite(player_pos) &&
        water_push_vec3_finite(bone4) &&
        water_push_vec3_finite(bone16) &&
        water_push_vec3_finite(bone19))
    {
        float d4[3], d16[3], d19[3];
        water_push_sub3(d4, bone4, player_pos);
        water_push_sub3(d16, bone16, player_pos);
        water_push_sub3(d19, bone19, player_pos);
        float max2 = WATER_PUSH_BONE_MAX_DIST * WATER_PUSH_BONE_MAX_DIST;
        if (water_push_dot3(d4, d4) <= max2 &&
            water_push_dot3(d16, d16) <= max2 &&
            water_push_dot3(d19, d19) <= max2)
        {
            float M[3], H[3], v[3];
            for (unsigned i = 0; i < 3; i++) {
                M[i] = 0.5f * (bone19[i] + bone16[i]) + push_accum[i];
                H[i] = bone4[i] + push_accum[i];
                v[i] = H[i] - M[i];
            }
            float len = sqrtf(water_push_dot3(v, v));
            if (isfinite(len) && len > WATER_PUSH_LEN_EPS) {
                if (len > 2.0f * WATER_PUSH_PLAYER_RADIUS) {
                    float inv = WATER_PUSH_PLAYER_RADIUS / len;
                    for (unsigned i = 0; i < 3; i++) {
                        out->p0[i] = M[i] + v[i] * inv;
                        out->p1[i] = H[i] - v[i] * inv;
                    }
                    out->is_capsule = true;
                } else {
                    for (unsigned i = 0; i < 3; i++) {
                        float mid = 0.5f * (M[i] + H[i]);
                        out->p0[i] = mid;
                        out->p1[i] = mid;
                    }
                    out->is_capsule = false;
                }
                return;
            }
        }
    }

    /* Fallback sphere centered at player body (y - 50), r = 40. */
    out->p0[0] = player_pos[0] + push_accum[0];
    out->p0[1] = player_pos[1] + WATER_PUSH_FALLBACK_Y_OFF + push_accum[1];
    out->p0[2] = player_pos[2] + push_accum[2];
    out->p1[0] = out->p0[0];
    out->p1[1] = out->p0[1];
    out->p1[2] = out->p0[2];
    out->is_capsule = false;
}

/* Closest points between segments [p0,p1] and [q0,q1] (Ericson RTCD 5.1.9). */
static inline void water_push_closest_segments(
    const float p0[3], const float p1[3],
    const float q0[3], const float q1[3],
    float cp[3], float cq[3])
{
    float d1[3], d2[3], r[3];
    water_push_sub3(d1, p1, p0);
    water_push_sub3(d2, q1, q0);
    water_push_sub3(r, p0, q0);
    float a = water_push_dot3(d1, d1);
    float e = water_push_dot3(d2, d2);
    float f = water_push_dot3(d2, r);
    float s = 0.0f, t = 0.0f;
    const float EPS = 1e-8f;

    if (a <= EPS && e <= EPS) {
        s = 0.0f; t = 0.0f;
    } else if (a <= EPS) {
        s = 0.0f;
        t = water_push_clampf(f / e, 0.0f, 1.0f);
    } else {
        float c = water_push_dot3(d1, r);
        if (e <= EPS) {
            t = 0.0f;
            s = water_push_clampf(-c / a, 0.0f, 1.0f);
        } else {
            float b = water_push_dot3(d1, d2);
            float denom = a * e - b * b;
            if (denom > EPS) {
                s = water_push_clampf((b * f - c * e) / denom, 0.0f, 1.0f);
            } else {
                s = 0.0f;
            }
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = water_push_clampf(-c / a, 0.0f, 1.0f);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = water_push_clampf((b - c) / a, 0.0f, 1.0f);
            }
        }
    }

    for (unsigned i = 0; i < 3; i++) {
        cp[i] = p0[i] + d1[i] * s;
        cq[i] = q0[i] + d2[i] * t;
    }
}

/* 3D Capsule vs Sphere (GU rBodyData type 1).
 * Outputs push vector moving player capsule OUT of monster sphere. */
static inline bool water_push_capsule_vs_sphere(
    const WaterPushCapsule *cap,
    const float sc[3], float sr,
    float push_out[3])
{
    if (!water_push_vec3_finite(sc) || !(sr > 0.0f) || !isfinite(sr)) return false;

    float ab[3], as[3], cp[3];
    water_push_sub3(ab, cap->p1, cap->p0);
    water_push_sub3(as, sc, cap->p0);
    float ab2 = water_push_dot3(ab, ab);
    float t = ab2 > 1e-8f ? water_push_clampf(water_push_dot3(as, ab) / ab2, 0.0f, 1.0f) : 0.0f;
    for (unsigned i = 0; i < 3; i++) cp[i] = cap->p0[i] + ab[i] * t;

    float diff[3];
    water_push_sub3(diff, cp, sc);
    float dist2 = water_push_dot3(diff, diff);
    float rsum = cap->radius + sr;
    if (dist2 >= rsum * rsum) return false;

    if (dist2 > 1e-8f) {
        float dist = sqrtf(dist2);
        float scale = (rsum - dist) / dist;
        push_out[0] = diff[0] * scale;
        push_out[1] = diff[1] * scale;
        push_out[2] = diff[2] * scale;
    } else {
        float perp[3];
        water_push_fallback_perp(ab, perp);
        push_out[0] = perp[0] * rsum;
        push_out[1] = perp[1] * rsum;
        push_out[2] = perp[2] * rsum;
    }
    return true;
}

/* 3D Capsule vs Capsule (GU rBodyData type 2).
 * Outputs push vector moving player capsule OUT of monster capsule. */
static inline bool water_push_capsule_vs_capsule(
    const WaterPushCapsule *cap,
    const float q0[3], const float q1[3], float qr,
    float push_out[3])
{
    if (!water_push_vec3_finite(q0) || !water_push_vec3_finite(q1) ||
        !(qr > 0.0f) || !isfinite(qr)) return false;

    float cp[3], cq[3], diff[3];
    water_push_closest_segments(cap->p0, cap->p1, q0, q1, cp, cq);
    water_push_sub3(diff, cp, cq);
    float dist2 = water_push_dot3(diff, diff);
    float rsum = cap->radius + qr;
    if (dist2 >= rsum * rsum) return false;

    if (dist2 > 1e-8f) {
        float dist = sqrtf(dist2);
        float scale = (rsum - dist) / dist;
        push_out[0] = diff[0] * scale;
        push_out[1] = diff[1] * scale;
        push_out[2] = diff[2] * scale;
    } else {
        float axis[3], perp[3];
        water_push_sub3(axis, q1, q0);
        water_push_fallback_perp(axis, perp);
        push_out[0] = perp[0] * rsum;
        push_out[1] = perp[1] * rsum;
        push_out[2] = perp[2] * rsum;
    }
    return true;
}

/* 3D Capsule vs Cylinder (GU rBodyData type 3: endpoints q0..q1 + radius qr).
 * Outputs push vector moving player capsule OUT of monster cylinder. */
static inline bool water_push_capsule_vs_cylinder(
    const WaterPushCapsule *cap,
    const float q0[3], const float q1[3], float qr,
    float push_out[3])
{
    if (!water_push_vec3_finite(q0) || !water_push_vec3_finite(q1) ||
        !(qr > 0.0f) || !isfinite(qr)) return false;

    float axis[3];
    water_push_sub3(axis, q1, q0);
    float h = sqrtf(water_push_dot3(axis, axis));
    if (h <= 1e-4f) {
        return water_push_capsule_vs_sphere(cap, q0, qr, push_out);
    }
    float u[3] = { axis[0] / h, axis[1] / h, axis[2] / h };

    float cp[3], cq[3];
    water_push_closest_segments(cap->p0, cap->p1, q0, q1, cp, cq);

    float rel[3];
    water_push_sub3(rel, cp, q0);
    float s = water_push_dot3(rel, u);
    float rad[3] = {
        rel[0] - s * u[0],
        rel[1] - s * u[1],
        rel[2] - s * u[2],
    };
    float rho = sqrtf(water_push_dot3(rad, rad));

    if (s >= 0.0f && s <= h) {
        /* Lateral zone (or inside cylinder). */
        float rsum = qr + cap->radius;
        if (rho >= rsum) return false;
        float pen_rad = rsum - rho;
        float pen_lo  = s + cap->radius;
        float pen_hi  = (h - s) + cap->radius;
        if (rho < qr && pen_lo < pen_rad && pen_lo <= pen_hi) {
            push_out[0] = -u[0] * pen_lo;
            push_out[1] = -u[1] * pen_lo;
            push_out[2] = -u[2] * pen_lo;
        } else if (rho < qr && pen_hi < pen_rad) {
            push_out[0] = u[0] * pen_hi;
            push_out[1] = u[1] * pen_hi;
            push_out[2] = u[2] * pen_hi;
        } else if (rho > 1e-6f) {
            float sc = pen_rad / rho;
            push_out[0] = rad[0] * sc;
            push_out[1] = rad[1] * sc;
            push_out[2] = rad[2] * sc;
        } else {
            float perp[3];
            water_push_fallback_perp(u, perp);
            push_out[0] = perp[0] * rsum;
            push_out[1] = perp[1] * rsum;
            push_out[2] = perp[2] * rsum;
        }
        return true;
    }

    /* End-cap zone: clamp onto closest point on the near circular cap disk. */
    float sc_axis = s < 0.0f ? 0.0f : h;
    float radial_clamp = rho > qr ? (qr / rho) : 1.0f;
    float disk[3];
    for (unsigned i = 0; i < 3; i++) {
        disk[i] = q0[i] + u[i] * sc_axis + rad[i] * radial_clamp;
    }
    float diff[3];
    water_push_sub3(diff, cp, disk);
    float dist2 = water_push_dot3(diff, diff);
    if (dist2 >= cap->radius * cap->radius) return false;

    if (dist2 > 1e-8f) {
        float dist = sqrtf(dist2);
        float scale = (cap->radius - dist) / dist;
        push_out[0] = diff[0] * scale;
        push_out[1] = diff[1] * scale;
        push_out[2] = diff[2] * scale;
    } else {
        float sign = s < 0.0f ? -1.0f : 1.0f;
        push_out[0] = u[0] * sign * cap->radius;
        push_out[1] = u[1] * sign * cap->radius;
        push_out[2] = u[2] * sign * cap->radius;
    }
    return true;
}

/* 3D Capsule vs OBB (center, 3 orthonormal axes[3][3], half_extents[3]). */
static inline bool water_push_capsule_vs_obb(
    const WaterPushCapsule *cap,
    const float center[3],
    const float axes[3][3],
    const float half_extents[3],
    float push_out[3])
{
    if (!water_push_vec3_finite(center) || !water_push_vec3_finite(half_extents)) return false;

    /* Transform capsule segment into OBB local coordinates. */
    float lp0[3], lp1[3], d0[3], d1[3];
    water_push_sub3(d0, cap->p0, center);
    water_push_sub3(d1, cap->p1, center);
    for (unsigned i = 0; i < 3; i++) {
        lp0[i] = water_push_dot3(d0, axes[i]);
        lp1[i] = water_push_dot3(d1, axes[i]);
    }

    /* Sample segment to find closest point to local AABB [-ext, +ext]. */
    float best_dist2 = 1e30f;
    float best_p[3] = {lp0[0], lp0[1], lp0[2]};
    float best_b[3] = {0, 0, 0};
    const unsigned SAMPLES = 8u;
    for (unsigned k = 0; k <= SAMPLES; k++) {
        float t = (float)k / (float)SAMPLES;
        float p[3], b[3], diff[3];
        for (unsigned i = 0; i < 3; i++) {
            p[i] = lp0[i] + (lp1[i] - lp0[i]) * t;
            b[i] = water_push_clampf(p[i], -half_extents[i], half_extents[i]);
            diff[i] = p[i] - b[i];
        }
        float d2 = water_push_dot3(diff, diff);
        if (d2 < best_dist2) {
            best_dist2 = d2;
            for (unsigned i = 0; i < 3; i++) { best_p[i] = p[i]; best_b[i] = b[i]; }
        }
    }

    if (best_dist2 >= cap->radius * cap->radius) return false;

    float lpush[3] = {0.0f, 0.0f, 0.0f};
    if (best_dist2 > 1e-8f) {
        float dist = sqrtf(best_dist2);
        float scale = (cap->radius - dist) / dist;
        for (unsigned i = 0; i < 3; i++) lpush[i] = (best_p[i] - best_b[i]) * scale;
    } else {
        /* Closest segment point is inside the OBB: push out along shallowest face. */
        unsigned best_axis = 0;
        float min_pen = 1e30f;
        float sign = 1.0f;
        for (unsigned i = 0; i < 3; i++) {
            float pen_pos = half_extents[i] - best_p[i] + cap->radius;
            float pen_neg = half_extents[i] + best_p[i] + cap->radius;
            if (pen_pos < min_pen) { min_pen = pen_pos; best_axis = i; sign = 1.0f; }
            if (pen_neg < min_pen) { min_pen = pen_neg; best_axis = i; sign = -1.0f; }
        }
        lpush[best_axis] = sign * min_pen;
    }

    /* Rotate local push back to world space. */
    for (unsigned i = 0; i < 3; i++) {
        push_out[i] = axes[0][i] * lpush[0] + axes[1][i] * lpush[1] + axes[2][i] * lpush[2];
    }
    return true;
}

static inline bool water_push_accum_add(WaterPushAccum *acc, const float push[3]) {
    if (acc->count >= WATER_PUSH_MAX_CONTACTS) return false;
    if (!water_push_vec3_finite(push)) return false;
    float len2 = water_push_dot3(push, push);
    if (!(len2 > 1e-10f)) return false;
    acc->sum[0] += push[0];
    acc->sum[1] += push[1];
    acc->sum[2] += push[2];
    if (len2 > acc->max_len2) acc->max_len2 = len2;
    acc->count++;
    return true;
}

/* GU 0x17d60c..0x17d738 / MH3U 0x0213c8c0 synthesis:
 * direction = normalize(sum), magnitude = min(sqrt(max_len2), WATER_PUSH_MAX_STEP). */
static inline bool water_push_accum_finalize(const WaterPushAccum *acc, float out[3]) {
    if (!acc->count) return false;
    float sum_len = sqrtf(water_push_dot3(acc->sum, acc->sum));
    if (!isfinite(sum_len) || sum_len < WATER_PUSH_NORM_EPS) return false;
    float mag = sqrtf(acc->max_len2);
    if (!isfinite(mag) || !(mag > 0.0f)) return false;
    if (mag > WATER_PUSH_MAX_STEP) mag = WATER_PUSH_MAX_STEP;
    float scale = mag / sum_len;
    out[0] = acc->sum[0] * scale;
    out[1] = acc->sum[1] * scale;
    out[2] = acc->sum[2] * scale;
    return water_push_vec3_finite(out);
}

static inline void water_push_clamp_total(float v[3]) {
    if (!water_push_vec3_finite(v)) {
        v[0] = 0.0f; v[1] = 0.0f; v[2] = 0.0f;
        return;
    }
    if (v[1] > WATER_PUSH_MAX_Y_REL) v[1] = WATER_PUSH_MAX_Y_REL;
    else if (v[1] < -WATER_PUSH_MAX_Y_REL) v[1] = -WATER_PUSH_MAX_Y_REL;
    float len = sqrtf(water_push_dot3(v, v));
    if (len > WATER_PUSH_MAX_TOTAL && isfinite(len)) {
        float sc = WATER_PUSH_MAX_TOTAL / len;
        v[0] *= sc; v[1] *= sc; v[2] *= sc;
    }
}

#ifndef WATER_PUSHBOX_GEOM_ONLY


static uint32_t pushbox_scratch;
static bool water_push_entry_span(uint32_t entry,uint64_t *checked_end) {
    uint64_t end=(uint64_t)entry+0x2c;
    if(entry<4096 || end>0x100000000ULL)return false;
    for(uint64_t at=entry;at<end;) {
        if(at<*checked_end){at=*checked_end;continue;}
        MEMORY_BASIC_INFORMATION m;
        if(!VirtualQuery((void*)(GB+at),&m,sizeof m) || m.State!=MEM_COMMIT ||
           (m.Protect&PAGE_GUARD))return false;
        DWORD prot=m.Protect&255;
        if(prot!=PAGE_READWRITE && prot!=PAGE_EXECUTE_READWRITE &&
           prot!=PAGE_WRITECOPY && prot!=PAGE_EXECUTE_WRITECOPY)return false;
        uint64_t next=(uintptr_t)m.BaseAddress+m.RegionSize-GB;
        if(next<=at)return false;
        *checked_end=next;at=next;
    }
    return true;
}


static bool water_push_read_bone_world(uint32_t actor, unsigned bone_id, float out[3]) {
    if (bone_id >= 256u) return false;
    uint32_t lut = read32(actor + 0x498);
    if (!lut || !span(lut + bone_id, 1)) return false;
    uint8_t idx = u8(lut + bone_id);
    if (idx == 0xffu) return false;
    uint32_t bones = read32(actor + 0x494);
    uint32_t joint = bones + (uint32_t)idx * 0xa0u;
    if (!bones || !span(joint + 0x40, 12)) return false;
    out[0] = f32(joint + 0x40);
    out[1] = f32(joint + 0x44);
    out[2] = f32(joint + 0x48);
    return water_push_vec3_finite(out);
}

static bool water_push_exempt(uint32_t player) {
    if (forced(player)) return true;
    /* NOTE: s.hurt_position_ready is set to true EVERY frame by
     * water_motion_frame_begin / water_motion_scene_end whenever swimming!
     * Only s.hurt_active indicates an actual underwater hurt reaction. */
    if (s.hurt_active) return true;
    if (quest_is_a033() ? dragon.lever : facility.lever) return true;
    if (quest_is_m14() && s.shore_clip != 0) return true;
    if (s.native_carve) return true;
    if ((int16_t)u16(player + 0x13d6) <= 0) return true;
    if (f32(player + 0x14ac) > 0.0f) return true; /* GU 0x281920 invul/no-push timer */
    return false;
}

static void water_push_write_enemy(uint32_t enemy, const float push_e[3], float scale) {
    uint32_t sub = read32(enemy + 0x1428);
    if (!sub || !span(sub + 0x1ba, 1) || !span(sub + 0x530, 0x14)) return;
    float ex = f32(sub + 0x530) + push_e[0] * scale;
    float ez = f32(sub + 0x538) + push_e[2] * scale;
    float ey = 0.0f;
    uint8_t mode = u8(sub + 0x1ba);
    if (mode <= 6u && ((0x66u >> mode) & 1u)) {
        ey = f32(sub + 0x534) + push_e[1] * scale;
    }
    if (!isfinite(ex) || !isfinite(ey) || !isfinite(ez)) return;
    putf(sub + 0x530, ex);
    putf(sub + 0x534, ey);
    putf(sub + 0x538, ez);
    put32(sub + 0x53c, 0);
    *(uint8_t*)(GB + sub + 0x540) = 1;
}

static void water_push_write_player(uint32_t player, const float push_p[3], float scale) {
    float cur[3] = {0.0f, 0.0f, 0.0f};
    if (u8(player + 0x1050) != 0) {
        cur[0] = f32(player + 0x1040);
        cur[1] = f32(player + 0x1044);
        cur[2] = f32(player + 0x1048);
    }
    cur[0] += push_p[0] * scale;
    cur[1] += push_p[1] * scale;
    cur[2] += push_p[2] * scale;
    water_push_clamp_total(cur);
    putf(player + 0x1040, cur[0]);
    putf(player + 0x1044, cur[1]);
    putf(player + 0x1048, cur[2]);
    put32(player + 0x104c, 0);
    *(uint8_t*)(GB + player + 0x1050) = 1;
}

/* Hook for GU sHitPush::player_vs_enemy (RVA 0x17cf40).
 * Non-underwater (!owned(player)) passes straight through to GU original. */
static void water_enemy_push_hook(Cpu *c) {
    uint32_t player = c->r[1], enemy = c->r[2];
    if (!owned(player)) {
        original(c, MAIN + 0x17cf40);
        return;
    }
    if (water_push_exempt(player) || !enemy || !span(enemy, 0x1430) ||
        !pushbox_scratch || !span(pushbox_scratch, 64)) {
        return;
    }

    Cpu *old_cpu = active_cpu;
    active_cpu = c;

    uint32_t body_list = 0;
    if (!invoke(0x710b0, enemy, 0, 0, 0, &body_list) || !body_list || !span(body_list, 2)) {
        active_cpu = old_cpu;
        return;
    }
    if (u16(body_list) == 0xffffu) {
        active_cpu = old_cpu;
        return;
    }

    uint32_t hit_slot = read32(MAIN + 0x1838d9c);
    uint32_t hit_mgr  = hit_slot ? read32(hit_slot) : 0;
    if (!hit_mgr) {
        active_cpu = old_cpu;
        return;
    }

    float player_pos[3] = { f32(player + 0x40), f32(player + 0x44), f32(player + 0x48) };
    float push_accum[3] = { 0.0f, 0.0f, 0.0f };
    if (u8(player + 0x1050) != 0) {
        push_accum[0] = f32(player + 0x1040);
        push_accum[1] = f32(player + 0x1044);
        push_accum[2] = f32(player + 0x1048);
        if (!water_push_vec3_finite(push_accum)) {
            push_accum[0] = 0.0f; push_accum[1] = 0.0f; push_accum[2] = 0.0f;
        }
    }

    float b4[3], b16[3], b19[3];
    bool bones_ok = water_push_read_bone_world(player, WATER_PUSH_BONE_HEAD, b4) &&
                    water_push_read_bone_world(player, WATER_PUSH_BONE_FOOT_L, b16) &&
                    water_push_read_bone_world(player, WATER_PUSH_BONE_FOOT_R, b19);

    WaterPushCapsule cap;
    water_push_build_player_capsule(player_pos, push_accum, bones_ok, b4, b16, b19, &cap);

    uint32_t enemy_vt = read32(enemy);
    uint32_t skip_fn  = enemy_vt ? read32(enemy_vt + 0x370) : 0;

    WaterPushAccum acc = { {0.0f, 0.0f, 0.0f}, 0.0f, 0u };
    uint64_t checked_end=0; /* no cross-frame or cross-object cache */
    for (unsigned idx = 0; idx < 128u && acc.count < WATER_PUSH_MAX_CONTACTS; idx++) {
        uint32_t entry = body_list + idx * 0x2cu;
        if (!water_push_entry_span(entry, &checked_end)) break;
        if (u16(entry) == 0xffffu) break;

        uint16_t flags = u16(entry + 0x0a);
        if (flags & 0x80d2u) continue;

        if (skip_fn) {
            uint32_t sargs[] = { enemy, u16(entry + 0x0c) };
            uint32_t skip = 0;
            if (call(skip_fn, sargs, 2, NULL, 0, &skip) && skip == 1u) continue;
        }

        uint32_t gargs[] = { hit_mgr, enemy, entry, pushbox_scratch, 1u };
        float gfp[] = { 1.0f };
        uint32_t shape = 0;
        if (!call(MAIN + 0x16b9c0, gargs, 5, gfp, 1, &shape)) continue;

        float push[3] = { 0.0f, 0.0f, 0.0f };
        bool hit = false;
        if (shape == 1u) {
            float sc[3] = { f32(pushbox_scratch + 0x00), f32(pushbox_scratch + 0x04), f32(pushbox_scratch + 0x08) };
            float sr = f32(pushbox_scratch + 0x20);
            hit = water_push_capsule_vs_sphere(&cap, sc, sr, push);
        } else if (shape == 2u) {
            float q0[3] = { f32(pushbox_scratch + 0x00), f32(pushbox_scratch + 0x04), f32(pushbox_scratch + 0x08) };
            float q1[3] = { f32(pushbox_scratch + 0x10), f32(pushbox_scratch + 0x14), f32(pushbox_scratch + 0x18) };
            float qr = f32(pushbox_scratch + 0x20);
            hit = water_push_capsule_vs_capsule(&cap, q0, q1, qr, push);
        } else if (shape == 3u) {
            float q0[3] = { f32(pushbox_scratch + 0x00), f32(pushbox_scratch + 0x04), f32(pushbox_scratch + 0x08) };
            float q1[3] = { f32(pushbox_scratch + 0x10), f32(pushbox_scratch + 0x14), f32(pushbox_scratch + 0x18) };
            float qr = f32(pushbox_scratch + 0x20);
            hit = water_push_capsule_vs_cylinder(&cap, q0, q1, qr, push);
        }

        if (hit) {
            water_push_accum_add(&acc, push);
        }
    }

    float final_p[3];
    if (water_push_accum_finalize(&acc, final_p)) {
        uint32_t weight = 5u;
        invoke(0xaa278, enemy, 0, 0, 0, &weight);
        if (weight <= 3u) {
            float neg_p[3] = { -final_p[0], -final_p[1], -final_p[2] };
            water_push_write_enemy(enemy, neg_p, 1.0f);
        } else if (weight == 4u) {
            float neg_p[3] = { -final_p[0], -final_p[1], -final_p[2] };
            water_push_write_player(player, final_p, 0.5f);
            water_push_write_enemy(enemy, neg_p, 0.5f);
        } else {
            water_push_write_player(player, final_p, 1.0f);
        }
    }

    active_cpu = old_cpu;
}

#endif /* WATER_PUSHBOX_GEOM_ONLY */
