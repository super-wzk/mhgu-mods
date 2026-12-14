/* The camera and charge readers export the JP96 water owner's state.
 * GU's land arc marker is a separate consumer, not a water aiming guide. */
#include "water_bow_camera_rules.h"
static WaterBowLocalCamera bow_local_camera;
static uint32_t bow_local_camera_owner;
static bool water_bow_host_aiming(uint32_t actor);
static bool water_bow_host_state(uint32_t actor) {
    return actor==s.actor && owned(actor) && private_action(actor) &&
        water_bow_active() && !forced(actor) &&
        u8(actor+0x1054)==s.area && water_bow_type(actor);
}
static bool water_bow_camera_pose(uint32_t camera) {
    uint32_t actor=read32(camera+0x85c);
    bool active=water_bow_host_state(actor) && water_bow_host_aiming(actor);
    if(bow_local_camera_owner!=actor){bow_local_camera=(WaterBowLocalCamera){0};bow_local_camera_owner=actor;}
    float position[3]={f32(actor+0x40),f32(actor+0x44),f32(actor+0x48)},eye[3],target[3];
    /* GU24E54: 998 is orbit distance, 994+9A4 is ordinary target height.
     * 9D8/9DC are the completed ordinary angles, after manual input. */
    water_bow_local_camera(&bow_local_camera,active,u16(camera+0x9d8),u16(camera+0x9dc),
        u16(actor+0xfec),bow.aim,f32(camera+0x1c)*.5f,position,
        f32(camera+0x998),f32(camera+0x994)+f32(camera+0x9a4),eye,target);
    if(!active)return false;
    memcpy((void*)(GB+camera+0x40),eye,12);memcpy((void*)(GB+camera+0x60),target,12);
    return true;
}
static bool water_bow_host_aiming(uint32_t actor) {
    /* JP22866F0 reads held R;286A194..1F8 produces common28 from that
     * same input. GU11B1DC8 instead uses land slots and3334's toggle latch.
     * Do not export the chooser's buffered previous-input window as a
     * camera hold after the physical shoulder has been released. */
    return (u8(actor+0x2749)&1) &&
        (bow.common[0]&(1u<<28));
}
static void water_bow_host_camera_aim_hook(Cpu *c) {
    /* Virtual1C4 is queried by220F8 to enter aim camera and26E84 to
     * retain/leave it. GUI11B7750 is not this predicate. */
    if(water_bow_host_state(c->r[0])) {
        /* JP2289A88 retains the water camera table while R is held. GU's
         * virtual1C4 selects the separate land close-camera26E84 instead. */
        c->r[0]=0;return;
    }
    original(c,MAIN+0x2a784c);
}
static void water_bow_host_common_hook(Cpu *c) {
    /*26EAC queries common28 again after virtual1C4 returned false.
     * Both readers must share the water owner, otherwise native held/toggle
     * input can re-enter or retain the close camera after a source exit. */
    if(c->r[1]==28 && water_bow_host_state(c->r[0])) {
        c->r[0]=c->r[14]==MAIN+0x26eb8?0:water_bow_host_aiming(c->r[0]);return;
    }
    original(c,MAIN+0x285e2c);
}
static void water_bow_camera_follow(uint32_t camera) {
    uint32_t actor=read32(camera+0x85c);
    if(!water_bow_host_state(actor) || !water_bow_host_aiming(actor))return;
    /* JP2286C04: camera pitch=-REC11C (body), not upper-body aim98.
     * JP2287268: target yaw=REC120+8000. Native ordinary camera performs
     * interpolation, collision and final view; no persistent eye override. */
    put32(camera+0x9e8,(uint16_t)-(int16_t)s.pitch);
    putf(camera+0x9f0,0);
    /* JP2286FE0/FF4 handles manual yaw before the R-follow branch. Native
     * GU255CC queries virtual2E8(3/4), GU285EE8 reads these bits at1434.
     * Preserve its yaw/timer when the player is turning the camera. */
    if(!(read32(actor+0x1434)&((1u<<3)|(1u<<4)))) {
        put32(camera+0x9ec,(uint16_t)(u16(actor+0xfec)+0x8000));
        putf(camera+0x9f4,0);
    }
}
static void water_bow_host_charge_hook(Cpu *c) {
    if(water_bow_host_state(c->r[0])) {c->r[0]=bow.charge.level;return;}
    original(c,MAIN+0x11b88cc);
}
static void water_bow_host_aim_hook(Cpu *c) {
    if(water_bow_host_state(c->r[0])) {
        /* GUI and camera share the source held-R owner. */
        c->r[0]=water_bow_host_aiming(c->r[0]);return;
    }
    original(c,MAIN+0x11b7750);
}
static void water_bow_host_guide_hook(Cpu *c) {
    if(water_bow_host_state(c->r[0])) {
        /* 456EE8 calls this for effect callbacks5..7, then2A740C modes6/7
         * and457764's GU land ballistic/terrain marker. Merely replacing
         * the rejected private slot with charge!=0 enabled that wrong path.
         * JP285516C requires held R+X, charge>=2 and285F25C; its water
         * branch2855670 creates selectors25..27 using REC B80/B90 instead.
         * The private water volume preview is now disabled at player request.
         * Keep the unrelated native land marker rejected as well. */
        c->r[0]=0;return;
    }
    original(c,MAIN+0x11b9568);
}
