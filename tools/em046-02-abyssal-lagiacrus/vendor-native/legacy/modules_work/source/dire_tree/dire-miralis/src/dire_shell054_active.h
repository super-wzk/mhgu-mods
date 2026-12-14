/* Original280A974 and280BAA8. Scene services retain SOURCE semantics.
 * No GU class230 update, fabricated bank, or height-based collision fallback. */
#ifndef DIRE_SHELL054_ACTIVE_H
#define DIRE_SHELL054_ACTIVE_H
#include "dire_shell054_scene.h"
typedef struct {unsigned blocked,contact,last_target;} DireShell054Active;
typedef enum {
    DS054_HIT_PREPARE,DS054_HIT_LAST,DS054_WATER_SOUND,DS054_SOUND,
    DS054_ENVIRONMENT,DS054_ALTERNATE,DS054_EFFECT,DS054_EFFECT_SCALED,
    DS054_EFFECT_EXTRA,DS054_CHILD,DS054_ORIENT,DS054_SHADOW_POSITION,
    DS054_BASE_UPDATE,DS054_END_FRAME
} DireShell054Operation;
/* HIT_LAST returns source212F4EC result and recordD8 target in result[0/1].
 * EFFECT[_SCALED] returns a handle. ORIENT returns205D318 pitch/yaw.
 * CHILD arg is source uShell001 subtype104/106/105/107, not a shell class. */
typedef struct {
    DireShell054Operation op;unsigned arg;float scalar,point[3];unsigned result[2];
} DireShell054Command;
typedef bool (*DireShell054OperationCall)(void *,DireShell054Command *);
typedef bool (*DireShell054Sweep)(void *,const float *,const float *,unsigned,
                                float *,bool *,unsigned *,unsigned *);
typedef struct {
    void *context;bool owner_valid;float clock_step,motion_dt;
    DireShell054SceneHost *scene;DireShell054FinishHost *finish;
    DireShell054OperationCall call;DireShell054Sweep sweep;
} DireShell054ActiveHost;
static inline bool dire_shell054_operation(DireShell054ActiveHost *h,DireShell054Operation op,
        unsigned arg,float scalar,const float *point,unsigned *result) {
    DireShell054Command c={op,arg,scalar,{0,0,0},{0,0}};
    if(point)for(unsigned i=0;i<3;i++)c.point[i]=point[i];
    if(!h->call(h->context,&c))return dmcap_false(__FILE__,__func__,__LINE__);
    if(result){result[0]=c.result[0];result[1]=c.result[1];}return true;
}
static inline bool dire_shell054_contact_position(DireShell054Flight *f,const float *p) {
    for(unsigned i=0;i<3;i++)f->position[i]=p[i];return true;
}
static inline bool dire_shell054_splash(DireShell054ActiveHost *h,const float *p) {
    float at[3]={p[0],p[1],p[2]};
    if(h->scene->offset_negative)at[1]-=8.0f;
    return dire_shell054_operation(h,DS054_EFFECT,h->scene->offset_negative?0x27:3,1,at,NULL);
}
static inline bool dire_shell054_replace_wet(DireShell054Scene *s,unsigned kind,DireShell054ActiveHost *h) {
    bool present=true;unsigned controller=0;
    if(kind<2 && !h->finish->effect_state(h->finish->context,s->attached,&present,&controller))return dmcap_false(__FILE__,__func__,__LINE__);
    if(present && !h->finish->effect_end(h->finish->context,s->attached,kind<2 && controller!=0))return dmcap_false(__FILE__,__func__,__LINE__);
    float scale[3];scale[0]=scale[1]=scale[2]=kind<2?1.3f:2.0f;
    if(!dire_shell054_effect(h->scene,kind<2?5:0x117,true,scale,&s->attached,&present))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Unlike initial construction, a missing replacement does not kill it. */
    if(!h->finish->effect_end(h->finish->context,s->shadow,false))return dmcap_false(__FILE__,__func__,__LINE__);
    s->shadow=UINT32_MAX;return true;
}
static inline bool dire_shell054_active_step(DireShell054Flight *f,DireShell054Scene *s,
        DireShell054Active *a,DireShell054ActiveHost *h) {
    if(!h->owner_valid) {
        if(!h->finish->clear_attack(h->finish->context))return dmcap_false(__FILE__,__func__,__LINE__);
        s->dead=1;return h->finish->destroy(h->finish->context);
    }
    f->previous_remaining=f->remaining;f->remaining-=h->clock_step;
    if(f->remaining<0)return dire_shell054_retire(f,s,0,h->finish);
    if(a->blocked)return true;
    for(unsigned i=0;i<3;i++)f->previous[i]=f->position[i];
    unsigned last[2];
    if(!dire_shell054_operation(h,DS054_HIT_PREPARE,0,0,NULL,NULL) ||
       !dire_shell054_operation(h,DS054_HIT_LAST,0,0,NULL,last))return dmcap_false(__FILE__,__func__,__LINE__);
    bool hit=false,swept=false;unsigned attributes=0;float point[3]={0,0,0};
    if(last[0]!=255 && (f->kind>1 || last[1]!=a->last_target)) {
        if(f->kind<2)a->last_target=last[1];
        a->contact=2;hit=true;
        for(unsigned i=0;i<3;i++)point[i]=f->position[i];
    }
    if(!hit || f->kind<2) {
        dire_shell054_integrate(f,h->motion_dt);
        unsigned category=0;
        /* Actual2135E78 call: source mode3/maskFFFF/exclude400, max10.
         * Sweep adapter must preserve these; byte result1 means contact0. */
        if(!h->sweep(h->context,f->previous,f->position,h->scene->area,
                     point,&swept,&category,&attributes))return dmcap_false(__FILE__,__func__,__LINE__);
        if(swept)a->contact=category==1?0:1;
    }
    if(hit || swept) {
        unsigned result[2];
        if(a->contact!=2 && (attributes&0x406))result[0]=0;
        else if(!dire_shell054_operation(h,DS054_WATER_SOUND,0,0,point,result))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!dire_shell054_operation(h,DS054_SOUND,
             a->contact!=2 && (attributes&0x406)?0x30:(result[0]?0x92:0x2e),0,point,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
        if(a->contact==0) {
            dire_shell054_contact_position(f,point);
            if(!dire_shell054_operation(h,DS054_ENVIRONMENT,0,0,f->position,NULL) ||
               !dire_shell054_operation(h,DS054_EFFECT,f->kind<2?0:0x18,1,f->position,NULL) ||
               !dire_shell054_retire(f,s,f->kind<2?30:0,h->finish))return dmcap_false(__FILE__,__func__,__LINE__);
        } else if(a->contact==2) {
            /* Small shells keep integrated position; large ones stop at the
             * old contact point and retire immediately. */
            if(f->kind>1)dire_shell054_contact_position(f,point);
            if(!dire_shell054_operation(h,DS054_ALTERNATE,0,0,NULL,result) ||
               !dire_shell054_operation(h,DS054_EFFECT,result[0]?0x42:0x40,1,point,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
            if(f->kind<2)a->contact=3;
            else if(!dire_shell054_retire(f,s,0,h->finish))return dmcap_false(__FILE__,__func__,__LINE__);
        } else if(a->contact==1) {
            bool near_surface=s->near_surface;
            if(f->kind<2) {
                float height=0;
                if(!h->scene->query(h->scene->context,point,0x22,h->scene->area,&near_surface,&height))return dmcap_false(__FILE__,__func__,__LINE__);
            }
            bool water=!near_surface && (attributes&4);
            if(!s->wet && water) {
                s->wet=1;
                if(!dire_shell054_operation(h,DS054_ENVIRONMENT,0,0,point,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
                if(f->kind<2)f->velocity[1]*=0.5f;
                if(!dire_shell054_splash(h,point) || !dire_shell054_replace_wet(s,f->kind,h))return dmcap_false(__FILE__,__func__,__LINE__);
            } else if(s->wet && f->kind<2 && water) {
                if(!dire_shell054_operation(h,DS054_ENVIRONMENT,0,0,point,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
                f->velocity[1]*=0.5f;
                if(!dire_shell054_splash(h,point))return dmcap_false(__FILE__,__func__,__LINE__);
            } else {
                dire_shell054_contact_position(f,point);
                if(!dire_shell054_operation(h,DS054_ENVIRONMENT,s->wet?1:0,0,f->position,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
                unsigned selector=f->kind<2?(s->wet?7:0):(s->wet?0x55:0x18);
                if(!dire_shell054_operation(h,(s->wet || f->kind<2)?DS054_EFFECT_SCALED:DS054_EFFECT,
                       selector,(s->wet || f->kind<2)?1.5f:1.0f,f->position,result))return dmcap_false(__FILE__,__func__,__LINE__);
                if(s->wet && f->kind<2 &&
                   !dire_shell054_operation(h,DS054_EFFECT_EXTRA,result[0],32768,NULL,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
                unsigned child=f->kind<2?(s->wet?0x6a:0x68):(s->wet?0x6b:0x69);
                if(!dire_shell054_operation(h,DS054_CHILD,child,0,f->position,NULL) ||
                   !dire_shell054_retire(f,s,s->wet && f->kind<2?30:0,h->finish))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        }
    }
    if(a->blocked)return true;
    bool present;unsigned controller;
    if(f->kind<2) {
        unsigned direction[2];
        if(!dire_shell054_operation(h,DS054_ORIENT,0,0,f->velocity,direction))return dmcap_false(__FILE__,__func__,__LINE__);
        f->angle[0]=direction[0]-0x4000u;f->angle[1]=direction[1];
        if(s->wet)return true;
        float p[3]={f->position[0],f->position[1]+10000.0f,f->position[2]},height=0;bool found=false;
        if(!h->scene->query(h->scene->context,p,0x406,h->scene->area,&found,&height) ||
           !h->finish->effect_state(h->finish->context,s->shadow,&present,&controller))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!present)return true;
        if(!h->scene->flags(h->scene->context,s->shadow,found?16:0,found?0:16))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!found)return true;
        p[1]=height+(h->scene->offset_negative?-8.0f:8.0f);
        return dire_shell054_operation(h,DS054_SHADOW_POSITION,s->shadow,0,p,NULL);
    }
    if(s->wet)return true;
    if(!h->finish->effect_state(h->finish->context,s->shadow,&present,&controller))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!present)return true;
    float p[3]={f->position[0],s->surface_height+(h->scene->offset_negative?-8.0f:8.0f),f->position[2]};
    return dire_shell054_operation(h,DS054_SHADOW_POSITION,s->shadow,0,p,NULL);
}
/* Phase changes affect the NEXT dispatch; always finish the original recordA8
 * contact-list lifetime, including owner-invalid/destruction paths. */
static inline bool dire_shell054_update(DireShell054Flight *f,DireShell054Scene *s,
        DireShell054Active *a,DireShell054ActiveHost *h) {
    if(!dire_shell054_operation(h,DS054_BASE_UPDATE,0,0,NULL,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->phase==1) {if(!dire_shell054_active_step(f,s,a,h))return dmcap_false(__FILE__,__func__,__LINE__);}
    else if(s->phase==2) {
        if(!dire_shell054_finish_step(f,s,h->clock_step,h->owner_valid,h->finish))return dmcap_false(__FILE__,__func__,__LINE__);
    } else if(s->phase==3) {s->dead=1;if(!h->finish->destroy(h->finish->context))return dmcap_false(__FILE__,__func__,__LINE__);}
    return dire_shell054_operation(h,DS054_END_FRAME,0,0,NULL,NULL);
}
#endif
