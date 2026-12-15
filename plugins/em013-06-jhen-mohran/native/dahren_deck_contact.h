/* Offline integration reference for MH4U m06 and GU. No hooks, player writes or clocks.
 * Inputs must be sampled from a live, matching quest / area / actor / contact.
 * Offsets below are decimal GU byte offsets unless prefixed by 0x. */
#ifndef DAHREN_DECK_CONTACT_H
#define DAHREN_DECK_CONTACT_H
#include <stdint.h>
#include <stdbool.h>

/* 0xB3B1AC, only on the MH4U normal contact path. On invalid contact clear
 * the previous reaction separately. Pending action and continuous slide
 * are independent; the action arbiter consumes/clears pending. */
static inline unsigned dahren_contact_edge(unsigned previous, unsigned current,
                                            unsigned pending) {
    if (previous == current) return pending;
    if (previous == 6u || previous == 7u) return 2u;
    return current ? 1u : 0u;
}

/* 0x1CC320 / 0x5159A8. During a validated MH4U hold, pass reaction 5
 * from the private event record. Never synthesize a GU actor state. */
static inline bool dahren_reaction_active(unsigned state, unsigned reaction) {
    return state == 6u || (reaction >= 4u && reaction <= 6u) || reaction == 10u;
}

/* GU 0x2E97A0..0x2E98A4, including the table at 0x2E97FC. */
static inline bool dahren_slide_action(unsigned mode, unsigned group, unsigned action) {
    if (mode == 2u || mode == 4u) return false;
    switch (group) {
    case 4: case 32: case 128: case 256: case 512: return false;
    case 64:
        switch (action) {
        case 0x1b: case 0x1c: case 0x27: case 0x28: case 0x2a: case 0x2b:
        case 0x35: case 0x36: case 0x38: case 0x39: case 0x3e: case 0x3f:
            return true;
        default: return false;
        }
    default: return true;
    }
}

typedef struct {
    /* Caller validates ownership, live support and sampled reaction (19/20
     * running or their hold), clears on interruption/end, and checks the
     * original task and player gates 0x3A5ED0(manager,3,1), 0x2A05B8(p,0,0). */
    bool live, task_clear, player_clear;
    uint8_t area, deck_id, floor_id, contact_flags; /* 4180,4195,4197,4202 */
    uint8_t mode, clip, reaction;                  /* 9477, event, sample */
    uint16_t group, action, direction;             /* 9478,9482, sample */
    uint32_t player_flags;                         /* low word at 9488 */
    float player_delta;                            /* player+28 */
} DahrenSlideInput;

/* 0xB36D64..0xB36F34 for the only two type 5 directions in this ship.
 * This is intentional world X drift. No Y correction or platform delta. */
static inline float dahren_slide_dx(const DahrenSlideInput *s) {
    if (!s || !s->live || !s->task_clear || !s->player_clear ||
        s->area != 1 || s->deck_id != 1 || s->floor_id != 1 ||
        (s->contact_flags & 8u) || (s->player_flags & 0x200000u) ||
        s->reaction != 5u || !dahren_slide_action(s->mode,s->group,s->action))
        return 0.f;
    float distance = ((s->player_flags & 2u) ? 1.f : 2.f) * s->player_delta;
    if (s->clip == 19 && s->direction == 0xc000u) return -distance;
    if (s->clip == 20 && s->direction == 0x4000u) return  distance;
    return 0.f;
}

/* 0x1CF084. Call once per subsequent accepted object update, not on
 * entry to hold. Zero means due, not accepted or consumed. */
static inline float dahren_hold_remaining(float left, float object_delta) {
    float next = left - object_delta;
    return next > 0.f ? next : 0.f;
}
#endif
