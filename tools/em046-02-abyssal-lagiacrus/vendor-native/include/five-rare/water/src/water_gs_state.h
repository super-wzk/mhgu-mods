/* First weapon's development integration. No land action-table replacement. */
#ifndef WATER_GS_STATE_H
#define WATER_GS_STATE_H
#include "water_weapon_input.h"
#include "water_weapon_chain.h"
#include "water_gs_charge.h"
#include "water_weapon_evade.h"
typedef enum {GS_OFF,GS_DRAW,GS_IDLE,GS_CHAIN,GS_CHARGE_START,GS_CHARGE,
              GS_RELEASE,GS_SHEATHE,GS_SHEATHE_END,GS_EVADE,GS_EVADE_RECOVERY,GS_RECOIL,
              GS_GUARD_START,GS_GUARD,GS_GUARD_END,GS_SPECIAL,GS_SIDE_START,GS_SIDE,
              GS_STRONG_CHARGE,GS_STRONG_RELEASE,GS_GUARD_IMPACT,GS_MOVING_DRAW,
              GS_MOVING_DRAW_RELEASE,GS_GUARD_KICK_START} WaterGsMode;
typedef struct {
    WaterGsMode mode;
    unsigned bank,clip,logical,request,starts,attacks,returns,interrupts;
    unsigned evade_starts,evade_finishes,recoils;
    uint16_t contact_serial;
    unsigned contact_slot,row_template,guard_starts,guard_returns,strong_starts;
    bool guard_owned,native_guard_reaction;
    unsigned guard_native_motion,guard_slot,guard_impacts,guard_recoveries;
    float guard_elapsed;
    uint32_t charge_fx_unit,charge_fx_handle;
    unsigned charge_fx_peak,charge_fx_posts,charge_fx_stops,charge_fx_failures,charge_fx_continues;
    bool charge_fx_started,charge_fx_disabled;
    bool drawn,row_override,contact_owned,rate_owned;
    float previous,rate_before;
    WaterAttackChord chord;
    WaterWeaponChain chain;
    const WaterWeaponRecipe *recipe;
    WaterGsCharge charge;
    WaterGsChargeLevels charge_levels;
} WaterGsRuntime;
static WaterGsRuntime gs;
static uint32_t gs_resource;
static uint32_t gs_validated_resource;
static void water_gs_prewarm(void);
static bool water_gs_tick(float tick);
static void water_gs_cancel(void);
static bool water_gs_active(void){return gs.mode!=GS_OFF;}
#endif
