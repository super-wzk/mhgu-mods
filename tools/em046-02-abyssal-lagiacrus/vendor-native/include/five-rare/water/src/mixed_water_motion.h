/* M001: source swimming, items and mapped reactions own integration.
 * GU mode2 still runs animation/ground callbacks around that integration.
 * Keep their model updates, but never integrate from their land position.
 * The scene solver remains authoritative after the source movement step. */
static struct { bool valid; unsigned area; float xyz[3]; } mixed_water_frame;
static bool mixed_water_motion_owned(uint32_t a) {
    if(a!=s.actor || !s.actor_valid || s.fault || forced(a) ||
       s.shore_clip || facility.lever || u8(a+0x1054)!=s.area)return false;
    unsigned group=u16(a+0x2506),slot=u16(a+0x250a);
    bool hurt=group==64 && (slot==26 || water_hurt_source(slot)!=~0u);
    bool guard=group==32 && (gs.native_guard_reaction || gl.native_guard_reaction || sns.native_guard_reaction || lance.native_guard_reaction || lbg.native_guard_reaction);
    return (s.swimming && (private_action(a) ||
        (s.native_item && water_item_action(a)) || s.native_carve || hurt || guard)) ||
        (s.reaction_pending && hurt);
}
static void mixed_water_frame_begin(uint32_t a) {
    mixed_water_frame.valid=mixed_water_motion_owned(a);
    mixed_water_frame.area=s.area;
    if(mixed_water_frame.valid) {
        memcpy(mixed_water_frame.xyz,(void*)(GB+a+0x40),12);
        memcpy(s.hurt_position,mixed_water_frame.xyz,12);
        s.hurt_position_ready=true;
    }
}
static bool mixed_water_frame_owned(uint32_t a) {
    return mixed_water_frame.valid && mixed_water_frame.area==s.area &&
        mixed_water_motion_owned(a);
}
static void mixed_water_integrate_hook(Cpu *c) {
    uint32_t a=c->r[0];
    bool source=mixed_water_frame_owned(a);
    if(source)memcpy((void*)(GB+a+0x40),mixed_water_frame.xyz,12);
    five_coast_resolve(a);
    original(c,MAIN+0x280428);
    five_coast_resolve(a);
    if(source) {
        memcpy(mixed_water_frame.xyz,(void*)(GB+a+0x40),12);
        /* Reuse the existing source-hurt collision-entry handoff. */
        memcpy(s.hurt_position,mixed_water_frame.xyz,12);
        s.hurt_position_ready=true;
    }
}
static void mixed_water_scene_end(uint32_t a) {
    /* A mapped reaction can first acquire water ownership inside dispatch.
     * Every scene result, including its first frame, must survive the later
     * independent29C368 callback. It is not a one-shot handoff. */
    if(!mixed_water_motion_owned(a))return;
    mixed_water_frame.valid=true;mixed_water_frame.area=s.area;
    memcpy(mixed_water_frame.xyz,(void*)(GB+a+0x40),12);
    memcpy(s.hurt_position,mixed_water_frame.xyz,12);
    s.hurt_position_ready=true;
}
