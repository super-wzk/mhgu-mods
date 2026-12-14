/* Synchronous1193FFC call scope. A GU shell keeps all native combat state;
 * the two camera requests inside that producer belong to its land owner.
 * Never infer scope from a persistent actor flag or a projectile's lifetime. */
#ifndef WATER_LBG_NATIVE_SCOPE_H
#define WATER_LBG_NATIVE_SCOPE_H
#include <stdint.h>
#include <stdbool.h>
static uint32_t water_lbg_native_shot_actor;
static inline bool water_lbg_native_camera_suppressed(uint32_t actor) {
    return actor && actor==water_lbg_native_shot_actor;
}
#endif
