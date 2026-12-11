#include "include/lucent_compat.h"
/* Keep the established attack adapter and supply the shell heading which its
 * source-owned movement needs. GU 16DA88 reads shell+FEC for owner kind2;
 * zero from construction otherwise makes every needle arrive from one angle. */
#include "include/legacy_stdlib.h"
#define ls_attack_sync ls_attack_sync_base
#include "include/legacy_gu_attack.inc"
#undef ls_attack_sync
extern int lucent_projectile_yaw(uint32_t object,uint32_t generation,uint32_t*out);
LS_API int ls_attack_sync(GuAttack*s,const LucentBattleAttack*q){
    uint32_t yaw;
    if(!s||!q||!lucent_projectile_yaw(q->object,q->generation,&yaw))return 0;
    if(!ls_attack_sync_base(s,q))return 0;
    return wr(s,s->shell+0xfec,&yaw,sizeof yaw);
}
