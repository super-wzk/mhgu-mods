#ifndef LUCENT_HIT_RUNTIME_H
#define LUCENT_HIT_RUNTIME_H
#include "legacy_gu_shell.h"
typedef struct LucentHitRuntime LucentHitRuntime;
typedef int (*LucentHitFeedback)(void*,uint32_t,uint32_t,uint32_t,uint32_t);
/* Called on one serialized game thread. Native scan ordering belongs to the
 * caller: prepare AFTER normal manager reset/preparation, before16B15C;
 * finish AFTER the entire original16B15C returns, before next source step.
 * This owner does not advance the source or the native attack timer. */
LS_API LucentHitRuntime *ls_hits_open(const GuShellHost*,uint32_t owner,uint32_t hts,
    const uint8_t row[56],uint32_t task_bound,LucentHitFeedback,void*);
LS_API int ls_hits_prepare(LucentHitRuntime*,const LucentBattleAttack*,uint32_t count);
LS_API int ls_hits_finish(LucentHitRuntime*);
/* 1 fully closed,0 wait for original manager reset,-1 uncertain. */
LS_API int ls_hits_close(LucentHitRuntime*);
LS_API int ls_hits_destroy(LucentHitRuntime*);
/* live,created,closed,prepared scans,finished scans,contacts,fault,stopping */
LS_API int ls_hits_state(LucentHitRuntime*,uint32_t out[8]);
#endif
