/* Developer-only FU subtype3 height policy, ULUS-10391.
 * Source: SUB 09C3FC70..09C40138, a2 == NULL event call.
 * Caller supplies original-order triangles AFTER XZ containment acceptance.
 * No GU raycast, mesh decoding, or full original geometry execution implied.
 * Empty candidate lists return UNRESOLVED without writing output: FU's empty
 * branch reads uninitialized stack scratch, which is not a portable height.
 * Finite, non-overflowing inputs only. No clock conversion or installation.
 */
#pragma STDC FP_CONTRACT OFF
struct shen_heights { unsigned count; float h[5]; };
struct shen_plane { float nx, ny, nz, d, x, z; unsigned flags; };

/* 0 ignored; 1 appended; 2 bit7 forced sole result (stop enumeration).
 * Capacity and positive-normal gates precede flag interpretation in FU.
 * Return 2 MUST terminate the caller's candidate enumeration.
 */
unsigned shen_height_add(struct shen_heights *s, const struct shen_plane *p) {
    if (!(p->ny > 0.0f) || s->count >= 5u) return 0;
    float ax = p->nx * p->x;
    float cz = p->nz * p->z;
    float sum = ax + cz;
    float numerator = -(p->d + sum);
    float y = numerator / p->ny;
    if (p->flags & 0x60u) return 0;
    if (p->flags & 0x80u) {
        s->h[0] = y; s->count = 1; return 2;
    }
    s->h[s->count++] = y; return 1;
}

/* 1 = original finite-candidate result available; 0 = unresolved.
 * A single candidate bypasses y+100 entirely. Multiple candidates choose
 * highest <= y+100; if none qualifies, choose lowest of all candidates.
 * The a2 != NULL query variant is deliberately outside this translation.
 */
unsigned shen_height_select(const struct shen_heights *s,
                            const float *event_y, float *out) {
    if (s->count == 0 || s->count > 5) return 0;
    float result = s->h[0];
    if (s->count > 1) {
        float ceiling = *event_y + 100.0f;
        unsigned found = 0;
        for (unsigned i = 0; i < s->count; ++i) {
            float h = s->h[i];
            if (h <= ceiling) {
                if (!found || result < h) result = h;
                found = 1;
            }
        }
        if (!found) {
            result = s->h[0];
            for (unsigned i = 1; i < s->count; ++i)
                if (result > s->h[i]) result = s->h[i];
        }
    }
    if (result == 0.0f) result = 0.0f;
    *out = result; return 1;
}
