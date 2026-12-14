/* Offline Wii U JP v96 attack-FX assets; no scheduling or object stepping.
 * PEL list 2 fragment starts at 1300; reserve/check ids in the integration bank.
 * Use the existing GU PEL/object request and release interfaces.
 * EFL generators use the documented finite native adapter, not full parity.
 * Selected type5 layers retain original MOD/MRL and authored curves.
 * Finite generator/common flags still require rendering validation.
 */
#ifndef WATER_ABYSSAL_ATTACK_FX_H
#define WATER_ABYSSAL_ATTACK_FX_H
#include <stdint.h>
typedef struct { uint16_t source_code, pel_id; } AbyssalAttackFxResource;
static const AbyssalAttackFxResource abyssal_attack_fx_resources[] = {
    {0x0a2, 1300},
    {0x0a3, 1301},
    {0x0a6, 1302},
    {0x0c2, 1303},
    {0x050, 1304},
    {0x051, 1305},
    {0x058, 1306},
    {0x100, 1307},
    {0x101, 1308},
    {0x103, 1309},
    {0x130, 1310},
    {0x51f, 1311},
    {0x520, 1312},
};
#define ABYSSAL_ATTACK_FX_RESOURCE_COUNT 13
#define ABYSSAL_ATTACK_FX_0A2 1300
#define ABYSSAL_ATTACK_FX_0A3 1301
#define ABYSSAL_ATTACK_FX_0A6 1302
#define ABYSSAL_ATTACK_FX_0C2 1303
#define ABYSSAL_ATTACK_FX_050 1304
#define ABYSSAL_ATTACK_FX_051 1305
#define ABYSSAL_ATTACK_FX_058 1306
#define ABYSSAL_ATTACK_FX_100 1307
#define ABYSSAL_ATTACK_FX_101 1308
#define ABYSSAL_ATTACK_FX_103 1309
#define ABYSSAL_ATTACK_FX_130 1310
#define ABYSSAL_ATTACK_FX_51F 1311
#define ABYSSAL_ATTACK_FX_520 1312
#define ABYSSAL_ATTACK_FX_MOUTH 1311
#define ABYSSAL_ATTACK_FX_CLOSE 1312
/* 20D5618 code1: both 0A2/0A3, element masks from source table.
 * 20D62AC code2: 0A6; species69 code73: 0C4 (source joint142).
 * source00547/48: 050/051 plus their independent model object.
 * Direct model201: water\aafx\m201 (MOD+MRL), not a PEL EFL.
 * Original object transforms, repetition, material start/stop remain integration work.
 */
#define ABYSSAL_ATTACK_FX_DIRECT_MODEL "water\\aafx\\m201"
#define ABYSSAL_ATTACK_FX_PLAYER_VERIFIED 0
#endif
