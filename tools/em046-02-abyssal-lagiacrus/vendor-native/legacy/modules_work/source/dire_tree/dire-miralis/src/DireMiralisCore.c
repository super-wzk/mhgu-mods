/* Original em075 phase control and visibility data for a Fatalis-host adapter.
 * This is a core library, NOT an engine-module entry or a combat plugin.
 * The caller provides the verified host services and original eligibility.
 * No synthetic animation clock, HP threshold or phase-rotation policy. */
#include "dire_phase.h"
#include "dire_visibility.h"
#include <string.h>

#define EXPORT __declspec(dllexport)
EXPORT unsigned dire_core_api(void) {return 1;}
EXPORT bool dire_step(DirePhase *state,unsigned action,DireServiceCall service,void *context) {
    return dire_phase_step(state,action,service,context);
}
EXPORT unsigned dire_mesh_snapshot(const uint8_t ranks[6],unsigned blink,uint32_t words[4]) {
    unsigned index=dire_visibility_index(ranks,blink);
    memcpy(words,dire_visible[index],sizeof dire_visible[index]);
    return index;
}
