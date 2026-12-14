/* em075's actual status has no action-adjustment/fatigue table. Real3U
 *208649C loads em_status00.4dee8265; resource+A0 (status+3C) is NULL.
 *25ACF44->25A3F5C therefore returns without changing the actor. Do not run
 * a Fatalis action-cost table or misinterpret this as EMC cursor restore.
 * This is species/resource-specific, not a generic missing-data fallback. */
#ifndef DIRE_BATTLE_REQUEST_H
#define DIRE_BATTLE_REQUEST_H
static inline bool dire_battle_source_request(DireBattleCommand *q) {
    if(q->api!=0x25acf44)return dmcap_false(__FILE__,__func__,__LINE__);
    q->result=0;return true;
}
#endif
