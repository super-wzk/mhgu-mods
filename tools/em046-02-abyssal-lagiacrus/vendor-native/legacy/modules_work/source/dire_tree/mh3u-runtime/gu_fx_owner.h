/* gu_fx_owner.h: Persistent FX owner-reference & parent-child lifecycle tracker.
 *
 * Encodes Yama Tsukami / Shen Gaoren / Abyssal lessons:
 * - Never emit persistent FX as unowned (GU truncates unowned effects at 300 ticks, breaking 2nd cast).
 * - Acquire real engine owner attachment reference via native vtable getter before spawning.
 * - Track active instances scoped by (bank, effect_id) and stop/clear cleanly on interrupt or destroy.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MH3U_FX_MAX_ACTIVE 32u

typedef struct Mh3uFxRecord {
    uint32_t handle;
    uint32_t owner_ref;
    uint16_t bank;
    uint16_t effect_id;
    bool active;
} Mh3uFxRecord;

typedef struct Mh3uFxTracker {
    Mh3uFxRecord slots[MH3U_FX_MAX_ACTIVE];
} Mh3uFxTracker;

typedef struct Mh3uFxOps {
    /* Must call native object vtable attachment getter; returning 0 refuses unowned emit. */
    uint32_t (*get_owner_ref)(void *ctx, uint32_t actor_ptr);
    uint32_t (*spawn_fx)(void *ctx, uint32_t owner_ref, uint16_t bank, uint16_t effect_id);
    void (*stop_fx)(void *ctx, uint32_t handle);
} Mh3uFxOps;

static inline void mh3u_fx_tracker_reset(Mh3uFxTracker *t) {
    if (!t) return;
    for (size_t i = 0; i < MH3U_FX_MAX_ACTIVE; i++) {
        t->slots[i].handle = 0u;
        t->slots[i].owner_ref = 0u;
        t->slots[i].bank = 0u;
        t->slots[i].effect_id = 0u;
        t->slots[i].active = false;
    }
}

static inline uint32_t mh3u_fx_emit_owned(
    Mh3uFxTracker *t,
    const Mh3uFxOps *ops,
    void *ctx,
    uint32_t actor_ptr,
    uint16_t bank,
    uint16_t effect_id
) {
    if (!t || !ops || !ops->get_owner_ref || !ops->spawn_fx) return 0u;
    uint32_t owner_ref = ops->get_owner_ref(ctx, actor_ptr);
    if (!owner_ref) return 0u; /* Refuse unowned emit */

    for (size_t i = 0; i < MH3U_FX_MAX_ACTIVE; i++) {
        if (!t->slots[i].active) {
            uint32_t h = ops->spawn_fx(ctx, owner_ref, bank, effect_id);
            if (!h) return 0u;
            t->slots[i].handle = h;
            t->slots[i].owner_ref = owner_ref;
            t->slots[i].bank = bank;
            t->slots[i].effect_id = effect_id;
            t->slots[i].active = true;
            return h;
        }
    }
    return 0u;
}

static inline size_t mh3u_fx_stop_scoped(
    Mh3uFxTracker *t,
    const Mh3uFxOps *ops,
    void *ctx,
    uint16_t bank,
    bool all_banks
) {
    if (!t) return 0u;
    size_t stopped = 0u;
    for (size_t i = 0; i < MH3U_FX_MAX_ACTIVE; i++) {
        if (!t->slots[i].active) continue;
        if (!all_banks && t->slots[i].bank != bank) continue;
        if (ops && ops->stop_fx && t->slots[i].handle) {
            ops->stop_fx(ctx, t->slots[i].handle);
        }
        t->slots[i].active = false;
        t->slots[i].handle = 0u;
        t->slots[i].owner_ref = 0u;
        stopped++;
    }
    return stopped;
}
