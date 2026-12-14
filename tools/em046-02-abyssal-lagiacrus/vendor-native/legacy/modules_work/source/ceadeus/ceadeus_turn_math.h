/* Reused from water-combat/src/water_abyssal_turn.h; see build provenance.
 * Names/include changed; yaw retains the full source word. GU clocks are
 * wired by ceadeus_gu.c. */
/* JP v96 25BE740: preserve the original crossing/overshoot rule exactly.
 * Source and GU clock equivalence is an integration gate; the caller supplies
 * its source-step clock explicitly. This function owns no animation clock. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#define CE_SOURCE_TIME_FACTOR 0.5f
/* 25BBE48 /25BC05C /25BC454. GU77478 omits actual playback rate;
 * GU77568 uses a future interval and current cursor instead of 3U's
 * completed interval and previous cursor. */
static inline uint16_t ce_source_turn_base(float begin,float end,unsigned angle,float rate) {
    return (uint16_t)(uint32_t)ceilf((float)angle/((end-begin)/(rate+rate)));
}
static inline float ce_source_turn_fraction(float begin,float end,float previous,float current,
                                            float animation_end,float loop_start) {
    float elapsed=current>=previous?current-previous:
        (animation_end-previous)+(current-loop_start);
    /* 25B9420 first asks2278B5C mode8 with end+elapsed. Even across
     * a retained previous cursor, current before begin rejects the window. */
    if(current<begin || current>end+elapsed)return 0;
    if(elapsed==0)return 0;
    /* 25B9420's first/last partial intervals, including the previous cursor
     * retained across a motion install. Preserve its operation order. */
    float relative=previous-begin;
    float fraction=relative<0?1+relative/elapsed:
        1-((previous+(elapsed+elapsed))-(end+elapsed))/elapsed;
    return fmaxf(0,fminf(fraction,1));
}
static inline uint16_t ce_source_turn_speed(unsigned base,int16_t delta,unsigned flags,
                                    float end,float previous,float rate,float fraction) {
    unsigned speed=(uint16_t)(uint32_t)((float)base*fraction);
    if(flags&1) {
        float remaining=(flags&2)?(float)(uint16_t)delta:
            (flags&4)?(float)(65536-(uint16_t)delta):fabsf((float)delta);
        unsigned limit=(uint16_t)(uint32_t)(end>previous?
            ceilf(remaining/((end-previous)/(rate+rate))):remaining);
        if(limit<speed)speed=limit;
    }
    return (uint16_t)speed;
}
static inline uint32_t ce_source_turn_yaw(uint32_t yaw,uint32_t target,unsigned flags,
                                  unsigned speed,float clock) {
    int16_t delta=(int16_t)(target-yaw);
    unsigned step=(uint32_t)((float)speed*(clock*CE_SOURCE_TIME_FACTOR));
    if((unsigned)abs((int)delta)<step)return target;
    return (uint32_t)(yaw+((flags&2)?(int)step:
        (flags&4) || delta<0?-(int)step:(int)step));
}
static float ce_source_height(float y,float target,float speed,float clock) {
    float delta=target-y;
    if(fabsf(delta)<speed)return target;
    float scale=clock*CE_SOURCE_TIME_FACTOR;
    /* PPC fnmsubs negates the fused result; retain its signed-zero behavior. */
    float next=delta<0?-fmaf(speed,scale,-y):fmaf(speed,scale,y);
    float remaining=target-next;
    if((delta<0 && remaining>=0) || (delta>=0 && remaining<0)) {
        if(fabsf(remaining)>=speed)return target;
    }
    return next;
}
