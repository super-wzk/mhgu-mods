/* Natural quest integration of the accepted back surface/carry/point adapters.
 * No pose selection, fixed wait, ramp, spawn change or post-gather trigger.
 * FU base count is owner lifetime state, not recreated per area or animation.
 */
#include "../stage-m3a/back_surface.h"
#include "quest_back_config.h"
extern unsigned shen_game_base;
#define MAIN shen_game_base
#define AT(t,p,o) (*(t volatile *)((unsigned)(p)+(o)))
#define FN(t,o) ((t)(MAIN+(o)))
typedef struct {unsigned base,table,type,count,area;float anchor[3];} PointRequest;
typedef struct {unsigned manager,point,table;int handle,remaining;float anchor[3];} Point;
extern void shen_point_init(Point *);
extern int shen_point_sample_anchor(unsigned,unsigned,float,float *);
extern int shen_point_create(Point *,const PointRequest *);
extern int shen_point_update(Point *,unsigned,unsigned,const float *);
extern int shen_point_release(Point *,unsigned);
extern int shen_point_remaining(Point *,unsigned);
extern unsigned shen_back_quest_state(void *);
ShenBackSurface shen_back_surface;
Point shen_back_point;
unsigned shen_back_owner,shen_back_resource,shen_back_started,shen_back_exhausted;
unsigned shen_back_callbacks,shen_back_failures,shen_back_reward_rank=2;
unsigned shen_back_remaining=3,shen_back_suspensions;
static unsigned initialized;

static void remember_count(void) {
    if(!shen_back_started || shen_back_exhausted)return;
    int left=shen_point_remaining(&shen_back_point,MAIN);
    /* Lost/exhausted native points do not replenish. Only an owner reset does. */
    shen_back_remaining=left<0?0u:(unsigned)left;
    if(!shen_back_remaining)shen_back_exhausted=1;
}
void shen_back_suspend(void *obj) {
    if(!initialized || shen_back_owner!=(unsigned)obj)return;
    remember_count();
    shen_point_release(&shen_back_point,MAIN);
    shen_back_surface_release(&shen_back_surface,MAIN);
    shen_back_started=0;shen_back_suspensions++;
}
void shen_back_release(void *obj) {
    if(!initialized || shen_back_owner!=(unsigned)obj)return;
    shen_back_suspend(obj);
    if(shen_back_resource)FN(void(*)(unsigned),0x887660)(shen_back_resource);
    shen_back_resource=shen_back_owner=shen_back_started=shen_back_exhausted=0;
    shen_back_remaining=3;
#ifdef SHEN_BOMB_LAB
    extern void shen_bomb_lab_reset(void);
    shen_bomb_lab_reset();
#endif
}
static unsigned resource(void) {
    unsigned manager=AT(unsigned,MAIN,0x2126a64);
    if(!manager)return 0;
    unsigned find=AT(unsigned,AT(unsigned,manager,0),0x38);
    return ((unsigned(*)(unsigned,unsigned,unsigned,unsigned))find)
        (manager,find,SHEN_BACK_RESOURCE_HASH,0x51fc779f);
}
void shen_back_after_bones(void *obj) {
    unsigned ready=shen_back_quest_state(obj);
    if(!ready){shen_back_release(obj);return;}
    if(ready==2)return;
    if(!initialized) {
        shen_back_surface_init(&shen_back_surface);
        shen_point_init(&shen_back_point);initialized=1;
    }
    if(shen_back_owner && shen_back_owner!=(unsigned)obj)return;
    shen_back_owner=(unsigned)obj;shen_back_callbacks++;
    if(!shen_back_resource)shen_back_resource=resource();
    if(!shen_back_resource || !shen_back_surface_update(&shen_back_surface,MAIN,
            (unsigned)obj,shen_back_resource)){shen_back_failures++;return;}
#ifdef SHEN_BOMB_LAB
    extern void shen_bomb_lab_place(void);
    shen_bomb_lab_place();
#endif
    /* Count remains owner state even when the native point is exhausted. The
     * walkable surface remains available; gathering is a separate service. */
    remember_count();
    if(shen_back_exhausted){shen_point_release(&shen_back_point,MAIN);return;}
    float anchor[3];
    if(!shen_point_sample_anchor(MAIN,(unsigned)obj,1.f,anchor)) {
        shen_back_failures++;return;
    }
    unsigned area=AT(unsigned char,obj,0x1054);
    if(!shen_back_started) {
        PointRequest request={MAIN,(unsigned)shen_back_quest_items,1,
            shen_back_remaining,area,{anchor[0],anchor[1],anchor[2]}};
        if(shen_point_create(&shen_back_point,&request))shen_back_started=1;
        else shen_back_failures++;
    } else if(shen_point_update(&shen_back_point,MAIN,area,anchor)==0) {
        shen_back_remaining=0;shen_back_exhausted=1;
    }
}
