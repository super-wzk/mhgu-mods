/* gu_hook_chain.h: Verified chained Hook installer/uninstaller for MHGURecomp modules.
 *
 * Encodes lessons from T002-r49 (dispatchable entry check), M001 (preserve outer/hitsync),
 * D042 (atomic rollback & signature verification), and CE004 (reverse-order safe uninstall).
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MH3U_GUEST_MAIN_BASE 0x200000u

typedef struct Mh3uHookSpec {
    uint32_t rva;
    const char *name;
    void *fn;
    bool shared;
    /* Runtime fields managed by mh3u_hooks_install / uninstall */
    uint32_t hle;
    uint32_t previous_hle;
    bool installed;
} Mh3uHookSpec;

typedef struct Mh3uHookHost {
    bool (*lookup)(uint32_t va);
    bool (*has_room)(uint32_t va, bool outer);
    uint32_t (*get_hook)(uint32_t va);
    bool (*set_hook)(uint32_t va, uint32_t hle);
    uint32_t (*register_hle)(const char *name, void *fn);
    bool (*read_guest_bytes)(uint32_t va, uint8_t *out, size_t len);
} Mh3uHookHost;

static inline void mh3u_hooks_uninstall(const Mh3uHookHost *host, Mh3uHookSpec *hooks, size_t count) {
    if (!host || !hooks) return;
    /* Reverse order so chained owners unwind cleanly */
    for (size_t idx = count; idx > 0; idx--) {
        Mh3uHookSpec *h = &hooks[idx - 1];
        if (!h->installed || !h->hle) continue;
        uint32_t va = MH3U_GUEST_MAIN_BASE + h->rva;
        /* Only restore if we are still the top owner; never clobber a newer chained module */
        if (host->get_hook(va) == h->hle) {
            host->set_hook(va, h->shared ? h->previous_hle : 0u);
        }
        h->installed = false;
        h->hle = 0u;
        h->previous_hle = 0u;
    }
}

static inline bool mh3u_hooks_install(
    const Mh3uHookHost *host,
    Mh3uHookSpec *hooks,
    const uint8_t (*signatures)[16],
    size_t count
) {
    if (!host || !hooks || !signatures || !count) return false;

    /* Pass 1: Pre-flight validation of every hook before mutating anything */
    for (size_t i = 0; i < count; i++) {
        Mh3uHookSpec *h = &hooks[i];
        uint32_t va = MH3U_GUEST_MAIN_BASE + h->rva;
        uint8_t actual[16];
        if (!host->lookup(va) || !host->has_room(va, false)) return false;
        uint32_t owner = host->get_hook(va);
        if (owner && !h->shared) return false;
        if (!host->read_guest_bytes(va, actual, 16)) return false;
        unsigned _matched = 0;
        for (unsigned _k = 0; _k < 4; _k++) {
            uint32_t _aw = 0, _sw = 0;
            memcpy(&_aw, actual + 4 * _k, 4);
            memcpy(&_sw, signatures[i] + 4 * _k, 4);
#ifdef MHGU_GUEST_NRO
            /* Forge replaces both entry words; the remaining original words
             * retain the existing signature check for this shared chain. */
            uint32_t first;memcpy(&first,actual,4);
            if(owner && first==0xe51ff004u && _k<2)continue;
#endif
            if (_aw == _sw) { _matched++; continue; }
            bool _ven = ((_aw & 0xFFFFFF00u) == 0xE28FF700u) || ((_aw & 0xFF000000u) == 0xEA000000u);
            if (!_ven) return false;
        }
        if (_matched < 2u) return false;
        h->previous_hle = owner;
        h->hle = 0u;
        h->installed = false;
    }

    /* Pass 2: Register HLE and install atomically with rollback on any failure */
    for (size_t i = 0; i < count; i++) {
        Mh3uHookSpec *h = &hooks[i];
        uint32_t va = MH3U_GUEST_MAIN_BASE + h->rva;
        uint32_t expected = h->shared ? h->previous_hle : 0u;
        uint32_t hle = host->register_hle(h->name, h->fn);
        if (!hle || host->get_hook(va) != expected || !host->set_hook(va, hle)) {
            mh3u_hooks_uninstall(host, hooks, i);
            return false;
        }
        h->hle = hle;
        h->installed = true;
    }
    return true;
}
