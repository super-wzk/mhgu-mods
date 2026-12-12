/* FU target scalar producer 09A86D10..09A86F70, development only.
 * Normalized input fields keep original offsets. This is one target vtable's
 * implementation, not a universal GU defense formula. No live GU reads/writes.
 * Source calls 088D6A1C, 088DAE98 and 08856E34 are decoded below, not stubbed.
 * Domain: finite base11cc in [-100000,100000]; positive maximum41e;
 * signed current2e4; binary32 round-to-nearest/default FPU, no fast math.
 * Caller must provide actual field values; no FU/GU semantic mapping implied.
 */
#include "fu_hit_scalar.c"
typedef struct {
    float base11cc;
    u32 mode11d8, flags11e0, flags11e4;
    i32 bonus38b, bonus3d8;
    u32 timer3da;
    i32 current2e4, maximum41e;
    u32 query_bytes676[6];
    u32 flags6cc, level5f9, context6af14;
    i32 condition110e;
} ShenTargetScalarInput;
typedef struct {
    u32 bonus3d8, field422;
    float field384;
} ShenTargetScalarOutput;
static i32 target_s8(u32 v) {
    v &= 255u;
    return v < 128u ? (i32)v : (i32)v - 256;
}
static i32 target_s16(u32 v) {
    v &= 65535u;
    return v < 32768u ? (i32)v : (i32)v - 65536;
}
void shen_target_scalar(const ShenTargetScalarInput *i,
                        ShenTargetScalarOutput *o) {
    i32 bonus = (i->timer3da & 65535u) ? target_s8((u32)i->bonus3d8) : 0;
    i32 value = (i32)i->base11cc;
    if (i->mode11d8 == 5u) value += 20;
    value += target_s8((u32)i->bonus38b);
    value += bonus;
    if (i->flags11e0 & 0x800000u) value += 30;
    i32 current = target_s16((u32)i->current2e4);
    volatile float ratio = (float)current / (float)target_s16((u32)i->maximum41e);
    if (ratio <= 0.4000000059604644775390625f && current > 0) value += 60;
    for (u32 slot = 0; slot < 6; ++slot) {
        if ((i->query_bytes676[slot] & 255u) == 0xc1u) {
            value += 60;
            break;
        }
    }
    if (i->flags11e4 & 1u) value += 50;
    if (i->flags6cc & 4u) {
        u32 level = i->level5f9 & 255u;
        union {u32 u; float f;} factor;
        factor.u = level == 1u ? 0x3f933333u :
                   (level == 2u || level == 3u) ? 0x3f99999au : 0x3fa66666u;
        if (level >= 1u && level <= 4u) {
            volatile float scaled = factor.f * (float)value;
            value = (i32)scaled;
        }
    }
    u32 packed = (u32)value & 65535u;
    if (!(i->context6af14 & 0x29u) && target_s16((u32)i->condition110e) > 0)
        packed >>= 1;
    volatile float scalar = (float)packed / 2.0f;
    if (scalar < 1.0f) scalar = 1.0f;
    o->bonus3d8 = (u32)bonus & 255u;
    o->field422 = packed;
    o->field384 = scalar;
}
/* Connect the producer to the existing hit fragment. The remaining hit inputs
 * are explicit: percent77 and owner multiplier are never guessed here.
 * Output is an accumulator delta, NOT final HP or a complete collision result.
 */
typedef struct {
    ShenTargetScalarOutput target;
    ShenHitScalarOutput hit;
} ShenTargetHitOutput;
void shen_target_hit_scalar(const ShenTargetScalarInput *target,
                            const ShenHitScalarInput *hit,
                            ShenTargetHitOutput *out) {
    shen_target_scalar(target, &out->target);
    ShenHitScalarInput resolved = *hit;
    resolved.field384 = out->target.field384;
    shen_hit_scalar(&resolved, &out->hit);
}
