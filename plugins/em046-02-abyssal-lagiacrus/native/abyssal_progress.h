/* Included after the 002 actor and guest-call helpers. A diagnostic must not
 * disable the next actor update, the interpreter, or the death executor. */
static void block(const char *why) {
    if (!fault_host_log || !ab.actor) return;
    if (ab.last_error == why && ab.updates - ab.error_update < 300) return;
    ab.last_error = why;
    ab.error_update = ab.updates;
    uint32_t a = ab.actor;
    fault_host_log("[WaterAbyssal] step failed actor=%08x update=%u state=%u phase=%u "
                   "request=%u/%u clip=%u frame=%.2f dt=%.3f script=%u/%u depth=%u cursor=%08x %s\n",
                   a, ab.updates, ab.state, ab.phase, u8(a+0x73e0), u8(a+0x73e1),
                   u16(a+0x4b4), f32(a+0x500), f32(a+0x1c), u8(a+0x72fc),
                   u8(a+0x72fd), u8(a+0x734c), u32(a+0x72f8), why);
}

static void report_decision(uint32_t a) {
    if (!fault_host_log || (ab.combat_cycles > 48 && ab.combat_cycles % 32)) return;
    fault_host_log("[WaterAbyssal] decision=%u update=%u completed=%u resumes=%u "
                   "script=%u/%u depth=%u cursor=%08x request=%u/%u shells=%u hp=%d\n",
                   ab.combat_cycles, ab.updates, ab.completions, ab.resumes,
                   u8(a+0x72fc), u8(a+0x72fd), u8(a+0x734c), u32(a+0x72f8),
                   u8(a+0x73e0), u8(a+0x73e1), ab.electrical_shells,
                   (int32_t)u32(ab.record+0x370));
}
