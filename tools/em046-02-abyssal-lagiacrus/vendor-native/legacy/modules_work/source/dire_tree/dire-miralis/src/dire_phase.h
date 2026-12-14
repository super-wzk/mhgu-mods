/* JPv96 em075 category5, 0258DD4C..0258E54C.
 * Engine services are explicit boundaries; no independent clock, phase timer,
 * target picker or automatic eligibility policy is introduced here. */
#ifndef DIRE_PHASE_H
#define DIRE_PHASE_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t phase, mode, flag_ee, flag_2c6;
    float y, surface, velocity[3], timer;
} DirePhase;

/* Values identify ORIGINAL services, not GU RVAs. The host adapter translates
 * each one only after its calling convention/side effects are established. */
enum DireService {
    DM_SUPPRESS_REACTION=0x25ad2b4, DM_HOLD_TRANSLATION=0x25ba88c,
    DM_SLOPE_HOLD=0x25ad298, DM_HOLD_HEIGHT=0x25ba87c,
    DM_MODE=0x25ac54c, DM_LIFT=0x25b568c,
    DM_PLAY=0x25ac954, DM_PLAY_DEFAULT=0x25aca08,
    DM_DONE=0x25b9778, DM_FRAME=0x25b9418,
    DM_READY=0x25a087c, DM_REQUEST=0x25b5cb8,
    DM_RATE=0x25b93ec, DM_INTEGRATE=0x25bdc5c,
    DM_FINISH_LAND=0x25b55f4, DM_FINISH_WATER=0x25b5734
};
typedef bool (*DireServiceCall)(void *context, unsigned service,
    unsigned a, unsigned b, unsigned c, unsigned d, float x, float y,
    unsigned *result, float *float_result);

static inline bool dire_phase_step(DirePhase *s, unsigned action,
                                  DireServiceCall call, void *context) {
    unsigned r=0; float f=0;
#define DM(api,a,b,c,d,x,y) do { if(!call(context,api,a,b,c,d,x,y,&r,&f))return dmcap_false(__FILE__,__func__,__LINE__); } while(0)
#define QUERY(api,a,x) DM(api,a,0,0,0,x,0)
#define PLAY(clip,blend) DM(DM_PLAY,clip,blend,0,1,0,0)
#define DEFAULT_PLAY(clip,blend) DM(DM_PLAY_DEFAULT,clip,blend,0,0,0,0)
    if(action>3)return dmcap_false(__FILE__,__func__,__LINE__);
    DM(DM_SUPPRESS_REACTION,0,0,0,0,0,0);
    if(action!=2) {
        DM(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
        DM(DM_SLOPE_HOLD,0,0,0,0,0,0);
    }
    if(action==0)DM(DM_HOLD_HEIGHT,0,0,0,0,0,0);
    if(action!=3)s->flag_2c6=0;
    if(action==0) {
        switch(s->phase) {
        case 0:
            s->phase++;
            DM(DM_LIFT,0,0,0,0,0,0);
            PLAY(210,20);
            break;
        case 1:
            QUERY(DM_DONE,0,0);
            if(r) {s->phase++; DEFAULT_PLAY(211,0);}
            break;
        case 2:
            QUERY(DM_DONE,0,0);
            if(r) {
                QUERY(DM_READY,0,0);
                if(r)DM(DM_REQUEST,5,1,0,0,0,0);
            }
            break;
        }
    } else if(action==1 || action==3) {
        switch(s->phase) {
        case 0:
            s->phase++;
            DM(DM_MODE,action==1?0:2,0,0,0,0,0);
            DEFAULT_PLAY(action==1?212:219,action==1?0:6);
            if(action==1) {
                s->y=s->surface;
                s->flag_ee|=4;
                s->timer=0;
            }
            break;
        case 1:
            QUERY(DM_DONE,0,0);
            if(r) {
                s->flag_ee&=(uint8_t)~4u;
                s->timer=0;
                PLAY(3,20);
                s->phase++;
            }
            break;
        case 2:
            DM(DM_FRAME,0,0,0,0,240,0);
            if(r) {PLAY(5,10); s->phase++;}
            break;
        case 3:
            QUERY(DM_DONE,0,0);
            if(r)DM(action==1?DM_FINISH_LAND:DM_FINISH_WATER,0,0,0,0,0,0);
            break;
        }
    } else {
        switch(s->phase) {
        case 0:
            s->phase++;
            DM(DM_MODE,0,0,0,0,0,0);
            PLAY(215,20);
            break;
        case 1:
            DM(DM_FRAME,1,0,0,0,280,0);
            if(r)DM(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
            DM(DM_FRAME,1,0,0,0,300,0);
            if(r) {s->phase++; DM(DM_LIFT,0,0,0,0,0,0);}
            break;
        case 2:
            DM(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
            QUERY(DM_DONE,0,0);
            if(r) {
                s->phase++;
                DEFAULT_PLAY(217,0);
                s->velocity[0]=s->velocity[1]=s->velocity[2]=0;
                DM(DM_RATE,0,0,0,0,0,0);
                s->velocity[1]=-11.579999923706055f*f;
            }
            break;
        case 3:
            DM(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
            DM(DM_INTEGRATE,0,0,0,0,1,0);
            DM(DM_FRAME,2,0,0,0,70,0);
            if(r) {DM(DM_HOLD_HEIGHT,0,0,0,0,0,0); break;}
            DM(DM_FRAME,1,0,0,0,100,0);
            /* PPC unordered compare also falls through to the handoff. */
            if(r || !(s->surface<s->y)) {
                DM(DM_MODE,2,0,0,0,0,0);
                s->y=s->surface;
                s->flag_2c6=1;
                s->phase++;
            }
            break;
        case 4:
            DM(DM_HOLD_TRANSLATION,0,0,0,0,0,0);
            s->flag_2c6=1;
            QUERY(DM_DONE,0,0);
            if(r)DM(DM_REQUEST,5,3,0,0,0,0);
            break;
        }
    }
#undef DEFAULT_PLAY
#undef PLAY
#undef QUERY
#undef DM
    return true;
}
#endif
