/* Read-only GU channel-0 clock observation for M1 development.
 * Call site/stage is supplied by the eventual hook; this is NOT an FU clock
 * conversion and does NOT produce GuM1Sample.cycle_completed.
 * Native evidence: 951CB8..951F28, 95231C, 952744, 952C44 (MAIN-relative).
 * 4FC is the accumulator; 500 receives its PRE-advance value. The evaluator
 * also uses 514/518, so neither accumulator alone proves the visible pose.
 * No host motion, HP, position, flags or channel state writes.
 */
typedef unsigned int ClockU32;
typedef unsigned short ClockU16;
#define CLOCK_FIELD(type,obj,offset) (*(const volatile type *)((const unsigned char *)(obj)+(offset)))
typedef struct {
    ClockU32 slot, flags, previous_flags, options;
    float object_step, playback_rate, nominal_increment;
    float accumulator, sampled_frame, end_frame, loop_start, last_increment;
    float mix_duration, mix_remaining, mix_weight;
    float evaluation_from, evaluation_to;
    ClockU32 accumulator_held, valid, forward_supported;
} GuMotionClock;
/* Caller owns the output buffer and ensures obj is a live readable object.
 * valid means finite observed values; it does not certify a hook's ordering.
 * Positive clocks may still hold the accumulator via options bit 0x10.
 * Invalid/negative clocks are recorded, never converted to guessed defaults.
 */
int shen_gu_motion_clock_capture(const void *obj, GuMotionClock *out) {
    out->slot=CLOCK_FIELD(ClockU16,obj,0x4b4);
    out->flags=CLOCK_FIELD(ClockU16,obj,0x4b6);
    out->previous_flags=CLOCK_FIELD(ClockU16,obj,0x4b8);
    out->options=CLOCK_FIELD(ClockU32,obj,0x4bc);
    out->object_step=CLOCK_FIELD(float,obj,0x1c);
    out->playback_rate=CLOCK_FIELD(float,obj,0x50c);
    out->nominal_increment=out->object_step*out->playback_rate;
    out->accumulator=CLOCK_FIELD(float,obj,0x4fc);
    out->sampled_frame=CLOCK_FIELD(float,obj,0x500);
    out->end_frame=CLOCK_FIELD(float,obj,0x504);
    out->loop_start=CLOCK_FIELD(float,obj,0x508);
    out->last_increment=CLOCK_FIELD(float,obj,0x4c8);
    out->mix_duration=CLOCK_FIELD(float,obj,0x4f0);
    out->mix_remaining=CLOCK_FIELD(float,obj,0x4f4);
    out->mix_weight=CLOCK_FIELD(float,obj,0x510);
    out->evaluation_from=CLOCK_FIELD(float,obj,0x514);
    out->evaluation_to=CLOCK_FIELD(float,obj,0x518);
    out->accumulator_held=(out->options&0x10)!=0;
    out->valid=__builtin_isfinite(out->object_step)
        && __builtin_isfinite(out->playback_rate)
        && __builtin_isfinite(out->nominal_increment)
        && __builtin_isfinite(out->accumulator)
        && __builtin_isfinite(out->sampled_frame)
        && __builtin_isfinite(out->end_frame)
        && __builtin_isfinite(out->loop_start)
        && __builtin_isfinite(out->last_increment)
        && __builtin_isfinite(out->mix_duration)
        && __builtin_isfinite(out->mix_remaining)
        && __builtin_isfinite(out->mix_weight)
        && __builtin_isfinite(out->evaluation_from)
        && __builtin_isfinite(out->evaluation_to);
    out->forward_supported=out->valid && out->slot!=65535u
        && out->object_step>=0 && out->playback_rate>=0
        && out->end_frame>0;
    return out->valid;
}
