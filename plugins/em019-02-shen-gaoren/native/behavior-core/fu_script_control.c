/* ULUS-10391 script control subset. Pure developer core, no GU memory writes.
 * One begin/end pair corresponds to one original script-tick invocation.
 * Addresses below identify evidence, never GU pointers or a real-time rate.
 * This is not a complete FU VM or a replacement for its interrupt selector.
 */
typedef unsigned int u32;
typedef struct { int wait; u32 wake, context, pc[4], sequence, active; } FuScriptControl;
typedef struct { u32 kind, table, point, q, request, main, sub; } FuOpening;

/* 09AD8378: reaching zero in the decrement branch does NOT dispatch yet. */
u32 shen_script_tick_begin(FuScriptControl *s) {
    int wait = (short)s->wait;
    if (wait > 0) { s->wait = wait - 1; return 0; }
    return (s->wake & 255u) != 0;
}
/* Call after the dispatched VM returns, including if it wrote wake again. */
void shen_script_tick_end(FuScriptControl *s) { s->wake = 0; }

/* 09AB7490/09AB74D0 priority; PCs here are caller-owned opaque tokens. */
u32 shen_script_pc_slot(u32 context) {
    if (context & 0x20u) return 1;
    if (context & 0x10u) return 2;
    if (context & 1u) return 3;
    return 0;
}
u32 shen_script_pc_load(const FuScriptControl *s) {
    return s->pc[shen_script_pc_slot(s->context)];
}
void shen_script_pc_save(FuScriptControl *s, u32 pc) {
    s->pc[shen_script_pc_slot(s->context)] = pc;
}
/* Opcode67 predicate only. Nested bytecode traversal remains native-only. */
u32 shen_script_active(u32 active) { return (active & 255u) != 0; }
/* 09AC4518 (opcode84): this operation itself does not draw randomness. */
void shen_script_step2(FuScriptControl *s) {
    s->sequence = (s->sequence + 1u) & 65535u;
}
/* Original q0 bytecode 09D297F0: selection, NOT combo completion or movement.
 * Caller retains the paused continuation until the behavior actually finishes.
 */
void shen_opening_select(u32 active, u32 previous_q, FuOpening *out) {
    out->kind = 2; out->table = 1; out->point = 5;
    /* Original species setter 09D20C90 preserves q if +6DB is zero. */
    out->q = shen_script_active(active) ? 3u : (previous_q & 255u);
    out->request = shen_script_active(active); out->main = 3; out->sub = 0;
}
/* ret[0] 09D29DB0. part=0 alignment, part=1 forward action. No timing implied. */
u32 shen_forward_action(u32 pose, u32 part) {
    return pose == 0 ? (part == 0 ? 4u : 2u) : (part == 0 ? 5u : 0u);
}
