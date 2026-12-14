#ifndef WATER_SA_STATE_H
#define WATER_SA_STATE_H
typedef enum {SA_OFF,SA_IDLE,SA_ACTION,SA_DRAW,SA_SHEATHE,SA_EVADE,SA_EVADE_RECOVERY} WaterSaMode;
typedef struct {
 WaterSaMode mode;
 unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
 unsigned row_template,source_row,contact_slot;
 uint16_t contact_serial;
 bool drawn,row_override,contact_owned,feedback_consumed,public_active;
 bool initialized,pending_finisher,rate_owned,finish_shell_fired;
 unsigned count,debounce,repeat;
 float previous,swim_remaining,deadline,input_clock,input_previous,contact_clock;
 float move_local[3],turn_lean;
 uint32_t table,command_table,common[3],previous_common[3];
 uint64_t previous_tokens;
 uint8_t buffered[256];
 WaterAttackChord chord;
 WaterGlStick stick;
 WaterGlBInput b_input;
 unsigned b_tokens;
 uint16_t camera_yaw,direction_angle;
 int16_t camera_pitch;
 bool direction_projected;
} WaterSaRuntime;
static WaterSaRuntime sa;
static uint32_t sa_resource,sa_validated_resource,sa_geometry;
static unsigned water_sa_clip(unsigned logical);
static bool water_sa_type(uint32_t actor);
static bool water_sa_scope(uint32_t actor);
static bool water_sa_net_remote(uint32_t actor);
static bool water_sa_net_play(uint32_t actor,unsigned motion);
static unsigned water_sa_net_motion(uint32_t actor);
static bool water_sa_bind(void);
static bool water_sa_phial_contact(unsigned flags,unsigned random,unsigned counter);
static bool water_sa_base_status(unsigned flags,unsigned random,unsigned counter);
static bool water_sa_contact_phial(uint32_t a,uint32_t contact,unsigned flags,unsigned random,unsigned counter);
static bool water_sa_contact_status(uint32_t a,uint32_t contact,unsigned flags,unsigned random,unsigned counter);
static bool water_sa_shell_ready(void);
static bool water_sa_shell_fire(unsigned kind);
static bool water_sa_shell_scope(uint32_t object);
static void water_sa_shell_endpoints(uint32_t object);
static void water_sa_fx_prewarm(void);
static void water_sa_fx_stop(uint32_t actor);
static void water_sa_finish_fx(uint32_t actor,unsigned kind);
static void water_sa_burst_stop(uint32_t actor);
static bool water_sa_contact_critical(uint32_t actor,uint32_t contact,unsigned flags,unsigned random);
static void water_sa_parts_forget(uint32_t actor);
static void water_sa_source_models_prewarm(void);
static void water_sa_source_models_tick(uint32_t actor);
static void water_sa_source_models_forget(uint32_t actor,bool restore);
static uint32_t sa_shell_geometry,sa_shell_row_owner;
static bool water_sa_idle(void);
static bool water_sa_play(unsigned logical,float blend,float start);
static bool water_sa_tick(float tick);
static void water_sa_prewarm(void);
static void water_sa_cancel(void);
static bool water_sa_active(void){return sa.mode!=SA_OFF;}
#endif
