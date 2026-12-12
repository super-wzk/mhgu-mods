/* Opt-in, private back lab only. Original A8138 executes first, including
 * final 94E224/94E250. Carry ownership is selected by the explicit lab build:
 * native by default, source cached-bone transport with SHEN_BACK_FU_CARRY.
 */
#include "back_surface.h"
#include "back_reward_table.h"
#include "back_runtime_config.h"
#define MAIN 0x200000u
#define AT(t,p,o) (*(t volatile *)((unsigned)(p)+(o)))
#define FN(t,o) ((t)(MAIN+(o)))
typedef struct {unsigned base,table,type,count,area;float anchor[3];} PointRequest;
typedef struct {unsigned manager,point,table;int handle,remaining;float anchor[3];} Point;
extern void shen_point_init(Point *);
extern int shen_point_sample_anchor(unsigned,unsigned,float,float *);
extern int shen_point_create(Point *,const PointRequest *);
extern int shen_point_update(Point *,unsigned,unsigned,const float *);
extern int shen_point_release(Point *,unsigned);
extern unsigned shen_back_lab_owned(void *);
ShenBackSurface shen_back_surface;
Point shen_back_point;
unsigned shen_back_owner,shen_back_resource,shen_back_started,shen_back_exhausted;
unsigned shen_back_callbacks,shen_back_failures,shen_back_reward_rank=4;
static unsigned initialized;

#ifdef SHEN_BACK_DYNAMIC
/* Read-only trigger inputs; these are lab controls, never FU ride eligibility.
 * Native 276278 obtains the local hunter from the verified 1885B58 manager.
 * Actual accepted trace: gathering is (1,83), return to idle is (1,0).
 * Requiring idle avoids moving the deck during the gathering animation. */
unsigned shen_back_trigger[4]; /* remaining, local hunter, main, sub */
int shen_back_dynamic_ready(void *o) {
    for(unsigned i=0;i<4;i++)shen_back_trigger[i]=0xffffffffu;
    if(shen_back_owner!=(unsigned)o || !shen_back_started || !shen_back_point.point)return 0;
    unsigned left=AT(unsigned short,shen_back_point.point,0x4e);
    shen_back_trigger[0]=left;
    unsigned manager=AT(unsigned,MAIN,0x1885b58);
    unsigned pl=manager?FN(unsigned(*)(unsigned),0x276278)(manager):0;
    shen_back_trigger[1]=pl;
    if(!pl || AT(unsigned char,pl,0x1054)!=AT(unsigned char,o,0x1054))return 0;
    unsigned main=AT(unsigned short,pl,0x2506),sub=AT(unsigned short,pl,0x250a);
    shen_back_trigger[2]=main;shen_back_trigger[3]=sub;
    return left<3 && main==1 && sub==0;
}
#endif

void shen_back_release(void *o) {
    if(!initialized || shen_back_owner!=(unsigned)o)return;
    shen_point_release(&shen_back_point,MAIN);
    shen_back_surface_release(&shen_back_surface,MAIN);
    if(shen_back_resource)FN(void(*)(unsigned),0x887660)(shen_back_resource);
    shen_back_resource=shen_back_owner=shen_back_started=shen_back_exhausted=0;
}
static unsigned resource(void) {
    unsigned mgr=AT(unsigned,MAIN,0x2126a64);
    if(!mgr)return 0;
    unsigned find=AT(unsigned,AT(unsigned,mgr,0),0x38);
    return ((unsigned(*)(unsigned,unsigned,unsigned,unsigned))find)
        (mgr,find,SHEN_BACK_RESOURCE_HASH,0x51fc779f);
}
void shen_back_after_bones(void *obj) {
    /* The original call is unconditional: all unrelated actors stay native. */
    FN(void(*)(void *),0xa8138)(obj);
    if(!shen_back_lab_owned(obj)) {
        shen_back_release(obj);return;
    }
    if(!initialized) {
        shen_back_surface_init(&shen_back_surface);shen_point_init(&shen_back_point);initialized=1;
    }
    if(shen_back_owner && shen_back_owner!=(unsigned)obj)return;
    shen_back_owner=(unsigned)obj;shen_back_callbacks++;
    if(!shen_back_resource)shen_back_resource=resource();
    if(!shen_back_resource || !shen_back_surface_update(&shen_back_surface,MAIN,(unsigned)obj,shen_back_resource)) {
        shen_back_failures++;return;
    }
    float a[3];
    if(!shen_point_sample_anchor(MAIN,(unsigned)obj,1.f,a)) {shen_back_failures++;return;}
    unsigned area=AT(unsigned char,obj,0x1054);
    if(!shen_back_started) {
        PointRequest r={MAIN,(unsigned)shen_back_g_items,1,3,area,{a[0],a[1],a[2]}};
        /* The lab advertises G rewards explicitly; it does not falsify the
         * running quest rank or silently map a low-rank production task. */
        if(shen_point_create(&shen_back_point,&r))shen_back_started=1;
        else shen_back_failures++;
    } else if(!shen_back_exhausted) {
        if(shen_point_update(&shen_back_point,MAIN,area,a)==0)shen_back_exhausted=1;
    }
}
