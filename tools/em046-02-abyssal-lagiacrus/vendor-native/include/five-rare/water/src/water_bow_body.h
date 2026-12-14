/* JP96 underwater Bow body handlers2852D50..28543B8. Engine operations are
 * ordered callbacks, so body motion, aim channels, charge, volley and one
 * coating payment cannot accidentally acquire separate update lifetimes.
 * Callback failure is a real adapter failure; no substitute action is run.
 */
#ifndef WATER_BOW_BODY_H
#define WATER_BOW_BODY_H
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BOW_BODY_PLAY, BOW_BODY_AIM_PAIR, BOW_BODY_TABLE, BOW_BODY_ACTOR_STATE,
    BOW_BODY_CHARGE_RESET, BOW_BODY_CHARGE_UPDATE, BOW_BODY_STAMINA_PAUSE,
    BOW_BODY_DRAWN, BOW_BODY_CONTACT, BOW_BODY_VOLLEY, BOW_BODY_STOP_EFFECT,
    BOW_BODY_COATING_PAY, BOW_BODY_COATING_VISUAL, BOW_BODY_COATING_UNLOAD,
    BOW_BODY_COATING_LOAD, BOW_BODY_RETURN, BOW_BODY_POSE, BOW_BODY_MOVE_FLAGS,
    BOW_BODY_RESET_FRAME_TIMER, BOW_BODY_PITCH, BOW_BODY_RATE, BOW_BODY_BACKSTEP,
    BOW_BODY_CHARGE_EFFECT, BOW_BODY_SWIM_TARGET
} WaterBowBodyOp;
typedef struct {WaterBowBodyOp kind;uint32_t a,b,c;float value;} WaterBowBodyEvent;
typedef bool (*WaterBowBodyEmit)(void *context,WaterBowBodyEvent event);
typedef struct {
    unsigned request,phase,motion;
    uint32_t table,source_flags;
    float timer,previous_timer;
    uint16_t pitch,saved_pitch;
    bool table_installed,melee_blocked,returned;
} WaterBowBody;
typedef struct {
    float frame,tick,load_rate;
    bool complete,pose_busy,local,coated,recoil,block_chain,followup,charge,idle_exit;
    uint16_t selected_item;
    int8_t aim;
    bool moving;
} WaterBowBodyInput;

static inline bool water_bow_body_event(WaterBowBodyEmit emit,void *ctx,WaterBowBodyOp kind,
        uint32_t a,uint32_t b,uint32_t c,float value) {
    return emit(ctx,(WaterBowBodyEvent){kind,a,b,c,value});
}
static inline bool water_bow_body_play(WaterBowBody *s,WaterBowBodyEmit emit,void *ctx,
        unsigned motion,unsigned blend,unsigned start) {
    s->motion=motion;
    return water_bow_body_event(emit,ctx,BOW_BODY_PLAY,motion,blend,start,0);
}
static inline bool water_bow_body_table(WaterBowBody *s,WaterBowBodyEmit emit,void *ctx,uint32_t table) {
    s->table=table;
    return water_bow_body_event(emit,ctx,BOW_BODY_TABLE,table,0,0,0);
}
static inline bool water_bow_body_return(WaterBowBody *s,WaterBowBodyEmit emit,void *ctx,
        unsigned group,unsigned request,unsigned flags) {
    s->returned=true;
    return water_bow_body_event(emit,ctx,BOW_BODY_RETURN,group,request,flags,0);
}
static inline bool water_bow_body_volley(WaterBowBodyEmit emit,void *ctx,
        const WaterBowBodyInput *in,unsigned mode) {
    if(!water_bow_body_event(emit,ctx,BOW_BODY_VOLLEY,mode,0,0,0) ||
       !water_bow_body_event(emit,ctx,BOW_BODY_STOP_EFFECT,8,0,0,0) ||
       !water_bow_body_event(emit,ctx,BOW_BODY_STOP_EFFECT,9,0,0,0))return false;
    if(!in->coated)return true;
    if(in->local && !water_bow_body_event(emit,ctx,BOW_BODY_COATING_PAY,1,0,0,0))return false;
    return water_bow_body_event(emit,ctx,BOW_BODY_COATING_VISUAL,0,0,0,0);
}
static inline bool water_bow_body_charge_setup(WaterBowBodyEmit emit,void *ctx,bool reset) {
    if(reset && !water_bow_body_event(emit,ctx,BOW_BODY_CHARGE_RESET,0,0,0,0))return false;
    return water_bow_body_event(emit,ctx,BOW_BODY_STAMINA_PAUSE,1,0,0,0) &&
           water_bow_body_event(emit,ctx,BOW_BODY_DRAWN,0,0,0,0) &&
           water_bow_body_event(emit,ctx,BOW_BODY_COATING_VISUAL,1,0,0,0) &&
           water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,0,0,0);
}
static inline bool water_bow_body_step(WaterBowBody *s,const WaterBowBodyInput *in,
        WaterBowBodyEmit emit,void *ctx) {
    unsigned q=s->request;
    if(s->returned)return true;
    if(q<18 || q>35 || q==34)return false;
    if(s->phase==0) {
        if(q==18 || q==19) {
            unsigned motion=q==18?1157:1164;
            if(!water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,1,0,0) ||
               !water_bow_body_play(s,emit,ctx,motion,0,0) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_AIM_PAIR,motion+1,motion+2,0,0) ||
               !water_bow_body_table(s,emit,ctx,q==18?0x102a51a8:0x102a52a8))return false;
            s->phase=1;return water_bow_body_volley(emit,ctx,in,0);
        }
        if(q>=20 && q<=25) {
            unsigned motion=q==23?1167:q==24?1071:q==25?1070:1154;
            if(!water_bow_body_play(s,emit,ctx,motion,0,q==21?120:0))return false;
            if(q==21 && !water_bow_body_event(emit,ctx,BOW_BODY_CHARGE_UPDATE,0,0,0,0))return false;
            if(q<=23) {
                unsigned pair=q==23?1168:1155;
                if(!water_bow_body_event(emit,ctx,BOW_BODY_AIM_PAIR,pair,pair+1,0,0) ||
                   !water_bow_body_table(s,emit,ctx,0x102a53a8))return false;
            }
            s->phase=q<=22?2:1;
            if(q==25)s->source_flags|=8;
            return water_bow_body_charge_setup(emit,ctx,q!=21);
        }
        if(q==26 || q==27 || q==28) {
            if(q==28) {
                if(!water_bow_body_play(s,emit,ctx,1072,2,0))return false;
                s->phase=1;s->source_flags|=8;
            } else {
                if(!water_bow_body_play(s,emit,ctx,q==26?1162:1163,4,0))return false;
                if(q==26 && !water_bow_body_table(s,emit,ctx,0x102a54c8))return false;
                if(!water_bow_body_event(emit,ctx,BOW_BODY_CONTACT,q==26?2:3,7,0,0))return false;
                if(q==27 && !water_bow_body_table(s,emit,ctx,0x102a5568))return false;
                s->phase=q==26?2:1;
            }
            return water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,0,0,0) &&
                   water_bow_body_event(emit,ctx,BOW_BODY_DRAWN,0,0,0,0);
        }
        if(q==29 || q==30) {
            if(!water_bow_body_play(s,emit,ctx,1150,q==29?4:0,0) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_AIM_PAIR,1151,1152,0,0) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,0,0,0))return false;
            s->timer=s->previous_timer=20;s->phase=1;return true;
        }
        if(q==31) {
            if(!water_bow_body_play(s,emit,ctx,1054,4,0) ||
               !water_bow_body_table(s,emit,ctx,0x102a5828) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,0,0,0) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_MOVE_FLAGS,0x4040,0,0,0) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_STAMINA_PAUSE,1,0,0,0))return false;
            s->phase=1;return water_bow_body_event(emit,ctx,BOW_BODY_CHARGE_UPDATE,0,0,0,0);
        }
        if(q==32) {
            s->phase=1;
            return water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,1,0,0) &&
                   water_bow_body_play(s,emit,ctx,1271,0,0);
        }
        if(q==33) {
            if(!water_bow_body_play(s,emit,ctx,1153,4,0) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,0,0,0))return false;
            if(in->load_rate!=1 && !water_bow_body_event(emit,ctx,BOW_BODY_RATE,0,0,0,in->load_rate))return false;
            s->phase=1;
            if(!in->local)return true;
            return water_bow_body_event(emit,ctx,
                in->selected_item==0 || in->selected_item==0x88 || in->coated?BOW_BODY_COATING_UNLOAD:BOW_BODY_COATING_LOAD,0,0,0,0);
        }
        /* 28540BC saves REC11C, applies its signed E87 offset once, and
         * restores that exact value after the mode2 recovery completes. */
        if(!water_bow_body_event(emit,ctx,BOW_BODY_ACTOR_STATE,3,1,0,0) ||
           !water_bow_body_play(s,emit,ctx,1171,0,0))return false;
        s->saved_pitch=s->pitch;
        float degrees=-0.44999998807907104f*(float)in->aim;
        float turns=(degrees*65536.f)/360.f;
        s->pitch=(uint16_t)(s->pitch+(uint16_t)(int32_t)(turns+.5f));
        s->phase=1;s->timer=s->previous_timer=0;
        return water_bow_body_event(emit,ctx,BOW_BODY_PITCH,s->pitch,0,0,0);
    }
    if(q==18 || q==19)
        return !in->complete || water_bow_body_return(s,emit,ctx,4,30,133);
    if(q>=20 && q<=25) {
        if(!water_bow_body_event(emit,ctx,BOW_BODY_CHARGE_UPDATE,0,0,0,0))return false;
        if(s->phase==1) {
            if(!in->complete)return true;
            unsigned start=q==23?40:q==24?14:30;
            if(!water_bow_body_play(s,emit,ctx,1154,0,start) ||
               !water_bow_body_table(s,emit,ctx,0x102a53a8) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_AIM_PAIR,1155,1156,0,0))return false;
            s->phase=2;return true;
        }
        if(!in->pose_busy &&
           (!water_bow_body_event(emit,ctx,BOW_BODY_POSE,s->motion,3,0,0) ||
            !water_bow_body_event(emit,ctx,BOW_BODY_AIM_PAIR,1155,1156,0,0)))return false;
        return water_bow_body_event(emit,ctx,BOW_BODY_CHARGE_EFFECT,8,0,0,0);
    }
    if(q==26 || q==27 || q==28) {
        if(q==28 && s->phase==1) {
            if(!in->complete)return true;
            if(!water_bow_body_event(emit,ctx,BOW_BODY_RESET_FRAME_TIMER,0,0,0,0) ||
               !water_bow_body_play(s,emit,ctx,1162,0,10) ||
               !water_bow_body_table(s,emit,ctx,0x102a54c8) ||
               !water_bow_body_event(emit,ctx,BOW_BODY_CONTACT,2,7,0,0))return false;
            s->phase=2;return true;
        }
        if(in->recoil)return true;
        if(in->complete)return water_bow_body_return(s,emit,ctx,3,4,0);
        if(q!=27 && in->local) {
            if(in->block_chain)s->melee_blocked=true;
            else if(!s->melee_blocked) {
                if(in->frame>=34 && in->frame<64 && in->followup)
                    return water_bow_body_return(s,emit,ctx,4,27,128);
                if(in->frame>=44 && in->charge)
                    return water_bow_body_return(s,emit,ctx,4,24,128);
            }
        }
        return q!=28 || in->frame>=52 || water_bow_body_event(emit,ctx,BOW_BODY_BACKSTEP,0,0,0,3);
    }
    if(q==29 || q==30) {
        if(s->phase==1) {
            s->previous_timer=s->timer;s->timer-=in->tick;
            if(s->timer<=0) {
                if(q==29 && !water_bow_body_table(s,emit,ctx,0x102a5708))return false;
                s->phase=2;return true;
            }
            if(in->pose_busy)return true;
            if(!s->table_installed) {
                if(!water_bow_body_table(s,emit,ctx,q==29?0x102a5608:0x102a5708))return false;
                s->table_installed=true;
            }
        } else if(in->idle_exit && !water_bow_body_return(s,emit,ctx,3,10,0))return false;
        return water_bow_body_event(emit,ctx,BOW_BODY_POSE,1150,3,0,0) &&
               water_bow_body_event(emit,ctx,BOW_BODY_AIM_PAIR,1151,1152,0,0);
    }
    if(q==31) {
        /*2853D24..D74: only the local moving owner projects the camera,
         * then28C7110 adjusts water pitch before the charge update. */
        if(in->local && in->moving &&
           !water_bow_body_event(emit,ctx,BOW_BODY_SWIM_TARGET,0,0,0,0))return false;
        return water_bow_body_event(emit,ctx,BOW_BODY_CHARGE_UPDATE,0,0,0,0);
    }
    if(q==32 || q==33)return !in->complete || water_bow_body_return(s,emit,ctx,3,4,0);
    if(s->phase==1) {
        if(in->frame<18)return true;
        s->phase=2;return water_bow_body_volley(emit,ctx,in,2);
    }
    if(!in->complete)return true;
    s->pitch=s->saved_pitch;
    return water_bow_body_event(emit,ctx,BOW_BODY_PITCH,s->pitch,0,0,0) &&
           water_bow_body_return(s,emit,ctx,4,30,128);
}
#endif
