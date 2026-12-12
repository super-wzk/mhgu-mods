/* GU 1.4 AAPCS-VFP. Only native shell objects enter this adapter. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define sinf oroshi_sinf
#define cosf oroshi_cosf
__attribute__((pcs("aapcs"))) float sinf(float),cosf(float);
typedef struct { uint32_t r[16]; uint64_t simd[16]; } Cpu;
uint32_t g_main_base, oroshi_originals[9];
#define MAIN g_main_base
extern void oroshi_boundary_call(Cpu *,uint32_t);
enum {
    OROSHI_EM_ID      = 0x010Bu,
    OROSHI_SHELL01_ID = 0x7Eu,
    EN_ID_OFF         = 0xB5F0u,
    EN_AREA_OFF       = 0x1054u,
    EN_AI_OFF         = 0x1428u,
    EN_WORK_OFF       = 0xCAC0u,

    /* Verified GU 1.4 RVAs */
    RVA_POST_EFX      = 0x0006FF74u,
    RVA_PSL_POST      = 0x00070028u,
    RVA_GROUND_RAY    = 0x00183AD0u,
    RVA_GROUND_FLAGS  = 0x00041E80u,
    RVA_TICK_TIMER    = 0x00072128u,
    RVA_FLOOR_Y       = 0x00049B4Cu,
    RVA_SETUP_ALLOC   = 0x003FAF28u,
    RVA_SHELL_LOAD    = 0x0048C388u,
    RVA_SHELL_POST    = 0x0048C4F0u,
    RVA_EFX_INIT      = 0x004A2F5Cu,
    RVA_EM011_EMITTER = 0x00D707ECu,
    RVA_SHELL_ARM     = 0x003FBDC4u,
    RVA_SHELL01_TABLE = 0x017A7418u,
    RVA_SHELL_CANCEL_ATK = 0x004A2A50u,
    RVA_SHELL_EFX_CONTEXT = 0x004A1D34u,
    RVA_SHELL_EFX_POST = 0x004A1E50u,
    RVA_EM011_CHARGE  = 0x00D71E54u,
    RVA_EM011_FROST_ATK = 0x00D748D4u,
    RVA_EM011_ACTION_CHG = 0x00D7049Cu,
    RVA_AT_FRAME      = 0x000B0A30u,
    RVA_EFX_REQUEST   = 0x00040B10u,
    RVA_EFX_REQUEST_END = 0x00040B50u,
    RVA_EFX_STOP      = 0x0043BCC4u,

    /* Verified GU 1.4 data/GOT RVAs */
    RVA_SRESOURCE_PTR = 0x02126A64u,
    RVA_GOT_VEC_CONST = 0x01838B4Cu,
    RVA_GOT_SHELL_MGR = 0x01838DA0u,
    RVA_GOT_PARAM_VT  = 0x0183CD48u,
    RVA_OR_POS_TBL    = 0x017A6D10u,
    RVA_OR_DELAY_TBL  = 0x016A34E4u,
};

#define GB 0u

static inline void *g_ptr(uint32_t va) { return (void *)(GB + (uintptr_t)va); }
static inline uint32_t g_rd32(uint32_t va) { uint32_t v = 0; memcpy(&v, g_ptr(va), 4); return v; }
static inline void g_wr32(uint32_t va, uint32_t v) { memcpy(g_ptr(va), &v, 4); }
static inline uint16_t g_rd16(uint32_t va) { uint16_t v = 0; memcpy(&v, g_ptr(va), 2); return v; }
static inline void g_wr16(uint32_t va, uint16_t v) { memcpy(g_ptr(va), &v, 2); }
static inline uint8_t g_rd8(uint32_t va) { return *(const uint8_t *)g_ptr(va); }
static inline void g_wr8(uint32_t va, uint8_t v) { *(uint8_t *)g_ptr(va) = v; }
static inline float g_rdf32(uint32_t va) { float v = 0.0f; memcpy(&v, g_ptr(va), 4); return v; }
static inline void g_wrf32(uint32_t va, float v) { memcpy(g_ptr(va), &v, 4); }

static bool g_rd32_safe(uint32_t address,uint32_t *out) {
    if (address<0x10000u) return false;
    *out=g_rd32(address);
    return true;
}
static uint32_t g_oroshi_shell01_def;
typedef struct { uint32_t addr, stamp; int slot; } Actor;
static Actor actors[8];

/* GU 48C6C8 inserts the accepted shell into one of 144 manager slots
 * before postShell returns. Never follow a cached shell on retirement. */
enum { SHELL_COUNT = 0x90, SHELL_TABLE_SIZE = 90 };
typedef struct {
    uint32_t shell, setup, owner, stamp;
    uint8_t sub, rearm;
    bool armed;
} Pillar;
static Pillar pillars[SHELL_COUNT];
static uint32_t shell_methods[2 + SHELL_TABLE_SIZE];
extern const uint32_t oroshi_boundary_entries[9];

extern int oroshi_identity(uint32_t actor, uint32_t *stamp);
void oroshi_retired(uint32_t actor);
/* Per-actor handle table for 4U 7e9404/7ee2b0 attached em035_005 (PEL 3223).
 * Never stored in GU work+0x54 (which GU d72dfc uses as an obstacle flag). */
typedef struct Frost005Slot {
    uint32_t self;
    uint32_t ef;
} Frost005Slot;
static Frost005Slot g_frost005[8];

static Actor *live_oroshi(uint32_t obj) {
    if (!obj) return 0;
    for (unsigned i=0; i<8; ++i) {
        Actor *a=&actors[i];
        if (a->addr!=obj) continue;
        uint32_t stamp=0;
        int slot=oroshi_identity(obj,&stamp);
        if (slot==-1) return 0; /* between roster updates */
        if (slot<0 || (a->slot>=0 && a->stamp!=stamp)) {
            oroshi_retired(obj);
            return 0;
        }
        a->stamp=stamp; a->slot=slot;
        return a;
    }
    return 0;
}
static bool is_oroshi_obj(uint32_t obj) { return live_oroshi(obj) != 0; }
static void call_prev(Cpu *c,unsigned i) { oroshi_boundary_call(c,oroshi_originals[i]); }
static uint32_t guest_call4(Cpu *c,uint32_t target,uint32_t a,uint32_t b,uint32_t d,uint32_t e) {
    Cpu frame=*c;
    frame.r[0]=a;frame.r[1]=b;frame.r[2]=d;frame.r[3]=e;
    oroshi_boundary_call(&frame,target);
    return frame.r[0];
}
static float guest_call_f32(Cpu *c,uint32_t target,uint32_t a,uint32_t b,uint32_t d,uint32_t e,float arg) {
    Cpu frame=*c;
    frame.r[0]=a;frame.r[1]=b;frame.r[2]=d;frame.r[3]=e;
    memcpy(frame.simd,&arg,4);
    oroshi_boundary_call(&frame,target);
    float out;memcpy(&out,frame.simd,4);
    return out;
}
/* shell01 is an additional ARC member, not the FILES[25] shell list.
 * Resolve by the same (CRC,type) and resource-cache virtual as SPC7.
 * Refresh before every bind rather than dereferencing a previous quest. */
static uint32_t resolve_oroshi_shell01_def(Cpu *c) {
    uint32_t cache=g_rd32(MAIN+RVA_SRESOURCE_PTR);
    if (!cache) return 0;
    uint32_t lookup=g_rd32(g_rd32(cache)+14*4);
    uint32_t def=guest_call4(c,lookup,cache,lookup,0x64d032b1u,0x4aa69872u);
    if (!def || (g_rd32(def+0x50)&0x51u)!=1u) return 0;
    return g_oroshi_shell01_def=def;
}
bool oroshi_created(uint32_t actor, uint32_t stamp, int slot) {
    /* Reinitialization at the same address starts a new lifetime, even if
     * GU reused both the set id and revision. Do not follow old pointers. */
    oroshi_retired(actor);
    int vacant=-1, missing=-1;
    for (int i=0; i<8; ++i) {
        Actor *a=&actors[i];
        if (a->addr) {
            uint32_t key=0;
            int current=oroshi_identity(a->addr,&key);
            if (current==-1) missing=i;
            else if (current<0 || (a->slot>=0 && key!=a->stamp))
                oroshi_retired(a->addr);
        }
        if (!a->addr && vacant<0) vacant=i;
    }
    /* Only reclaim an unlisted entry under actual capacity pressure. */
    if (vacant<0 && missing>=0) {
        oroshi_retired(actors[missing].addr);
        vacant=missing;
    }
    if (vacant<0) return false;
    actors[vacant]=(Actor){actor,stamp,slot};
    return true;
}
void oroshi_retired(uint32_t actor) {
    for (unsigned i=0; i<SHELL_COUNT; ++i)
        if (pillars[i].owner == actor) pillars[i] = (Pillar){0};
    unsigned live=0;
    for(unsigned i=0;i<8;i++){
        if(actors[i].addr==actor)actors[i]=(Actor){0};
        if(g_frost005[i].self==actor)g_frost005[i]=(Frost005Slot){0};
        if(actors[i].addr)live++;
    }
    if(!live)g_oroshi_shell01_def=0;
}
static void hook_shell_load(Cpu *c) {
    uint32_t owner=c->r[1],sid=c->r[2];
    call_prev(c,0);
    if(sid==OROSHI_SHELL01_ID && is_oroshi_obj(owner))
        (void)resolve_oroshi_shell01_def(c);
}
/* Hook 1: sShellManager::postShell (0x48c4f0) — bind Oroshi's ice-pillar shell def ONLY for 0x010B! */
static void finish_oroshi_shell(Cpu *c, uint32_t sh, uint32_t mgr, uint32_t owner, uint32_t def);

static void hook_shell_post(Cpu *c) {
    uint32_t mgr = c->r[0];
    uint32_t req = c->r[1];
    if (mgr >= 0x10000u && req >= 0x10000u) {
        uint32_t sid = 0, owner = 0;
        if (g_rd32_safe(req + 4u, &sid) && sid == OROSHI_SHELL01_ID &&
            g_rd32_safe(req + 0xCu, &owner) && is_oroshi_obj(owner)) {
            uint32_t def = resolve_oroshi_shell01_def(c);
            if (def >= 0x10000u) {
                uint32_t slot_va = mgr + 0x1Cu + 4u * OROSHI_SHELL01_ID;
                uint32_t saved_def = g_rd32(slot_va);
                g_wr32(slot_va, def);
                call_prev(c, 1);
                g_wr32(slot_va, saved_def);
                /* postShell returns a shell only after slot79 accepted its real resources.
                 * Complete the missing Kirin end phase before its first native move tick;
                 * this path also covers interpreted virtual calls that bypass fnhook_set. */
                finish_oroshi_shell(c, c->r[0], mgr, owner, def);
                return;
            }
        }
    }
    call_prev(c, 1);
}

/* Spawn one Oroshi Kirin ice pillar shell (0x7e = em011_01_shell01) at world (px, py, pz, yaw16)
 * using GU's exact cSetupParamEm011_01 allocator (0x3faf28) and sShellManager::postShell (0x48c4f0). */
static uint32_t spawn_oroshi_ice_pillar(Cpu *c, uint32_t self, float px, float py, float pz, uint16_t yaw16, uint32_t sub) {
    uint32_t sm_ptr_va = 0, sm = 0, param_vt = 0, vec_va = 0;
    if (!g_rd32_safe(MAIN + RVA_GOT_SHELL_MGR, &sm_ptr_va) || sm_ptr_va < 0x10000u) return 0u;
    if (!g_rd32_safe(sm_ptr_va, &sm) || sm < 0x10000u) return 0u;
    if (!g_rd32_safe(MAIN + RVA_GOT_PARAM_VT, &param_vt) || param_vt < 0x10000u) return 0u;
    if (!g_rd32_safe(MAIN + RVA_GOT_VEC_CONST, &vec_va) || vec_va < 0x10000u) return 0u;

    uint32_t req = guest_call4(c, MAIN + RVA_SETUP_ALLOC, 0x40u, 0x10u, 0u, 0u);
    if (req < 0x10000u) return 0u;

    /* Populate cSetupParamEm011_01 byte-identically to 0xd77fd0..0xd7808c / 0xd74aac..0xd74b4c */
    g_wr32(req + 0x00u, param_vt + 8u);
    g_wr32(req + 0x04u, OROSHI_SHELL01_ID);
    g_wr32(req + 0x08u, sub);
    g_wr32(req + 0x0Cu, self);
    g_wrf32(req + 0x10u, px);
    g_wrf32(req + 0x14u, py);
    g_wrf32(req + 0x18u, pz);
    g_wr32(req + 0x1Cu, 0u);
    g_wr32(req + 0x20u, g_rd32(vec_va + 0u));
    g_wr32(req + 0x24u, g_rd32(vec_va + 4u));
    g_wr32(req + 0x28u, g_rd32(vec_va + 8u));
    g_wr32(req + 0x2Cu, 0u);
    g_wr32(req + 0x30u, 0u);
    g_wr32(req + 0x34u, (uint32_t)yaw16);
    g_wr32(req + 0x38u, 0u);
    g_wr16(req + 0x3Cu, 0xFFFFu);
    g_wr16(req + 0x3Eu, 0u);

    /* Call through 0x48c4f0 (hits our hook_shell_post -> binds em011_01_shell01 -> creates ice pillar!) */
    uint32_t tgt = MAIN + RVA_SHELL_POST;
    uint32_t sh = guest_call4(c, tgt, sm, req, 0u, 0u);
    return sh;
}

/* Snap (px, py, pz) to exact terrain floor via GU 0x49b4c(self, &pos, 0, area, 0, 0, 0, 0).
 * Verified at GU 0x1814d8..0x1814fc: when r2 (prev_pos) == NULL, 0x49b4c starts the downward raycast
 * at pos.y + 0.0f (no automatic +100 uplift), so add +150.0f above py matching GU 0x08e4d4/0x0a7838! */
static float snap_to_floor(Cpu *c, uint32_t self, float px, float py, float pz) {
    uint32_t saved_sp = c->r[13];
    _Alignas(16) uint8_t scratch[48] = {0}; uint32_t sp = (uintptr_t)scratch;
    uint32_t pos_va = sp + 16u;
    g_wr32(sp + 0u,  0u);
    g_wr32(sp + 4u,  0u);
    g_wr32(sp + 8u,  0u);
    g_wr32(sp + 12u, 0u);
    g_wrf32(pos_va + 0u,  px);
    g_wrf32(pos_va + 4u,  py + 150.0f);
    g_wrf32(pos_va + 8u,  pz);
    g_wr32(pos_va + 12u, 0u);
    uint8_t area = g_rd8(self + EN_AREA_OFF);
    c->r[13] = sp;
    float y = guest_call_f32(c, MAIN + RVA_FLOOR_Y, self, pos_va, 0u, (uint32_t)area, 0.0f);
    c->r[13] = saved_sp;
    return y;
}

/* Hook 2: uEm011_00::updateOroshiPattern (0xd707ec) — restores Capcom's deleted ice-pillar spawn
 * for all 14 4U Oroshi-exclusive formations (pat 0..13) using GU's own embedded 4U tables! */
static void hook_em011_emitter(Cpu *c) {
    uint32_t self = c->r[0];
    uint32_t is_or = c->r[1];
    if (is_or != 1u || !is_oroshi_obj(self)) {
        call_prev(c, 2);
        return;
    }

    uint32_t work = g_rd32(self + EN_WORK_OFF);
    if (work < 0x10000u || g_rd8(work + 0x20u) == 0u)
        return;

    /* Tick countdown timer work+0x1c identically to 0xd70844..0xd70860 (0x72128(self, work+0x1c, 1.0f)) */
    (void)guest_call_f32(c, MAIN + RVA_TICK_TIMER, self, work + 0x1Cu, 0u, 0u, 1.0f);
    if (g_rdf32(work + 0x1Cu) > 0.0f)
        return;

    uint8_t pat   = g_rd8(work + 0x21u);
    uint8_t step  = g_rd8(work + 0x16u);
    uint8_t count = g_rd8(work + 0x15u);
    float ox = g_rdf32(work + 0x30u);
    float oy = g_rdf32(work + 0x34u);
    float oz = g_rdf32(work + 0x38u);
    uint16_t yaw16 = g_rd16(work + 0x40u);

    /* Compute rotated local offset (dx, dy, dz) from GU's embedded 4U OR_POS_TBL (0x17a6d10) */
    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
    if (pat < 14u) {
        uint32_t tbl_ptr = 0;
        if (g_rd32_safe(MAIN + RVA_OR_POS_TBL + 4u * pat, &tbl_ptr) && tbl_ptr >= 0x10000u) {
            float rx = g_rdf32(tbl_ptr + 12u * step + 0u);
            float ry = g_rdf32(tbl_ptr + 12u * step + 4u);
            float rz = g_rdf32(tbl_ptr + 12u * step + 8u);
            float rad = (float)yaw16 * (6.28318530718f / 65536.0f);
            float sn = sinf(rad), cs = cosf(rad);
            dx = rx * cs + rz * sn;
            dy = ry;
            dz = rz * cs - rx * sn;
        }
    }

    /* Resolve world target (px, py, pz) matching GU 0xd70a0c 14-case jump table */
    float px = ox + dx, py = oy + dy, pz = oz + dz;
    bool need_floor = true;
    uint32_t sub = 0u; /* 4U 7ebb4c: ordinary formations use shell39 subtype 0. */
    uint32_t ai = g_rd32(self + EN_AI_OFF);

    if (pat <= 13u) {
        switch (pat) {
        case 0: case 1: case 9:
            /* 0xd70b44: monster-origin rotated formation */
            px = ox + dx; py = oy + dy; pz = oz + dz;
            need_floor = true;
            sub = 0u;
            break;
        case 2: case 3: case 4: case 5: case 7: case 8:
            /* 0xd70a44: hunter-target-origin rotated formation */
            if (ai >= 0x10000u) {
                px = g_rdf32(ai + 0x1D0u) + dx;
                py = g_rdf32(ai + 0x1D4u) + dy;
                pz = g_rdf32(ai + 0x1D8u) + dz;
            }
            need_floor = true;
            sub = 0u;
            break;
        case 6: case 12: case 13:
            /* 0xd70cb4 / 0xd70ce0 / 0xd70e70: direct target ice pillar */
            if (ai >= 0x10000u) {
                px = g_rdf32(ai + 0x1D0u);
                py = g_rdf32(ai + 0x1D4u);
                pz = g_rdf32(ai + 0x1D8u);
            }
            need_floor = true;
            sub = (pat == 6u) ? 0u : 2u; /* 4U 7ec244 / 7ec38c */
            break;
        case 10: case 11:
            /* 0xd70bd0: self-centered ice burst */
            px = g_rdf32(self + 0x40u);
            py = g_rdf32(self + 0x44u);
            pz = g_rdf32(self + 0x48u);
            need_floor = false;
            sub = 0u;
            break;
        default:
            break;
        }
        if (need_floor)
            py = snap_to_floor(c, self, px, py, pz);

        /* Spawn the actual Oroshi Kirin ice pillar shell (0x7e -> em011_01_shell01)! */
        (void)spawn_oroshi_ice_pillar(c, self, px, py, pz, yaw16, sub);
    }

    /* Advance wave step & next delay identically to GU 0xd70b9c..0xd70ca0 */
    if (step <= 1u && pat < 14u) {
        uint32_t next_dly = g_rd32(MAIN + RVA_OR_DELAY_TBL + 12u * pat + 4u * step + 4u);
        g_wr32(work + 0x18u, next_dly);
    }
    g_wr32(work + 0x1Cu, g_rd32(work + 0x18u));
    step = (uint8_t)(step + 1u);
    g_wr8(work + 0x16u, step);
    if (step >= count) {
        g_wr32(work + 0x1Cu, 0u);
        g_wr32(work + 0x18u, 0u);
        g_wr8(work + 0x16u, 0u);
        g_wr8(work + 0x15u, 0u);
        g_wr8(work + 0x20u, 0u);
    }
}

/* Private virtual +0x138. At 6FF74 and 70028 the model is already in
 * r1, the list and id are in r2/r3, and request + table are on the stack. */
static void hook_post_efx(Cpu *c) {
    uint32_t self = c->r[0];
    /* GU 6FF74 calls this method at 70010. Leave direct PSL callers alone. */
    if (c->r[14] == MAIN + 0x70014u && c->r[2] == 2u && is_oroshi_obj(self)) {
        switch (c->r[3]) {
        case 0u:  c->r[3] = 3222u; break; /* 4U 7edb40: em035_000, flags 5, joint 0 */
        case 30u:
        case 31u: c->r[3] = 3203u; break; /* 3D ef_em035 ice pillar (GU id 30 shape) */
        case 60u: c->r[3] = 3222u; break; /* second normal mist post, 4U 7edb40 */
        case 61u: c->r[3] = 3221u; break; /* 4U 7edac0: em035_004; not the attack's em035_005 */
        case 90u: c->r[3] = 3208u; break; /* close-range multi-shard ice eruption (em035_006, GU id 30 shape) */
        default: break;
        }
    }
    call_prev(c, 3);
}

/* Reuse Stygian's motion-effect ground-set adapter (em057_01_psl_c).
 * 4U 391b50 -> c09b20 supplies (2 << groundKind) | 1 to c08060.
 * GU's PSL request defaults to all grounds: qe006 then draws lava together
 * with normal dust. Keep every authored unit; select the actual ground set.
 * 70028 is the real virtual PSL caller, including its fifth stack argument. */
static void hook_psl_post(Cpu *c) {
    uint32_t self = c->r[0], ent = c->r[2], slot = c->r[3];
    if (is_oroshi_obj(self) && ent >= 0x10000u && slot < 32u &&
        g_rd32(ent + 0x44u + 4u * slot) == 4u) {
        uint32_t id = g_rd16(ent + 4u + 2u * slot);
        /* Exactly the source MEF's qe006 records, not roar/ice records. */
        bool dust = id == 4097u || id == 4098u || id == 4099u ||
                    (id >= 4101u && id <= 4103u) || (id >= 4105u && id <= 4107u) ||
                    (id >= 4109u && id <= 4114u) || id == 4117u || id == 4118u || id == 350u;
        uint32_t req = g_rd32(c->r[13]);
        if (dust && req >= 0x10000u) {
            uint32_t saved_sp = c->r[13];
            _Alignas(16) uint8_t scratch[0xA0] = {0}; uint32_t sp = (uintptr_t)scratch;
            uint32_t from = sp + 0x20u, to = sp + 0x30u, hit = sp + 0x40u, out = sp + 0x50u;
            uint32_t rec = g_rd32(self + EN_AI_OFF), mgr = g_rd32(MAIN + 0x21270E0u);
            memset(g_ptr(sp), 0, 0xA0u);
            float gy = g_rdf32(rec + 0x5B4u);
            g_wrf32(from, g_rdf32(rec + 0x40u));
            g_wrf32(from + 4u, gy + 100.0f);
            g_wrf32(from + 8u, g_rdf32(rec + 0x48u));
            memcpy(g_ptr(to), g_ptr(from), 16);
            g_wrf32(to + 4u, gy - 300.0f);
            g_wr32(sp, hit); g_wr32(sp + 4u, out); g_wr32(sp + 8u, 64u);
            c->r[13] = sp;
            if (mgr) (void)guest_call4(c, MAIN + RVA_GROUND_RAY, mgr, from, to, g_rd8(self + EN_AREA_OFF));
            c->r[13] = saved_sp;
            /* GU's native collision-to-EFL mask classifier also handles water
             * depth and GU-only ground classes. Do not assume that 4U's raw
             * attribute-to-kind conversion applies to GU collision records. */
            uint32_t ground = g_rd8(hit) ? guest_call4(c, MAIN + RVA_GROUND_FLAGS, out, 0u, 0u, 0u) : 3u;
            g_wr32(req + 0x14u, g_rd32(req + 0x14u) | 0x80000u);
            g_wr32(req + 0x6Cu, ground);
        }
    }
    call_prev(c, 7);
}

/* Source 4U 7e8b80 -> GU d71e54: both start motion 0x407, step 0
 * enters step 1, and native motion-end returns control via the enemy virtual.
 * GU removed the Oroshi posts and skips the Kirin-only frame-53/60 side effect.
 * Restore just the two source posts. No extra clock or persistent owner state. */
static uint32_t post_oroshi_effect(Cpu *c, uint32_t self, uint32_t id) {
    uint32_t saved_sp = c->r[13];
    _Alignas(16) uint8_t scratch[0x140] = {0}; uint32_t req = (uintptr_t)scratch;
    c->r[13] = req;
    (void)guest_call4(c, MAIN + RVA_EFX_REQUEST, req, 0u, 0u, 0u);
    /* uEnemy::postEffect supplies the live model; the native request constructor
     * supplies defaults, including area FE which 53b500 resolves from self. */
    uint32_t ef = guest_call4(c, MAIN + RVA_POST_EFX, self, 2u, id, req);
    (void)guest_call4(c, MAIN + RVA_EFX_REQUEST_END, req, 0u, 0u, 0u);
    c->r[13] = saved_sp;
    return ef;
}

static bool at_motion_frame(Cpu *c, uint32_t self, float frame) {
    uint32_t saved_s0;
    memcpy(&saved_s0, c->simd, 4);
    memcpy(c->simd, &frame, 4);
    uint32_t accepted = guest_call4(c, MAIN + RVA_AT_FRAME, self, 0u, 0u, 0u);
    memcpy(c->simd, &saved_s0, 4);
    return accepted != 0u;
}

static void stop_frost_005(Cpu *c, uint32_t self) {
    for (unsigned i = 0; i < 8u; i++) {
        if (g_frost005[i].self != self) continue;
        uint32_t ef = g_frost005[i].ef;
        g_frost005[i].self = 0u;
        g_frost005[i].ef = 0u;
        if (ef >= 0x10000u) {
            uint32_t fl = 0u, w200 = 0u, uid = 0u;
            if (g_rd32_safe(ef + 12u, &fl) && g_rd32_safe(ef + 0xC8u, &w200) &&
                g_rd32_safe(ef + 0x1B4u, &uid) &&
                (((fl & 7u) == 1u) || (((w200 >> 16) & 0xFFu) != 0u)) && uid == 3223u) {
                (void)guest_call4(c, MAIN + RVA_EFX_STOP, self, ef, 0u, 0u);
            }
        }
        return;
    }
}

static void start_frost_005(Cpu *c, uint32_t self) {
    stop_frost_005(c, self);
    uint32_t ef = post_oroshi_effect(c, self, 3223u);
    if (ef < 0x10000u) return;
    /* Reclaim any slot whose actor is no longer live or pick first free slot. */
    unsigned dst = 8u;
    for (unsigned i = 0; i < 8u; i++) {
        if (g_frost005[i].self == 0u) { dst = i; break; }
        uint32_t fl = 0u;
        if (!g_rd32_safe(g_frost005[i].self + 12u, &fl) || ((fl & 7u) != 1u)) {
            g_frost005[i].self = 0u;
            g_frost005[i].ef = 0u;
            dst = i;
            break;
        }
    }
    if (dst == 8u) dst = 0u;
    g_frost005[dst].self = self;
    g_frost005[dst].ef = ef;
}

/* 4U 7edf2c: forward +200cm rotated offset from AI pos/yaw -> spawn sub=4
 * (em035_006 world ice eruption + HDS[4/6] ice damage + 3209 shatter). */
static void spawn_d748d4_explosion(Cpu *c, uint32_t self, uint32_t ai) {
    float ox = g_rdf32(ai + 0x40u);
    float oy = g_rdf32(ai + 0x44u);
    float oz = g_rdf32(ai + 0x48u);
    uint16_t yaw16 = g_rd16(ai + 0x54u);
    float rad = (float)yaw16 * (6.28318530718f / 65536.0f);
    float px = ox + 200.0f * sinf(rad);
    float pz = oz + 200.0f * cosf(rad);
    float py = snap_to_floor(c, self, px, oy, pz);
    (void)spawn_oroshi_ice_pillar(c, self, px, py, pz, yaw16, 4u);
}

static void hook_em011_charge(Cpu *c) {
    uint32_t self = c->r[0];
    if (!is_oroshi_obj(self)) { call_prev(c, 4); return; }
    uint32_t ai = g_rd32(self + EN_AI_OFF);
    uint8_t step = g_rd8(ai + 0x1A1u);
    if (step == 1u && at_motion_frame(c, self, 60.0f))
        (void)post_oroshi_effect(c, self, 3221u);
    call_prev(c, 4);
    if (step == 0u && g_rd8(ai + 0x1A1u) == 1u)
        (void)post_oroshi_effect(c, self, 3220u);
}

/* Hook 5: 4U 7e9404 <-> GU d748d4 (a2 != 0 Oroshi frost gather + forward explosion).
 * step 1: frame 30 start em035_005 (3223, joint 2), frame 143 forward sub=4 explosion,
 *         frame 170 step 1->2 transition restarts em035_005.
 * step 2: frame 143 forward sub=4 explosion, frame 150 stop em035_005 via 43bcc4. */
static void hook_em011_frost_atk(Cpu *c) {
    uint32_t self = c->r[0];
    uint32_t a2 = c->r[1];
    if (a2 == 0u || !is_oroshi_obj(self)) {
        call_prev(c, 5);
        return;
    }
    uint32_t ai = g_rd32(self + EN_AI_OFF);
    if (ai < 0x10000u) {
        call_prev(c, 5);
        return;
    }
    uint8_t step = g_rd8(ai + 0x1A1u);
    if (step == 1u) {
        if (at_motion_frame(c, self, 143.0f))
            spawn_d748d4_explosion(c, self, ai);
        if (at_motion_frame(c, self, 30.0f))
            start_frost_005(c, self);
    } else if (step == 2u) {
        if (at_motion_frame(c, self, 143.0f))
            spawn_d748d4_explosion(c, self, ai);
        if (at_motion_frame(c, self, 150.0f))
            stop_frost_005(c, self);
    }
    call_prev(c, 5);
    if (step == 1u && g_rd8(ai + 0x1A1u) == 2u)
        start_frost_005(c, self);
}

/* Hook 6: uEm011_00::onActionChange (0xd7049c) — release any active 3223 em035_005 on cancel/flinch/end. */
static void hook_em011_action_chg(Cpu *c) {
    uint32_t self = c->r[0];
    if (is_oroshi_obj(self))
        stop_frost_005(c, self);
    call_prev(c, 6);
}

/* 4U shell39 C84C0C/C84D40: native age units, NOT model or FUP vector values. */
static const float pillar_start[3] = {46.0f, 36.0f, 46.0f};
static const float pillar_life[3] = {360.0f, 60.0f, 106.0f};

/* Same request construction as GU 3FB104/3FBED0. The shell's resource,
 * transform, area and effect virtual supply the complete native context. */
static uint32_t post_pillar_main(Cpu *c, uint32_t sh, uint32_t param) {
    uint32_t saved_sp = c->r[13];
    _Alignas(16) uint8_t scratch[0x140] = {0}; uint32_t sp = (uintptr_t)scratch;
    uint32_t req = sp + 16u;
    c->r[13] = sp;
    (void)guest_call4(c, MAIN + RVA_EFX_REQUEST, req, 0u, 0u, 0u);
    uint32_t vt = g_rd32(sh);
    uint32_t model = guest_call4(c, g_rd32(vt + 304u), sh, 0u, 0u, 0u);
    g_wr32(sp, g_rd8(sh + 4180u));
    g_wr32(sp + 4u, sh + 64u);
    g_wr32(sp + 8u, 0xFFFFFFFFu);
    (void)guest_call4(c, MAIN + RVA_SHELL_EFX_CONTEXT, sh, req, model, 0u);
    uint32_t ef = guest_call4(c, MAIN + RVA_SHELL_EFX_POST, sh, param, req, 0u);
    (void)guest_call4(c, MAIN + RVA_EFX_REQUEST_END, req, 0u, 0u, 0u);
    c->r[13] = saved_sp;
    return ef;
}

/* Complete accepted factory creations. Only source shell39 subtypes 0..2 gain
 * the preview -> owned main -> native stop + world shatter lifecycle. The
 * separate subtype-4 explosion and legacy subtype 3 retain their existing path. */
static void finish_oroshi_shell(Cpu *c, uint32_t sh, uint32_t mgr, uint32_t owner, uint32_t def) {
    if (sh < 0x10000u) return;
    uint32_t setup_rec = 0;
    if (g_rd32(sh + 4996u) != def || def != g_oroshi_shell01_def) return;
    if (!g_rd32_safe(sh + 4972u, &setup_rec) || setup_rec < 0x10000u) return;
    if (g_rd32(setup_rec + 12u) != owner || g_rd32(setup_rec + 4u) != OROSHI_SHELL01_ID) return;
    Actor *actor = live_oroshi(owner);
    if (!actor) return;
    uint8_t sub = g_rd8(setup_rec + 8u);
    if (sub <= 2u) {
        uint32_t table = MAIN + RVA_SHELL01_TABLE;
        if (g_rd32(sh) != table || g_rd32(table + 84*4) != oroshi_originals[8]) return;
        Pillar *binding = 0;
        for (unsigned i=0; i<SHELL_COUNT; ++i) {
            if (pillars[i].shell == sh) pillars[i] = (Pillar){0};
            if (g_rd32(mgr + 0x6d8cu + i*4u) == sh) binding = &pillars[i];
        }
        if (!binding) return;
        if (!shell_methods[2+84]) {
            memcpy(shell_methods, g_ptr(table - 8u), sizeof shell_methods);
            shell_methods[2+84] = oroshi_boundary_entries[8];
        }
        /* Suspend GU's optional rearm while the preview has no attack. */
        uint8_t flags = g_rd8(sh + 0x15ed);
        *binding = (Pillar){sh, setup_rec, owner, actor->stamp, sub, flags & 1u, false};
        g_wr8(sh + 0x15ed, flags & ~1u);
        g_wr32(sh, (uintptr_t)&shell_methods[2]);
    }
    if (sub <= 4u) {
        g_wr32(sh + 5596u, (sub == 4u) ? 6u : 5u); /* a1[1399] -> MhHitAtk slot 1 shatter HDS[5/6] */
        uint32_t end_ef = guest_call4(c, MAIN + RVA_EFX_INIT, sh, sub <= 2u ? 2u : 1u, 0xFFFFFFFFu, 0u);
        if (end_ef >= 0x10000u)
            g_wr32(sh + 5588u, end_ef);            /* a1[1397] -> slot82 shatter burst effect (3209 em035_011) */
        if (sub <= 2u) {
            g_wr32(sh + 5580u, guest_call4(c, MAIN + RVA_EFX_INIT, sh, 1u, 0xFFFFFFFFu, 0u));
            g_wrf32(sh + 5652u, pillar_life[sub]);
            /* Source installs its attack only when the main pillar starts.
             * Keep the delivered HDS values, and let slot86 rearm at that point. */
            (void)guest_call4(c, MAIN + RVA_SHELL_CANCEL_ATK, sh, 0u, 0u, 0u);
        } else {
            (void)guest_call4(c, MAIN + RVA_SHELL_ARM, sh, 0u, 0u, 0u);
        }
    }
}

/* GU tail-calls slot 84 AFTER its owner check, single age increment and
 * >life exit. Preserve Kirin position updates and original return registers. */
static void hook_pillar_update(Cpu *c) {
    uint32_t sh = c->r[0];
    oroshi_boundary_call(c, oroshi_originals[8]);
    if (g_rd8(sh + 4u) != 1u || !g_oroshi_shell01_def ||
        g_rd32(sh + 4996u) != g_oroshi_shell01_def) return;
    uint32_t setup = g_rd32(sh + 4972u);
    for (unsigned i=0; i<SHELL_COUNT; ++i) {
        Pillar *p = &pillars[i];
        if (p->shell != sh || p->setup != setup) continue;
        uint8_t sub = p->sub;
        if (g_rd32(setup + 12u) != p->owner || g_rd8(setup + 8u) != sub ||
            g_rdf32(sh + 5652u) != pillar_life[sub]) return;
        Actor *a = live_oroshi(p->owner);
        if (!a || a->stamp != p->stamp) return;
        float age = g_rdf32(sh + 5656u);
        uint32_t work = g_rd32(a->addr + EN_WORK_OFF);
        if ((work >= 0x10000u && g_rd8(work + 0x14u) == 1u) || age >= pillar_life[sub]) {
            /* Invalid owner and >life skip us. For cancellation or exact expiry
             * let slot 82 do the only stop, including the native attack cancel. */
            *p = (Pillar){0};
            g_wr32(sh, MAIN + RVA_SHELL01_TABLE);
            (void)guest_call4(c, g_rd32(g_rd32(sh) + 82*4), sh, 0u, 0u, 0u);
        } else if (!p->armed && age >= pillar_start[sub]) {
            p->armed = true;
            if (p->rearm) g_wr8(sh + 0x15ed, g_rd8(sh + 0x15ed) | 1u);
            g_wr32(sh + 5672u, post_pillar_main(c, sh, g_rd32(sh + 5580u)));
            (void)guest_call4(c, MAIN + RVA_SHELL_ARM, sh, 0u, 0u, 0u);
        }
        return;
    }
}

void oroshi_boundary_dispatch(Cpu *c,unsigned i){
    static void (*const hooks[])(Cpu*)={
        hook_shell_load,hook_shell_post,hook_em011_emitter,hook_post_efx,
        hook_em011_charge,hook_em011_frost_atk,hook_em011_action_chg,
        hook_psl_post,hook_pillar_update
    };
    hooks[i](c);
}
