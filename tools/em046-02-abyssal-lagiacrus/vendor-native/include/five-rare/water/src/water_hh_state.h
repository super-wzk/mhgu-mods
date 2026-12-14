#ifndef WATER_HH_STATE_H
#define WATER_HH_STATE_H
typedef enum {HH_OFF,HH_IDLE,HH_ACTION,HH_DRAW,HH_SHEATHE,HH_EVADE,HH_EVADE_RECOVERY} WaterHhMode;
typedef struct {
    WaterHhMode mode;
    unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
    uint8_t notes[4],note_count;unsigned recipe,encore_recipe;
    bool silent,encore;float performance_clock;unsigned event;
    uint16_t serial[2];bool contact_owned[2],feedback_consumed[2];
    unsigned source_row[2],contact_slot;
    bool drawn,row_override,public_active,contact_seen;
    float previous,swim_remaining;
    uint32_t table,command_table,previous_tokens,common[3],previous_common[3];
    uint8_t buffered[249];
    WaterAttackChord chord;WaterLsStick stick;WaterLsBInput b_input;
    unsigned b_tokens;uint16_t camera_yaw,direction_angle;
} WaterHhRuntime;
static WaterHhRuntime hh;
static uint32_t hh_resource,hh_validated_resource,hh_geometry;
static bool water_hh_type(uint32_t actor);
static bool water_hh_bind(void);
static bool water_hh_idle(void);
static bool water_hh_tick(float tick);
static void water_hh_cancel(void);
static void water_hh_prewarm(void);
static void water_hh_audio_clock_hook(Cpu *c);
static void water_hh_audio_command_hook(Cpu *c);
static void water_hh_audio_prewarm(uint32_t actor);
static void water_hh_audio_note(uint32_t actor,unsigned index);
static bool water_hh_active(void){return hh.mode!=HH_OFF;}
static void water_hh_net_reset(void);
static bool water_hh_net_remote(uint32_t actor);
static bool water_hh_net_play(uint32_t actor,unsigned motion);
static unsigned water_hh_net_motion(uint32_t actor);
static void water_hh_net_tick(void);
static void water_hh_net_peer_tick(uint32_t actor);
static void water_hh_net_forget(uint32_t actor);
static void water_hh_fx_stop(uint32_t actor);
static void water_hh_fx_action_stop(uint32_t actor);
static void water_hh_song_presentation(Cpu *cpu,uint32_t actor,unsigned effect);
static void water_hh_fx_colour(uint32_t child,uint32_t parent);
static void water_hh_fx_note(uint32_t actor,unsigned colour);
#endif
