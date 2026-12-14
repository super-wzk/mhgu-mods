/* The caller supplies WaterAbyssal's existing synchronous game-thread bridge.
 * This component does not install hooks, create actors or own guest memory. */
#ifndef CEADEUS_GU_H
#define CEADEUS_GU_H
#include "ceadeus_actions.h"
#include <stddef.h>

typedef uint32_t (*CeGuestCall)(void *context, uint32_t rva,
    const uint32_t *args, uint32_t nargs, const float *fp, uint32_t nfp,
    uint32_t *result);
typedef struct {
    CeGuestCall call;
    void *call_context;
    uintptr_t guest_base;
    uint32_t actor;
    CeActionState action;
    uint32_t failed, completed, pitch_hold, roll_hold, species;
    uint32_t turn_table;
    float lerp_start[3], lerp_end[3];
    float retreat_vector[3], retreat_remaining, retreat_previous;
    float saved_target[3], surface_ceiling;
    uint32_t surface_valid;
    CeService source_service;
    void *source_context;
} CeGu;

CE_API uint32_t ceadeus_gu_dispatch(CeGu *, uint32_t category, uint32_t action);
CE_API uint32_t ceadeus_gu_complete(CeGu *);
#endif
