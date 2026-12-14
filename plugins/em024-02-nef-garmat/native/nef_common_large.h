#ifndef NEF_COMMON_LARGE_H
#define NEF_COMMON_LARGE_H

/* CommonLarge outer action dispatcher for Nef-Garmat (em024_02, species 0x0218).
 * Calls ONLY universal GU uEnemy functions; ZERO Kushala (0xDF****) calls or +0xCAC0 reads.
 * Returns 1 when an action completes and Rust should invoke ctx.resume_into_next_action,
 * or 0 while the action continues (or when GU 0xA134C / 0x76144 / 0xAF598 owns completion). */

static uint8_t nef_accepts_action_impl(uint8_t group, uint8_t slot) {
    switch (group) {
    case 0u: return (slot <= 3u) ? 1u : 0u;
    case 1u: return (slot == 1u || slot == 2u || slot == 6u || slot == 8u ||
                     slot == 15u || slot == 16u || slot == 17u || slot == 19u ||
                     slot == 20u || slot == 27u || slot == 29u) ? 1u : 0u;
    case 2u: return (slot == 0u || slot == 1u || slot == 2u || slot == 3u ||
                     slot == 9u || slot == 27u || slot == 28u) ? 1u : 0u;
    case 3u: return (slot == 0u || slot == 1u || slot == 4u || slot == 16u ||
                     slot == 19u || slot == 40u) ? 1u : 0u;
    case 4u: return (slot == 0u || slot == 6u || slot == 17u || slot == 18u || slot == 19u) ? 1u : 0u;
    case 7u: return 1u;
    case 12u: return (slot == 0u) ? 1u : 0u;
    case 13u: return (slot == 0u) ? 1u : 0u;
    default: return 0u;
    }
}

uint8_t nef_accepts_action(uint8_t group, uint8_t slot) {
    return nef_accepts_action_impl(group, slot);
}

static void nef_arm_roar_and_wave(Cpu *c, uint32_t actor) {
    uint32_t armed = guest_call4(c, RVA_ATTACK_EX, actor, 0u, 28u, 0u);
    if (armed == 1u && !g_nef.roar_wave_emitted) {
        if (g_nef.roar_fx_handle) stop_roar_wave_if_active(c);
        uint32_t h = emit_nef_roar_wave(c, actor);
        if (h >= 0x10000u) {
            g_nef.roar_fx_handle = h;
            g_nef.roar_fx_ttl = 22.5f;
            g_nef.roar_wave_emitted = true;
        }
    }
}

static uint8_t nef_dispatch_group10(Cpu *c, uint32_t actor, uint8_t slot) {
    switch (slot) {
    case 7u: {
        uint32_t sub = guest_call4(c, 0x09e994u, actor, 0u, 0u, 0u);
        if (sub == 0u) guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb580u, 0u, 0u);
        else if (sub <= 5u) guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb3f0u, 0u, 0u);
        return 0u;
    }
    case 8u:   guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb400u, 3u, 0u); return 0u;
    case 20u: {
        uint32_t sub = guest_call4(c, 0x09e994u, actor, 0u, 0u, 0u);
        if (sub == 3u || sub == 4u) guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb500u, 0u, 0u);
        return 0u;
    }
    case 21u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb730u, 1u, 0u); return 0u;
    case 27u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb500u, 0u, 0u); return 0u;
    case 29u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb470u, 0u, 0u); return 0u;
    case 30u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb440u, 0u, 0u); return 0u;
    case 31u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb420u, 0u, 0u); return 0u;
    case 32u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb540u, 0u, 0u); return 0u;
    case 37u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb670u, 1u, 0u); return 0u;
    case 42u:
    case 43u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb430u, 0u, 0u); return 0u;
    case 68u:
    case 69u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb560u, 0u, 0u); return 0u;
    case 82u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb410u, 0u, 0u); return 0u;
    case 83u:  guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb730u, 1u, 0u); return 0u;
    case 106u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb5b0u, 0u, 0u); return 0u;
    case 108u:
    case 109u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb780u, 1u, 0u); return 0u;
    case 114u: {
        uint32_t sub = guest_call4(c, 0x09e994u, actor, 0u, 0u, 0u);
        if (sub == 0u) guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb580u, 0u, 0u);
        else if (sub == 2u) guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb520u, 0u, 0u);
        return 0u;
    }
    case 148u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb3f0u, 0u, 0u); return 0u;
    case 150u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb730u, 1u, 0u); return 0u;
    case 155u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb450u, 0u, 0u); return 0u;
    case 157u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb6b0u, 1u, 0u); return 0u;
    case 161u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb630u, 0u, 0u); return 0u;
    case 167u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb7d0u, 1u, 0u); return 0u;
    case 169u:
    case 171u:
    case 173u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb488u, 1u, 0u); return 0u;
    case 180u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb410u, 0u, 0u); return 0u;
    case 181u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb730u, 1u, 0u); return 0u;
    case 187u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb5d8u, 0u, 0u); return 0u;
    case 188u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb460u, 0u, 0u); return 0u;
    case 189u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb4b8u, 1u, 0u); return 0u;
    case 190u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb4d0u, 1u, 0u); return 0u;
    case 197u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb4a0u, 1u, 0u); return 0u;
    case 210u: guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb600u, 0u, 0u); return 0u;
    default:   guest_call4(c, 0x076144u, actor, 0u, 0u, 0u); return 0u;
    }
}

static uint8_t nef_dispatch_group11(Cpu *c, uint32_t actor, uint8_t slot) {
    if (slot == 0u) {
        guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb4e8u, 0u, 0u);
    } else if (slot == 1u) {
        guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb6f0u, 1u, 0u);
    } else {
        guest_call4(c, 0x0a134cu, actor, MAIN + 0x17bb4e8u, 0u, 0u);
    }
    return 0u;
}

static uint8_t nef_dispatch_landing(Cpu *c, uint32_t actor, uint32_t rec) {
    uint8_t step = read8(rec + 0x1a1u);
    if (step == 0u) {
        if (read8(rec + 0x1bau) == 0u) {
            return 1u; /* Already grounded */
        }
        write8(rec + 0x1a1u, 1u);
        guest_call_motion(c, RVA_SET_MOTION, actor, NEF_BASIC_M11, 4.0f, 66.0f);
        return 0u;
    }
    if (step == 1u) {
        if (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) {
            write8(rec + 0x1a1u, 2u);
            guest_call_motion(c, RVA_SET_MOTION, actor, NEF_BASIC_M17, 4.0f, 0.0f);
        }
        return 0u;
    }
    if (step == 2u) {
        if (readf32(actor + 0x500u) >= 70.0f) {
            write8(rec + 0x1a1u, 3u);
            guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
        }
        return 0u;
    }
    if (readf32(actor + 0x500u) >= 146.0f || guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) {
        guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
        return 1u;
    }
    return 0u;
}

static uint8_t nef_dispatch_outer(Cpu *c, uint32_t actor, uint32_t rec, uint8_t cat, uint8_t act) {
    uint8_t step = read8(rec + 0x1a1u);
    if (step == 255u) return 0u;

    /* Group 10: universal reactions (GU owns endAction). */
    if (cat == 10u) return nef_dispatch_group10(c, actor, act);
    /* Group 11: universal death (GU owns endAction). */
    if (cat == 11u) return nef_dispatch_group11(c, actor, act);
    /* Group 17: universal mount/ride (GU owns endAction). */
    if (cat == 17u) { guest_call4(c, 0x0af598u, actor, 0u, 0u, 0u); return 0u; }

    /* Group 0: idle/standby (0xAFFAC) - 0/2 and 0/3 are airborne hover idle (0x102, targetMode=3). */
    if (cat == 0u) {
        if (step == 0u) {
            write8(rec + 0x1a1u, 1u);
            set_nef_motion_speed(c, actor, 1.0f);
            bool air_idle = (act == 2u || act == 3u);
            guest_call4(c, RVA_SET_TARGET_MODE, actor, air_idle ? 3u : 0u, 0u, 0u);
            uint32_t mot = air_idle ? 0x102u : (act == 1u ? 2u : 1u);
            float blend = (act == 0u) ? 12.0f : 4.0f;
            guest_call_motion(c, 0x0affacu, actor, mot, blend, 0.0f);
            return 0u;
        }
        return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
    }

    /* Group 1: discovery, roar, threats, sleep/idle */
    if (cat == 1u) {
        if (act == 15u || act == 16u || act == 17u || act == 20u || act == 27u) {
            if (step == 0u) {
                if (act != 27u) guest_call4(c, 0x07fcbcu, actor, 0u, 0u, 0u);
                write8(rec + 0x1a1u, 1u);
                set_nef_motion_speed(c, actor, 1.0f);
                guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                uint32_t cur = guest_call4(c, 0x0b0a00u, actor, 0u, 0u, 0u);
                float blend = (cur == 2u) ? 10.0f : 4.0f;
                float start = (cur == 2u) ? 30.0f : 0.0f;
                g_nef.roar_wave_emitted = false;
                guest_call_motion(c, RVA_SET_MOTION, actor, NEF_MOT_ENRAGE_ROAR, blend, start);
                return 0u;
            }
            if (act != 27u && readf32(actor + 0x500u) <= 60.0f) {
                guest_call4(c, RVA_TURN_TO_TARGET, actor, 256u, 0u, 0u);
            }
            if (!g_nef.roar_wave_emitted && read16(actor + 0x4b4u) == NEF_MOT_ENRAGE_ROAR &&
                readf32(actor + 0x500u) >= 56.0f) {
                nef_arm_roar_and_wave(c, actor);
            }
            return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
        }
        if (step == 0u) {
            write8(rec + 0x1a1u, 1u);
            set_nef_motion_speed(c, actor, 1.0f);
            guest_call4(c, RVA_SET_TARGET_MODE, actor, (act == 2u) ? 3u : 0u, 0u, 0u);
            uint32_t mot = 1u;
            float blend = 4.0f;
            if (act == 1u)       { mot = 1u; blend = 12.0f; }
            else if (act == 2u)  { mot = 0x102u; blend = 4.0f; }
            else if (act == 6u)  { mot = 4u; blend = 4.0f; }
            else if (act == 8u)  { mot = 0x311u; blend = 4.0f; }
            else if (act == 19u) { mot = 2u; blend = 4.0f; }
            else if (act == 29u) { mot = 0x15u; blend = 4.0f; }
            guest_call_motion(c, RVA_SET_MOTION, actor, mot, blend, 0.0f);
            return 0u;
        }
        return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
    }

    /* Group 2: walk, run, turns, reposition */
    if (cat == 2u) {
        if (act == 2u || act == 3u) {
            bool combat_turn = (act == 3u) || (read8(rec + 0x2c0u) == 1u);
            uint32_t tbl = MAIN + (combat_turn ? 0x16a43e4u : 0x16a43a4u);
            if (step == 0u) {
                write8(rec + 0x1a1u, 1u);
                set_nef_motion_speed(c, actor, 1.0f);
                guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                guest_call5(c, 0x07a314u, actor, tbl, 0u, combat_turn ? 1u : 0u, 0u);
                return 0u;
            }
            return (guest_call4(c, 0x07a338u, actor, tbl, 0u, 0u) == 1u) ? 1u : 0u;
        }
        if (act == 1u || act == 27u) {
            if (step == 0u) {
                write8(rec + 0x1a1u, 1u);
                set_nef_motion_speed(c, actor, 1.0f);
                guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                guest_call_motion(c, RVA_SET_MOTION, actor, 7u, 8.0f, 0.0f);
                write32(actor + 0x1404u, read32(actor + 0x1404u) | 0x80000u);
                guest_call_motion(c, 0x078b88u, actor, 0u, -500.0f, 0.0f);
                writef32(rec + 0x1bcu, 300.0f);
                return 0u;
            }
            if (step == 1u) {
                if (guest_call4(c, 0x09545cu, actor, 0u, 0u, 0u) == 1u) return 1u;
                if (guest_call4(c, 0x078c34u, actor, 0u, 0x20u, 0u) != 0u || readf32(rec + 0x1bcu) <= 0.0f) {
                    if (read8(rec + 0x2c0u) != 0u) return 1u;
                    write8(rec + 0x1a1u, 2u);
                    guest_call_motion(c, RVA_SET_MOTION, actor, 0x10fu, 4.0f, 0.0f);
                }
                return 0u;
            }
            return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
        }
        if (act == 9u) {
            /* 2:9 step/hop (GU 0xDF6014): mot=8, 0x78b88(0.0f) -> wait 0x78c34 -> wait motion end. */
            if (step == 0u) {
                write8(rec + 0x1a1u, 1u);
                set_nef_motion_speed(c, actor, 1.0f);
                guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
                guest_call_motion(c, RVA_SET_MOTION, actor, 8u, 4.0f, 0.0f);
                guest_call_motion(c, 0x078b88u, actor, 0u, 0.0f, 0.0f);
                return 0u;
            }
            if (step == 1u) {
                if (guest_call4(c, 0x078c34u, actor, 0u, 0x20u, 0u) != 0u ||
                    guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) {
                    return 1u;
                }
                return 0u;
            }
            return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
        }
        /* 2/0, 2/28 (walk) */
        if (step == 0u) {
            write8(rec + 0x1a1u, 1u);
            set_nef_motion_speed(c, actor, 1.0f);
            guest_call4(c, RVA_SET_TARGET_MODE, actor, 0u, 0u, 0u);
            guest_call_motion(c, RVA_SET_MOTION, actor, 6u, 8.0f, 0.0f);
            guest_call_motion(c, 0x078b88u, actor, 0u, -500.0f, 0.0f);
            return 0u;
        }
        return (guest_call4(c, 0x078c34u, actor, 0u, 0x20u, 0u) == 1u) ? 1u : 0u;
    }

    /* Group 3 & Group 12: landing (Old Fortress is a single combat area). */
    if (cat == 3u || cat == 12u) {
        return nef_dispatch_landing(c, actor, rec);
    }

    /* Group 4: air landing (4/6), air enrage roar (4/17), air fidget (4/18, 4/19). */
    if (cat == 4u) {
        if (act == 6u) return nef_dispatch_landing(c, actor, rec);
        if (act == 17u) {
            if (step == 0u) {
                write8(rec + 0x1a1u, 1u);
                g_nef.roar_wave_emitted = false;
                guest_call_motion(c, RVA_SET_MOTION, actor, 0x212u, 4.0f, 0.0f);
                return 0u;
            }
            if (!g_nef.roar_wave_emitted && read16(actor + 0x4b4u) == 0x212u &&
                readf32(actor + 0x500u) >= 66.0f) {
                nef_arm_roar_and_wave(c, actor);
            }
            return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
        }
        if (step == 0u) {
            write8(rec + 0x1a1u, 1u);
            guest_call_motion(c, RVA_SET_MOTION, actor, 0x335u, 4.0f, 0.0f);
            return 0u;
        }
        return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
    }

    /* Group 13: spawn/standby */
    if (cat == 13u) {
        if (step == 0u) {
            write8(rec + 0x1a1u, 1u);
            guest_call_motion(c, RVA_SET_MOTION, actor, 2u, 4.0f, 0.0f);
            return 0u;
        }
        return (guest_call4(c, RVA_IS_MOTION_END, actor, 0u, 0u, 0u) == 1u) ? 1u : 0u;
    }

    /* Unknown outer action: release immediately so EMC never deadlocks. */
    return 1u;
}

#endif
