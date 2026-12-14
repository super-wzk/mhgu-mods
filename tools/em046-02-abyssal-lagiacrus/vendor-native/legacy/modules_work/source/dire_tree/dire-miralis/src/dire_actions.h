/* Original em075 native action handlers. Source services remain explicit;
 * never substitute preview anchor/reset or a synthetic completion delay. */
#ifndef DIRE_ACTIONS_H
#define DIRE_ACTIONS_H
#include "dire_presentation_hits.h"

enum DireActionService {
    DM_ATTACK_EX=0x25b5f90,
    DM_FEEDBACK=0x20db7e8
};

static inline bool dire_action_step(DirePhase *s,unsigned category,unsigned action,
                                   DireServiceCall call,void *context) {
    unsigned r=0;float f=0;
    if(category==5)return dire_phase_step(s,action,call,context);
    if(!((category==1 && action<=2) || (category==7 && action==30)))return dmcap_false(__FILE__,__func__,__LINE__);
#define ACTION(api,a,b,c,d,x,y) do {if(!call(context,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    /* 258BAEC/258BC1C/258BD8C and 2591930: no fallthrough from
     * initialization into the next phase, and no per-frame attack clear. */
    if(s->phase==0) {
        s->phase++;
        ACTION(DM_MODE,s->mode==2?2:0,0,0,0,0,0);
        unsigned clip=category==7?54:action==0?200:action==1?201:21;
        ACTION(DM_PLAY,clip,60,0,1,0,0);
        if(category==7)ACTION(DM_ATTACK,0,33,0,0,0,0);
        else if(action<2)ACTION(DM_ATTACK_EX,0,action==0?28:62,5,0,0,0);
    } else if(s->phase==1) {
        if(category==1) {
            float frame=action==0?160.0f:action==1?168.0f:320.0f;
            ACTION(DM_FRAME,0,0,0,0,frame,0);
            if(r) {
                if(action<2)ACTION(DM_FEEDBACK,4,120,0,0,0,0);
                else {
                    /* 258BD4C(mode0,900): source self+2120 and EE bit2.
                     * Same field as phase actions; not a private frame clock. */
                    s->flag_ee&=(uint8_t)~4u;
                    s->timer=900.0f;
                }
            }
        }
        ACTION(DM_DONE,0,0,0,0,0,0);
        if(r)ACTION(s->mode==2?DM_FINISH_WATER:DM_FINISH_LAND,0,0,0,0,0,0);
    }
#undef ACTION
    return true;
}
#endif
