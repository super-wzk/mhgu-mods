/* Handler attack transport shares the checked native body-slot path. */
#ifndef DIRE_ACTIONS_NATIVE_H
#define DIRE_ACTIONS_NATIVE_H
#include "dire_actions.h"
#include "dire_combat_native.h"
typedef struct {
    DireCombatNative *native;
    DireServiceCall other;
    void *context;
} DireActionNative;

static inline bool dire_action_native_call(void *context,unsigned api,
        unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,
        unsigned *result,float *float_result) {
    DireActionNative *host=context;
    if(api==DM_ATTACK || api==DM_ATTACK_EX)
        return dire_combat_native_service(host->native,DM_ATTACK,a,b,c,d,x,y,result,float_result);
    return host->other(host->context,api,a,b,c,d,x,y,result,float_result);
}
static inline bool dire_action_native_step(DireActionNative *host,DirePhase *state,
        unsigned category,unsigned action) {
    return dire_action_step(state,category,action,dire_action_native_call,host);
}
#endif
