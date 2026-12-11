#ifndef LUCENT_GU_SHELL_H
#define LUCENT_GU_SHELL_H
#include "legacy_gu_attack.h"
typedef struct GuShell GuShell;
typedef struct GuShellHost {
    GuSegmentHost engine;
    /* Synchronous guest storage, private to this module, not host-unit-manager
     * ownership. Allocation failure returns zero. Release only after teardown. */
    int (*allocate)(void*,uint32_t,uint32_t,uint32_t*);
    int (*release)(void*,uint32_t);
} GuShellHost;
/* Native uShellEnemy constructor/destructor; source session owns motion.
 * Not submitted to GU unit manager, so no second GU mover or native shell AI.
 * Only embedded attack joins hit manager via explicit register. Caller must
 * place sync/register and final contact in verified host scan boundaries.
 * Row bytes are copied into private guest storage. HTS must be loaded by GU.
 * Non-null handle may be quarantined after an uncertain native call failure. */
LS_API GuShell *ls_shell_open(const GuShellHost*,uint32_t owner,uint32_t hts,
    const uint8_t row[56],uint32_t object,uint32_t generation,uint32_t bound);
LS_API int ls_shell_sync(GuShell*,const LucentBattleAttack*);
LS_API int ls_shell_register(GuShell*);
LS_API int ls_shell_prepare(GuShell*);
LS_API int ls_shell_disarm(GuShell*);
LS_API int ls_shell_contact(GuShell*,uint32_t*);
/* 1 closed, 0 waiting for hit-list rebuild, -1 uncertain/quarantined. */
LS_API int ls_shell_close(GuShell*);
LS_API int ls_shell_destroy(GuShell*);
/* guest shell, source object, generation, constructed, quarantined, closed */
LS_API int ls_shell_state(GuShell*,uint32_t out[6]);
#endif
