/* Source2277520 resource ownership, carried by GU's actual model setter.
 * Tokens here are real GU resource objects, not source guest addresses.
 * 939DA4 owns skeletal allocation/rebinding; 887660 owns resource release.
 * Never substitute the material/effect dispatcher93B124 for the setter. */
#ifndef DIRE_ENGINE_MODEL_NATIVE_H
#define DIRE_ENGINE_MODEL_NATIVE_H
#include "dire_engine_model.h"

typedef struct {
    DireCombatNative *native;
    DireEngineRead read;
    void *read_context;
} DirePendingNative;

static inline bool dire_engine_model_native_poll(void *context,uint32_t resource,
        uint8_t *flags) {
    DirePendingNative *s=context;
    return s->read && s->read(s->read_context,resource+0x50,flags,1);
}
static inline bool dire_engine_model_native_bind(void *context,uint32_t resource,
        uint32_t *live) {
    DirePendingNative *s=context;
    unsigned args[]={s->native->actor,resource},result;
    /* The source gate re-reads its LIVE pending slot after this call. Do not
     * overwrite it with a cached token: callbacks may clear or replace it. */
    (void)live;
    return s->native->call(s->native->context,0x939da4,args,2,NULL,0,&result);
}
static inline bool dire_engine_model_native_release(void *context,uint32_t resource) {
    DirePendingNative *s=context;
    unsigned args[]={resource},result;
    return s->native->call(s->native->context,0x887660,args,1,NULL,0,&result);
}
static inline void dire_engine_model_native_attach(DirePendingSource *pending,
        DirePendingNative *transport,DireCombatNative *native,DireEngineRead read,
        void *read_context) {
    *transport=(DirePendingNative){native,read,read_context};
    pending->context=transport;
    pending->poll=dire_engine_model_native_poll;
    pending->bind=dire_engine_model_native_bind;
    pending->release=dire_engine_model_native_release;
}
#endif
