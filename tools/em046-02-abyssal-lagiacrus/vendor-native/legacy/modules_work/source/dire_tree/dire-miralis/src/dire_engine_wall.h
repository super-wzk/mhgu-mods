/* Source25AD454 / 25A3A3C / 2135020 / 2134DE4. The scene service owns
 * geometric solving; this layer owns source history, requests and contacts.
 * A source previous50 is NOT the native GU record0 or unit1000. */
#ifndef DIRE_ENGINE_WALL_H
#define DIRE_ENGINE_WALL_H
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "dire_engine_common_pose.h"

enum { DIRE_WALL_CONTACTS=10 };
typedef struct {
    float previous[3],offset[3];
    float scale_rate,base_scale,radius_extra,floor;
    uint32_t yaw,flags,directions;
    uint8_t mode,variant,category,action,area,hold_translation,flag_2c5;
    bool special_radius,ready;
    uint8_t contacts[DIRE_WALL_CONTACTS][32];
} DireWallSource;
typedef struct {
    float previous[3],current[3],offset[3],radius;
    uint32_t mask,flags;
    uint8_t kind,area;
} DireWallRequest;
typedef struct {
    uint16_t category;
    uint8_t flags;
    float normal[3],point[3];
} DireWallContact;
typedef struct {
    float position[3]; /* source record40, with offset already subtracted */
    DireWallContact contacts[DIRE_WALL_CONTACTS];
    unsigned count;
    bool swept;
} DireWallResult;
typedef bool (*DireWallSolve)(void *,const DireWallRequest *,DireWallResult *);
typedef struct {void *context;DireWallSolve solve;} DireWallScene;

static inline unsigned dire_engine_wall_flags(const DireWallSource *s) {
    unsigned f=s->flags,r=(f&1)?4:8;
    if(f&0x10)r|=s->mode==1?0xc0:s->mode==2?0x80:0x40;
    else if(f&0x1000)r|=0x40;
    else if(f&0x2000)r|=0x80;
    if(!(s->mode==1 && s->variant==1))r|=0x200;
    if(!((f&0x100) && s->mode==4))r|=0x800;
    if((f&1) && s->category!=11 && s->category!=14)r|=0x1000;
    return r;
}
/*205D76C: float32 angle conversion, then one rounded product per FMA.
 * It rotates XZ only and leaves Y exactly as supplied. */
static inline void dire_engine_wall_rotate(float v[3],uint32_t yaw) {
    float radians=((float)(uint16_t)yaw*6.2831854820251465f)*0.0000152587890625f;
    float sn=sinf(radians),cs=cosf(radians),x=v[0],z=v[2];
    v[0]=fmaf(cs,x,sn*z);v[2]=fmaf(cs,z,-sn*x);
}
static inline uint16_t dire_engine_wall_direction(const float a[3],const float b[3]) {
    float angle=atan2f(b[0]-a[0],b[2]-a[2]);
    float units=(angle*65536.f)/6.2831854820251465f;
    return (uint16_t)dire_common_pose_integer(units+0.5f);
}
static inline void dire_engine_wall_request(DireWallSource *s,const float position[3],
        DireWallRequest *q) {
    *q=(DireWallRequest){.radius=500.f,.mask=0xffff,
        .flags=dire_engine_wall_flags(s),.area=s->area,
        .kind=s->mode==2?0:s->mode==1?(s->variant==1?5:2):1};
    memcpy(q->offset,s->offset,12);dire_engine_wall_rotate(q->offset,s->yaw);
    if(s->special_radius)q->radius=1000.f;
    else if(s->category==7 && s->action==13)q->radius=s->radius_extra+500.f;
    if(s->scale_rate<0.6000000238418579f || s->scale_rate>2.f)
        q->radius=q->radius*s->scale_rate;
    else if((s->flags&0x20000) && s->mode==1 && s->variant==0) {
        /*25AD3CC ->25A5F7C: sourceA0*A4 / real em075 metadata08=2. */
        float factor=(s->base_scale*s->scale_rate)/2.f;
        q->radius=q->radius*factor;
    }
    if(s->flag_2c5 && s->previous[1]+s->offset[1]<s->floor) {
        /*2135220 reconstructs the UNROTATED XZ offset in this branch. */
        memcpy(q->offset,s->offset,12);q->offset[1]=s->floor-s->previous[1];
    }
    for(unsigned i=0;i<3;i++) {
        q->previous[i]=s->previous[i]+q->offset[i];
        q->current[i]=position[i]+q->offset[i];
    }
    s->flag_2c5=0;
}
static inline void dire_engine_wall_contacts(DireWallSource *s,const DireWallResult *r) {
    unsigned count=r->count<DIRE_WALL_CONTACTS?r->count:DIRE_WALL_CONTACTS;
    for(unsigned i=0;i<count;i++) {
        uint8_t *p=s->contacts[i];const DireWallContact *c=r->contacts+i;
        uint16_t category=c->category?c->category:0x20;
        uint32_t direction=(uint16_t)(dire_engine_wall_direction(r->position,c->point)-s->yaw);
        const float zero=0;
        memcpy(p,&category,2);p[2]=c->flags|(r->swept?0x80:0);
        memcpy(p+4,&direction,4);memcpy(p+16,c->normal,12);memcpy(p+28,&zero,4);
        s->directions|=1u<<(direction>>11);
    }
    if(count<DIRE_WALL_CONTACTS) {const uint16_t zero=0;memcpy(s->contacts[count],&zero,2);}
}
static inline bool dire_engine_wall_once(DireWallSource *s,const DireWallScene *scene,
        float position[4],unsigned preserve) {
    if(!preserve)s->directions=0;
    DireWallRequest request;DireWallResult result={0};
    dire_engine_wall_request(s,position,&request);
    if(!scene->solve || !scene->solve(scene->context,&request,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(position,result.position,12);position[3]=0;
    dire_engine_wall_contacts(s,&result);return true;
}
static inline bool dire_engine_wall_step(DireWallSource *s,const DireWallScene *scene,
        float position[4],unsigned preserve) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->hold_translation || (s->flags&0x400))return true;
    if(s->mode!=1 || s->variant!=1)return dire_engine_wall_once(s,scene,position,preserve);
    float saved[3];memcpy(saved,position,12);
    float offset[3]={0,0,50};dire_engine_wall_rotate(offset,s->yaw);
    for(unsigned i=0;i<3;i++)position[i]=position[i]+offset[i];
    if(!dire_engine_wall_once(s,scene,position,preserve))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned count=0;bool ordinary=true;
    for(unsigned i=0;i<DIRE_WALL_CONTACTS;i++) {
        uint16_t category;memcpy(&category,s->contacts[i],2);if(!category)break;
        count++;
        if(s->contacts[i][2]&0x80){ordinary=false;break;}
    }
    if(count && (count!=1 || !ordinary))return true;
    offset[0]=offset[1]=0;offset[2]=200;dire_engine_wall_rotate(offset,s->yaw);
    for(unsigned i=0;i<3;i++)position[i]=saved[i]+offset[i];
    position[3]=0;
    if(!dire_engine_wall_once(s,scene,position,preserve))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!s->directions){memcpy(position,saved,12);position[3]=0;}
    return true;
}
#endif
