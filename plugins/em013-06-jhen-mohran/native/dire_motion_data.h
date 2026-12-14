/* Original em07564B turn tables; header16 + recipes3*16. */
#ifndef DIRE_MOTION_DATA_H
#define DIRE_MOTION_DATA_H
#include <stdint.h>
typedef struct {uint16_t clip,pad;float blend,start;uint32_t flags;} DireMotionRecipe;
typedef struct {float begin,end,small_end;uint16_t angle,small_angle;DireMotionRecipe recipes[3];} DireTurnTable;
static const DireTurnTable dire_turn_tables[]={
{0x1.a000000000000p+4f,0x1.5800000000000p+7f,0x0.0p+0f,10923,0,{{0,0,0x0.0p+0f,0x0.0p+0f,0u},{9,0,0x1.e000000000000p+5f,0x0.0p+0f,1u},{10,0,0x1.e000000000000p+5f,0x0.0p+0f,1u}}},
{0x1.6800000000000p+6f,0x1.2c00000000000p+7f,0x0.0p+0f,16384,0,{{0,0,0x0.0p+0f,0x0.0p+0f,0u},{11,0,0x1.e000000000000p+5f,0x0.0p+0f,1u},{12,0,0x1.e000000000000p+5f,0x0.0p+0f,1u}}},
{0x1.e000000000000p+5f,0x1.2c00000000000p+7f,0x0.0p+0f,16384,0,{{0,0,0x0.0p+0f,0x0.0p+0f,0u},{14,0,0x1.e000000000000p+5f,0x0.0p+0f,1u},{15,0,0x1.e000000000000p+5f,0x0.0p+0f,1u}}},
{0x1.e000000000000p+5f,0x1.9000000000000p+6f,0x0.0p+0f,8192,0,{{0,0,0x0.0p+0f,0x0.0p+0f,0u},{22,0,0x1.e000000000000p+5f,0x0.0p+0f,1u},{23,0,0x1.e000000000000p+5f,0x0.0p+0f,1u}}},
};
static const uint32_t dire_turn_source_ids[]={268745624u,268745688u,268745752u,268745816u};
#endif
