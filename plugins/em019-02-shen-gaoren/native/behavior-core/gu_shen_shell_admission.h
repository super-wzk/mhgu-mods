/* Historical manual-registration experiment. Stage1 now uses the complete
 * original GU request/kill/manager-destruction path. This snapshot preflight is
 * NOT the runtime admission API; retirement_verified must not be fabricated or
 * used to demand proof of all native scheduler synchronization. Its original
 * tests remain historical evidence, not installation requirements.
 */
/* Development-only GU admission contract; not a FU AI or scheduler rule.
 * All addresses are 32-bit ARM addresses. Snapshots must be freshly collected
 * in the same serialized engine operation as registration. This module does
 * not establish serialization or verify runtime scheduling on the caller's behalf.
 */
#ifndef GU_SHEN_SHELL_ADMISSION_H
#define GU_SHEN_SHELL_ADMISSION_H
struct shen_category_view { unsigned count, capacity, data, destroys; };
struct shen_admission_view {
    unsigned profile_verified, serialized, retirement_verified, resources_verified;
    unsigned shell_vtable, manager_vtable, line, mask_lo, mask_hi;
    unsigned shell, gu_flags, terminal, attached_param;
    struct shen_category_view categories[64];
    unsigned slots[144];
};
enum shen_admission_result {
    SHEN_ADMIT_OK, SHEN_ADMIT_ARGUMENT, SHEN_ADMIT_STATE,
    SHEN_ADMIT_PROFILE, SHEN_ADMIT_CONTEXT, SHEN_ADMIT_RETIREMENT,
    SHEN_ADMIT_RESOURCES, SHEN_ADMIT_CLASS, SHEN_ADMIT_LINE,
    SHEN_ADMIT_OWNING_CATEGORY, SHEN_ADMIT_CATEGORY_STORAGE,
    SHEN_ADMIT_CATEGORY_FULL, SHEN_ADMIT_DUPLICATE, SHEN_ADMIT_NO_SLOT
};
struct shen_admission_plan { unsigned reason, category, slot, mask_lo, mask_hi; };
enum shen_owned_phase {
    SHEN_OWN_LOCAL=1, SHEN_OWN_TRANSFERRED, SHEN_OWN_REGISTERING,
    SHEN_OWN_MANAGED, SHEN_OWN_CLEANED, SHEN_OWN_SETUP, SHEN_OWN_UNKNOWN
};
struct shen_owned {
    unsigned shell, param, phase, setup_ok;
};
struct shen_cleanup_ops {
    /* delete_shell must release any attached param through its GU destructor.
     * Both callbacks are void, synchronous, and must not throw/longjmp. */
    void (*delete_shell)(unsigned shell);
    void (*delete_param)(unsigned param);
};
enum shen_cleanup_result { SHEN_CLEAN_DONE, SHEN_CLEAN_ALREADY,
    SHEN_CLEAN_FORBIDDEN, SHEN_CLEAN_ARGUMENT };
unsigned shen_owned_init(struct shen_owned *, unsigned shell, unsigned param);
unsigned shen_owned_setup_begin(struct shen_owned *);
/* Observe +136C immediately after setup, before any cleanup. A setup-time
 * kill override must already maintain the existing terminal latch. */
unsigned shen_owned_setup_observe(struct shen_owned *, unsigned attached_param,
    unsigned setup_return, unsigned gu_flags, unsigned terminal);
unsigned shen_admission_check(const struct shen_admission_view *, unsigned shell,
    struct shen_admission_plan *);
/* On success, guard enters REGISTERING before caller invokes either original
 * registration helper. A failed/partial registration cannot use abort cleanup. */
unsigned shen_owned_registration_begin(struct shen_owned *,
    const struct shen_admission_view *, struct shen_admission_plan *);
/* Evidence must be collected after both original helpers in the same operation.
 * Checking their return codes alone is insufficient. Any incomplete observation
 * leaves REGISTERING; no speculative rollback or direct deletion follows. */
unsigned shen_owned_registration_observe(struct shen_owned *, unsigned in_line,
    unsigned in_all_categories, unsigned actual_slot_pointer);
unsigned shen_owned_abort(struct shen_owned *, const struct shen_cleanup_ops *);
#endif
