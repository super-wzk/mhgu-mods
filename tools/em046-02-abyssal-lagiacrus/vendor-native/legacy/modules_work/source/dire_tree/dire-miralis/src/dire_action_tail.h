/* Source25A4E24 accepted-action tail. Resolve the instance resource BEFORE
 * species post; retain reaction/death notifications after it. No GU76154 or
 * GU75224, no second post, no extra frame, and no guessed native field map. */
#ifndef DIRE_ACTION_TAIL_H
#define DIRE_ACTION_TAIL_H
#include "dire_action_admission.h"

typedef struct {
    DireActionAdmission *admission;
    uint8_t instance_id,resource_variant; /* record3/A,259E77C query keys */
    uint16_t entity_id; /* record1C */
    uint8_t rethink,status_flags; /*102,AF8 */
    uint8_t field_33c,field_33d,field_33e,field_33f;
    uint8_t field_bb8,field_bb9,field_bba,field_846;
    uint16_t field_94c,status_base,rage_count; /*94C,A02,A0C */
    float field_a94,field_af0,field_af4,field_948,field_848;
    float status_elapsed,rage_elapsed,idle_timer; /* A08,A10,400 */
    uint8_t inactive_status_flags,repeat_count0,repeat_count1; /* AF9,A9A,A9B */
    uint16_t field_ace,field_adc;
    int16_t field_ade;
    float status_duration,repeat_duration; /* AFC,B00 */
} DireActionTail;

/* Resolve259E77C ->20F17D0(instance_id,variant) BEFORE post, retain that
 * resource identity, and read its byte+F at the original late death position.
 * Never dereference a guest pointer in C or invent a resource default. */
typedef bool (*DireActionTailResource)(void *,unsigned,unsigned,unsigned *);
typedef bool (*DireActionTailKind)(void *,unsigned,uint8_t *);
/* Resolve the requested259E794 row at this call, then copy its float column.
 * No fixed selector index, guessed GU offset or fallback parameter. */
typedef bool (*DireActionTailParameter)(void *,unsigned,unsigned,float *);
typedef struct {
    DireActionTail *state;
    DireBattleHost other;
    void *resource_context;
    DireActionTailResource resource;
    DireActionTailKind resource_kind;
    DireActionTailParameter parameter;
} DireActionTailHost;

/*25A3FC0/25A3F80/25A3FB8: em075's actually loaded status+3C is NULL.
 * The absent action-adjustment table still uses the ORIGINAL3600 timer when
 * entering status2; absence is not permission to skip the state change. */
static inline void dire_action_tail_status(DireActionTail *s,unsigned status) {
    DireActionAdmission *a=s->admission;
    a->common->status=(uint8_t)status;
    if(status==0)a->action_flags&=(uint8_t)~1u;
    else if(status==2){a->action_flags|=1;s->status_elapsed=3600.0f;}
}
/* Actual em075 status44/48/4C/50/5C are NULL after208649C loading.
 * Some helpers return unchanged; others STILL perform their fallback work. */
static inline bool dire_action_tail_trigger(DireActionTailHost *h,unsigned api,unsigned kind) {
    DireActionTail *s=h->state;
    switch(api) {
    case 0x25a4824:case 0x25a48d8:case 0x25a497c:return true;
    case 0x25a49fc:
        if(kind<=1) {
            uint8_t *count=kind?&s->repeat_count1:&s->repeat_count0;
            unsigned previous=*count;*count=(uint8_t)(previous+1);
            if(*count>20)*count=20; /* byte wrap occurs BEFORE clamp */
            float floor=kind?150.0f:240.0f;
            float duration=(kind?300.0f:900.0f)-(float)((kind?150:300)*previous);
            s->repeat_duration=duration>=floor?duration:floor;
        }
        return true;
    case 0x25a4c9c: {
        float multiplier;
        if(!h->parameter(h->resource_context,2,0x10,&multiplier))return dmcap_false(__FILE__,__func__,__LINE__);
        s->field_adc=0;
        /* NULL50 makes25A4670 leave ADE untouched. Source fmadds adds
         *1004D8A4 before fctiwz; retain that bias, FMA and low16 store. */
        float value=fmaf((float)s->field_ade,multiplier,0.00009999999747378752f);
        uint32_t converted=0;
        if(value>=-2147483648.0f && value<2147483648.0f)converted=(uint32_t)(int32_t)value;
        /* Original invalid fctiwz has zero low16, including NaN/overflow. */
        s->field_ade=(int16_t)(uint16_t)converted;
        return true;
    }
    case 0x25a4d54:
        s->status_duration=100.0f;s->status_flags|=8;
        s->inactive_status_flags&=(uint8_t)~8u;s->field_ace=0;return true;
    default:return dmcap_false(__FILE__,__func__,__LINE__);
    }
}
static inline bool dire_action_tail(DireActionTailHost *h,unsigned category,unsigned action) {
    DireActionTail *s=h->state;DireActionAdmission *a=s->admission;
    DireActionCommon *c=a->common;DireBattleState *b=&c->change->flow->battle;
    uint8_t resource_kind;unsigned resource=0,r=0;float fp=0;
    if(!h->resource(h->resource_context,s->instance_id,s->resource_variant,&resource))return dmcap_false(__FILE__,__func__,__LINE__);
    DireActionCommonHost post={c,h->other};
    if(!dire_action_common_post(&post,category,action))return dmcap_false(__FILE__,__func__,__LINE__);
#define T(api,x,y) do {if(!dire_battle_call(&h->other,api,x,y,0,0,0,0,&r,&fp))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    if(category==10) {
        switch(action) {
        case 124:case 130:case 139:case 149:case 156:case 187:case 232:case 238:
            if(!dire_action_tail_trigger(h,0x25a4824,0))return dmcap_false(__FILE__,__func__,__LINE__);break;
        case 122:case 128:case 137:case 147:case 154:case 185:case 230:case 236:case 248:
            if(!dire_action_tail_trigger(h,0x25a48d8,0))return dmcap_false(__FILE__,__func__,__LINE__);break;
        case 125:case 126:case 127:case 131:case 140:case 150:case 157:case 188:case 233:case 239:
            T(0x2177994,s->instance_id,3);if(!dire_action_tail_trigger(h,0x25a497c,0))return dmcap_false(__FILE__,__func__,__LINE__);break;
        case 182:T(0x2177994,s->instance_id,1);if(!dire_action_tail_trigger(h,0x25a49fc,0))return dmcap_false(__FILE__,__func__,__LINE__);break;
        case 191:case 192:if(!dire_action_tail_trigger(h,0x25a49fc,1))return dmcap_false(__FILE__,__func__,__LINE__);break;
        case 120:case 121:if(!dire_action_tail_trigger(h,0x25a4c9c,0))return dmcap_false(__FILE__,__func__,__LINE__);break;
        default:if(action>=175 && action<182)T(0x2177994,s->instance_id,5);break;
        }
        return true;
    }
    if(category!=11 && category!=14)return true;
    if(category==11) {
        if(action>=26 && action<=28 && !dire_action_tail_trigger(h,0x25a4d54,0))return dmcap_false(__FILE__,__func__,__LINE__);
        /* em075 virtual1CC is actual2589A74: li r3,0; blr. Thus neither
         * keep-EE nor skip-846/848 branch is active for this species. */
        T(0x219753c,19,0);
    }
    /*25A48A4(actor,0): only reset400 when idle_kind changes. */
    if(b->idle_kind!=0){b->idle_kind=0;s->idle_timer=0;}
    /*25A0D50, then25A4D94. Publish the counts before status service. */
    s->rage_count=0;c->rage=0;s->rage_elapsed=0;
    s->status_base=a->status_count=1000;
    dire_action_tail_status(s,0);s->status_elapsed=0;
    s->status_flags&=(uint8_t)~0xf7u; /*25A42DC preserves bit0x08 */
    s->field_33e=s->field_33f=s->field_33c=s->field_33d=0;s->field_a94=0;
    s->field_846=1;s->field_848=-1; /*25A4DE4(actor,-1) */
    s->field_af0=s->field_af4=s->field_948=0;s->field_94c=0;
    b->phase.flag_ee=0;
    s->field_bba=s->field_bb8=0;s->field_bb9=255;s->rethink=0; /*25A3F28 */
    if(category==11) {
        if(!h->resource_kind(h->resource_context,resource,&resource_kind))return dmcap_false(__FILE__,__func__,__LINE__);
        T(0x25cc734,action,resource_kind);
        T(0x20fc638,r?5:1,0);
        /* Source actor/record arguments are implicit in typed owner context. */
        T(0x2177834,0,0);
    } else {
        T(0x20f66a8,s->entity_id,0);
        T(0x20fc638,6,0);
        T(0x2177834,0,1);
    }
#undef T
    return true;
}
static inline bool dire_action_tail_call(void *context,DireBattleCommand *q) {
    DireActionTailHost *h=context;
    if(q->api==0x25a42c4) {
        q->result=(h->state->status_flags&q->a[0])!=0;return true;
    }
    if(q->api==0x25a3fc0) {
        dire_action_tail_status(h->state,q->a[0]);q->result=0;return true;
    }
    if(q->api==0x25a4e24) {
        if(!dire_action_tail(h,q->a[0],q->a[1]))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=0;return true;
    }
    return h->other.call(h->other.context,q);
}
static inline bool dire_action_tail_flags(void *context,unsigned object,unsigned flags) {
    DireActionTailHost *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
static inline bool dire_action_tail_request(DireActionTailHost *h,unsigned category,
        unsigned action,unsigned kind,unsigned *disposition) {
    DireBattleHost owner={h,dire_action_tail_call,dire_action_tail_flags};
    return dire_admission_request(h->state->admission,category,action,kind,&owner,disposition);
}
static inline bool dire_action_tail_flow_request(DireActionTailHost *h,bool deferred,
        unsigned category,unsigned action) {
    DireBattleHost owner={h,dire_action_tail_call,dire_action_tail_flags};
    DireActionAdmissionHost admission={h->state->admission,owner};
    return dire_admission_flow_request(&admission,deferred,category,action);
}
static inline bool dire_action_tail_flow_step(DireActionTailHost *h) {
    DireBattleHost owner={h,dire_action_tail_call,dire_action_tail_flags};
    DireActionAdmissionHost admission={h->state->admission,owner};
    return dire_admission_flow_step(&admission);
}
#endif
