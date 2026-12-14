/* GU shell-owned collision slots and swept endpoints. The caller must bind
 * the private shell054 HDS/HTS through native shell resource construction.
 * No request/vtable is hand-built; this does not create a donor projectile.
 */
#ifndef DIRE_SHELL054_NATIVE_H
#define DIRE_SHELL054_NATIVE_H
#include "dire_shell054.h"
#include "dire_combat_native.h"
static inline bool dire_shell054_native_arm(DireCombatNative *h,unsigned shell,unsigned kind,unsigned serial) {
    if(kind>=4)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={shell,0,dire_shell054_hit_rows[kind],UINT32_MAX,0x1f,2,serial},result;
    float scale=1.0f; /* Source280A744/27AE81C, not the monster's model scale. */
    return h->call(h->context,0x4a2790,args,7,&scale,1,&result);
}
static inline bool dire_shell054_native_clear(DireCombatNative *h,unsigned shell) {
    unsigned args[]={shell,0},result;
    return h->call(h->context,0x4a2a50,args,2,NULL,0,&result);
}
/* Source21279A0's1001 uses record30 and record60. Restore BOTH after native
 * st003/uShellEnemy's frame snapshot; writing only in motion is overwritten.
 * This is called before native collider shape evaluation, not on rendering.
 */
static inline bool dire_shell054_native_endpoints(DireCombatNative *h,unsigned shell,const DireShell054Flight *s) {
    return h->write(h->context,shell+0x40,s->position,12) &&
           h->write(h->context,shell+0x1000,s->previous,12);
}
#endif
