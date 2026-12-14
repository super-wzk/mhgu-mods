/* GU ammunition/effective equipment -> source underwater action parameters.
 * Native consumers:129FFC,118ED20..90,11964D4..5F8,E173C,E1130.
 * No GU action/style wrapper is queried and no 3U ammo catalogue is consulted.
 */
#ifndef WATER_LBG_NATIVE_PERFORMANCE_H
#define WATER_LBG_NATIVE_PERFORMANCE_H
#include "water_lbg_phase.h"
#include "water_lbg_native_combat.h"
typedef struct {
    WaterLbgMotionParameters motion;
    unsigned source_recoil_class;
} WaterLbgNativePerformance;
static inline bool water_lbg_native_performance(uint32_t actor,
    const WaterLbgNativeCombat *ammo,WaterLbgNativePerformance *out) {
    if(ammo->config==74)return false;
    uint32_t equipment=read32(actor+0x13c4),table=read32(actor+(water_hbg_type(actor)?0x333c:0x334c)),entry=0;
    uint32_t recoil=0,reload=0,record=0,recovery=0;
    unsigned recoil_requirement=0,reload_requirement=0;
    if(!equipment)return false;
    if(table && ammo->config<read32(table+0x64)) {
        if(!invoke(0x129ffc,table,ammo->config,0,0,&entry) || !entry)return false;
        /* rBowgunParam's eight-byte rows are not equipped twelve-byte ammo
         * records. Use the real getter, not config*12 or the shell ID. */
        uint32_t pair=read32(entry+4);
        recoil_requirement=pair&0xffff;reload_requirement=pair>>16;
    }
    if(!invoke(0xe173c,equipment+4,0x1d,0,0,&recoil) ||
       !invoke(0xe173c,equipment+4,0x1c,0,0,&reload))return false;
    int recoil_delta=(int16_t)recoil_requirement;
    if((uint16_t)recoil<12)recoil_delta-=9-(int32_t)recoil;
    recoil_delta=(int16_t)recoil_delta;
    if(recoil_delta<0)recoil_delta=0;
    int reload_delta=(int16_t)reload_requirement;
    if((uint16_t)reload<10)reload_delta+=3-(int32_t)reload;
    reload_delta=(int16_t)reload_delta;
    unsigned cls=recoil_delta<9?0:recoil_delta<11?1:2;
    unsigned reload_class=reload_delta<5?0:reload_delta<8?1:2;
    /* Native GU config33 and source ammo41 identify Wyvern S independently
     * in equipment-map.json. Only that shared charge family has the source
     * prefire owner; GU-only/internal ammunition is otherwise unrestricted. */
    unsigned source_class=ammo->config==33?(cls==0?3:cls==1?8:9):cls;
    if(ammo->rapid) {
        if(!invoke(0xe19b8,equipment+4,ammo->config,0,0,&record) || !record ||
           !invoke(0xe1130,record,0,0,0,&recovery))return false;
        /* GU recovery0 is not source class3 (Wyvern prefire). Executing
         * original51..54 with descriptor recovery0 gives identical phases;
         *2857A08 uses its existing default final-recoil branch. */
        source_class=recovery?recovery+3:4;
    }
    *out=(WaterLbgNativePerformance){.source_recoil_class=source_class,
        .motion={.shots=ammo->rapid?ammo->shots:1,.recovery=recovery,
            .reload_class=reload_class,.scale=ammo->rapid?(float)ammo->multiplier*.01f:1.f,
            .prefire_ticks=50}};
    return true;
}
#endif
