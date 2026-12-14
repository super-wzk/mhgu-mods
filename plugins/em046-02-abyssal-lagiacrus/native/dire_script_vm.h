/* WR04: Private 23-opcode EMC VM for Dire Miralis (0x050D) on CommonLarge.
 *
 * Replaces GU 0x82DDC / 0x82F80 interpreter invocation for Dire Miralis so
 * ALL 9 M06 global hooks (49224, 496F0, 50CE0, 82020, 8282C, 82F50, 87F6C,
 * 8E144, B88F8) are retired with zero new global hooks.
 *
 * Covers every opcode present in em013_05_cmdtbl (47 segments, 5040 bytes):
 *   00, 01, 02, 06, 07, 0A, 0B, 0C, 11, 14, 16, 1C, 1D, 20, 2A, 2E,
 *   3F, 43, 4B, 5D, 64, 65, 6F, FF.
 * Reuses existing dire_script_schedule_*, dire_script_root_*, runtime_route_token,
 * dire_engine_owner_script_request, and unhooked generic GU uEnemy helpers. */
#ifndef DIRE_SCRIPT_VM_H
#define DIRE_SCRIPT_VM_H

static bool dire_vm_scan(unsigned actor, unsigned p, unsigned op, unsigned mode,
        unsigned operand, unsigned *advance) {
    unsigned args[] = {actor, p, op, mode, operand};
    return runtime_native(0x8e144, args, 5, advance);
}

static bool dire_vm_pred_helper(unsigned rva, unsigned actor, unsigned p, unsigned *advance) {
    unsigned args[] = {actor, p};
    return runtime_native(rva, args, 2, advance);
}

static bool dire_vm_water_query(unsigned actor, unsigned p, unsigned *advance) {
    *advance = 0;
    if (u8(p) != 0 || u8(p + 2) != 0) {
        unsigned args[] = {actor, p};
        return runtime_native(0x87f6c, args, 2, advance);
    }
    unsigned r = engine.native.record, selected = 0;
    unsigned kind = u8(r + 0x230), group = u8(r + 0x232), index = u8(r + 0x234), flags = u8(p + 3);
    bool ok = true, water = false;
    if (index != 255) {
        if (kind == 1) {
            unsigned args[] = {actor, group, index};
            ok = runtime_native(0xc2eb4, args, 3, &selected);
            water = ok && selected && u8(selected + 0x2505) == 2;
        } else if (kind == 3 && !(flags & 0x40u)) {
            unsigned args[] = {read32(MAIN + 0x1851fe0), index};
            ok = args[0] && runtime_native(0x5ceb4, args, 2, &selected);
            if (ok && selected) {
                unsigned life = read32(selected + 12) & 7u, rec = read32(selected + 0x1428);
                water = (life == 1 || life == 2) && (selected == engine.native.actor ?
                    resident.actor.update.flow.battle.phase.mode == 2 :
                    (rec && u8(rec + 0x1ba) == 2));
            }
        } else if (kind == 2 && !(flags & 0x80u)) {
            unsigned buddy_index = index;
            if (group == 10) buddy_index = (index & 1u) ? 0 : (index & 2u) ? 1 : 255;
            if (buddy_index < 2 && index < 2) {
                unsigned args[] = {actor, group, index};
                ok = runtime_native(0xc2f88, args, 3, &selected);
            }
        }
    }
    if (ok && !water) {
        unsigned len_args[] = {0x4b, u8(p)}, length = 0, skip = 0, end_len = 0;
        ok = runtime_native(0x50c64, len_args, 2, &length);
        unsigned scan[] = {actor, p + length, 0x4b, 0};
        if (ok) ok = runtime_native(0x8e044, scan, 4, &skip);
        unsigned end_arg[] = {p + length + skip};
        if (ok) ok = runtime_native(0x50ce0, end_arg, 1, &end_len);
        if (ok) *advance = (unsigned)(int)(int16_t)(skip + end_len + 1);
    }
    return ok;
}

static bool dire_vm_resolve_idle_255(unsigned actor, unsigned *out_action) {
    unsigned mode = resident.actor.update.flow.battle.phase.mode;
    unsigned r = engine.native.record;
    if (mode == 1) { *out_action = 3; return true; }
    unsigned fatigued = 0;
    if (!runtime_native(0x816d0, &actor, 1, &fatigued)) return false;
    bool has_stamina = (u8(r + 0x1a8) & 0x40u) != 0;
    if (mode == 2) {
        *out_action = (fatigued == 1 && has_stamina) ? 5u : 4u;
        return true;
    }
    if (fatigued == 1 && has_stamina) { *out_action = 2u; return true; }
    *out_action = u8(r + 0x2c0) == 1 ? 1u : 0u;
    return true;
}

static bool dire_vm_submit_action(unsigned actor, unsigned cat, unsigned act) {
    if (cat == 0 && act == 255) {
        unsigned resolved = 0;
        if (!dire_vm_resolve_idle_255(actor, &resolved)) return false;
        act = resolved;
    }
    if (!dire_emc_action(cat, act)) return false;
    if (engine.actor->update.flow.category == 11 || engine.actor->update.flow.category == 14)
        return true;
    if (runtime_death_native || !bootstrap.complete || !u8(actor + 0x7420))
        return true;
    unsigned disposition = DIRE_ADMISSION_REJECTED;
    if (!dire_combat_owner_request(engine.actor, cat, act, 0, &disposition))
        return false;
    return dire_engine_owner_publish(&engine, true);
}

static bool dire_vm_check_group12_entry(unsigned actor) {
    /* Mirrors GU 0x82E44..0x82F44: if not already in group 12 (directly or
     * via call/route parent), check root[12] and GU 0xB6F0C(actor, 0) == 1. */
    unsigned group = u8(actor + 0x72fc);
    unsigned depth = u8(actor + 0x734c);
    for (unsigned steps = 0; steps < 16; steps++) {
        if (group == 12) return true;
        if (group == 1) {
            if (!depth) break;
            depth--;
            group = u8(actor + 0x7350 + 8 * depth);
        } else if (group == 2 || group == 18) {
            group = u8(actor + 0x7340);
        } else if (group == 10) {
            group = u8(actor + 0x73c0);
        } else {
            break;
        }
    }
    unsigned root = read32(actor + 0x72f4);
    if (!root) return true;
    unsigned g12 = read32(root + 0x30);
    if (!g12) return true;
    unsigned args[] = {actor, 0}, active = 0;
    if (!runtime_native(0xb6f0c, args, 2, &active)) return false;
    if (active == 1) {
        *(uint8_t *)(GB + actor + 0x72fc) = 12;
        *(uint8_t *)(GB + actor + 0x72fd) = 0;
        put32(actor + 0x72f8, read32(g12));
        *(uint8_t *)(GB + actor + 0x7304) = 0;
    }
    return true;
}

static bool dire_script_vm_run(DireScriptExecution *h, unsigned *out_result) {
    DireCombatNative *n = h->script->native;
    unsigned actor = n->actor, record = n->record;
    *out_result = 0;
    if (!read32(actor + 0x72f8)) return true;

    /* Mirrors GU 0x82E04..0x82E24 + 0x53AA84: decrement wait timer (actor+0x7300)
     * by delta_frame (actor+0x1c) and return 0 without advancing EMC. */
    float wait_timer = *(const float *)(GB + actor + 0x7300);
    if (wait_timer > 0.0f) {
        float rem = wait_timer - *(const float *)(GB + actor + 0x1c);
        if (rem < 0.0f) rem = 0.0f;
        *(float *)(GB + actor + 0x7300) = rem;
        return dire_script_native_capture(h->script);
    }

    h->callback_failed = false;
    h->active = true;

    bool ok = dire_vm_check_group12_entry(actor);
    /* Mirrors GU 0x83218..0x8322C: refresh target slots 0 and 1 via unhooked 0xC46C8. */
    if (ok) {
        unsigned t0[] = {actor, 0, 0}, t1[] = {actor, 0, 1}, res = 0;
        ok = runtime_native(0xc46c8, t0, 3, &res) &&
             runtime_native(0xc46c8, t1, 3, &res);
    }
    bool handled = false;
    if (ok) ok = dire_script_schedule_begin(&runtime_schedule, actor, &handled);

    uint8_t var_64 = 0;
    bool yielded = false;

    for (unsigned iter = 0; ok && iter < 1000; iter++) {
        unsigned cursor = read32(actor + 0x72f8);
        if (!cursor) break;

        unsigned resume = 0;
        if (!dire_script_schedule_native(&runtime_schedule, actor, &resume, &handled) ||
            !runtime_route_token(actor)) {
            ok = false;
            break;
        }
        runtime_tokens++;

        cursor = read32(actor + 0x72f8);
        if (!cursor) break;

        unsigned op = u8(cursor);
        unsigned alen = 0;
        if (op != 0xff) {
            if (!runtime_native(0x50ce0, &cursor, 1, &alen)) { ok = false; break; }
            if (alen == 0xff) {
                /* Unknown opcode fallback matches GU 0x83D8C restart(1). */
                ok = dire_script_native_restart(h->script, 1, h->ready);
                continue;
            }
        }

        unsigned p = cursor + 1;
        put32(actor + 0x72f8, p);
        unsigned adv = 0;

        switch (op) {
        case 0x00: {
            unsigned cat = u8(p), act = u8(p + 1);
            ok = dire_vm_submit_action(actor, cat, act);
            put32(actor + 0x72f8, p + alen);
            yielded = true;
            break;
        }
        case 0x01: {
            if (u8(p) == 0) {
                DireBattleCommand q = {.api = 0x25a3b14, .a = {u8(p + 1), u8(p + 2), u8(p + 3)}};
                ok = runtime_service(NULL, &q);
            } else {
                unsigned args[] = {actor, p, 0}, res = 0;
                ok = runtime_native(0x862cc, args, 3, &res);
            }
            put32(actor + 0x72f8, p + alen);
            break;
        }
        case 0x02: {
            if (u8(p) == 0) {
                int operand = 0;
                ok = dire_script_schedule_percent(&runtime_schedule, actor, &operand, &handled) &&
                     dire_vm_scan(actor, p, 2, 1, (unsigned)operand, &adv);
                if (ok) {
                    put32(actor + 0x72f8, p + adv + alen);
                    unsigned ignored = 0;
                    ok = dire_script_schedule_redraw(&runtime_schedule, actor, &ignored, &handled);
                }
            } else {
                ok = dire_vm_scan(actor, p, 2, 0, 0, &adv);
                if (ok) put32(actor + 0x72f8, p + adv + alen);
            }
            break;
        }
        case 0x06: {
            /* Unhandled route opcode fallback (normally consumed by runtime_route_token). */
            put32(actor + 0x72f8, p + alen);
            yielded = true;
            break;
        }
        case 0x07: {
            unsigned val = (u8(p) == 0) ? u8(actor + 0x1054) : 0u;
            ok = dire_vm_scan(actor, p, 0x07, 0, val, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x0a: {
            unsigned val = (u8(p) == 0) ? u8(record + 0x2c0) : 0u;
            ok = dire_vm_scan(actor, p, 0x0a, 0, val, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x0b: {
            unsigned mode = (u8(p) == 0) ? 4u : 0u;
            ok = dire_vm_scan(actor, p, 0x0b, mode, 0, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x0c: {
            unsigned val = (u8(p) == 0) ? u8(record + 0x1ba) : 0u;
            ok = dire_vm_scan(actor, p, 0x0c, 0, val, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x11:
            ok = dire_vm_pred_helper(0x86808, actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x14: {
            unsigned target_slot = u8(p);
            unsigned ret_cursor = p + 1;
            unsigned depth = u8(actor + 0x734c);
            if (depth >= 12) depth--;
            *(uint8_t *)(GB + actor + 0x7350 + 8 * depth) = u8(actor + 0x72fc);
            *(uint8_t *)(GB + actor + 0x7351 + 8 * depth) = u8(actor + 0x72fd);
            put32(actor + 0x7354 + 8 * depth, ret_cursor);
            unsigned root = read32(actor + 0x72f4);
            unsigned g1 = root ? read32(root + 4) : 0;
            if (g1) {
                *(uint8_t *)(GB + actor + 0x72fc) = 1;
                *(uint8_t *)(GB + actor + 0x72fd) = (uint8_t)target_slot;
                put32(actor + 0x72f8, read32(g1 + 4 * target_slot));
                *(uint8_t *)(GB + actor + 0x7304) = 0;
                *(uint8_t *)(GB + actor + 0x734c) = (uint8_t)(depth + 1);
            } else {
                put32(actor + 0x72f8, ret_cursor);
            }
            break;
        }
        case 0x16: {
            if (u8(p) == 0) {
                ok = dire_vm_scan(actor, p, 0x16, 5, u8(p + 1), &adv);
            } else {
                ok = dire_vm_scan(actor, p, 0x16, 0, 0, &adv);
            }
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x1c:
            ok = dire_vm_pred_helper(0x86c34, actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x1d:
            ok = dire_vm_pred_helper(0x86ccc, actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x20: {
            unsigned target_slot = u8(p);
            unsigned ret_cursor = p + 1;
            if (u8(actor + 0x72fc) == 0) {
                unsigned ret_cnt = u8(actor + 0x7307);
                if (ret_cnt >= 10) ret_cnt--;
                *(uint8_t *)(GB + actor + 0x7308 + ret_cnt) = u8(actor + 0x72fd);
                put32(actor + 0x7314 + 4 * ret_cnt, ret_cursor);
                *(uint8_t *)(GB + actor + 0x7307) = (uint8_t)(ret_cnt + 1);
                unsigned root = read32(actor + 0x72f4);
                unsigned g0 = root ? read32(root) : 0;
                if (g0) {
                    *(uint8_t *)(GB + actor + 0x72fc) = 0;
                    *(uint8_t *)(GB + actor + 0x72fd) = (uint8_t)target_slot;
                    put32(actor + 0x72f8, read32(g0 + 4 * target_slot));
                    *(uint8_t *)(GB + actor + 0x7304) = 0;
                    if (target_slot == 0) {
                        unsigned fn = read32(read32(actor) + 0x308), res = 0;
                        if (fn >= MAIN) ok = runtime_native(fn - MAIN, &actor, 1, &res);
                    }
                }
            } else {
                put32(actor + 0x72f8, ret_cursor);
            }
            break;
        }
        case 0x2a: {
            if (u8(p) == 0) {
                /* Direct 3U 0x218CF68 stage resolution + GU 0x8E144 mode 0 equality.
                 * Never invokes GU 0x49224 (M06 hook eliminated). */
                DireCombatOwner *owner = h->script->owner->actor;
                DireBattleHost services = {&owner->actions, dire_action_owner_call, dire_action_owner_flags};
                unsigned current_stage = 0;
                float fp = 0;
                ok = dire_battle_call(&services, 0x218cf68, owner->update.flow.battle.slot,
                        0, 0, 0, 0, 0, &current_stage, &fp) &&
                     dire_vm_scan(actor, p, 0x2a, 0, current_stage, &adv);
            } else {
                ok = dire_vm_scan(actor, p, 0x2a, 0, 0, &adv);
            }
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x2e:
            ok = dire_vm_pred_helper(0x87520, actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x3f:
            ok = dire_vm_pred_helper(0x87bfc, actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x43:
            ok = dire_vm_pred_helper(0x87e00, actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x4b:
            ok = dire_vm_water_query(actor, p, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        case 0x5d:
            *(uint8_t *)(GB + actor + 0x733f) = 1;
            put32(actor + 0x72f8, p + alen);
            break;
        case 0x64:
            var_64 = u8(p);
            put32(actor + 0x72f8, p + alen);
            break;
        case 0x65: {
            unsigned val = (u8(p) == 0) ? (unsigned)var_64 : 0u;
            ok = dire_vm_scan(actor, p, 0x65, 0, val, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0x6f: {
            unsigned val = 0;
            if (u8(p) == 0) {
                unsigned qargs[] = {actor, u8(p + 1)};
                ok = runtime_native(0x81ff8, qargs, 2, &val);
            }
            if (ok) ok = dire_vm_scan(actor, p, 0x6f, 0, val, &adv);
            if (ok) put32(actor + 0x72f8, p + adv + alen);
            break;
        }
        case 0xff: {
            put32(actor + 0xb7c0, read32(actor + 0xb7c0) | 0x800u);
            unsigned grp = u8(actor + 0x72fc);
            if (grp == 0) {
                unsigned ret_cnt = u8(actor + 0x7307);
                if (ret_cnt > 0) {
                    ret_cnt--;
                    *(uint8_t *)(GB + actor + 0x7307) = (uint8_t)ret_cnt;
                    *(uint8_t *)(GB + actor + 0x72fd) = u8(actor + 0x7308 + ret_cnt);
                    put32(actor + 0x72f8, read32(actor + 0x7314 + 4 * ret_cnt));
                    *(uint8_t *)(GB + actor + 0x7304) = 0;
                } else {
                    ok = dire_script_native_restart(h->script, 0, h->ready);
                }
            } else if (grp == 1) {
                unsigned depth = u8(actor + 0x734c);
                if (depth > 0) {
                    depth--;
                    *(uint8_t *)(GB + actor + 0x734c) = (uint8_t)depth;
                    *(uint8_t *)(GB + actor + 0x72fc) = u8(actor + 0x7350 + 8 * depth);
                    *(uint8_t *)(GB + actor + 0x72fd) = u8(actor + 0x7351 + 8 * depth);
                    put32(actor + 0x72f8, read32(actor + 0x7354 + 8 * depth));
                    *(uint8_t *)(GB + actor + 0x7304) = 0;
                } else {
                    ok = dire_script_native_restart(h->script, 0, h->ready);
                }
            } else if (grp == 12) {
                /* Source 25C69B4 unconditionally restarts group 12 without GU BA44 bit2 veto. */
                ok = dire_script_native_restart(h->script, 1, h->ready);
            } else {
                ok = dire_script_native_restart(h->script, 1, h->ready);
            }
            break;
        }
        default:
            if (init_log) init_log("[DireVM] unsupported opcode=%02x grp=%u slot=%u\n",
                op, u8(actor + 0x72fc), u8(actor + 0x72fd));
            ok = false;
            break;
        }

        if (yielded) break;
    }

    if (ok && !yielded) {
        /* Mirrors GU 0x8627C..0x862A8: loop exhausted or null cursor -> restart(1) + idle 0/255. */
        ok = dire_script_native_restart(h->script, 1, h->ready) &&
             dire_vm_submit_action(actor, 0, 255);
    }

    if (ok) {
        /* Mirrors GU 0x82F64..0x82F70: clear rethink (0x72F0) and return 1. */
        *(uint8_t *)(GB + actor + 0x72f0) = 0;
        *out_result = 1;
    } else {
        h->callback_failed = true;
    }

    h->active = false;
    return ok && !h->callback_failed && dire_script_native_capture(h->script);
}

#endif
