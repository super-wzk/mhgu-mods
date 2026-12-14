/* JPv96 2278B5C history0 and25B9420 with a non-NULL fraction output.
 * Field names retain source offsets: do not reverse29C/2A0 to fit a fixture
 * clock alias. PPC bge/ble mean !LT/!GT, including unordered comparisons. */
#ifndef DIRE_FRAME_WINDOW_H
#define DIRE_FRAME_WINDOW_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

typedef struct {
    float source_29c,source_2a0,end,loop,rate,blend; /*29C/2A0/2A4/2A8/2AC/294 */
    float dt,delay;                           /*1C/D14 */
    uint32_t updates,flags;                   /*D64/D10 */
} DireFrameWindow;

/* Do not replace these branches by GU727D0: it has additional modes,
 * rounding/history reconstruction and different first-update behavior. */
static inline unsigned dire_frame_gate_history(const DireFrameWindow *c,unsigned mode,
        float low,float high,bool presentation,float source_d1c) {
    bool blending=c->blend>0,wrapped=false;
    float previous=0,current=c->source_2a0,span=fmaf(c->rate,c->dt,0.00009999999747378752f);
    if(!presentation && blending && !(-fmaf(c->rate,c->dt,-c->blend)>0) && mode==8)blending=false;
    bool history;
    if(mode==2 || mode==6 || mode==7) {
        history=(!blending || (c->flags&1)) && c->updates!=0 && !(c->delay>0);
    } else {
        if((blending && !(c->flags&1)) || c->delay>0)return 0;
        history=true;
    }
    if(history) {
        /* Actual2278C7C..C84 assigns f12=2A0 then f10=29C.
         * Getter25B9400 still returns2A0; do not silently exchange fields
         * to make a conventional previous/current crossing formula. */
        previous=presentation?source_d1c:c->source_2a0;
        current=presentation?c->source_2a0:c->source_29c;
        if(current<previous) {
            float a=c->end-previous,b=current-c->loop;
            span=a+b;wrapped=true;
        } else span=current-previous;
    } else previous=current;
    switch(mode) {
    case 0:
        if(!wrapped) {
            if(!(low>previous))return c->updates==1;
            return !(low>current);
        }
        if(!(low>current) && !(low<c->loop))return 1;
        return low>previous;
    case 1:case 6:
        if(!(current<low))return 1;
        return wrapped && !((previous+span)<low);
    case 2:return current<low;
    case 3:case 8:return !(current<low) && !(current>high);
    case 4:return current>low && !(current>high);
    case 5:return !(current<low) && current<high;
    case 7:return !(current<low) && (!(current>high) || previous<low);
    default:return 0;
    }
}
static inline unsigned dire_frame_gate(const DireFrameWindow *c,unsigned mode,float low,float high) {
    return dire_frame_gate_history(c,mode,low,high,false,0);
}
/* Source25B9770 passes history1 to the same2278B5C. Its previous
 * sample is sourceD1C; do not substitute29C or GU's reconstructed interval. */
static inline unsigned dire_frame_presentation_gate(const DireFrameWindow *c,float source_d1c,
        unsigned mode,float low,float high) {
    return dire_frame_gate_history(c,mode,low,high,true,source_d1c);
}
static inline float dire_frame_clamp(float value) {
    /* Actual205F12C adds zero before the two comparisons; retain -0 rules. */
    value=value+0.0f;
    if(value<0)value=0;
    if(value>1)value=1;
    return value;
}
static inline unsigned dire_frame_fraction(const DireFrameWindow *c,unsigned mode,
        float low,float high,float *fraction) {
    float span;
    if(c->source_29c<c->source_2a0) {
        float a=c->end-c->source_2a0,b=c->source_29c-c->loop;
        span=a+b;
    } else span=c->source_29c-c->source_2a0;
    bool range=(mode>=3 && mode<=5) || mode==8;
    float end=range?high+span:high;
    unsigned result=dire_frame_gate(c,range?8:mode,low,end);
    *fraction=0;
    if(!result)return result;
    if(range) {
        if(c->blend>0 && !(c->flags&1)) {
            float left=c->blend-c->dt;
            if(left<0) {
                if(c->dt!=0)*fraction=-fmaf(left,c->rate,-c->source_2a0)/c->dt;
                return result;
            }
        }
        if(span==0)return result;
        float start=c->source_2a0-low;
        if(start<0)*fraction=dire_frame_clamp(1+start/span);
        else {
            float twice=span+span,total=c->source_2a0+twice,over=total-end;
            *fraction=over>0?dire_frame_clamp(1-over/span):dire_frame_clamp(1);
        }
    } else if(span!=0)*fraction=1;
    return result;
}
#endif
