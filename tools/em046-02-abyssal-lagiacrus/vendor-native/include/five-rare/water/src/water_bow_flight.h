/* JP96 ordinary-arrow movement: 27F91A8, 27AEB6C/BD4 and27F9918.
 * Source elapsed time and engine tick are separate inputs.27ADDA8 produces
 * the elapsed delta as engine_tick*.5. Native collision/attribution is external.
 */
#ifndef WATER_BOW_FLIGHT_H
#define WATER_BOW_FLIGHT_H
#include <string.h>
#include "water_bow_projectile_rules.h"

typedef struct {
    float position[3],previous_position[3],velocity[3],acceleration[3];
    float elapsed,previous_elapsed,cooldown,previous_cooldown;
    uint32_t flags;
    uint16_t serial,pitch,yaw;
    uint8_t type,level,slot,phase,hits,band,expired_updates;
} WaterBowFlight;
typedef struct {bool disable_contact,rearm_contact,damage_band_changed;} WaterBowFlightEvents;

/* 27F9F8C dispatches contact before the ordinary clock. 27F9918 owns a
 * separate clock/move tail for piercing hits; its limit truncates to int.
 * Keep this decision separate from movement so the native terrain query can
 * run between integration and distance-band/contact updates. */
typedef enum {
    WATER_BOW_NO_MOVE, WATER_BOW_MOVE, WATER_BOW_FALL,
    WATER_BOW_HIT_PRESENT, WATER_BOW_DEFLECT_PRESENT
} WaterBowFlightStep;
typedef struct {WaterBowFlightStep step;bool disable_contact;} WaterBowSchedule;

/* The original positive square-root implementation3129D5C uses a bit seed
 * followed by two float32 Newton steps. Use it for the noise amplitude too. */
static inline float water_bow_source_sqrt(float value) {
    if(value==0.f)return 0.f;
    uint32_t bits;memcpy(&bits,&value,4);bits=(bits>>1)+0x1fbb4eafu;
    float guess;memcpy(&guess,&bits,4);
    float sum=guess+value/guess;
    return fmaf(sum,0.25f,value/sum);
}
static inline float water_bow_sine(float angle) {
    const float *c=water_bow_sine_constants;
    if(fabsf(angle)<=c[0])return angle;
    if(fabsf(angle)<c[1]) {
        float sq=angle*angle;
        return fmaf(sq,fmaf(fmaf(c[2],sq,c[3]),sq,c[4]),c[5])*angle;
    }
    float scaled=angle*c[6];
    if(scaled>c[8])return c[7];
    int quadrant=(int)(scaled+(scaled<c[7]?-c[9]:c[9]));
    float v=scaled-(float)quadrant,sq=v*v,out;
    if(quadrant&1)out=fmaf(sq,fmaf(fmaf(c[10],sq,c[11]),sq,c[12]),c[13]);
    else out=fmaf(sq,fmaf(fmaf(c[14],sq,c[15]),sq,c[16]),c[17])*v;
    return quadrant&2?-out:out;
}
static inline float water_bow_cosine(float angle) {
    const float *c=water_bow_cosine_constants;
    float v=fabsf(angle);
    if(v<=c[0])return c[9];
    if(v<c[2]) {
        float sq=v*v;
        return fmaf(sq,fmaf(fmaf(fmaf(c[3],sq,c[4]),sq,c[5]),sq,c[6]),c[1]);
    }
    v*=c[7];
    if(v>c[8])return c[9];
    int quadrant=(int)(v+c[10]);v-=(float)quadrant;
    float sq=v*v,out;
    if(quadrant&1)out=fmaf(sq,fmaf(fmaf(c[11],sq,c[12]),sq,c[13]),c[14])*v;
    else out=fmaf(sq,fmaf(fmaf(c[15],sq,c[16]),sq,c[17]),c[1]);
    return quadrant&2?-out:out;
}
static inline void water_bow_rotate(float v[3],uint16_t pitch,uint16_t yaw) {
    float x=(float)pitch*6.2831854820251465f*0.0000152587890625f;
    float y=(float)yaw*6.2831854820251465f*0.0000152587890625f;
    float sx=water_bow_sine(x),cx=water_bow_cosine(x);
    float sy=water_bow_sine(y),cy=water_bow_cosine(y);
    float vy=fmaf(cx,v[1],-(sx*v[2]));
    float vz=fmaf(sx,v[1],cx*v[2]);
    float vx=fmaf(cy,v[0],sy*vz);
    v[2]=fmaf(cy,vz,-(sy*v[0]));v[0]=vx;v[1]=vy;
}
static inline void water_bow_integrate_step(WaterBowFlight *f,float dt,bool acceleration) {
    for(unsigned i=0;i<3;i++) {
        f->position[i]=fmaf(f->velocity[i],dt,f->position[i]);
        if(acceleration)f->velocity[i]=fmaf(f->acceleration[i],dt,f->velocity[i]);
    }
}
static inline void water_bow_integrate(WaterBowFlight *f,float engine_tick,bool acceleration) {
    if(!acceleration){water_bow_integrate_step(f,engine_tick*.5f,false);return;}
    int whole=(int)engine_tick;
    for(int i=0;i<whole;i++)water_bow_integrate_step(f,.5f,true);
    float remaining=engine_tick-(float)whole;
    if(remaining>0.00009999999747378752f)
        water_bow_integrate_step(f,remaining*.5f,true);
}
static inline bool water_bow_timer_crossed_zero(float before,float now) {
    return (before<0.f && now>=0.f) || (before>0.f && now<=0.f) ||
        (before==0.f && now==0.f);
}
static inline WaterBowFlightEvents water_bow_flight_move(WaterBowFlight *f,float engine_tick) {
    const WaterBowArrowParam *p=&water_bow_arrow_params[f->type];
    const float *q=water_bow_charge_params[f->level];
    WaterBowFlightEvents events={0};
    memcpy(f->previous_position,f->position,sizeof f->position);
    /* Only the piercing path rearms. At the last hit the source leaves its
     * timer untouched; it continues flying with contact disabled. */
    if(f->hits && p->p1e==2) {
        float old=f->cooldown,prior=f->previous_cooldown;
        bool active=!((prior<0.f && old>=0.f) || (old<=0.f && prior>0.f) ||
            (old==0.f && prior==0.f));
        if(active) {
            f->previous_cooldown=old;f->cooldown=old-engine_tick*.5f;
            if(water_bow_timer_crossed_zero(old,f->cooldown) && f->band!=255) {
                events.rearm_contact=true;
                for(unsigned i=0;i<3;i++)f->velocity[i]*=.7f;
            }
        }
    }
    float z2=f->velocity[2]*f->velocity[2];
    float horizontal=water_bow_source_sqrt(fmaf(f->velocity[0],f->velocity[0],z2));
    uint16_t time=(uint16_t)(int32_t)f->elapsed;
    float noise[3]={0};
    if(f->elapsed<20.f && water_bow_seed(f->serial,time,0x3045,1)<0x2000) {
        float amplitude=p->p18*q[5];
        if(f->flags&2)amplitude*=4.f;
        else if(f->flags&4)amplitude*=.2f;
        noise[0]=amplitude*water_bow_random_signed(water_bow_seed(f->serial,time,0x3121,4),6);
    }
    float vertical=(p->p14+q[4])*horizontal;
    noise[1]=vertical*water_bow_random_unsigned(water_bow_seed(f->serial,time,0x147f,2),14);
    water_bow_rotate(noise,f->pitch,f->yaw);
    for(unsigned i=0;i<3;i++)f->velocity[i]+=noise[i];
    water_bow_integrate(f,engine_tick,f->elapsed>=(float)p->p1c);
    return events;
}
/* Call after the native segment query, in the source order. On terrain hit,
 * use its actual intersection and skip distance/contact-band updates. */
static inline void water_bow_flight_wall(WaterBowFlight *f,const float intersection[3]) {
    memcpy(f->position,intersection,sizeof f->position);f->phase=2;
}
static inline WaterBowFlightEvents water_bow_flight_band(WaterBowFlight *f) {
    WaterBowFlightEvents e={0};
    e.damage_band_changed=water_bow_distance_step(water_bow_arrow_params[f->type].row,f->elapsed,&f->band);
    if(e.damage_band_changed && f->band==255){e.disable_contact=true;f->expired_updates=0;}
    return e;
}
static inline WaterBowFlightEvents water_bow_flight_hit(WaterBowFlight *f) {
    WaterBowFlightEvents e={0};
    if(f->slot==255){f->phase=2;return e;}
    const WaterBowArrowParam *p=&water_bow_arrow_params[f->type];
    if(p->p1e<2){f->phase=2;return e;}
    if(p->p1e==2) {
        ++f->hits;
        if(f->hits<p->p1f)f->cooldown=f->previous_cooldown=2.f;
        e.disable_contact=true;f->phase=1;
    }
    return e;
}
/* Ordinary mode0 only. Modes1/2 and slotFF have different source movers. */
static inline WaterBowSchedule water_bow_flight_schedule(WaterBowFlight *f,
        float engine_tick,uint8_t contact_grade,bool forced_end) {
    WaterBowSchedule next={WATER_BOW_NO_MOVE,false};
    if(forced_end){f->phase=2;next.disable_contact=true;return next;}
    if(contact_grade==6){f->phase=2;next.step=WATER_BOW_DEFLECT_PRESENT;return next;}
    if(contact_grade!=255) {
        WaterBowFlightEvents hit=water_bow_flight_hit(f);
        next.disable_contact=hit.disable_contact;
        if(f->phase==2){next.step=WATER_BOW_HIT_PRESENT;return next;}
        f->previous_elapsed=f->elapsed;f->elapsed+=engine_tick*.5f;
        if((int)f->elapsed>100){f->phase=2;return next;}
        next.step=WATER_BOW_MOVE;return next;
    }
    f->previous_elapsed=f->elapsed;f->elapsed+=engine_tick*.5f;
    if(f->slot==254) {
        next.disable_contact=true;
        if((int)f->elapsed>20){f->phase=2;return next;}
        next.step=WATER_BOW_FALL;return next;
    }
    if(f->elapsed>100.f){f->phase=2;return next;}
    if(f->band==255 && ++f->expired_updates>3){f->phase=2;return next;}
    next.step=WATER_BOW_MOVE;return next;
}
#endif
