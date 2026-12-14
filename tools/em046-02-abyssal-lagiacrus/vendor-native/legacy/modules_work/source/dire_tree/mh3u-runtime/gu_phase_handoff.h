/* gu_phase_handoff.h: Multi-phase / land-water transition & paired asset handoff state machine.
 *
 * Encodes M001 / D042 lessons:
 * - Never switch phase/medium until paired MOD+MRL+BDD resources are all ready.
 * - Track pending transitions cleanly; cancel/rollback without locking actor on rejection.
 * - Separate requested target phase from committed active phase.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum Mh3uHandoffState {
    MH3U_HANDOFF_STABLE = 0,
    MH3U_HANDOFF_WAITING_ASSETS = 1,
    MH3U_HANDOFF_APPLYING = 2
} Mh3uHandoffState;

typedef struct Mh3uPhaseHandoff {
    uint32_t active_phase;
    uint32_t target_phase;
    Mh3uHandoffState state;
    uint32_t transition_count;
} Mh3uPhaseHandoff;

typedef struct Mh3uPhaseOps {
    /* Return true when all paired resources (MOD, MRL, body BDD, camera BDD, shell root) are ready. */
    bool (*assets_ready)(void *ctx, uint32_t target_phase);
    /* Perform atomic swap (inverse bind pose if rig differs, bind model+BDD, refresh height/medium). */
    bool (*commit_swap)(void *ctx, uint32_t from_phase, uint32_t to_phase);
} Mh3uPhaseOps;

static inline void mh3u_phase_init(Mh3uPhaseHandoff *h, uint32_t initial_phase) {
    if (!h) return;
    h->active_phase = initial_phase;
    h->target_phase = initial_phase;
    h->state = MH3U_HANDOFF_STABLE;
    h->transition_count = 0u;
}

static inline bool mh3u_phase_request(Mh3uPhaseHandoff *h, uint32_t target_phase) {
    if (!h) return false;
    if (h->state == MH3U_HANDOFF_STABLE && h->active_phase == target_phase) return false;
    h->target_phase = target_phase;
    h->state = MH3U_HANDOFF_WAITING_ASSETS;
    return true;
}

static inline bool mh3u_phase_tick(Mh3uPhaseHandoff *h, const Mh3uPhaseOps *ops, void *ctx) {
    if (!h || !ops || h->state != MH3U_HANDOFF_WAITING_ASSETS) return false;
    if (!ops->assets_ready || !ops->assets_ready(ctx, h->target_phase)) {
        return false;
    }
    h->state = MH3U_HANDOFF_APPLYING;
    if (ops->commit_swap && ops->commit_swap(ctx, h->active_phase, h->target_phase)) {
        h->active_phase = h->target_phase;
        h->state = MH3U_HANDOFF_STABLE;
        h->transition_count++;
        return true;
    }
    /* Commit refused: stay on active_phase, do NOT leave actor permanently locked */
    h->target_phase = h->active_phase;
    h->state = MH3U_HANDOFF_STABLE;
    return false;
}
