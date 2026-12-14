#ifndef WATER_LANCE_STATE_H
#define WATER_LANCE_STATE_H
typedef enum {LANCE_OFF,LANCE_IDLE,LANCE_ACTION,LANCE_DRAW,LANCE_SHEATHE,
 LANCE_EVADE,LANCE_EVADE_RECOVERY,LANCE_GUARD_START,LANCE_GUARD,
 LANCE_GUARD_END,LANCE_GUARD_SWIM,LANCE_GUARD_IMPACT} WaterLanceMode;
typedef struct {
 WaterLanceMode mode;
 unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
 unsigned row_template,source_row,contact_slot,guard_slot,guard_native_motion,guard_replays;
 uint16_t contact_serial;
 bool drawn,row_override,contact_owned,feedback_consumed,public_active;
 bool guard_owned,native_guard_reaction,counter_released,rush_fast,overlay_call,overlay_owned;
 float previous,elapsed,guard_elapsed,swim_remaining,rush_contact_clock;
 float move_local[3],turn_lean;
 uint32_t table,command_table,previous_tokens,common[3],previous_common[3];
 uint8_t buffered[238];
 WaterAttackChord chord;
 WaterGlStick stick;
 WaterGlBInput b_input;
 unsigned b_tokens,evade_count,evade_variant;
 uint16_t camera_yaw,direction_angle;
 int16_t camera_pitch;
 bool direction_projected;
} WaterLanceRuntime;
static WaterLanceRuntime lance;
static uint32_t lance_resource,lance_validated_resource,lance_geometry;
static unsigned water_lance_clip(unsigned logical);
static bool water_lance_type(uint32_t actor);
static bool water_lance_scope(uint32_t actor);
static bool water_lance_bind(void);
static bool water_lance_idle(void);
static bool water_lance_guard(bool hold);
static bool water_lance_play(unsigned logical,float blend,float start);
static bool water_lance_tick(float tick);
static void water_lance_prewarm(void);
static void water_lance_cancel(void);
static bool water_lance_active(void){return lance.mode!=LANCE_OFF;}
static bool water_lance_net_remote(uint32_t actor);
static bool water_lance_net_play(uint32_t actor,unsigned motion);
static unsigned water_lance_net_motion(uint32_t actor);
#endif
