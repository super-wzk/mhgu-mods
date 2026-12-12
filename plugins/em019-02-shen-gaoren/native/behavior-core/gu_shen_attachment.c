/* GU compatibility adapter only: no FU AI, clock, damage or movement policy.
 * Verified model: FU 14 -> GU array 39 -> joint ID 143.
 * See gu-attachment-check.json for resource hashes and proof boundaries.
 */
typedef unsigned char u8;
typedef unsigned int u32;

/* Reject a changed model before calling jointMtx, whose fallback hides errors.
 * The caller must additionally match the tested resource fingerprint.
 */
int shen_attachment_joint(const u8 *remap, u32 bone_count) {
    return remap && bone_count == 41 && remap[143] == 39 ? 143 : -1;
}

static int finite_f(float x) {
    union { float f; u32 u; } v;
    v.f = x;
    return (v.u & 0x7f800000u) != 0x7f800000u;
}

/* m is GU jointMtx's 16 floats: bases [0..2], [4..6], [8..10],
 * world translation [12..14]. It ALREADY includes owner scale/rotation/position.
 * model_units is export-unit conversion only (1 for the checked model),
 * never monster size or quest percent. No actor translation is added again.
 * Return 0 and preserve out on invalid input. Caller owns object lifetime.
 * Not a bit-exact reimplementation of PSP VFPU arithmetic.
 */
int shen_attachment_point(const float *m, float model_units, float *out) {
    float y, z, result[3];
    int i;
    if (!m || !out || !finite_f(model_units) || model_units <= 0.0f) return 0;
    for (i = 0; i < 16; ++i) if (!finite_f(m[i])) return 0;
    y = -85.0f * model_units;
    z = -250.0f * model_units;
    for (i = 0; i < 3; ++i) {
        result[i] = (y * m[4+i] + z * m[8+i]) + m[12+i];
        if (!finite_f(result[i])) return 0;
    }
    for (i = 0; i < 3; ++i) out[i] = result[i];
    return 1;
}
