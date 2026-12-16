/* WR05-A: Private EMC VM for Abyssal Lagiacrus (0x022E) on CommonLarge.
 *
 * Handles ordinary selection in ai_hook_inner so all four M03
 * natural-query global hooks (0x71164, 0x71190, 0x816F0, 0x81744) are retired
 * with zero new global hooks, while keeping shared 0x82DDC scheduling, exact
 * RNG consumption order (0x496F0 / 0xB88F8), both call stacks (0/1), FF reload
 * (0/0 -> 92 variant 2 -> 0/14), encounter (5/1), 1/47 op 0x6A, and CommonLarge
 * private vtable slots (125 dispatch, 127 variants 7/73->7/72, 133 query).
 *
 * Completely independent from Dire Miralis's dire_script_vm.h. */
#ifndef ABYSSAL_SCRIPT_VM_H
#define ABYSSAL_SCRIPT_VM_H

/* Same integer GU helpers as the ordinary EMC interpreter. Keep the
 * outer Cpu intact, without a complete bridge round trip per token. */
static uint32_t ab_vm_length(uint32_t cursor) {
    return ((uint32_t (*)(uint32_t))(uintptr_t)(MAIN + 0x50ce0u))(cursor);
}
static uint32_t ab_vm_arglen(uint32_t op, uint32_t sub) {
    return ((uint32_t (*)(uint32_t,uint32_t))(uintptr_t)(MAIN + 0x50c64u))(op,sub);
}
static uint32_t ab_vm_skip(uint32_t actor, uint32_t p, uint32_t op, uint32_t mode) {
    typedef uint32_t (*Skip)(uint32_t,uint32_t,uint32_t,uint32_t);
    return ((Skip)(uintptr_t)(MAIN + 0x8e044u))(actor,p,op,mode);
}

static uint32_t ab_vm_scan(uint32_t actor, uint32_t p, uint32_t op, uint32_t mode, uint32_t operand) {
    uint32_t args[] = {actor, p, op, mode, operand};
    uint32_t adv = 0;
    call(0x8e144u, args, 5, NULL, 0, &adv);
    return adv;
}

static uint32_t ab_vm_pred2(uint32_t rva, uint32_t actor, uint32_t p) {
    uint32_t args[] = {actor, p};
    uint32_t adv = 0;
    call(rva, args, 2, NULL, 0, &adv);
    return adv;
}

/* Mirrors GU 0x87068 (op 0x24 -> 0x816F0) and 0x86C34 (op 0x1C -> 0x81744).
 * Retires global hooks 0x816F0 and 0x81744 with exact cursor/branch semantics. */
static uint32_t ab_vm_pred_bool(uint32_t actor, uint32_t p, uint32_t op, bool pred) {
    uint8_t sub = u8(p);
    if (sub == 2u) {
        return ab_vm_skip(actor, p + ab_vm_arglen(op, sub), op, 1u);
    }
    if (sub == 0u && !pred) {
        uint32_t cur = p + ab_vm_arglen(op, sub);
        uint32_t skip = ab_vm_skip(actor, cur, op, 0u);
        uint32_t end_len = ab_vm_length(cur + skip);
        return (uint32_t)(int32_t)(int16_t)(uint16_t)(skip + end_len + 1u);
    }
    return 0u;
}

/* Mirrors GU 0x8E144 mode 4 (op 0x0B -> 0x71164 distance row + 0x71190 zero origin).
 * Retires global hooks 0x71164 and 0x71190 for Abyssal Lagiacrus. */
static uint32_t ab_vm_distance_0b(uint32_t actor, uint32_t rec, uint32_t p) {
    uint8_t sub = u8(p);
    uint32_t sl_len = ab_vm_arglen(0x0bu, sub);
    if (sub >= 1u && sub <= 3u)
        return ab_vm_skip(actor, p + sl_len, 0x0bu, 1u);
    if (sub != 0u) return 0u;

    unsigned row = (u8(rec + 0x1bau) == 2u) ? 1u : 0u;
    const float *dist_row = ab_natural_distance[row];
    unsigned target_idx = u8(p + 1u);
    /* CommonLarge vtable[+0x168] (0x06BEBC) returns rec+0x40; Abyssal origin offset is (0,0,0). */
    float ox = f32(rec + 0x40u), oy = f32(rec + 0x44u), oz = f32(rec + 0x48u);
    uint32_t tbase = rec + 0x1d0u + target_idx * 16u;
    float dx = f32(tbase) - ox, dy = f32(tbase + 4u) - oy, dz = f32(tbase + 8u) - oz;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);

    uint32_t cur = p + sl_len;
    uint32_t skip = ab_vm_skip(actor, cur, 0x0bu, 0u);
    uint32_t sl = cur + skip;
    uint32_t tok_len = ab_vm_length(sl) + 1u;
    uint16_t r4 = (uint16_t)(skip + tok_len);

    if (u8(sl) == 0x0bu) {
        for (unsigned guard = 0; guard < 64u && u8(sl + 1u) == 1u; guard++) {
            unsigned band = u8(sl + 2u);
            float threshold = band < 4u ? dist_row[band] : -1.0f;
            if (!(threshold < dist)) break;
            cur = sl + tok_len;
            uint32_t next_skip = ab_vm_skip(actor, cur, 0x0bu, 0u);
            sl = cur + next_skip;
            tok_len = ab_vm_length(sl) + 1u;
            r4 = (uint16_t)(r4 + next_skip + tok_len);
            if (u8(sl) != 0x0bu) break;
        }
    }
    return (uint32_t)(int32_t)(int16_t)r4;
}

static void ab_vm_check_group12_entry(uint32_t actor) {
    /* Mirrors GU 0x82E44..0x82F40: enter group 12 if not already in group 12
     * and GU 0xB6F0C(actor, 0) == 1. */
    uint8_t group = u8(actor + 0x72fcu);
    uint8_t depth = u8(actor + 0x734cu);
    for (unsigned steps = 0; steps < 16u; steps++) {
        if (group == 12u) return;
        if (group == 1u) {
            if (!depth) break;
            depth--;
            group = u8(actor + 0x7350u + 8u * depth);
        } else if (group == 2u || group == 18u) {
            group = u8(actor + 0x7340u);
        } else if (group == 10u) {
            group = u8(actor + 0x73c0u);
        } else {
            break;
        }
    }
    uint32_t root = read32(actor + 0x72f4u);
    if (!root) return;
    uint32_t g12 = read32(root + 0x30u);
    if (!g12) return;
    uint32_t args[] = {actor, 0u}, active = 0;
    if (call(0xb6f0cu, args, 2, NULL, 0, &active) && active == 1u) {
        *(uint8_t *)(GB + actor + 0x72fcu) = 12u;
        *(uint8_t *)(GB + actor + 0x72fdu) = 0u;
        put32(actor + 0x72f8u, read32(g12));
        *(uint8_t *)(GB + actor + 0x7304u) = 0u;
    }
}

static void ab_vm_restart(uint32_t actor, uint32_t mode) {
    uint32_t args[] = {actor, mode}, ign = 0;
    call(0x8282cu, args, 2, NULL, 0, &ign);
}

/* Use the saved 82DDC trampoline. Calling its patched address would
 * enter shared role 4 recursively. Propagate both native outcomes, including
 * a restored script which is still waiting for its next decision. */
static uint32_t ab_vm_native_decision(Cpu *c, uint32_t actor) {
    c->r[0] = actor;
    original(c, MAIN + 0x82ddcu);
    return c->r[0];
}

static uint32_t abyssal_script_vm_run(Cpu *c, uint32_t actor) {
    uint32_t rec = read32(actor + RECORD);
    if (!rec || !read32(actor + 0x72f8u)) return 0u;

    /* A033 only. A5198 clears +36A before 7F0CC raises a new event.
     * Groups 3..6 in this bank are the empty interrupt, alert, encounter
     * and state change. Transfer the entire decision BEFORE wait, group 12,
     * target refresh or RNG. GU 82F80 snapshots both targets and the call
     * stack, selects via C6E14, then owns action commit OR the FF return.
     * In particular 6/0 -> 1/41 must not inherit an interrupted 1/18 frame.
     * Subsequent ordinary decisions keep our private water predicates. */
    if (u8(rec + 0x36au) && mixed_is_a033()) {
        unsigned group = u8(actor + 0x72fcu);
        if (group >= 3u && group <= 6u)
            return ab_vm_native_decision(c, actor);
    }

    /* Mirrors GU 0x82E04..0x82E24 + 0x53AA84: decrement wait timer (actor+0x7300)
     * by delta_frame (actor+0x1c) and return 0 without advancing EMC. */
    float wait_timer = f32(actor + 0x7300u);
    if (wait_timer > 0.0f) {
        float rem = wait_timer - f32(actor + 0x1cu);
        if (rem < 0.0f) rem = 0.0f;
        memcpy((void *)(GB + actor + 0x7300u), &rem, 4);
        return 0u;
    }

    ab_vm_check_group12_entry(actor);

    /* Mirrors GU 0x83218..0x8322C: refresh target slots 0 and 1 via 0xC46C8. */
    uint32_t ign = 0;
    uint32_t t0[] = {actor, 0u, 0u}, t1[] = {actor, 0u, 1u};
    call(0xc46c8u, t0, 3, NULL, 0, &ign);
    call(0xc46c8u, t1, 3, NULL, 0, &ign);

    /* Mirrors GU 0x8328C: draw initial RNG value once at VM entry. */
    uint32_t rng = 0;
    call(0x496f0u, NULL, 0, NULL, 0, &rng);
    bool rng_synced = false;
    uint8_t var_64 = 0u;
    bool yielded = false;

    for (unsigned iter = 0; iter < 1000u; iter++) {
        uint32_t cursor = read32(actor + 0x72f8u);
        if (!cursor) break;

        /* Mirrors GU 0x8372C..0x8376C: sync initial RNG seed once when +73F4==0. */
        if (!rng_synced) {
            if (u8(actor + 0x73f4u) == 0u) {
                uint32_t bargs[] = {actor, (uint16_t)rng};
                call(0xb88f8u, bargs, 2, NULL, 0, &ign);
                call(0x496f0u, NULL, 0, NULL, 0, &rng);
            }
            rng_synced = true;
        }

        uint8_t op = u8(cursor);
        uint32_t alen = 0u;
        if (op != 0xffu) {
            alen = ab_vm_length(cursor);
            if (alen == 0xffu) {
                if (!(u8(actor + 0xba44u) & 2u)) ab_vm_restart(actor, 1u);
                continue;
            }
        }

        uint32_t p = cursor + 1u;
        put32(actor + 0x72f8u, p);
        uint32_t adv = 0u;

        switch (op) {
        case 0x00u: {
            uint8_t cat = u8(p), act = u8(p + 1u);
            if (cat == 0u && act == 255u) {
                uint32_t a[] = {actor, 0u, 0u};
                call(0x76008u, a, 3, NULL, 0, &ign);
            } else {
                uint32_t a[] = {actor, cat, act, 0u};
                call(0x75574u, a, 4, NULL, 0, &ign);
            }
            put32(actor + 0x72f8u, p + alen);
            yielded = true;
            break;
        }
        case 0x01u: {
            uint32_t a[] = {actor, p, 0u};
            call(0x862ccu, a, 3, NULL, 0, &ign);
            put32(actor + 0x72f8u, p + alen);
            break;
        }
        case 0x02u: {
            if (u8(p) == 0u) {
                adv = ab_vm_scan(actor, p, 2u, 1u, ((uint16_t)rng) % 100u);
                put32(actor + 0x72f8u, p + adv + alen);
                call(0x496f0u, NULL, 0, NULL, 0, &rng);
            } else {
                adv = ab_vm_scan(actor, p, 2u, 0u, 0u);
                put32(actor + 0x72f8u, p + adv + alen);
            }
            break;
        }
        case 0x07u:
            adv = ab_vm_scan(actor, p, 0x07u, 0u, u8(p) == 0u ? u8(actor + 0x1054u) : 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x0au:
            adv = ab_vm_scan(actor, p, 0x0au, 0u, u8(p) == 0u ? u8(rec + 0x2c0u) : 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x0bu:
            adv = ab_vm_distance_0b(actor, rec, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x0cu:
            adv = ab_vm_scan(actor, p, 0x0cu, 0u, u8(p) == 0u ? u8(rec + 0x1bau) : 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x11u:
            adv = ab_vm_pred2(0x86808u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x14u: {
            uint8_t target_slot = u8(p);
            uint32_t ret_cursor = p + 1u;
            uint8_t depth = u8(actor + 0x734cu);
            if (depth >= 12u) depth--;
            *(uint8_t *)(GB + actor + 0x7350u + 8u * depth) = u8(actor + 0x72fcu);
            *(uint8_t *)(GB + actor + 0x7351u + 8u * depth) = u8(actor + 0x72fdu);
            put32(actor + 0x7354u + 8u * depth, ret_cursor);
            uint32_t root = read32(actor + 0x72f4u);
            uint32_t g1 = root ? read32(root + 4u) : 0u;
            if (g1) {
                *(uint8_t *)(GB + actor + 0x72fcu) = 1u;
                *(uint8_t *)(GB + actor + 0x72fdu) = target_slot;
                put32(actor + 0x72f8u, read32(g1 + 4u * target_slot));
                *(uint8_t *)(GB + actor + 0x7304u) = 0u;
                *(uint8_t *)(GB + actor + 0x734cu) = (uint8_t)(depth + 1u);
            } else {
                put32(actor + 0x72f8u, ret_cursor);
            }
            break;
        }
        case 0x16u:
            adv = (u8(p) == 0u) ? ab_vm_scan(actor, p, 0x16u, 5u, u8(p + 1u))
                                : ab_vm_scan(actor, p, 0x16u, 0u, 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x1cu:
            adv = ab_vm_pred_bool(actor, p, 0x1cu, u8(rec + 0x518u) == 1u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x1du:
            adv = ab_vm_pred2(0x86cccu, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x20u: {
            uint8_t target_slot = u8(p);
            uint32_t ret_cursor = p + 1u;
            if (u8(actor + 0x72fcu) == 0u) {
                uint8_t ret_cnt = u8(actor + 0x7307u);
                if (ret_cnt >= 10u) ret_cnt--;
                *(uint8_t *)(GB + actor + 0x7308u + ret_cnt) = u8(actor + 0x72fdu);
                put32(actor + 0x7314u + 4u * ret_cnt, ret_cursor);
                *(uint8_t *)(GB + actor + 0x7307u) = (uint8_t)(ret_cnt + 1u);
                uint32_t root = read32(actor + 0x72f4u);
                uint32_t g0 = root ? read32(root) : 0u;
                if (g0) {
                    *(uint8_t *)(GB + actor + 0x72fcu) = 0u;
                    *(uint8_t *)(GB + actor + 0x72fdu) = target_slot;
                    put32(actor + 0x72f8u, read32(g0 + 4u * target_slot));
                    *(uint8_t *)(GB + actor + 0x7304u) = 0u;
                    if (target_slot == 0u) {
                        uint32_t fn = read32(read32(actor) + 0x308u);
                        if (fn >= MAIN) call(fn - MAIN, &actor, 1, NULL, 0, &ign);
                    }
                }
            } else {
                put32(actor + 0x72f8u, ret_cursor);
            }
            break;
        }
        case 0x22u: {
            uint32_t a[] = {actor, p, (uint16_t)rng};
            call(0x86fa8u, a, 3, NULL, 0, &adv);
            put32(actor + 0x72f8u, p + adv + alen);
            call(0x496f0u, NULL, 0, NULL, 0, &rng);
            break;
        }
        case 0x24u: {
            uint8_t s24 = u8(rec + 0x505u);
            adv = ab_vm_pred_bool(actor, p, 0x24u, s24 == 2u || s24 == 3u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        }
        case 0x2au: {
            if (u8(p) == 0u) {
                uint32_t fn = read32(read32(actor) + 0x9cu), stg = 0u;
                if (fn >= MAIN) call(fn - MAIN, &actor, 1, NULL, 0, &stg);
                adv = ab_vm_scan(actor, p, 0x2au, 0x11u, stg);
            } else {
                adv = ab_vm_scan(actor, p, 0x2au, 0u, 0u);
            }
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        }
        case 0x2bu: {
            uint32_t a[] = {actor, p};
            call(0x873f0u, a, 2, NULL, 0, &ign);
            put32(actor + 0x72f8u, p + alen);
            break;
        }
        case 0x2eu:
            adv = ab_vm_pred2(0x87520u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x30u:
            call(0x82cd4u, &actor, 1, NULL, 0, &ign);
            put32(actor + 0x72f8u, p + alen);
            break;
        case 0x35u:
            adv = ab_vm_pred2(0x87898u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x3fu:
            adv = ab_vm_pred2(0x87bfcu, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x42u:
            adv = ab_vm_pred2(0x87d68u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x43u:
            adv = ab_vm_pred2(0x87e00u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x4bu:
            adv = ab_vm_pred2(0x87f6cu, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x52u: {
            uint32_t ptr = read32(actor + 0x7348u);
            uint32_t val = (u8(p) == 0u && ptr) ? u8(ptr) : 0u;
            adv = ab_vm_scan(actor, p, 0x52u, 0u, val);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        }
        case 0x5du:
            *(uint8_t *)(GB + actor + 0x733fu) = 1u;
            put32(actor + 0x72f8u, p + alen);
            break;
        case 0x61u:
            adv = ab_vm_pred2(0x88ff0u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x64u:
            var_64 = u8(p);
            put32(actor + 0x72f8u, p + alen);
            break;
        case 0x65u:
            adv = ab_vm_scan(actor, p, 0x65u, 0u, u8(p) == 0u ? (uint32_t)var_64 : 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x66u:
            adv = ab_vm_pred2(0x89088u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x69u:
            adv = ab_vm_pred2(0x892a4u, actor, p);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0x6au: {
            uint32_t q = 0u;
            call(0x49938u, NULL, 0, NULL, 0, &q);
            adv = (u8(p) == 0u) ? ab_vm_scan(actor, p, 0x6au, 0x1au, q)
                                : ab_vm_scan(actor, p, 0x6au, 0u, 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        }
        case 0x6eu: {
            uint32_t val = (u8(p) == 0u) ? (uint32_t)(int32_t)(int16_t)u16(actor + 0x73b2u) : 0u;
            adv = ab_vm_scan(actor, p, 0x6eu, 0u, val);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        }
        case 0x6fu: {
            uint32_t val = 0u;
            if (u8(p) == 0u) {
                uint32_t qa[] = {actor, u8(p + 1u)};
                call(0x81ff8u, qa, 2, NULL, 0, &val);
            }
            adv = ab_vm_scan(actor, p, 0x6fu, 0u, val);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        }
        case 0x88u: {
            uint32_t a[] = {actor, 0x10u};
            call(0xc267cu, a, 2, NULL, 0, &ign);
            put32(actor + 0x72f8u, p + alen);
            break;
        }
        case 0x92u:
            adv = ab_vm_scan(actor, p, 0x92u, 0u, u8(p) == 0u ? u8(actor + 0xb5f5u) : 0u);
            put32(actor + 0x72f8u, p + adv + alen);
            break;
        case 0xa0u: {
            uint32_t a[] = {actor, p};
            call(0x8cdc8u, a, 2, NULL, 0, &ign);
            put32(actor + 0x72f8u, p + alen);
            break;
        }
        case 0xa1u: {
            uint32_t a[] = {actor, p, 0u}, skip_adv = 0u;
            call(0x8d0e4u, a, 3, NULL, 0, &skip_adv);
            if (!skip_adv) put32(actor + 0x72f8u, p + alen);
            break;
        }
        case 0xffu: {
            put32(actor + 0xb7c0u, read32(actor + 0xb7c0u) | 0x800u);
            uint8_t grp = u8(actor + 0x72fcu);
            if (grp == 0u) {
                uint8_t ret_cnt = u8(actor + 0x7307u);
                if (ret_cnt > 0u) {
                    ret_cnt--;
                    *(uint8_t *)(GB + actor + 0x7307u) = ret_cnt;
                    *(uint8_t *)(GB + actor + 0x72fdu) = u8(actor + 0x7308u + ret_cnt);
                    put32(actor + 0x72f8u, read32(actor + 0x7314u + 4u * ret_cnt));
                    *(uint8_t *)(GB + actor + 0x7304u) = 0u;
                } else {
                    ab_vm_restart(actor, 0u);
                }
            } else if (grp == 1u) {
                uint8_t depth = u8(actor + 0x734cu);
                if (depth > 0u) {
                    depth--;
                    *(uint8_t *)(GB + actor + 0x734cu) = depth;
                    *(uint8_t *)(GB + actor + 0x72fcu) = u8(actor + 0x7350u + 8u * depth);
                    *(uint8_t *)(GB + actor + 0x72fdu) = u8(actor + 0x7351u + 8u * depth);
                    put32(actor + 0x72f8u, read32(actor + 0x7354u + 8u * depth));
                    *(uint8_t *)(GB + actor + 0x7304u) = 0u;
                } else {
                    ab_vm_restart(actor, 0u);
                }
            } else if (grp == 2u) {
                *(uint8_t *)(GB + actor + 0x72fcu) = u8(actor + 0x7340u);
                *(uint8_t *)(GB + actor + 0x72fdu) = u8(actor + 0x7341u);
                put32(actor + 0x72f8u, read32(actor + 0x7344u));
                *(uint8_t *)(GB + actor + 0x7304u) = 0u;
            } else if (grp == 8u) {
                uint32_t root = read32(actor + 0x72f4u);
                uint32_t g8 = root ? read32(root + 0x20u) : 0u;
                if (u8(actor + 0x72fdu) == 0u &&
                    f32(rec + 0x59cu) <= 0.0f && f32(rec + 0x5a4u) <= 0.0f &&
                    g8 && read32(g8 + 4u)) {
                    *(uint8_t *)(GB + actor + 0x72fdu) = 1u;
                    put32(actor + 0x72f8u, read32(g8 + 4u));
                    *(uint8_t *)(GB + actor + 0x7304u) = 0u;
                } else if (!(u8(actor + 0xba44u) & 2u)) {
                    ab_vm_restart(actor, 1u);
                }
            } else if (grp == 9u) {
                uint32_t st = 0u, fl = 0u;
                call(0x816d0u, &actor, 1, NULL, 0, &st);
                if (st != 1u) {
                    uint32_t fa[] = {actor, 0x20u};
                    call(0xa1fc8u, fa, 2, NULL, 0, &fl);
                }
                if (st == 1u || fl == 1u) call(0x82cd4u, &actor, 1, NULL, 0, &ign);
                if (!(u8(actor + 0xba44u) & 2u)) ab_vm_restart(actor, 1u);
            } else {
                if (!(u8(actor + 0xba44u) & 2u)) ab_vm_restart(actor, 1u);
            }
            break;
        }
        default: {
            /* Unexpected opcode outside Abyssal's 59-segment closure: restore cursor
             * and invoke native 0x82DDC directly via original() (never call(0x82ddc),
             * which would re-enter mhgu-water-runtime's shared_entry_4). */
            put32(actor + 0x72f8u, cursor);
            if (log_line)
                log_line("[AbyssalVM] fallback op=%02x grp=%u slot=%u\n",
                         op, u8(actor + 0x72fcu), u8(actor + 0x72fdu));
            return ab_vm_native_decision(c, actor);
        }
        }

        if (yielded) break;
    }

    if (!yielded) {
        if (!(u8(actor + 0xba44u) & 2u)) ab_vm_restart(actor, 1u);
        uint32_t a[] = {actor, 0u, 0u};
        call(0x76008u, a, 3, NULL, 0, &ign);
    }

    *(uint8_t *)(GB + actor + 0x72f0u) = 0u;
    return 1u;
}

#endif
