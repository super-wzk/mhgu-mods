#ifndef WATER_SNS_STATE_H
#define WATER_SNS_STATE_H
/* Eight network owner classes; guard phases use source identities in class7. */
typedef enum {SNS_OFF,SNS_IDLE,SNS_ACTION,SNS_DRAW,SNS_SHEATHE,SNS_EVADE,SNS_EVADE_RECOVERY,SNS_GUARD} WaterSnsMode;
typedef struct {
    WaterSnsMode mode;
    unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
    unsigned row_template,source_row,contact_slot,guard_slot,guard_native_motion;
    uint16_t contact_serial;
    bool drawn,row_override,contact_owned,feedback_consumed,public_active;
    bool guard_owned,native_guard_reaction,direction_projected;
    float previous,swim_remaining,guard_elapsed;
    uint32_t table,command_table,previous_tokens,common[3],previous_common[3];
    uint8_t buffered[123];
    WaterAttackChord chord;
    WaterGlStick stick;
    WaterGlBInput b_input;
    unsigned b_tokens;
    uint16_t camera_yaw,direction_angle;
    int16_t camera_pitch;
} WaterSnsRuntime;
static WaterSnsRuntime sns;
static uint32_t sns_resource,sns_validated_resource,sns_geometry;
static void water_sns_prewarm(void);
static void water_sns_audio_prewarm(uint32_t actor);
static void water_sns_fx_prewarm(void);
static void water_sns_fx_stop(uint32_t actor);
static bool water_sns_tick(float tick);
static bool water_sns_bind(void);
static bool water_sns_equipment(bool draw);
static bool water_sns_idle(void);
static unsigned water_sns_clip(unsigned logical);
static bool water_sns_play(unsigned logical,float blend,float start);
static bool water_sns_guard(unsigned request);
static void water_sns_cancel(void);
static bool water_sns_active(void){return sns.mode!=SNS_OFF;}
static bool water_sns_type(uint32_t actor);
static bool sns_item_return_drawn;
#endif
