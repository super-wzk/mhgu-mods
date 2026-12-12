/* FU US developer subset. NOT installed into GU. No clock-to-seconds conversion.
 * 09B67798 descriptor countdown, restricted to subtype3 record9 (+2F=0).
 * This state is separate from event+C2 lifetime / movement / map contact.
 * Caller owns scheduling and must preserve damage/death engine interruption.
 */
typedef unsigned int u32;
typedef struct {
    u32 frozen, phase, delay, remaining, field31, field32;
} FuEventGate;

void shen_event3_descriptor_tick(FuEventGate *s) {
    if (s->frozen) return;
    if (s->phase == 1) {
        if (s->delay) { s->delay = (s->delay - 1) & 255; return; }
        s->delay = 0;
        s->phase = 2;
    } else if (s->phase != 2) return;
    if (!s->remaining) {
        /* Record9 has no successor. Do not use for arbitrary descriptors. */
        s->phase = 0; s->delay = 0; s->remaining = 0; return;
    }
    s->remaining = (s->remaining - 1) & 255;
    if (s->field31 && s->field31 != 255) s->field31--;
    else if (s->field32) s->field32--;
}

/* Only the outer 09C426E0 gate, not collision geometry or damage permission. */
u32 shen_event_target_gate(u32 phase, u32 target_stage, u32 current_stage) {
    return phase == 2 && (target_stage & 65535) == (current_stage & 65535);
}
