/* JP96 underwater Arc Shot: parent27F9C30; child27FBF64/27FBFEC.
 * Contact/terrain engines and native object ownership are adapter endpoints.
 * Arc children keep their own clock, hit count and update-count cooldown. */
#ifndef WATER_BOW_ARC_RULES_H
#define WATER_BOW_ARC_RULES_H
#include "water_bow_flight.h"
#include "../build/weapon-bow/projectiles/water_bow_arc_data.h"

typedef struct {
    float anchor[3],position[3],previous_position[3];
    float elapsed,previous_elapsed;
    uint16_t pitch,yaw;
    uint8_t selector,phase,hits,cooldown;
} WaterBowArcChild;
typedef struct {bool disable_contact,rearm_contact;} WaterBowArcEvents;
static inline bool water_bow_arc_water(bool water_area,float y) {
    /*27AE584 combines scene predicate21928D0 and shell Y strictly below0.
     * The adapter supplies the pinned map's area classification separately. */
    return water_area && y<0.f;
}
static inline void water_bow_arc_direction(const float delta[3],uint16_t *pitch,uint16_t *yaw) {
    float horizontal=water_bow_source_sqrt(fmaf(delta[0],delta[0],delta[2]*delta[2]));
    float a=atan2f(delta[0],delta[2])*65536.f;
    *yaw=(uint16_t)(int32_t)(a/6.2831854820251465f+.5f);
    a=atan2f(-delta[1],horizontal)*65536.f;
    *pitch=(uint16_t)(int32_t)(a/6.2831854820251465f+.5f);
}

static inline void water_bow_arc_parent_move(WaterBowFlight *f,float engine_tick) {
    memcpy(f->previous_position,f->position,12);
    const WaterBowArrowParam *p=&water_bow_arrow_params[f->type];
    float z2=f->velocity[2]*f->velocity[2];
    float horizontal=water_bow_source_sqrt(fmaf(f->velocity[0],f->velocity[0],z2));
    float noise[3]={0,(p->p14+water_bow_charge_params[f->level][4])*horizontal,0};
    water_bow_rotate(noise,f->pitch,f->yaw);
    for(unsigned i=0;i<3;i++)f->velocity[i]+=noise[i];
    water_bow_integrate(f,engine_tick,f->elapsed>=(float)p->p1c);
}
static inline bool water_bow_arc_parent_clock(WaterBowFlight *f,float engine_tick) {
    f->previous_elapsed=f->elapsed;f->elapsed+=engine_tick*.5f;
    if(f->elapsed>43.f){f->phase=2;return false;}
    return true;
}
static inline void water_bow_arc_child_start(WaterBowArcChild *c,unsigned selector,
        const float anchor[3],uint16_t pitch,uint16_t yaw) {
    *c=(WaterBowArcChild){.selector=(uint8_t)selector,.phase=1,.pitch=pitch,.yaw=yaw};
    memcpy(c->anchor,anchor,12);memcpy(c->position,anchor,12);memcpy(c->previous_position,anchor,12);
    if(selector==7)return;
    float first[3],last[3];
    memcpy(first,water_bow_arc_offsets[selector][0],12);
    memcpy(last,water_bow_arc_offsets[selector][1],12);
    water_bow_rotate(first,pitch,yaw);water_bow_rotate(last,pitch,yaw);
    for(unsigned i=0;i<3;i++) {
        c->position[i]+=first[i];c->previous_position[i]+=last[i];
    }
}
static inline WaterBowArcEvents water_bow_arc_child_step(WaterBowArcChild *c,
        float engine_tick,uint8_t contact_grade) {
    WaterBowArcEvents e={0};
    unsigned limit=water_bow_arc_timers[c->selector][1];
    if(contact_grade!=255 && limit>1) {
        if(++c->hits>=limit){c->phase=2;return e;}
        e.disable_contact=true;c->cooldown=4;
    }
    c->previous_elapsed=c->elapsed;c->elapsed+=engine_tick*.5f;
    if(c->elapsed>(float)water_bow_arc_timers[c->selector][0])c->phase=2;
    /* Original cooldown counts owner updates, independently of tick. Its
     * first decrement happens in the same update as the contact. */
    if(c->cooldown && --c->cooldown==0)e.rearm_contact=true;
    return e;
}
static inline unsigned water_bow_arc_child_next(unsigned selector) {
    return selector>=11 && selector<=14?selector+1:0;
}
#endif
