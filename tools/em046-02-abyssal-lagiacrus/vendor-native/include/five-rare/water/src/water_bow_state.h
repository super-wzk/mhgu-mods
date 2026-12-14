#ifndef WATER_BOW_STATE_H
#define WATER_BOW_STATE_H
#include "water_bow_body.h"
#include "water_bow_rules.h"
#include "../build/weapon-bow/body/water_bow_body_data.h"
typedef enum {BOW_OFF,BOW_IDLE,BOW_ACTION,BOW_DRAW,BOW_SHEATHE,BOW_SWIM,BOW_EVADE,BOW_EVADE_RECOVERY} WaterBowMode;
typedef struct {
    WaterBowMode mode;
    WaterBowBody body;
    WaterBowCharge charge;
    WaterAttackChord chord;
    WaterLsBInput b_input;
    uint32_t table,tokens,previous_tokens,history,common[3],previous_common[3];
    uint8_t buffered[WATER_BOW_COMMAND_COUNT];
    unsigned starts,volleys,arrows,payments,missing_operation;
    unsigned failed_operation;
    uint32_t presentation_pending;
    unsigned staged_slot,staged_quantity,staged_native;
    unsigned aim_up,aim_down,evade_request;
    int8_t aim;
    float aim_clock;
    uint16_t aim_dpad;
    uint32_t aim_dpad_actor;
    bool camera_control_blocked;
    uint16_t stick_angle,stick_magnitude,camera_yaw;
    int16_t camera_pitch;
    unsigned posture;
    uint32_t movement_flags;
    int16_t turn_lean;
    float move_local[3];
    float move_world[3];
    float dt,swim_remaining;
    bool drawn,stamina_pause,public_active,volley_partial;
    unsigned pending_group,pending_request,pending_flags;
    bool pending;
    bool row_override,contact_owned,contact_feedback;
    uint16_t contact_serial;
} WaterBowRuntime;
static WaterBowRuntime bow;
typedef struct {
    uint32_t resource,validated;
    unsigned bank,clip,motion;
    float previous;
    bool aim_enabled,overlay_call;
} WaterBowMotionRuntime;
static WaterBowMotionRuntime bow_motion;
static bool water_bow_active(void){return bow.mode!=BOW_OFF;}
static bool water_bow_type(uint32_t actor);
static bool water_bow_tick(float tick);
static void water_bow_cancel(void);
static bool water_bow_resume_drawn(void);
static void water_bow_prewarm(void);
static unsigned water_bow_logical(uint32_t actor);
static unsigned water_bow_net_motion(uint32_t actor);
static bool water_bow_net_remote(uint32_t actor);
static bool water_bow_net_play(uint32_t actor,unsigned motion);
static void water_bow_net_reset(void);
static void water_bow_net_forget(uint32_t actor);
static void water_bow_net_tick(void);
static void water_bow_net_peer_tick(uint32_t actor);
#endif
