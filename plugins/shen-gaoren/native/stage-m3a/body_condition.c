/* Only the three BODY hurt/push callsites are adapted. The camera's fourth
 * callsite is untouched. Source masks remain private; no record+3B4 writes. */
#include "body_resource.h"
#include "body_adapter.h"
#include "../stage-m1/event3_native.h"
extern unsigned shen_game_base;
#define BODY_MAIN shen_game_base
#define CF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
unsigned shen_body_condition_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned site=f->r[14]-BODY_MAIN-4,body=0;
    switch(site) {
    case 0x16c318:body=f->r[7];break;
    case 0x17d08c:case 0x17eb28:body=f->r[7]-44;break;
    default:return f->r[2];
    }
    unsigned owner=f->r[0];
    if(f->r[2]==BODY_MAIN+0xa3cb0 && shen_body_resource.owner==owner &&
       owner && shen_body_part(&shen_body_binding,owner,(void *)body)<8 &&
       CF(unsigned,owner,0x75cc)==shen_body_resource.resource &&
       CF(unsigned,owner,0x1428)==shen_body_resource.record) {
        f->r[0]=(shen_body_binding.mask&f->r[1])!=0;
        return f->r[14];
    }
    /* Displaced BLX r2: keep its target and link; the veneer already retains
     * core/VFP registers and flags, including the original stack arguments. */
    return f->r[2];
}
