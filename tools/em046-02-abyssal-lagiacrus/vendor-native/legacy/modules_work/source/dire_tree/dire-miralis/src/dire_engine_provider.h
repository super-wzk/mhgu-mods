/* Provider ABI for the Host-owned source actor. READY means that the actual
 * source common-reset/quest/service inputs have been supplied, not merely
 * that native model resources exist. No production provider is fabricated.
 *
 * Async PENDING retains the same constructed actor and any provider-owned
 * progress. The native lifecycle retries this callback without replaying the
 * native initializer. Source capture/species/spawn/frame begin only at READY.
 * REJECTED stops this source actor; native destruction still runs and source
 * pending-model ownership is released. A legacy bool false remains REJECTED.
 */
#ifndef DIRE_ENGINE_PROVIDER_H
#define DIRE_ENGINE_PROVIDER_H
#include "dire_engine_owner.h"
typedef bool (*DireEnginePrepare)(void *,const DireCombatNative *,unsigned,DireEngineOwner *);
typedef enum {
    DIRE_PREPARE_REJECTED=-1,DIRE_PREPARE_PENDING=0,DIRE_PREPARE_READY=1
} DireEnginePrepareResult;
typedef DireEnginePrepareResult (*DireEnginePrepareAsync)(void *,const DireCombatNative *,
        unsigned,DireEngineOwner *);
typedef void (*DireEngineProviderInstall)(DireEnginePrepare,void *);
typedef void (*DireEngineProviderAsyncInstall)(DireEnginePrepareAsync,void *);
#endif
