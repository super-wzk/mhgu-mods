/* Direct port of 2479028,2479300,24794BC and 24849D8 (JP v96).
 * CE_COMPLETE means source25B5734: request0/4 + resume the native decision
 * continuation, not a private idle reset. Unsupported actions are explicit;
 * callers must not fall back to the Amatsu state machine on the source rig.
 * Native callback binding and the remaining handlers are separate work. */
#include "ceadeus_actions.h"
#include <string.h>
#include <math.h>
#include "ceadeus_intro.h"
#include "ceadeus_intro_data.h"
#include "ceadeus_scene50_data.h"

CE_API uint32_t ceadeus_demo_scene_sample(unsigned scene,float source_clock,CeDemoPose *out) {
    const __typeof__(ce_demo_keys[0]) *keys=scene==50?ce_demo50_keys:ce_demo_keys;
    /* Original2281DB4: first key >=clock*2, or negative-time sentinel.
     * Mode76 is absent from2281BBC's hard-cut list. Do not use array index
     * as frame number or hold the last frame after the sentinel (flags0). */
    float time=source_clock+source_clock;
    unsigned i=0;
    while(keys[i].time>=0 && (float)keys[i].time<time)i++;
    if(keys[i].time<0)return 1;
    if(!i || time==(float)keys[i].time) {
        memcpy(out->eye,keys[i].eye,sizeof out->eye);
        memcpy(out->target,keys[i].target,sizeof out->target);
        out->roll=keys[i].roll;out->fov=keys[i].fov;
    } else {
        float t=(time-(float)keys[i-1].time)/
            (float)(keys[i].time-keys[i-1].time);
        for(unsigned k=0;k<3;k++) {
            out->eye[k]=fmaf(keys[i].eye[k]-keys[i-1].eye[k],t,keys[i-1].eye[k]);
            out->target[k]=fmaf(keys[i].target[k]-keys[i-1].target[k],t,keys[i-1].target[k]);
        }
        out->roll=fmaf(keys[i].roll-keys[i-1].roll,t,keys[i-1].roll);
        out->fov=fmaf(keys[i].fov-keys[i-1].fov,t,keys[i-1].fov);
    }
    return 0;
}

CE_API uint32_t ceadeus_demo_sample(float clock,CeDemoPose *out) {
    return ceadeus_demo_scene_sample(49,clock,out);
}
CE_API void ceadeus_demo_glow(float clock,uint8_t rgb[3]) {
    float time=clock+clock;unsigned i=0;float value;
    while(ce_demo50_glow[i][0]>=0 && ce_demo50_glow[i][0]<time)i++;
    if(ce_demo50_glow[i][0]<0 || !i || time==ce_demo50_glow[i][0])value=ce_demo50_glow[i][1];
    else {
        float t=(time-ce_demo50_glow[i-1][0])/(ce_demo50_glow[i][0]-ce_demo50_glow[i-1][0]);
        value=fmaf(ce_demo50_glow[i][1]-ce_demo50_glow[i-1][1],t,ce_demo50_glow[i-1][1]);
    }
    static const float base[]={137,251,229};
    for(unsigned k=0;k<3;k++){float v=base[k]*value;rgb[k]=(uint8_t)(v>255?255:v);}
}

/* Original247A274, including source subphase, clip2 restart at342 and the
 * separate motion212 attack windows. Native services own clock and collision. */
static uint32_t swim(CeActionState *s,uint32_t action,CeService service,void *context) {
    uint32_t kind,finish,fast;
    switch(action) {
    case 14:kind=0;finish=0;fast=0;break;
    case 17:kind=1;finish=0;fast=0;break;
    case 18:kind=2;finish=0;fast=0;break;
    case 19:kind=0;finish=1;fast=0;break;
    case 20:case 26:kind=1;finish=1;fast=0;break;
    case 21:case 27:kind=2;finish=1;fast=0;break;
    case 22:kind=3;finish=0;fast=0;break;
    case 24:kind=1;finish=0;fast=1;break;
    case 25:kind=2;finish=0;fast=1;break;
    default:return 0;
    }
#define E(op,a,b,c,x,y) service(context,op,a,b,c,x,y)
#define CROSS(frame) E(CE_CROSS_FRAME,0,0,0,frame,0)
#define HIT(slot,row) E(CE_ATTACK,slot,row,0,0,0)
    if(s->phase==0) {
        s->subphase=0;s->phase=1;
        E(CE_SET_MODE,2,0,0,0,0);E(CE_PLAY,2,1,0,20,0);
        if(kind==3)E(CE_RATE,0,0,0,1.6f,0);
        else if(!fast)E(CE_RATE,0,0,0,.85f,0);
        E(CE_PROGRESS_INIT,18,0,0,0,0);
    } else if(s->phase==1) {
        uint32_t current=E(CE_CURRENT_MOTION,0,0,0,0,0),next=current;
        if((current==2 && CROSS(340)) || E(CE_DONE,0,0,0,0,0)) {
            if(kind==0 || kind==3)next=2;
            else if(kind==1) {next=(s->subphase&1)?212:2;s->subphase=(s->subphase+1)&255;}
            else {
                static const uint8_t clips[]={2,2,212};
                if(s->subphase<=2)next=clips[s->subphase];
                s->subphase=(s->subphase+1)&255;
                if(s->subphase>2)s->subphase=0;
            }
            if(current!=next) {
                E(CE_PLAY,next,0,0,0,next==2?342:0);
                if(next==2 && kind==3)E(CE_RATE,0,0,0,1.6f,0);
                else if(!fast)E(CE_RATE,0,0,0,.85f,0);
            }
        }
        current=E(CE_CURRENT_MOTION,0,0,0,0,0);
        if(current==2) {
            if(CROSS(50))HIT(0,2);
            else if(CROSS(500))HIT(0,3);
            else if(CROSS(800))HIT(0,4);
            if(CROSS(500))HIT(1,31);
            else if(CROSS(700))HIT(1,32);
        } else {
            if(CROSS(180))HIT(0,24);
            else if(CROSS(500))HIT(0,25);
            if(CROSS(200))HIT(1,23);
        }
        if(E(CE_PROGRESS_STEP,0,128,0,0,0) && !E(CE_MIXING,0,0,0,0,0)) {
            s->phase=2;E(CE_PLAY,finish?82:3,1,0,80,0);
            if(!fast)E(CE_RATE,0,0,0,.85f,0);
            if(finish){HIT(0,29);HIT(1,30);}
        }
    } else if(s->phase==2) {
        E(CE_RELAX_PITCH,0,0,0,0,0);
        if(E(CE_DONE,0,0,0,0,0))E(CE_COMPLETE,0,4,0,0,0);
    }
#undef HIT
#undef CROSS
#undef E
    return 1;
}

CE_API uint32_t ceadeus_action_run(CeActionState *s, uint32_t category,
    uint32_t action, CeService service, void *context) {
#define ENGINE(op,a,b,c,x,y) service(context,op,a,b,c,x,y)
    if(category==13 && (action==2 || action==5)) {
        /* Original24809E0/2481770: movie clock gates are independent of
         * motion completion, including the two authored motion210 seeks. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,action==2?209:1,0,0,0,action==2?300:0);
            ENGINE(CE_DEMO_POSE,action==2?3:4,0,0,0,0);
            if(action==2)ENGINE(CE_DEMO_BATTLE_INIT,0,0,0,0,0);
        } else if(action==5) {
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_DEMO_WAIT,282,0,0,0,0)) {
                s->phase=2;ENGINE(CE_PLAY,210,0,0,0,0);
            }
        } else if(s->phase==2) {
            ENGINE(CE_DEMO_FX,2,50,0,0,0);
            if(ENGINE(CE_DEMO_WAIT,820,0,0,0,0)) {
                s->phase=3;ENGINE(CE_PLAY,210,0,0,0,650);
            }
        } else if(s->phase==3) {
            ENGINE(CE_DEMO_FX,3,50,0,0,0);
            if(ENGINE(CE_DEMO_WAIT,1212,0,0,0,0)) {
                s->phase=4;ENGINE(CE_PLAY,210,0,0,0,1042);
                ENGINE(CE_RATE,0,0,0,.800000011920929f,0);
            }
        } else if(s->phase==4)ENGINE(CE_DEMO_FX,4,50,0,0,0);
        return 1;
    }
    if(category==13 && (action==0 || action==4)) {
        /* Scene49 actor rows101D9D30. Entry247F7CC and exit2481674
         * are separate actions; normal camera end and skip request the same
         * exit. Never substitute the ordinary SET placement for these poses. */
        if(action==0)ENGINE(CE_DEMO_SURFACE_HOLD,0,0,0,0,0);
        if(s->phase==0) {
            s->phase=1;
            ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,1,0,0,0,0);
            ENGINE(CE_DEMO_POSE,action==0?0:2,0,0,0,0);
        } else if(action==4) {
            if(s->phase==1 && ENGINE(CE_DONE,0,0,0,0,0))
                ENGINE(CE_COMPLETE,0,4,0,0,0);
        } else if(s->phase==1) {
            /*20FE0F0(260) compares the movie's30-Hz clock to130. */
            if(ENGINE(CE_DEMO_WAIT,260,0,0,0,0)) {
                s->phase=2;ENGINE(CE_DEMO_CLEAR_TIME,0,0,0,0,0);
                ENGINE(CE_PLAY,202,0,0,0,42);
            }
        } else if(s->phase==2) {
            ENGINE(CE_DEMO_FX,2,0,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,1,0,0,688,0))
                ENGINE(CE_DEMO_VERTICAL,1,0,0,-25,0);
            if(ENGINE(CE_DONE,0,0,0,0,0)) {
                s->phase=3;ENGINE(CE_DEMO_CLEAR_TIME,0,0,0,0,0);
                ENGINE(CE_PLAY,211,0,0,0,0);
                ENGINE(CE_DEMO_POSE,1,0,0,0,0);
                ENGINE(CE_DEMO_VERTICAL,0,0,0,0,0);
            }
        } else if(s->phase==3) {
            ENGINE(CE_DEMO_FX,3,0,0,0,0);
        }
        return 1;
    }
    if(category==0 && (action<=2 || action==4 || action==5)) {
        ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
        ENGINE(CE_RELAX_PITCH,0,0,0,0,0);
        if(s->phase==0) {
            s->phase=1;
            ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY_IF_DIFFERENT,1,1,0,20,0);
        } else if(s->phase==1 && ENGINE(CE_DONE,0,0,0,0,0)) {
            ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && action==0) {
        /* Original247B038: the direct77 entry starts at0, unlike7/9's30.
         * Track only yaw until the source40-frame mode1 predicate holds. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,77,1,0,20,0);ENGINE(CE_ATTACK,0,10,0,0,0);
        } else if(s->phase==1) {
            if(!ENGINE(CE_CROSS_FRAME,1,0,0,40,0))ENGINE(CE_AIM_YAW,64,0,0,0,0);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && (action==20 || action==30)) {
        /* Original247C5AC variant0 (em020: mot200) and variant1 (em070: mot220). */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,action==30?220:200,0,0,20,0);ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
        } else if(s->phase==1) {
            if(action==30) {
                if(ENGINE(CE_CROSS_FRAME,3,0,0,0,300)) {
                    ENGINE(CE_REFRESH_TARGET,0,0,0,0,0);
                    ENGINE(CE_AIM_TARGET,32,32,0,0,0);
                }
            } else if(ENGINE(CE_CROSS_FRAME,2,0,0,400,0))ENGINE(CE_AIM_TARGET,32,32,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,2,0,0,780,0))ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,172,192) && ENGINE(CE_EVENT_PERIOD,2,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,95,3,-80,100);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,196,308) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_ATTACHED,45,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,196,340) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,167,3,-50,100);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,336,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_WORLD,44,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,344,0)) {
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL16,0,3,-50,1);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL13,2,3,0,1);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_ACTOR_PRESENTATION,6,3,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,0,0,0,520,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,136,3,-50,50);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,780,800) && ENGINE(CE_EVENT_PERIOD,2,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,95,3,-80,100);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && action==21) {
        /* 3U 0247CB0C, reached by both species through EMC 1/14.
         * This action was absent: native acceptance suspended the script,
         * but no motion/finish consumer existed until a flinch replaced it. */
        ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,201,0,0,20,0);
        } else if(s->phase==1) {
            ENGINE(CE_YAW_WINDOW,(uint32_t)-65536,0,0,80,240);
            if(ENGINE(CE_CROSS_FRAME,2,0,0,240,0))ENGINE(CE_AIM_TARGET,32,0,0,0,0);
            else if(ENGINE(CE_CROSS_FRAME,3,0,0,240,380))ENGINE(CE_AIM_TARGET,32,256,0,0,0);
            else if(ENGINE(CE_CROSS_FRAME,1,0,0,900,0))ENGINE(CE_RELAX_PITCH,0,0,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,210,292) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,96,3,50,50);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,320,500) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_ATTACHED,47,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,320,496) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,168,3,0,80);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,546,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_WORLD,44,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,556,0)) {
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL16,1,3,-50,1);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL13,3,3,0,1);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_ACTOR_PRESENTATION,6,3,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,0,0,0,706,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,137,3,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,924,944) && ENGINE(CE_EVENT_PERIOD,2,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,97,3,-80,100);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && action==28) {
        /* 3U em070 0247D71C: horizontal sweeping water beam (mot221, uShell016/18). */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,221,1,0,30,0);ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_CROSS_FRAME,3,0,0,435,455) && ENGINE(CE_EVENT_PERIOD,2,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,95,3,-80,100);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,459,571) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_ATTACHED,45,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,196,340) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,167,3,-50,100);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,600,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_WORLD,44,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,538,0)) {
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL16,18,3,-50,1);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_ACTOR_PRESENTATION,6,3,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,0,0,0,400,0))ENGINE(CE_ANGLE_LERP_INIT,1,1,0,-90,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,400,500))ENGINE(CE_ANGLE_LERP_STEP,1,0,0,400,500);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,500,0))ENGINE(CE_ANGLE_LERP_STEP,1,1,0,400,500);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,540,0))ENGINE(CE_ANGLE_LERP_INIT,1,1,0,180,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,540,720))ENGINE(CE_ANGLE_LERP_STEP,1,0,0,540,720);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,720,0))ENGINE(CE_ANGLE_LERP_STEP,1,1,0,540,720);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,755,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,136,3,-50,50);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,780,800) && ENGINE(CE_EVENT_PERIOD,2,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,95,3,-80,100);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && (action==29 || action==31 || action==32 || action==33)) {
        /* 3U em070 0247E3D4/E7EC/EC08/F07C: vertical sweeping giant beam (mot230, uShell016/19). */
        uint32_t top=(action==29 || action==32);
        uint32_t tracked=(action==32 || action==33);
        ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
        ENGINE(CE_HOLD_ROLL,0,0,0,0,0);
        if(tracked)ENGINE(CE_RELOAD_SHARED22D8,0,0,0,0,0);
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_WEIGHTS_RESET,0,0,0,0,0);
            ENGINE(CE_PLAY,230,1,0,30,0);
            ENGINE(CE_SET_ROLL_ZERO,0,0,0,0,0);
            ENGINE(CE_ANGLE_LERP_INIT,0,0,0,top?270.f:90.f,0);
        } else if(s->phase==1) {
            if(!tracked) {
                ENGINE(CE_REFRESH_TARGET,0,0,0,0,0);
                ENGINE(CE_AIM_SWEEP_YAW,top?1u:0u,0,0,0,0);
            } else {
                if(ENGINE(CE_CROSS_FRAME,3,0,0,0,480))ENGINE(CE_REFRESH_TARGET,0,0,0,0,0);
                if(ENGINE(CE_CROSS_FRAME,3,0,0,300,800))ENGINE(CE_AIM_YAW,48,0,0,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,3,0,0,0,90))ENGINE(CE_ANGLE_LERP_STEP,0,0,0,0,90);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,90,0))ENGINE(CE_ANGLE_LERP_STEP,0,1,0,0,90);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,40,0))ENGINE(CE_ANGLE_LERP_INIT,2,1,0,top?180.f:-180.f,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,40,150))ENGINE(CE_ANGLE_LERP_STEP,2,0,0,40,150);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,150,0))ENGINE(CE_ANGLE_LERP_STEP,2,1,0,40,150);
            /* 3U common helper 0247E0C0: uShell016/19 + FX/SE. */
            if(ENGINE(CE_CROSS_FRAME,0,0,0,312,0)) {
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL16,19,3,-50,1.2999999523162842f);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_SHELL13,2,3,0,1.2999999523162842f);
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_ACTOR_PRESENTATION,6,3,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,3,0,0,100,150) && ENGINE(CE_EVENT_PERIOD,2,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,95,3,-80,100);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,200,260) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_ATTACHED,45,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,200,270) && ENGINE(CE_EVENT_PERIOD,4,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,167,3,-50,100);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,300,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_EFFECT_WORLD,44,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,470,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,136,3,0,0);
            if(ENGINE(CE_DONE,0,0,0,0,0)) {
                ENGINE(CE_FLIP_ANGLES_180,0,0,0,0,0);
                ENGINE(CE_COMPLETE,0,4,0,0,0);
            }
        }
        return 1;
    }
    if(category==7 && action>=1 && action<=5) {
        /* Original247B120 variants0..4. Ceadeus has only row9 here;
         * Abyssal's second slot and late row31 do not belong to this family. */
        if(s->phase==0) {
            s->phase=1;s->subphase=0;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_WEIGHTS_RESET,0,0,0,0,0);
            ENGINE(CE_PLAY,74,1,0,14,0);
            if(action!=1)ENGINE(CE_PLAY_SECONDARY,(action==2 || action==4)?75:76,1,0,14,0);
            ENGINE(CE_ATTACK,0,9,8,0,0);
        } else if(s->phase==1) {
            if(action!=1) {
                float weight;
                if(!ENGINE(CE_CROSS_FRAME,1,0,0,40,0)) {
                    uint32_t bits=ENGINE(CE_PREVIOUS_FRAME,0,0,0,0,0);
                    float previous;memcpy(&previous,&bits,4);weight=previous/40.0f;
                } else if(!ENGINE(CE_CROSS_FRAME,1,0,0,160,0))weight=1;
                else if(!ENGINE(CE_CROSS_FRAME,1,0,0,230,0)) {
                    uint32_t bits=ENGINE(CE_PREVIOUS_FRAME,0,0,0,0,0);
                    float previous;memcpy(&previous,&bits,4);weight=1.0f-(previous-160.0f)/70.0f;
                } else weight=0;
                if(weight<0)weight=0;
                if(weight>1)weight=1;
                if(action>=4)weight*=.5f;
                ENGINE(CE_LAYER_WEIGHT,0,0,0,1.0f-weight,0);
                ENGINE(CE_LAYER_WEIGHT,1,0,0,weight,0);
            }
            if(s->subphase==0 && !ENGINE(CE_ATTACK_ACTIVE,0,0,0,0,0))s->subphase=1;
            ENGINE(CE_YAW_WINDOW,(uint32_t)-5461,0,0,0,160);
            ENGINE(CE_YAW_WINDOW,38229,0,0,160,260);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && action>=9 && action<=16) {
        /* Original247BD34 variants0..7. Variant0 stays in this request:
         * clip77 starts at30 and registers row10. Source25B5D20 retains the AI
         * continuation; it is not the immediate25B5CB8 used by5/15. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,58,1,0,10,0);
            ENGINE(CE_PROGRESS_INIT,16,0,0,action==9?-2000:action<=14?-1450:action==15?-1300:-1600,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_CROSS_FRAME,1,0,0,20,0)) {
                if(ENGINE(CE_PROGRESS_STEP,0,64,0,0,0) ||
                   ENGINE(CE_CROSS_FRAME,1,0,0,168,0)) {
                    if(action==9) {
                        s->phase=2;ENGINE(CE_PLAY,77,1,0,30,30);
                        ENGINE(CE_ATTACK,0,10,0,0,0);
                    } else ENGINE(CE_REQUEST_CONTINUATION,7,action<=14?action-9:action==15?17:8,0,0,0);
                }
            }
        } else if(s->phase==2 && ENGINE(CE_DONE,0,0,0,0,0)) {
            ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && (action==8 || action==17)) {
        /* Original247BBA8/247C164. Height and yaw tracking share a gate,
         * but neither changes pitch. Keep the original predicate modes. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,action==8?79:78,action==8?1:0,0,10,0);
            ENGINE(CE_ATTACK,0,action==8?1:11,action==8?0:8,0,0);
            if(action==17)ENGINE(CE_ATTACK,1,12,16,0,0);
        } else if(s->phase==1) {
            uint32_t track=action==8?
                (ENGINE(CE_CROSS_FRAME,2,0,0,60,0) || ENGINE(CE_CROSS_FRAME,3,0,0,140,200)):
                !ENGINE(CE_CROSS_FRAME,1,0,0,50,0);
            if(track) {
                ENGINE(CE_TURN_HEIGHT,0,0,0,10,10);
                ENGINE(CE_AIM_YAW,action==8?80:64,0,0,0,0);
            }
            if(action==8)ENGINE(CE_YAW_WINDOW,65536,0,0,60,140);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && action>=22 && action<=26) {
        /* Original247D050/D160/D208/D2D0. Preserve the source's explicit
         * no-hit action24 and independent slots on action25. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            if(action==26)s->subphase=0;
            ENGINE(CE_PLAY,action==22?80:action==23?81:action+179,1,0,20,0);
            if(action==22 || action==23)ENGINE(CE_ATTACK,0,17,0,0,0);
            else if(action==25) {
                ENGINE(CE_ATTACK,0,18,0,0,0);ENGINE(CE_ATTACK,1,19,0,0,0);
            } else if(action==26)ENGINE(CE_ATTACK,0,21,0,0,0);
        } else if(s->phase==1) {
            if(action==22 || action==23)
                ENGINE(CE_YAW_WINDOW,action==22?16384u:(uint32_t)-16384,0,0,120,200);
            else if(action==26)ENGINE(CE_YAW_WINDOW,65536,0,0,60,340);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && (action==6 || action==7)) {
        /* Original247B570. Variant1 saves its own position, keeps the
         * zero approach offset and adds73 ->72 before common recovery. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PROGRESS_INIT,18,0,0,action==6?-1400:0,0);
            if(action==7)ENGINE(CE_POSITION_SAVE,0,0,0,0,0);
            ENGINE(CE_PLAY,70,1,0,10,0);
        } else if(s->phase==1) {
            ENGINE(CE_PROGRESS_STEP,0,128,0,0,0);
            ENGINE(CE_RELAX_STEEP,0,0,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,128,0)) {
                ENGINE(CE_ATTACK,0,6,11,0,0);ENGINE(CE_ATTACK,1,33,35,0,0);
            }
            if(ENGINE(CE_DONE,0,0,0,0,0)) {
                s->phase=2;ENGINE(CE_PLAY,71,0,0,0,0);
            }
        } else if(s->phase==2) {
            if(ENGINE(CE_PROGRESS_STEP,0,128,0,0,0)) {
                s->phase=3;ENGINE(CE_PLAY,action==7?73:72,1,0,16,0);
            }
            ENGINE(CE_RELAX_STEEP,0,0,0,0,0);
        } else if(s->phase==4) {
            if(ENGINE(CE_BUDGET_STEP,1,0,0,0,0)) {
                s->phase=5;ENGINE(CE_PLAY,72,1,0,16,0);
            }
        } else if(s->phase==3 && action==7) {
            ENGINE(CE_YAW_WINDOW,32768,0,0,40,130);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,16,0)) {
                ENGINE(CE_DISABLE_ATTACK,0,0,0,0,0);ENGINE(CE_ATTACK,0,14,16,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,0,0,0,32,0))ENGINE(CE_DISABLE_ATTACK,1,0,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,360,0)) {
                ENGINE(CE_ATTACK,0,6,11,0,0);ENGINE(CE_ATTACK,1,33,35,0,0);
            }
            if(ENGINE(CE_DONE,0,0,0,0,0)) {
                s->phase=5;ENGINE(CE_PLAY,72,1,0,16,0);
            }
        } else if(s->phase==3 || s->phase==5) {
            if(ENGINE(CE_CROSS_FRAME,0,0,0,16,0)) {
                ENGINE(CE_DISABLE_ATTACK,0,0,0,0,0);ENGINE(CE_ATTACK,0,13,16,0,0);
            }
            if(ENGINE(CE_CROSS_FRAME,0,0,0,32,0))ENGINE(CE_DISABLE_ATTACK,1,0,0,0,0);
            ENGINE(CE_YAW_WINDOW,32768,0,0,150,240);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && action==27) {
        /* Original247D3C0. These five direct world-Y writes are additional
         * to motion206's native root track, not replacements for it. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,206,1,0,40,0);
            ENGINE(CE_ATTACK,0,20,8,0,0);ENGINE(CE_ATTACK,1,34,16,0,0);
        } else if(s->phase==1) {
            static const float windows[][3]={
                {520,600,-8.375f},{600,660,2.1666667461395264f},
                {660,750,10.44444465637207f},{840,1000,-4.3125f},
                {1000,1204,1.4215686321258545f}};
            for(unsigned i=0;i<5;i++) {
                if(ENGINE(CE_CROSS_FRAME,4,0,0,windows[i][0],windows[i][1])) {
                    ENGINE(CE_VERTICAL_STEP,0,0,0,windows[i][2],0);break;
                }
            }
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category==7 && (action==18 || action==19)) {
        /* Original247C418: the circle continuation uses clip37, keeping
         * the preceding clip36 blend and both original body hit slots. */
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,action==18?68:37,0,0,action==18?4:6,0);
            ENGINE(CE_ATTACK,0,action==18?15:7,action==18?8:0,0,0);
            ENGINE(CE_ATTACK,1,action==18?16:8,action==18?16:0,0,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_CROSS_FRAME,2,0,0,60,0))ENGINE(CE_AIM_TARGET,192,320,0,0,0);
            if(ENGINE(CE_CROSS_FRAME,2,0,0,action==18?190:380,0))ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
            ENGINE(CE_YAW_WINDOW,32768,0,0,action==18?358:338,action==18?398:428);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(category!=5)return 0;
    if(action==13) {
        /* 3U 02479FB8: Area 3 rage roar (EMC 6/0 -> 5/13, shared by em020 & em070).
         * Plays clip 53 (blend 20) and registers attack row 35 (frames 230..290,
         * reaction=5 HG earplugs roar, hitsize group 10 r=1500 on head bone 3).
         * 3U 020DB7E8 (optional uAppHazeFilter) is absent in GU per dire-miralis. */
        if(s->phase==0) {
            s->phase=1;
            ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,53,1,0,20,0);
            ENGINE(CE_ATTACK,0,35,0,0,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_CROSS_FRAME,0,0,0,228,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,0,3,0,0);
            if(ENGINE(CE_CROSS_FRAME,3,0,0,230,580) && ENGINE(CE_EVENT_PERIOD,7,0,0,0,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,1,3,0,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,290,0))
                ENGINE(CE_SOURCE_EVENT,CE_EVENT_FAMILY39,3,3,0,0);
            if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
        return 1;
    }
    if(action==28 || action==29) {
        /* 3U em070 0247A7FC (5/28 top pt6->7 -> 7/32) & 0247AB34 (5/29 bot pt8->9 -> 7/33). */
        uint32_t pt_a=(action==28)?6u:8u, pt_b=(action==28)?7u:9u;
        uint32_t next_main=(action==28)?32u:33u, next_alt=(action==28)?29u:31u;
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            /* Both original handlers clear the previous movement vector
             * through 25BDC40 before assigning the first map target. */
            ENGINE(CE_MOVE_CLEAR,0,0,0,0,0);
            ENGINE(CE_SET_TARGET_POINT,pt_a,0,0,0,0);
            ENGINE(CE_PROGRESS_INIT,18,0,0,0,0);
            ENGINE(CE_PLAY,70,1,0,10,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_CROSS_FRAME,0,0,0,128,0)) {
                ENGINE(CE_ATTACK,0,6,11,0,0);ENGINE(CE_ATTACK,1,33,35,0,0);
            }
            if(ENGINE(CE_DONE,0,0,0,0,0)) {
                s->phase=2;ENGINE(CE_PLAY,71,1,0,0,0);
            }
        } else if(s->phase==2) {
            if(ENGINE(CE_PROGRESS_STEP,0,512,0,0,0) && !ENGINE(CE_MIXING,0,0,0,0,0))
                s->phase=3;
        } else if(s->phase==3) {
            s->phase=4;
            ENGINE(CE_SET_TARGET_POINT,pt_b,0,0,0,0);
            ENGINE(CE_PROGRESS_INIT,18,0,0,0,0);
        } else if(s->phase==4) {
            if(ENGINE(CE_PROGRESS_STEP,0,273,0,0,0) && !ENGINE(CE_MIXING,0,0,0,0,0))
                ENGINE(CE_REQUEST_IMMEDIATE,7,next_main,0,0,0);
        } else if(s->phase==5) {
            if(ENGINE(CE_DONE,0,0,0,0,0))
                ENGINE(CE_REQUEST_IMMEDIATE,7,next_alt,0,0,0);
        }
        return 1;
    }
    if(action==7 || action==8) {
        /* Original2479564 variant0. This is a saved-target rise, with
         * three completed cycles and7/18 continuation, not circle yaw. */
        unsigned table=(action&1)?1:2;
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_TARGET_RAISE,0,0,0,2000,0);
            ENGINE(CE_TURN_BEGIN,table,table==1?69:67,table==1?53248:12288,0,0);
        } else if(s->phase==1) {
            if(ENGINE(CE_TURN_UPDATE,table,0,0,0,0)) {
                s->phase=2;s->subphase=0;
                ENGINE(CE_BUDGET_INIT,0,0,0,1000,0);
                ENGINE(CE_PLAY,table==1?41:44,1,0,48,0);
            }
        } else if(s->phase==2) {
            uint32_t active=ENGINE(CE_CROSS_FRAME,3,0,0,160,260);
            ENGINE(CE_AIM_TARGET,64,active?128:64,0,0,0);
            ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
            if(ENGINE(CE_BUDGET_STEP,0,0,0,0,0)) {
                if(!ENGINE(CE_CROSS_FRAME,3,0,0,100,400)) {
                    s->phase=3;s->ending=1;ENGINE(CE_PLAY,47,1,0,60,0);
                }
            } else if(ENGINE(CE_DONE,0,0,0,0,0)) {
                s->subphase=(s->subphase+1)&255;
                if(s->subphase>=3) {
                    s->phase=3;s->subphase=0;
                    ENGINE(CE_PLAY,19,1,0,40,0);
                    ENGINE(CE_TARGET_RESTORE,0,0,0,0,0);
                } else if(s->ending!=1) {
                    ENGINE(CE_PLAY,ENGINE(CE_CURRENT_MOTION,0,0,0,0,0)==41?44:41,1,0,48,0);
                }
            }
        } else if(s->phase==3) {
            if(s->ending==1) {
                if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
            } else {
                if(ENGINE(CE_CROSS_FRAME,1,0,0,40,0))ENGINE(CE_AIM_TARGET,32,256,0,0,0);
                ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
                if(ENGINE(CE_DONE,0,0,0,0,0)) {
                    ENGINE(CE_PLAY,67,0,0,10,0);
                    ENGINE(CE_REQUEST_IMMEDIATE,7,18,0,0,0);
                }
            }
        }
        return 1;
    }
    if((action>=9 && action<=12) || action==15 || action==16) {
        /* Original2479564, variants1/2/3. */
        unsigned variant=action<=10?1:action<=12?2:3,table=(action&1)?1:2;
        if(s->phase==0) {
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PROGRESS_INIT,26,0,0,0,0);
            ENGINE(CE_TURN_BEGIN,table,table==1?69:67,table==1?59392:6144,0,0);
        } else if(s->phase==1) {
            uint32_t turned=ENGINE(CE_TURN_UPDATE,table,0,0,0,0);
            ENGINE(CE_PROGRESS_STEP,0,0,0,0,0);
            if(turned) {
                s->phase=2;s->subphase=0;
                ENGINE(CE_BUDGET_INIT,0,0,0,1000,0);
                ENGINE(CE_PLAY,table==1?41:44,1,0,48,0);
            }
        } else if(s->phase==2) {
            uint32_t arrived=0;
            if(variant!=3) {
                arrived=ENGINE(CE_PROGRESS_STEP,0,16,0,0,0);
                if(ENGINE(CE_MIXING,0,0,0,0,0))arrived=0;
            }
            uint32_t active=ENGINE(CE_CROSS_FRAME,3,0,0,160,260);
            ENGINE(CE_CIRCLE_YAW,0,0,0,active?80:0,0);
            if(variant==3)arrived=ENGINE(CE_DONE,0,0,0,0,0);
            uint32_t expired=ENGINE(CE_BUDGET_STEP,0,0,0,0,0);
            if(arrived || expired) {
                if(!ENGINE(CE_CROSS_FRAME,3,0,0,100,400)) {
                    s->phase=3;
                    if(variant==1) {s->ending=1;ENGINE(CE_PLAY,47,1,0,60,0);}
                    else ENGINE(CE_PLAY,35,1,0,40,0);
                }
            } else if(ENGINE(CE_DONE,0,0,0,0,0) && s->ending!=1) {
                ENGINE(CE_PLAY,ENGINE(CE_CURRENT_MOTION,0,0,0,0,0)==41?44:41,1,0,48,0);
            }
        } else if(s->phase==3) {
            if(s->ending==1) {
                if(ENGINE(CE_DONE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
            } else {
                if(ENGINE(CE_CROSS_FRAME,1,0,0,40,0))ENGINE(CE_AIM_TARGET,32,256,0,0,0);
                ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
                if(ENGINE(CE_DONE,0,0,0,0,0)) {
                    ENGINE(CE_PLAY,36,0,0,10,0);
                    ENGINE(CE_REQUEST_IMMEDIATE,7,19,0,0,0);
                }
            }
        }
        return 1;
    }
    if(action==1 || action==2) {
        /* Original24790D0. The retreat budget consumes source dt, while
         * the position step independently consumes dt*0.5 in25BDC5C. */
        ENGINE(CE_HOLD_PITCH,0,0,0,0,0);
        if(s->phase==0) {
            s->phase=1;s->subphase=0;
            ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_TURN_BEGIN,0,1,0,0,0);
            ENGINE(CE_MOVE_CLEAR,0,0,0,0,0);
            if(action==2)ENGINE(CE_RETREAT_INIT,0,0,0,-5,40);
        } else if(s->phase==1) {
            if(action==2 && s->subphase==0 && ENGINE(CE_RETREAT_STEP,0,0,0,1,0))s->subphase++;
            if(ENGINE(CE_TURN_UPDATE,0,0,0,0,0))ENGINE(CE_COMPLETE,0,4,0,0,0);
            else {
                ENGINE(CE_TURN_HEIGHT,0,0,0,5,10);
                ENGINE(CE_AIM_TARGET,64,0,0,0,0);
            }
        }
        return 1;
    }
    if(swim(s,action,service,context))return 1;
    uint32_t variant=0;
    const int approach=action==3 || action==4 || action==5 || action==23;
    if(!approach && action!=0 && action!=6)return 0;
    if(approach) {
        variant=action==4?1:action==5?2:0;
        if(s->phase==0) {
            s->phase=1;
            ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,55,1,0,20,0);
            ENGINE(CE_PROGRESS_INIT,18,0,0,0,0);
            if(variant)ENGINE(CE_PROGRESS_REMAINING,0,0,0,variant==1?1400.0f:3000.0f,0);
        } else if(s->phase==1) {
            /* Source checks blend only after arrival; no transition while
             * request mixing remains. Completion is not tested this phase. */
            if(ENGINE(CE_PROGRESS_STEP,0,128,0,0,0) && !ENGINE(CE_MIXING,0,0,0,0,0)) {
                s->phase=2;
                ENGINE(CE_PLAY,47,1,0,40,0);
            }
        } else if(s->phase==2 && ENGINE(CE_DONE,0,0,0,0,0)) {
            ENGINE(CE_COMPLETE,0,4,0,0,0);
        }
    } else if(s->phase==0) {
        s->phase=1;
        ENGINE(CE_SET_MODE,2,0,0,0,0);
        ENGINE(CE_PLAY,action==0?50:58,action==0?3:1,0,action==0?40:10,0);
    } else if(s->phase==1 && ENGINE(CE_DONE,0,0,0,0,0)) {
        ENGINE(CE_COMPLETE,0,4,0,0,0);
    }
#undef ENGINE
    return 1;
}

CE_API uint32_t ceadeus_hit_window(int32_t row_start,int32_t row_duration,
    float blend,float dt,float previous,uint32_t force,float *start,float *duration) {
    *duration=(float)row_duration;
    if(row_start<=0){*start=(float)-row_start;return 1;}
    float remaining=blend-dt;
    if(remaining<0 || force)remaining=0;
    float offset=(float)row_start+(remaining-previous);
    *start=offset;
    if(offset<0) {
        *duration+=offset;*start=0;
        if(*duration<=0)return 0;
    }
    return 1;
}

CE_API uint32_t ceadeus_relax_pitch(uint32_t pitch,float dt) {
    /* Original2478E18 operates on the full word but tests the low16 bits.
     * Preserve each float rounding and its 64-unit dead zone. */
    uint32_t low=pitch&65535u;
    if(low<64 || low>65472)return 0;
    float delta=(dt*.5f)*64.0f;
    int32_t step=delta<2147483648.0f?(int32_t)delta:
        (int32_t)(delta-2147483648.0f)+(int64_t)INT32_MIN;
    if(low<32768) {pitch-=(uint32_t)step;if((pitch&65535u)>=32768)return 0;}
    else {pitch+=(uint32_t)step;if((pitch&65535u)<32768)return 0;}
    return pitch;
}

CE_API uint32_t ceadeus_query(uint32_t q, const CeQueryInput *i) {
    switch(q) {
    case 0: {
        float dy=i->target_y-i->own_y;
        if(dy>=1400)return 2;
        if(dy>=400)return 1;
        if(dy<=-1400)return 4;
        if(dy<=-400)return 3;
        return 0;
    }
    case 1:return i->advance8000!=0;
    case 2:return i->cooldown2130<=0 && i->scene2dc0==0;
    case 3:return i->pursuit213c>0;
    /* Shared species queries are exported for exact data preservation;
     * ordinary em020's script graph never requests4/5. */
    case 4:
        if(i->point_b_y<i->own_y)return 1;
        if(i->point_c_y>i->own_y)return 0;
        return i->point_a_y<=i->target_y;
    case 5:return i->shared22d8<=0;
    default:return 0;
    }
}

CE_API void ceadeus_timers_update(CeTimers *t, float dt,
    uint32_t map, uint32_t area, uint32_t progress) {
    if(t->cooldown2130>0)t->cooldown2130-=0.5f*dt;
    if(map==7 && area==2 && progress==6 && t->pursuit213c>0)
        t->pursuit213c-=0.5f*dt;
    if(t->shared22d8>0) {
        t->shared22d8-=dt;
        if(t->shared22d8<=0)t->shared22d8=0;
    }
}

CE_API void ceadeus_action_changed(CeTimers *t, uint32_t category, uint32_t action) {
    /* Original2481B1C reloads at the real action transition, not at an AI
     * weight selection or each handler update. */
    if(category==5 && action==23)t->cooldown2130=6300.0f;
    if(category==7 && (action==32 || action==33))t->shared22d8=3600.0f;
}
