/* Direct re-entrant generic GU helpers for Abyssal Lagiacrus on MonsterBase::CommonLarge.
 * Uses only generic uEnemy/quest functions (no Lagiacrus host EA functions) and
 * works safely even when GU invokes virtual slots synchronously inside call(0x76154). */
#ifndef ABYSSAL_CL_HELPERS_H
#define ABYSSAL_CL_HELPERS_H

static bool abyssal_vtable_bound(uint32_t a);

static uint32_t ab_direct_inhibited(uint32_t a) {
    return ((uint32_t (*)(uint32_t))(uintptr_t)(MAIN + 0x7ff90u))(a);
}
static uint32_t ab_direct_fatigued(uint32_t a) {
    return ((uint32_t (*)(uint32_t))(uintptr_t)(MAIN + 0x816d0u))(a);
}
static uint32_t ab_direct_enraged(uint32_t a) {
    return ((uint32_t (*)(uint32_t))(uintptr_t)(MAIN + 0x8172cu))(a);
}
static uint32_t ab_direct_low_hp(uint32_t a) {
    return ((uint32_t (*)(uint32_t))(uintptr_t)(MAIN + 0x817a4u))(a);
}
static uint32_t ab_direct_part_breaks(uint32_t a, uint32_t part) {
    return ((uint32_t (*)(uint32_t, uint32_t))(uintptr_t)(MAIN + 0x9d428u))(a, part);
}

/* Equivalent to 3U 24216A0 (species 69) electrical state query without calling host 0xEA2F84. */
static uint32_t ab_direct_electrical_state(uint32_t a) {
    if (ab_direct_inhibited(a)) return 0u;
    if (ab_direct_fatigued(a)) return 1u;
    if (ab_direct_enraged(a)) return 2u;
    return ab_direct_part_breaks(a, 3u) < 3u ? 2u : 1u;
}

/* Equivalent to GU 0xEAC9F4 (query 10: back broken threshold by quest rank). */
static uint32_t ab_direct_back_broken(uint32_t a) {
    uint32_t parts = read32(a + 0x75f0u);
    uint32_t header = parts ? read32(parts + 0x64u) : 0u;
    uint32_t threshold = 3u;
    if (header) {
        uint8_t low = u8(header + 0xdu), high = u8(header + 0xeu);
        uint32_t live = read32(MAIN + 0x188ad90u);
        uint32_t rank = live ? ((uint32_t (*)(uint32_t))(uintptr_t)(MAIN + 0x3a8d68u))(live) : 5u;
        threshold = rank <= 4u ? low : high;
    }
    return ab_direct_part_breaks(a, 3u) >= threshold ? 1u : 0u;
}

#endif
