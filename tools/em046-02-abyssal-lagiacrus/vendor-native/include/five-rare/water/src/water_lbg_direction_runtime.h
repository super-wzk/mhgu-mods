#include "water_lbg_direction.h"
typedef struct {
    uint32_t pitch,yaw,roll,tilt;
} WaterLbgNativePoseSaved;
static bool water_lbg_direction_owned(uint32_t actor) {
    return owned(actor) && water_lbg_active() && water_lbg_type(actor);
}
static WaterLbgNativePoseSaved water_lbg_native_pose_install(uint32_t actor,bool muzzle) {
    WaterLbgNativePoseSaved saved={u32(actor+0x2ee0),u32(actor+0x2ee4),
        u32(actor+0x2ee8),u32(actor+0x14b8)};
    /* These GU values are animation-derived and ground-clamped by2E94BC.
     * Consumers subtract2EDA/2EDC. Install the source body orientation at
     * that subtraction boundary; never mistake2EE0 for source body pitch.
     * Muzzle geometry follows body roll;28A7360's projectile roll is zero. */
    put32(actor+0x2ee0,(uint16_t)(u16(actor+0x2eda)+u16(actor+0xfe8)));
    put32(actor+0x2ee4,u16(actor+0xfec));
    put32(actor+0x2ee8,(uint16_t)(u16(actor+0x2edc)+(muzzle?u16(actor+0xff0):0)));
    putf(actor+0x14b8,(float)lbg.aim_tilt);
    return saved;
}
static void water_lbg_native_pose_restore(uint32_t actor,WaterLbgNativePoseSaved saved) {
    put32(actor+0x2ee0,saved.pitch);put32(actor+0x2ee4,saved.yaw);
    put32(actor+0x2ee8,saved.roll);put32(actor+0x14b8,saved.tilt);
}
static void water_lbg_direction_hook(Cpu *c) {
    uint32_t actor=c->r[0],out=c->r[1],kind=c->r[2];
    if(!water_lbg_direction_owned(actor)){original(c,MAIN+0x2a740c);return;}
    WaterLbgNativePoseSaved saved=water_lbg_native_pose_install(actor,false);
    bool ordinary=water_lbg_native_ordinary_direction(kind);
    if(ordinary)putf(actor+0x14b8,0);
    original(c,MAIN+0x2a740c);
    if(ordinary)put32(out,(uint16_t)(u16(out)+water_lbg_direction_tilt(lbg.aim_tilt)));
    water_lbg_native_pose_restore(actor,saved);
    /* This is the base direction at470450. GU's subsequent spread,
     * velocity, special projectile update and collision remain native. */
}
static void water_lbg_muzzle_hook(Cpu *c) {
    uint32_t actor=c->r[0];
    uint32_t fn=MAIN+(water_hbg_type(actor)?0x11891fc:0x1195e38);
    if(!water_lbg_direction_owned(actor)){original(c,fn);return;}
    WaterLbgNativePoseSaved saved=water_lbg_native_pose_install(actor,true);
    original(c,fn);
    water_lbg_native_pose_restore(actor,saved);
}
