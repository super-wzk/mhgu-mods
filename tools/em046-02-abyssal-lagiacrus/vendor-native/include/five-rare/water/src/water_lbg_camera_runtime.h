#include "water_lbg_surface.h"
/* JP2289A88 selects the ordinary water camera independently of drawn state.
 * Weapon cancellation must not stop this camera, then resurrect a stale pose
 * when1085 starts again. Event/dragon cameras remain outside24E54's scope. */
static bool water_lbg_camera_owns(uint32_t camera) {
    return !facility_camera.active && water_camera_actor &&
        water_lbg_type(water_camera_actor) &&
        read32(camera+0x85c)==water_camera_actor && lbg.pose_camera==camera;
}
/* JP227E4CC passes filter4 to2135D4C. The scene query collects2014, but
 *2135930..938 selects contacts using the original caller's4. In this pinned
 * map those contacts are the existing flat class4 water polygons, not the
 * ordinary floor. Never reinterpret4 as GU181440's native query mask.
 * This final consumer adds equal deltas after collision, leaving its result. */
static void water_lbg_shot_camera_final(Cpu *c) {
    if(c->r[14]!=MAIN+0x220a8 || !lbg.camera_shot.active)return;
    if(!s.actor_valid || !s.swimming || lbg.camera_shot_actor!=s.actor ||
       lbg.camera_shot_area!=s.area) {
        lbg.camera_shot.active=false;return;
    }
    uint32_t camera=c->r[0];
    water_lbg_camera_shot_tick(&lbg.camera_shot,f32(camera+0x1c)*.5f);
    if(!lbg.camera_shot.active || facility_camera.active || s.fault ||
       read32(camera+0x85c)!=s.actor)return;
    float eye[3],target[3],ground=0;
    for(unsigned k=0;k<3;k++) {
        eye[k]=f32(camera+0x40+4*k);target[k]=f32(camera+0x60+4*k);
    }
    bool hit=water_lbg_surface_at(s.area,eye[0],eye[2],&ground);
    if(water_lbg_camera_shot_apply(&lbg.camera_shot,1,hit,ground,eye,target))
        for(unsigned k=0;k<3;k++) {
            putf(camera+0x40+4*k,eye[k]);putf(camera+0x60+4*k,target[k]);
        }
}
/* Called only inside GU's ordinary24E54 pose owner. Its final virtual58
 * dispatch enters26E64 ->26934; install the source pose BEFORE that collision
 * consumer, never at22350 after collision or over an event-camera pose. */
static void water_lbg_camera_capture(uint32_t camera) {
    lbg.camera_input_seen=false;
    if(lbg.pose_camera!=camera || lbg.pose_area!=s.area) {
        lbg.pose_camera=camera;lbg.pose_area=s.area;
        lbg.pose=(WaterLbgCameraPose){.pitch=u16(camera+0x9e0),.yaw=u16(camera+0x9e4)};
        lbg.camera=(WaterLbgCamera){.mode=-1,.delay=3};
        lbg.camera_input_clock=lbg.pose_clock=0;
        lbg.camera_pending_controls=0;
        water_lbg_zoom_restart(&lbg.precision.zoom);
    }
    /* Preserve source desired angles across GU's ordinary generator. Its
     * land follow/automatic camera may write9E8/9EC after255CC. Only an
     * explicit L recenter below may import native target-camera endpoints. */
    lbg.camera.pitch=u16(camera+0x9e8);lbg.camera.yaw=u16(camera+0x9ec);
    lbg.pose_clock+=f32(camera+0x1c)*.5f;
    lbg.pose_steps=(unsigned)lbg.pose_clock;
    lbg.pose_clock-=(float)lbg.pose_steps;
    for(unsigned k=0;k<3;k++) {
        lbg.camera_eye[k]=f32(camera+0x40+4*k);
        lbg.camera_target[k]=f32(camera+0x60+4*k);
    }
}
/* GU255CC remains the carrier for its A30 axis flags and 9F0/9F4 timers.
 * Its land angle increments are replaced at the same call site, before
 *25B3C can consume those flags. Input is the REAL285EE8 control domain;
 * the weapon direction tokens and the control6 aim veto do not enter here.
 * This owns ordinary, unrestricted input and source-default follow. JP's
 * default option7 is generated from101FD9D7; GU speed65 is not that option.
 * Source collision slowdown and the precision-camera owner are separate. */
static void water_lbg_camera_manual_hook(Cpu *c) {
    uint32_t camera=c->r[0],invert=c->r[1];
    bool own=water_lbg_camera_owns(camera);
    uint16_t pitch=0,yaw=0;
    uint32_t controls=0;
    if(own) {
        pitch=u16(camera+0x9e8);yaw=u16(camera+0x9ec);
        controls=u32(water_camera_actor+0x1434)&0x1e;
    }
    /* Reuse the established M001 inner-hook chain, leaving any outer layer
     * untouched. Source-owned LBG still uses the native side-effect carrier;
     * host mouse angles must not enter its 3U camera state. */
    if(!own && lbg_manual_previous) {
        c->pc=lbg_manual_previous;lbg_runtime_dispatch(c);
    } else original(c,MAIN+0x255cc);
    if(!own) {
        if(lbg.pose_camera==camera) {
            lbg.camera_input_clock=0;lbg.camera_pending_controls=0;
        }
        return;
    }
    lbg.camera_input_seen=true;
    if(lbg.precision.active) {
        /* Retain the native carrier's non-angle side effects, while E00's
         * source camera owns both view axes. Never enter GU land scope. */
        put32(camera+0x9e8,pitch);put32(camera+0x9ec,yaw);
        lbg.camera_input_clock=0;lbg.camera_pending_controls=0;return;
    }
    lbg.camera.pitch=pitch;lbg.camera.yaw=yaw;
    lbg.camera.invert=(uint8_t)(((invert&1)<<1)|((invert&2)>>1));
    /* Remember a sub-tick tap and the latest nonzero direction per axis.
     * Clear each sampled tap after one source update; released input must
     * not become a held direction during low-FPS catch-up updates. */
    if(controls&6)lbg.camera_pending_controls=(lbg.camera_pending_controls&~6u)|(controls&6);
    if(controls&0x18)lbg.camera_pending_controls=(lbg.camera_pending_controls&~0x18u)|(controls&0x18);
    uint32_t observed=lbg.camera_pending_controls;
    lbg.camera_input_clock+=f32(camera+0x1c)*.5f;
    while(lbg.camera_input_clock>=1.f) {
        uint32_t sampled=controls|lbg.camera_pending_controls;
        WaterLbgCameraInput i={.tokens=(1u<<9)|
            ((sampled&2)?1u<<2:0)|((sampled&4)?1u<<4:0)|
            ((sampled&8)?1u<<6:0)|((sampled&16)?1u<<8:0),
            .manual_allowed=true,.pitch_tick=1,.yaw_tick=1,.hold_tick=1,
            .body_yaw=u16(water_camera_actor+0xfec),
            .follow_option=WATER_LBG_CAMERA_FOLLOW_DEFAULT};
        WaterLbgCameraOwner owner=water_lbg_input_owner(lbg.common29 || lbg.previous_common29);
        water_lbg_camera_mode(&lbg.camera,water_lbg_camera_follow_allowed(owner),owner.group);
        water_lbg_camera_pitch(&lbg.camera,i);
        water_lbg_camera_yaw(&lbg.camera,i);
        lbg.camera_pending_controls=0;lbg.camera_input_clock-=1.f;
    }
    put32(camera+0x9e8,(uint16_t)lbg.camera.pitch);
    put32(camera+0x9ec,(uint16_t)lbg.camera.yaw);
    /* A latched short tap must also exclude a simultaneous native L snap. */
    if(observed&6)put32(camera+0xa30,u32(camera+0xa30)|1);
    if(observed&0x18)put32(camera+0xa30,u32(camera+0xa30)|2);
}
/*24E54 calls25D30 immediately after25B3C's L/target recenter. Preserve that
 * explicit input, including264DC's checked target endpoint, before2619C
 * can apply a GU automatic camera. A30 suppresses L when an axis is owned. */
static void water_lbg_camera_recenter(uint32_t camera) {
    if(!water_lbg_camera_owns(camera) || lbg.precision.active)return;
    uint32_t controls=u32(water_camera_actor+0x1434);
    if((controls&((1u<<0)|(1u<<24))) && !u32(camera+0xa30) &&
       !(u8(camera+0x4f8) && u8(camera+0x4f9))) {
        lbg.camera.pitch=u16(camera+0x9e8);lbg.camera.yaw=u16(camera+0x9ec);
    }
    put32(camera+0x9e8,(uint16_t)lbg.camera.pitch);
    put32(camera+0x9ec,(uint16_t)lbg.camera.yaw);
}
static void water_lbg_camera_collision_hook(Cpu *c) {
    uint32_t camera=c->r[0];
    if(water_lbg_camera_owns(camera)) {
        float root[3];
        for(unsigned k=0;k<3;k++)root[k]=f32(water_camera_actor+0x40+4*k);
        uint16_t pitch=(uint16_t)lbg.camera.pitch;
        if(lbg.precision.active) {
            uint16_t body[]={u16(water_camera_actor+0xfe8),u16(water_camera_actor+0xfec),
                u16(water_camera_actor+0xff0)};
            water_lbg_precision_pose(body,lbg.aim_tilt,root,lbg.camera_eye,lbg.camera_target);
            if(!lbg.precision_camera_owned) {
                lbg.precision_fov_before=f32(camera+0x3c);lbg.precision_camera_owned=true;
                lbg.precision_camera=camera;
            }
            uint16_t raw=lbg.aim_dpad_actor==water_camera_actor?
                lbg.aim_dpad:u16(water_camera_actor+0x13f4);
            unsigned controls=water_lbg_zoom_controls(raw,u32(water_camera_actor+0x13fc));
            bool blocked=lbg.camera_control_blocked || lbg.hbg_ammo_menu ||
                f32(water_camera_actor+0x1464)>0 || u32(water_camera_actor+0x1470)!=0;
            water_lbg_zoom_advance(&lbg.precision.zoom,controls,f32(camera+0x1c)*.5f,blocked);
            putf(camera+0x3c,water_lbg_zoom_fov(&lbg.precision.zoom));
        } else {
        if(lbg.precision_camera_owned){putf(camera+0x3c,lbg.precision_fov_before);lbg.precision_camera_owned=false;}
        for(unsigned n=0;n<lbg.pose_steps;n++)
            water_lbg_camera_pose(&lbg.pose,&pitch,(uint16_t)lbg.camera.yaw,0,root,
                lbg.camera_eye,lbg.camera_target);
        /* JP228A7B0..7F0 places the eye/target from the current root. Only
         * integer angle smoothing runs at source30Hz: retaining last frame's
         * endpoints between ticks makes a moving actor judder at host FPS.
         * The executed ordinary descriptor's Y divisor is exactly1. */
        if(!lbg.pose_steps)
            water_lbg_camera_place(&lbg.pose,root,lbg.camera_eye,lbg.camera_target);
        put32(camera+0x9e8,pitch);
        put32(camera+0x9ec,(uint16_t)lbg.camera.yaw);
        put32(camera+0x9e0,lbg.pose.pitch);put32(camera+0x9e4,lbg.pose.yaw);
        put32(camera+0x9d8,(uint16_t)(lbg.pose.pitch+lbg.pose.additive));
        put32(camera+0x9dc,lbg.pose.yaw);
        }
        for(unsigned k=0;k<3;k++) {
            putf(camera+0x40+4*k,lbg.camera_eye[k]);
            putf(camera+0x60+4*k,lbg.camera_target[k]);
        }
        putf(camera+0x994,WATER_LBG_CAMERA_HEIGHT);
        putf(camera+0x998,WATER_LBG_CAMERA_DISTANCE);
    }
    original(c,MAIN+0x26e64);
}
