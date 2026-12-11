#ifndef LUCENT_GU_ATTACK_H
#define LUCENT_GU_ATTACK_H
#include "legacy_gu_segment.h"
#include "legacy_battle_attack.h"
typedef struct GuAttack GuAttack;
/* Caller supplies an independent constructed uShellEnemy, native HTS resource,
 * and GU HDS row71 conversion at row. No shared shell table IDs are allocated.
 * Shell storage must outlive this bridge, including pending-list teardown.
 * Source task scaling must be bound BEFORE open; power is source-final, so
 * this uses MhHitAtk::setup (168E98), not 4A2790's extra owner scaling. */
LS_API GuAttack *ls_attack_open(const GuSegmentHost*,uint32_t shell,uint32_t owner,
    uint32_t hts,uint32_t row,uint32_t source_object,uint32_t generation,
    uint32_t task_scaling_bound);
LS_API int ls_attack_sync(GuAttack*,const LucentBattleAttack*);
LS_API int ls_attack_register(GuAttack*);
/* Late insertion after normal native geometry prepass: exactly one type1001
 * shape, checked64-entry cache capacity, no native attack-clock update. */
LS_API int ls_attack_prepare(GuAttack*);
/* After full scan: inactive between scans, preserving the native hit ID.
 * Prevents a stale manager reference from advancing source-owned clocks. */
LS_API int ls_attack_disarm(GuAttack*);
/* Raw GU contact enum: caller must translate with source evidence. */
LS_API int ls_attack_contact(GuAttack*,uint32_t *contact);
/* 1 closed, 0 still linked (disarmed), -1 I/O/uncertain failure. Retriable
 * after manager rebuild. Never frees guest shell or resources still linked. */
LS_API int ls_attack_close(GuAttack*);
/* Same disarm/unlinked gate, but the native shell destructor will destroy the
 * embedded attack. Caller MUST then run that destructor before freeing shell. */
LS_API int ls_attack_release_to_shell(GuAttack*);
LS_API int ls_attack_destroy(GuAttack*);
/* Persistent uncertain I/O/native-call state, for the enclosing shell owner. */
LS_API int ls_attack_faulted(const GuAttack*);
#endif
