/* em075 common action owner. All intercepted services below execute source
 * semantics against the SAME tail/admission/common/flow state. External
 * services retain their typed boundary; no source address is a GU address. */
#ifndef DIRE_ACTION_OWNER_H
#define DIRE_ACTION_OWNER_H
#include "dire_action_tail.h"
#include "dire_battle_update.h"

typedef struct {
    uint8_t slot_enabled[2],slot_state[2]; /* BC5/C41,CE4/CE5 */
    uint8_t reset_flags[5]; /* A16..A1A */
    uint8_t previous_area,blocked; /*128,BBD */
    uint16_t status_bits; /*8A0, NOT AF8 or9C */
    int16_t field_ad6;
    float area_timer; /*124 */
} DireActionCleanup;

typedef struct {
    DireActionTailHost tail;
    DireActionCleanup cleanup;
    /* Optional carrier transport for the two source25A4190 stores. Invoke
     * at the real accepted-admission cleanup, never on a rejected request. */
    bool (*clear_body_slots)(void *);
    void *body_context;
} DireActionOwner;

static inline bool dire_action_policy(unsigned api,unsigned category,unsigned action,unsigned *result) {
    static const uint8_t first[]={124,130,139,149,156,187,232,238};
    static const uint8_t second[]={122,123,128,129,137,138,147,148,154,155,185,186,230,231,236,237,248};
    static const uint8_t fourth[]={125,126,127,131,140,150,157,188,233,239};
    const uint8_t *list;unsigned n;
    *result=0;
    if(api==0x25a45c4){*result=category==11 && action>=26 && action<=28;return true;}
    if(api==0x25a425c){list=first;n=sizeof first;}
    else if(api==0x25a4480){list=second;n=sizeof second;}
    else if(api==0x25a4600){list=fourth;n=sizeof fourth;}
    else return dmcap_false(__FILE__,__func__,__LINE__);
    if(category==10)for(unsigned i=0;i<n;i++)if(action==list[i]){*result=1;break;}
    return true;
}

static inline bool dire_action_owner_call(void *context,DireBattleCommand *q) {
    DireActionOwner *h=context;DireActionTail *t=h->tail.state;
    DireActionCleanup *s=&h->cleanup;
    if(dire_action_policy(q->api,q->a[0],q->a[1],&q->result))return true;
    q->result=0;
    switch(q->api) {
    case 0x25a0d70:q->result=t->admission->common->rage==1;return true;
    case 0x25a0d88:
        q->result=t->admission->common->status==2 || t->admission->common->status==3;return true;
    case 0x25a08b4: {
        DireBattleFlow *f=t->admission->common->change->flow;
        q->result=f->category==11 || f->category==14 || (f->category==12 && f->action==255);
        return true;
    }
    case 0x25a41b0:
        for(unsigned i=0;i<2;i++)s->slot_enabled[i]=s->slot_state[i]=0;
        return !h->clear_body_slots || h->clear_body_slots(h->body_context);
    case 0x25a41e4:
        t->admission->field_a15=0;
        if(!q->a[0]){s->previous_area=(uint8_t)q->a[1];s->area_timer=1800.0f;}
        return true;
    case 0x25a420c:case 0x25a421c:case 0x25a422c:case 0x25a423c:case 0x25a424c:
        s->reset_flags[(q->api-0x25a420c)/16]=0;return true;
    case 0x25a3f38:q->result=(s->status_bits&q->a[0])!=0;return true;
    case 0x25a3f50:q->result=s->blocked;return true;
    case 0x25a479c:s->status_bits&=(uint16_t)~q->a[0];return true;
    case 0x25a42dc:t->status_flags&=(uint8_t)~q->a[0];return true;
    case 0x25a3f18:t->rethink=1;return true;
    case 0x25a3f28:t->rethink=0;return true;
    case 0x25a45ec:t->field_ace=0;t->status_flags&=(uint8_t)~8u;return true;
    case 0x25a440c:case 0x25a4530:case 0x25a46d4: {
        /* Real em075 status48/44/4C are NULL. Lookup still occurs BEFORE
         * clearing flags;46D4 still rescales the existing signed AD6. */
        float multiplier;
        if(!h->tail.parameter(h->tail.resource_context,2,q->api==0x25a46d4?0x14:0x1c,&multiplier))return dmcap_false(__FILE__,__func__,__LINE__);
        if(q->api==0x25a440c)t->status_flags&=(uint8_t)~4u;
        else if(q->api==0x25a4530)t->status_flags&=(uint8_t)~0x41u;
        else {
            t->status_flags&=(uint8_t)~0x10u;
            float value=fmaf((float)s->field_ad6,multiplier,0.00009999999747378752f);
            uint32_t converted=0;
            if(value>=-2147483648.0f && value<2147483648.0f)converted=(uint32_t)(int32_t)value;
            s->field_ad6=(int16_t)(uint16_t)converted;
        }
        return true;
    }
    default:return h->tail.other.call(h->tail.other.context,q);
    }
}
static inline bool dire_action_owner_flags(void *context,unsigned object,unsigned flags) {
    DireActionOwner *h=context;
    return h->tail.other.effect_flags(h->tail.other.context,object,flags);
}
static inline DireActionTailHost dire_action_owner_tail(DireActionOwner *h) {
    DireActionTailHost tail=h->tail;
    tail.other=(DireBattleHost){h,dire_action_owner_call,dire_action_owner_flags};
    return tail;
}
static inline bool dire_action_owner_request(DireActionOwner *h,unsigned category,unsigned action,
        unsigned kind,unsigned *disposition) {
    DireActionTailHost tail=dire_action_owner_tail(h);
    return dire_action_tail_request(&tail,category,action,kind,disposition);
}
static inline bool dire_action_owner_flow_request(DireActionOwner *h,bool deferred,unsigned category,unsigned action) {
    DireActionTailHost tail=dire_action_owner_tail(h);
    return dire_action_tail_flow_request(&tail,deferred,category,action);
}
static inline bool dire_action_owner_flow_step(DireActionOwner *h) {
    DireActionTailHost tail=dire_action_owner_tail(h);
    return dire_action_tail_flow_step(&tail);
}
/* The species updater must share its embedded flow with admission. Bind the
 * already-constructed source state; never copy a fixture's flow each tick. */
static inline void dire_action_owner_bind(DireActionOwner *h,DireBattleUpdate *update) {
    h->tail.state->admission->common->change->flow=&update->flow;
}
static inline bool dire_action_owner_species(DireActionOwner *h,DireBattleUpdate *update,float dt) {
    update->rage=h->tail.state->admission->common->rage;
    DireActionTailHost tail=dire_action_owner_tail(h);
    DireBattleHost host={&tail,dire_action_tail_call,dire_action_tail_flags};
    return dire_battle_update(update,dt,&host);
}
#endif
