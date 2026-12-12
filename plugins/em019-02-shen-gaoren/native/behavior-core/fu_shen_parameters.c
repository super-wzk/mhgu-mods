/* FU species 55 parameter translation, development only.
 * BOOT 08872CC0..08872D70: signed-byte adjustment within the ORIGINAL band.
 * TASK 09AC9280 / 09AC9318: species55 uses kind3, all three valid grade
 * pointers select 09BC7D70. Columns +4/+8 below preserve raw binary32.
 * Task1218 record selection and its RNG bypass are translated separately in
 * fu_shen_parameter_selection.c. No inferred seconds, damage, rage trigger,
 * or GU host values here.
 */
typedef unsigned int u32;
typedef int i32;
typedef struct {
    float field380, field384;
    u32 flags638;
    i32 timer56c;
} ShenParameterState;
static const u32 values[32][2] = {
    {0x3FA66666u, 0x3F800000u}, /* 0 */
    {0x3FC00000u, 0x3F800000u}, /* 1 */
    {0x40333333u, 0x3F800000u}, /* 2 */
    {0x40600000u, 0x3F400000u}, /* 3 */
    {0x40600000u, 0x3F400000u}, /* 4 */
    {0x3FA66666u, 0x3F800000u}, /* 5 */
    {0x3FC00000u, 0x3F800000u}, /* 6 */
    {0x400CCCCDu, 0x3F59999Au}, /* 7 */
    {0x40400000u, 0x3F400000u}, /* 8 */
    {0x40400000u, 0x3F400000u}, /* 9 */
    {0x3FA66666u, 0x3F800000u}, /* 10 */
    {0x40200000u, 0x3F59999Au}, /* 11 */
    {0x40266666u, 0x3F59999Au}, /* 12 */
    {0x40466666u, 0x3F4CCCCDu}, /* 13 */
    {0x40800000u, 0x3F4CCCCDu}, /* 14 */
    {0x40266666u, 0x3F400000u}, /* 15 */
    {0x40600000u, 0x3F400000u}, /* 16 */
    {0x40600000u, 0x3F400000u}, /* 17 */
    {0x400CCCCDu, 0x3F400000u}, /* 18 */
    {0x3F800000u, 0x3F800000u}, /* 19 */
    {0x3F800000u, 0x3F800000u}, /* 20 */
    {0x3F800000u, 0x3F800000u}, /* 21 */
    {0x3F800000u, 0x3F800000u}, /* 22 */
    {0x3F800000u, 0x3F800000u}, /* 23 */
    {0x3F800000u, 0x3F800000u}, /* 24 */
    {0x3F800000u, 0x3F800000u}, /* 25 */
    {0x3F800000u, 0x3F800000u}, /* 26 */
    {0x3F800000u, 0x3F800000u}, /* 27 */
    {0x3F800000u, 0x3F800000u}, /* 28 */
    {0x3F800000u, 0x3F800000u}, /* 29 */
    {0x3F800000u, 0x3F800000u}, /* 30 */
    {0x3F800000u, 0x3F800000u}, /* 31 */
};
static i32 signed_byte(u32 n) {
    n &= 255u;
    return n < 128u ? (i32)n : (i32)n - 256;
}
i32 shen_parameter_adjust(i32 index, i32 delta) {
    i32 original = signed_byte((u32)index);
    i32 lower;
    if (original >= 0 && original < 8) lower = 0;
    else if (original >= 8 && original < 16) lower = 8;
    else if (original >= 16 && original < 24) lower = 16;
    else lower = 24;
    i32 result = signed_byte((u32)index + (u32)delta);
    if (result < lower) result = lower;
    if (result > lower + 7) result = lower + 7;
    return result;
}
/* Invalid-index rejection is adapter behavior, NOT an original FU branch.
 * State is untouched on rejection; valid runtime selector remains explicit.
 */
i32 shen_parameter_base(i32 index, ShenParameterState *s) {
    if ((u32)index >= 32u) return 0;
    union {u32 u; float f;} a, b;
    a.u = values[index][0]; b.u = values[index][1];
    s->field380 = a.f; s->field384 = b.f;
    return 1;
}
/* 09AD24D0 through delay slot 09AD255C; stop BEFORE 09AC3468.
 * The state-entry condition and downstream action selection are not included.
 */
i32 shen_parameter_enter(i32 index, ShenParameterState *s) {
    if (!shen_parameter_base(index, s)) return 0;
    s->flags638 = (s->flags638 & ~0x400u) | 0x20u;
    s->timer56c = 1800; /* signed16 at species55 state record +2 */
    volatile float a = 1.5f * s->field380;
    volatile float b = 0.800000011920928955078125f * s->field384;
    s->field380 = a; s->field384 = b;
    return 1;
}
/* 09AD88E8..09AD8928 inclusive, stop at 09AD892C.
 * Later +56E/+4B0 resets and the rest of this routine are NOT translated.
 */
i32 shen_parameter_reset(i32 index, ShenParameterState *s) {
    if (!shen_parameter_base(index, s)) return 0;
    s->timer56c = 0;
    s->flags638 &= ~(0x20u | 0x400u);
    return 1;
}
