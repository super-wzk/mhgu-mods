/* Source25ADAA0 and the scale/angle outputs of25A5F90. Values belong to
 * the source common record, not similarly named Fatalis fields. */
#ifndef DIRE_ENGINE_COMMON_POSE_H
#define DIRE_ENGINE_COMMON_POSE_H
#include <stdbool.h>
#include <stdint.h>
#include <limits.h>

typedef bool (*DirePoseGlobal)(void *,bool *);
typedef struct {
    uint32_t angle[3]; /* record90/94/98, retain full32-bit arithmetic */
    float base_scale,scale_rate; /* recordA0/A4 */
    uint8_t mode,variant,flag_880,flag_881,flag_882; /* EC/ED/880/881/882 */
    bool ready;
    void *context;
    DirePoseGlobal global; /*211120C, evaluated only on its original branch */
} DireCommonPoseSource;

static inline uint32_t dire_common_pose_integer(float value) {
    /* Same explicit PPC fctiwz rule as existing playback/action adapters. */
    int32_t result=INT32_MIN;
    if(value>=-2147483648.0f && value<2147483648.0f)result=(int32_t)value;
    return (uint32_t)result;
}
static inline uint32_t dire_common_pose_step_size(float dt) {
    float step=dt*0.5f;step=step*256.0f; /* two fmuls, no reassociation */
    /* PPC bge tests !LT, so unordered takes this branch too. */
    if(!(step<2147483648.0f))
        return dire_common_pose_integer(step-2147483648.0f)+0x80000000u;
    return dire_common_pose_integer(step);
}
static inline uint32_t dire_common_pose_relax(uint32_t angle,uint32_t step) {
    uint32_t low=angle&65535u;
    if(low<32768u)return low<step?0u:angle-step;
    return low>65536u-step?0u:angle+step;
}
static inline bool dire_common_pose_recover(DireCommonPoseSource *s,float dt) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->mode>=1 && s->mode<=4) {
        if(!s->flag_881)s->angle[0]=dire_common_pose_relax(s->angle[0],dire_common_pose_step_size(dt));
        /*882 does NOT prevent the preceding pitch update. */
        if(s->flag_882 || s->flag_880 || (s->mode==1 && s->variant==1))return true;
        s->angle[2]=dire_common_pose_relax(s->angle[2],dire_common_pose_step_size(dt));
        return true;
    }
    if(s->flag_882){s->flag_882=0;return true;}
    bool preserve;
    if(!s->global || !s->global(s->context,&preserve))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!preserve)s->angle[0]=s->angle[2]=0;
    return true;
}
#endif
