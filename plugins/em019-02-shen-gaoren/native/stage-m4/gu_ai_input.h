#ifndef SHEN_GU_AI_INPUT_H
#define SHEN_GU_AI_INPUT_H
/* Development adapter, not a claim of full FU perception/skill equivalence. */
typedef struct {
    unsigned version,owner,updates,decisions,stage,mask,selected,selected_object;
    unsigned admitted,unsupported,consumed,unresolved;
    unsigned rng_seed,rng_state,rng_draws,rng_last;
    int priority[4],timer[4];
    short ledger[4],mirror[4];
    unsigned player_object[4];
    unsigned near_mask,sensor_updates;
    float sensor_xz[4];
    unsigned sensor_yaw[4],sensor_sector[4];
    int sensor_category[4],sensor_alert_request[4];
    /* GU terrain-only keep adaptation; see sight_unresolved, not full FU LOS. */
    unsigned terrain_keep_mask,sight_queries,sight_blocked_mask,sight_unavailable_mask;
    unsigned sight_unresolved,sight_requests[4];
    /* Normalized FU refresh state, not raw GU host action/category fields. */
    unsigned source_main,refreshes,refresh_skips,refresh_query;
    int refresh_delay;
    int alert[4];
    unsigned alert_unresolved,alert_deferred_mask,alert_suppressed_mask;
    /* FU byte4B9 and u16 navigation506 are independent. Species55's
     * initializer09D1B09C sets awareness1; set_target does not change it. */
    unsigned awareness_mode,navigation_kind;
} ShenAiInputs;
extern ShenAiInputs shen_m4_ai_inputs;
void shen_ai_reset(unsigned owner);
void shen_ai_update(unsigned base,void *obj,unsigned navigation_kind,unsigned source_action);
unsigned shen_ai_choose(void *obj,unsigned sequence);
void shen_ai_contact(unsigned owner,unsigned slot,unsigned object,int amount);
unsigned shen_ai_random(void *obj);
unsigned shen_ai_target_yaw(float x,float z,unsigned fallback);
#endif
