/* FU US subtype-3 event scalar subset. Developer core, not GU attack service.
 * Source: 09B949F0 lifetime prefix; 09B94E9C..09B94EDC damping.
 * No scheduler, VFPU flight, attachment, collision, damage or rendering.
 * Caller must own lifecycle; an expired object must not be scheduled again.
 */
typedef unsigned int u32;
typedef struct {
    int counter, enabled, descriptor_byte1d;
    float velocity[3];
} FuEventScalar;

int shen_event3_tick_prefix(FuEventScalar *s) {
    u32 next = ((u32)s->counter + 1u) & 65535u;
    s->counter = next < 32768u ? (int)next : (int)next - 65536;
    if (s->counter > 200) {
        s->enabled = 0;
        s->descriptor_byte1d = 0;
        return 0;
    }
    s->descriptor_byte1d = 99;
    return 1;
}

void shen_event3_damp(FuEventScalar *s) {
    /* Exact binary32 0x3F7C28F6. Applied before acceleration, only vy < 0. */
    if (s->velocity[1] < 0.0f) {
        s->velocity[0] *= 0x1.f851ecp-1f;
        s->velocity[2] *= 0x1.f851ecp-1f;
    }
}

/* Finite height-query outputs only. Returns 0=no contact, 1=snap service
 * position to query height, 2=service position stays at event position.
 * This translates the decision, not the map query or contact service.
 */
int shen_event3_contact(FuEventScalar *s, float y, float height) {
    if (!(y <= height)) return 0;
    s->enabled = 0;
    s->descriptor_byte1d = 0;
    return height - y <= 200.0f ? 1 : 2;
}
