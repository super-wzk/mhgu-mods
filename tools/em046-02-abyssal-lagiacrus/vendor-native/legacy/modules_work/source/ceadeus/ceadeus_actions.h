/* em020 source actions. Inputs are supplied by the retained engine services.
 * No animation clock, target simulation, collision or AI interpreter here. */
#ifndef CEADEUS_ACTIONS_H
#define CEADEUS_ACTIONS_H
#include <stdint.h>
#ifdef _WIN32
#define CE_API __declspec(dllexport)
#else
#define CE_API
#endif

enum CeOp { CE_SET_MODE=1, CE_PLAY, CE_PROGRESS_INIT, CE_PROGRESS_STEP,
    CE_COMPLETE, CE_PROGRESS_REMAINING, CE_DONE, CE_MIXING,
    CE_HOLD_PITCH, CE_PLAY_IF_DIFFERENT, CE_CURRENT_MOTION, CE_CROSS_FRAME,
    CE_RATE, CE_ATTACK, CE_RELAX_PITCH, CE_TURN_BEGIN, CE_TURN_UPDATE,
    CE_MOVE_CLEAR, CE_RETREAT_INIT, CE_RETREAT_STEP, CE_TURN_HEIGHT, CE_AIM_TARGET,
    CE_BUDGET_INIT, CE_BUDGET_STEP, CE_CIRCLE_YAW, CE_REQUEST_IMMEDIATE,
    CE_YAW_WINDOW, CE_VERTICAL_STEP, CE_RELAX_STEEP, CE_DISABLE_ATTACK,
    CE_AIM_YAW, CE_REQUEST_CONTINUATION, CE_WEIGHTS_RESET,
    CE_PLAY_SECONDARY, CE_LAYER_WEIGHT, CE_PREVIOUS_FRAME, CE_ATTACK_ACTIVE,
    CE_TARGET_RAISE, CE_TARGET_RESTORE, CE_POSITION_SAVE,
    CE_SOURCE_EVENT, CE_EVENT_PERIOD, CE_DEMO_POSE, CE_DEMO_WAIT,
    CE_DEMO_SURFACE_HOLD, CE_DEMO_CLEAR_TIME, CE_DEMO_VERTICAL, CE_DEMO_FX,
    CE_DEMO_BATTLE_INIT,
    CE_SET_TARGET_POINT, CE_HOLD_ROLL, CE_RELOAD_SHARED22D8,
    CE_ANGLE_LERP_INIT, CE_ANGLE_LERP_STEP, CE_FLIP_ANGLES_180,
    CE_REFRESH_TARGET, CE_SET_ROLL_ZERO, CE_AIM_SWEEP_YAW };
/* Source entry IDs distinguish effects, shells and actor presentation. */
enum CeSourceEvent {CE_EVENT_SHELL16,CE_EVENT_SHELL13,CE_EVENT_FAMILY39,
    CE_EVENT_EFFECT_ATTACHED,CE_EVENT_EFFECT_WORLD,CE_EVENT_ACTOR_PRESENTATION};
/* Invoke engine services synchronously in source order. In particular,
 * progress is executed once; its result is not a precomputed input that
 * accidentally causes a second native progress update. */
typedef uint32_t (*CeService)(void *context, uint32_t op,
    uint32_t a, uint32_t b, uint32_t c, float x, float y);
typedef struct { uint32_t phase, subphase, ending; } CeActionState;
typedef struct {
    float cooldown2130, pursuit213c, shared22d8;
} CeTimers;
typedef struct {
    float own_y, target_y, cooldown2130, pursuit213c, shared22d8;
    float point_a_y, point_b_y, point_c_y;
    uint32_t advance8000, scene2dc0;
} CeQueryInput;

CE_API uint32_t ceadeus_action_run(CeActionState *, uint32_t category,
    uint32_t action, CeService, void *context);
CE_API uint32_t ceadeus_query(uint32_t query, const CeQueryInput *);
CE_API void ceadeus_timers_update(CeTimers *, float source_dt,
    uint32_t map, uint32_t area, uint32_t progress);
CE_API void ceadeus_action_changed(CeTimers *, uint32_t category, uint32_t action);
CE_API uint32_t ceadeus_relax_pitch(uint32_t pitch, float source_dt);
CE_API uint32_t ceadeus_hit_window(int32_t,int32_t,float,float,float,uint32_t,float *,float *);
#endif
