/* JP Wii U v96 em069 special220, source rules only. No hooks or clock.
 * Preparation: object/FX adapters are unresolved; do not enable natural AI.
 * Caller owns phase, native frame-cross queries, submission and completion.
 * Every object must retain its own source curve, lifetime and cleanup. */
#ifndef WATER_ABYSSAL_SPECIAL220_H
#define WATER_ABYSSAL_SPECIAL220_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

enum {
    AB220_SOURCE_FIELD = 0x212c, AB220_GU_FIELD = 0xcacc,
    AB220_MODE = 2, AB220_STAMINA_DELTA = -15,
    AB220_MOTION = 220, AB220_BLEND = 4, AB220_MOTION_FLAGS = 0,
    AB220_ATTACK_SLOT = 0, AB220_ATTACK_ROW = 62,
    AB220_ATTACK_FLAGS = 0,
    AB220_ENTER = 1, AB220_FX110 = 2, AB220_FX130 = 4,
    AB220_SHELL170 = 8, AB220_TRIPLE190 = 16, AB220_COMPLETE = 32
};

/* Source dispatch thunks: 7/74,81,82,97 -> parameter 0,1,2,3.
 * GU's identically numbered requests currently hit its default handler. */
static inline bool ab_special220_parameter(unsigned category, unsigned action,
                                           uint32_t *parameter) {
    if (category != 7 || !parameter) return false;
    switch (action) {
    case 74: *parameter = 0; return true;
    case 81: *parameter = 1; return true;
    case 82: *parameter = 2; return true;
    case 97: *parameter = 3; return true;
    default: return false;
    }
}

typedef struct {
    /* Already evaluated by the native crossing query, mode=0, offset=0.
     * Never replace these with current_frame >= threshold. */
    bool cross110, cross130, cross170, cross190, motion_done;
} AbSpecial220Gates;

typedef struct {
    uint32_t source_entry;  /* source ABI entry, NOT a GU RVA */
    uint32_t family, kind;
    uint16_t yaw_offset[3];
    uint32_t serial_argument[3];
    unsigned lifetime;      /* source shell005 initial timer only */
    float initial_velocity_z;
    bool needs_bone_ff;     /* true only for the parameter3 shell050 */
} AbSpecial220Triple;

static inline AbSpecial220Triple ab_special220_triple(uint32_t parameter,
        uint16_t owner_yaw, uint16_t owner_serial) {
    AbSpecial220Triple r = {0};
    uint16_t yaw = 0;
    r.source_entry = 0x2187bd0u;
    r.family = 5;
    if (parameter == 3) {
        r.source_entry = 0x2189978u;
        r.family = 50; /* 2805FF8 stores 0x32 in the object's family byte. */
        r.kind = 1;
        r.needs_bone_ff = true;
        yaw = owner_yaw;
        r.serial_argument[0] = owner_serial;
        r.serial_argument[1] = (uint32_t)owner_serial + 0x4dbu;
        r.serial_argument[2] = (uint32_t)owner_serial + 0x3042u;
        /* No shell005 lifetime or curve is assigned to this family. */
    } else {
        r.kind = parameter == 1 ? 0x49u : parameter == 2 ? 0x4fu : 0x4eu;
        yaw = parameter == 2 ? 0x38e3u : 0;
        r.lifetime = parameter == 1 ? 400 : parameter == 2 ? 650 : 450;
        r.initial_velocity_z = parameter == 1 ? 10.0f : parameter == 2 ? 20.0f : 5.0f;
        r.serial_argument[0] = r.serial_argument[1] = r.serial_argument[2] = 0xffffu;
    }
    for (unsigned i = 0; i < 3; ++i)
        r.yaw_offset[i] = (uint16_t)((uint32_t)yaw + i * 0x5555u);
    return r;
}

typedef struct {
    unsigned events, phase_after;
    /* 25AD2B4 sets source record+8AB on EVERY invocation, even unknown phases.
     * Its GU field/API mapping is intentionally not invented here. */
    bool set_source_record_8ab;
    bool write_special900;
} AbSpecial220Rules;

static inline AbSpecial220Rules ab_special220_rules(unsigned phase,
                                                    AbSpecial220Gates gates) {
    AbSpecial220Rules r = {0};
    r.phase_after = phase;
    r.set_source_record_8ab = true;
    if (phase == 0) {
        r.events = AB220_ENTER;
        r.phase_after = 1;
    } else if (phase == 1) {
        if (gates.cross110) r.events |= AB220_FX110;
        if (gates.cross130) r.events |= AB220_FX130;
        if (gates.cross170) {
            r.events |= AB220_SHELL170;
            r.phase_after = 2;
        }
        /* Source returns from phase1 without testing completion. Even a
         * single large animation step crossing 170+190 emits only 170 here. */
    } else if (phase == 2) {
        if (gates.cross190) {
            r.events |= AB220_TRIPLE190;
            r.write_special900 = true;
        }
        if (gates.motion_done) r.events |= AB220_COMPLETE;
        /* Source does not increment phase at 190: no invented latch/retry.
         * Perform triple submission, then write900, then completion. */
    }
    return r;
}

static inline bool ab_special220_query8(float value) { return value > 0.0f; }

/* 241F380: caller supplies the EXISTING actor clock, not elapsed wall time.
 * 241F258 early-inhibit bypasses this entire section. No clamp at zero;
 * source69 may cross negative and then stops decrementing. */
static inline float ab_special220_source_decay(float value, float actor_clock,
                                               bool species69, bool inhibited) {
    return species69 && !inhibited && value > 0.0f
        ? fmaf(-actor_clock, 0.5f, value) : value;
}

/* Retained GU EA35B0's CACC leaf: variant2 and global+104 clock.
 * Native ARM rounds the product before addition. Prefer the native function
 * when its other branches are acceptable; never run both in one tick.
 * The current private species_hook bypasses this native section. */
static inline float ab_special220_gu_decay(float value, float native_clock,
                                           bool variant2, bool inhibited) {
    if (variant2 && !inhibited && value > 0.0f) {
        volatile float decrement = native_clock * -0.5f;
        return value + decrement;
    }
    return value;
}
#endif
