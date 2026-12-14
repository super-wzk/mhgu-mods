/* JP96 scm014 mode0: ordered volumes, authored follow, 228B02C/108/1A8.
 * Reuse the shoreline adapter's GU virtual+58 boundary, before scene collision.
 * All scm014 records share distance/height/pitch; only yaw transitions. */
#include "tainted_camp_camera_data.h"
static struct {
    uint32_t camera,actor;
    int region,goal;
    unsigned phase;
    bool pending;
    float yaw,start_yaw,remaining;
} camp_camera={.region=-1,.goal=-1};
static uint32_t camp_follow_camera;

static int camp_camera_region(float x,float y,float z) {
    for(unsigned i=0;i<sizeof camp_camera_records/sizeof camp_camera_records[0];i++) {
        const CampCameraRecord *r=camp_camera_records+i;
        if(y<r->base_y || y>=r->base_y+r->height)continue;
        bool inside=true;
        for(unsigned j=0;j<4;j++) {
            const float *a=r->points[j],*b=r->points[(j+1)%4];
            /* 2123C74: oriented edges include zero; upper Y is exclusive. */
            if((b[1]-a[1])*(x-a[0])-(z-a[1])*(b[0]-a[0])<0)inside=false;
        }
        if(inside)return (int)i;
    }
    return -1;
}

static void camp_camera_begin(uint32_t camera,uint32_t actor,bool eligible) {
    int region=eligible?camp_camera_region(f32(actor+0x40),f32(actor+0x44),f32(actor+0x48)):-1;
    if(!eligible || region<0 || camp_camera.camera!=camera || camp_camera.actor!=actor) {
        memset(&camp_camera,0,sizeof camp_camera);
        camp_camera.region=-1;camp_camera.goal=-1;
        camp_camera.camera=camera;camp_camera.actor=actor;
    }
    if(region<0)return;
    const CampCameraRecord *r=camp_camera_records+region;
    if(camp_camera.region<0) {
        camp_camera.yaw=r->yaw;camp_camera.goal=region;
    } else if(region!=camp_camera.region) {
        if(camp_camera.phase==2)camp_camera.pending=true;
        else {
            camp_camera.remaining=(float)(r->duration-1);
            camp_camera.phase=1;
        }
    }
    camp_camera.region=region;
    if(camp_camera.phase) {
        if(camp_camera.phase==1) {
            camp_camera.start_yaw=camp_camera.yaw;
            camp_camera.goal=region;camp_camera.phase=2;
        }
        float t=camp_camera.remaining/(float)camp_camera_records[camp_camera.goal].duration;
        /* 228B108 calls powf(2*t,2) /2, reflected above the midpoint. */
        float weight=t<.5f?2*t*t:1-2*(1-t)*(1-t);
        /* 227E078..0D0 links state+5C to camera+8E4; 227EE1C..30
         * produces that clock as camera+1C * .5, not the base tick. */
        camp_camera.remaining-=f32(camera+0x1c)*.5f;
        bool done=camp_camera.remaining<=0;
        int goal=camp_camera.pending && !done?camp_camera.goal:region;
        camp_camera.yaw=camp_camera.start_yaw*weight+camp_camera_records[goal].yaw*(1-weight);
        if(done) {camp_camera.phase=0;camp_camera.pending=false;}
        if(camp_camera.pending) {
            camp_camera.pending=false;
            camp_camera.start_yaw=camp_camera.yaw;camp_camera.goal=region;
            camp_camera.remaining=(float)(r->duration-1);camp_camera.phase=2;
        }
    }
}

static void camp_camera_pose(uint32_t camera) {
    if(camp_camera.region<0 || u8(camera+0x9b8))return;
    const CampCameraRecord *r=camp_camera_records+camp_camera.region;
    /* Source float angle -> integer table angle uses +.5 then truncate. */
    uint16_t pitch=(uint16_t)(int)(r->pitch*(65536.f/360.f)+.5f);
    uint16_t yaw=(uint16_t)(int)(camp_camera.yaw*(65536.f/360.f)+.5f);
    float px=pitch*(2*PI/65536),py=yaw*(2*PI/65536);
    uint32_t a=camp_camera.actor;
    float x=f32(a+0x40),y=f32(a+0x44)+r->target_height,z=f32(a+0x48);
    float horizontal=r->distance*cosf(px);
    putf(camera+0x40,x+horizontal*sinf(py));
    putf(camera+0x44,y-r->distance*sinf(px));
    putf(camera+0x48,z+horizontal*cosf(py));
    putf(camera+0x60,x);putf(camera+0x64,y);putf(camera+0x68,z);
    /* Keep GU's camera-relative movement/next-update angles in the same view. */
    put32(camera+0x9d8,pitch);put32(camera+0x9e0,pitch);put32(camera+0x9e8,pitch);
    put32(camera+0x9dc,yaw);put32(camera+0x9e4,yaw);put32(camera+0x9ec,yaw);
}
