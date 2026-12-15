/* jhen_boarding_and_mining.h: P05 exact 3U 0x024A6B50 -> 0x0235FA98 red boarding arrows
 * (jhen\fx\board_arrow uModel at bone 141 & bone 4 intact tusks) + exact 3U 0x024A679C ->
 * 0x025CFF8C / 0x025D036C 4 live back mining spots registered into GU's native sCollect
 * manager (MAIN + 0x1889EC0, type=18 live-monster Pickaxe mining!).
 */
#pragma once

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define JHEN_BACK_MINING_COUNT 4u

/* Exact 3U em025 back ore crystal mesh centroids (groups 15..18 in em013_00.mod,
 * matching 3U 0x10217840[4..7] bones 140/141/142/144)! Placing sCollect dead-center on
 * each glowing 3D ore mound guarantees 0 offset and hides each crystal when mined out. */
static const uint16_t g_jhen_back_mining_bones[JHEN_BACK_MINING_COUNT] = {140u, 141u, 142u, 144u};
static const float g_jhen_back_mining_local[JHEN_BACK_MINING_COUNT][3] = {
    {-222.1f, 351.7f, -294.4f}, /* grp 15 on bone 140 */
    {+201.4f, 364.3f, -171.4f}, /* grp 16 on bone 141 */
    {-203.9f, 323.4f, -368.7f}, /* grp 17 on bone 142 */
    {+213.8f, 355.5f, -364.0f}, /* grp 18 on bone 144 */
};

/* Exact 3U 0x10033b54..74 red boarding arrow local offsets & bob amplitude */
static inline void jhen_transform_local_pt(const float m[16], float lx, float ly, float lz, float out[3]) {
    out[0] = m[0] * lx + m[4] * ly + m[8] * lz + m[12];
    out[1] = m[1] * lx + m[5] * ly + m[9] * lz + m[13];
    out[2] = m[2] * lx + m[6] * ly + m[10] * lz + m[14];
}

static inline void jhen_compute_arrow_positions(uint8_t mode, float bob_phase,
                                                const float m_back_141[16],
                                                const float m_head_4[16],
                                                float out_pos[2][3],
                                                bool out_vis[2]) {
    out_vis[0] = false;
    out_vis[1] = false;
    float bob = 50.0f * sinf(bob_phase);
    if (mode == 1u && m_back_141) {
        jhen_transform_local_pt(m_back_141, 780.0f, -140.0f + bob, -400.0f, out_pos[0]);
        out_vis[0] = true;
    } else if (mode == 2u && m_head_4) {
        jhen_transform_local_pt(m_head_4, +380.0f, 220.0f + bob, 1950.0f, out_pos[0]);
        jhen_transform_local_pt(m_head_4, -380.0f, 220.0f + bob, 1950.0f, out_pos[1]);
        out_vis[0] = true;
        out_vis[1] = true;
    } else if (mode == 3u && m_head_4) {
        jhen_transform_local_pt(m_head_4, -380.0f, 220.0f + bob, 1950.0f, out_pos[1]);
        out_vis[1] = true;
    } else if (mode == 4u && m_head_4) {
        jhen_transform_local_pt(m_head_4, +380.0f, 220.0f + bob, 1950.0f, out_pos[0]);
        out_vis[0] = true;
    }
}

typedef struct JhenBoardMineRuntime {
    /* Boarding arrow uModels (0 = back/right tusk, 1 = left tusk) */
    uint32_t arrow_res;
    uint32_t arrow_models[2];
    uint32_t scratch;      /* 256B guest scratch: [0..63] arrow path, [64..95] rot, [128..159] ore, [160..191] mouth */
    float arrow_phase;
    float arrow_yaw;
    uint8_t last_arrow_mode;

    /* 4 live GU sCollect back-mining spots (exact 3U 0x024A679C -> 0x025CFF8C / 0x025D036C) */
    bool mining_initialized;
    bool mouth_used;
    uint32_t mouth_slot;
    int32_t mining_slot_ids[JHEN_BACK_MINING_COUNT];
    uint32_t mining_slot_vas[JHEN_BACK_MINING_COUNT]; /* cached sCollect slot VAs -> 0 ARM calls/frame! */
    uint16_t mining_remaining[JHEN_BACK_MINING_COUNT];
    float mining_world_pos[JHEN_BACK_MINING_COUNT][3];
    uint32_t mining_updates;
    uint8_t loot_species_tag; /* 0=unset, 1=em013_06, 2=em013_07 */
} JhenBoardMineRuntime;

static JhenBoardMineRuntime g_jhen_bm = {
    .mining_slot_ids = {-1, -1, -1, -1},
};

#include "jhen_g_loot.h"

static bool jhen_bm_ensure_scratch(void) {
    if (!g_jhen_bm.scratch) {
        g_jhen_bm.scratch = alloc_guest(256u);
        if (!g_jhen_bm.scratch) return false;
        static const char arrow_path[] = "jhen\\fx\\board_arrow";
        write_bytes(g_jhen_bm.scratch, arrow_path, sizeof(arrow_path));
        g_jhen_bm.loot_species_tag = 0u;
    }
    uint8_t want_tag = g_jhen.is_dahren ? 3u : g_jhen.is_hallowed ? 2u : 1u;
    if (g_jhen_bm.loot_species_tag != want_tag) {
        if (want_tag == 3u) {
            write_bytes(g_jhen_bm.scratch + 192u, dahren_fifth_loot, sizeof(dahren_fifth_loot));
            write_bytes(g_jhen_bm.scratch + 160u, dahren_mouth_loot, sizeof(dahren_mouth_loot));
            write_bytes(g_jhen_bm.scratch + 128u, dahren_ore_loot, sizeof(dahren_ore_loot));
        } else if (want_tag == 2u) {
            write_bytes(g_jhen_bm.scratch + 160u, hallowed_mouth_loot, sizeof(hallowed_mouth_loot));
            write_bytes(g_jhen_bm.scratch + 128u, hallowed_ore_loot, sizeof(hallowed_ore_loot));
        } else {
            write_bytes(g_jhen_bm.scratch + 160u, jhen_mouth_loot, sizeof(jhen_mouth_loot));
            write_bytes(g_jhen_bm.scratch + 128u, jhen_ore_loot, sizeof(jhen_ore_loot));
        }
        g_jhen_bm.loot_species_tag = want_tag;
    }
    return true;
}

static bool jhen_bm_prepare_arrow(Cpu *cpu) {
    if (!cpu || !jhen_bm_ensure_scratch()) return false;
    uint32_t mgr = read32(MAIN + 0x2126A64u);
    if (mgr < 0x10000u) return false;
    if (!g_jhen_bm.arrow_res) {
        uint32_t r = 0u;
        if (!jhen_shells_virtual(cpu, mgr, 48u, MAIN + 0x21251C8u, g_jhen_bm.scratch, 1u, &r) || !r) {
            return false;
        }
        g_jhen_bm.arrow_res = r;
    }
    return (read32(g_jhen_bm.arrow_res + 0x50u) & 1u) != 0u;
}

static void jhen_bm_stop_arrow(Cpu *cpu, unsigned idx) {
    if (idx >= 2u) return;
    uint32_t m = g_jhen_bm.arrow_models[idx];
    if (m >= 0x10000u && cpu && read32(m) == MAIN + 0x176BBE0u && ((read32(m + 12u) & 7u) - 1u) < 2u) {
        uint32_t r = 0u;
        jhen_shells_virtual(cpu, m, 64u, 0u, 0u, 0u, &r);
    }
    g_jhen_bm.arrow_models[idx] = 0u;
}

static void jhen_bm_update_arrows(Cpu *cpu, uint32_t actor, float dt) {
    uint8_t mode = jhen_eval_mount_arrow_mode(&g_jhen);
    g_jhen.mount_window = mode;
    g_jhen_bm.last_arrow_mode = mode;
    if (mode == 0u || intro_cam_still_owned() || g_jhen.area != 1u || g_jhen.result != JHEN_RESULT_ACTIVE) {
        jhen_bm_stop_arrow(cpu, 0u);
        jhen_bm_stop_arrow(cpu, 1u);
        return;
    }
    if (!jhen_bm_prepare_arrow(cpu)) return;

    g_jhen_bm.arrow_phase += dt * 4.5f;
    g_jhen_bm.arrow_yaw += dt * 2.2f;
    if (g_jhen_bm.arrow_phase > 6.2831853f) g_jhen_bm.arrow_phase -= 6.2831853f;
    if (g_jhen_bm.arrow_yaw > 6.2831853f) g_jhen_bm.arrow_yaw -= 6.2831853f;

    float m_back[16], m_head[16];
    bool has_back = jhen_back_matrix(141u, m_back);
    bool has_head = jhen_back_matrix(4u, m_head);
    float pos[2][3];
    bool vis[2];
    jhen_compute_arrow_positions(mode, g_jhen_bm.arrow_phase,
                                 has_back ? m_back : NULL,
                                 has_head ? m_head : NULL,
                                 pos, vis);

    uint32_t model_mgr = read32(MAIN + 0x2126F48u);
    uint32_t area_id = (actor >= 0x10000u) ? (uint32_t)read8(actor + 4180u) : 1u;
    for (unsigned i = 0u; i < 2u; i++) {
        if (!vis[i]) {
            jhen_bm_stop_arrow(cpu, i);
            continue;
        }
        uint32_t m = g_jhen_bm.arrow_models[i];
        if (!m && model_mgr >= 0x10000u) {
            uint32_t r = 0u;
            if (guest_invoke4(cpu, 0x539820u, 4976u, 16u, 0u, 0u, &m) && m >= 0x10000u &&
                guest_invoke4(cpu, 0x53985Cu, m, 8u, 0u, 0u, &r)) {
                uint32_t args[5] = {model_mgr, m, 19u, MAIN + 0x162B858u, 1u};
                if (guest_call(cpu, 0x3EA218u, args, 5u, NULL, 0u, &r) &&
                    jhen_shells_virtual(cpu, m, 164u, area_id, 0u, 0u, &r) &&
                    jhen_shells_virtual(cpu, m, 88u, g_jhen_bm.arrow_res, 0u, 0u, &r)) {
                    write32(m + 0x100u, 4u);
                    uint32_t vmask[4] = {0xFFFFFFFFu, 0u, 0u, 0u};
                    write_bytes(m + 0x110u, vmask, sizeof(vmask));
                    g_jhen_bm.arrow_models[i] = m;
                    static uint32_t logged_arrow = 0u;
                    if (logged_arrow != m && host_log) {
                        logged_arrow = m;
                        host_log("[JhenArrow] active idx=%u mode=%u model=0x%08x res=0x%08x pos=(%.0f,%.0f,%.0f)\n",
                                 i, (unsigned)mode, m, g_jhen_bm.arrow_res, pos[i][0], pos[i][1], pos[i][2]);
                    }
                } else {
                    jhen_shells_virtual(cpu, m, 64u, 0u, 0u, 0u, &r);
                    m = 0u;
                }
            }
        }
        if (m >= 0x10000u) {
            if (read32(m) != MAIN + 0x176BBE0u || ((read32(m + 12u) & 7u) - 1u) >= 2u) {
                g_jhen_bm.arrow_models[i] = 0u;
                continue;
            }
            uint32_t r = 0u;
            float rot4[4] = {0.0f, g_jhen_bm.arrow_yaw, 0.0f, 0.0f};
            write_bytes(g_jhen_bm.scratch + 64u, rot4, sizeof(rot4));
            guest_invoke4(cpu, 0x8A7DC4u, m, g_jhen_bm.scratch + 64u, 0u, 0u, &r);
            write_bytes(m + 0x40u, pos[i], 12u);
            writef32(m + 0x4Cu, 0.0f);
            /* Exact 3U uEffect056 scale[1] = 30.0f */
            writef32(m + 0x60u, 30.0f);
            writef32(m + 0x64u, 30.0f);
            writef32(m + 0x68u, 30.0f);
            jhen_shells_virtual(cpu, m, 76u, 0u, 0u, 0u, &r);
            jhen_shells_virtual(cpu, m, 80u, 0u, 0u, 0u, &r);
        }
    }
}

/* Native GU sCollect (MAIN + 0x1889EC0) 4 live back mining spots (exact 0x600ABE08 / 0x600AC7D0 / 0x600AC840) */
static void jhen_bm_clear_mining(Cpu *cpu) {
    uint32_t collect = read32(MAIN + 0x1889EC0u);
    for (unsigned i = 0u; i < JHEN_BACK_MINING_COUNT; i++) {
        int32_t id = g_jhen_bm.mining_slot_ids[i];
        if (id >= 0 && cpu && collect >= 0x10000u) {
            uint32_t slot = 0u, r = 0u;
            uint32_t args[2] = {collect, (uint32_t)(uint16_t)id};
            if (guest_call(cpu, 0x31B16Cu, args, 2u, NULL, 0u, &slot) && slot >= 0x10000u) {
                uint32_t dargs[2] = {collect, slot};
                guest_call(cpu, 0x31AAF4u, dargs, 2u, NULL, 0u, &r);
            }
        }
        g_jhen_bm.mining_slot_ids[i] = -1;
        g_jhen_bm.mining_slot_vas[i] = 0u;
        g_jhen_bm.mining_remaining[i] = 0u;
    }
    g_jhen_bm.mining_initialized = false;
    g_jhen.back_mining_mask = 0u;
}

/* JP96 101DA4C8/101DA4D8 both specify radius 200, count 2.
 * GU 0ABC98 uses type 1 for carving. Back mining uses type 18. */
static uint32_t jhen_collect_point(Cpu *cpu, uint32_t collect, uint8_t area,
                                   const float wp[3], bool mouth, unsigned pool) {
    uint32_t args[3] = {collect, 0u, 0u}, slot = 0u, r = 0u;
    if (!guest_call(cpu, 0x31B6E0u, args, 2u, NULL, 0u, &slot) || slot < 0x10000u)
        return 0u;
    write_bytes(slot + 4u, wp, 12u);
    args[0] = slot;
    args[1] = area;
    guest_call(cpu, 0x3191A0u, args, 2u, NULL, 0u, &r);
    writef32(slot + 68u, g_jhen.is_dahren ? 200.f*readf32(g_jhen.actor_va+0x60u) : 200.f);
    writef32(slot + 72u, g_jhen.is_dahren ? 300.f : 400.f);
    write32(slot + 100u, mouth ? 1u : 18u);
    write32(slot + 96u, 3u);
    write16(slot + 78u, 2u);
    write16(slot + 80u, 2u);
    write8(slot + 86u, (uint8_t)(read8(slot + 86u) | 8u));
    args[0] = collect;
    args[1] = slot;
    guest_call(cpu, 0x31ABACu, args, 3u, NULL, 0u, &r);
    args[0] = slot;
    args[1] = g_jhen_bm.scratch + pool;
    guest_call(cpu, 0x319358u, args, 3u, NULL, 0u, &r);
    uint8_t flags=read8(slot+112u);
    write8(slot+112u,g_jhen.is_dahren ? flags|4u : flags&~4u);
    write8(slot + 86u, (uint8_t)(read8(slot + 86u) | 1u));
    return slot;
}

/* JP96 024B8450 selects special table 3 and 10217840[8] (jaw bone 4).
 * The native collector owns the remaining count. Do not respawn once spent. */
static void jhen_mouth_update(Cpu *cpu, bool open) {
    uint32_t slot = g_jhen_bm.mouth_slot;
    if (!open) g_jhen_bm.mouth_used = false;
    if (!slot && (!open || g_jhen_bm.mouth_used)) return;
    uint32_t collect = read32(MAIN + 0x1889EC0u);
    if (!cpu || collect < 0x10000u) return;
    if (slot && (!read16(slot + 78u) || read32(slot + 100u) != 1u)) {
        g_jhen_bm.mouth_slot = 0u;
        return;
    }
    if (!open) {
        uint32_t args[2] = {collect, slot}, r = 0u;
        guest_call(cpu, 0x31AAF4u, args, 2u, NULL, 0u, &r);
        g_jhen_bm.mouth_slot = 0u;
        return;
    }
    float wp[3];
    jhen_fx_bone_world_pos(4u, 0.f, 0.f, 0.f, wp);
    if (slot) write_bytes(slot + 4u, wp, 12u);
    else if (jhen_bm_ensure_scratch()) {
        g_jhen_bm.mouth_slot = jhen_collect_point(cpu, collect, 2u, wp, true,160);
        g_jhen_bm.mouth_used = g_jhen_bm.mouth_slot != 0u;
    }
}

static void jhen_bm_init_mining(Cpu *cpu, uint32_t actor) {
    if (g_jhen_bm.mining_initialized || !cpu || actor < 0x10000u) return;
    if (!jhen_bm_ensure_scratch()) return;
    uint32_t collect = read32(MAIN + 0x1889EC0u);
    if (collect < 0x10000u) return;

    uint8_t area_id = read8(actor + 4180u);
    uint8_t live_mask = 0u;
    for (unsigned i = 0u; i < JHEN_BACK_MINING_COUNT; i++) {
        float wp[3];
        jhen_fx_bone_world_pos(g_jhen_back_mining_bones[i],
                               g_jhen_back_mining_local[i][0],
                               g_jhen_back_mining_local[i][1],
                               g_jhen_back_mining_local[i][2], wp);
        uint32_t slot = jhen_collect_point(cpu, collect, area_id, wp, false,128);
        if (!slot) {
            g_jhen_bm.mining_slot_ids[i] = -1;
            continue;
        }
        int16_t slot_id = (int16_t)read16(slot + 76u);
        g_jhen_bm.mining_slot_ids[i] = (int32_t)slot_id;
        g_jhen_bm.mining_slot_vas[i] = slot;
        g_jhen_bm.mining_remaining[i] = 2u;
        memcpy(g_jhen_bm.mining_world_pos[i], wp, 12u);
        live_mask |= (uint8_t)(1u << i);
    }
    if (live_mask != 0u) {
        g_jhen_bm.mining_initialized = true;
        g_jhen.back_mining_mask = live_mask;
    }
}

static void jhen_bm_update_mining(Cpu *cpu, uint32_t actor) {
    if (!cpu || actor < 0x10000u) return;
    if (g_jhen.area != 1u || g_jhen.result != JHEN_RESULT_ACTIVE) {
        if (g_jhen_bm.mining_initialized) jhen_bm_clear_mining(cpu);
        return;
    }
    if (intro_cam_still_owned()) return;
    if (!g_jhen_bm.mining_initialized) {
        jhen_bm_init_mining(cpu, actor);
        return;
    }
    uint32_t collect = read32(MAIN + 0x1889EC0u);
    if (collect < 0x10000u) return;
    uint8_t live_mask = 0u;
    for (unsigned i = 0u; i < JHEN_BACK_MINING_COUNT; i++) {
        int32_t id = g_jhen_bm.mining_slot_ids[i];
        if (id < 0) continue;
        uint32_t slot = g_jhen_bm.mining_slot_vas[i];
        if (slot < 0x10000u || read16(slot + 76u) != (uint16_t)id) {
            uint32_t args[2] = {collect, (uint32_t)(uint16_t)id};
            slot = 0u;
            if (!guest_call(cpu, 0x31B16Cu, args, 2u, NULL, 0u, &slot) || slot < 0x10000u) {
                g_jhen_bm.mining_slot_ids[i] = -1;
                g_jhen_bm.mining_slot_vas[i] = 0u;
                g_jhen_bm.mining_remaining[i] = 0u;
                continue;
            }
            g_jhen_bm.mining_slot_vas[i] = slot;
        }
        uint16_t rem = read16(slot + 78u);
        g_jhen_bm.mining_remaining[i] = rem;
        if (rem == 0u) {
            g_jhen_bm.mining_slot_ids[i] = -1;
            g_jhen_bm.mining_slot_vas[i] = 0u;
            continue;
        }
        float wp[3];
        jhen_fx_bone_world_pos(g_jhen_back_mining_bones[i],
                               g_jhen_back_mining_local[i][0],
                               g_jhen_back_mining_local[i][1],
                               g_jhen_back_mining_local[i][2], wp);
        /* Hide mining spots far underground if Jhen is deeply submerged so hunters can't mine air */
        if (g_jhen.breach_visual_height <= -900.0f || g_jhen.pos[1] < -200.0f) {
            wp[1] = -9000.0f;
        }
        memcpy(g_jhen_bm.mining_world_pos[i], wp, 12u);
        write_bytes(slot + 4u, wp, 12u);
        live_mask |= (uint8_t)(1u << i);
    }
    g_jhen.back_mining_mask = live_mask;
    g_jhen_bm.mining_updates++;
}

/* Six live points per 4U actor. The native slot owns the count including
 * gather skills. A change of area moves the registered point via 3191A0. */
typedef struct {
    uint32_t slot;
    uint16_t id,remaining,bonus_at;
    uint8_t anchor;
} DhCollect;
static DhCollect dh_collect[6];

static unsigned dh_pool(unsigned i) { return i==5?160:i==4?192:128; }
/* 31B6E0: 128 entries of 128 bytes. 31AAF4 leaves old payload
 * fields behind after unlinking. Never dereference an old area's pool. */
static bool dh_point_matches(uint32_t mgr,const DhCollect *p,unsigned i) {
    uint32_t pool=read32(mgr+36);
    return pool && p->slot-pool<128u*128u && !((p->slot-pool)&127u) &&
        (read8(p->slot+112)&3u)==3u && read16(p->slot+76)==p->id &&
        read32(p->slot+56)==g_jhen_bm.scratch+dh_pool(i) &&
        read32(p->slot+100)==(i==5?1u:18u);
}

static void dh_points_close(Cpu *cpu) {
    uint32_t mgr=read32(MAIN+0x1889ec0u);
    for (unsigned i=0;i<6;i++) {
        DhCollect *p=dh_collect+i;
        uint32_t slot=0;
        if (cpu && mgr && p->slot && guest_invoke4(cpu,0x31b16c,mgr,p->id,0,0,&slot) &&
            slot==p->slot && dh_point_matches(mgr,p,i))
            guest_invoke4(cpu,0x31aaf4,mgr,slot,0,0,NULL);
    }
    memset(dh_collect,0,sizeof dh_collect);
    g_jhen.dah.state_word=0; /* 82A0E4 / 834AE8 */
}

static void dh_points_tick(Cpu *cpu) {
    uint32_t mgr=read32(MAIN+0x1889ec0u);
    if (!cpu || !mgr || !dh_owned() || g_jhen.phase2_loading || !jhen_bm_ensure_scratch()) return;
    unsigned used=0;
    for (unsigned i=0;i<6;i++) {
        DhCollect *p=dh_collect+i;
        if (p->anchor) used|=1u<<p->anchor;
    }
    for (unsigned i=0;i<6;i++) {
        DhCollect *p=dh_collect+i;
        unsigned key=p->anchor;
        if (p->slot && !dh_point_matches(mgr,p,i)) p->slot=0;
        if (p->slot) {
            /* GU 31B290 consumes +80 separately before +78. */
            p->remaining=read16(p->slot+78);
            p->bonus_at=read16(p->slot+80);
        }
        if (key && !p->remaining) continue;
        if (!key) {
            if (i<4) {
                uint32_t rng=MAIN+0x191ebb8u,value=0;
                if (!guest_call(cpu,RVA_RNG_NEXT,&rng,1,NULL,0,&value)) return;
                key=dahren_pick_anchor(i,(uint16_t)value,used,false);
                if (!key) return;
            } else key=i+4;
        }
        const DahrenSourceAnchor *anchor=dahren_anchors+key;
        float matrix[16],wp[3];
        if (!jhen_back_matrix(anchor->bone,matrix)) {
            if (p->slot) write8(p->slot+112,read8(p->slot+112)|4u);
            continue;
        }
        jhen_back_transform(matrix,anchor->xyz,wp);
        if (!p->slot) {
            uint32_t slot=jhen_collect_point(cpu,mgr,g_jhen.area,wp,i==5,dh_pool(i));
            if (!slot) continue;
            DhCollect candidate={slot,read16(slot+76),p->anchor?p->remaining:2,
                p->anchor?p->bonus_at:2,key};
            uint32_t found=0;
            if (!guest_invoke4(cpu,0x31b16c,mgr,candidate.id,0,0,&found) ||
                found!=slot || !dh_point_matches(mgr,&candidate,i)) {
                if (dh_point_matches(mgr,&candidate,i)) guest_invoke4(cpu,0x31aaf4,mgr,slot,0,0,NULL);
                continue;
            }
            if (p->anchor) {
                write16(slot+78,p->remaining);
                write16(slot+80,p->bonus_at);
            }
            *p=candidate;
            used|=1u<<key;
            /* 82ADA4 sets W+7A14 only after the collect slot resolves.
             * Ordinary m10707 uses groups 8..14. Anchors 8/9 are not
             * random deposits. Running out never rolls a new anchor. */
            if (i<4) g_jhen.dah.state_word|=1u<<key;
        }
        if (read8(p->slot+85)!=g_jhen.area) {
            write8(p->slot+112,read8(p->slot+112)|4u);
            if (!guest_invoke4(cpu,0x3191a0,p->slot,g_jhen.area,0,0,NULL) ||
                read8(p->slot+85)!=g_jhen.area) continue;
        }
        write_bytes(p->slot+4,wp,12);
        unsigned clip=read16(g_jhen.actor_va+0x4b4);
        bool available=i<4 || (i==4 && g_jhen.part_breaks[6]>=2) ||
            (i==5 && g_jhen.area==2 && (clip==0x336 ||
            (clip==0x334 && readf32(g_jhen.actor_va+0x4fc)<240.f)));
        uint8_t flags=read8(p->slot+112);
        write8(p->slot+112,available ? flags&~4u : flags|4u);
    }
}

static void jhen_bm_tick(Cpu *cpu, uint32_t actor, float dt) {
    if (g_jhen.is_dahren) {dh_points_tick(cpu);return;}
    if (!cpu || actor < 0x10000u || !g_jhen_active) return;
    jhen_bm_update_arrows(cpu, actor, dt);
    jhen_bm_update_mining(cpu, actor);
    jhen_mouth_update(cpu, g_jhen.area == 2u && g_jhen.result == JHEN_RESULT_ACTIVE &&
        g_jhen.mouth_carve_enabled && g_jhen.current_clip == JHEN_CLIP_BELLY_TOPPLE &&
        g_jhen.topple_timer > 0.f);
}

static void jhen_bm_close(Cpu *cpu) {
    if (g_jhen.is_dahren) {dh_points_close(cpu);return;}
    jhen_mouth_update(cpu, false);
    jhen_bm_stop_arrow(cpu, 0u);
    jhen_bm_stop_arrow(cpu, 1u);
    jhen_bm_clear_mining(cpu);
    if (cpu && g_jhen_bm.arrow_res) {
        uint32_t r = 0u;
        guest_call(cpu, 0x887660u, &g_jhen_bm.arrow_res, 1u, NULL, 0u, &r);
        g_jhen_bm.arrow_res = 0u;
    }
}
