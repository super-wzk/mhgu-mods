/* JP96 2867698..28676DC and 215B670. Inputs are effective equipment
 * properties, after the host's equipment update; never weapon-table raw. */
#ifndef WATER_BOW_VALUES_H
#define WATER_BOW_VALUES_H
#include "water_bow_damage.h"
static inline float water_bow_raw_scalar(uint16_t raw) {
    return (float)(raw>=700?700:raw)/100.f;
}
/* GU11B7D10's actual dispatch: source power maps to GU PowerLv2 (1.5),
 * uncoated maps to12, beyond the last coating branch. GU11B73D8's byte11
 * is a different native query and must never receive this enum. */
static inline unsigned water_bow_native_coating(unsigned source) {
    static const uint8_t map[9]={12,1,5,6,7,4,10,8,9};
    return source<9?map[source]:~0u;
}
static inline void water_bow_natural(unsigned type,int strength,uint16_t random,
        uint32_t *flags,float *value) {
    static const uint32_t natural[6]={0,16,32,64,128,512};
    *flags=0;*value=0;
    if(strength<=0)return;
    if(type>=1 && type<=5)*flags=natural[type];
    else if(type==9 && random%3==0)*flags=0x20000;
    if(*flags)*value=(float)strength;
}
#endif
