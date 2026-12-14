#ifndef WATER_LBG_ROUND_STATE_H
#define WATER_LBG_ROUND_STATE_H
#include "water_lbg_phase.h"
typedef struct {
    WaterLbgPhase motion;
    uint32_t actor;
    unsigned config;
} WaterLbgNativeRound;
#endif
