/* JP96 228A234/530/5E4/718/7A0. Called before GU26E64 ->26934
 * scene collision, never after the collision-resolved eye is returned. */
enum { SHORE_CAMERA_OFF, SHORE_CAMERA_CLIMB, SHORE_CAMERA_WATER, SHORE_CAMERA_LAND };
static struct {
    uint32_t camera,actor;
    unsigned hold,phase;
    float eye_y,target_y;
} shore_camera;

static void shore_camera_begin(uint32_t camera,uint32_t actor,bool eligible,bool water,bool climb) {
    if(!eligible || shore_camera.camera!=camera || shore_camera.actor!=actor) {
        memset(&shore_camera,0,sizeof shore_camera);
        shore_camera.camera=camera;shore_camera.actor=actor;
    }
    shore_camera.phase=SHORE_CAMERA_OFF;
    if(!eligible)return;
    shore_camera.eye_y=f32(camera+0x44);
    shore_camera.target_y=f32(camera+0x64);
    if(climb) {
        shore_camera.hold=9;shore_camera.phase=SHORE_CAMERA_CLIMB;
    } else if(water && shore_camera.hold>1) {
        --shore_camera.hold;shore_camera.phase=SHORE_CAMERA_WATER;
    } else if(!water && shore_camera.hold) {
        --shore_camera.hold;shore_camera.phase=SHORE_CAMERA_LAND;
    }
}

static void shore_camera_pose(uint32_t camera) {
    unsigned phase=shore_camera.phase;
    if(!phase)return;
    /* GU's explicit absolute-eye override owns its supplied position. It is
     * not identified with source P+C0=2 merely because both can bypass follow. */
    if(u8(camera+0x9b8))return;
    if(phase==SHORE_CAMERA_CLIMB) {
        uint32_t a=shore_camera.actor;
        float pitch=u16(camera+0x9d8)*(2*PI/65536);
        float yaw=u16(camera+0x9dc)*(2*PI/65536);
        float distance=f32(camera+0x998);
        /* Source rotates (0,170,distance) about X, then Y. GU normally
         * adds target height AFTER rotating (0,0,distance); not equivalent. */
        float z=170*sinf(pitch)+distance*cosf(pitch);
        putf(camera+0x40,f32(a+0x40)+z*sinf(yaw));
        putf(camera+0x44,f32(a+0x44)+170*cosf(pitch)-distance*sinf(pitch));
        putf(camera+0x48,f32(a+0x48)+z*cosf(yaw));
        putf(camera+0x60,f32(a+0x40));
        putf(camera+0x64,f32(a+0x44)+170);
        putf(camera+0x68,f32(a+0x48));
    } else if(phase==SHORE_CAMERA_WATER) {
        /* 228A274 restores the rotated offset Y to0, independently of
         * the ordinary swimming target's parameter-table height. */
        putf(camera+0x44,f32(camera+0x44)-f32(camera+0x994)-f32(camera+0x9a4));
    }
    float target_divisor=phase==SHORE_CAMERA_LAND?10:5;
    float eye_divisor=phase==SHORE_CAMERA_LAND?10:3;
    putf(camera+0x64,shore_camera.target_y+(f32(camera+0x64)-shore_camera.target_y)/target_divisor);
    putf(camera+0x44,shore_camera.eye_y+(f32(camera+0x44)-shore_camera.eye_y)/eye_divisor);
}
