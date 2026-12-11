#ifndef LUCENT_BATTLE_ATTACK_H
#define LUCENT_BATTLE_ATTACK_H
#include <stdint.h>
/* Observed original attack state, NOT proof of GU damage/status semantics.
 * Positions are GU-local. The source object/generation pair is opaque. */
typedef struct LucentBattleAttack {
    uint32_t object,generation,tick,area,mode,active,contact,mask;
    float current[3],previous[3],radius,power,amount,window_start,window_end;
} LucentBattleAttack;
#endif
