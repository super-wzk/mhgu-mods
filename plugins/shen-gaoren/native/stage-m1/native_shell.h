#ifndef SHEN_NATIVE_SHELL_H
#define SHEN_NATIVE_SHELL_H
/* ARM32 AAPCS, MAIN-relative native addresses; all storage/code stays resident.
 * This module does not install patches, load ARC files, or implement FU logic. */
typedef unsigned int ShnU32;
typedef struct ShenNativeContext ShenNativeContext;
typedef struct {
    int (*setup)(void *user, void *shell, void *state,
                 const void *seed, ShnU32 seed_bytes);
    void (*move)(void *user, void *shell, void *state);
    void (*attack_tick)(void *user, void *attack, void *shell,
                        void *state, ShnU32 terminal);
    void (*kill)(void *user, void *shell, void *state);
    /* stage: 0 constructed, 1 native setup entered, 2 FU setup entered,
     * 3 setup succeeded. Must tolerate partial initialization. No freeing shell. */
    void (*destroy)(void *user, void *shell, void *state, ShnU32 stage);
    /* Before original shell slot11 registers active attacks. A disabled slot
     * is absent from the collision manager, so initial arming belongs here. */
    void (*prepare_collision)(void *user, void *shell, void *state);
    /* GU 179738: target-result processing has passed its rollback branch.
     * result/flags are native outcomes, NOT a report of final HP damage. */
    void (*target_result)(void *user, void *shell, void *state,
                          unsigned result, unsigned flags, void *target);
} ShenNativeOps;
typedef struct {
    ShnU32 main_base, private_id, seed_bytes, state_bytes;
    const char *param_name, *shell_name; /* resident, globally unique DTI names */
    const ShenNativeOps *ops;
    void *user;
} ShenNativeConfig;
typedef struct {
    void *owner;
    ShnU32 kind;
    float position[3], vector[3]; /* vector meaning is native caller supplied */
    ShnU32 angles[3];
    unsigned short field_3c, reserved;
    const void *seed;
    ShnU32 seed_bytes, flag;
} ShenNativeRequest;
typedef struct {
    ShnU32 params_live, params_deleted, shells_live, shells_deleted;
    ShnU32 setup_failed, requests, rejected;
} ShenNativeStats;
/* Packager saves/restores ALL GPRs, CPSR NZCV, VFP/FPSCR, including SP/LR.
 * r[15] is diagnostic only. Helpers return an absolute continuation PC.
 * AAPCS stack alignment is 8; packaging must not overwrite original stack args.
 * Patches 1/2 are single ARM branches to nearby veneers, NOT inline long jumps. */
typedef struct { ShnU32 r[16], cpsr; } ShenNativeHookFrame;
typedef struct {
    ShnU32 rva, bytes, expected[3];
    ShnU32 (*entry)(ShenNativeContext *, ShenNativeHookFrame *);
} ShenNativeHook;
enum { SHEN_NATIVE_HOOK_COUNT = 3, SHEN_NATIVE_STATE_MIN = 256 };
ShnU32 shen_native_context_size(void);
/* Before lazy DTI registration, permit ordinary engine requests to pass through. */
void shen_native_bootstrap(ShenNativeContext *,ShnU32 main_base);
/* Caller supplies zeroed, >=16-byte aligned, PERMANENT context storage.
 * Initialize once after original DTI constructors/relocations. No unregister. */
int shen_native_init(ShenNativeContext *, const ShenNativeConfig *);
const ShenNativeHook *shen_native_hooks(ShenNativeContext *);
/* Call only after all three original-site signatures and trampolines verified. */
void shen_native_hooks_ready(ShenNativeContext *, ShnU32 installed_mask);
ShnU32 shen_native_hook_gate(ShenNativeContext *, ShenNativeHookFrame *);
ShnU32 shen_native_hook_select(ShenNativeContext *, ShenNativeHookFrame *);
ShnU32 shen_native_hook_alloc_fail(ShenNativeContext *, ShenNativeHookFrame *);
ShnU32 shen_native_hook_target_result(ShenNativeContext *, ShenNativeHookFrame *);
/* find returns an owned native cache reference. No ARC loading or host swap.
 * adopt consumes ONE caller-owned reference on success, none on rejection.
 * NULL releases the private cache; already-bound shells retain their reference. */
int shen_native_family_find(ShenNativeContext *, ShnU32 path_hash);
int shen_native_family_adopt(ShenNativeContext *, void *owned_resource);
/* Same owner action/update context as original requests, serial, no recursion.
 * NULL means all created params/objects have already been disposed.
 * Success is BORROWED: manager owns shell; do not retain a bare pointer in FU.
 * Callbacks may request kill, never delete/register/tick the manager themselves. */
void *shen_native_post(ShenNativeContext *, const ShenNativeRequest *);
void shen_native_kill(void *shell);
#ifdef SHEN_AREA1_ROUTE
/* Development candidate only. Kill matching private shells before the owner
 * is freed/reused; manager still owns their eventual deletion. */
ShnU32 shen_native_retire_owner(ShenNativeContext *,void *owner);
#endif
void *shen_native_state(void *shell);
void shen_native_stats(const ShenNativeContext *, ShenNativeStats *);
#endif
