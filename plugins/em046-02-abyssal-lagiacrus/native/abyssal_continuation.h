/* 3U 25B5734 -> 25B5588 -> 25A3F18. Keep the engine's current request
 * as the owner until its water rest is accepted and think is requested. */
enum { FINISH_NONE, FINISH_REST, FINISH_THINK };

static void remember_completion(uint32_t a, unsigned step) {
    ab.finishing_pair = u16(a + 0x73e0);
    ab.finishing_serial = u16(a + 0x73e8);
    ab.continuation = step;
}

static bool source_complete(void) {
    uint32_t a = ab.actor, result = 0;
    if (ab.continuation != FINISH_THINK) {
        remember_completion(a, FINISH_REST);
        if (!invoke(0xbc8b0,a,2,0,0,&result) || !invoke(0x816d0,a,0,0,0,&result))
            return false;
        unsigned action = result && (u8(ab.record+0x1a8) & 0x40) ? 5 : 4;
        uint32_t args[] = {a,0,action,2,0};
        if (!call(0x76154,args,5,NULL,0,&result) || u8(a+0x73e0) != 0 ||
            u8(a+0x73e1) != action) return false;
        ab.state = AB_SOURCE_REST;
        ab.phase = 0;
        ab.rest_action = action;
        remember_completion(a, FINISH_THINK);
    }
    if (!invoke(0x82510,a,0,0,0,&result) || !u8(a+0x72f0)) return false;
    ab.continuation = FINISH_NONE;
    ab.resumes++;
    event("water rest accepted and native think requested");
    return true;
}

static bool resume_completion(uint32_t a) {
    /* A new request (including a second reaction of the same kind) owns
     * this update. Never replace it with a stale rest or a second decision. */
    if (u16(a+0x73e0) != ab.finishing_pair || u16(a+0x73e8) != ab.finishing_serial ||
        (int32_t)u32(ab.record+0x370) <= 0) {
        ab.continuation = FINISH_NONE;
        return false;
    }
    if (!source_complete()) block("water completion pending");
    return true;
}
