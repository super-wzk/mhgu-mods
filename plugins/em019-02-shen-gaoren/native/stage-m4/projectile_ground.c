/* Original FU finite-candidate height policy, not GU's downward-only query.
 * Map geometry remains unchanged. Source table is stage012's load-time state;
 * its dynamic surface-attribute writers have not been exhaustively verified.
 * Do not use FU's uninitialized no-candidate stack word as a ground height. */
#include "../behavior-core/fu_stage_height.c"
#include "build/projectile-ground/stage12_height.h"
int shen_projectile_stage12_ground(const float *p,float unit,float *out) {
    if(!(unit>0) || !__builtin_isfinite(unit))return 0;
    float source[3]={p[0]/unit+7600.f,p[1]/unit,p[2]/unit+11600.f};
    struct shen_floor_result r;
    if(!shen_floor_query(&shen_stage12_floor,source,&r) || !__builtin_isfinite(r.height))return 0;
    *out=r.height*unit;return 1;
}
