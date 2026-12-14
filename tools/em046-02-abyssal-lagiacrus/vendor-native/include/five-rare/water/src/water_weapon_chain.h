/* Shared descriptor-driven source action phases. No input/animation clock,
 * physics, damage, or forced-state ownership is implemented here. The caller
 * supplies GU's real completion and performs the emitted native operations.
 * Only the proven basic two-stage GS recipe family is currently supported.
 */
#ifndef WATER_WEAPON_CHAIN_H
#define WATER_WEAPON_CHAIN_H
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t motion;
    int16_t blend,start,angle_delta;
} WaterWeaponSegment;
typedef struct {
    uint16_t source_request;
    WaterWeaponSegment first,main;
    int16_t attack_row;
    uint32_t source_command;
} WaterWeaponRecipe;
typedef struct {uint8_t phase;} WaterWeaponChain;
typedef enum {
    WATER_WEAPON_WAIT,
    WATER_WEAPON_SEGMENT,
    WATER_WEAPON_COMPLETE,
    WATER_WEAPON_INVALID
} WaterWeaponStepKind;
typedef struct {
    WaterWeaponStepKind kind;
    WaterWeaponSegment segment;
    bool enter_water_mode,install_command,submit_attack,source_busy_feedback;
    int16_t attack_row;
    uint32_t source_command;
} WaterWeaponStep;

static inline WaterWeaponStep water_weapon_step(WaterWeaponChain *chain,
    const WaterWeaponRecipe *recipe,bool motion_done) {
    WaterWeaponStep out={0};
    if(!chain || !recipe || chain->phase>2) {
        out.kind=WATER_WEAPON_INVALID;return out;
    }
    if(chain->phase==0) {
        out.kind=WATER_WEAPON_SEGMENT;out.enter_water_mode=true;
        if(recipe->first.motion!=UINT16_MAX) {
            chain->phase=1;out.segment=recipe->first;return out;
        }
    } else if(chain->phase==1) {
        if(!motion_done)return out;
        out.kind=WATER_WEAPON_SEGMENT;
    } else {
        if(motion_done)out.kind=WATER_WEAPON_COMPLETE;
        else out.source_busy_feedback=true;
        return out;
    }
    chain->phase=2;out.segment=recipe->main;
    out.install_command=true;out.source_command=recipe->source_command;
    out.attack_row=recipe->attack_row;out.submit_attack=recipe->attack_row!=0;
    return out;
}
#endif
