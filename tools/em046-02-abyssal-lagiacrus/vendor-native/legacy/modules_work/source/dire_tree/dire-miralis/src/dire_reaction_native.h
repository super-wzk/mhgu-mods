/* Private category10 transport. Retain GU's typed interpreter, descriptor
 * update and native motion-end predicate. Intercept completion while invoke
 * is active, then perform source finish in this SAME dispatch after return.
 * No guest invocation from callbacks, no preview anchor or extra idle frame.
 * Category11 corpse stages are intentionally still a source owner boundary. */
#ifndef DIRE_REACTION_NATIVE_H
#define DIRE_REACTION_NATIVE_H
#include "dire_battle_flow.h"
#include "dire_combat_native.h"
#include "dire_battle_request.h"
#include "dire_reaction_geometry.h"

typedef bool (*DireReactionRead)(void *,unsigned,void *,unsigned);
/* Other pure source queries. Query4 is computed before invoke from actual
 * native world matrices. This callback MUST NOT invoke guest code. */
typedef bool (*DireReactionQuery)(void *,unsigned,unsigned *);
typedef struct {
    DireCombatNative *native;
    DireBattleFlow *state;
    DireBattleHost other;
    DireReactionRead read;
    DireReactionQuery query;
    void *query_context;
    unsigned data;
    /* Value read through SOURCE record+30 this update, not animation rate
     * or GU actor dt. The actor owner supplies this original clock step. */
    float source_step;
    float timer_previous; /* source record+2C; GU has no previous-timer field */
    bool active,completed,callback_failed;
    const DireReactionScale *scale;
    unsigned query4_snapshot;
} DireReactionNative;

static inline bool dire_reaction_native_matrix(void *context,int bone,float matrix[16]) {
    DireReactionNative *h=context;DireCombatNative *n=h->native;
    unsigned args[]={n->actor,(unsigned)bone},address=0;
    /* C1628 and source227AFCC/virtualB4 share ID remap, joint+10 and
     * actor+B0 fallback. C1660's bone0 fallback is DIFFERENT. */
    return n->call(n->context,0xc1628,args,2,NULL,0,&address) &&
           h->read(n->context,address,matrix,64);
}

static inline bool dire_reaction_native_upload(DireReactionNative *h,unsigned address) {
    unsigned char data[DIRE_REACTION_BYTES];
    memcpy(data,dire_reaction_data,sizeof data);
    h->data=0;
    for(unsigned i=0;i<sizeof dire_reaction_reloc/sizeof *dire_reaction_reloc;i++) {
        unsigned value,offset=dire_reaction_reloc[i];
        memcpy(&value,data+offset,4);value+=address;memcpy(data+offset,&value,4);
    }
    if(!h->native->write(h->native->context,address,data,sizeof data))return dmcap_false(__FILE__,__func__,__LINE__);
    h->data=address;return true;
}

enum {DIRE_REACTION_COMPLETE,DIRE_REACTION_SPECIES,DIRE_REACTION_QUERY,DIRE_REACTION_TIMER_BEGIN};
/* Called only by the owner's existing scoped native hooks. Return false
 * for another actor/outside the executor so its original service continues.
 * Species/query callbacks contain no native bridge or owner service calls. */
static inline bool dire_reaction_native_event(DireReactionNative *h,unsigned actor,
        unsigned kind,unsigned argument,unsigned *result) {
    if(!h->active || actor!=h->native->actor)return dmcap_false(__FILE__,__func__,__LINE__);
    *result=0;
    if(kind==DIRE_REACTION_COMPLETE)h->completed=true;
    else if(kind==DIRE_REACTION_SPECIES)
        dire_battle_reaction_event(&h->state->battle,argument);
    else if(kind==DIRE_REACTION_QUERY) {
        DireBattleState *s=&h->state->battle;
        if(argument==4)*result=h->query4_snapshot;
        else if(!dire_flow_query(h->state,argument,s->area,s->position,result) &&
           (!h->query || !h->query(h->query_context,argument,result)))h->callback_failed=true;
    } else if(kind==DIRE_REACTION_TIMER_BEGIN) {
        /* Owner observes actual opcode3 store at GU9F578; argument contains
         * S0 float bits. Source opcode3 sets both current AND previous. */
        memcpy(&h->timer_previous,&argument,4);
    } else return dmcap_false(__FILE__,__func__,__LINE__);
    return true;
}

/* Narrow A0D10 interception for em075's timer-only descriptor (flags4).
 * Source25CED8C subtracts record30's step unconditionally, stores previous,
 * and finishes when trunc(remaining)<=0. GU72128 clamps at0 and A0D10 tests
 * remaining>0 instead. Do not alter global dt or patch the shared timer.
 * Done-only descriptors(flags1) keep the REAL native B0A84 predicate. */
static inline bool dire_reaction_native_timer(DireReactionNative *h,unsigned actor,
        unsigned flags,unsigned *result) {
    if(!h->active || actor!=h->native->actor || flags!=4)return dmcap_false(__FILE__,__func__,__LINE__);
    float timer;
    DireCombatNative *n=h->native;
    *result=0;
    if(!h->read(n->context,n->record+0x1bc,&timer,4))h->callback_failed=true;
    else {
        float remaining=timer-h->source_step;
        h->timer_previous=timer;
        if(!n->write(n->context,n->record+0x1bc,&remaining,4))h->callback_failed=true;
        /* Positive values below1 truncate to0. Preserve the original stored
         * negative/fractional value, not GU's clamped timer. */
        else *result=remaining<1.0f;
    }
    return true;
}

static inline bool dire_reaction_native_flags(void *context,unsigned object,unsigned flags);
static inline bool dire_reaction_native_owner(void *context,DireBattleCommand *q) {
    DireReactionNative *h=context;
    if(dire_battle_source_request(q))return true;
    return h->other.call(h->other.context,q);
}
static inline bool dire_reaction_native_call(void *context,DireBattleCommand *q) {
    DireReactionNative *h=context;DireCombatNative *n=h->native;
    if(q->api==0x25cf9c4) {
        /* Every em075 category10 entry table contains query4. Require its
         * world-matrix snapshot BEFORE any playback/actor write. No nested
         * guest call is allowed inside the interpreter's query callback. */
        if(!h->data || !h->scale || (q->a[1]!=0 && q->a[1]!=2))return dmcap_false(__FILE__,__func__,__LINE__);
        const DireReactionTable *table=NULL;
        for(unsigned i=0;i<sizeof dire_reaction_tables/sizeof *dire_reaction_tables;i++)
            if(dire_reaction_tables[i].source==q->a[0]){table=dire_reaction_tables+i;break;}
        if(!table)return dmcap_false(__FILE__,__func__,__LINE__);
        DirePhase *s=&h->state->battle.phase;
        /* All six original opcode9 conditionals are at table entry. Capture
         * only phase0; descriptor/timer updates need no repeated bone calls. */
        if(s->phase==0 && !dire_reaction_query4(s->flag_ee,h->scale,
                dire_reaction_native_matrix,h,&h->query4_snapshot))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!n->write(n->context,n->record+0x1a1,&s->phase,1))return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned args[]={n->actor,h->data+table->offset,q->a[1],0},result=0;
        h->completed=h->callback_failed=false;h->active=true;
        bool ok=n->call(n->context,0xa134c,args,4,NULL,0,&result);
        h->active=false;
        if(!ok || h->callback_failed ||
           !h->read(n->context,n->record+0x1a1,&s->phase,1) ||
           !h->read(n->context,n->record+0x1ba,&s->mode,1) ||
           !h->read(n->context,n->record+0x10,s->velocity,sizeof s->velocity))return dmcap_false(__FILE__,__func__,__LINE__);
        if(h->completed) {
            /* Flow request wrappers retain death guard and actual acceptance;
             * em075's absent adjustment table is handled by the scoped owner.
             * Never just write action IDs.25A3F18 only marks rethink. */
            DireBattleHost owner={h,dire_reaction_native_owner,dire_reaction_native_flags};
            DireFlowDispatch p={h->state,&owner};
            DireBattleHost finish={&p,dire_flow_service,dire_flow_effect_flags};
            return dire_battle_finish(&h->state->battle,s->mode==2,&finish);
        }
        return true;
    }
    if(q->api==DM_ATTACK || q->api==DM_ATTACK_EX)
        return dire_combat_native_service(n,DM_ATTACK,q->a[0],q->a[1],q->a[2],q->a[3],
            q->fp[0],q->fp[1],&q->result,&q->float_result);
    return dire_reaction_native_owner(h,q);
}
static inline bool dire_reaction_native_flags(void *context,unsigned object,unsigned flags) {
    DireReactionNative *h=context;
    return h->other.effect_flags(h->other.context,object,flags);
}
static inline bool dire_reaction_native_step(DireReactionNative *h) {
    DireBattleHost host={h,dire_reaction_native_call,dire_reaction_native_flags};
    return dire_flow_step(h->state,&host);
}
#endif
