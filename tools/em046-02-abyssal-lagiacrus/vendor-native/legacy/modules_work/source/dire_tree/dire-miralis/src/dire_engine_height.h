/* Original25AD95C and all its height helpers. Scene query output is source
 * data: floor130, water134 and ceiling170/174 are distinct values. */
#ifndef DIRE_ENGINE_HEIGHT_H
#define DIRE_ENGINE_HEIGHT_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
typedef struct {float water_depth,floor_clearance,ceiling_clearance;} DireHeightParameters;
/* JPv96 em075 metadata10221EC4+74/+78/+7C. Never borrow em069's values. */
static const DireHeightParameters dire_source_height_parameters={10.f,0.f,0.f};
typedef struct {
    uint32_t floor_hit; /*12C; only EXACTLY1 enables scaled floor clearance */
    float floor,water,ceiling; /*130/134/174; retain cached floor on a miss */
    uint8_t ceiling_hit,flag_2c0,flag_2c3,flag_2c4,flag_2c6;
    bool ready;
} DireHeightSource;
static inline void dire_height_floor(float *y,const DireHeightSource *s,
        unsigned mode,float clearance,float scale) {
    float minimum=s->floor;
    if(s->floor_hit==1 && (mode==1 || mode==2))minimum=fmaf(clearance,scale,minimum);
    /* Original bgt / ble preserves unordered behavior, not C <=. */
    if(!(*y>minimum))*y=minimum;
}
static inline void dire_height_ceiling(float *y,float height,float clearance,float scale) {
    /* fnmsubs: negate AFTER fused subtraction, including signed zero. */
    float maximum=-fmaf(clearance,scale,-height);
    if(!(*y<maximum))*y=maximum;
}
static inline bool dire_engine_height_step(DireHeightSource *s,
        const DireHeightParameters *parameters,unsigned mode,unsigned variant,float scale,float *y) {
    if(!s->ready)return dmcap_false(__FILE__,__func__,__LINE__);
    if(s->flag_2c0)return true;
    if(!parameters)return dmcap_false(__FILE__,__func__,__LINE__);
    if(mode==0 || mode==3 || mode==4){*y=s->floor;return true;}
    if(mode==2) {
        if(s->flag_2c6)*y=s->floor;
        if(!s->flag_2c4) {
            s->flag_2c4=1; /*25AD734 called INSIDE25AD744, even with no clamp */
            dire_height_ceiling(y,s->water,parameters->water_depth,scale);
        }
        dire_height_floor(y,s,mode,parameters->floor_clearance,scale);return true;
    }
    if(mode==1) {
        if(variant==2) {
            if(s->ceiling_hit)*y=s->ceiling;
            dire_height_floor(y,s,mode,0.f,scale);return true;
        }
        if(!s->flag_2c3 && s->ceiling_hit)
            dire_height_ceiling(y,s->ceiling,parameters->ceiling_clearance,scale);
    }
    dire_height_floor(y,s,mode,0.f,scale);return true;
}
#endif
