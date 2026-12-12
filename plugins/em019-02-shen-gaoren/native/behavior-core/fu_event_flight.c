/* Developer-only static translation, NOT original VFPU execution.
 * ULUS-10391 task: 09B94BAC..BBC previous-position copy;
 * subtype3 dispatch 09C106DC -> 09B94E9C (no subtype5 counter<2 gate);
 * 09B94E9C..ED8 damping, 09B67CB8..CE0 v+=a then p+=v.
 * Called once only after the existing counter/lifetime prefix permits update.
 * Before this call: FU world units. After this call: FU world units.
 * Any GU coordinate/unit conversion belongs to one downstream adapter.
 * Does not run counters, yaw/pitch, subentries, contact, hits, or cleanup.
 * No dt, framerate multiplier, owner translation or second engine movement.
 */
#pragma STDC FP_CONTRACT OFF
struct shen_flight { float p[4], previous[4], v[4], a[4]; };
void shen_event3_flight_step(struct shen_flight *s) {
    for (unsigned i = 0; i < 4; ++i) s->previous[i] = s->p[i];
    if (s->v[1] < 0.0f) {
        s->v[0] = s->v[0] * 0x1.f851ecp-1f;
        s->v[2] = s->v[2] * 0x1.f851ecp-1f;
    }
    for (unsigned i = 0; i < 3; ++i) s->v[i] = s->v[i] + s->a[i];
    for (unsigned i = 0; i < 3; ++i) s->p[i] = s->p[i] + s->v[i];
}
