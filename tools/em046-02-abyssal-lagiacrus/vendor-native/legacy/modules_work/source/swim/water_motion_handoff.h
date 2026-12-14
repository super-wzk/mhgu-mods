/* Reuse M001's source-position handoff across GU's land callbacks.
 * Keep source integration and the actual scene correction in their order. */
static struct { bool valid; unsigned area; float xyz[3]; } water_motion_frame;
static bool water_motion_owned(uint32_t a) {
    if(a!=s.actor || !s.actor_valid || s.fault || forced(a) ||
       s.camp_return_pending || dragon.lever || u8(a+0x1054)!=s.area)return false;
    unsigned group=u16(a+0x2506),slot=u16(a+0x250a);
    bool hurt=group==64 && (slot==26 || water_hurt_source(slot)!=~0u);
    bool faint=group==256 && (slot<=4 || slot==10) && s.area>=1 && s.area<=3;
    bool guard=group==32 && (gs.native_guard_reaction || gl.native_guard_reaction ||
        sns.native_guard_reaction || lance.native_guard_reaction || lbg.native_guard_reaction);
    return (s.swimming && (private_action(a) ||
        (s.native_item && water_item_action(a)) || s.native_carve || hurt || faint || guard)) ||
        (s.reaction_pending && (hurt || faint)) || (s.faint_active && faint);
}
static void water_motion_frame_begin(uint32_t a) {
    water_motion_frame.valid=water_motion_owned(a);
    water_motion_frame.area=s.area;
    if(water_motion_frame.valid) {
        memcpy(water_motion_frame.xyz,(void*)(GB+a+0x40),12);
        memcpy(s.hurt_position,water_motion_frame.xyz,12);
        s.hurt_position_ready=true;
    }
}
static bool water_motion_frame_owned(uint32_t a) {
    return water_motion_frame.valid && water_motion_frame.area==s.area && water_motion_owned(a);
}
static void water_motion_integrate_hook(Cpu *c) {
    uint32_t a=c->r[0];
    bool source=water_motion_frame_owned(a);
    if(source)memcpy((void*)(GB+a+0x40),water_motion_frame.xyz,12);
    original(c,MAIN+0x280428);
    if(source) {
        memcpy(water_motion_frame.xyz,(void*)(GB+a+0x40),12);
        memcpy(s.hurt_position,water_motion_frame.xyz,12);
        s.hurt_position_ready=true;
    }
}
static void water_motion_scene_end(uint32_t a) {
    /* Also publish the first scene result of a newly mapped reaction. */
    if(!water_motion_owned(a))return;
    water_motion_frame.valid=true;water_motion_frame.area=s.area;
    memcpy(water_motion_frame.xyz,(void*)(GB+a+0x40),12);
    memcpy(s.hurt_position,water_motion_frame.xyz,12);
    s.hurt_position_ready=true;
}
