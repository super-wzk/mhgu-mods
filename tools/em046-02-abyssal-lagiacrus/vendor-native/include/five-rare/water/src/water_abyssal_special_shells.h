/* JP v96 27C4004/27C4138 and28054C0. Native GU owns contacts/lifetime.
 * These are source motion leaves, called once by the native movement hook. */
#ifndef WATER_ABYSSAL_SPECIAL_SHELLS_H
#define WATER_ABYSSAL_SPECIAL_SHELLS_H
#include <stdint.h>
#include <math.h>
#include "water_abyssal_shell_transform.h"
typedef struct {
    unsigned kind,phase;
    uint16_t seed;
    uint32_t yaw,start_yaw;
    int32_t yaw_rate;
    float origin[3],radius,life,speed,target_speed,turn_wait;
} ABSpecialShell;

/* 211AD48: local serial RNG, NOT the global AI random stream.
 * 280519C returns the OLD seed and stores this next seed. */
static inline uint16_t ab_special_random(ABSpecialShell *s) {
    uint16_t old=s->seed;
    s->seed=(uint16_t)(((uint32_t)(old?old:1)*176u)%65363u);
    return old;
}
static inline float ab_special_range(ABSpecialShell *s,float lo,float hi) {
    float u=(float)ab_special_random(s);
    if(u!=0)u/=65535.f;
    return fmaf(hi-lo,u,lo);
}
static inline int32_t ab_special_angle(float degrees) {
    float a=degrees*65536.f;
    a/=360.f;
    return (uint16_t)(int32_t)(a+.5f);
}
static inline void ab_special_shell_init(ABSpecialShell *s,unsigned kind,
        const float origin[3],uint32_t yaw,uint16_t serial) {
    *s=(ABSpecialShell){0};s->kind=kind;s->seed=serial;
    s->yaw=s->start_yaw=yaw;
    for(unsigned i=0;i<3;i++)s->origin[i]=origin[i];
    s->life=kind==0x49?400:kind==0x4f?650:450;
    if(kind==1) {
        float angle=ab_special_range(s,0,20);
        angle=fmaf(-20.f,.5f,angle);
        s->yaw+=(uint32_t)ab_special_angle(angle);
        s->target_speed=ab_special_range(s,10,15);
        int sign=(ab_special_random(s)&1)?1:-1;
        s->yaw_rate=ab_special_angle(ab_special_range(s,.6f,1.2f))*sign;
        s->turn_wait=ab_special_range(s,90,150);
    } else s->speed=kind==0x49?10:kind==0x4f?20:5;
}
static inline void ab_special_shell_motion(ABSpecialShell *s,float p[3],
        float clock,float remaining) {
    float dt=clock*.5f;
    if(s->kind==1) {
        if(!s->phase) {
            s->speed=fmaf(dt,1.2f,s->speed);
            if(s->speed>=s->target_speed){s->speed=s->target_speed;s->phase=1;}
        } else {
            s->turn_wait=fmaf(-clock,.5f,s->turn_wait);
            if(s->turn_wait<=0) {
                int sign=(ab_special_random(s)&1)?1:-1;
                s->yaw_rate=ab_special_angle(ab_special_range(s,.6f,1.2f))*sign;
                s->turn_wait=ab_special_range(s,90,150);
            }
            s->speed=fmaf(-dt,.00800000037997961f,s->speed);
            if(s->speed<4)s->speed=4;
        }
        s->yaw+=(uint32_t)(int32_t)(dt*(float)s->yaw_rate);
    } else if(s->kind==0x4e) {
        s->yaw-=(uint32_t)(int32_t)(96.f*dt);
        s->radius=fmaf(s->speed,dt,s->radius);
        float angle=((float)(uint16_t)s->yaw*6.2831854820251465f)*.0000152587890625f;
        p[0]=fmaf(s->radius,sinf(angle),s->origin[0]);
        p[2]=fmaf(s->radius,cosf(angle),s->origin[2]);
        return;
    } else if(s->kind==0x4f) {
        float ratio=(s->life-remaining)/s->life;
        float angle=360.f*ratio;
        angle*=65536.f;angle/=360.f;
        s->yaw=s->start_yaw+(uint16_t)(int32_t)(angle+.5f);
    }
    float velocity[3]={0,0,s->speed};uint32_t angle[3]={0,s->yaw,0};
    ab_shell_rotate(velocity,angle);
    for(unsigned i=0;i<3;i++)p[i]=fmaf(velocity[i],dt,p[i]);
    if(s->kind==1) {
        float d[3];for(unsigned i=0;i<3;i++)d[i]=p[i]-s->origin[i];
        float length=sqrtf(fmaf(d[2],d[2],fmaf(d[0],d[0],d[1]*d[1])));
        if(length>1400.f) {
            for(unsigned i=0;i<3;i++)p[i]=fmaf(d[i]/length,1400.f,s->origin[i]);
            int sign=s->yaw_rate<0?-1:1;
            s->yaw+=(uint32_t)(ab_special_angle(dt+dt)*sign);
        }
    }
}
#endif
