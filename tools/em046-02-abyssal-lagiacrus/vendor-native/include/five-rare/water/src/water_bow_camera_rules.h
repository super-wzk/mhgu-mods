/* JP228334C local camera. Angles are source unsigned turns, smoothing uses
 * signed16 differences; local pose is selected after the ordinary follow. */
#ifndef WATER_BOW_CAMERA_RULES_H
#define WATER_BOW_CAMERA_RULES_H
#include "water_bow_flight.h"
typedef struct {
    bool active,angle_started;
    int16_t pitch,yaw,limit;
    float remaining,pose_remaining;
    double clock;
} WaterBowLocalCamera;
/* JP228334C performs these integer recurrences once per source update.
 * The fractional transition timer is independent of those recurrences. */
static inline void water_bow_local_camera_step(WaterBowLocalCamera *s,
        uint16_t pitch,uint16_t yaw,uint16_t body,int8_t aim,float tick) {
    if(!s->angle_started){s->active=s->angle_started=true;s->pitch=(int16_t)pitch;s->yaw=0;s->limit=0x800;s->remaining=9;}
    else {
        uint16_t desired=(uint16_t)(pitch+aim*34+584);
        if((uint32_t)desired-0x4000u<0x8001u)desired=desired>=0x8000?0xc001:0x3fff;
        s->pitch=(int16_t)(s->pitch+((int16_t)(desired-s->pitch)>>2));
    }
    unsigned error=(uint16_t)((body^0x8000u)-(yaw+s->yaw));
    if(error-0x101u<0x76ffu)s->limit=-0x800;
    else if(error-0x8801u<0x76ffu)s->limit=0x800;
    if((s->limit<0 && s->yaw>-0x800)||(s->limit>=0 && s->yaw<0x800))
        s->yaw=(int16_t)(s->yaw+(((int16_t)(s->limit-s->yaw)*6)>>6));
    s->pose_remaining=s->remaining;
    s->remaining=fmaxf(0,s->remaining-tick);
}
static inline void water_bow_local_camera_place(const WaterBowLocalCamera *s,
        uint16_t yaw,float remaining,const float position[3],float base_distance,
        float base_height,float eye[3],float target[3]) {
    float x=remaining*(1.f/9.f);
    float blend=x<.5f?((x+x)*(x+x))*.5f:1.f-((2.f*(1.f-x))*(2.f*(1.f-x)))*.5f;
    float offset[3]={0,0,fmaf(320.f-base_distance,1.f-blend,base_distance)};
    float direction[3]={0,0,-1000.f*(1.f-blend)};
    water_bow_rotate(offset,(uint16_t)s->pitch,(uint16_t)(yaw+s->yaw));
    water_bow_rotate(direction,(uint16_t)s->pitch,yaw);
    float focus[3]={position[0],position[1]+fmaf(base_height-70.f,blend,70.f),position[2]};
    for(unsigned k=0;k<3;k++){eye[k]=focus[k]+offset[k];target[k]=focus[k];}
    if(blend<1.f) {
        float delta[3],den=0,num=0;
        for(unsigned k=0;k<3;k++) {
            target[k]+=direction[k];delta[k]=target[k]-eye[k];
            if(k!=1){num=fmaf(-direction[k],direction[k],num);den=fmaf(delta[k],direction[k],den);}
        }
        float t=num/den;
        for(unsigned k=0;k<3;k++)target[k]=fmaf(delta[k],t,target[k]);
    }
}
static inline void water_bow_local_camera(WaterBowLocalCamera *s,bool active,
        uint16_t pitch,uint16_t yaw,uint16_t body,int8_t aim,float tick,
        const float position[3],float base_distance,float base_height,float eye[3],float target[3]) {
    if(!active){*s=(WaterBowLocalCamera){0};return;}
    if(!s->active) {
        *s=(WaterBowLocalCamera){.active=true,.pitch=(int16_t)pitch,.limit=0x800,
            .remaining=9,.pose_remaining=9};
    }
    s->clock+=tick;
    while(s->clock>=1.f) {
        water_bow_local_camera_step(s,pitch,yaw,body,aim,1.f);
        s->clock-=1.f;
    }
    /* Sample the original pre-decrement transition at the source phase,
     * retaining fractional host time without extra integer angle steps.
     * Placement always consumes this host frame's current actor position. */
    float remaining=fmaxf(0,s->pose_remaining-(s->angle_started?s->clock:0));
    water_bow_local_camera_place(s,yaw,remaining,position,base_distance,base_height,eye,target);
}
#endif
