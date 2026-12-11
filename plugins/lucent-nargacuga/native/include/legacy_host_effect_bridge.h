/* GU 1.4 native effect calls. No installation or game process control here.
 * Caller must serialize calls on the game update thread and invalidate objects
 * BEFORE 004201C destroys them. After original child 043D68 returns, call
 * fx_ready with its parent (child+374), before the first child update.
 * Version 2 requires guard_installed bits 0 (destructor) and 1 (ready callback).
 * scratch is 0x200 guest bytes, outside the native callee's stack.
 * All fn addresses and guest pointers are absolute in the caller's address space.
 */
#include "legacy_presentation_service.h"
typedef int (*FxRead)(void*,uint32_t,void*,uint32_t);
typedef int (*FxWrite)(void*,uint32_t,const void*,uint32_t);
typedef int (*FxCall)(void*,uint32_t,const uint32_t*,uint32_t,uint32_t*);
typedef struct FxHost {
    uint32_t version,base,owner,pel,tied,scratch,guard_installed;
    void *context;
    FxRead read;FxWrite write;FxCall call;
} FxHost;
typedef struct FxBridge FxBridge;
#define FX_API __declspec(dllexport)
FX_API FxBridge *fx_open(const FxHost*);
FX_API int fx_event(void*,const LucentPresentation*,uint32_t*);
/* Object destructor guard: removes pointer ownership; never dereferences p. */
FX_API void fx_retiring(FxBridge*,uint32_t p);
FX_API int fx_ready(FxBridge*,uint32_t p);
FX_API int fx_close(FxBridge*);
FX_API int fx_counts(FxBridge*,uint32_t out[6]);
