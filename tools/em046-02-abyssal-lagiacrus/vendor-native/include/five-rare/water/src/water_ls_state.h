#ifndef WATER_LS_STATE_H
#define WATER_LS_STATE_H
typedef enum {LS_OFF,LS_IDLE,LS_ACTION,LS_DRAW,LS_SHEATHE,LS_EVADE,LS_EVADE_RECOVERY} WaterLsMode;
typedef struct {
    WaterLsMode mode;
    unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
    unsigned row_template,source_row,contact_slot;
    uint16_t contact_serial;
    bool drawn,row_override,contact_owned,feedback_consumed,level_consumed,public_active;
    float previous,decay_clock,full_remaining,level_remaining,swim_remaining;
    unsigned level;
    uint32_t table,command_table,previous_tokens,common[3],previous_common[3];
    uint8_t buffered[122];
    WaterAttackChord chord;
    WaterLsStick stick;
    WaterLsBInput b_input;
    unsigned b_tokens;
    uint16_t camera_yaw,direction_angle;
} WaterLsRuntime;
static WaterLsRuntime ls;
static uint32_t ls_resource,ls_validated_resource,ls_geometry;
static void water_ls_prewarm(void);
static void water_ls_audio_prewarm(uint32_t actor);
static void water_ls_fx_prewarm(void);
static void water_ls_fx_stop(uint32_t actor);
static bool water_ls_tick(float tick);
static bool water_ls_bind(void);
static bool water_ls_idle(void);
static void water_ls_cancel(void);
static bool water_ls_active(void){return ls.mode!=LS_OFF;}
static bool water_ls_type(uint32_t actor);
static bool water_weapon_resume_drawn(void);
#endif
