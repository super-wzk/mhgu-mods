/* Ceadeus underwater giant-monster far camera.
 *
 * 3U underwater baseline (0x101fdfb0 / 0x0228a2f8 / 0x02286a58):
 *   distance = 500.0f (all weapons/stances, never drops to GU's 360.0f crouch),
 *   target height = 70.0f, pitch limits = +/-0x3e94 (88.000488 deg).
 *
 * Giant-monster combat pull-back (only when swimming in Ceadeus combat areas
 * 1..3 with an active, living em058 in the same area, and neither movie/cutscene
 * action 13, dragonator camera, nor LBG/Bow precision aiming is active):
 *   smoothly blends over 45 frames (matching GU 0x24ff0 giant-camera ramp) to
 *   GU's far-view distance 740.0f (questcamera[0x31]) and height 120.0f
 *   (+50.0f above underwater 70.0f, matching GU's 170->220 far-view lift).
 * Consumed directly by GU cCamera via 0x1eadc (0x24fa4/0x24fcc/0x26770/0x267ac),
 * so scene 49/50 movie camera (0x1de34) and dragon.camera are never preempted. */
#ifndef WATER_GIANT_CAMERA_H
#define WATER_GIANT_CAMERA_H

#define WATER_BASE_CAMERA_DISTANCE 500.f
#define WATER_BASE_CAMERA_HEIGHT 70.f
#define WATER_GIANT_CAMERA_DISTANCE 740.f
#define WATER_GIANT_CAMERA_HEIGHT 120.f
#define WATER_CAMERA_PITCH_LIMIT (0x3e94*(360.f/65536.f))
#define WATER_GIANT_CAMERA_BLEND_FRAMES 45.f

static struct {
    float blend;
    bool active;
} giant_cam;

static void water_giant_camera_reset(void) {
    giant_cam.blend=0.f;
    giant_cam.active=false;
}

static bool water_giant_camera_should_engage(void) {
    if(five_facility_camera_active() || dragon.camera || !s.swimming || s.fault || !s.actor || s.area<1 || s.area>3)
        return false;
    if(water_lbg_type(s.actor) && water_lbg_active() && lbg.precision.active)
        return false;
    if(water_bow_type(s.actor) && water_bow_active() && bow.aim)
        return false;
    uint32_t manager=read32(MAIN+0x1851fe0);
    if(!manager || !span(manager+0x1c,40))return false;
    for(unsigned i=0;i<10;i++) {
        uint32_t e=read32(manager+0x1c+4*i);
        if(!e || !span(e,0xb600))continue;
        if(!u8(e+0xb5f9))continue;
        if((read32(e+0xb5f4)&65535u)!=58u)continue;
        if(u8(e+0x1054)!=s.area)continue;
        /* Yield immediately to scene 49 / scene 50 movie actions (category 13). */
        if(u8(e+0x73e0)==13u)return false;
        uint32_t rec=read32(e+0x1428);
        if(!rec || !span(rec+0x370,8))continue;
        int32_t hp=(int32_t)read32(rec+0x370);
        if(hp>0)return true;
    }
    return false;
}

static void water_giant_camera_tick(float tick) {
    if(!(tick>0.f) || !isfinite(tick))return;
    bool want=water_giant_camera_should_engage();
    giant_cam.active=want;
    float step=tick/WATER_GIANT_CAMERA_BLEND_FRAMES;
    if(want) {
        giant_cam.blend+=step;
        if(giant_cam.blend>1.f)giant_cam.blend=1.f;
    } else {
        giant_cam.blend-=step;
        if(giant_cam.blend<0.f)giant_cam.blend=0.f;
    }
}

static bool water_giant_camera_param(uint32_t parameter,float *out) {
    float t=giant_cam.blend;
    if(t<0.f)t=0.f;
    if(t>1.f)t=1.f;
    /* LBG/Bow aiming must never be zoomed out even during ramp-down. */
    if((water_lbg_type(s.actor) && water_lbg_active() && lbg.precision.active) ||
       (water_bow_type(s.actor) && water_bow_active() && bow.aim))
        t=0.f;
    if(parameter==0 || parameter==2) {
        *out=WATER_BASE_CAMERA_DISTANCE+(WATER_GIANT_CAMERA_DISTANCE-WATER_BASE_CAMERA_DISTANCE)*t;
        return true;
    }
    if(parameter==1 || parameter==3) {
        *out=WATER_BASE_CAMERA_HEIGHT+(WATER_GIANT_CAMERA_HEIGHT-WATER_BASE_CAMERA_HEIGHT)*t;
        return true;
    }
    if(parameter==0x1b || parameter==0x1c) {
        *out=WATER_CAMERA_PITCH_LIMIT;
        return true;
    }
    return false;
}

#endif

