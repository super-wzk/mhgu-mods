/* FU Fortress stage14 q3 (09D29800), isolated developer rule core.
 * No GU memory, clock, displacement, action completion or interrupt ownership.
 * Target kind2/table1/P2 must be resolved/refreshed before the first decision.
 * Input distance is a finite, nonnegative binary32 XZ distance supplied by the
 * adapter. The original PSP VFPU distance calculation is NOT implemented here.
 */
#include "fu_script_control.c"

enum { FU_Q3_RETURN = 0, FU_Q3_MOVE = 1, FU_Q3_IDLE = 2 };
typedef struct { u32 q, sequence; } FuQ3State;
typedef struct { u32 active, after_movement; float distance; } FuQ3Input;
typedef struct { u32 continuation, arrived; } FuQ3Decision;
typedef struct { u32 pose, part; } FuQ3Move;
typedef struct { u32 request, main, sub, done; } FuQ3Request;

void shen_q3_decide(FuQ3State *s, const FuQ3Input *in, FuQ3Decision *out) {
    u32 active = shen_script_active(in->active);
    out->arrived = in->distance <= 500.0f;
    out->continuation = FU_Q3_RETURN;
    /* set_var8 uses species setter 09D20C90, gated by +6DB. */
    if (out->arrived && active) s->q = 4;
    if (in->after_movement) return; /* 09D2981A: never step +322 here. */
    if (!out->arrived) {
        out->continuation = FU_Q3_MOVE;
    } else if (active) {
        FuScriptControl script = {0};
        script.sequence = s->sequence;
        shen_script_step2(&script);
        s->sequence = script.sequence;
    } else {
        out->continuation = FU_Q3_IDLE; /* ret[3], not a guessed q increment. */
    }
}

/* ret[0] tests pose ONCE, before the alignment request. Keep its branch across
 * both resumptions even if the pose field changes during the first action.
 */
void shen_q3_move_begin(FuQ3Move *s, u32 pose) { s->pose = pose; s->part = 0; }

/* One call represents one enter opcode, not one frame. Both opcodes yield even
 * when active=0 suppresses the action request. The owner must resume through the
 * real script/action-completion path; do not call twice in a GU update loop.
 * Refresh active at each resumption. Stop calling this core after interruption
 * or loss of ownership; it does not replace death/interrupt dispatch.
 */
void shen_q3_move_next(FuQ3Move *s, u32 active, FuQ3Request *out) {
    out->request = out->main = out->sub = 0;
    out->done = s->part >= 2;
    if (out->done) return;
    out->main = 1;
    out->sub = shen_forward_action(s->pose, s->part);
    out->request = shen_script_active(active);
    s->part++;
}
