/* Source25A53E8 and25A47B0. Keep source admission policy rather than calling
 * GU76154 as if the category guards and callbacks were interchangeable.
 * Common actor/network services and25A4E24 remain typed owner operations. */
#ifndef DIRE_ACTION_ADMISSION_H
#define DIRE_ACTION_ADMISSION_H
#include "dire_action_common.h"
#include "dire_battle_request.h"

typedef struct {
    DireActionCommon *common;
    uint16_t status_count; /* sourceA04 */
    uint8_t action_flags; /* A1E, distinct from battle.record_flags at9C */
    uint8_t phase6,phase7,field_106,field_f2,field_ce7,field_33a,field_a15;
    float status_timer; /*8A4, used only by kind4 */
} DireActionAdmission;
enum {DIRE_ADMISSION_REJECTED,DIRE_ADMISSION_ACCEPTED,DIRE_ADMISSION_NETWORK_DEFERRED};

static inline void dire_admission_install(DireActionAdmission *s,uint8_t category,
        uint8_t action,unsigned seed) {
    DireBattleFlow *f=s->common->change->flow;
    f->battle.phase.phase=s->phase6=s->phase7=0;
    f->category=category;f->action=action;f->battle.action_seed=(uint16_t)seed;
    s->action_flags&=(uint8_t)~0x70u; /*25A47B0 clears40/10/20 */
}
static inline bool dire_admission_request(DireActionAdmission *s,unsigned category,
        unsigned action,unsigned kind,DireBattleHost *h,unsigned *disposition) {
    DireActionCommon *c=s->common;DireActionChange *change=c->change;
    DireBattleFlow *f=change->flow;DireBattleState *b=&f->battle;
    uint8_t cat=(uint8_t)category,num=(uint8_t)action;
    unsigned r=0,seed=0;float fp=0;*disposition=DIRE_ADMISSION_REJECTED;
#define A(api,x,y,z) do {if(!dire_battle_call(h,api,x,y,z,0,0,0,&r,&fp))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    /* Guards precede pending-clear and all callbacks. Kind1 is forced. */
    if(kind!=1) {
        if(f->category==11 && !(cat==12 && num==255))return true;
        if(f->category==14 && !(cat==11 && num>=16 && num<=19))return true;
    }
    f->pending=0;
    if(kind==0 || kind==5) {
        A(DM_READY,0,0,0);if(!r)return true;
        if(c->status==1 && c->rage!=1) {
            A(0x25a3f38,4,0,0);
            if(!r) {A(0x25a3f50,0,0,0);if(!r)A(0x25a3fc0,2,0,0);}
        } else if(c->status==3 && s->status_count)A(0x25a3fc0,0,0,0);
    }
    /* The original re-queries authority; do not cache the first answer. */
    A(DM_READY,0,0,0);
    if(kind!=3 && (r || kind==1)) {
        uint8_t previous_cat,previous_num;
        do {
            previous_cat=cat;previous_num=num;
            if(!dire_action_change_pre(change,&cat,&num,h))return dmcap_false(__FILE__,__func__,__LINE__);
        } while(cat!=previous_cat || num!=previous_num);
    }
    if(kind==3 || kind==4)seed=b->action_seed;
    else {
        if(kind!=2)A(0x25a2cbc,0,0,0);
        A(0x211acf4,1,0,0);seed=r;
        if((kind==0 || kind==5) && (b->record_flags&8)) {
            A(0x25a408c,cat,num,seed);
            /* Source22579FC(manager, actor_record,1,0): actor_record is
             * implicit in the typed owner's context, not a guessed pointer. */
            A(0x22579fc,1,0,0);
            if(kind!=5) {
                A(0x20fbd24,0,0,0);
                if((int32_t)r>0) {
                    A(0x25a40a0,cat,num,0);
                    *disposition=DIRE_ADMISSION_NETWORK_DEFERRED;return true;
                }
            }
        }
    }
    s->field_ce7=4;A(0x25a41b0,0,0,0);
    if(s->field_a15)A(0x25a41e4,0,b->area,0);
    else A(0x25a41e4,1,0,0);
    A(0x25a420c,0,0,0);A(0x25a421c,0,0,0);A(0x25a422c,0,0,0);
    A(0x25a423c,0,0,0);A(0x25a424c,0,0,0);s->field_106=0;
    if(kind==2)s->field_f2=1;
    else {
        s->action_flags&=(uint8_t)~2u;
        static const unsigned tests[]={0x25a425c,0x25a4480,0x25a45c4,0x25a4600};
        static const unsigned flags[]={4,1,8,16};
        static const unsigned clears[]={0x25a440c,0x25a4530,0x25a45ec,0x25a46d4};
        for(unsigned i=0;i<4;i++) {
            A(tests[i],cat,num,0);
            if(!r) {A(0x25a42c4,flags[i],0,0);if(r)A(clears[i],0,0,0);}
        }
        if(kind==4) {
            A(0x25a3f38,2,0,0);
            /* PPC bgt skips only GT, so unordered follows the cleanup path. */
            if(r && !(s->status_timer>0))A(0x25a479c,2,0,0);
            A(0x25a3f38,8,0,0);if(r)A(0x25a479c,8,0,0);
        }
        b->source_d18=0;s->field_33a=3;s->field_f2=0;
    }
    dire_admission_install(s,cat,num,seed);
    /* The real common owner must run species post at its original position,
     * including the existing composed post, and retain the rest of25A4E24.
     * Do not double-call post or silently replace the common tail with it. */
    A(0x25a4e24,cat,num,0);
    *disposition=DIRE_ADMISSION_ACCEPTED;
#undef A
    return true;
}
typedef struct {DireActionAdmission *state;DireBattleHost other;} DireActionAdmissionHost;
static inline bool dire_admission_call(void *context,DireBattleCommand *q) {
    DireActionAdmissionHost *h=context;
    if(dire_battle_source_request(q))return true;
    if(q->api==0x25a53e8) {
        unsigned disposition=0;
        if(!dire_admission_request(h->state,q->a[0],q->a[1],q->a[2],&h->other,&disposition))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=0; /* source is void; service success is NOT acceptance */
        return true;
    }
    return h->other.call(h->other.context,q);
}
static inline bool dire_admission_flags(void *context,unsigned object,unsigned flags) {
    DireActionAdmissionHost *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
static inline bool dire_admission_flow_request(DireActionAdmissionHost *h,bool deferred,
        unsigned category,unsigned action) {
    DireBattleHost host={h,dire_admission_call,dire_admission_flags};
    return dire_flow_request(h->state->common->change->flow,deferred,category,action,&host);
}
static inline bool dire_admission_flow_step(DireActionAdmissionHost *h) {
    DireBattleHost host={h,dire_admission_call,dire_admission_flags};
    return dire_flow_step(h->state->common->change->flow,&host);
}
#endif
