/* Original2591BA0/25925B4/25926A0 and species virtual244=25991DC.
 * Table execution stays with the existing GU interpreter and typed data.
 * Source table identities are lookup keys, never native pointers. */
#ifndef DIRE_BATTLE_REACTIONS_H
#define DIRE_BATTLE_REACTIONS_H
#include "dire_reactions.h"

/* Ordinary incoming selectors25C96B8 /25C9E20, em075 variant0 only.
 *259E77C ->20F17D0 resolves10221EC4; its recoil-policy pointer at34 is
 *102219E0. The first26 bytes are zero, so25C9058(0..8) returns4 and does
 *not change yaw. Do not substitute GU9E454's differently numbered result.
 *The caller supplies the part selected by the native threshold consumer,
 *not the last collision shape or an HP-delta reconstruction. */
static inline bool dire_battle_incoming_action(unsigned event,unsigned part,
        unsigned mode,unsigned variant,unsigned ee,bool special,
        const uint8_t ranks[8],unsigned *action) {
    if(event==2) {
        *action=special?18:mode==1 && variant==2?16:
            mode==1 && variant==1?17:mode==2?10:mode==3 || mode==1?5:mode==4?15:0;
        return true;
    }
    if(event!=3)return dmcap_false(__FILE__,__func__,__LINE__);
    if(special){*action=55;return true;}
    bool hot=(ee&4)!=0;
    /* em075 virtual204=2598EF8 precedes1EC=2598E88. */
    bool topple=hot?(part<=1 || part==4 || part==7):
        (part<=1 || part==4 || part==5 || part==7 ||
         (part==2 && ranks[2]==2) || (part==3 && ranks[3]==2));
    bool break_recoil=hot?(part==0 || part==2 || part==3 || part==5 || part==6):part==6;
    static const uint8_t land[3][8]={
        {116,89,90,91,92,93,94,95}, /*1004DDDF:25C985C*/
        {84,57,58,59,60,61,62,63}, /*1004DDFB:25C9A48*/
        {51,24,25,26,27,28,29,30}  /*1004DE17:25C9C34*/
    };
    static const uint8_t water[3][8]={
        {0,106,107,108,109,110,111,112}, /*1004DDE7*/
        {0,74,75,76,77,78,79,80},       /*1004DE03*/
        {0,41,42,43,44,45,46,47}        /*1004DE1F*/
    };
    unsigned route=topple?0:break_recoil?1:2;
    static const uint8_t fallback[3][5]={
        {88,100,105,118,117},{56,68,73,86,85},{23,35,40,53,52}
    };
    if(mode==1 && (variant==1 || variant==2)) {
        *action=fallback[route][3]+(variant==1);return true;
    }
    if((mode==0 || mode==2 || mode>4) && part>=1 && part<=7)
        *action=mode==2?water[route][part]:land[route][part];
    else *action=fallback[route][mode==2?2:mode==3 || mode==1?1:mode==4?4:0];
    return true;
}

static inline void dire_battle_reaction_event(DireBattleState *s,unsigned event) {
    if(event<2)s->phase_meter+=event==0?-15.0f:-30.0f;
    else if(event==2){s->phase.flag_ee&=(uint8_t)~4u;s->phase.timer=0;}
}
/* Original2597F98, virtual21C at25C7DDC: this is a notification of an
 * actual native rank advance, not a per-frame rank comparison. */
static inline void dire_battle_part_break(DireBattleState *s,unsigned part,unsigned rank) {
    if((part==0 && rank==1) || (part>=2 && part<=5 && rank==2))
        s->phase_meter+=-50.0f; /* original1004C210 */
}
static inline const DireReactionRoute *dire_battle_reaction_route(unsigned category,unsigned action,unsigned ee) {
    for(unsigned i=0;i<sizeof dire_reaction_routes/sizeof *dire_reaction_routes;i++) {
        const DireReactionRoute *r=dire_reaction_routes+i;
        if(r->category==category && r->action==action && r->ee==(ee&4))return r;
    }
    return NULL;
}
static inline bool dire_battle_reaction(DireBattleState *s,unsigned category,unsigned action,DireBattleHost *h) {
    if(category==11 && (action==0 || action==10)) {
        unsigned r=0;float f=0;
        if(s->phase.phase==0) {
            s->phase.phase++;
            return dire_battle_call(h,DM_MODE,s->phase.mode==2?2:0,0,0,0,0,0,&r,&f) &&
                   dire_battle_call(h,0x25aca08,105,0,0,0,0,0,&r,&f);
        }
        if(s->phase.phase==1) {
            if(!dire_battle_call(h,DM_DONE,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
            if(r) {
                for(unsigned i=0;i<3;i++) {
                    /* Source25CFF8C writes self+2150[i]. Keep each handle,
                     * with land kind5 / water kind4 evaluated per call. */
                    DireBattleCommand q={.api=0x25cff8c,.a={i,s->phase.mode==2?4:5,0},
                        .result=s->death_effects[i]};
                    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
                    s->death_effects[i]=q.result;
                }
                s->phase.phase++;
            }
        } else if(s->phase.phase==2)s->death_timer=1.0f; /*25A707C*/
        return true;
    }
    const DireReactionRoute *route=dire_battle_reaction_route(category,action,s->phase.flag_ee);
    if(!route)return dire_battle_finish(s,s->phase.mode==2,h);
    unsigned r=0;float f=0;
    return dire_battle_call(h,category==10?0x25cf9c4:0x25cf9c8,route->source,
        route->mode,category==10?action:0,0,0,0,&r,&f);
}
/* Source2599164/25991D8, also used on destruction. Handle failure is FFFFFFFF,
 * not NULL. Clear each handle only after its actual stop service returns. */
static inline bool dire_battle_death_clear(DireBattleState *s,DireBattleHost *h) {
    unsigned r=0;float f=0;
    for(unsigned i=0;i<3;i++)if(s->death_effects[i]!=UINT32_MAX) {
        if(!dire_battle_call(h,0x25d03e8,s->death_effects[i],0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        s->death_effects[i]=UINT32_MAX;
    }
    return true;
}
#endif
