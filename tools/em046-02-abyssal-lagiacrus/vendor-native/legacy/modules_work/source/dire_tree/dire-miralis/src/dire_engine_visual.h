/* Source25AE74C..25AE954 visual translation producer, before2277D08.
 * record60/70 is NOT root velocity or physical position. D30 is applied
 * after final local blend, as already implemented by dire_engine_matrix. */
#ifndef DIRE_ENGINE_VISUAL_H
#define DIRE_ENGINE_VISUAL_H
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
typedef struct {
    float offset[4],drift;
    unsigned char hold_decay; /* sourceE9, cleared by frame begin */
    bool ready;
} DireVisualSource;
static inline void dire_engine_visual_begin(DireVisualSource *s) {
    memset(s->offset,0,sizeof s->offset);s->hold_decay=0;
}
static inline float dire_engine_visual_factor(float base,float rate) {
    return (base*rate)/2.f; /* real em075 metadata08=2 */
}
/*312A1E0, positive normal input. The decay base is exactly source .9, or
 * its source float32 reciprocal for a negative exponent. */
static inline float dire_visual_source_log(float value) {
    uint32_t bits;memcpy(&bits,&value,4);
    int power=(int)(bits>>23)-126;
    bits=(bits&0x7fffffu)|0x3f000000u;
    if(bits<0x3f3504f3u){power--;bits+=0x800000u;}
    memcpy(&value,&bits,4);
    float ratio=(value-1.f)/(value+1.f),squared=ratio*ratio;
    float numerator=fmaf(0.8955405950546265f,squared,-3.31355619430542f)*ratio;
    float fraction=numerator/(squared-1.6567779779434204f);
    return fmaf((float)power,0.6931471824645996f,fraction);
}
/*312A448: retain the original two polynomial branches and exponent-bit
 * reconstruction. Host expf/powf have different results in this game. */
static inline float dire_visual_source_exp(float x) {
    int power=0;float y;
    if(x>=-0.6931471824645996f && x<=0.6931471824645996f) {
        if(x==0)return 1.f;
        if(x<0){x=x+0.6931471824645996f;power=-1;}
        y=fmaf(0.011734656058251858f,x,0.038942690938711166f);
        y=fmaf(y,x,0.16763418912887573f);
        y=fmaf(y,x,0.49984827637672424f);
        y=fmaf(y,x,1.000008463859558f);
    } else {
        if(x>=88.72283935546875f)return INFINITY;
        if(x< -87.3365478515625f)return 0;
        if(isnan(x))return x;
        x=x*1.4426950216293335f;power=(int)x;
        x=x-(float)power;
        if(x<0){x=x+1.f;power--;}
        y=fmaf(0.0018775766948238015f,x,0.00898933969438076f);
        y=fmaf(y,x,0.05582631751894951f);
        y=fmaf(y,x,0.24015361070632935f);
        y=fmaf(y,x,0.6931530833244324f);
    }
    y=fmaf(y,x,0.9999999403953552f);
    uint32_t bits;memcpy(&bits,&y,4);bits+=(uint32_t)power<<23;memcpy(&y,&bits,4);
    return y;
}
static inline float dire_visual_source_decay(float exponent) {
    float base=0.8999999761581421f;
    if(exponent<0){exponent=-exponent;base=1.f/base;}
    if(isinf(exponent))return base<=1.f?0:INFINITY;
    if(exponent<2147483648.f && exponent>=0 && exponent==(float)(int)exponent) {
        unsigned power=(unsigned)exponent;float result=1;
        while(power) {if(power&1)result=result*base;base=base*base;power>>=1;}
        return result;
    }
    return dire_visual_source_exp(exponent*dire_visual_source_log(base));
}
static inline bool dire_engine_visual_step(DireVisualSource *s,unsigned mode,
        float mode3_offset,float base,float rate,float dt,float matrix_offset[3]) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(mode==3)s->offset[1]=fmaf(mode3_offset,base*rate,s->offset[1]);
    float d=s->drift;
    if(mode!=4 && !s->hold_decay) {
        if(fabsf(d)>100.)d=d*dire_visual_source_decay(dt*0.5f);
        else if(d>10.f) {
            d=-fmaf(dt*0.5f,10.f,-d);
            if(d< -10.f)d=-10.f;
        } else if(d< -10.f) {
            d=fmaf(dt*0.5f,10.f,d);
            if(d>10.f)d=10.f;
        } else d=0;
        s->drift=d;
    }
    s->offset[1]=fmaf(s->drift,dire_engine_visual_factor(base,rate),s->offset[1]);
    memcpy(matrix_offset,s->offset,12);return true;
}
#endif
