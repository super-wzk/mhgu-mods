/* Generated from MH4U 1.1. Pure reference, no runtime ownership or memory offsets. */
#ifndef DAHREN_ROCK_REFERENCE_H
#define DAHREN_ROCK_REFERENCE_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { float x,y,z; uint8_t facility; } DahrenRockPoint;
static const DahrenRockPoint dahren_rock_a[6] = {
    {280.0f, 250.0f, -124.0f, 1u},
    {90.0f, 250.0f, 512.0f, 2u},
    {-280.0f, 250.0f, -137.0f, 3u},
    {-90.0f, 250.0f, 512.0f, 4u},
    {180.0f, 250.0f, 800.0f, 255u},
    {-10.0f, 550.0f, -1430.0f, 6u}
};
/* B == C[0..1]. High 26's internal table D equals C but is not selected here. */
static const DahrenRockPoint dahren_rock_c[4] = {
    {9675.0f, 243.0f, -124.0f, 3u},
    {9890.0f, 243.0f, 512.0f, 4u},
    {10275.0f, 243.0f, -124.0f, 1u},
    {9950.0f, 499.0f, -1413.0f, 6u}
};
static inline unsigned dahren_rock_dispatch7(unsigned requested, int rank) {
    if (rank>=5 && requested==26) return 29;
    if (rank>=5 && requested==28) return 31;
    return requested;
}
/* Source class 7 AFTER dispatch. 31 takes a live W+218 snapshot, never a fixed row. */
static inline const DahrenRockPoint *dahren_rock_fixed(unsigned action,int rank,
        uint16_t seed,float monster_x,bool special) {
    if (action==25 || action==30) {
        unsigned i=special ? 4u : action==30 ? 5u : (seed&1u)+(monster_x<0.f?2u:0u);
        return &dahren_rock_a[i];
    }
    if ((action==26 && rank<5) || action==29)
        return &dahren_rock_c[seed & (rank>=5?3u:1u)];
    return 0;
}
static inline unsigned dahren_rock_q9(bool vent2_broken,bool current,unsigned phase) {
    return vent2_broken?1u:!current?2u:phase==0?0u:3u;
}
/* Use original source state, including the state-8 hold. Not a GU state number. */
static inline bool dahren_rock_clear_grounded(unsigned ship_state) {
    return (ship_state>=3 && ship_state<=8) || ship_state==10;
}
/* Only on the transition to landed, with an active owner. */
static inline bool dahren_rock_land_ship_gate(int rank,unsigned area,uint8_t progress) {
    return rank==5 && area==1 && progress>=80 && progress<=89;
}
/* OR the individual masks of still blocking instances. 255 never locks from a rock. */
static inline unsigned dahren_rock_lock(unsigned source_id) {
    switch(source_id) {
    case 1: return 0x04u;
    case 2: return 0x30u;
    case 3: return 0x02u;
    case 4: return 0x28u;
    case 6: return 0x80u;
    default: return 0;
    }
}
/* Mirror the 4U +14 projection. Pass combined +1C, including ship contribution.
   Do not copy this bitmap into GU, or override native availability and cooldown. */
static inline unsigned dahren_rock_project(unsigned prev,unsigned blocked,bool special) {
    unsigned out=prev & ~(special?0x34u:0x7eu);
    if (!(blocked&0x10u)) out|=0x04u;
    if (!(blocked&0x08u)) out|=0x10u;
    if (!(blocked&0x20u)) out|=0x20u;
    if (!special) {
        if (!(blocked&0x44u)) out|=0x02u;
        if (!(blocked&0x42u)) out|=0x08u;
        if (!(blocked&0x80u)) out|=0x40u;
    }
    return out;
}
#endif
