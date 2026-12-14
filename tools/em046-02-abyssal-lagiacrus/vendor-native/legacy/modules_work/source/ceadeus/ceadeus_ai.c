#include "ceadeus_ai.h"
#include "ceadeus_ai_data.h"
#include "ceadeus_goldbeard_data.h"
#include <math.h>
#include <string.h>

CE_API uint32_t ceadeus_source_point(uint32_t area,uint32_t point,float *out) {
    if(area>=4 || point>=ce_source_point_counts[area])return 0;
    memcpy(out,ce_source_points[area][point],3*sizeof(float));out[3]=0;
    return 1;
}

CE_API uint32_t ceadeus_source_point_species(uint32_t species,uint32_t area,uint32_t point,float *out) {
    if(species==70u && area==3u && point<CE_GB_AREA3_POINT_COUNT) {
        memcpy(out,ce_gb_area3_points[point],3*sizeof(float));out[3]=0;
        return 1;
    }
    return ceadeus_source_point(area,point,out);
}

CE_API uint32_t ceadeus_distance_band(const float *own,const float *target) {
    /* Original205D588: Y squared, fused X and then fused Z, scalar sqrt.
     * Original25C02D4 selects the first case whose threshold >= distance. */
    float x=target[0]-own[0],y=target[1]-own[1],z=target[2]-own[2];
    float distance=sqrtf(fmaf(z,z,fmaf(x,x,y*y)));
    for(uint32_t i=0;i<4;i++)if(distance<=ce_source_distance[i])return i;
    return 4;
}
