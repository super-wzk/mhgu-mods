/* gu_stage_gate.h: Verified GU 0x181358 collision-group stage-gate controller.
 *
 * Reuses the proven LB029 / CE004 metadata slot (word4 tag = (magic16 << 16) | (area << 8) | mask)
 * for destructible walls, arena barriers, and siege phase gates (Ceadeus, Jhen Mohran, etc.).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MH3U_STAGE_GATE_MAX_AREAS 16u

typedef struct Mh3uStageGate {
    uint16_t tag_magic;
    uint8_t open_bits[MH3U_STAGE_GATE_MAX_AREAS];
    bool active;
} Mh3uStageGate;

static inline void mh3u_stage_gate_reset(Mh3uStageGate *g, uint16_t tag_magic) {
    if (!g) return;
    g->tag_magic = tag_magic;
    g->active = false;
    for (uint32_t i = 0; i < MH3U_STAGE_GATE_MAX_AREAS; i++) {
        g->open_bits[i] = 0u;
    }
}

static inline void mh3u_stage_gate_open(Mh3uStageGate *g, uint8_t area, uint8_t mask) {
    if (!g || area >= MH3U_STAGE_GATE_MAX_AREAS) return;
    g->open_bits[area] |= mask;
}

static inline void mh3u_stage_gate_close(Mh3uStageGate *g, uint8_t area, uint8_t mask) {
    if (!g || area >= MH3U_STAGE_GATE_MAX_AREAS) return;
    g->open_bits[area] &= (uint8_t)~mask;
}

/* Returns true if the collision group should be REJECTED (gate is open/broken). */
static inline bool mh3u_stage_gate_should_reject(const Mh3uStageGate *g, uint32_t word4_tag) {
    if (!g || !g->active) return false;
    if ((word4_tag >> 16) != (uint32_t)g->tag_magic) return false;
    uint8_t area = (uint8_t)((word4_tag >> 8) & 0xFFu);
    uint8_t mask = (uint8_t)(word4_tag & 0xFFu);
    if (area >= MH3U_STAGE_GATE_MAX_AREAS || !mask) return false;
    return (g->open_bits[area] & mask) != 0u;
}
