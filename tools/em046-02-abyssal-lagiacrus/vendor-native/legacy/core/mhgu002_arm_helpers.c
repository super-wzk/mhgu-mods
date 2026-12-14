/* Guest ARMv7 helper C logic for MHGU002Core (compiled to flat blob at 0x034f8000).
 * Implements:
 *   - shen_facility_scope() for the 13 Fortress (11580) facility hooks
 *   - stage_maprec_002() / stage_wholerec_002() for Fortress (m61d) & Tower (m90d) map UI
 *   - stage_name_list_002() / stage_name_quest_002() / stage_name_board_002() for all 002 quest stages
 */
#include <stdint.h>

#define MAIN 0x00200000u

typedef struct ArmHelperHeader {
    uint32_t prior[5];       /* 0: maprec, 1: wholerec, 2: name_list, 3: name_quest, 4: name_board */
    uint32_t qmsg_fortress;  /* questMessage idx for "Fortress" */
    uint32_t qmsg_tower;     /* questMessage idx for "古塔" */
    uint32_t qmsg_ruins;     /* questMessage idx for "Underwater Ruins" */
    uint32_t qmsg_tainted;   /* questMessage idx for "Tainted Sea" */
    uint32_t prior_3a75fc;   /* 36: select_record_002 prior target */
    uint32_t prior_3a7bd8;   /* 40: hunt_all_slot_002 prior target */
    uint32_t has_001;        /* 44: 1 when 001/subsdk1 is loaded, 0 standalone */
    uint8_t  hunted_002[8];  /* 48..55: per-quest hunted flags for 002 rows 180..186 */
    uint32_t prior_1529a8;   /* 56: arc_req_dedup_002 prior target */
    uint32_t prior_0bd7a0;   /* 60: elder_corpse_002 prior target */
} ArmHelperHeader;

__attribute__((section(".header"), aligned(4), used))
volatile ArmHelperHeader g_arm_hdr = {
    { 0, 0, 0, 0, 0 },
    0, 0, 0, 0,
    0, 0, 0,
    { 0, 0, 0, 0, 0, 0, 0, 0 },
    0, 0
};

enum { R0, R1, R2, R3, R4, R5, R12, LR };

static inline uint32_t rd32(uint32_t a) { return *(volatile uint32_t *)a; }
static inline uint16_t rd16(uint32_t a) { return *(volatile uint16_t *)a; }
static inline void     wr16(uint32_t a, uint16_t v) { *(volatile uint16_t *)a = v; }
static inline int8_t   rd_s8(uint32_t a) { return *(volatile int8_t *)a; }
static inline uint8_t  rd8(uint32_t a) { return *(volatile uint8_t *)a; }

static uint32_t arm_quest_id(void) {
    uint32_t q = rd32(MAIN + 0x188ae38u);
    if (q) {
        uint32_t id = rd32(q + 0xd68u);
        if (id) return id;
    }
    q = rd32(MAIN + 0x188ad90u);
    return q ? rd32(q + 0xe0u) : 0u;
}

int shen_facility_scope(void) {
    if (arm_quest_id() != 11580u) return 0;
    uint32_t stage = rd32(MAIN + 0x188ca48u);
    return (stage && rd8(stage + 0x48u) == 1u) ? 1 : 0;
}

/* Exact Fortress (m61d) area map parameters from MG005 port_stages[6] */
static const float   k_fort_k[7] = { 3.5f, 1.3f, 1.2f, 1.3f, 1.2f, 1.4f, 0.67f };
static const int16_t k_fort_x[7] = { -20, 0, -2, -2, 0, -11, 1 };
static const int16_t k_fort_y[7] = { -4, 0, 0, 0, 3, 3, -5 };

static uint32_t s_maprec[7][0x34u / 4u];
static uint32_t s_wholerec[0x44u / 4u];
static uint32_t s_board_entry[3];

void stage_maprec_002(uint32_t *regs) {
    if (arm_quest_id() != 11580u) return;
    uint32_t r4 = regs[R4], src = regs[R0];
    if (!r4 || !src) return;
    uint32_t stage = rd32(r4 + 0x94u);
    uint32_t area  = rd32(r4 + 0x98u);
    if (stage != 1u || area >= 7u) return;
    const uint32_t *sp = (const uint32_t *)src;
    uint32_t *dp = s_maprec[area];
    for (uint32_t i = 0; i < 0x34u / 4u; i++) dp[i] = sp[i];
    *(float *)((uint8_t *)dp + 0x2cu)   = k_fort_k[area];
    *(int16_t *)((uint8_t *)dp + 0x30u) = k_fort_x[area];
    *(int16_t *)((uint8_t *)dp + 0x32u) = k_fort_y[area];
    regs[R0] = (uint32_t)(uintptr_t)dp;
}

void stage_wholerec_002(uint32_t *regs) {
    uint32_t qid = arm_quest_id();
    float wk = 0.0f;
    if (qid == 11580u) wk = 1.0f;
    else if (qid == 11581u) wk = 60000.0f / 43860.0f;
    else return;
    uint32_t r4 = regs[R4], src = regs[R0];
    if (!r4 || !src || rd32(r4 + 0x94u) != 1u) return;
    const uint32_t *sp = (const uint32_t *)src;
    for (uint32_t i = 0; i < 0x44u / 4u; i++) s_wholerec[i] = sp[i];
    *(float *)((uint8_t *)s_wholerec + 0x34u) = wk;
    *(float *)((uint8_t *)s_wholerec + 0x38u) = wk;
    *(float *)((uint8_t *)s_wholerec + 0x3cu) = 0.0f;
    *(float *)((uint8_t *)s_wholerec + 0x40u) = 0.0f;
    regs[R0] = (uint32_t)(uintptr_t)s_wholerec;
}

static uint32_t stage_qmsg_for_quest(uint32_t qid) {
    if (qid == 11580u) return g_arm_hdr.qmsg_fortress;
    if (qid == 11581u) return g_arm_hdr.qmsg_tower;
    if (qid == 11582u || qid == 11586u || qid == 11583u) return g_arm_hdr.qmsg_ruins;
    if (qid == 11503u || qid == 11584u) return g_arm_hdr.qmsg_tainted;
    return 0u;
}

static void stage_name_swap_002(uint32_t *regs, uint32_t rec) {
    if (!rec) return;
    if (rd_s8(rec + 0x10u) != 1) return;
    uint32_t qm = stage_qmsg_for_quest(rd32(rec + 8u));
    if (qm) regs[R0] = qm;
}

void stage_name_list_002(uint32_t *regs) {
    stage_name_swap_002(regs, regs[R5]);
}

void stage_name_quest_002(uint32_t *regs) {
    uint32_t mgr = rd32(MAIN + 0x188ad90u);
    stage_name_swap_002(regs, mgr ? rd32(mgr + 0xa4u) : 0u);
}

void stage_name_board_002(uint32_t *regs) {
    const uint32_t *e = (const uint32_t *)regs[R0];
    if (!e) return;
    uint32_t orig = e[2];
    regs[R0] = orig;
    stage_name_swap_002(regs, regs[R4]);
    if (regs[R0] != orig) {
        s_board_entry[0] = e[0];
        s_board_entry[1] = e[1];
        s_board_entry[2] = regs[R0];
        regs[R0] = (uint32_t)(uintptr_t)s_board_entry;
    } else {
        regs[R0] = (uint32_t)(uintptr_t)e;
    }
}

/* Retail donor dense rows for 002 rows 180..186 (used by 0x264240 HR points lookup at 0x3a77a8) */
static const uint8_t k_donor_002[7] = { 17u, 17u, 38u, 46u, 46u, 117u, 60u };

/* Mid-function hook at 0x3a75fc: prevents uQuest + 0x110 + 8*row (137-entry array) out-of-bounds
 * memory corruption when hunting 002 monsters (rows 180..186) or any >=137 row in standalone mode,
 * records per-quest completion in g_arm_hdr.hunted_002[], and jumps cleanly to 0x3a7790 so HR points
 * and all quest/subquest/hunt-all objective loops still execute natively.
 * regs layout (9 words, 36B + 4B target slot = 40B below orig_sp):
 *   [0]=r0, [1]=r1, [2]=r2, [3]=r3, [4]=r4, [5]=r5, [6]=r7, [7]=r12, [8]=lr */
uint32_t select_record_002(uint32_t *regs) {
    uint32_t row = regs[0];
    uint32_t orig_sp = (uint32_t)(uintptr_t)regs + 40u;
    if (row >= 180u && row < 187u) {
        uint32_t m = row - 180u;
        g_arm_hdr.hunted_002[m] = 1u;
        regs[6] = k_donor_002[m];       /* r7 = valid retail donor row (< 137) for 0x264240 HR points */
        regs[7] = rd32(orig_sp + 0x3cu);/* ip = hunt_kind */
        regs[0] = rd32(orig_sp + 0x88u);/* r0 = suppress_hr_points flag tested at 0x3a7790 */
        return MAIN + 0x3a7790u;
    }
    if (row >= 137u && g_arm_hdr.has_001 == 0u) {
        regs[6] = 0u;
        regs[7] = rd32(orig_sp + 0x3cu);
        regs[0] = rd32(orig_sp + 0x88u);
        return MAIN + 0x3a7790u;
    }
    return g_arm_hdr.prior_3a75fc;
}

static uint16_t arm_standin_swap_002(uint32_t qid, uint16_t slot_em) {
    if (slot_em == 0x0013u) {
        if (qid == 11580u) return 0x0213u;
        if (qid == 11581u) return 0x0313u;
    } else if (slot_em == 0x002eu) {
        if (qid == 11582u || qid == 11503u) return 0x022eu;
    }
    return slot_em;
}

/* Mid-function hook at 0x3a7bd8 (hunt-all 5-slot bitmask check):
 * Sets bit (1 << k) in [r8 + 0xf2] when a boss slot holds a 002 stand-in (e.g. 11503 slot 4: 0x002e -> 0x022e).
 * regs layout (9 words): [0]=r0..[4]=r4(killed_em), [5]=r5(uQuest*), [6]=r8(obj_ptr), [7]=r12, [8]=lr */
uint32_t hunt_all_slot_002(uint32_t *regs) {
    uint32_t qid = arm_quest_id();
    uint16_t killed = (uint16_t)(regs[4] & 0xFFFFu);
    uint32_t q = regs[5];
    uint32_t obj = regs[6];
    if (q >= 0x10000u && obj >= 0x10000u) {
        for (uint32_t k = 0; k < 5u; k++) {
            uint16_t slot_em = rd16(q + 0x12d8u + 16u * k);
            uint8_t  non_tgt = rd8(q + 0x12dau + 16u * k);
            if (slot_em != 0u && non_tgt == 0u && arm_standin_swap_002(qid, slot_em) == killed) {
                wr16(obj + 0xf2u, (uint16_t)(rd16(obj + 0xf2u) | (uint16_t)(1u << k)));
            }
        }
    }
    return g_arm_hdr.prior_3a7bd8;
}

/* Entry hook at 0x1529a8 (sArchiveLoader::requestResource(loader, kind, id, sub, [sp]=owner)):
 * Prevents duplicate active (kind=0x30, id, sub) slot insertion caused by 001 Build_MOD3.2.0's
 * recursive 0x15334c <-> standin_id ping-pong (subsdk1+0x005c98), matching 0x152fcc's exact owner-agnostic
 * lookup key so marathon wave unload at 0x3a4a64 (`0x152fcc(loader, 0x30, id, 0) != 0`) never deadlocks. */
uint32_t arc_req_dedup_002(uint32_t *regs) {
    uint32_t loader = regs[0];
    uint32_t kind   = regs[1];
    uint32_t id     = regs[2];
    uint32_t sub    = regs[3];
    if (kind == 0x30u && loader >= 0x10000u) {
        uint32_t cnt = rd32(loader + 0x40u);
        uint32_t arr = rd32(loader + 0x4cu);
        if (arr >= 0x10000u && cnt <= 512u) {
            for (uint32_t i = 0; i < cnt; i++) {
                uint32_t ent = rd32(arr + 4u * i);
                if (ent >= 0x10000u) {
                    uint32_t res = rd32(ent + 4u);
                    if (res != 0u &&
                        rd32(ent + 0x08u) == 0x30u &&
                        rd32(ent + 0x0cu) == id &&
                        rd32(ent + 0x10u) == sub) {
                        regs[0] = res;
                        return regs[8]; /* return directly to caller lr with existing rArchive*! */
                    }
                }
            }
        }
    }
    return g_arm_hdr.prior_1529a8;
}

/* Mid-function hook at 0x0bd7a0 (`cmp r1, #0x65` inside uEnemy::getCorpseTimerFrames 0x0bd760):
 * Retail GU never placed 9-carve Giant Elder Dragons (`[param + 0x5cb6] == 101 / 0x65`, e.g. Fatalis 0x000d,
 * Crimson/G-Crimson 0x010d, White Fatalis 0x020d, Amatsu 0x003a, Gogmazios 0x0059, Dalamadur 0x005a/0x015a)
 * in an intermediate wave of a multi-wave marathon, so 0x0bd7a0..0x0bd7b4 unconditionally overwrites
 * 0x0491dc's 63-second marathon timer (`s0 = 3780.0f`) with 5 full minutes (`s2 = 18000.0f`), blocking the
 * next wave for 300s. When a marathon (`[sQuest + 0xb8] & 8`) still has unspawned wave bosses waiting to
 * enter, clear r1 (`0 != 0x65`) so 0x0bd760 keeps 0x0491dc's standard 63s marathon timer; solo quests and
 * the final wave monster of a marathon keep vanilla 18000.0f untouched. */
uint32_t elder_corpse_002(uint32_t *regs) {
    if (regs[1] == 0x65u) {
        uint32_t q = rd32(MAIN + 0x188ad90u);
        if (q >= 0x10000u && (rd32(q + 0xb8u) & 0x8u) != 0u) {
            for (uint32_t k = 0; k < 5u; k++) {
                uint16_t slot_em = rd16(q + 0x1324u + 36u * k);
                uint8_t  slot_fl = rd8(q + 0x1516u + 12u * k);
                int8_t   slot_st = rd_s8(q + 0x1515u + 12u * k);
                uint32_t uid     = rd32(q + 0x12d4u + 16u * k);
                if (slot_em != 0u && (slot_fl & 3u) != 0u && slot_st == 0 && uid == 0xFFFFFFFFu) {
                    regs[1] = 0u;
                    break;
                }
            }
        }
    }
    return g_arm_hdr.prior_0bd7a0;
}
