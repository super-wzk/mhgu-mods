/* MHGU002Core: NRO veneer arena, Shen+Yama 87 hooks, 8 dynamic yama_shared thunks,
 * GU limit patches (items=4096, reg=224, board=255), dynamic 11503 Lucent/Molten bridge,
 * and post-DT_INIT REG_TABLES dynamic copy+extend. */
#include "mhgu002_core.h"
#ifdef MHGU_GUEST_NRO
#include "../nro_port/build/mhgu002_guest_helpers.h"
#else
#include "mhgu002_arm_blob.h"
#endif

/* First 256 KiB of arena (0x034b8000..0x034f8000): exact mod-0x40000 residue veneer slots.
 * Second 256 KiB of arena (0x034f8000..0x03538000): dynamic thunks, REG_TABLES, TXTA/BUI guest buffers. */
#ifdef MHGU_GUEST_NRO
extern uint8_t mhgu_guest_arena[];
#define VENEER_REGION_BASE ((uint32_t)(uintptr_t)mhgu_guest_arena)
#define VENEER_REGION_SIZE 0x40000u
#define DATA_REGION_BASE (VENEER_REGION_BASE + 0x40000u)
#define DATA_REGION_END (VENEER_REGION_BASE + 0x80000u)
#else
enum {
    VENEER_REGION_BASE = MG006_ARENA_VA,
    VENEER_REGION_SIZE = 0x40000u,
    DATA_REGION_BASE   = MG006_ARENA_VA + 0x40000u,
    DATA_REGION_END    = MG006_ARENA_VA + MG006_ARENA_SIZE,
};
#endif

#ifdef MHGU_GUEST_NRO
static uint32_t s_arena_cursor;
#else
static uint32_t s_arena_cursor = DATA_REGION_BASE;
#endif

void arena_reset(void) {
    s_arena_cursor = DATA_REGION_BASE;
}

uint32_t arena_alloc(uint32_t size, uint32_t align) {
    if (align < 4u) align = 4u;
    uint32_t p = (s_arena_cursor + align - 1u) & ~(align - 1u);
    if (p + size > DATA_REGION_END) {
        if (g_rt.log) g_rt.log("[MHGU002Core] FATAL: NRO data arena exhausted (req=%u)\n", size);
        return 0;
    }
    memset(g_ptr(p), 0, size);
    s_arena_cursor = p + size;
    return p;
}

static void mark_interpreted(uint32_t main_rva) {
#ifdef MHGU_GUEST_NRO
    mhgu_guest_mark_interpreted(main_rva);
    return;
#endif
    if (!g_rt.dispatch_function_at || !g_rt.dispatch_interpret) return;
    uint32_t next = 0;
    uint32_t fn = g_rt.dispatch_function_at(MAIN + main_rva, &next);
    if (fn && next > fn) g_rt.dispatch_interpret(fn, next);
}

/* Read the live executed word at MAIN+rva, respecting 0.21.1/0.21.7 mods_code_word(pc, &w)
 * which requires *w initialized to the memory word (checks *w == m->mem before replacing with m->run)! */
static uint32_t read_live_code_word(uint32_t main_rva) {
    uint32_t w = g_rd32(MAIN + main_rva);
    if (g_rt.mods_code_word)
        g_rt.mods_code_word(MAIN + main_rva, &w);
    return w;
}

/* Decode an existing ADD pc, pc, #(k<<18) + LDR pc, [pc, #-4]; .word target OR B target */
static uint32_t decode_prior_branch_target(uint32_t main_rva, uint32_t word) {
    uint32_t pc = MAIN + main_rva + 8u;
    /* ADD pc, pc, #imm12 (any ARMv7 rotate encoding, e.g. 0xE28FF7xx or 0xE28FF5xx): */
    if ((word & 0xFFFFF000u) == 0xE28FF000u) {
        uint32_t rot = ((word >> 8) & 0xFu) * 2u;
        uint32_t imm = word & 0xFFu;
        uint32_t off = rot ? ((imm >> rot) | (imm << (32u - rot))) : imm;
        uint32_t veneer = pc + off;
        uint32_t vw0 = 0, vw1 = 0;
        if (g_rd32_safe(veneer, &vw0) && vw0 == 0xE51FF004u && g_rd32_safe(veneer + 4u, &vw1))
            return vw1;
        return veneer;
    }
    /* B rel24: 0xEAxxxxxx */
    if ((word & 0xFF000000u) == 0xEA000000u) {
        int32_t imm = (int32_t)((word & 0x00FFFFFFu) << 8) >> 6;
        return (uint32_t)((int32_t)pc + imm);
    }
    /* LDR pc, [pc, #-4]; .word target (Forge hook prologue) */
    if (word == 0xE51FF004u) {
        uint32_t tgt = 0;
        if (g_rd32_safe(MAIN + main_rva + 4u, &tgt) && tgt >= MAIN)
            return tgt;
    }
    return 0;
}

/* Write a veneer at the exact residue-congruent slot in VENEER_REGION and patch MAIN+rva.
 * For linked (BL) call sites, emits the exact 4-word LR-preserving veneer:
 *   ldr lr, [pc, #0]; ldr pc, [pc, #0]; .word MAIN+rva+4; .word target_va
 * so the callee's bx lr returns cleanly to MAIN+rva+4! */
static uint32_t install_veneer_at(uint32_t main_rva, uint32_t target_va, bool linked) {
    uint32_t site_va = MAIN + main_rva;
    uint32_t pc_after = site_va + 8u;
    uint32_t residue = pc_after & 0x3FFFFu;
    /* Find exact congruent address inside [VENEER_REGION_BASE .. VENEER_REGION_BASE + 0x40000) */
    uint32_t base_res = VENEER_REGION_BASE & 0x3FFFFu;
    uint32_t veneer_va = VENEER_REGION_BASE + ((residue - base_res) & 0x3FFFFu);
    uint32_t need = linked ? 16u : 8u;
    if (veneer_va + need > VENEER_REGION_BASE + VENEER_REGION_SIZE) {
        return 0;
    }
    uint32_t dist = veneer_va - pc_after;
    if ((dist & 0x3FFFFu) != 0 || (dist >> 18) > 0xFFu) return 0;
    if (linked) {
        g_wr32(veneer_va + 0u,  0xE59FE000u); /* ldr lr, [pc, #0] */
        g_wr32(veneer_va + 4u,  0xE59FF000u); /* ldr pc, [pc, #0] */
        g_wr32(veneer_va + 8u,  site_va + 4u);
        g_wr32(veneer_va + 12u, target_va);
    } else {
        g_wr32(veneer_va + 0u, 0xE51FF004u); /* ldr pc, [pc, #-4] */
        g_wr32(veneer_va + 4u, target_va);
    }
#ifdef MHGU_GUEST_NRO
    /* Register the real call path with Forge, including interpreted mid-sites.
     * Keep the legacy single-word veneer: its helpers resume at site+4. */
    uint32_t second = g_rd32(site_va + 4u);
    if (main_rva == 0x1f90u || main_rva == 0x1f9cu || main_rva == 0xdb70dcu) {
        uint32_t jump[2] = {0xe51ff004u, veneer_va};
        /* Four-byte functions: use forge_patch_create so +4 (the next function)
         * is never registered as a hook body, then restore +4 immediately. */
        g_wr32(site_va, 0xE28FF700u | (dist >> 18));
        ForgePatch patch = forge_patch_create((void *)(uintptr_t)site_va, jump, 8u, true);
        if (!patch.enabled) return 0;
    } else {
        void *original = NULL;
        ForgeHook hook = forge_hook_create((void *)(uintptr_t)site_va,
                                           (void *)(uintptr_t)veneer_va, &original);
        if (!hook.trampoline) return 0;
    }
    g_wr32(site_va + 4u, second);
#endif
    g_wr32(site_va, 0xE28FF700u | (dist >> 18));
    mark_interpreted(main_rva);
#ifdef MHGU_GUEST_NRO
    mhgu_guest_note_veneer();
#endif
    return veneer_va;
}

/* Detect live 001/subsdk1 in guest address space by Switch NSO MOD0 header (after sdk >= 0x02d40000, < HLE_BASE 0x03000000)! */
static void detect_subsdk1(void) {
    g_subsdk1_base = 0;
    g_subsdk1_end = 0;
    for (uint32_t va = 0x02d40000u; va < 0x02ff0000u; va += 0x1000u) {
        uint32_t w0 = 0, mod_off = 0, magic = 0;
        if (!g_rd32_safe(va, &w0) || !g_rd32_safe(va + 4u, &mod_off)) continue;
        if (mod_off < 8u || mod_off >= 0x1000u || (mod_off & 3u) != 0) continue;
        if (!g_rd32_safe(va + mod_off, &magic) || magic != 0x30444F4Du) continue; /* "MOD0" */
        /* Found genuine Switch NSO (subsdk1)! Measure end up to HLE_BASE (0x03000000). */
        g_subsdk1_base = va;
        uint32_t end = 0x03000000u;
        /* Trim trailing zero pages from end down to last non-zero 4 KiB page */
        while (end > va + 0x10000u) {
            uint32_t probe = 0;
            bool nonzero = false;
            for (uint32_t off = 0; off < 0x1000u; off += 64u) {
                if (g_rd32_safe(end - 0x1000u + off, &probe) && probe != 0) { nonzero = true; break; }
            }
            if (nonzero) break;
            end -= 0x1000u;
        }
        g_subsdk1_end = end;
        break;
    }
    if (g_rt.log) {
        if (g_subsdk1_base)
            g_rt.log("[MHGU002Core] detected 001/subsdk1 live at %08x..%08x\n", g_subsdk1_base, g_subsdk1_end);
        else
            g_rt.log("[MHGU002Core] standalone mode (no 001/subsdk1 detected)\n");
    }
}

/* Dynamically bridge quest 11503 (Ragnarok) into 001/subsdk1 in RAM by exact signature (zero fixed offsets!) */
static void patch_001_subsdk1_for_11503(void) {
    if (!g_subsdk1_base || g_subsdk1_end <= g_subsdk1_base) return;
    int guest_patched = 0, scope_nops = 0, extra_patched = 0, guest_gates = 0;

    /* 1. Find Lucent (em=0x0225, standin=0x0025) & Molten (em=0x0220, standin=0x0020) in port_monsters[]
     *    and append quest 11503 to their guest_quests[12] array (+148 from em_id, i.e. +152 from struct start). */
    for (uint32_t va = g_subsdk1_base + 0x100000u; va + 200u <= g_subsdk1_end; va += 4u) {
        uint32_t w0 = g_rd32(va);
        uint16_t em = (uint16_t)(w0 & 0xFFFFu);
        uint16_t reg = (uint16_t)(w0 >> 16);
        if ((em == 0x0225u || em == 0x0220u) && reg >= 137u && reg < 224u) {
            uint32_t w1 = g_rd32(va + 4u);
            uint16_t standin = (uint16_t)(w1 >> 16);
            uint16_t want_standin = (em == 0x0225u) ? 0x0025u : 0x0020u;
            uint32_t sentinel = g_rd32(va + 116u); /* -1u in port_monster struct */
            if (standin == want_standin && sentinel == 0xFFFFFFFFu) {
                uint32_t gq_va = va + 148u; /* +152 from entry start (name_ptr is at va-4) */
                bool found = false;
                for (uint32_t k = 0; k < 12u; k++) {
                    uint32_t q = g_rd32(gq_va + 4u * k);
                    if (q == 11503u) { found = true; break; }
                    if (q == 0u) {
                        g_wr32(gq_va + 4u * k, 11503u);
                        found = true;
                        guest_patched++;
                        break;
                    }
                }
                if (g_rt.log)
                    g_rt.log("[MHGU002Core] 11503 bridge: 001 em=%04x at %08x guest_quests updated=%d\n", em, va, found);
            }
        }
    }

    /* 2. Dynamically relax Lucent's hardcoded quest-11376 (0x2c70) & stage-0x11 scope checks in 001/subsdk1 .text
     *    so Lucent's stealth/poison AI runs cleanly on 11503 Tainted Sea (m63d), regardless of 001 rebuild offsets! */
    uint32_t text_end = g_subsdk1_base + 0x140000u;
    if (text_end > g_subsdk1_end) text_end = g_subsdk1_end;
    for (uint32_t va = g_subsdk1_base; va + 0x40u <= text_end; va += 4u) {
        uint32_t w = g_rd32(va);
        /* Pattern A: movw rX, #0x2c70 (11376) -> 0xE302_xC70 ; followed by cmp + (bne or popne) */
        if ((w & 0xFFFF0FFFu) == 0xE3020C70u) {
            uint32_t w1 = g_rd32(va + 4u);
            uint32_t w2 = g_rd32(va + 8u);
            if ((w1 & 0xFFF00FF0u) == 0xE1500000u &&
                ((w2 & 0xFF000000u) == 0x1A000000u || (w2 & 0xFFFF0000u) == 0x18BD0000u)) {
                g_wr32(va + 8u, 0xE320F000u); /* NOP */
                scope_nops++;
                /* Also check for stage == 0x11 check within next 0x38 bytes */
                for (uint32_t s = va + 12u; s <= va + 0x40u; s += 4u) {
                    uint32_t sw = g_rd32(s);
                    if ((sw & 0xFFF0FFFFu) == 0xE3500011u) {
                        uint32_t sb = g_rd32(s + 4u);
                        if ((sb & 0xFF000000u) == 0x1A000000u || sb == 0x18BD8C70u || sb == 0x13A00000u) {
                            g_wr32(s + 4u, 0xE320F000u); /* NOP */
                            scope_nops++;
                        }
                        break;
                    }
                }
            }
        }
        /* Pattern B: Lucent spike ground raycast mask movw r1, #0xffff (0xe30f1fff) followed by
         *            str r1, [sp, #0x80] (older 001) or str r1, [sp, #imm<=0x90]; mov r1, rX; bl raycast (MOD 3.2.0: [sp, #0x6c]).
         *            Mask bit 0 (0xFFFF) fails against f001/11503 collision; clearing bit 0 (0xFFFE) restores poison spikes. */
        if (w == 0xE30F1FFFu) {
            uint32_t w1 = g_rd32(va + 4u);
            uint32_t w2 = g_rd32(va + 8u);
            uint32_t w3 = g_rd32(va + 12u);
            bool match_b = (w1 == 0xE58D1080u) ||
                ((w1 & 0xFFFFF000u) == 0xE58D1000u && (w1 & 0xFFFu) <= 0x90u &&
                 (w2 & 0xFFFFFFF0u) == 0xE1A01000u && (w3 & 0xFF000000u) == 0xEB000000u);
            if (match_b) {
                g_wr32(va, 0xE30F1FFEu);
                extra_patched++;
            }
        }
        /* Pattern C: Lucent multi-boss slot cap cmp r3, #1 (0xe3530001) + ldrls r3, [r1, #0x14] (0x95913014) [+ cmpls r3, #1] */
        if (w == 0xE3530001u && g_rd32(va + 4u) == 0x95913014u) {
            g_wr32(va, 0xE353001Fu);
            extra_patched++;
            if (g_rd32(va + 8u) == 0x93530001u) {
                g_wr32(va + 8u, 0x9353001Fu);
                extra_patched++;
            }
        }
        /* Pattern D: cmp r5, #1 (0xe3550001) + bhi + ldr r5, [r6, #0x14] (0xe5965014) */
        if (w == 0xE3550001u && (g_rd32(va + 4u) & 0xFF000000u) == 0x8A000000u && g_rd32(va + 8u) == 0xE5965014u) {
            g_wr32(va, 0xE355001Fu);
            extra_patched++;
        }
        /* Pattern E: 001 standin_swap (0x291a830) early-returns when own_quests (0x291d280) == -1,
         *            skipping the guest_quests loop for 11503 (Lucent 0x0225 / Molten 0x0220).
         *            Signature: cmp r0,#0 (e3500000); bmi (4axxxxxx); mov r6,r0 (e1a06000); ldr r0,[pc,#..]; uxth r9,r8 (e6ff9078) */
        if (w == 0xE3500000u &&
            (g_rd32(va + 4u) & 0xFF000000u) == 0x4A000000u &&
            g_rd32(va + 8u) == 0xE1A06000u &&
            g_rd32(va + 16u) == 0xE6FF9078u) {
            g_wr32(va + 4u, 0xE320F000u); /* NOP bmi -> fall into loop with r6=-1 so guest_quests runs! */
            guest_gates++;
        }
        /* Pattern F: 001 UI/icon/name guest_quests gate (0x292024c) skips guest_quests when r6 < 0.
         *            Signature: cmp r6,#0 (e3560000); bmi (4axxxxxx); ldrh r0,[r8] (e1d800b0); cmp r0,#0; beq; cmp r0,r4 */
        if (w == 0xE3560000u &&
            (g_rd32(va + 4u) & 0xFF000000u) == 0x4A000000u &&
            g_rd32(va + 8u) == 0xE1D800B0u &&
            g_rd32(va + 12u) == 0xE3500000u &&
            (g_rd32(va + 16u) & 0xFF000000u) == 0x0A000000u &&
            g_rd32(va + 20u) == 0xE1500004u) {
            g_wr32(va + 4u, 0xE320F000u); /* NOP bmi -> check guest_quests even when own_quests == -1 */
            guest_gates++;
        }
        /* Pattern G: 001 Lucent scope helper (subsdk1+0xefa8c, 8 stealth/poison-spike callers) checks
         *            stage == 0x11 via sub r0,r0,#0x11; clz r0,r0; lsr r8,r0,#5 after verifying
         *            vtable==Nargacuga && sub_id==2. On 11503 (stage 1) this returns 0 and disables stealth/spikes. */
        if (w == 0xE2400011u &&
            g_rd32(va + 4u) == 0xE16F0F10u &&
            g_rd32(va + 8u) == 0xE1A082A0u) {
            g_wr32(va + 8u, 0xE3A08001u); /* mov r8, #1 (only reached after vtable==Nargacuga && sub_id==2!) */
            scope_nops++;
        }
        /* Pattern H: 001 V4-3.2.0 non-inlined Lucent m_scope helper (subsdk1+0xe49c8, called by
         *            lc_spike_update & lc_emit). After verifying vtable==Nargacuga && sub_id==2 && stage!=0,
         *            it checks stage==0x11 before movw #11601 (0x2d51) and returns 0 via movne r0,#0 after
         *            movw #11376 (0x2c70). Without relaxing both, Lucent has invisibility but zero poison spikes on 11503. */
        if ((w & 0xFFF0FFFFu) == 0xE3500011u &&
            (g_rd32(va + 4u) & 0xFF000000u) == 0x1A000000u &&
            (g_rd32(va + 8u) & 0xFFFF0FFFu) == 0xE3020D51u) {
            g_wr32(va + 4u, 0xE320F000u); /* NOP stage!=17 branch */
            scope_nops++;
        }
        if ((w & 0xFFFF0FFFu) == 0xE3020C70u &&
            (g_rd32(va + 4u) & 0xFFF00FF0u) == 0xE1500000u &&
            g_rd32(va + 8u) == 0x13A00000u &&
            g_rd32(va + 12u) == 0xE12FFF1Eu) {
            g_wr32(va + 8u, 0xE320F000u); /* NOP movne r0, #0 */
            scope_nops++;
        }
    }
    if (g_rt.log)
        g_rt.log("[MHGU002Core] 11503 bridge: guest_patched=%d scope_nops=%d extra=%d guest_gates=%d\n",
                 guest_patched, scope_nops, extra_patched, guest_gates);
}

/* Encode ARM movw rD, #imm16 keeping Rd from original instruction */
static uint32_t patch_movw_imm(uint32_t orig_w, uint16_t imm) {
    return (orig_w & 0xFFF0F000u) | (((uint32_t)(imm >> 12) & 0xFu) << 16) | (imm & 0xFFFu);
}

/* Apply GU engine capacity patches directly to main (safe both with 001 and standalone!) */
static void patch_gu_engine_limits(void) {
    /* 1. 27 ITEM_BOUND_SITES: raise movw immediate to 4095 / 4096 (12-bit save cap) */
    uint32_t ib_ok = 0;
    for (uint32_t i = 0; i < MG006_ITEM_BOUND_COUNT; i++) {
        uint32_t rva = k_item_bound_sites[i];
        uint32_t w = read_live_code_word(rva);
        if ((w & 0x0FF00000u) == 0x03000000u) { /* movw rD, #imm */
            uint16_t cur = (uint16_t)(((w >> 4) & 0xF000u) | (w & 0xFFFu));
            /* Original GU values: 0xbad (2989 = N-2), 0xbae (2990 = N-1), 0xbaf (2991 = N).
             * Preserve exact relative offset (cur - base) relative to MG006_ITEM_CAP (4096):
             * 0x383f.. sites hold count (4096), 0x6f../0x70../0x72.. hold max_id (4095) or max_id-1 (4094). */
            uint16_t want = (rva >= 0x383F00u && rva <= 0x384000u) ? 4096u : 4095u;
            if (cur < want) {
                g_wr32(MAIN + rva, patch_movw_imm(w, want));
                mark_interpreted(rva);
                ib_ok++;
            }
        }
    }

    /* 2. Quest board/load limits (BOARD_QUEST_MAX=255, QUEST_LOAD_MAX=1024) — idempotent if 001 already applied */
    static const struct { uint32_t rva; uint32_t expect_gu; uint32_t patched; } q_limits[] = {
        { 0x3B7D58u, 0xE3A01D36u, 0xE3A01A01u }, /* mov r1, #4096 (1024*4) */
        { 0x3B7D64u, 0xE3A01D36u, 0xE3A01A01u },
        { 0x3B7E70u, 0xE3500E36u, 0xE3500B01u }, /* cmp r0, #1024 */
        { 0x3B7F84u, 0xE3500E36u, 0xE3500B01u },
        { 0x3B6300u, 0xE3550E36u, 0xE3550B01u },
        { 0x3B65F0u, 0xE3500E36u, 0xE3500B01u },
        { 0x3B659Cu, 0xE351001Au, 0xE351001Fu }, /* 1024/32 - 1 = 31 */
        { 0x3BA988u, 0xE3011BD8u, 0xE30417B8u }, /* 18 * 255 * 4 = 18360 = 0x47B8 */
        { 0x3BA994u, 0xE3011BD8u, 0xE30417B8u },
        { 0x3BC9C8u, 0xA3A00F63u, 0xA3A00FFFu }, /* movge r0, #255*4 = 0x3FC */
        { 0x3BB3CCu, 0xE3A02F63u, 0xE3A02FFFu },
        { 0x3BB4E4u, 0xE3A02F63u, 0xE3A02FFFu },
        { 0x3BB5C4u, 0xE3A03F63u, 0xE3A03FFFu },
        { 0x3BB788u, 0xE3A03F63u, 0xE3A03FFFu },
        { 0x3BB848u, 0xE3A02F63u, 0xE3A02FFFu },
        { 0x3BB3E0u, 0xE3510062u, 0xE35100FEu }, /* cmp r1, #254 */
        { 0x3BB4FCu, 0xE3520062u, 0xE35200FEu },
        { 0x3BB5DCu, 0xE3520062u, 0xE35200FEu },
        { 0x3BB7A0u, 0xE3520062u, 0xE35200FEu },
        { 0x3BB860u, 0xE3520062u, 0xE35200FEu },
    };
    uint32_t ql_ok = 0;
    for (uint32_t i = 0; i < sizeof(q_limits) / sizeof(q_limits[0]); i++) {
        uint32_t w = read_live_code_word(q_limits[i].rva);
        if (w == q_limits[i].expect_gu) {
            g_wr32(MAIN + q_limits[i].rva, q_limits[i].patched);
            mark_interpreted(q_limits[i].rva);
            ql_ok++;
        }
    }
    if (g_rt.log)
        g_rt.log("[MHGU002Core] GU limits patched: item_bounds=%u quest_limits=%u\n", ib_ok, ql_ok);
}

void mhgu002_on_mods_patched(void) {
    if (g_mods_patched) return;
    g_mods_patched = true;
    detect_subsdk1();
    patch_gu_engine_limits();
    patch_001_subsdk1_for_11503();
}

/* Emit a small ARM thunk in the arena that runs the displaced instruction of MAIN+rva then jumps to MAIN+rva+4,
 * OR returns the prior 001 hook target if 001 already hooked MAIN+rva! */
static uint32_t make_prior_callable(uint32_t main_rva) {
    uint32_t w = read_live_code_word(main_rva);
    uint32_t prior = decode_prior_branch_target(main_rva, w);
    if (prior) return prior;
    /* At 0x3a75fc, peer Forge mid-function hooks (e.g. mhgu-sdk.nro hook_inside) overwrite 8 bytes
     * (0x3a75fc + 0x3a7600: `ldr ip, [sp, #0x3c]; mov r7, r0`), so emit both words and jump to 0x3a7604! */
    if (main_rva == 0x3a75fcu) {
        uint32_t w1 = read_live_code_word(main_rva + 4u);
        uint32_t stub = arena_alloc(16u, 4u);
        g_wr32(stub + 0u,  w);
        g_wr32(stub + 4u,  w1);
        g_wr32(stub + 8u,  0xE51FF004u);
        g_wr32(stub + 12u, MAIN + main_rva + 8u);
        return stub;
    }
    /* Vanilla main word: build a 3-word continuation stub: <displaced_word>; ldr pc, [pc, #-4]; .word MAIN+rva+4 */
    uint32_t stub = arena_alloc(12u, 4u);
    g_wr32(stub + 0u, w);
    g_wr32(stub + 4u, 0xE51FF004u);
    g_wr32(stub + 8u, MAIN + main_rva + 4u);
    return stub;
}

/* Emit the exact 8 dynamic yama_shared ARM thunks into the NRO arena (replaces old 002/subsdk1 thunks
 * AND dynamically chains to live 001 OR vanilla main!). */
static void install_yama_shared_thunks(void) {
    /* 1. Shared lifecycle sites (0x43d68, 0x4201c, 0x43c7c):
     *    First resolve each site's live prior target (001 hook or vanilla continuation) and write it into
     *    Shen NRO's 3 shared_lifecycle literal slots (0x03216a70, 0x03216aac, 0x03216ae8)! */
    uint32_t prior_43d68 = make_prior_callable(0x43d68u);
    uint32_t prior_4201c = make_prior_callable(0x4201cu);
    uint32_t prior_43c7c = make_prior_callable(0x43c7cu);
    g_wr32(MG006_NRO_BASE + 0x16a70u, prior_43d68);
    g_wr32(MG006_NRO_BASE + 0x16aacu, prior_4201c);
    g_wr32(MG006_NRO_BASE + 0x16ae8u, prior_43c7c);

    /* Exact composed lifecycle thunks (identical ARM code to V4-SHEN build.json yama_shared, self-contained in NRO!): */
    static const uint32_t t_43d68[14] = {
        0xe92d4010u, 0xe1a04000u, 0xe59fc020u, 0xe12fff3cu,
        0xe92d500fu, 0xed2d0b10u, 0xe1a00004u, 0xe59fc010u,
        0xe12fff3cu, 0xecbd0b10u, 0xe8bd500fu, 0xe8bd8010u,
        0x03216a44u, 0x033bb2a8u,
    };
    uint32_t va_43d68 = arena_alloc(sizeof(t_43d68), 4u);
    memcpy(g_ptr(va_43d68), t_43d68, sizeof(t_43d68));
    install_veneer_at(0x43d68u, va_43d68, false);

    static const uint32_t t_4201c[19] = {
        0xe92d500fu, 0xed2d0b10u, 0xe59fc030u, 0xe12fff3cu,
        0xecbd0b10u, 0xe8bd500fu, 0xe92d4010u, 0xe59fc020u,
        0xe12fff3cu, 0xe92d500fu, 0xed2d0b10u, 0xe59fc014u,
        0xe12fff3cu, 0xecbd0b10u, 0xe8bd500fu, 0xe8bd8010u,
        0x033bae30u, 0x03216a74u, 0x033bd458u,
    };
    uint32_t va_4201c = arena_alloc(sizeof(t_4201c), 4u);
    memcpy(g_ptr(va_4201c), t_4201c, sizeof(t_4201c));
    install_veneer_at(0x4201cu, va_4201c, false);

    uint32_t t_43c7c[19];
    memcpy(t_43c7c, t_4201c, sizeof(t_4201c));
    t_43c7c[17] = 0x03216ab0u;
    uint32_t va_43c7c = arena_alloc(sizeof(t_43c7c), 4u);
    memcpy(g_ptr(va_43c7c), t_43c7c, sizeof(t_43c7c));
    install_veneer_at(0x43c7cu, va_43c7c, false);

    /* 2. The other 5 yama_shared sites (0xa6d3b4, 0xa956d8, 0xae228, 0x2e846c, 0x71078):
     *    Quest-gated (11580 / 11581) dispatch to Shen/Yama NRO, falling through to live prior (001 or vanilla!). */
    static const uint32_t t_a6d3b4[26] = {
        0xe59fc050u, 0xe59cc000u, 0xe35c0000u, 0x159cc0e0u,
        0xe24ccc2du, 0xe35c003cu, 0x0a000003u, 0xe35c003du,
        0x0a000002u, 0xe92d4ff0u, 0xe59ff02cu, 0xe59ff030u,
        0xe92d500fu, 0xed2d0b10u, 0xe59fc020u, 0xe12fff3cu,
        0xe3500000u, 0xecbd0b10u, 0xe8bd500fu, 0x112fff1eu,
        0xe92d4ff0u, 0xe59ff000u, 0x01a8ad90u, 0x00c6d3b8u,
        0x033bac28u, 0x03216b14u,
    };
    uint32_t prior_a6d3b4 = decode_prior_branch_target(0xa6d3b4u, read_live_code_word(0xa6d3b4u));
    uint32_t va_a6d3b4 = arena_alloc(sizeof(t_a6d3b4), 4u);
    memcpy(g_ptr(va_a6d3b4), t_a6d3b4, sizeof(t_a6d3b4));
    if (prior_a6d3b4) { g_wr32(va_a6d3b4 + 9 * 4u, 0xE320F000u); g_wr32(va_a6d3b4 + 23 * 4u, prior_a6d3b4); }
    install_veneer_at(0xa6d3b4u, va_a6d3b4, false);

    static const uint32_t t_a956d8[26] = {
        0xe59fc050u, 0xe59cc000u, 0xe35c0000u, 0x159cc0e0u,
        0xe24ccc2du, 0xe35c003cu, 0x0a000003u, 0xe35c003du,
        0x0a000002u, 0xe5d03046u, 0xe59ff02cu, 0xe59ff030u,
        0xe92d500fu, 0xed2d0b10u, 0xe59fc020u, 0xe12fff3cu,
        0xe3500002u, 0xecbd0b10u, 0xe8bd500fu, 0x012fff1eu,
        0xe5d03046u, 0xe59ff000u, 0x01a8ad90u, 0x00c956dcu,
        0x033ba740u, 0x03216aecu,
    };
    uint32_t prior_a956d8 = decode_prior_branch_target(0xa956d8u, read_live_code_word(0xa956d8u));
    uint32_t va_a956d8 = arena_alloc(sizeof(t_a956d8), 4u);
    memcpy(g_ptr(va_a956d8), t_a956d8, sizeof(t_a956d8));
    if (prior_a956d8) { g_wr32(va_a956d8 + 9 * 4u, 0xE320F000u); g_wr32(va_a956d8 + 23 * 4u, prior_a956d8); }
    install_veneer_at(0xa956d8u, va_a956d8, false);

    static const uint32_t t_ae228[27] = {
        0xe59fc054u, 0xe59cc000u, 0xe35c0000u, 0x159cc0e0u,
        0xe24ccc2du, 0xe35c003cu, 0x0a000002u, 0xe35c003du,
        0x0a000001u, 0xe59ff034u, 0xe59ff034u, 0xe92d4010u,
        0xe1a04000u, 0xe59fc024u, 0xe12fff3cu, 0xe92d500fu,
        0xed2d0b10u, 0xe1a00004u, 0xe59fc018u, 0xe12fff3cu,
        0xecbd0b10u, 0xe8bd500fu, 0xe8bd8010u, 0x01a8ad90u,
        0x002a8138u, 0x0321ad7cu, 0x03410a00u,
    };
    uint32_t prior_ae228 = decode_prior_branch_target(0xae228u, read_live_code_word(0xae228u));
    uint32_t va_ae228 = arena_alloc(sizeof(t_ae228), 4u);
    memcpy(g_ptr(va_ae228), t_ae228, sizeof(t_ae228));
    if (prior_ae228) g_wr32(va_ae228 + 24 * 4u, prior_ae228);
    install_veneer_at(0xae228u, va_ae228, true); /* BL site: preserve LR = MAIN+0xae22c! */

    static const uint32_t t_2e846c[31] = {
        0xe59fc060u, 0xe59cc000u, 0xe35c0000u, 0x159cc0e0u,
        0xe24ccc2du, 0xe35c003cu, 0x0a000003u, 0xe35c003du,
        0x0a000002u, 0xe92d4df0u, 0xe59ff03cu, 0xe59ff040u,
        0xe92d4030u, 0xe1a04000u, 0xe59fc030u, 0xe12fff3cu,
        0xe1a00004u, 0xeb000005u, 0xe1a05000u, 0xe1a00004u,
        0xe59fc020u, 0xe12fff3cu, 0xe1a00005u, 0xe8bd8030u,
        0xe92d4df0u, 0xe59ff000u, 0x01a8ad90u, 0x004e8470u,
        0x03411670u, 0x0321c3ccu, 0x03412128u,
    };
    uint32_t prior_2e846c = decode_prior_branch_target(0x2e846cu, read_live_code_word(0x2e846cu));
    uint32_t va_2e846c = arena_alloc(sizeof(t_2e846c), 4u);
    memcpy(g_ptr(va_2e846c), t_2e846c, sizeof(t_2e846c));
    if (prior_2e846c) { g_wr32(va_2e846c + 9 * 4u, 0xE320F000u); g_wr32(va_2e846c + 27 * 4u, prior_2e846c); }
    install_veneer_at(0x2e846cu, va_2e846c, false);

    /* Exact 7-word V4 null-guard + Yama status_parameter_view (0x71078) */
    static const uint32_t t_71078[7] = {
        0xe3500601u, 0x25901000u, 0x23510801u, 0x33a00000u,
        0x312fff1eu, 0xe51ff004u, 0x033b2904u,
    };
    uint32_t va_71078 = arena_alloc(sizeof(t_71078), 4u);
    memcpy(g_ptr(va_71078), t_71078, sizeof(t_71078));
    install_veneer_at(0x71078u, va_71078, false);
#ifndef MHGU_GUEST_NRO
    mhgu002_install_deferred_09d6f8();
#endif
}

static bool g_09d6f8_installed;

void mhgu002_install_deferred_09d6f8(void) {
    if (g_09d6f8_installed) return;
    g_09d6f8_installed = true;

    /* Quest-11581-gated Yama threat_contact (0x09d6f8):
     * Yama's wrapper (0x033b1f04) allocates a 0x40 outer frame and overwrites pushed LR
     * at [sp+0x24] with 0x033b1f34, which caused Shen Gaoren's part-damage epilogue hook
     * at 0x09d89c (checking [sp+0x24] == MAIN+site+4) to reject 100% of leg/part hits!
     * Gate 0x09d6f8 strictly to quest 11581 so Shen (11580) & all other quests keep the
     * exact native stack frame and accumulate leg redness / part flinches normally.
     * In MHGU_GUEST_NRO mode, this is installed on forge_onUpdate() tick #5 so peer Forge
     * plugins (000_damage_numbers.nro & 00_mhgu_dps_meter.nro) validate and hook 0x09d6f8
     * first, and we chain cleanly onto their hook target via decode_prior_branch_target(). */
    static const uint32_t t_09d6f8[26] = {
        0xe92d000cu, 0xe59f204cu, 0xe5922000u, 0xe3520000u,
        0x0a000003u, 0xe3003d68u, 0xe7922003u, 0xe3520000u,
        0x1a000004u, 0xe59f2030u, 0xe5922000u, 0xe3520000u,
        0x0a000005u, 0xe59220e0u, 0xe3023d3du, 0xe1520003u,
        0x1a000001u, 0xe8bd000cu, 0xe59ff010u, 0xe8bd000cu,
        0xe92d4bf0u, 0xe59ff008u, 0x01a8ae38u, 0x01a8ad90u,
        0x033b1f04u, 0x0029d6fcu,
    };
    uint32_t w_09d6f8 = read_live_code_word(0x09d6f8u);
    uint32_t prior_09d6f8 = decode_prior_branch_target(0x09d6f8u, w_09d6f8);
    uint32_t va_09d6f8 = arena_alloc(sizeof(t_09d6f8), 4u);
    memcpy(g_ptr(va_09d6f8), t_09d6f8, sizeof(t_09d6f8));
    if (prior_09d6f8) {
        g_wr32(va_09d6f8 + 20 * 4u, 0xE320F000u); /* NOP */
        g_wr32(va_09d6f8 + 25 * 4u, prior_09d6f8);
    } else {
        g_wr32(va_09d6f8 + 20 * 4u, w_09d6f8); /* exact live displaced prologue word */
    }
    install_veneer_at(0x09d6f8u, va_09d6f8, false);
    if (g_rt.log)
        g_rt.log("[MHGU002Core] deferred 0x09d6f8 installed (prior=%08x)\n", prior_09d6f8);
}

/* Load the compiled ARMv7 helper blob at MG006_HELPER_VA (0x034f8000) and install all 20 hooks:
 *   - 2 Yama quest-11581 gates (0x6a0d28 courier cat, 0x500bb4 breakable uKowareObj)
 *   - 13 Shen Fortress facility_isolation hooks (cannons, ballistae, dragonator, camera, flags)
 *   - 5 Stage UI hooks (Fortress/Tower maprec/wholerec + 002 quest board stage names, chaining cleanly to 001/vanilla!) */
static uint32_t install_arm_helper_hooks(void) {
#ifndef MHGU_GUEST_NRO
    uint32_t va = arena_alloc(MG006_HELPER_SIZE, 16u);
    if (va != MG006_HELPER_VA) {
        if (g_rt.log) g_rt.log("[MHGU002Core] FATAL: ARM helper VA mismatch %08x != %08x\n", va, MG006_HELPER_VA);
        return 0;
    }
    memcpy(g_ptr(va), k_arm_helper_blob, MG006_HELPER_SIZE);
#endif
    uint32_t ok = 0;
    for (uint32_t i = 0; i < MG006_ARM_HELPER_HOOK_COUNT; i++) {
        const ArmHelperHook *h = &k_arm_helper_hooks[i];
        if (h->prior_slot >= 0) {
            uint32_t prior = make_prior_callable(h->rva);
            g_wr32(MG006_HELPER_HDR_VA + MG006_HDR_PRIOR_OFF(h->prior_slot), prior);
        }
        if (install_veneer_at(h->rva, h->target_va, false))
            ok++;
    }
    return ok;
}

static bool is_yama_shared_rva(uint32_t rva) {
    if (rva == 0x0009d6f8u) return true;
    for (uint32_t i = 0; i < 8u; i++)
        if (k_yama_shared[i].rva == rva) return true;
    return false;
}

void mhgu002_on_shen_nro_loaded(void) {
    if (g_nro_loaded) return;
    g_nro_loaded = true;
    arena_reset();

    /* Ensure the interpreter recognizes our arena as executable guest ARM code */
    if (g_rt.interp_add_range)
        g_rt.interp_add_range(MG006_ARENA_VA, MG006_ARENA_VA + MG006_ARENA_SIZE);

    /* 0. FIRST allocation in arena: ARMv7 helper blob at exact MG006_HELPER_VA (0x034f8000)! */
    uint32_t helpers_ok = install_arm_helper_hooks();
    g_wr32(MG006_HELPER_HDR_VA + MG006_HDR_HAS_001, g_subsdk1_base ? 1u : 0u);

    /* 1. Install all 85 pure Shen + Yama NRO veneers (skipping the 8 shared sites handled cleanly right after) */
    uint32_t installed = 0;
    for (uint32_t i = 0; i < MG006_NRO_SITE_COUNT; i++) {
        if (is_yama_shared_rva(k_nro_sites[i].rva)) continue;
        if (install_veneer_at(k_nro_sites[i].rva, k_nro_sites[i].target, k_nro_sites[i].linked != 0))
            installed++;
    }
    /* 2. Install the 8 dynamic yama_shared composed thunks (chaining cleanly to 001 OR vanilla!) */
    install_yama_shared_thunks();

    if (g_rt.log)
        g_rt.log("[MHGU002Core] Shen+Yama NRO hooks installed: %u direct veneers + 9 shared thunks + %u ARM helpers\n",
                 installed, helpers_ok);

    /* 3. Load 002 data pack (7 .bin files + core_extras.bin) and install all fnhook_set guest handlers! */
    if (mhgu002_load_data_pack())
        mhgu002_install_guest_hooks();
}

/* Post-DT_INIT dynamic REG_TABLES extension:
 * Copies live entries 0..cur_count-1 (whether from 001/subsdk1 OR vanilla main),
 * writes our 7 monsters at fixed reg_idx 180..186, appends (em_id, 180..186) to reg_pairs,
 * and redirects MAIN+0x1839618 (reg_files) + all 14 LIT_PATCHES! */
void mhgu002_extend_reg_tables_once(void) {
    if (g_reg_extended || !g_nro_loaded) return;

    /* Determine current reg_pairs count from 0x50b94 (`cmp r3, #N`, 0xE35300xx) */
    uint32_t w_cnt = read_live_code_word(0x50b94u);
    uint32_t cur_cnt = w_cnt & 0xFFu;
    if (cur_cnt < 137u || cur_cnt > 180u) cur_cnt = 137u;

    /* Read live table addresses from LIT_PATCHES (works whether 001 patched them or vanilla!) */
    uint32_t live_tbl[6] = {0};
    for (uint32_t i = 0; i < MG006_REG_LIT_COUNT; i++) {
        uint8_t tid = k_reg_lit_patches[i].tbl_id;
        if (!live_tbl[tid]) {
            int32_t rel = (int32_t)g_rd32(MAIN + k_reg_lit_patches[i].lit_rva);
            live_tbl[tid] = (uint32_t)((int32_t)(MAIN + k_reg_lit_patches[i].pc_rva + 8u) + rel);
        }
    }
    uint32_t live_reg_files = g_rd32(MAIN + 0x1839618u);
    if (!live_reg_files) live_reg_files = MAIN + 0x1732a68u;
    /* Wait for DT_INIT (e.g. 001 subsdk1) to populate live_reg_files[cur_cnt - 1] before committing! */
    uint32_t tail_man = 0;
    if (!g_rd32_safe(live_reg_files + 4u * (cur_cnt - 1u), &tail_man) || tail_man == 0u)
        return;

    g_reg_extended = true;

    /* Allocate full 256-slot (u8 dense row range 0..255) extended tables inside NRO data arena
     * so peer custom species (e.g. mhgu-sdk rows 224..254) never index past new_cro into new_files! */
    const uint32_t reg_alloc = 256u;
    uint32_t empty_cro = g_empty_str_va ? g_empty_str_va : arena_alloc(4u, 4u);
    if (!g_empty_str_va) g_empty_str_va = empty_cro;
    uint32_t new_pairs = arena_alloc((reg_alloc + 1u) * 8u, 8u);
    uint32_t new_dti   = arena_alloc(reg_alloc * 4u, 4u);
    uint32_t new_cro   = arena_alloc(reg_alloc * 4u, 4u);
    uint32_t new_files = arena_alloc(reg_alloc * 4u, 4u);
    uint32_t new_flags = arena_alloc(reg_alloc * 4u, 4u);
    uint32_t new_icon  = arena_alloc(reg_alloc * 4u, 4u);
    uint32_t new_u16   = arena_alloc((reg_alloc + 2u) * 2u, 4u);
    if (!new_pairs || !new_u16 || !empty_cro) return;

    /* Copy live 0..cur_cnt-1 entries verbatim (preserves ALL vanilla + ALL 001 monsters, even after colleague updates!) */
    memcpy(g_ptr(new_pairs), g_ptr(live_tbl[0]), cur_cnt * 8u);
    memcpy(g_ptr(new_dti),   g_ptr(live_tbl[1]), cur_cnt * 4u);
    memcpy(g_ptr(new_cro),   g_ptr(live_tbl[2]), cur_cnt * 4u);
    memcpy(g_ptr(new_files), g_ptr(live_reg_files), cur_cnt * 4u);
    memcpy(g_ptr(new_flags), g_ptr(live_tbl[3]), cur_cnt * 4u);
    memcpy(g_ptr(new_icon),  g_ptr(live_tbl[4]), cur_cnt * 4u);
    memcpy(g_ptr(new_u16),   g_ptr(live_tbl[5]), (cur_cnt + 1u) * 2u);

    /* Restore custom Elder Dragon in-quest/HUD/guild-card icons (cells 225..231 & 244 in mhgu_002/micon_*.tex,
     * all strictly inside 7x7 512x512/1024x1024 atlas, 0 overlap with 001 196..224 or Frontier 249!) */
    static const struct { uint32_t em_id; uint32_t cell; } k_elder_icons[8] = {
        { 0x000du, 225u }, /* Fatalis (黑龙) */
        { 0x010du, 226u }, /* Crimson Fatalis (红黑龙) */
        { 0x020du, 227u }, /* White Fatalis (祖龙) */
        { 0x0032u, 228u }, /* Alatreon (煌黑龙) */
        { 0x0059u, 229u }, /* Gogmazios (巨戟龙) */
        { 0x060du, 230u }, /* G-Crimson Fatalis (红焰龙) */
        { 0x005au, 231u }, /* Dalamadur (蛇王龙) */
        { 0x015au, 244u }, /* Shah Dalamadur (蛇帝龙) */
    };
    for (uint32_t i = 0; i < cur_cnt; i++) {
        uint32_t em  = g_rd32(new_pairs + 8u * i + 0u);
        uint32_t row = g_rd32(new_pairs + 8u * i + 4u);
        if (row >= reg_alloc) continue;
        for (uint32_t e = 0; e < 8u; e++) {
            if (em == k_elder_icons[e].em_id) {
                g_wr32(new_icon + 4u * row, k_elder_icons[e].cell);
                break;
            }
        }
    }

    /* Sanitize any NULL / unmapped (< MAIN) CRO pointer in 0..cur_cnt-1 to valid guest "" */
    for (uint32_t i = 0; i < cur_cnt; i++) {
        if (g_rd32(new_cro + 4u * i) < MAIN)
            g_wr32(new_cro + 4u * i, empty_cro);
    }

    /* Fill gap cur_cnt..255 safely: use empty "" for CRO (never "roEm001.cro"!) so no-CRO custom rows
     * fast-exit sCroManager::load (0x3cd008) & sCroManager::unload cleanly during marathon waves. */
    uint32_t def_dti  = g_rd32(live_tbl[1]);
    uint32_t def_file = g_rd32(live_reg_files);
    bool dynamic_files = (live_reg_files != MAIN + 0x1732a68u);
    for (uint32_t i = cur_cnt; i < reg_alloc; i++) {
        g_wr32(new_dti + 4u * i, def_dti);
        g_wr32(new_cro + 4u * i, empty_cro);
        uint32_t peer_file = 0;
        if (dynamic_files && i < MG006_REG_CAP && g_rd32_safe(live_reg_files + 4u * i, &peer_file) && peer_file != 0u)
            g_wr32(new_files + 4u * i, peer_file);
        else
            g_wr32(new_files + 4u * i, def_file);
    }

    /* Populate our 7 monsters at fixed reg_idx 180..186 and append (em_id, reg_idx) to reg_pairs */
    uint32_t pair_out = cur_cnt;
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        uint32_t reg = k_monsters[m].reg_idx;
        uint32_t don = k_monsters[m].donor_idx;
        uint32_t man_va = arena_alloc(51u * 4u, 4u);
        uint32_t don_man = g_rd32(live_reg_files + 4u * don);
        if (don_man) memcpy(g_ptr(man_va), g_ptr(don_man), 51u * 4u);

        g_wr32(new_dti + 4u * reg,   g_rd32(live_tbl[1] + 4u * don));
        g_wr32(new_cro + 4u * reg,   g_rd32(live_tbl[2] + 4u * don));
        g_wr32(new_files + 4u * reg, man_va);
        g_wr32(new_flags + 4u * reg, g_rd32(live_tbl[3] + 4u * don));
        g_wr32(new_icon + 4u * reg,  k_monsters[m].icon_cell);
        g_wr16(new_u16 + 2u * (reg + 1u), g_rd16(live_tbl[5] + 2u * (don + 1u)));

        g_wr32(new_pairs + 8u * pair_out + 0u, k_monsters[m].em_id);
        g_wr32(new_pairs + 8u * pair_out + 4u, reg);
        pair_out++;
    }
    /* Sentinel pair */
    g_wr32(new_pairs + 8u * pair_out + 0u, 0xFFFFFFFFu);
    g_wr32(new_pairs + 8u * pair_out + 4u, 0xFFFFFFFFu);

    /* Apply per-monster FILE section manifest overrides (e.g. Shen Gaoren 102400..!) */
    mhgu002_apply_file_manifests(new_files);

    /* Redirect GOT 0x1839618 (reg_files) and all 14 LIT_PATCHES + em_index loop bounds */
    g_wr32(MAIN + 0x1839618u, new_files);
    uint32_t new_tbl[6] = { new_pairs, new_dti, new_cro, new_flags, new_icon, new_u16 };
    for (uint32_t i = 0; i < MG006_REG_LIT_COUNT; i++) {
        uint32_t pc = MAIN + k_reg_lit_patches[i].pc_rva + 8u;
        uint32_t rel = new_tbl[k_reg_lit_patches[i].tbl_id] - pc;
        g_wr32(MAIN + k_reg_lit_patches[i].lit_rva, rel);
        mark_interpreted(k_reg_lit_patches[i].pc_rva);
    }
    g_wr32(MAIN + 0x50b94u, (w_cnt & ~0xFFu) | pair_out);
    uint32_t w_cnt2 = read_live_code_word(0x50c10u);
    g_wr32(MAIN + 0x50c10u, (w_cnt2 & ~0xFFu) | pair_out);
    mark_interpreted(0x50b94u);
    mark_interpreted(0x50c10u);

    if (g_rt.log)
        g_rt.log("[MHGU002Core] REG_TABLES extended dynamically: live=%u -> pairs=%u (002 at 180..186)\n",
                 cur_cnt, pair_out);
}
