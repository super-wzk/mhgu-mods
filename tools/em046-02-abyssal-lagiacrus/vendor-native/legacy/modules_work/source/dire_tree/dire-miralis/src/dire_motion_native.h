/* GU's retained layer1 player plus explicit source complementary weights.
 * Main motion/root cursor remains owned by the native model. */
#ifndef DIRE_MOTION_NATIVE_H
#define DIRE_MOTION_NATIVE_H
#include "dire_combat_native.h"
#include "dire_motion.h"
static inline bool dire_motion_native_weights(DireCombatNative *h,const DirePairedMotion *p) {
    if(!h->write(h->context,h->actor+0x4f8,&p->primary,4))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={h->actor},result=0;
    return h->call(h->context,0x53a454,args,1,&p->secondary,1,&result);
}
static inline bool dire_motion_native_pair(DireCombatNative *h,const DirePairedMotion *p,float rate) {
    unsigned args[]={h->actor,p->clip,0},result=0;
    float fp[]={0,(float)p->start,rate};
    if(!h->call(h->context,0x53a1c4,args,3,fp,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    return dire_motion_native_weights(h,p);
}
#endif
