/* GU-owned frame histories, serials, resources and body slots. Source field
 * transport is explicit; this does not implement contact or damage itself. */
#ifndef DIRE_COMBAT_NATIVE_H
#define DIRE_COMBAT_NATIVE_H
#include "dire_presentation_hits.h"
#include "dire_attack_extensions.h"
typedef bool (*DireNativeCall)(void *,unsigned,const unsigned *,unsigned,
                               const float *,unsigned,unsigned *);
typedef bool (*DireNativeWrite)(void *,unsigned,const void *,unsigned);
typedef struct {
    void *context; unsigned actor,record;
    DireNativeCall call; DireNativeWrite write;
} DireCombatNative;

static inline bool dire_combat_native_clear_body_slots(void *context) {
    const DireCombatNative *h=context;
    const uint8_t disabled=0;const uint16_t state=0;
    for(unsigned index=0;index<2;index++) {
        /* Source25A4190 clears BC5/C41 and CE4/CE5. GU carries active
         * at slot+5 and the mapped state at recordB0C/B0E. Do not call
         * GU7E084: it additionally resets the attack type byte to FF. */
        if(!h->write(h->context,h->record+0x998+0xb8*index+5,&disabled,1) ||
           !h->write(h->context,h->record+0xb0c+2*index,&state,2))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}

static inline bool dire_combat_native_service(void *context,unsigned api,
    unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,
    unsigned *result,float *float_result) {
    DireCombatNative *h=context;
    (void)c;(void)d;*float_result=0;
    if(api==DM_PRESENTATION_FRAME) {
        /* B0A60 is GU's presentation wrapper; B0A24 is dispatch history.
         * Both take an optional output POINTER as their third argument.
         * This adapter serves the108 body events only (all gates>=2).
         * Native loop-start0 differs from3U for frame0/1 on five idle clips;
         * those have no body events. Do not reuse this as a full ESQ gate. */
        unsigned args[]={h->actor,a,0};float fp[]={x,y};
        return h->call(h->context,0xb0a60,args,3,fp,2,result);
    }
    if(api==DM_FRAME) {
        unsigned args[]={h->actor,a,0};
        float fp[]={x,y};
        return h->call(h->context,0xb0a24,args,3,fp,2,result);
    }
    if(api==DM_ATTACK) {
        if(a>=2 || b>=sizeof dire_attack_extensions/sizeof *dire_attack_extensions)return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned args[]={h->actor,a,b,c};
        if(!h->call(h->context,0x7dc2c,args,4,NULL,0,result))return dmcap_false(__FILE__,__func__,__LINE__);
        /* Native attackEx may decline a window already elapsed after a
         * skipped animation step. That is a completed call, not transport
         * failure; never write extensions into the surviving old slot. */
        if(!*result)return true;
        const DireAttackExtension *e=dire_attack_extensions+b;
        unsigned slot=h->record+0x998+0xb8*a;
        return h->write(h->context,slot+0x64,&e->scalar25,4) &&
               h->write(h->context,slot+0x68,&e->scalar26,4) &&
               h->write(h->context,slot+0x57,e->tail,3);
    }
    return dmcap_false(__FILE__,__func__,__LINE__);
}
static inline bool dire_combat_native_presentation(DireCombatNative *h,unsigned clip) {
    return dire_presentation_hits_step(clip,dire_combat_native_service,h);
}
#endif
