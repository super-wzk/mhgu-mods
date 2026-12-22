/* Opt-in source body attacks. Private attack vtables; original manager traversal,
 * geometry, filtering, target history, defense and HP paths stay native.
 * No heap, direct HP writes, or changes to monster/quest multipliers.
 */
#include "body_attack_runtime.h"
#include "body_attack_assets.h"
#define V(t,p,o) (*(volatile t *)((unsigned char *)(p)+(o)))
#define FN(t,r) ((t)(shen_foot_state.base+(r)))
typedef unsigned U;
typedef struct {
    ShenBodyAttackWindow window;
    U id, serial, attempted, action, area, tick_update, have_tick;
} Foot;
typedef struct {
    U base,owner,record,hde,hts,update,have_update,clip,area,status;
    U saved_vt[2],vt[10];
    Foot foot[2];
    U events,arms,closes,ticks,contacts,overflows,resource_misses,unsupported;
    float tick,increment;
    U player,player_hp,have_player;
} FootState;
FootState shen_foot_state;
typedef struct {
    U sequence,event,update,owner,area,clip,id,slot,serial,phase,remaining,reason;
    U target,hp,enabled,result;
    float tick,increment,xyz[3],multiplier,pending_damage;
} FootLog;
struct {U head,count,sequence,dropped; FootLog logs[64];} shen_foot_logs;

static void zero(void *p,U n) {for(U i=0;i<n;i++)((volatile unsigned char *)p)[i]=0;}
static U attack(U slot) {return shen_foot_state.record+0x998u+slot*0xb8u;}
static int valid_owner(void) {
    FootState *s=&shen_foot_state;
    return s->owner && V(U,s->owner,0x1428)==s->record && V(int,s->record,0x370)>0;
}
static int same_instance(U slot) {
    Foot *f=shen_foot_state.foot+slot; U a=attack(slot);
    return f->attempted && V(U,a,0xc)==shen_foot_state.owner &&
        V(unsigned short,a,0x34)==f->serial;
}
static void log_event(U event,U slot,U reason,U target) {
    FootState *s=&shen_foot_state;
    FootLog *l=&shen_foot_logs.logs[shen_foot_logs.head];zero(l,sizeof(*l));
    l->sequence=++shen_foot_logs.sequence;l->event=event;l->update=s->update;
    l->owner=s->owner;l->area=s->area;l->clip=s->clip;l->slot=slot;l->reason=reason;
    l->tick=s->tick;l->increment=s->increment;l->target=target;
    if(s->owner && V(U,s->owner,0x1428)==s->record) {
        for(U i=0;i<3;i++)l->xyz[i]=V(float,s->owner,0x40+4*i);
        l->multiplier=V(float,s->record,0x384);
    }
    if(slot<2) {
        Foot *f=s->foot+slot;l->id=f->id;l->serial=f->serial;
        l->phase=f->window.phase;l->remaining=f->window.remaining;
        if(same_instance(slot)){l->enabled=V(unsigned char,attack(slot),5);l->result=V(unsigned char,attack(slot),6);}
    }
    /* Other collision targets need not have a hunter-sized object layout. */
    if(target && s->have_player && target==s->player) {
        /* Native1796C0/C8 use LDRH/STRH, not a float load/store. Retain the
         * log float slot for ABI compatibility, convert the observed u16. */
        l->hp=V(unsigned short,target,0x13d6);
        l->pending_damage=(float)V(unsigned short,target,0x321c);
    }
    shen_foot_logs.head=(shen_foot_logs.head+1)%64;
    if(shen_foot_logs.count<64)shen_foot_logs.count++;else shen_foot_logs.dropped++;
}
static void close_slot(U slot,U reason) {
    Foot *f=shen_foot_state.foot+slot;
    if(!f->id)return;
    if(same_instance(slot))FN(void(*)(void *,U),0x7e048)((void *)shen_foot_state.owner,slot);
    f->window.phase=0;log_event(3,slot,reason,0);shen_foot_state.closes++;
    zero(f,sizeof(*f));
}
/* Called BEFORE owner destructor, or handback while object still exists.
 * Attack objects retain their own HTS reference until native rearm/destruction.
 * We release only the two references returned by the resource manager. */
void shen_foot_release(void *owner,U reason) {
    FootState *s=&shen_foot_state;
    if(!s->owner || s->owner!=(U)owner)return;
    if(V(U,owner,0x1428)==s->record) {
        for(U i=0;i<2;i++) {
            close_slot(i,reason);
            if(V(U,attack(i),0)==(U)(s->vt+2))V(U,attack(i),0)=s->saved_vt[i];
        }
    }
    log_event(8,2,reason,0);
    if(s->hde)FN(void(*)(U),0x887660)(s->hde);
    if(s->hts)FN(void(*)(U),0x887660)(s->hts);
    s->owner=s->record=s->hde=s->hts=s->have_update=s->have_player=0;
    s->status=0;
}
static U find(U key,U type) {
    U mgr=V(U,shen_foot_state.base,0x2126a64);
    if(!mgr)return 0;
    U fn=V(U,V(U,mgr,0),0x38);
    return ((U(*)(U,U,U,U))fn)(mgr,fn,key,type);
}
static void foot_tick(void *a) {
    FootState *s=&shen_foot_state;U slot;
    for(slot=0;slot<2;slot++)if((U)a==attack(slot))break;
    if(slot==2 || !s->owner) {FN(void(*)(void *),0x16919c)(a);return;}
    Foot *f=s->foot+slot;
    if(!valid_owner() || V(unsigned char,s->owner,0x1054)!=s->area) {
        close_slot(slot,4);FN(void(*)(void *),0x16919c)(a);return;
    }
    if(!f->id) {
        /* A host rearm in a slot reserved by this controlled test is unexpected.
         * Disable only this attack, not the object or its HP lifecycle. */
        if(V(unsigned char,a,5)) {FN(void(*)(void *,U),0x7e048)((void *)s->owner,slot);log_event(9,slot,5,0);}
        FN(void(*)(void *),0x16919c)(a);return;
    }
    if(f->window.phase==1 && !f->attempted) {
        /* A source reservation is not yet a native attack instance. The
         * manager visits disabled slots too; preserve this reservation. */
        if(V(unsigned char,a,5))FN(void(*)(void *,U),0x7e048)((void *)s->owner,slot);
        FN(void(*)(void *),0x16919c)(a);return;
    }
    if(!same_instance(slot) || !V(unsigned char,a,5) ||
       V(unsigned short,s->owner,0x4b4)!=f->action || f->window.phase!=2) {
        close_slot(slot,6);FN(void(*)(void *),0x16919c)(a);return;
    }
    if(V(float,a,0x5c)!=0) {close_slot(slot,7);FN(void(*)(void *),0x16919c)(a);return;}
    float saved=V(float,a,0x60);
    V(float,a,0x60)=1.f;
    FN(void(*)(void *),0x16919c)(a);
    V(float,a,0x60)=saved;
    s->ticks++;
    if(f->have_tick && f->tick_update==s->update)log_event(9,slot,8,0);
    f->have_tick=1;f->tick_update=s->update;
    if(!V(unsigned char,a,5))close_slot(slot,9);
    else log_event(4,slot,0,0);
}
static int attach(U base,void *owner) {
    FootState *s=&shen_foot_state;
    if(s->owner)return s->owner==(U)owner && s->record==V(U,owner,0x1428);
    s->base=base;
    U hde=find(SHEN_FOOT_HDE_KEY,0x70bb64ba),hts=find(SHEN_FOOT_HTS_KEY,0x5653c1b0);
    if(!hde || !hts) {
        if(hde)FN(void(*)(U),0x887660)(hde);
        if(hts)FN(void(*)(U),0x887660)(hts);
        s->resource_misses++;s->status=2;return 0;
    }
    U rec=V(U,owner,0x1428);
    if(!rec || V(U,rec,0x998)!=base+0x173eb2c || V(U,rec,0xa50)!=base+0x173eb2c) {
        FN(void(*)(U),0x887660)(hde);FN(void(*)(U),0x887660)(hts);s->status=3;return 0;
    }
    s->owner=(U)owner;s->record=rec;s->hde=hde;s->hts=hts;
    for(U i=0;i<10;i++)s->vt[i]=V(U,base+0x173eb24,4*i);
    s->vt[8]=(U)foot_tick;
    for(U i=0;i<2;i++) {
        s->saved_vt[i]=V(U,attack(i),0);
        FN(void(*)(void *,U),0x7e048)(owner,i);
        V(U,attack(i),0)=(U)(s->vt+2);
        zero(s->foot+i,sizeof(Foot));
    }
    s->status=1;s->have_update=0;log_event(1,2,0,0);return 1;
}
static void arm(U slot) {
    FootState *s=&shen_foot_state;Foot *f=s->foot+slot;
    U old_hde=V(U,s->owner,0x75d4),old_hts=V(U,s->owner,0x75dc);
    /* Borrow private resources synchronously for native attackEx. Its own
     * HTS retain is authoritative; no lasting owner resource replacement. */
    V(U,s->owner,0x75d4)=s->hde;V(U,s->owner,0x75dc)=s->hts;
    U result=FN(U(*)(void *,U,U,U),0x7dc2c)((void *)s->owner,slot,f->id,0);
    V(U,s->owner,0x75d4)=old_hde;V(U,s->owner,0x75dc)=old_hts;
    f->attempted=1;f->serial=V(unsigned short,attack(slot),0x34);
    if(result!=1 || !V(unsigned char,attack(slot),5)) {close_slot(slot,10);return;}
    if(f->id>=26 && f->id<=31 && same_instance(slot))
        V(unsigned char,attack(slot),0x36)|=0x10u; /* radial, FU record 9 +5 */
    s->arms++;log_event(2,slot,V(unsigned char,s->owner,0xb720)?11u:0u,0);
}
void shen_foot_sample(U base,void *owner,U update,U clip,const ShenBodyAttackClock *clock) {
    FootState *s=&shen_foot_state;
    if(!owner || !clock || !attach(base,owner))return;
    if(!valid_owner()){shen_foot_release(owner,12);return;}
    U area=V(unsigned char,owner,0x1054),action=V(unsigned short,owner,0x4b4);
    if(s->have_update && update==s->update)return;
    if(s->have_update && (clip!=s->clip || area!=s->area))
        for(U i=0;i<2;i++)close_slot(i,13);
    s->update=update;s->have_update=1;s->clip=clip;s->area=area;
    s->tick=clock->current;s->increment=clock->increment;
    /* Descriptor pass precedes current-update requests: phase1 created below
     * cannot become eligible until the NEXT accepted source update. */
    for(U i=0;i<2;i++) {
        Foot *f=s->foot+i;
        if(!f->id)continue;
        if(f->action!=action || (f->attempted && !same_instance(i))) {close_slot(i,14);continue;}
        shen_fu_body_attack_window(&f->window);
        if(f->window.phase!=2)close_slot(i,15);
        else if(!f->attempted)arm(i);
    }
    U ids[8],count=shen_fu_body_attack_events(clip,clock,ids,8);
    if(count>8){s->overflows++;log_event(9,2,16,0);return;}
    for(U k=0;k<count;k++) {
        const ShenAttackSource *source=0;
        for(U j=0;j<sizeof(shen_attack_sources)/sizeof(shen_attack_sources[0]);j++)
            if(shen_attack_sources[j].id==ids[k]){source=shen_attack_sources+j;break;}
        if(!source){s->unsupported++;continue;}
        U i;for(i=0;i<2;i++)if(!s->foot[i].id)break;
        if(i==2){s->overflows++;log_event(9,2,17,0);continue;}
        Foot *f=s->foot+i;zero(f,sizeof(*f));f->id=ids[k];f->action=action;f->area=area;
        f->window.phase=1;f->window.delay=source->delay;f->window.remaining=source->remaining;
        s->events++;log_event(5,i,0,0);
    }
    /* Reacquire local hunter each time; never keep a target pointer alive by
     * assumption across destruction/area changes. HP observation only. */
    U mgr=V(U,base,0x1885b58),p=mgr?FN(U(*)(U),0x276278)(mgr):0;
    if(p && V(unsigned char,p,0x1054)==area) {
        U hp=V(unsigned short,p,0x13d6);
        U changed=!s->have_player || s->player!=p || s->player_hp!=hp;
        s->player=p;s->player_hp=hp;s->have_player=1;
        if(changed)log_event(7,2,0,p);
    } else s->have_player=0;
}
void shen_foot_result(void *a,U flags,void *target) {
    FootState *s=&shen_foot_state;
    if(!s->owner || !target)return;
    for(U i=0;i<2;i++)if((U)a==attack(i) && same_instance(i)) {
        s->contacts++;log_event(6,i,flags,(U)target);return;
    }
}
