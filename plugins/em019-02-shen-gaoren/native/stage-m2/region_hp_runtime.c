#include "../stage-m1/shen_scope.h"
/* Incoming damage, M2-only: run after the GU HP arithmetic and before either
 * zero-HP branch. Do not revive an already dead/released owner on an AI tick.
 * Ordinary hit/poison contexts remain separate; GU parts/reactions untouched.
 */
#include "../stage-m1/event3_native.h"
extern unsigned shen_game_base;
#define HP_MAIN shen_game_base
#define HP_F(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
extern unsigned char *shen_module_runtime;
extern unsigned shen_module_ready;
typedef struct {
    unsigned calls,clamps,owner,area,site;
    int before,after;
} ShenRegionHpLog;
ShenRegionHpLog shen_m2_region_hp;
static void region_floor(void *obj,unsigned site) {
    if(ash_identity(obj)) {
        unsigned q=HP_F(unsigned,HP_MAIN,0x188ad90);
        unsigned area=HP_F(unsigned char,obj,0x1054);
        unsigned rec=HP_F(unsigned,obj,0x1428);
        if(q && HP_F(unsigned,q,0xe0)==ASH_QUEST_ID && rec && area==1 &&
           HP_F(unsigned char,obj,29664)!=11 && HP_F(int,rec,0x370)<1000)
            HP_F(int,rec,0x370)=1000;
        return;
    }
    if(!shen_module_ready || HP_F(unsigned,shen_module_runtime,496)!=(unsigned)obj ||
       !shen_sdk_identity(obj))return;
    /* A normal/native action can release the animation controller without
     * removing the area's HP rule. A DEAD release (GuQ3 reason7) is terminal;
     * never use a later damage callback to resurrect that object. */
    if(HP_F(unsigned,shen_module_runtime,500)==3 && HP_F(unsigned,shen_module_runtime,16)==7)return;
    unsigned area=HP_F(unsigned char,obj,0x1054);
    /* The installed M2 scope is only areas1/2 of private task201. No global
     * map substitution and no speculative extension to town/other monsters. */
    #ifdef SHEN_MARCH_ROUTE
    if(area<1 || area>4)return;
#else
    if(area!=1 && area!=2)return;
#endif
    void *q=HP_F(void *,HP_MAIN+0x1838d28,0);q=q?HP_F(void *,q,0):0;
    if(!q || HP_F(unsigned,q,0xe0)!=SHEN_QUEST_ID)return;
    void *rec=HP_F(void *,obj,0x1428);if(!rec)return;
    int before=HP_F(int,rec,0x370);
    shen_m2_region_hp.calls++;shen_m2_region_hp.owner=(unsigned)obj;
    shen_m2_region_hp.area=area;shen_m2_region_hp.site=site;
    shen_m2_region_hp.before=before;
    /* Both in-scope stages14/30 and normalized FU map1 use exactly1000.
     * GU HP is signed32; do not truncate it to the FU signed16 storage. */
    if(before<1000){HP_F(int,rec,0x370)=1000;shen_m2_region_hp.clamps++;}
    shen_m2_region_hp.after=HP_F(int,rec,0x370);
}
unsigned shen_m2_hp_hit_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;region_floor((void *)f->r[9],0x98c34);
    /* Both paths join here, including the native HP floor's no-write path.
     * Refresh the value, reproduce CMP r1,#0, resume at the original BGT. */
    f->r[1]=HP_F(unsigned,f->r[0],0x370);
    f->cpsr=(f->cpsr&0x0fffffffu)|0x20000000u|(f->r[1]&0x80000000u)|
        (f->r[1]==0?0x40000000u:0u);
    return HP_MAIN+0x98c38;
}
unsigned shen_m2_hp_poison_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;region_floor((void *)f->r[9],0x98b5c);
    f->r[0]=HP_F(unsigned char,f->r[1],0x1a8);return HP_MAIN+0x98b60;
}
