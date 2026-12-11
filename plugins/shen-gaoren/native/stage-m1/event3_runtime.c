#include "event3_runtime.h"
#include "../behavior-core/fu_event_scalar.c"
#include "../behavior-core/fu_event_gate.c"
#include "../behavior-core/fu_event_flight.c"

static int e3_finite(float f) {return __builtin_isfinite(f);}
void shen_event3_end(ShenEvent3State *s,unsigned reason) {
    if(!s->terminal)s->reason=reason;
    s->terminal=1;s->phase=0;s->remaining=0;
}
/* 09B92910..28 masks pitch, but yaw is owner angle plus masked offset,
 * without a second mask. The caller supplies that complete yaw word.
 * 09B93D84..E08 converts signed words, multiplies by 360, divides by 65536
 * and 360, then multiplies by the binary32 2*pi constant. Preserve this
 * scalar order; the VFPU sine/cosine is supplied by the trig service. */
static float e3_radians(unsigned value) {
    volatile float a=(float)(int)value;
    a=360.f*a;a=a/65536.f;a=a/360.f;a=0x1.921fb6p+2f*a;
    return a;
}
int shen_event3_initialize(ShenEvent3State *s,const ShenEvent3Seed *seed,
                         ShenEventTrig sine,ShenEventTrig cosine) {
    if(!s || !seed || !sine || !cosine || !(seed->world_unit>0)
       || !e3_finite(seed->world_unit))return 0;
    for(unsigned i=0;i<3;i++)if(!e3_finite(seed->position[i]))return 0;
    float pitch=e3_radians(seed->pitch&65535u),yaw=e3_radians(seed->yaw);
    float sp=sine(pitch),cp=cosine(pitch),sy=sine(yaw),cy=cosine(yaw);
    if(!e3_finite(sp)||!e3_finite(cp)||!e3_finite(sy)||!e3_finite(cy))return 0;
    for(unsigned i=0;i<sizeof(*s);i++)((volatile unsigned char *)s)[i]=0;
    for(unsigned i=0;i<3;i++)s->position[i]=s->previous[i]=seed->position[i];
    /* Task table 09C0AB1C=320, 09C0AB6C=-20. No owner-scale read here.
     * Integration is in GU units so unit conversion happens exactly once. */
    float speed=320.f,gravity=-20.f;
#ifdef SHEN_MARCH_ROUTE
    if(seed->subtype!=3 && seed->subtype!=5 && seed->subtype!=8)return 0;
    s->subtype=seed->subtype;
    if(s->subtype==5){speed=800.f;gravity=-4.f;}
    if(s->subtype==8){speed=300.f;gravity=-10.f;}
#endif
    float vz=cp*speed;
    s->velocity[0]=(sy*vz)*seed->world_unit;
    s->velocity[1]=(-sp*speed)*seed->world_unit;
    s->velocity[2]=(cy*vz)*seed->world_unit;
    s->acceleration[1]=gravity*seed->world_unit;
#ifdef SHEN_MARCH_ROUTE
    if(s->subtype==8) {
        /* 09C09960, target stage12; origin (7600,0,11600). */
        static const float target[3][3]={{6714,1702,11883},{7289,1701,11581},{7860,1702,11871}};
        const float *t=target[(seed->sequence&65535u)%3u];
        for(unsigned i=0;i<3;i++)s->target[i]=t[i]*seed->world_unit;
        s->position[0]=s->target[0]-60.f*s->velocity[0];
        float curve=.5f*s->acceleration[1];curve=60.f*curve;curve=60.f*curve;
        s->position[1]=s->target[1]-(60.f*s->velocity[1]+curve);
        s->position[2]=s->target[2]-60.f*s->velocity[2];
        s->position[0]-=7600.f*seed->world_unit;s->position[2]-=11600.f*seed->world_unit;
        s->target[0]-=7600.f*seed->world_unit;s->target[2]-=11600.f*seed->world_unit;
        for(unsigned i=0;i<3;i++)s->previous[i]=s->position[i];
    }
#endif
    s->phase=1;s->remaining=49;s->reason=E3_ACTIVE;
    /* 09B94440 performs a move from initialization. Caller MUST invoke
     * shen_event3_move once before registration; this function separates the
     * required map service from math. No descriptor pass is invented here. */
    return 1;
}
int shen_event3_move_present(ShenEvent3State *s,float unit,ShenEventHeight height,void *user,
                           ShenEventPresentation present,void *presentation_user) {
    if(s->terminal)return 0;
    /* Original state3 -> vslot2C (09B97F60) tail-calls vslot24, the same
     * flight body. State3 persists; do not reset it or run flight twice. */
    if(s->event_state88==3)s->hit_dispatches++;
    if(!(unit>0)||!e3_finite(unit)||!height) {shen_event3_end(s,E3_BAD_INPUT);return 0;}
    FuEventScalar prefix={s->counter,(int)s->phase,(int)s->remaining,{0,0,0}};
    if(!shen_event3_tick_prefix(&prefix)) {
        s->counter=prefix.counter;shen_event3_end(s,E3_LIFETIME);return 0;
    }
    s->counter=prefix.counter;s->remaining=(unsigned)prefix.descriptor_byte1d;
#ifdef SHEN_MARCH_ROUTE
    if(s->subtype==5 && s->counter>120){shen_event3_end(s,E3_LIFETIME);return 0;}
    /* 09B94BC8 returns from the WHOLE update for8, including its children.
     * 09B94E94 for5 skips flight only and still reaches09B95F08. */
    if(s->subtype==8 && s->counter<141)return 1;
    if(s->subtype==5 && s->counter<2) {
        if(present)present(presentation_user,s,E3_PRESENT_CHILDREN,0);
        return 1;
    }
#endif
    struct shen_flight flight;
    for(unsigned i=0;i<4;i++) {
        flight.p[i]=s->position[i];flight.previous[i]=s->previous[i];
        flight.v[i]=s->velocity[i];flight.a[i]=s->acceleration[i];
    }
#ifdef SHEN_MARCH_ROUTE
    if(s->subtype==8) {
        for(unsigned i=0;i<4;i++)flight.previous[i]=flight.p[i];
        for(unsigned i=0;i<3;i++)flight.v[i]+=flight.a[i];
        for(unsigned i=0;i<3;i++)flight.p[i]+=flight.v[i];
    } else
#endif
    shen_event3_flight_step(&flight);
    for(unsigned i=0;i<4;i++) {
        s->position[i]=flight.p[i];s->previous[i]=flight.previous[i];s->velocity[i]=flight.v[i];
    }
    s->moves++;
    if(present) {
        present(presentation_user,s,E3_PRESENT_FLIGHT,0);
        present(presentation_user,s,E3_PRESENT_CHILDREN,0);
    }
#ifdef SHEN_MARCH_ROUTE
    if(s->subtype==8) {
        if(s->counter==200) {
            s->impact_pending=1;
            /*09B975E0 uses the map anchor, not the final flight endpoint or
             * the warning ring's additional20Y. Keep these three distinct. */
            for(unsigned i=0;i<3;i++)s->contact_position[i]=s->target[i];
            if(present)present(presentation_user,s,E3_PRESENT_CONTACT,0);
        }
        return 1;
    }
    if(s->subtype==5)return 1;
#endif
    float ground;
    if(!height(user,s->position,&ground)||!e3_finite(ground)) {
        shen_event3_end(s,E3_NO_HEIGHT);return 0; /* adapter failure, not a FU ground value */
    }
    /* FU's 200-unit snap decision is made in source units. */
    int contact=shen_event3_contact(&prefix,s->position[1]/unit,ground/unit);
    if(contact) {
        for(unsigned i=0;i<3;i++)s->contact_position[i]=s->position[i];
        if(contact==1)s->contact_position[1]=ground;
        if(present)present(presentation_user,s,E3_PRESENT_CONTACT,(unsigned)contact-1u);
        shen_event3_end(s,E3_GROUND);return 0;
    }
    return 1;
}
int shen_event3_move(ShenEvent3State *s,float unit,ShenEventHeight height,void *user) {
    return shen_event3_move_present(s,unit,height,user,0,0);
}
/* A distinct scheduler pass (09B62F00 -> 09B67798). It is not folded into
 * move: setup's immediate move must NOT consume a descriptor tick. */
void shen_event3_descriptor(ShenEvent3State *s) {
    if(s->terminal)return;
    FuEventGate g={s->frozen,s->phase,s->delay,s->remaining,s->field31,s->field32};
    shen_event3_descriptor_tick(&g);s->descriptor_calls++;
    s->phase=g.phase;s->delay=g.delay;s->remaining=g.remaining;
    s->field31=g.field31;s->field32=g.field32;
}
void shen_event3_hit_context(ShenEvent3State *s) {
    if(s->terminal||s->phase!=2)return;
    s->event_state88=3;s->event_step89=0;s->hit16=1;
    s->hit_requests++;
    /* Original 09B678B8 -> state3 descriptor -> vslot2C -> vslot24 continues
     * flight (event3_hit_dispatch_check.py). A hit is not a kill request. */
}
int shen_event3_attack_power(float multiplier,unsigned percent,unsigned *power) {
    /* FU sample tasks used1.5/2.25; these are not a GU transport whitelist.
     * GU stores the final power in signed16, so check the actual value. */
    float value=120.f*multiplier;
    if(!power || percent!=0 || !e3_finite(multiplier) || !(multiplier>0)
       || !e3_finite(value) || value>32767.f)return 0;
    *power=(unsigned)value;return 1;
}
