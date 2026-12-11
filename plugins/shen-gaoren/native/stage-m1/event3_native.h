#ifndef SHEN_EVENT3_NATIVE_H
#define SHEN_EVENT3_NATIVE_H
#include "native_shell.h"
#include "event3_runtime.h"
typedef struct { unsigned kind, variant, angle90, yaw_offset; } ShenEventRequest;
typedef struct {
    unsigned sequence, kind, shell, owner, phase, reason, moves, descriptor_calls;
    unsigned armed, power, native_enabled;
    float position[3],previous[3];
    unsigned hit_result,hit_flags,hit_target,state88,step89,hit16,hit_requests,hit_dispatches;
} ShenEventNativeLog;
typedef struct {
    unsigned main_base;
    ShenNativeContext *native;
    /* Explicit DEBUG scheduling: one flight step per positive shell move;
     * one descriptor step per positive pre-collision pass. Not FU frequency. */
    unsigned debug_cadence;
    float world_unit, model_unit, fu_owner_multiplier;
    unsigned log_head, log_count, log_sequence, log_dropped;
    ShenEventNativeLog logs[64];
} ShenEventNative;
enum { SHEN_EVENT_DEBUG_GU_PASSES=1 };
const ShenNativeOps *shen_event3_native_ops(void);
int shen_event3_native_emit(void *,void *,const ShenEventRequest *);
unsigned shen_event3_native_state_size(void);
unsigned shen_event3_native_log_pop(ShenEventNative *,ShenEventNativeLog *,unsigned);
#endif
