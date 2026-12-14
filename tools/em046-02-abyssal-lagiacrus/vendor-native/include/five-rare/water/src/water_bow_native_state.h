#ifndef WATER_BOW_NATIVE_STATE_H
#define WATER_BOW_NATIVE_STATE_H
#include "water_bow_flight.h"
#include "water_bow_arc_rules.h"
#include "water_bow_contact.h"
typedef enum {WATER_BOW_ORDINARY,WATER_BOW_ARC_PARENT,WATER_BOW_ARC_CHILD} WaterBowObjectKind;
/* Explicitly resolved launch data. No equipment, bone or resource index is
 * inferred by the object adapter. Body/equipment producers fill these fields. */
typedef struct {
    WaterBowFlight flight;
    WaterBowArcChild child;
    WaterBowObjectKind kind;
    unsigned geometry_group;
    uint32_t matrix_owner;
    uint32_t owner,variant,geometry;
    uint8_t request11,flags,charge,shot;
    float request18;
    uint32_t request1c;
    WaterBowDamageInput damage;
    bool live_equipment;
} WaterBowNativeLaunch;
typedef struct WaterBowNativeArrow {
    struct WaterBowNativeArrow *next;
    uint32_t object,owner,geometry;
    int contact_row;
    unsigned area;
    WaterBowFlight flight;
    WaterBowArcChild child;
    WaterBowObjectKind kind;
    unsigned geometry_group;
    uint8_t request11;
    float request18;
    uint32_t request1c;
    float base_power;
    WaterBowDamageContact source_contact;
    WaterBowDamageInput damage;
    bool live_equipment;
    bool ending;
    bool arc_suppressed;
    uint16_t terrain_flags;
    bool child_material_presented;
} WaterBowNativeArrow;
static WaterBowNativeArrow *bow_native_arrows;
static const WaterBowNativeLaunch *bow_native_pending;
static uint32_t bow_native_request;
static void water_bow_native_forget_object(uint32_t object);
static void water_bow_native_forget_owner(uint32_t actor);
static void water_bow_native_endpoints(uint32_t object);
static bool water_bow_native_contact(Cpu *c);
static uint32_t water_bow_native_geometry(uint32_t object);
static inline bool water_bow_equipment_refresh(uint32_t actor,WaterBowDamageInput *input);
static unsigned water_bow_current_arc(uint32_t actor);
static void water_bow_audio_world(uint32_t actor,unsigned request,bool player_bank,const float position[3]);
static void water_bow_arc_guide_stop(uint32_t actor);
static bool water_bow_fx_world(uint32_t owner,unsigned selector,unsigned tag,
        const float position[3],const float rotation[3],const float scale[3]);
#endif
