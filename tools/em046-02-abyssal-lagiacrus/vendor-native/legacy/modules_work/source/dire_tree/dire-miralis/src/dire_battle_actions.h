/* em075 action-owned state and side effects, separate from preview controls.
 * Service numbers name SOURCE functions. They are not GU entry addresses.
 * Target/bone queries, burst construction and effect objects remain explicit
 * owner services; no bank number, bone index or effect class is inferred. */
#ifndef DIRE_BATTLE_ACTIONS_H
#define DIRE_BATTLE_ACTIONS_H
#include "dire_actions.h"
#include <math.h>

typedef struct {
    uint32_t kind,variant,counts[5],fired[5],accumulator,total,cursor,flags;
    float clock;
    uint8_t order[50];
    uint16_t seed;                    /* self+220C, independent of record+F6 */
} DireBurstState;
typedef struct {
    DirePhase phase;
    uint32_t record_flags;             /* record+9C */
    uint32_t direction,saved_direction;/* record+94, self+2160 */
    uint32_t paired_flags;             /* self+212C, part/hot state; NOT animation D10 */
    float weight,lean,force;           /* self+214C, record+448, self+2208 */
    uint32_t effects[6];               /* self+21AC through21C0 */
    uint32_t tracked_clip,charge_state;/* self+21C4, self+23EC */
    uint16_t material;                 /* record+150 */
    uint8_t idle_kind;                 /* record+3F9 */
    uint32_t attack_bone;              /* self+2164 */
    float position[3],target[3];       /* record+40/+300 */
    uint8_t area,aim_enabled;          /* record+EB/+820 */
    uint16_t action_seed;              /* record+F6 */
    DireBurstState burst;
    float source_d18,target_distance,velocity_w; /* self+D18,record+320/+2DC */
    uint8_t slot,target_kind;           /* record+EA/+32E */
    float phase_meter,death_timer;      /* self+2124, record+950 */
    uint32_t death_effects[3];           /* self+2150, native presentation handles */
} DireBattleState;

typedef struct {
    unsigned api,a[8],result;
    float fp[3],local[8],float_result;
} DireBattleCommand;
typedef bool (*DireBattleCall)(void *,DireBattleCommand *);
/* An actual effect lookup may return no object. Setting source flags is an
 * explicit adapter boundary, never a blind write at a guessed GU offset. */
typedef bool (*DireBattleEffectFlags)(void *,unsigned,unsigned);
typedef struct {void *context;DireBattleCall call;DireBattleEffectFlags effect_flags;} DireBattleHost;

static inline bool dire_battle_call(DireBattleHost *h,unsigned api,
        unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,
        unsigned *result,float *fp) {
    DireBattleCommand q={.api=api,.a={a,b,c,d},.fp={x,y}};
    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    *result=q.result;*fp=q.float_result;return true;
}
static inline bool dire_battle_service(void *context,unsigned api,
        unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,
        unsigned *result,float *fp) {
    return dire_battle_call(context,api,a,b,c,d,x,y,result,fp);
}

/* Source25B55F4/25B5734: request and rethink flag occur before dispatch returns.
 * The request service25B5588 retains its death-category guard and native
 * action-start callback; callers must not emulate it by writing action bytes. */
static inline bool dire_battle_finish(DireBattleState *s,bool water,DireBattleHost *h) {
    unsigned r=0;float f=0;
    if(!dire_battle_call(h,DM_MODE,water?2:0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!dire_battle_call(h,0x25a0d88,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned next=r && (s->record_flags&0x40)?(water?5:2):water?4:s->idle_kind==1?1:0;
    return dire_battle_call(h,0x25b5588,0,next,0,0,0,0,&r,&f) &&
           dire_battle_call(h,0x25a3f18,0,0,0,0,0,0,&r,&f);
}
typedef struct {DireBattleState *state;DireBattleHost *host;} DireBattleDispatch;
static inline bool dire_battle_dispatch_service(void *context,unsigned api,
        unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,
        unsigned *result,float *fp) {
    DireBattleDispatch *p=context;
    if(api==DM_FINISH_LAND || api==DM_FINISH_WATER)
        return dire_battle_finish(p->state,api==DM_FINISH_WATER,p->host);
    return dire_battle_service(p->host,api,a,b,c,d,x,y,result,fp);
}

static inline bool dire_battle_effect(DireBattleHost *h,unsigned selector,unsigned flags,unsigned *serial) {
    unsigned bank=0;float f=0;
    if(!dire_battle_call(h,0x25be8a8,0,0,0,0,0,0,&bank,&f) ||
       !dire_battle_call(h,0x2375104,bank,selector,0,0,0,0,serial,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    if(flags) {
        unsigned object=0;
        if(!dire_battle_call(h,0x20d8a34,*serial,0,0,0,0,0,&object,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        if(object && !h->effect_flags(h->context,object,flags))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static inline bool dire_battle_sound(DireBattleHost *h,unsigned land,unsigned water,unsigned bone) {
    DireBattleCommand q={.api=0x20b9770,.a={land,water,bone,1,0,1}};
    return h->call(h->context,&q);
}
/*258EC30 has zero local offset/deadzone here. Its weight is record448
 * (lean), not self214C; its flags are animation D10, not part state212C.
 * The native aim adapter owns D10 and leaves the primary motion running. */
static inline bool dire_battle_aim(DireBattleState *s,float speed,DireBattleHost *h) {
    DireBattleCommand q={.api=0x258ec30,.a={76,75,s->saved_direction,255},
        .fp={60,speed,0},.float_result=s->lean};
    if(!h->call(h->context,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    s->lean=q.float_result;return true;
}

static inline bool dire_battle_idle(DireBattleState *s,unsigned action,DireBattleHost *h) {
    DirePhase *p=&s->phase;unsigned r=0;float f=0;
    /*258B994 delegates to the ordinary land/water rest when EE bit2 is clear;
     *258B860 delegates back only for bit2 + kind1, avoiding a synthetic loop. */
    bool special=action==1?!!(p->flag_ee&4):action==4 && (p->flag_ee&4) && s->idle_kind==1;
    bool water=action==4 || (action==1 && p->mode==2);
    if(p->phase==0) {
        p->phase++;
        if(!dire_battle_call(h,DM_MODE,special?(p->mode==2?2:0):water?2:0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
        return dire_battle_call(h,0x25b9058,special?20:(p->flag_ee&4)?2:1,
            special?40:20,special?30:0,1,0,0,&r,&f);
    }
    if(p->phase!=1)return true;
    if(!dire_battle_call(h,DM_DONE,0,0,0,0,0,0,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);
    return !r || dire_battle_finish(s,special?p->mode==2:water,h);
}

#include "dire_battle_burst.h"
static inline bool dire_battle_attack(DireBattleState *s,unsigned action,DireBattleHost *h) {
    DirePhase *p=&s->phase;unsigned r=0,unused=0;float f=0;
#define B(api,a,b,c,d,x,y) do {if(!dire_battle_call(h,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
#define FRAME(mode,value) B(DM_FRAME,mode,0,0,0,value,0)
#define PLAY(clip,blend) B(DM_PLAY,clip,blend,0,1,0,0)
#define FX(selector,flags,serial) do {if(!dire_battle_effect(h,selector,flags,serial))return dmcap_false(__FILE__,__func__,__LINE__);} while(0)
    if(action>=16 && action<=22 && s->force>0)B(0x25ba8d4,0,0,0,0,0,0);
    if(p->phase==0) {
        if(action>=16 && action<=22)B(0x25ba8d4,0,0,0,0,0,0);
        p->phase++;
        if(action==13)s->weight=0;
        B(DM_MODE,p->mode==2?2:0,0,0,0,0,0);
        if(action>=6 && action<=12) {
            PLAY(52,60);if(!dire_burst_start(s,action-6,0,h))return dmcap_false(__FILE__,__func__,__LINE__);
        } else if(action==13) {
            PLAY(57,60);s->saved_direction=s->direction;
            if(!dire_battle_aim(s,1,h))return dmcap_false(__FILE__,__func__,__LINE__);
            B(DM_ATTACK_EX,0,13,8,0,0,0);B(DM_ATTACK_EX,1,34,16,0,0,0);
        } else if(action==14) {
            PLAY(53,60);B(DM_ATTACK,0,12,0,0,0,0);
        } else {
            PLAY(60,60);if(!dire_burst_start(s,action-16,1,h))return dmcap_false(__FILE__,__func__,__LINE__);
        }
    } else if(p->phase==1) {
        if(action==13) {
            B(0x25a2cbc,0,0,0,0,0,0);
            if(!dire_battle_aim(s,0.01f,h))return dmcap_false(__FILE__,__func__,__LINE__);
            /* Source's separately rounded fmuls/fdivs/fadds, not a fused
             * expression: half-angle rounding changes the16-bit heading. */
            float a=s->lean*60.0f,b=a*65536.0f,c=b/360.0f,d=c+0.5f;
            unsigned desired=(uint16_t)(s->saved_direction+(int32_t)d);
            B(0x25af794,desired,(uint16_t)s->direction,109,0,0,0);s->direction=r;
            FRAME(1,200);if(r)p->phase++;
            return true;
        }
        if(action==14) {
            FRAME(0,430);
            if(r)FX(p->mode==2?41:(s->material&0x1220)?129:128,p->mode==2?0:0x80000,&unused);
            FRAME(0,610);
            if(r) {
                B(DM_ATTACK,0,17,0,0,0,0);
                FX(p->mode==2?25:(s->material&0x1220)?134:133,p->mode==2?0:0x80000,&unused);
            }
        } else if(action>=16 && action<=22) {
            FRAME(0,120);if(r)FX(278,0,s->effects);
            B(DM_DONE,0,0,0,0,0,0);
            if(r) {
                p->phase++;B(DM_PLAY_DEFAULT,61,0,0,0,0,0);
                B(0x25b5f68,0,0,0,0,0,0);s->tracked_clip=r;
                B(DM_ATTACK_EX,1,139,5,0,0,0);
            }
            return true;
        }
        B(DM_DONE,0,0,0,0,0,0);
        if(r)return dire_battle_finish(s,p->mode==2,h);
    } else if(p->phase==2 && action==13) {
        B(0x25b9400,0,0,0,0,0,0);
        float weight=1;
        if(!(f>230))weight=0;
        else {
            B(0x25b9400,0,0,0,0,0,0);
            if(f<276) {B(0x25b9400,0,0,0,0,0,0);weight=(f-230)/46.0f;}
        }
        s->weight=weight*500;
        FRAME(0,276);
        if(r){p->flag_ee|=4;p->timer=900;}
        B(DM_DONE,0,0,0,0,0,0);
        if(r)return dire_battle_finish(s,p->mode==2,h);
    } else if(p->phase==2 && action>=16 && action<=22) {
        FRAME(0,70);
        if(r) {
            s->charge_state=2;
            B(0x20d8ac0,s->effects[0],0,0,0,0,0);s->effects[0]=UINT32_MAX;
            FX(546,0x80000,s->effects+1);
            if(!dire_battle_sound(h,96,196,72))return dmcap_false(__FILE__,__func__,__LINE__);
            FX(1058,0x80000,s->effects+2);
            if(!dire_battle_sound(h,95,195,62))return dmcap_false(__FILE__,__func__,__LINE__);
            FX(34,p->mode==2?0x8000:0,s->effects+3);
            if(!dire_battle_sound(h,99,199,141))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        FRAME(0,130);if(r)B(DM_FEEDBACK,4,120,0,0,0,0);
        FRAME(0,510);
        if(r) {
            for(unsigned i=1;i<4;i++)B(0x20d8ac0,s->effects[i],0,0,0,0,0);
            s->effects[1]=s->effects[2]=s->effects[3]=UINT32_MAX;s->charge_state=0;
            if(!dire_battle_sound(h,98,198,72) || !dire_battle_sound(h,97,197,62) ||
               !dire_battle_sound(h,100,200,141))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        B(DM_DONE,0,0,0,0,0,0);
        if(r)return dire_battle_finish(s,p->mode==2,h);
    }
#undef FX
#undef PLAY
#undef FRAME
#undef B
    return true;
}
#include "dire_battle_projectile_actions.h"
#include "dire_battle_movement.h"
#include "dire_battle_reactions.h"
static inline bool dire_battle_step(DireBattleState *s,unsigned category,unsigned action,DireBattleHost *h) {
    if(category==13) {
        unsigned result=0;float fp=0;
        return dire_battle_call(h,0x2592854,action,0,0,0,0,0,&result,&fp);
    }
    if(category==0 && (action==0 || action==1 || action==4))return dire_battle_idle(s,action,h);
    if(category==7 && ((action>=6 && action<=14) || (action>=16 && action<=22)))
        return dire_battle_attack(s,action,h);
    if(category==7 && (action==0 || action==1 || action==26 || action==27))
        return dire_battle_sweep(s,action==0?0:action==1?1:action-24,h);
    if(category==7 && (action==4 || action==5 || action==23 || action==24 || action==28))
        return dire_battle_breath(s,action,h);
    if(category==7 && (action==25 || action==33))
        return dire_battle_discharge(s,action==33,h);
    if(category==7 && (action==2 || action==3 || action==15 || action==29 ||
            action==31 || action==32 || action>33))return true; /* Source no-op slots. */
    if(category==2)return dire_battle_movement(s,action,h);
    if(category==10 || category==11)return dire_battle_reaction(s,category,action,h);
    if((category==0 && action!=0 && action!=1 && action!=4) ||
       (category==1 && action>2) || (category==5 && action>3))return true;
    if(category!=0 && category!=1 && category!=5 && category!=7 && category!=13)
        return dire_battle_finish(s,s->phase.mode==2,h);
    DireBattleDispatch p={s,h};
    return dire_action_step(&s->phase,category,action,dire_battle_dispatch_service,&p);
}
#endif
