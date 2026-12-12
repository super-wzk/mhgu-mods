#ifndef LUCENT_HIT_RESOURCES_H
#define LUCENT_HIT_RESOURCES_H
#include "legacy_gu_segment.h"
typedef struct LucentHitResources LucentHitResources;
LS_API LucentHitResources *ls_hitres_open(const GuSegmentHost*);
/* 1 ready,0 pending,-1 error. No caller retries a failed native request. */
LS_API int ls_hitres_poll(LucentHitResources*);
LS_API int ls_hitres_get(LucentHitResources*,uint32_t *hts,uint8_t row[56]);
LS_API int ls_hitres_close(LucentHitResources*,uint32_t live_shells);
LS_API int ls_hitres_destroy(LucentHitResources*);
/* state,error,acquired,ready mask,get calls,release calls */
LS_API int ls_hitres_state(LucentHitResources*,uint32_t out[6]);
#endif
