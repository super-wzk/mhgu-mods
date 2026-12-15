#ifndef DAHREN_FACILITY_REFERENCE_H
#define DAHREN_FACILITY_REFERENCE_H
/* MH4U v1.1 em046, ordinary map 6 quests only. No SDK writes.
 * These are SOURCE raw bytes, not GU event ids or shell classes.
 * Preserve the full native hit, including the winner's owner and point.
 * No routine below accepts a motion, spends ammo or changes ship HP. */
#include <stdbool.h>
#include <stdint.h>

enum {
    DAHREN_4U_BOLT=1, DAHREN_4U_CANNON=2, DAHREN_4U_BIND=14,
    DAHREN_4U_DRAGON=32, DAHREN_4U_GONG=33,
    DAHREN_4U_BIND_BIT=0x400, DAHREN_4U_DRAGON_BIT=0x40000,
    DAHREN_4U_GONG_BIT=0x80000
};
/* 684BB4 and BEB950. Equal priority replaces the old record. */
static inline unsigned dahren_4u_hit_priority(unsigned raw) {
    static const uint8_t p[69]={
        0,1,1,1,1,1,1,1,7,6,8,1,1,1,3,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        5,4,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,2,1,1,1,1,1,1,1,1,1,2,1,
        3,1,3,1,1
    };
    return raw < 69u ? p[raw] : 0;
}
/* 8332D8 at slot 48. Pass the result of 93906C(mode 2,558,0),
 * not the previous animation frame or a crossing test. */
static inline uint32_t dahren_4u_response_mask(unsigned area, unsigned cat,
        unsigned id, unsigned motion, bool mode2_below558) {
    if (cat==7 && id==6) {
        bool clip=motion==0x205 || (motion>=0x211 && motion<=0x215);
        return clip && mode2_below558 ? DAHREN_4U_DRAGON_BIT : 0u;
    }
    return area==1 ? 0x80402u : 0xC0402u;
}
/* 82CFD4 and 82D974. Phase 1 of the action handler (W+144), not area.
 * Test at action update; on true write 2. Decrement separately at 9171B0. */
static inline bool dahren_4u_gong_refresh(unsigned cat,unsigned id,unsigned phase,
        unsigned motion,float mode3_frame) {
    if (cat!=7 || phase!=1) return false;
    if (id==7 || id==27)
        return motion==0x216 && mode3_frame>=100.f && mode3_frame<=340.f;
    return (id==9 || id==13) && mode3_frame>=400.f && mode3_frame<=630.f;
}
/* Only at 9213CC after common gates. 0 means continue via 9215A8,
 * including the further tests there. Never discard accumulated damage. */
static inline unsigned dahren_4u_facility_event(unsigned raw,uint32_t mask,
        unsigned cat,unsigned id) {
    bool react=cat==10;
    if (react && id==105) return 0;
    if (raw==DAHREN_4U_DRAGON && (mask&DAHREN_4U_DRAGON_BIT))
        return react && (id==136 || id==137) ? 0 : 23;
    if (raw==DAHREN_4U_GONG && (mask&DAHREN_4U_GONG_BIT))
        return react && id>=138 && id<=141 ? 0 : 24;
    if ((raw==DAHREN_4U_BIND || raw==64 || raw==66) && (mask&DAHREN_4U_BIND_BIT))
        return react && ((id>=106 && id<=109) || (id>=200 && id<=203) || id==228) ? 0 : 18;
    return 0;
}
/* Only poses used by em046 (0 and 4). Return is a proposed class 10 id.
 * Event 28 comes from the general part-damage path, not the function above. */
static inline unsigned dahren_4u_reaction_id(unsigned event,unsigned pose,unsigned timer7a3d) {
    if (event==28) return pose==4 ? 176 : 175;
    if (pose!=0 && pose!=4) return 0;
    switch (event) {
        case 18: return pose==4 ? 107 : 106;
        case 23: return pose==4 ? 137 : 136;
        case 24: return (pose==4 ? 140u : 138u) + (timer7a3d!=0);
        default: return 0;
    }
}
#endif
