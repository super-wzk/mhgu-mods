/* JP96 type9 owns only the current local underwater gunlance. */
#ifndef WATER_GL_STATE_H
#define WATER_GL_STATE_H
#include "water_weapon_input.h"
#include "water_gl_input.h"
#include "water_gl_turn.h"
#include "../build/gl-hurt-development/water_gl_hurt_clips.h"
typedef enum {GL_OFF,GL_IDLE,GL_SWIM,GL_DRAW,GL_SHEATHE,GL_ACTION,GL_GUARD_START,
 GL_GUARD,GL_GUARD_SWIM,GL_GUARD_END,GL_GUARD_IMPACT,GL_EVADE,GL_EVADE_RECOVERY} WaterGlMode;
typedef struct {
 WaterGlMode mode;
 unsigned bank,clip,logical,request,phase,variant,starts,attacks,shots,returns,interrupts;
 uint32_t table,queue_descriptor[3];
 bool queue_owned[3];
 unsigned contact_slot,row_template,guard_slot,guard_native_motion;
 uint16_t contact_serial;
 bool drawn,contact_owned,row_override,rate_owned,guard_owned,native_guard_reaction;
 bool public_active;
 unsigned public_motion,public_clip;
 float previous,rate_before,elapsed,guard_elapsed;
 float reaction_remaining,reaction_previous;
 float swim_remaining;
 float cooldown_previous;
 int16_t turn_lean;
 float move_local[3];
 uint32_t command_table,previous_tokens;
 unsigned request_flags,bounce_count;
 uint32_t common[3],previous_common[3];
 WaterGlStick stick;
 WaterGlBInput b_input;
 unsigned b_tokens;
 uint16_t direction_angle,camera_yaw;
 int16_t camera_pitch;
 bool direction_projected;
 uint8_t buffered[221];
 unsigned guard_replays;
 unsigned saved_ammo,burst_index,burst_fired;
 unsigned burst_fx_index,burst_fx_fired;
 bool reload_fx_fired,prepare_fx_fired;
 bool fired;
 int8_t aim_tilt;
 bool overlay_owned,overlay_call;
 unsigned overlay_clip;
 bool animation_hold_owned;
 bool hitstop_owned;
 bool camera_control_blocked;
 bool contact_feedback_consumed;
 bool heat_owned;
 uint32_t heat_before[5];
 WaterAttackChord chord;
} WaterGlRuntime;
static WaterGlRuntime gl;
static uint32_t gl_resource,gl_validated_resource;
static uint32_t gl_shell_geometry;
static bool water_gl_active(void){return gl.mode!=GL_OFF;}
static bool water_gl_type(uint32_t actor);
static void water_gl_prewarm(void);
static void water_gl_cancel(void);
static bool water_gl_tick(float tick);
static bool water_gl_bind(void);
static bool water_gl_idle(void);
static unsigned water_gl_clip(unsigned logical);
static bool dispatch_water_gl_guard(Cpu *c);
static bool water_gl_row(Cpu *c);
static bool water_gl_public_interaction(uint32_t actor);
static void water_gl_boundary_reset(void);
#endif
