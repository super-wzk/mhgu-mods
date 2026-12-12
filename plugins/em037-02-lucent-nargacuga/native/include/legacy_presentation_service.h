/* Native-endian service ABI. Tokens are adapter-owned, never guest pointers. */
#include <stdint.h>
typedef struct LucentPresentation {
    uint32_t version,operation,tick,source_object,generation,effect_id,token;
    float position[3];
    uint32_t angles[3];
    uint32_t source_effect_flags;
} LucentPresentation;
/* operation 1=create, 2=move, 3=hard stop. accepted=0 is valid only for create.
 * Return 0 is a service failure. Callback must not call back into this VM. */
typedef int (*LucentPresentationFn)(void*,const LucentPresentation*,uint32_t *accepted);
