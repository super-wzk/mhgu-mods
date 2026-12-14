/* Original2809D78 scene/FX branches. Source query masks are SOURCE semantics:
 * the host adapter must translate them before touching GU scene collectors.
 * Selector and bank stay distinct; no selector-to-EFL guessing here.
 */
#ifndef DIRE_SHELL054_SCENE_H
#define DIRE_SHELL054_SCENE_H
#include "dire_shell054.h"
typedef struct {
    unsigned attached,shadow;
    float surface_height;
    uint8_t phase,finish_started,near_surface,wet,dead;
} DireShell054Scene;
typedef struct {
    unsigned selector,bank,area;
    bool attached;
    float value[3]; /* attached scale, or world position */
} DireShell054Effect;
typedef bool (*DireShell054Query)(void *,const float *,unsigned,unsigned,bool *,float *);
typedef bool (*DireShell054EffectSpawn)(void *,const DireShell054Effect *,unsigned *,bool *);
typedef bool (*DireShell054EffectFlags)(void *,unsigned,unsigned,unsigned);
typedef struct {
    void *context;unsigned bank,area;
    bool offset_negative; /* actual2123114 result, not monster wet mode */
    DireShell054Query query;DireShell054EffectSpawn effect;DireShell054EffectFlags flags;
} DireShell054SceneHost;
typedef bool (*DireShell054EffectState)(void *,unsigned,bool *,unsigned *);
typedef bool (*DireShell054EffectEnd)(void *,unsigned,bool); /* false20D8A68, true20D8AC0 */
typedef bool (*DireShell054FinishAction)(void *);
typedef struct {
    void *context;DireShell054EffectState effect_state;DireShell054EffectEnd effect_end;
    DireShell054FinishAction clear_attack,destroy;
} DireShell054FinishHost;
/*280A844: positive linger resolves each handle, stopping effects with a live
 *1E0 controller, removing the others. Immediate expiry removes both directly.
 * Preserve invalid handles and clear both only after the original operations.
 */
static inline bool dire_shell054_retire(DireShell054Flight *f,DireShell054Scene *s,
        int duration,DireShell054FinishHost *h) {
    unsigned handles[]={s->attached,s->shadow};
    for(unsigned i=0;i<2;i++) {
        bool present=true;unsigned controller=0;
        if(duration>0 && !h->effect_state(h->context,handles[i],&present,&controller))return dmcap_false(__FILE__,__func__,__LINE__);
        if(present && !h->effect_end(h->context,handles[i],duration>0 && controller!=0))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    s->attached=s->shadow=UINT32_MAX;s->phase=2;
    f->remaining=f->previous_remaining=(float)duration;
    return true;
}
/*280B9B8: clear the collider once on entry; source timer expires STRICTLY
 *below0 and destruction is the subsequent outer phase3 dispatch. The clock
 *input is record28's pointed value, not the projectile's integration dt.
 */
static inline bool dire_shell054_finish_step(DireShell054Flight *f,DireShell054Scene *s,
        float clock_step,bool owner_valid,DireShell054FinishHost *h) {
    if(!owner_valid) {s->dead=1;return h->destroy(h->context);}
    if(s->finish_started>1)return true;
    if(!s->finish_started) {
        s->finish_started=1;
        if(!h->clear_attack(h->context))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    f->previous_remaining=f->remaining;f->remaining-=clock_step;
    if(f->remaining<0)s->phase=3;
    return true;
}
static inline bool dire_shell054_effect(DireShell054SceneHost *h,unsigned selector,bool attached,
        const float value[3],unsigned *handle,bool *present) {
    DireShell054Effect e={selector,h->bank,h->area,attached,{value[0],value[1],value[2]}};
    if(!h->effect(h->context,&e,handle,present))return dmcap_false(__FILE__,__func__,__LINE__);
    return !*present || h->flags(h->context,*handle,4,0);
}
/* Invoke after packed/local math and before final velocity rotation. Source
 * underwater launch halves unrotated Y; halving world Y afterwards differs.
 * Native collider registration is allowed only after this returns !dead.
 */
static inline bool dire_shell054_scene_init(DireShell054Flight *f,DireShell054Scene *s,DireShell054SceneHost *h) {
    if(f->kind>3)return dmcap_false(__FILE__,__func__,__LINE__);
    bool found=false,present=false,missing=false;float height=0;
    float point[3]={f->position[0],f->position[1]+10000.0f,f->position[2]};
    float scale[3]={1.3f,1.3f,1.3f};unsigned selector;
    s->phase=1;
    if(f->kind<2) {
        if(!h->query(h->context,point,4,h->area,&found,&height))return dmcap_false(__FILE__,__func__,__LINE__);
        if(found && f->position[1]<=height) {s->wet=1;f->velocity[1]*=0.5f;}
        selector=s->wet?5:1;
    } else {selector=0x17;scale[0]=scale[1]=scale[2]=2.0f;}
    if(!dire_shell054_effect(h,selector,true,scale,&s->attached,&present))return dmcap_false(__FILE__,__func__,__LINE__);
    missing=!present;
    if(f->kind<2) {
        if(!s->wet) {
            if(!h->query(h->context,point,0x406,h->area,&found,&height))return dmcap_false(__FILE__,__func__,__LINE__);
            if(!found)height=0;
            point[1]=height+(h->offset_negative?-8.0f:8.0f);
            if(!dire_shell054_effect(h,0x115,false,point,&s->shadow,&present))return dmcap_false(__FILE__,__func__,__LINE__);
            if(!present)missing=true;
            else if(!found && !h->flags(h->context,s->shadow,0,0x10))return dmcap_false(__FILE__,__func__,__LINE__);
        }
    } else {
        if(!h->query(h->context,f->position,0x406,h->area,&found,&height))return dmcap_false(__FILE__,__func__,__LINE__);
        s->surface_height=height;selector=0x115;
        if(!found) {
            if(!h->query(h->context,f->position,0x1220,h->area,&found,&height))return dmcap_false(__FILE__,__func__,__LINE__);
            s->surface_height=height;selector=0x15;
        }
        if(found) {
            point[1]=height+(h->offset_negative?-8.0f:8.0f);
            if(!dire_shell054_effect(h,selector,false,point,&s->shadow,&present))return dmcap_false(__FILE__,__func__,__LINE__);
            if(!present)missing=true;
        }
        if(!h->query(h->context,f->position,0x22,h->area,&found,&height))return dmcap_false(__FILE__,__func__,__LINE__);
        if(found)s->near_surface=1;
    }
    s->dead=(uint8_t)missing;
    return true;
}
static inline bool dire_shell054_scene_begin(const DireShell054Launch *launch,const float matrix[16],
        const unsigned angle[3],uint16_t seed,DireShell054Rotate rotate,void *rotate_context,
        DireShell054Flight *flight,DireShell054Scene *scene,DireShell054SceneHost *h) {
    return dire_shell054_begin_unrotated(launch,matrix,angle,seed,flight) &&
           dire_shell054_scene_init(flight,scene,h) &&
           rotate(rotate_context,flight->velocity,flight->angle);
}
#endif
