/* JP96 28B284C light-bowgun branch. The bow-only 1409/1410 remapping
 * does not belong here. Tilt is the source signed-byte E87 value. */
#ifndef WATER_LBG_OVERLAY_H
#define WATER_LBG_OVERLAY_H
#include <stdint.h>
typedef struct {
    unsigned logical;
    int start;
    float primary,secondary;
} WaterLbgOverlay;
static inline WaterLbgOverlay water_lbg_overlay_pose(int8_t tilt,
    unsigned first,unsigned second,float frame) {
    if(!tilt)return (WaterLbgOverlay){.primary=1};
    float weight=(float)(tilt<0?-(int)tilt:tilt)*.009999999776482582f;
    return (WaterLbgOverlay){.logical=tilt>0?first:second,
        .start=(int)(frame+2.f),.primary=1.f-weight,.secondary=weight};
}
#endif
