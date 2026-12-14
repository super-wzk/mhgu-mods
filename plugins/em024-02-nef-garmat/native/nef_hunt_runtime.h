/* Dedicated RNG stream so extra macro choices cannot perturb projectiles. */
static unsigned nef_roll(uint16_t serial){
    uint32_t saved[4];
    memcpy(saved,g_move05.rng,sizeof(saved));
    if (!g_nef.hunt_seeded) {
        move05_seed(serial);
        g_nef.hunt_seeded=true;
    } else memcpy(g_move05.rng,g_nef.hunt_rng,sizeof(saved));
    unsigned r=(uint16_t)move05_random()%100u; /* em_cmd_checkCommand 20DA624 */
    memcpy(g_nef.hunt_rng,g_move05.rng,sizeof(saved));
    memcpy(g_move05.rng,saved,sizeof(saved));
    return r;
}

static void nef_hunt_accept(uint8_t macro) {
    g_act.hunt_macro=macro;
    if(g_act.source_basic){
        unsigned e=basic_entry()->entry;
        if(e==2 || e==15 || e==18 || e==25 || e==51)g_nef.breath_cd=900.f;
        if(e==35)g_nef.flight_cd=1500.f;
    }
    if(g_act.source_move07 || g_act.source_a05)g_nef.burst_cd=3600.f;
}

static NefCustomKind nef_kind_from_entry(unsigned entry,bool raised){
    if(entry==45)return NEF_CUST_CRYSTAL_BURST;
    if(entry==46)return NEF_CUST_CRYSTAL_LUNGE;
    if(entry==64)return NEF_CUST_SOURCE_A05;
    switch (entry) {
    case 37: return NEF_CUST_SOURCE_TAIL08;
    case 59: g_a07_raised_selection=raised; return NEF_CUST_PREVIEW_224;
    case 38: return NEF_CUST_ARC_CHARGE_R;
    case 39: return NEF_CUST_ARC_CHARGE_L;
    case 40: return NEF_CUST_BACKHOP_RUINS;
    case 41: return NEF_CUST_CRYSTAL_BEAM;
    case 42: case 52:
        g_move15_selection=(entry==52?1u:0u)+(raised?4u:0u);
        return NEF_CUST_RUINS_ERUPT;
    case 43: g_a14_raised_selection=raised; return NEF_CUST_SOURCE_A14;
    case 54: case 55:
        g_a03_selection=(entry==54?0u:2u)+raised;
        return NEF_CUST_SOURCE_A03;
    case 44: case 63:
        g_a15_selection=(entry==44?0u:2u)+raised;
        return NEF_CUST_AERIAL_DIVE;
    default:
        for (unsigned j=0;j<BASIC_SELECTIONS/2u;j++) {
            if (kBasicEntries[j].entry==entry) {
                g_basic_selection=2u*j+raised;
                return NEF_CUST_SOURCE_BASIC;
            }
        }
        return NEF_CUST_NONE;
    }
}

#include "nef_command_runtime.h"

/* em_cmd00 g0[1]. 6F:08 returns 1 on first anger, 2 after the
 * first raise. 6F:07 is current raise. 6F:0A gates breath macros. */
static NefCustomKind nef_hunt_select(uint32_t rec,uint16_t serial,uint8_t *chosen,bool air,bool allow_special) {
    float dx=readf32(rec+0x1d0u)-readf32(rec+0x40u);
    float dy=readf32(rec+0x1d4u)-readf32(rec+0x44u);
    float dz=readf32(rec+0x1d8u)-readf32(rec+0x48u);
    float dist=sqrtf(dx*dx+dy*dy+dz*dz);
    unsigned band=0;
    while (band<4 && dist>kHuntDist[band]) band++;
    uint16_t yaw=nef_hunt_yaw(rec);
    bool raised=g_nef.move05_raised;
    bool anger=read8(rec+0x518u)==1u;
    bool needs_crystal=!raised && g_nef.hunt_raised_once && g_nef.crystal.state==CR_NONE;
    if (allow_special) {
        if (!raised && !g_nef.hunt_raised_once && anger) {
            *chosen=53;
            if(host_log)host_log("[NefHunt] XR 6F:08=1 macro=53 entry=46 -> 67 -> 49\n");
            return air?NEF_CUST_ROUTE:NEF_CUST_CRYSTAL_LUNGE;
        }
        /* XR 6F:08 -> macro 51 -> 6F:04. Only an accepted raise resets durability. */
        if(needs_crystal && g_nef.breath_cd<=0.f && nef_roll(serial)<20u){
            *chosen=52;
            return air?NEF_CUST_ROUTE:NEF_CUST_CRYSTAL_LUNGE;
        }
        /* XR em_cmd00.emc @69: Nando==3 (high/G-rank tier) routes 50% burst
         * opportunity to macro 72 (0x48 -> Cat7:64 A05 rising ruins pillars). */
        if (raised && band>=3 && g_nef.burst_cd<=0.f && nef_roll(serial)<50u) {
            *chosen=72;
            return NEF_CUST_ROUTE;
        }
    }
    band+=air?(anger?20u:5u):anger?15u:raised?10u:0u;
    unsigned roll=nef_roll(serial),i=0;
    while(kHuntRoll[band][i].edge && roll>=kHuntRoll[band][i].edge)i++;
    unsigned macro=kHuntRoll[band][i].macro;
    *chosen=(uint8_t)macro;
    unsigned entry=nef_ground_entry(macro,yaw);
    if (air) {
        switch (macro) {
        case 17: entry=(g_nef.breath_cd>0.f || needs_crystal)?44:15;break;
        case 46: entry=44;break;
        case 18: entry=12;break;
        case 19: case 33: entry=11;break;
        case 25: entry=yaw<=0x8000u?13u:14u;break;
        default: return NEF_CUST_NONE;
        }
    } else {
        if((macro==1 || macro==13) && g_nef.flight_cd>0.f)return NEF_CUST_NONE;
        if(macro==2 || macro==12 || macro==13 || macro==49 || (macro>=57 && macro<=59) ||
           (macro>=61 && macro<=65)){
            if(g_nef.breath_cd>0.f || needs_crystal)return NEF_CUST_NONE;
        }
    }
    if(host_log) host_log("[NefHunt] serial=%u range=%u yaw=%04x roll=%u macro=%u entry=%u raised=%u\n",
                         serial,band,yaw,roll,macro,entry,raised);
    if(macro<73 && kNefRoute[macro][0] &&
       !((macro==42 || macro==67 || macro==68) && entry==255) &&
       !(macro==17 && entry==44))return NEF_CUST_ROUTE;
    return nef_kind_from_entry(entry,raised);
}

/* Enter only from an accepted airborne idle handoff, never from an
 * interrupted action. Keep the current GU action serial across the chain. */
static void nef_hunt_air_continue(Cpu *c,uint32_t actor) {
    uint32_t rec=read32(actor+0x1428u);
    uint8_t macro=0;
    NefCustomKind next=nef_hunt_select(rec,g_act.serial,&macro,true,true);
    uint32_t epoch=g_nef.motion_epoch;
    if(next==NEF_CUST_ROUTE){
        nef_route_start(c,actor,macro,g_act.serial,g_act.cat,g_act.act,false,true);return;
    }
    if (next!=NEF_CUST_NONE)
        start_nef_custom_action(c,actor,rec,next,g_act.serial,g_act.cat,g_act.act);
    if (epoch!=g_nef.motion_epoch && g_act.active && nef_accepted_kind(next)) {
        nef_hunt_accept(macro);
        return;
    }
    end_nef_custom_action(c,actor);
}
