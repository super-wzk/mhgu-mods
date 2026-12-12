/* FU em55 M1: (1,4)/(1,5) alignment and (1,2)/(1,0) forward.
 * Transcribed from 09D1BCD0/BD60, 09AD9DD8/9EE0, 09D1BA90/B850.
 * This is a developer core, NOT installed in GU. Fields are values, not GU offsets.
 * Call only while this action owns execution; death/interruption stays outside.
 * Inputs: resolved target yaw, animation fields, and scaled LOCAL root Z from
 * 09ACD560's service boundary. This core never writes world position or advances
 * animation time. The adapter must supply each once per original logic update.
 * Alignment uses em55's exact tables (114,314,0,8192,0, clips), not the generic
 * helper's other table formats. Finite nonnegative speed with computed step
 * below 2^31 is the supported development domain; no inferred seconds ratio.
 */
typedef unsigned int u32;
typedef struct {
    u32 substate, pose, flags, object_flags, yaw, turn_target, rate, tracking, wake;
    float speed, remaining;
} FuQ3MotionState;
typedef struct {
    u32 low, suppress, play_flags, target_yaw;
    float current, scaled_root_z;
} FuQ3MotionInput;
typedef struct {
    int clip;
    u32 finished, idle_main, idle_sub, root_read, yaw_query;
} FuQ3MotionOutput;
typedef struct { u32 cached_kind; float distance; } FuQ3ForwardRequest;

static void motion_output(FuQ3MotionOutput *o) {
    o->clip = -1;
    o->finished = o->idle_main = o->idle_sub = o->root_read = o->yaw_query = 0;
}
static void motion_finish(FuQ3MotionState *s, FuQ3MotionOutput *o) {
    /* Real 09D1B1F0; action setter/substate reset happens outside this function. */
    s->speed = 1.0f; s->flags &= ~2u; s->wake = 1;
    s->pose = s->pose != 0;
    o->finished = 1; o->idle_sub = s->pose ? 1 : 2;
}

void shen_q3_forward_request(FuQ3MotionState *s, const FuQ3ForwardRequest *in) {
    /* 09D1A710 sub0/sub2 both dispatch to 09D1A760. Distance is supplied at
     * the PSP VFPU XZ-length boundary, not recomputed with a guessed metric. */
    s->speed = 1.0f;
    s->tracking = (in->cached_kind & 65535u) != 0;
    s->remaining = s->tracking ? in->distance : 500.0f;
}

void shen_q3_align_step(FuQ3MotionState *s, const FuQ3MotionInput *in,
                        FuQ3MotionOutput *o) {
    motion_output(o);
    if (s->substate == 0) {
        s->substate = 1; s->pose = in->low != 0;
        s->turn_target = in->target_yaw & 65535u; o->yaw_query = 1;
        u32 delta = (s->turn_target - s->yaw) & 65535u;
        o->clip = delta < 0x8000 ? (in->low ? 5 : 34) : (in->low ? 4 : 33);
        s->rate = 30;
        return;
    }
    if (s->substate != 1 || (in->suppress & 255u)) return;
    /* Preserve the original binary32 arithmetic order and truncation. */
    float amount = 8192.0f / ((314.0f - 114.0f) / 2.0f);
    amount = s->speed * amount;
    amount = (float)((s->rate & 255u) + 100u) * amount;
    amount = amount / 100.0f;
    u32 step = (u32)amount;
    u32 delta = (s->turn_target - (s->yaw & 65535u)) & 65535u;
    u32 close = ((delta + step) & 65535u) < (step << 1);
    if (!(in->play_flags & 1u)) {
        if (close) {
            s->object_flags &= ~0x20000u;
            motion_finish(s, o);
        } else {
            s->object_flags &= ~0x20000u;
            o->clip = delta < 0x8000 ? (in->low ? 5 : 34) : (in->low ? 4 : 33);
        }
        return;
    }
    /* Original 08864408 checks current >= marker, with suppression handled above. */
    if (!(in->current >= 114.0f && in->current < 314.0f)) return;
    if (close) s->yaw = s->turn_target;
    else if (delta < 0x8000) s->yaw = (s->yaw + step) & 65535u;
    else s->yaw = (s->yaw - step) & 65535u;
}

void shen_q3_forward_step(FuQ3MotionState *s, const FuQ3MotionInput *in,
                          FuQ3MotionOutput *o) {
    motion_output(o);
    if (s->substate == 0) {
        s->substate = 1; s->flags &= ~2u; s->pose = in->low != 0;
        o->clip = in->low ? 2 : 31; s->rate = 30;
        return;
    }
    if (s->substate != 1) return;
    if (s->tracking) {
        o->yaw_query = 1;
        u32 delta = ((in->target_yaw & 65535u) - s->yaw) & 65535u;
        /* Original stores a full word; do NOT normalize every write to u16. */
        if (delta < 0x8001u) s->yaw += delta < 0x40u ? delta : 0x40u;
        else if (delta < 0xffc1u) s->yaw -= 0x40u;
        else s->yaw += delta;
    }
    o->root_read = 1;
    s->remaining = s->remaining - in->scaled_root_z;
    if (s->remaining <= 0.0f) motion_finish(s, o);
}
