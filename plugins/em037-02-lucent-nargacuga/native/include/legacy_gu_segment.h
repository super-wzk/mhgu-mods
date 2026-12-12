#ifndef LUCENT_GU_SEGMENT_H
#define LUCENT_GU_SEGMENT_H
#include <stdint.h>
#define LS_API __declspec(dllexport)
typedef struct GuSegmentHost {
    uint32_t version,base,scratch,scratch_bytes,busy;
    void *context;
    int (*read)(void*,uint32_t,void*,uint32_t);
    int (*write)(void*,uint32_t,const void*,uint32_t);
    int (*call)(void*,uint32_t,const uint32_t*,uint32_t,uint32_t*);
} GuSegmentHost;
typedef struct GuSegmentQuery {
    float start[3],end[3];
    uint32_t area,mask,flags;
} GuSegmentQuery;
typedef struct GuSegmentResult {
    uint32_t object_mask;
    float point[4];
    uint8_t info[48];
} GuSegmentResult;
/* Host transport only. Neither mask nor info is a source collision category.
 * Caller owns scratch and serializes on an active game-thread Cpu binding.
 * Result is committed only after all native calls and reads succeed. */
LS_API int ls_segment(GuSegmentHost*,const GuSegmentQuery*,GuSegmentResult*);
/* Explicit manager for privately owned collision resources. No global swap. */
LS_API int ls_segment_at_manager(GuSegmentHost*,uint32_t,const GuSegmentQuery*,GuSegmentResult*);
#endif
