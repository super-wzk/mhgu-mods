/* JP96 27FACEC request+14. These are source effect bits, not GU flags. */
#ifndef WATER_BOW_FLAGS_H
#define WATER_BOW_FLAGS_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    bool status_up1,status_up2,status_down,bombardier,critical_distance;
    bool temper,specialist,normal_up,pierce_up,spread_up,combined_shot_up;
    bool knockout,slugger,pyro,element_song,element_song_high;
    bool status_song,status_song_high;
} WaterBowFlagInput;
static inline uint32_t water_bow_flags(const WaterBowFlagInput *in,unsigned family) {
    uint32_t f=in->status_up1?1:in->status_up2?0x100:in->status_down?0x200:0;
    if(in->bombardier)f|=0x800;
    if(in->critical_distance)f|=0x400;
    if(in->temper)f|=2;
    if(in->specialist)f|=0x40;
    if(family==0 && (in->normal_up || in->combined_shot_up))f|=8;
    if(family==2 && (in->pierce_up || in->combined_shot_up))f|=16;
    if(family==1 && (in->spread_up || in->combined_shot_up))f|=32;
    if(in->knockout || in->slugger)f|=0x1000;
    if(in->pyro)f|=0x2000;
    if(in->element_song)f|=in->element_song_high?0x8000:0x4000;
    if(in->status_song)f|=in->status_song_high?0x20000:0x10000;
    return f;
}
#endif
