/* Source013 subtype2 only:27E3908,27E3DFC,27E3550. */
#ifndef CEADEUS_SHELL13_H
#define CEADEUS_SHELL13_H
#include "ceadeus_shell16.h"
typedef struct {
    float elapsed,previous,timer,previous_timer;
    uint32_t phase,subphase,motion,angles[3],spin;
} CeShell13;
typedef struct {float dt,fade_dt;uint32_t owner_invalid,motion,cross470;} CeShell13Input;
typedef struct {float position[3],scale[3],quaternion[4];uint32_t alpha;} CeShell13Pose;
typedef void (*CeShell13Service)(void *,uint32_t,uint32_t);
enum {CE_S13_POSE=1,CE_S13_REFRESH,CE_S13_CLEAR,CE_S13_RETIRE};
CE_API void ceadeus_shell13_init(CeShell13 *s,unsigned motion,const uint32_t angles[3]) {
    memset(s,0,sizeof *s);s->phase=1;s->motion=motion;s->timer=s->previous_timer=65535.f;
    memcpy(s->angles,angles,12);
}
static void ce_s13_update(CeShell13 *s,const CeShell13Input *in,unsigned mode,CeShell13Service service,void *context) {
    s->previous=s->elapsed;s->elapsed+=in->dt;
    service(context,CE_S13_REFRESH,0);service(context,CE_S13_POSE,mode);
}
CE_API void ceadeus_shell13_tick(CeShell13 *s,const CeShell13Input *in,CeShell13Service service,void *context) {
    if(s->phase==1) {
        if(in->owner_invalid) {
            s->phase=2;s->subphase=0;s->timer=s->previous_timer=s->elapsed=s->previous=0;return;
        }
        if(in->motion!=s->motion || in->cross470) {
            s->phase=2;s->subphase=0;s->timer=s->previous_timer=20;
            s->elapsed=s->previous=0;ce_s13_update(s,in,1,service,context);return;
        }
        ce_s13_update(s,in,0,service,context);
    } else if(s->phase==2) {
        if(s->subphase==0){s->subphase=1;service(context,CE_S13_CLEAR,0);}
        else if(s->subphase!=1)return;
        s->previous_timer=s->timer;s->timer-=in->fade_dt;
        if(s->timer<0){s->phase=3;service(context,CE_S13_RETIRE,0);return;}
        ce_s13_update(s,in,1,service,context);
    }
}
CE_API void ceadeus_shell13_pose(CeShell13 *s,unsigned mode,const float bone[3],
    const uint32_t owner_angles[3],CeShell13Pose *out) {
    float offset[3]={0,0,1050};ce_s16_rotate(offset,s->angles);
    for(unsigned i=0;i<3;i++)out->position[i]=bone[i]+offset[i];
    float hx=(float)(uint16_t)s->angles[0]*(3.1415927410125732f/65536.f),
        hy=(float)(uint16_t)s->angles[1]*(3.1415927410125732f/65536.f),
        hz=(float)(uint16_t)s->angles[2]*(3.1415927410125732f/65536.f);
    float sx=sinf(hx),cx=cosf(hx),sy=sinf(hy),cy=cosf(hy),sz=sinf(hz),cz=cosf(hz);
    float base[4]={cy*sx*cz-sy*cx*sz,sy*cx*cz+cy*sx*sz,
        cy*cx*sz-sy*sx*cz,cy*cx*cz+sy*sx*sz};
    memcpy(s->angles,owner_angles,12);s->spin+=0x2aab;
    float t=s->elapsed;
    if(mode) {
        float u=t<=15?0:t>=20?1:(t-15)/5.f;
        out->scale[0]=out->scale[2]=(1.f+.2f*u)*9.f;out->scale[1]=(1.f-.1f*u)*20.f;
    } else {
        float u=t<3?t/3.f:1;out->scale[0]=out->scale[2]=u*9.f;out->scale[1]=u*20.f;
    }
    /*205CC98 retains entry angles, then205C1A0/205C350 multiply
     * local X quarter-turn and local Y spin into that same matrix. */
    float half=(float)(uint16_t)s->spin*(3.1415927410125732f/65536.f);
    float sn=sinf(half),cs=cosf(half),q=.7071067690849304f;
    float x=q*(base[0]+base[3]),y=q*(base[1]+base[2]),
        z=q*(base[2]-base[1]),w=q*(base[3]-base[0]);
    out->quaternion[0]=x*cs-z*sn;out->quaternion[1]=y*cs+w*sn;
    out->quaternion[2]=z*cs+x*sn;out->quaternion[3]=w*cs-y*sn;
    int tick=(int)t;
    out->alpha=mode?(tick>20?0:(uint32_t)fmaf(-80.f,(float)tick/20.f,80.f)):
        (tick>10?80:(uint32_t)(80.f*((float)tick/10.f)));
}
#endif
