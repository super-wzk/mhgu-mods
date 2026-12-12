#pragma once
#include <stdint.h>
extern uint32_t g_main_base;
#define MAIN_BASE g_main_base
#define MAIN(off) (MAIN_BASE + (uint32_t)(off))
#define FN(type, off) ((type)MAIN(off))
#define FIELD(T, p, off) (*(T *)((uint8_t *)(p) + (off)))
typedef uint32_t (*curMotion_t)(void *self);
#define curMotion FN(curMotion_t, 0xb0a00)          /* [0x90f994] */
typedef float (*speedFactor_t)(void *self);
#define speedFactor FN(speedFactor_t, 0xbe5d4)
#define REC_YAW     0x54    /* u16 yaw angle (stored as u32) */
typedef float (*sinf_t)(float);
#define sinf_gu FN(sinf_t, 0x13efde8)
#define cosf_gu FN(sinf_t, 0x13efdf4)
typedef void (*jointPos_t)(void *model, uint32_t joint, float *out);
#define jointPos FN(jointPos_t, 0xc1708)
typedef void (*applyPartsState_t)(void *self, int32_t state);
#define applyPartsState FN(applyPartsState_t, 0x72d34)
#define EN_GROUP_VIS 0x110    /* u32[16] mesh-group visibility bits (bit g, LSB first, 1 = drawn) */
#define EN_RECORD   0x1428   /* enemy record pointer (HP at rec+0x370) */
#define EN_ID       0xb5f0   /* set by setup 0x6fb14: id, +4 em number, +5 variant, +6 table index, +7 small */
