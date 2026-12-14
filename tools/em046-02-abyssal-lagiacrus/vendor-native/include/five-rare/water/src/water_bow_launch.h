/* JP96 27F7DC0 ordinary-arrow birth, using the actual selector8 world matrix.
 * The source underwater aim branch replaces the matrix pitch, while yaw is
 * owner REC120 plus per-arrow spread. No camera or hunter-origin substitute.
 */
#ifndef WATER_BOW_LAUNCH_H
#define WATER_BOW_LAUNCH_H
#include "water_bow_flight.h"

typedef struct {
    float matrix[16];
    uint16_t pitch,yaw;
    int8_t aim;
    bool underwater;
} WaterBowOrigin;
typedef struct {
    float position[3];
    uint16_t pitch,yaw,roll;
    int8_t aim;
} WaterBowSpecialOrigin;

static inline uint16_t water_bow_aim_pitch(uint16_t body,int8_t aim) {
    float degrees=(aim<0?-0.30000001192092896f:-0.44999998807907104f)*(float)aim;
    float scaled=degrees*65536.f;
    float turns=scaled/360.f;
    uint16_t offset=(uint16_t)(int32_t)(turns+.5f);
    return (uint16_t)(body+offset);
}

static inline void water_bow_launch_ordinary(WaterBowFlight *f,const WaterBowOrigin *o,
        unsigned type,unsigned level,unsigned slot,uint16_t spread,uint16_t serial,
        uint32_t source_flags) {
    *f=(WaterBowFlight){.type=(uint8_t)type,.level=(uint8_t)level,.slot=(uint8_t)slot,
        .phase=1,.serial=serial,.flags=source_flags,.yaw=(uint16_t)(o->yaw+spread)};
    memcpy(f->position,o->matrix+12,12);
    memcpy(f->previous_position,f->position,12);
    if(o->underwater)f->pitch=water_bow_aim_pitch(o->pitch,o->aim);
    else {
        float x=o->matrix[0],y=o->matrix[1],z=o->matrix[2];
        float horizontal=water_bow_source_sqrt(fmaf(x,x,z*z));
        float angle=atan2f(-y,horizontal);
        float scaled=angle*65536.f;
        f->pitch=(uint16_t)(int32_t)(scaled/6.2831854820251465f+.5f);
    }
    WaterBowLaunchScalar scalar=water_bow_launch_scalar(type,level,serial,slot,o->underwater,source_flags);
    f->velocity[2]=scalar.speed;
    f->acceleration[1]=scalar.acceleration_y;
    water_bow_rotate(f->velocity,f->pitch,f->yaw);
}
static inline void water_bow_launch_special(WaterBowFlight *f,const WaterBowSpecialOrigin *o,
        unsigned type,unsigned level,uint16_t serial,uint32_t source_flags) {
    *f=(WaterBowFlight){.type=(uint8_t)type,.level=(uint8_t)level,.phase=1,
        .serial=serial,.flags=source_flags,.pitch=o->pitch,.yaw=o->yaw};
    /* 28A6F0C modes2/3 use the same body-local launch anchor; this is
     * independent of the selector8 anchor used by ordinary arrows. */
    float anchor[3]={-20.f,118.30000305175781f,-31.200000762939453f};
    water_bow_rotate(anchor,o->pitch,o->yaw);
    float roll=(float)o->roll*6.2831854820251465f*0.0000152587890625f;
    float sine=water_bow_sine(roll),cosine=water_bow_cosine(roll);
    float x=fmaf(cosine,anchor[0],-(sine*anchor[1]));
    anchor[1]=fmaf(sine,anchor[0],cosine*anchor[1]);anchor[0]=x;
    if(type==15) {
        /* 28A7360 mode2: target pitch + seven-degree aim adjustment,
         * followed by the source's -12414-turn launch elevation. */
        float degree=7.f*((float)o->aim/100.f);
        float turns=(degree*65536.f)/360.f;
        f->pitch=(uint16_t)(o->pitch+(uint16_t)(int32_t)(turns+.5f)+53122u);
    }
    float offset[3]={0,type==15?.11999999731779099f:-75.f,
        type==15?58.70000076293945f:250.f};
    water_bow_rotate(offset,f->pitch,f->yaw);
    for(unsigned i=0;i<3;i++)f->position[i]=(anchor[i]+o->position[i])+offset[i];
    memcpy(f->previous_position,f->position,12);
    WaterBowLaunchScalar scalar=water_bow_launch_scalar(type,level,serial,0,type!=15,source_flags);
    f->velocity[2]=scalar.speed;f->acceleration[1]=scalar.acceleration_y;
    water_bow_rotate(f->velocity,f->pitch,f->yaw);
}
#endif
