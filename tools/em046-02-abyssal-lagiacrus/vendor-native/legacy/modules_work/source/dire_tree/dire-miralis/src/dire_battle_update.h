/* Source258AE20..258B33C species update prefix. Reuses the actual18-slot
 * queue and persistent burst at their original positions. Charge sound
 *258B33C..258B724 is a subsequent stage, including under suppression.
 * Normal actor physics/EMC are separate engine owners. */
#ifndef DIRE_BATTLE_UPDATE_H
#define DIRE_BATTLE_UPDATE_H
#include "dire_battle_flow.h"
#include "dire_parts.h"
typedef struct {
    DireBattleFlow flow;
    DireParts parts;
    uint32_t previous_rage; /* self2128 */
    uint8_t rage,previous_part; /* recordA14,self216C */
    uint16_t body_flags; /* record976 */
    int32_t part_health,part_max; /* record8B8/8BC */
    uint8_t sound_owner; /* inline record byte2 */
} DireBattleUpdate;
static inline bool dire_update_counter(void *context,unsigned index,unsigned *value) {
    float f=0;return dire_battle_call(context,0x25c7874,index,0,0,0,0,0,value,&f);
}
static inline bool dire_update_flare(void *context,int part) {
    unsigned r=0;float f=0;
    return dire_battle_call(context,0x258a2b8,(unsigned)part,0,0,0,0,0,&r,&f);
}
static inline bool dire_update_fire(void *context,unsigned kind,int part,unsigned payload) {
    unsigned r=0;float f=0;
    return dire_battle_call(context,0x258a7f4,kind,(unsigned)part,payload,0,0,0,&r,&f);
}
static inline bool dire_battle_update_prefix(DireBattleUpdate *s,float dt,DireBattleHost *h) {
    DireBattleState *b=&s->flow.battle;unsigned r=0;float f=0;bool changed=false;
#define U(api,a) do {if(!dire_battle_call(h,api,a,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    if(s->previous_rage!=s->rage){U(0x25a0d70,0);changed=!!r;}
    U(0x25a08b4,0);
    if(!r) {
        if(changed)for(unsigned i=0;i<3;i++) {
            unsigned part=i==0?2:i==1?3:5;
            U(0x25c7874,part);if(r<2)U(0x25c77f8,part);
        }
        U(0x25c7874,4);
        if(r<2 && !((float)s->part_health/(float)s->part_max>0.5f))b->paired_flags|=1;
        else b->paired_flags&=~1u;
        U(0x25c7874,5);
        if(r>=2)s->body_flags|=0x8000;else s->body_flags&=0x7fff;
        U(0x25c7874,1);bool present=!!r;
        if(present) {
            U(0x25c7874,4);
            if(r>=2)s->body_flags|=0x4200;
            else if(b->paired_flags&1)s->body_flags=(s->body_flags&0xbfff)|0x200;
            else present=false;
        }
        if(!present)s->body_flags=(s->body_flags|0x4000)&0xfdff;
        U(0x25c7874,3);
        if(r) {
            s->body_flags|=0x2000;U(0x25c7874,3);
            if(r>=2)s->body_flags|=0x800;else s->body_flags&=0xf7ff;
        } else s->body_flags&=0xd7ff;
        U(0x25c7874,2);
        if(r) {
            s->body_flags|=0x1000;U(0x25c7874,2);
            if(r>=2)s->body_flags|=0x400;else s->body_flags&=0xfbff;
        } else s->body_flags&=0xebff;
        U(0x21119b8,0);
        if(r!=692) {
            float step=dt*0.5f;
            if(b->phase.mode==2)b->phase_meter=fmaf(0.10000000149011612f,step,b->phase_meter);
            else if(b->phase.mode==0)b->phase_meter=fmaf(-0.06666669994592667f,step,b->phase_meter);
        }
        if(changed)b->phase_meter+=50.0f;
        U(0x25a42c4,2);
        if(s->previous_part!=r){U(0x25a42c4,2);if(r)b->phase_meter+=30.0f;}
        DirePartServices parts={h,dire_update_counter,dire_update_flare,dire_update_fire};
        if(!dire_parts_step(&s->parts,dt,false,&parts))return dmcap_false(__FILE__,__func__,__LINE__);
        dire_flow_timer(&s->flow,dt);
    }
    s->previous_rage=s->rage;
    U(0x25a42c4,2);s->previous_part=(uint8_t)r;b->phase.flag_2c6=1;
    if(!dire_burst_step(b,dt,h))return dmcap_false(__FILE__,__func__,__LINE__);
#undef U
    return true;
}
static inline bool dire_battle_charge_point(DireBattleState *s,unsigned bone,float out[3],DireBattleHost *h) {
    DireBattleCommand q={.api=0x20be7a4,.a={bone}};
    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<3;i++)out[i]=q.result?q.local[i]:s->position[i];
    return true;
}
static inline bool dire_battle_charge_sound(DireBattleHost *h,unsigned owner,unsigned sound,
        const float point[3],float height) {
    /*20907F0 returns an8B source sound handle. Both words remain typed
     * service data; its source vtable is never called as a GU pointer. */
    DireBattleCommand handle={.api=0x20907f0,.a={owner+63}};
    if(!h->call(h->context,&handle))return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleCommand q={.api=0x20939ac,.a={handle.a[1],handle.a[2],sound,owner,0},
        .local={point[0],point[1]+height,point[2],0}};
    return h->call(h->context,&q);
}
static inline bool dire_battle_update(DireBattleUpdate *s,float dt,DireBattleHost *h) {
    if(!dire_battle_update_prefix(s,dt,h))return dmcap_false(__FILE__,__func__,__LINE__);
    DireBattleState *b=&s->flow.battle;if(!b->charge_state)return true;
    float point[3][3];
    if(!dire_battle_charge_point(b,72,point[0],h) ||
       !dire_battle_charge_point(b,62,point[1],h))return dmcap_false(__FILE__,__func__,__LINE__);
    if(b->charge_state!=1 && b->charge_state!=2)return true;
    if(b->charge_state==2 && !dire_battle_charge_point(b,141,point[2],h))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<(b->charge_state==2?6u:4u);i++) {
        const unsigned sounds[]={96,196,95,195,99,199};
        if(!dire_battle_charge_sound(h,s->sound_owner,sounds[i],point[i/2],i<4?300:550))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
#endif
