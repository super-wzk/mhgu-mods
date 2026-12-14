/* Source uStageKoware27A8D90/27A8E30/27A92AC/27A97B4.
 * Absolute SDL mFrame drives the analytic trajectory, including its wait
 * jitter. The general RNG is an input; this is not a new random generator. */
#include <math.h>
#include <stdint.h>
#include <string.h>
typedef struct {
    float position[3],rotation[3],velocity[3],acceleration[3],resistance[3];
    float angular_velocity[3],angular_resistance[3],floor,wait;
} CeWallDebrisConfig;
typedef struct {
    float position[3],rotation[3],random_angle[3],jitter[4][3],previous;
    unsigned phase;
} CeWallDebris;
#include "ceadeus_wall_debris_data.h"

static inline void ce_wall_debris_init(CeWallDebris *s,const CeWallDebrisConfig *p,const uint32_t *rng) {
    memset(s,0,sizeof *s);
    memcpy(s->position,p->position,12);memcpy(s->rotation,p->rotation,12);
    for(unsigned k=0;k<2;k++) {
        unsigned j=k?2:0;
        float a=(float)(rng[2*k]&0x5ffu)*360.f;
        a*=1.52587890625e-5f;
        s->random_angle[j]=(rng[2*k+1]&1u)?a:-a;
    }
    unsigned at=4;
    for(unsigned i=0;i<4;i++)for(unsigned k=0;k<3;k++) {
        unsigned j=k==0?0:k==1?2:1;
        float a=(float)(rng[at++]&(j==1?1u:3u));
        if(rng[at++]&1u)a=-a;
        s->jitter[i][j]=i?s->jitter[i-1][j]+a:a;
    }
    s->phase=1;
}
static inline float ce_wall_debris_distance(float v,float a,float r,float t) {
    if(r>=1.f) {
        float cubic=a*(r-1.f);cubic*=t;cubic*=t;cubic*=t;
        float quadratic=a*t;quadratic*=t;quadratic*=.5f;
        return fmaf(v,t,quadratic)+cubic/3.f;
    }
    if(r<=.009999999776482582f)return a*t;
    static const float table[10]={1,6,8,10,16,20,30,40,71,159};
    int i=(int)(r/.10000000149011612f);if(i<1)i=1;if(i>9)i=9;
    float h=table[i],q=a/(1.f/r-1.f)+a,start=v+a;
    if(t>=h)return fmaf((start+q)*h,.5f,q*(t-h));
    float u=t/h,interpolated=fmaf(start,1.f-u,q*u);
    return ((interpolated+start)*t)*.5f;
}
static inline int ce_wall_debris_needs_init(const CeWallDebris *s,float frame) {
    return fabsf(frame-s->previous)>=1.1920928955078125e-7f &&
        (!s->phase || frame<1.1920928955078125e-7f);
}
static inline void ce_wall_debris_step(CeWallDebris *s,const CeWallDebrisConfig *p,float frame,const uint32_t *rng) {
    const float epsilon=1.1920928955078125e-7f;
    if(fabsf(frame-s->previous)<epsilon)return;
    if(frame<epsilon){s->phase=0;if(frame<0)frame=0;}
    if(!s->phase) {
        ce_wall_debris_init(s,p,rng);s->previous=frame;return;
    }
    if(s->phase==3) {
        if(frame<s->previous){s->phase=1;s->previous=frame;}
        return;
    }
    float t=frame*.5f;
    if(p->wait<t)s->phase=2;
    /* Original tests the previous position before computing the new one. */
    if(s->position[1]<p->floor)s->phase=3;
    if(s->phase==1) {
        float integral,part=modff(t,&integral);int i=(int)integral%4;
        for(unsigned k=0;k<3;k++) {
            float offset=i?fmaf(s->jitter[i-1][k],1.f-part,s->jitter[i][k]*part):s->jitter[0][k]*part;
            s->position[k]=i?p->position[k]+offset:
                (k==2?p->position[k]+offset:fmaf(s->jitter[0][k],part,p->position[k]));
            s->rotation[k]=p->rotation[k]+s->random_angle[k];
        }
    } else if(s->phase==2 && p->wait<t) {
        t-=p->wait;
        for(unsigned k=0;k<3;k++) {
            s->position[k]=p->position[k]+ce_wall_debris_distance(p->velocity[k],p->acceleration[k],p->resistance[k],t);
            float c=p->angular_velocity[k]*(p->angular_resistance[k]-1.f);
            float a=fmaf(c,t,p->angular_velocity[k]+p->angular_velocity[k]);a*=t;
            s->rotation[k]=fmaf(a,.5f,p->rotation[k]+s->random_angle[k]);
        }
    }
    s->previous=frame;
}
static inline void ce_wall_debris_quaternion(const float degrees[3],float q[4]) {
    float a[3];for(unsigned i=0;i<3;i++)a[i]=(degrees[i]*.01745329424738884f)*.5f;
    float sx=sinf(a[0]),cx=cosf(a[0]),sy=sinf(a[1]),cy=cosf(a[1]),sz=sinf(a[2]),cz=cosf(a[2]);
    q[0]=sx*cy*cz-cx*sy*sz;q[1]=cx*sy*cz+sx*cy*sz;
    q[2]=cx*cy*sz-sx*sy*cz;q[3]=cx*cy*cz+sx*sy*sz;
}
