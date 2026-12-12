/* FU normal hit accumulator fragment, development only; never direct HP.
 * USA task/sub overlays, 09C43238..09C4336C, stop at 088D6A1C entry.
 * Caller must have passed original gates and supplied f20; type 0x0b excluded.
 * Field names retain offsets until semantic provenance is complete.
 * Domain: finite binary32, field384 != -80, converted delta fits int32.
 */
typedef unsigned int u32;
typedef int i32;
typedef struct {
    u32 base1e, percent77, flags25;
    i32 prior3b8;
    float multiplier_f20, field384, fields39c_3ac[5];
} ShenHitScalarInput;
typedef struct { u32 before_trunc_bits; i32 delta; u32 accumulator_u16; } ShenHitScalarOutput;
void shen_hit_scalar(const ShenHitScalarInput *i, ShenHitScalarOutput *o) {
    volatile float value = (float)(i->base1e & 255u) * i->multiplier_f20;
    if (i->percent77 & 255u) {
        volatile float ratio = (float)(i->percent77 & 255u) / 100.0f;
        value = value * ratio;
    }
    volatile float denominator = i->field384 + 80.0f;
    volatile float numerator = value * i->field384;
    volatile float reduction = numerator / denominator;
    value = value - reduction;
    float selected = 0.0f;
    u32 flags = i->flags25 & 255u;
    if (flags & 0x04u) selected = i->fields39c_3ac[0];
    else if (flags & 0x10u) selected = i->fields39c_3ac[1];
    else if (flags & 0x40u) selected = i->fields39c_3ac[2];
    else if (flags & 0x20u) selected = i->fields39c_3ac[3];
    else if (flags & 0x80u) selected = i->fields39c_3ac[4];
    volatile float factor_numerator = 100.0f - selected;
    volatile float factor = factor_numerator / 100.0f;
    union {float f; u32 u;} final;
    final.f = value * factor;
    o->before_trunc_bits = final.u;
    o->delta = (i32)final.f; /* trunc.w.s, within declared finite int32 domain */
    o->accumulator_u16 = ((u32)i->prior3b8 + (u32)o->delta) & 65535u;
}
