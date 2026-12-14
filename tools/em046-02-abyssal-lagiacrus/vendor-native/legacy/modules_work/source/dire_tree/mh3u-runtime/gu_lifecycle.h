/* gu_lifecycle.h: Verified GU first-entry camp admission & async resource preload state machine.
 *
 * Encodes lessons from:
 * - M001: separate actor init, async handle request, and resource ready; never permanently disable
 *   on one unready poll, never re-add refcount while waiting, and release on actor destroy.
 * - CE004: GU first camp entry produces world (current=0, pending=0, previous=255), NOT pending=255;
 *   never reuse area-transition pending-retirement checks as first-entry readiness.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum Mh3uPreloadPhase {
    MH3U_PRELOAD_IDLE = 0,
    MH3U_PRELOAD_REQUESTED = 1,
    MH3U_PRELOAD_READY = 2,
    MH3U_PRELOAD_FAILED_PERMANENT = 3
} Mh3uPreloadPhase;

typedef struct Mh3uAsyncResource {
    uint32_t handle;
    Mh3uPreloadPhase phase;
    uint32_t polls;
} Mh3uAsyncResource;

typedef struct Mh3uAsyncOps {
    /* Return non-zero handle when request accepted, 0 if temporarily unavailable (will retry). */
    uint32_t (*request)(void *ctx);
    /* Return true once native async handle is ready for binding. */
    bool (*is_ready)(void *ctx, uint32_t handle);
    /* Release handle on destroy or cancellation (even if not yet ready: D031 lesson). */
    void (*release)(void *ctx, uint32_t handle);
} Mh3uAsyncOps;

static inline bool mh3u_async_poll(Mh3uAsyncResource *r, const Mh3uAsyncOps *ops, void *ctx) {
    if (!r || !ops) return false;
    if (r->phase == MH3U_PRELOAD_READY) return true;
    if (r->phase == MH3U_PRELOAD_FAILED_PERMANENT) return false;

    if (r->phase == MH3U_PRELOAD_IDLE) {
        uint32_t h = ops->request ? ops->request(ctx) : 0u;
        if (!h) {
            /* Bridge or manager temporarily unavailable: retry on next tick, never lock out */
            r->polls++;
            return false;
        }
        r->handle = h;
        r->phase = MH3U_PRELOAD_REQUESTED;
    }

    if (r->phase == MH3U_PRELOAD_REQUESTED) {
        r->polls++;
        if (ops->is_ready && ops->is_ready(ctx, r->handle)) {
            r->phase = MH3U_PRELOAD_READY;
            return true;
        }
    }
    return false;
}

static inline void mh3u_async_release(Mh3uAsyncResource *r, const Mh3uAsyncOps *ops, void *ctx) {
    if (!r) return;
    if (r->handle && ops && ops->release) {
        ops->release(ctx, r->handle);
    }
    r->handle = 0u;
    r->phase = MH3U_PRELOAD_IDLE;
    r->polls = 0u;
}

/* GU world area triple observed at first quest entry vs after area transition. */
typedef struct Mh3uWorldAreas {
    uint8_t current;
    uint8_t pending;
    uint8_t previous;
} Mh3uWorldAreas;

static inline bool mh3u_first_camp_entry_valid(Mh3uWorldAreas w, uint8_t camp_area) {
    /* CE004 verified: GU 6C03A8 writes pending=camp_area (0) on first entry; 255 once retired. */
    return w.current == camp_area && w.previous == 255u &&
           (w.pending == camp_area || w.pending == 255u);
}
