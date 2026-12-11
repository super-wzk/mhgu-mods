#ifndef LUCENT_RESOURCE_BRIDGE_H
#define LUCENT_RESOURCE_BRIDGE_H
#include <stdint.h>
typedef int (*LrRead)(void*,uint32_t,void*,uint32_t);
typedef int (*LrWrite)(void*,uint32_t,const void*,uint32_t);
typedef int (*LrCall)(void*,uint32_t,const uint32_t*,uint32_t,uint32_t*);
typedef struct LrHost {
    uint32_t version,base,scratch; /* 0x100 bytes; separate from FxBridge scratch */
    void *context; LrRead read; LrWrite write; LrCall call;
} LrHost;
typedef struct LrResources LrResources;
enum { LR_NEW,LR_PENDING,LR_READY,LR_ERROR,LR_CLOSED };
enum { LR_IO=1,LR_TYPE=2,LR_DEPENDENCY=3,LR_REGISTRY=4,LR_CHANGED_MANAGER=5,
       LR_REENTRY=6,LR_UNCERTAIN_CALL=7 };
/* poll is serialized on the active game update thread with a bound Cpu.
 * 1=all dependency checks passed AND private PEL registered; 0=pending;
 * -1=error (inspect snapshot). This is NOT a GPU draw verification.
 * No model/PEL field is patched, and resource creation is exclusively native.
 */
#define LR_API __declspec(dllexport)
LR_API LrResources *lr_open(const LrHost*);
LR_API int lr_poll(LrResources*);
/* Only after all owned effects have run destruction callbacks, not just stop.
 * An engine-call transport failure may have executed: quarantine, don't retry.
 * Uncertain ownership deliberately retains resources until process teardown.
 */
LR_API int lr_close(LrResources*,uint32_t outstanding_effects);
LR_API int lr_snapshot(LrResources*,uint32_t out[16]);
/* Last dependency check: [id, guest address, expected, actual]. Expected
 * UINT32_MAX denotes nonzero; IDs and rule names are in dependency-checks.json.
 * Snapshot only; no guest calls and no probing after failure/cleanup. */
LR_API int lr_diagnostic(LrResources*,uint32_t out[4]);
/* Closed object only, no native calls. */
LR_API int lr_dispose(LrResources*);
#endif
