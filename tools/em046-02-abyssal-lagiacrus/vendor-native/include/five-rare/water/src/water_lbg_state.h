#ifndef WATER_LBG_STATE_H
#define WATER_LBG_STATE_H
#include "water_lbg_public_phase.h"
#include "water_lbg_camera.h"
#include "water_lbg_camera_shot.h"
#include "water_lbg_camera_pose.h"
#include "water_lbg_overlay.h"
#include "water_lbg_phase.h"
#include "water_hbg_siege_phase.h"
#include "water_lbg_round_state.h"
#include "water_lbg_input.h"
#include "water_lbg_precision.h"
typedef enum {LBG_OFF,LBG_IDLE,LBG_PUBLIC,LBG_SWIM,LBG_ACTION,LBG_EVADE,LBG_EVADE_RECOVERY,LBG_HBG_SIEGE} WaterLbgMode;
typedef struct {
    WaterLbgMode mode;
    unsigned bank,clip,logical;
    float previous,rate_before,part_previous;
    bool rate_owned;
    bool overlay_owned;
    bool overlay_call;
    unsigned overlay_clip;
    int8_t aim_tilt;
    union {WaterLbgPhase action;WaterLbgNativeRound round;};
    bool shot_owned;
    WaterHbgSiege siege;
    bool native_guard_reaction,guard_replayed;
    unsigned guard_slot,guard_native_motion;
    bool melee_row_override,melee_contact_owned;
    uint16_t melee_contact_serial;
    uint32_t previous_tokens;
    WaterLbgRInput r_input;
    WaterLbgRInput hbg_l_input;
    bool hbg_ammo_menu;
    WaterLbgPrecision precision;
    bool precision_camera_owned;
    uint32_t precision_camera;
    float precision_fov_before;
    bool common29,previous_common29,camera_control_blocked;
    float swim_remaining,move_local[3],manual_pitch_delay;
    float idle_pitch_delay;
    float aim_clock;
    uint16_t aim_dpad;
    uint32_t aim_dpad_actor;
    int16_t turn_lean;
    unsigned surface_state;
    uint32_t camera_actor;
    uint32_t pose_camera;
    unsigned pose_area;
    WaterLbgCameraPose pose;
    float camera_input_clock,pose_clock;
    uint32_t camera_pending_controls;
    unsigned pose_steps;
    bool camera_input_seen;
    float camera_eye[3],camera_target[3];
    WaterGlStick stick;
    WaterGlBInput b_input;
    uint32_t evade_common[3],evade_previous_common[3];
    unsigned evade_request,evade_table;
    bool evade_distance;
    bool evade_buffered[26]; /*19 ordinary/shot rows plus7 melee rows. */
    WaterAttackChord chord;
    WaterLbgPublicPhase public_phase;
    WaterLbgCamera camera;
    WaterLbgCameraShot camera_shot;
    uint32_t camera_shot_actor;
    unsigned camera_shot_area;
} WaterLbgRuntime;
static WaterLbgRuntime lbg;
static uint32_t lbg_resource,lbg_validated_resource,lbg_path;
static uint32_t hbg_resource,hbg_validated_resource,hbg_path;
static bool water_hbg_type(uint32_t actor);
static unsigned water_hbg_clip(unsigned logical);
static bool water_lbg_type(uint32_t actor);
static bool water_lbg_active(void){return lbg.mode!=LBG_OFF;}
static void water_lbg_cancel(void);
static void water_lbg_prewarm(void);
static bool water_lbg_tick(float tick);
static bool water_lbg_resume_drawn(void);
static void water_lbg_capture_dpad(Cpu *c);
static void water_lbg_shot_camera_final(Cpu *c);
static void water_lbg_net_reset(void);
static void water_lbg_net_forget(uint32_t actor);
static bool water_lbg_net_remote(uint32_t actor);
static bool water_lbg_net_play(uint32_t actor,unsigned motion);
static unsigned water_lbg_net_motion(uint32_t actor);
static void water_lbg_net_fire_event(unsigned config,float scale,bool first);
#endif
