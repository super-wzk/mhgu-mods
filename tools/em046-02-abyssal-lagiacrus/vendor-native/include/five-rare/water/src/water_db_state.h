#ifndef WATER_DB_STATE_H
#define WATER_DB_STATE_H
typedef enum {DB_OFF,DB_IDLE,DB_ACTION,DB_DRAW,DB_SHEATHE,DB_EVADE,DB_EVADE_RECOVERY} WaterDbMode;
typedef struct {
    WaterDbMode mode;
    unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
    uint16_t serial[2];bool contact_owned[2],feedback_consumed[2];
    unsigned source_row[2],contact_slot;
    bool drawn,row_override,public_active,contact_seen;
    float previous,swim_remaining;
    uint32_t table,command_table,previous_tokens,common[3],previous_common[3];
    uint8_t buffered[249];
    WaterAttackChord chord;WaterLsStick stick;WaterLsBInput b_input;
    unsigned b_tokens;uint16_t camera_yaw,direction_angle;
} WaterDbRuntime;
static WaterDbRuntime db;
static uint32_t db_resource,db_validated_resource,db_geometry;
static bool water_db_type(uint32_t actor);
static bool water_db_bind(void);
static bool water_db_idle(void);
static bool water_db_tick(float tick);
static void water_db_cancel(void);
static void water_db_prewarm(void);
static void water_db_audio_clock_hook(Cpu *c);
static void water_db_audio_command_hook(Cpu *c);
static void water_db_audio_prewarm(uint32_t actor);
static bool water_db_active(void){return db.mode!=DB_OFF;}
static void water_db_net_reset(void);
static bool water_db_net_remote(uint32_t actor);
static bool water_db_net_play(uint32_t actor,unsigned motion);
static unsigned water_db_net_motion(uint32_t actor);
static bool water_db_net_hit(Cpu *c);
static void water_db_net_tick(void);
static void water_db_net_peer_tick(uint32_t actor);
static void water_db_net_forget(uint32_t actor);
static void water_db_gauge_add(int amount);
static unsigned water_db_modes(uint32_t actor);
static void water_db_modes_set(uint32_t actor,unsigned modes);
static void water_db_fx_stop(uint32_t actor);
#endif
