/* The post-model part of source25ADDAC, 25AEA50..25AEB14.
 * Ground normal is the PREVIOUS query's record160, not a GU response normal.
 * This stage precedes this frame's wall/query/height and final matrices. */
#ifndef DIRE_ENGINE_COMMON_MOTION_H
#define DIRE_ENGINE_COMMON_MOTION_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <string.h>

typedef struct {
    float displacement[4]; /* source460, computed BEFORE wall and height */
    uint8_t previous_mode; /* r25 captured at25AE3E0 */
    bool ready;
} DireCommonMotion;

/*3129D5C's positive-input square-root approximation, including its bit seed.
 *205EF9C only reaches this with length2>1e-5. Using the host sqrtf would
 * silently change the source normalization and therefore displacement. */
static inline float dire_common_motion_length(float value) {
    uint32_t bits;float estimate;
    memcpy(&bits,&value,4);bits=(bits>>1)+0x1fbb4eafu;
    memcpy(&estimate,&bits,4);
    float quotient=value/estimate;
    estimate=estimate+quotient;
    quotient=value/estimate;
    return fmaf(estimate,0.25f,quotient);
}
/*205EF9C /205B3B8. Retain original float32 product/FMA order and
 * branch polarity, including unordered comparisons. */
static inline void dire_common_motion_project(const float previous[3],
        const float normal[3],float factor,float position[4]) {
    float d[3];
    for(unsigned i=0;i<3;i++)d[i]=position[i]-previous[i];
    float length2=fmaf(d[2],d[2],fmaf(d[0],d[0],d[1]*d[1]));
    if(length2>0.000009999999747378752f) {
        float length=dire_common_motion_length(length2),v[3];
        if(!(length<0.00000011920928955078125f)) {
            float inverse=1.f/length;
            for(unsigned i=0;i<3;i++)v[i]=d[i]*inverse;
        } else for(unsigned i=0;i<3;i++)v[i]=d[i];
        float dot=fmaf(v[2],normal[2],fmaf(v[0],normal[0],v[1]*normal[1]));
        if(dot<0.f) {
            float amount=fmaf(dot,factor,1.f);
            for(unsigned i=0;i<3;i++)position[i]=fmaf(d[i],amount,previous[i]);
        }
    }
    position[3]=0;
}
static inline bool dire_common_motion_step(DireCommonMotion *s,
        const float previous[3],const float normal[3],unsigned mode,float floor,
        float position[4]) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(mode==0) {
        if(s->previous_mode!=1)dire_common_motion_project(previous,normal,0.30000001192092896f,position);
    } else if(mode==2) {
        /* em075 metadata78=0, followed by original1004D8E0=10.
         * bge is !LT: unordered skips205EF9C too. */
        float limit=(floor+0.f)+10.f;
        if(previous[1]<limit)dire_common_motion_project(previous,normal,0.6000000238418579f,position);
    }
    for(unsigned i=0;i<3;i++)s->displacement[i]=position[i]-previous[i];
    s->displacement[3]=0;
    return true;
}
#endif
