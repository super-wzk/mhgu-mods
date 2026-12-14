/* JP2289F54..228A804 ordinary water pose. Input/target authority, special
 * descriptors, action transitions and external cues have separate owners. */
#ifndef WATER_LBG_CAMERA_POSE_H
#define WATER_LBG_CAMERA_POSE_H
#include <math.h>
#include <stdint.h>
#include "../build/weapon-lightbowgun/motion-development/water_lbg_camera_data.h"
typedef struct {
    uint16_t pitch,yaw,additive;
    unsigned water_stage;
} WaterLbgCameraPose;
static inline uint16_t water_lbg_camera_smooth(uint16_t current,uint16_t desired,unsigned shift) {
    /* Source227FF98 uses arithmetic shift, including negative differences. */
    int delta=(int16_t)(desired-current);
    int step=delta>=0?delta/(1<<shift):-((-delta+(1<<shift)-1)/(1<<shift));
    return (uint16_t)(current+step);
}
static inline void water_lbg_camera_place(const WaterLbgCameraPose *c,const float root[3],
    float eye[3],float target[3]) {
    float pitch=(uint16_t)(c->pitch+c->additive)*(6.2831853071795864769f/65536.f);
    float yaw=c->yaw*(6.2831853071795864769f/65536.f);
    float y=-sinf(pitch)*WATER_LBG_CAMERA_DISTANCE;
    float z=cosf(pitch)*WATER_LBG_CAMERA_DISTANCE;
    float desired_eye[]={root[0]+sinf(yaw)*z,root[1]+y,root[2]+cosf(yaw)*z};
    eye[0]=desired_eye[0];eye[2]=desired_eye[2];
    eye[1]+=(desired_eye[1]-eye[1])/WATER_LBG_CAMERA_Y_FACTOR;
    target[0]=root[0];target[2]=root[2];
    target[1]+=(root[1]+WATER_LBG_CAMERA_HEIGHT-target[1])/WATER_LBG_CAMERA_Y_FACTOR;
}
static inline void water_lbg_camera_pose(WaterLbgCameraPose *c,uint16_t *desired_pitch,
    uint16_t desired_yaw,uint16_t desired_additive,const float root[3],
    float eye[3],float target[3]) {
    c->pitch=water_lbg_camera_smooth(c->pitch,*desired_pitch,2);
    c->yaw=water_lbg_camera_smooth(c->yaw,desired_yaw,2);
    c->additive=water_lbg_camera_smooth(c->additive,desired_additive,5);
    /* JP's first water update resets the angle after interpolation and
     * before rotating the eye. 0xF000 is -4096, not decimal -1000. */
    if(!c->water_stage){c->water_stage=1;c->pitch=*desired_pitch=0xf000;}
    water_lbg_camera_place(c,root,eye,target);
}
#endif
