/* XR Cat7:45 (1002e326c -> 1002e167c), ordinary/raised charge-leap slam (#07/#12).
 * Motion 203 (0x022D) -> native mode-1 frame predicate at 259 -> Motion 204 (0x022E).
 * Included after nef_move05_runtime.h & nef_move06_runtime.h helpers. */
#include "nef_move07_launch.h"

#define NEF_MOVE07_PEL_VORTEX  2312u /* em120_010: 203 f44 continuous sand vortex */
#define NEF_MOVE07_PEL_BURST   2313u /* em120_011: 204 f136 release shockwave (local Z=+800cm) */
#define NEF_MOVE07_PEL_SHELL   2314u /* qe000_301: shell108 XFS id18 ground burst (scale 0.8) */
#define NEF_MOVE07_HDE_QUAKE   55u   /* source HTD[44] / HTS[24]: f48..68 r=1750cm tremor */
#define NEF_MOVE07_HDE_SLAM    56u   /* source HTD[46] / HTS[27]: f136..146 r=800cm Z=+50cm mv=2.0 */
#define NEF_MOVE07_SHELL_SUB   9u    /* source shell001 HTD[108] / HTS[75]: r=650cm*scale, 60->10 half-dt */
#define NEF_MOVE07_SHELL_CAP   32u

typedef struct {
    bool active;
    uint32_t sh;
    uint32_t owner;
    uint8_t state;  /* 0 = live (60 half-dt), 2 = post-finish tail (10 half-dt) */
    float timer;
    float wx, wy, wz;
    uint16_t pitch_u16, yaw_u16;
} NefMove07Shell;

typedef struct {
    uint32_t owner;
    uint32_t channel;
    uint32_t vortex_fx;
    uint32_t burst_fx;
    NefMove07Shell shells[NEF_MOVE07_SHELL_CAP];
} NefMove07;
static NefMove07 g_move07;

static uint32_t move07_pel_resource(void) {
    uint32_t channel = g_move07.channel;
    if (channel < 0x10000u) return 0u;
    uint32_t slot = read32(MAIN + 0x18394b0u), manager = slot ? read32(slot) : 0u;
    if (!manager) return 0u;
    uint32_t id = read32(channel + 4u), count = read32(manager + 92u), table = read32(manager + 96u);
    if (id >= count || !table) return 0u;
    return read32(table + 4u * id);
}

static bool move07_handle_live(uint32_t h, uint32_t pid) {
    uint32_t pel = move07_pel_resource();
    return h >= 0x10000u && read32(h) == MAIN + 0x1731578u && read8(h + 48u) != 2u &&
           pel && read32(h + 52u) == pel && read32(h + 64u) == 2u && read32(h + 436u) == pid;
}

static void move07_stop(Cpu *c, uint32_t *handle, uint32_t pid) {
    if (move07_handle_live(*handle, pid)) {
        guest_call4(c, RVA_EFX_STOP, *handle, 0u, 0u, 0u);
        g_diag.pel_stop_cnt++;
    }
    *handle = 0u;
}

static void move07_release(Cpu *c, uint32_t actor) {
    if (g_move07.owner != actor) return;
    move07_stop(c, &g_move07.vortex_fx, NEF_MOVE07_PEL_VORTEX);
    move07_stop(c, &g_move07.burst_fx, NEF_MOVE07_PEL_BURST);
}

static void move07_play_world_se(Cpu *c, uint32_t actor, uint32_t ns_req_id,float x,float y,float z) {
    uint32_t manager = read32(MAIN + 0x1896f5cu);
    uint32_t resource = read32(actor + 4380u + 368u);
    GuestFn fn = lookup(MAIN + 0x4ee980u);
    if (!manager || !resource || !fn || g_in_guest_call || c->r[13] < 0x12000u) return;
    Cpu saved = *c;
    uint32_t sp = (saved.r[13] - 96u) & ~15u;
    uint8_t old[96];
    memcpy(old, (void *)(GB + sp), 96u);
    memset((void *)(GB + sp), 0, 96u);
    write32(sp, actor);
    write32(sp + 4u, sp + 32u);
    write32(sp + 8u, actor);
    writef32(sp + 32u,x);
    writef32(sp + 36u,y);
    writef32(sp + 40u,z);
    c->r[0] = manager;
    c->r[1] = 11u;
    c->r[2] = resource;
    c->r[3] = ns_req_id;
    c->r[13] = sp;
    c->pc = MAIN + 0x4ee980u;
    g_in_guest_call = true;
    fn(c);
    g_in_guest_call = false;
    *c = saved;
    memcpy((void *)(GB + sp), old, 96u);
}

static void move07_play_root_se(Cpu *c,uint32_t actor,uint32_t ns_req_id) {
    move07_play_world_se(c,actor,ns_req_id,readf32(actor+0x40u),readf32(actor+0x44u),readf32(actor+0x48u));
}

static void move07_spawn_18_shells(Cpu *c, uint32_t actor) {
    float rx = readf32(actor + 0x40u);
    float ry = readf32(actor + 0x44u);
    float rz = readf32(actor + 0x48u);
    uint16_t owner_yaw_u16 = read16(actor + 0xfecu);
    float yaw_rad = (float)owner_yaw_u16 * (6.2831853071795864769f / 65536.0f);
    float sy = sinf(yaw_rad), cy = cosf(yaw_rad);
    for (unsigned i = 0u; i < 18u; i++) {
        float lx = NEF_MOVE07_LAUNCH[i].x;
        float ly = NEF_MOVE07_LAUNCH[i].y;
        float lz = NEF_MOVE07_LAUNCH[i].z;
        float wx = rx + cy * lx + sy * lz;
        float wy = ry + ly;
        float wz = rz - sy * lx + cy * lz;
        uint16_t pitch = NEF_MOVE07_LAUNCH[i].pitch;
        uint16_t yaw = (uint16_t)(owner_yaw_u16 + NEF_MOVE07_LAUNCH[i].yaw);
        float scale = NEF_MOVE07_LAUNCH[i].scale;
        spawn_nef_shell00_angles(c, actor, NEF_MOVE07_SHELL_SUB, wx, wy, wz, pitch, yaw, scale, 0.0f);
    }
}

static void start_move07(Cpu *c, uint32_t actor, uint32_t rec, uint16_t serial, uint8_t cat, uint8_t act) {
    uint32_t epoch = g_nef.motion_epoch;
    guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_BURST_CHARGE, 4.0f, 0.0f);
    if (epoch == g_nef.motion_epoch || read16(actor + 0x4b4u) != NEF_MOT_BURST_CHARGE) return;

    move07_release(c, actor);
    if (g_move07.owner != actor) {
        memset(&g_move07, 0, sizeof(g_move07));
    }
    g_move07.owner = actor;
    g_move07.channel = read32(actor + 0xb624u);

    /* Source Cat7:45 uses the same handler, effects and 18 shell108 requests
     * in both states. Supply the standalone #12 raised precondition only once
     * native motion203 has accepted, retaining #10/#11 state consumers. */
    if (g_nef.phase == NEF_PHASE_AWAKENED) {
        if (g_move05.owner != actor) move05_forget(c);
        g_move05.owner = actor;
        g_move05.channel = g_move07.channel;
        g_nef.move05_raised = true;
        g_nef.move05_raise_step = 0u;
        sync_nef_vis_mask(actor);
    }

    memset(&g_act, 0, sizeof(g_act));
    g_act.active = true;
    g_act.source_move07 = true;
    g_act.actor = actor;
    g_act.serial = serial;
    g_act.cat = cat;
    g_act.act = act;
    g_act.kind = NEF_CUST_CRYSTAL_BURST;
    g_act.owned_motion = NEF_MOT_BURST_CHARGE;
    g_act.stage = 0u;
    g_act.flags = 0u;
    g_act.combat_frame = 0.0f;
    g_act.source_arc_channel = g_move07.channel;

    write8(rec + 0x1a1u, 1u);
    guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
    guest_call4(c, RVA_STOP_MOVE, actor, 0u, 0u, 0u);
    disarm_nef_hitboxes(c, actor);
    set_nef_motion_speed(c, actor, 1.0f);
    /* XR 1002E167C stage0: arm body HTD[44] (HDE[55] r=1750cm f48..68 tremor) on slot 0. */
    arm_nef_hitbox(c, actor, NEF_MOVE07_HDE_QUAKE, 0u, 0u, true);
}

static void tick_move07(Cpu *c, uint32_t actor) {
    float cur_f = readf32(actor + 0x500u);
    g_act.combat_frame = cur_f;

    if (g_act.stage == 0u) {
        /* XR stage 1 (motion 203 / 0x022D) */
        if (!(g_act.flags & 1u) && move05_cross(c, actor, 44.0f)) {
            g_act.flags |= 1u;
            uint32_t req = actor + 0xb640u;
            guest_call4(c, RVA_CEFFECTREQ_INIT, req, 0u, 0u, 0u);
            write8(req + 0x0cu, read8(actor + 0x1054u));
            uint32_t h = guest_call4(c, RVA_POST_PEL_EFFECT, actor, 2u, NEF_MOVE07_PEL_VORTEX, req);
            if (h >= 0x10000u) {
                g_move07.vortex_fx = h;
                g_diag.pel_post_cnt++;
            }
            move07_play_root_se(c, actor, 10073u);
            /* XR shake(actor, -1, 10, 0, 3) -> GU root shake preset 1 (standard charge tremor) */
            guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 1u, 0u);
        }
        if (!(g_act.flags & 2u) && move05_cross(c, actor, 106.0f)) {
            g_act.flags |= 2u;
            move07_play_root_se(c, actor, 10074u);
        }
        /* XR 1002E05BC(counter=0) -> 1007F12C0 mode 1. GU's matching
         * 600B0A48 -> 600727D0 recognizes crossing end=259 before wrapping
         * to loop=140. Raw actor+4FC has already wrapped and never reaches 259.
         * Keep the accepted gate pending across native setMotion rejection. */
        if (!(g_act.flags & 8u) && move05_frame_test(c, actor, 259.0f, 0x0b0a48u))
            g_act.flags |= 8u;
        if (g_act.flags & 8u) {
            uint32_t epoch = g_nef.motion_epoch;
            guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_BURST_RELEASE, 4.0f, 0.0f);
            if (epoch != g_nef.motion_epoch && read16(actor + 0x4b4u) == NEF_MOT_BURST_RELEASE) {
                g_act.stage = 1u;
                g_act.owned_motion = NEF_MOT_BURST_RELEASE;
                g_act.combat_frame = 0.0f;
                set_nef_motion_speed(c, actor, 1.0f);
                /* XR 1002E167C stage1->2: arm body HTD[46] (HDE[56] f136..146 r=800cm Z=+50cm mv=2.0) on slot 0. */
                arm_nef_hitbox(c, actor, NEF_MOVE07_HDE_SLAM, 0u, 0u, true);
                diag_log_stage(actor, 1u, NEF_MOT_BURST_RELEASE, cur_f, 1.0f, NEF_MOVE07_HDE_SLAM);
            }
        }
        return;
    }

    /* XR stage 2 (motion 204 / 0x022E) */
    if (!(g_act.flags & 4u) && move05_cross(c, actor, 136.0f)) {
        g_act.flags |= 4u;
        move07_stop(c, &g_move07.vortex_fx, NEF_MOVE07_PEL_VORTEX);
        move07_spawn_18_shells(c, actor);
        uint32_t req = actor + 0xb640u;
        guest_call4(c, RVA_CEFFECTREQ_INIT, req, 0u, 0u, 0u);
        write8(req + 0x0cu, read8(actor + 0x1054u));
        uint32_t h = guest_call4(c, RVA_POST_PEL_EFFECT, actor, 2u, NEF_MOVE07_PEL_BURST, req);
        if (h >= 0x10000u) {
            g_move07.burst_fx = h;
            g_diag.pel_post_cnt++;
        }
        /* XR shake(actor, -1, 5, 0, 3) -> GU root shake preset 5 (verified GU heavy slam shake!) */
        guest_call4(c, RVA_CAM_SHAKE_JOINT, actor, 0xFFFFFFFFu, 5u, 0u);
    }

    if (cur_f >= 15.0f && guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) {
        move07_stop(c, &g_move07.burst_fx, NEF_MOVE07_PEL_BURST);
        nef_hunt_recover(c,actor);
    }
}
