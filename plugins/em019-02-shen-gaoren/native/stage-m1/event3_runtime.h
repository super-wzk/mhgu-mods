#ifndef SHEN_M1_EVENT3_RUNTIME_H
#define SHEN_M1_EVENT3_RUNTIME_H
/* Event 0x21/subtype3/variant0 only. FU ticks are service invocations, not
 * video frames. The world unit is explicit; it is never the owner size. */
typedef struct {
    float position[3];
    unsigned pitch, yaw;
    float world_unit;
#ifdef SHEN_MARCH_ROUTE
    unsigned subtype,sequence;
#endif
} ShenEvent3Seed;
typedef struct {
    float position[4], previous[4], velocity[4], acceleration[4];
    unsigned phase, delay, remaining, frozen, field31, field32;
    int counter;
    unsigned terminal, reason, moves, descriptor_calls, percent77;
    unsigned event_state88, event_step89, hit16;
    float contact_position[3];
#ifdef SHEN_MARCH_ROUTE
    unsigned subtype,impact_pending;
    float target[3];
#endif
    unsigned hit_requests, hit_dispatches; /* diagnostics, not FU timers */
} ShenEvent3State;
enum { E3_ACTIVE=1, E3_LIFETIME, E3_GROUND, E3_NO_HEIGHT,
       E3_ENGINE_END, E3_BAD_INPUT };
/* Trig is an engine service: radians in, float out. PSP VFPU equivalence is
 * not claimed by choosing GU sin/cos. Height must query the actual GU map;
 * 0 means unavailable, never an invented height zero. */
typedef float (*ShenEventTrig)(float);
typedef int (*ShenEventHeight)(void *, const float *, float *);
/* Ordered source presentation boundaries, independent of descriptor/HP ticks.
 * FLIGHT precedes CHILDREN; CONTACT follows them and carries FU mode0/1.
 * Consumers own their resources; a contact effect may outlive the shell. */
enum { E3_PRESENT_FLIGHT=1, E3_PRESENT_CHILDREN, E3_PRESENT_CONTACT };
typedef void (*ShenEventPresentation)(void *,const ShenEvent3State *,unsigned,unsigned);
int shen_event3_initialize(ShenEvent3State *, const ShenEvent3Seed *,
                         ShenEventTrig, ShenEventTrig);
int shen_event3_move(ShenEvent3State *, float world_unit,
                     ShenEventHeight, void *);
int shen_event3_move_present(ShenEvent3State *,float,ShenEventHeight,void *,
                            ShenEventPresentation,void *);
void shen_event3_descriptor(ShenEvent3State *);
void shen_event3_end(ShenEvent3State *, unsigned reason);
void shen_event3_hit_context(ShenEvent3State *);
/* Scope is the exact integer products of the confirmed stage1 parameter
 * states. Output is attack power BEFORE native target reduction, never HP. */
int shen_event3_attack_power(float owner_multiplier, unsigned percent77,
                             unsigned *power);
#endif
