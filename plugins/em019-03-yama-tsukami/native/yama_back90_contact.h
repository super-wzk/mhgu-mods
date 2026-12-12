#ifndef SHEN_BACK_FU_CONTACT_H
#define SHEN_BACK_FU_CONTACT_H

/* FU 09AD6F28 + 09AD6B40, pure world-space geometry; no GU state access.
 * triangle is THREE packed xyz vectors (12-byte stride, not FU's vec4).
 * position is xyz; the vertical segment is position.y+high -> position.y+low.
 * Return 0: miss, 1: segment intersection, 2: original top.y-30 plane special
 * case. Test != 0 for contact. out contains xyz; on miss it is NOT a contact
 * and may contain nonfinite values. All arrays must be valid and nonoverlapping.
 * Inputs must be finite, with products/squares representable in float.
 * No winding cull, added epsilon, state filter, owner, or material is provided.
 * The angle sum uses original truncated uint16 units, threshold 0xF000.
 * Ordinary segment endpoints are excluded. The fixed -30 special case is
 * independent of high/low and can succeed outside a custom segment.
 *
 * Compile without fast-math/reassociation/FMA: -ffp-contract=off
 * -ffreestanding -fno-math-errno; ARM VFP sqrt/division needs no libc.
 * VFPU rsqrt/asin hardware rounding is not reproduced bit for bit: see the
 * independent checker, especially exact plane/vertex/angle boundaries.
 * Caller owns grounded/state/material/identity/lifetime validation.
 */
int shen_back_fu_triangle(const float triangle[3][3], const float position[3],
                          float low, float high, float out[3]);

#endif
