/* JP v96 25AD95C mode2 ->25AD430 ->25AD82C.
 * em069 metadata1021269C+78 is360. The engine supplies the sampled floor;
 * a water monster keeps this scaled clearance instead of ignoring the floor. */
#ifndef WATER_ABYSSAL_WATER_BOUNDS_H
#define WATER_ABYSSAL_WATER_BOUNDS_H
#include <math.h>
static inline float ab_source_water_floor(float y,float ground,unsigned hit,float scale) {
    float minimum=hit==1?fmaf(360.f,scale,ground):ground;
    return y<=minimum?minimum:y;
}
#endif
