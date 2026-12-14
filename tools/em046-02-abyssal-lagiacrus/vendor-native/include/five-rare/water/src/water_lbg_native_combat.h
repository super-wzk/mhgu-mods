/* GU owns ammunition and combat. JP96 owns the underwater motion stages.
 * No source-ammo-ID admission check belongs in this adapter. The selected
 * shell config, including internal/GU-only ammo, is the real GU actor value.
 * Included after WaterSwim's guest-call bridge. */
#ifndef WATER_LBG_NATIVE_COMBAT_H
#define WATER_LBG_NATIVE_COMBAT_H
#include "../build/weapon-lightbowgun/motion-development/water_lbg_gu_data.h"
#include "water_lbg_native_scope.h"
typedef struct {
    unsigned config,shell,selected,loaded,capacity;
    int carry;
    bool rapid;
    unsigned shots,multiplier;
} WaterLbgNativeCombat;

static inline bool water_lbg_native_read(uint32_t actor,WaterLbgNativeCombat *out) {
    uint32_t result=0,record=0,equipment=read32(actor+0x13c4);
    *out=(WaterLbgNativeCombat){.config=u32(actor+0x2b78),
        .selected=u8(actor+0x2b80),.loaded=u8(actor+0x2b82),
        .capacity=u8(actor+0x2b84),.shots=1,.multiplier=100};
    if(!invoke(0x2ffba0,actor,out->selected,0,0,&result))return false;
    out->carry=(int16_t)result;
    /* Config74 is GU's no-ammunition sentinel; no source table lookup. */
    if(out->config==74)return true;
    out->shell=water_lbg_gu_shell[out->config];
    if(!equipment || !invoke(0xe19b8,equipment+4,out->config,0,0,&record) || !record)return false;
    /* The record predicate is the equipment's rapid-fire property. The
     * actor wrapper119884C also admits a GU style4-only action; that action
     * is outside the 3U underwater controller.1193F38 likewise includes a
     * style4 count substitution. Read their ordinary equipment consumers. */
    /* Heavy bowgun uses down-shot equipment rows, never LBG rapid rows. */
    if(water_hbg_type(actor))return true;
    if(!invoke(0xe10f0,record,0,0,0,&result))return false;
    out->rapid=result!=0;
    if(out->rapid) {
        if(!invoke(0xe1120,record,0,0,0,&result))return false;
        out->shots=result;
        if(!invoke(0xe1128,record,0,0,0,&result))return false;
        out->multiplier=result;
    }
    return true;
}

static inline bool water_lbg_native_reload(uint32_t actor) {
    WaterLbgNativeCombat c;uint32_t result=0;
    if(!water_lbg_native_read(actor,&c))return false;
    if(c.config==74)return true;
    uint32_t fn=read32(read32(actor)+0x40c),args[]={actor,(uint32_t)c.carry,c.capacity,0};
    return fn && call(fn,args,4,NULL,0,&result);
}

static inline bool water_bowgun_native_submit(uint32_t actor,unsigned shell,float scale,bool first) {
    uint32_t result=0,args[]={actor,shell,0,first?1u:0u};float fp[]={scale};
    bool heavy=water_hbg_type(actor);
    if(heavy && (lbg.logical==1191 || lbg.logical==1194))args[2]=1;
    uint32_t previous=water_lbg_native_shot_actor;water_lbg_native_shot_actor=actor;
    /* GU type04 vtable174BDC4 owns117E6E4 cold registration,42/44 slots
     * and118772C's THREE-argument producer. LBG1193FFC has four arguments. */
    bool ok=call(MAIN+(heavy?0x118772c:0x1193ffc),args,heavy?3:4,fp,1,&result);
    water_lbg_native_shot_actor=previous;return ok;
}

static inline bool water_lbg_native_fire(uint32_t actor,unsigned config,float scale,
                                  bool first_in_round) {
    if(config==74)return false;
    uint32_t result=0;
    /* Native1193FFC owns request construction, damage/skill modifiers,
     * muzzle presentation and native shell manager submission. Native
     *1194458 owns the same real loaded/pouch/HUD/per-ammo state as land.
     * Only the round's first shot consumes; rapid children never consume. */
    bool submitted=water_bowgun_native_submit(actor,water_lbg_gu_shell[config],scale,first_in_round);
    if(!submitted)return false;
    /* HBG1180814..08B0 has the same native loaded/pouch debit as1194458.
     * Its extra virtual434 path is false on the real HBG vtable. */
    return !first_in_round || invoke(0x1194458,actor,UINT32_MAX,0,0,&result);
}
#endif
