#include "../stage-m1/shen_scope.h"
/* GU native corpse/lifecycle consumer after completed FU death playback.
 * Opt-in caller owns the dead em019 test actor. No HP writes, fake quest win,
 * invented result timer, global busy, or runtime hook installation here.
 * Hook A19F8 supplies the ORIGINAL vtable+420 callback as argument2.
 */
typedef unsigned int DT32;
typedef unsigned char DT8;
#define DT(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
typedef struct {unsigned base,owner,phase,calls,carve_calls,errors;} ShenDeathTail;
ShenDeathTail shen_death_tail;
/* Native script opcode21 waits on condition mask4 (timer). FF ends script.
 * FU animation already finished; this script never requests a host clip.
 * Subsequent corpse timers and cleanup are set by original A134C/A0F30. */
static const unsigned shen_death_end_script[4]={21,4,255,0};
static int dt_scope(unsigned base,void *obj) {
    if(!shen_sdk_identity(obj) ||
       DT(DT8,obj,0x1054)!=5)return 0;
    unsigned rec=DT(unsigned,obj,0x1428);if(!rec || DT(int,rec,0x370)>0)return 0;
    unsigned q=DT(unsigned,base+0x1838d28,0);q=q?DT(unsigned,q,0):0;
    return q && DT(unsigned,q,0xe0)==SHEN_QUEST_ID;
}
unsigned shen_gu_death_tail_begin(unsigned base,void *obj,unsigned source_finished) {
    if(!source_finished || shen_death_tail.owner || !dt_scope(base,obj) ||
       DT(unsigned short,obj,0x73e0)!=11 || DT(DT8,DT(unsigned,obj,0x1428),0x1a1)!=0)return 0;
    shen_death_tail=(ShenDeathTail){base,(unsigned)obj,1,0,0,0};return 1;
}
unsigned shen_gu_death_tail_step(void *obj) {
    ShenDeathTail *s=&shen_death_tail;
    if(s->owner!=(unsigned)obj || s->phase!=1)return 0;
    if(!dt_scope(s->base,obj)){s->phase=3;s->errors++;return 0;}
    if(DT(unsigned short,obj,0x73e0)!=11){s->phase=2;return 0;}
    if(!(DT(float,obj,0x1c)>0))return 1;
    ((void(*)(void *,const void *,unsigned))(s->base+0xa134c))(obj,shen_death_end_script,0);
    s->calls++;return 1;
}
unsigned shen_gu_death_corpse(void *obj,unsigned (*original)(void *)) {
    ShenDeathTail *s=&shen_death_tail;
    if(s->owner!=(unsigned)obj || s->phase!=1 || !dt_scope(s->base,obj))return original(obj);
    unsigned rec=DT(unsigned,obj,0x1428),old=DT(unsigned,obj,0x75f0);
    if(!old){s->errors++;return (unsigned)-1;}
    /* Do not mutate the shared dtbparts resource. ABA9C reads these two fields
     * from a temporary per-call view. Other resource fields retain their bytes.
     * FU bone2 maps to GU id0 in this model. flags1 takes Y from record+5B4,
     * matching the source corpse's ground-Y rule. Native size applies once. */
    unsigned char view[0x90] __attribute__((aligned(4)));
    for(unsigned i=0;i<sizeof(view);i++)view[i]=DT(DT8,old,i);
    struct {unsigned char kind,count,pad[2];float radius;unsigned char b8,joint,b10,b11;} point={0,5,{0,0},770.f,0,0,0,0};
    DT(unsigned,view,0x6c)=(unsigned)&point;DT(DT8,view,0x8e)=1;
    DT(unsigned,obj,0x75f0)=(unsigned)view;
    unsigned handle=((unsigned(*)(void *,unsigned,unsigned,unsigned))(s->base+0xaba9c))(obj,0,1,0);
    DT(unsigned,obj,0x75f0)=old;DT(unsigned,rec,0x5d38)=handle;
    s->carve_calls++;if(handle==(unsigned)-1)s->errors++;
    return handle;
}
void shen_gu_death_tail_reset(void *obj) {
    if(shen_death_tail.owner!=(unsigned)obj)return;
    for(unsigned i=0;i<sizeof(shen_death_tail);i++)((volatile DT8 *)&shen_death_tail)[i]=0;
}
