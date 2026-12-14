/* JP v96 common B producer28699D8 and GS successor row order.
 * Angle is the normalized stick angle (4000 forward), not a world heading.
 * GU's existing native stick predicate supplies the active/dead-zone state.
 * No device polling, new timer, or land action interception here. */
#ifndef WATER_WEAPON_EVADE_H
#define WATER_WEAPON_EVADE_H
#include <stdint.h>
#include <stdbool.h>
static inline unsigned water_gs_evade_choice(bool successor,bool moving,uint16_t angle) {
    if(!successor || !moving)return 27;
    /* Source tokens68/69 precede64/65. Inclusive sector boundaries are
     * important: diagonals at238E/5C72/A38E/DC72 choose the side step. */
    if(angle>=0xdc72 || angle<=0x238e)return 25;
    if(angle>=0x5c72 && angle<=0xa38e)return 26;
    return angle<0x5c72?100:101;
}
#endif
