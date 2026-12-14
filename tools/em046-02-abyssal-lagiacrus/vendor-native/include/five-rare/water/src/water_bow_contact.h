/* JP96 HDS025 ->212F098 ->27F7278. Only ordinary arrow types0..14
 * have a row in this resource. Arc parents/children use separate producers.
 * Engine allocation, ownership and serial remain the native object's job. */
#ifndef WATER_BOW_CONTACT_H
#define WATER_BOW_CONTACT_H
#include "water_bow_damage.h"
#include "../build/weapon-bow/projectiles/water_bow_projectile_data.h"
#include "../build/weapon-bow/projectiles/water_bow_collision_data.h"

static inline uint16_t water_bow_contact_be16(const unsigned char *p) {
    return (uint16_t)((unsigned)p[0]*256+p[1]);
}
static inline WaterBowDamageContact water_bow_contact_decode(const unsigned char row[32]) {
    unsigned ko=row[24];
    return (WaterBowDamageContact){
        .power=(int16_t)water_bow_contact_be16(row+4),.element=row[20],
        .element_flags=(uint32_t)row[16]<<24 | (uint32_t)row[17]<<16 |
                       (uint32_t)row[18]<<8 | row[19],
        .kind=row[22],.status=ko<128?ko:0,
        .attack_flags=water_bow_contact_be16(row+12),.exhaust=row[30]
    };
}
static inline bool water_bow_contact_ordinary(unsigned type,const WaterBowDamageInput *in,
        WaterBowDamageContact *contact) {
    if(type>=15 || in->charge>=4 || in->shot_index>=15 || in->special_mode)return false;
    unsigned row=(unsigned)water_bow_arrow_params[type].row;
    *contact=water_bow_contact_decode(water_bow_source_rows[row]);
    water_bow_damage(contact,in);return true;
}
#endif
