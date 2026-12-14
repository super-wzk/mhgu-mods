#ifndef WATER_HM_STATE_H
#define WATER_HM_STATE_H
#include "water_hm_rules.h"
typedef enum {HM_OFF,HM_IDLE,HM_ACTION,HM_DRAW,HM_SHEATHE,HM_EVADE,HM_EVADE_RECOVERY} WaterHmMode;
typedef struct {
    WaterHmMode mode;
    unsigned bank,clip,logical,request,segment,strike,starts,attacks,returns,interrupts;
    unsigned row_template,source_row,contact_slot,spin_remaining;
    uint16_t contact_serial;
    bool drawn,row_override,contact_owned,feedback_consumed,public_active,wave_fired,charge_release_pending;
    float previous,swim_remaining,event_previous,spin_passes;
    WaterHmCharge charge;
    uint32_t table,command_table,previous_tokens,common[3],previous_common[3];
    uint8_t buffered[102];
    WaterAttackChord chord;
    WaterLsStick stick;
    WaterLsBInput b_input;
    unsigned b_tokens;
    uint16_t camera_yaw,direction_angle;
} WaterHmRuntime;
static WaterHmRuntime hm;
static uint32_t hm_resource,hm_validated_resource,hm_geometry;
static void water_hm_prewarm(void);
static void water_hm_audio_prewarm(uint32_t actor);
static void water_hm_fx_prewarm(void);
static void water_hm_fx_stop(uint32_t actor);
static bool water_hm_tick(float tick);
static bool water_hm_bind(void);
static bool water_hm_idle(void);
static void water_hm_cancel(void);
static bool water_hm_active(void){return hm.mode!=HM_OFF;}
static bool water_hm_type(uint32_t actor);
static bool water_hm_scope(uint32_t actor);
static void water_hm_net_reset(void);
static void water_hm_net_forget(uint32_t actor);
static bool water_hm_net_remote(uint32_t actor);
static bool water_hm_net_play(uint32_t actor,unsigned motion);
static unsigned water_hm_net_motion(uint32_t actor);
static void water_hm_net_tick(void);
static void water_hm_net_peer_tick(uint32_t actor);
static bool water_hm_wave_fire(void);
static uint32_t water_hm_wave_geometry(uint32_t object);
static bool water_hm_wave_row(Cpu *c);
static void water_hm_wave_endpoints(uint32_t object);
static void water_hm_wave_forget(uint32_t actor);
#endif
