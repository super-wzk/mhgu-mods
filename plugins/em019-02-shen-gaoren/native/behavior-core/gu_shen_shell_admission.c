#include "gu_shen_shell_admission.h"
#define NONE (~0u)
unsigned shen_owned_init(struct shen_owned *s, unsigned shell, unsigned param) {
    if (!s || !param || shell==param) return 0;
    /* Only call on fresh, unowned guard storage; not a reset operation. */
    s->shell=shell; s->param=param; s->phase=SHEN_OWN_LOCAL; s->setup_ok=0;
    return 1;
}
unsigned shen_owned_setup_begin(struct shen_owned *s) {
    if (!s || s->phase!=SHEN_OWN_LOCAL || !s->shell) return 0;
    s->phase=SHEN_OWN_SETUP; s->setup_ok=0; return 1;
}
unsigned shen_owned_setup_observe(struct shen_owned *s, unsigned attached,
    unsigned result, unsigned flags, unsigned terminal) {
    unsigned state=flags&7u;
    if (!s || s->phase!=SHEN_OWN_SETUP) return 0;
    if (attached && attached!=s->param) {
        s->phase=SHEN_OWN_UNKNOWN; s->setup_ok=0; return 0;
    }
    s->phase=attached ? SHEN_OWN_TRANSFERRED : SHEN_OWN_LOCAL;
    s->setup_ok=attached && result==1u && !terminal && (state==1u || state==2u);
    return s->setup_ok;
}
static unsigned reject(struct shen_admission_plan *p, unsigned reason) {
    p->reason=reason; return reason;
}
unsigned shen_admission_check(const struct shen_admission_view *v, unsigned shell,
    struct shen_admission_plan *p) {
    unsigned j, first=NONE;
    if (!p) return SHEN_ADMIT_ARGUMENT;
    p->reason=SHEN_ADMIT_ARGUMENT; p->category=NONE; p->slot=NONE;
    p->mask_lo=0; p->mask_hi=0;
    if (!v || !shell) return p->reason;
    if (v->shell!=shell || v->terminal || ((v->gu_flags&7u)!=1u && (v->gu_flags&7u)!=2u))
        return reject(p,SHEN_ADMIT_STATE);
    if (v->profile_verified!=1u) return reject(p,SHEN_ADMIT_PROFILE);
    if (v->serialized!=1u) return reject(p,SHEN_ADMIT_CONTEXT);
    if (v->retirement_verified!=1u) return reject(p,SHEN_ADMIT_RETIREMENT);
    if (v->resources_verified!=1u) return reject(p,SHEN_ADMIT_RESOURCES);
    /* The only currently evidenced class pair. A future custom vtable requires
     * its own audited dispatch contract; unknown classes are not admitted. */
    if (v->shell_vtable!=0x175b268u || v->manager_vtable!=0x1754d64u)
        return reject(p,SHEN_ADMIT_CLASS);
    if (v->line!=18u && v->line!=19u) return reject(p,SHEN_ADMIT_LINE);
    p->mask_lo=v->mask_lo|0x20u; p->mask_hi=v->mask_hi;
    for (j=0;j<64u;j++) {
        unsigned bits=j<32u ? p->mask_lo : p->mask_hi;
        const struct shen_category_view *c=&v->categories[j];
        if (!(bits & (1u<<(j&31u)))) continue;
        p->category=j;
        if (c->destroys) return reject(p,SHEN_ADMIT_OWNING_CATEGORY);
        if (!c->data || c->count>c->capacity)
            return reject(p,SHEN_ADMIT_CATEGORY_STORAGE);
        if (c->count==c->capacity) return reject(p,SHEN_ADMIT_CATEGORY_FULL);
    }
    p->category=NONE;
    for (j=0;j<144u;j++) {
        if (v->slots[j]==shell) return reject(p,SHEN_ADMIT_DUPLICATE);
        if (!v->slots[j] && first==NONE) first=j;
    }
    if (first==NONE) return reject(p,SHEN_ADMIT_NO_SLOT);
    p->slot=first; return reject(p,SHEN_ADMIT_OK);
}
unsigned shen_owned_registration_begin(struct shen_owned *s,
    const struct shen_admission_view *v, struct shen_admission_plan *p) {
    unsigned result;
    if (!p) return SHEN_ADMIT_ARGUMENT;
    if (!s || s->phase!=SHEN_OWN_TRANSFERRED || !s->setup_ok ||
        !v || v->attached_param!=s->param) {
        p->reason=SHEN_ADMIT_STATE; p->category=NONE; p->slot=NONE;
        p->mask_lo=0; p->mask_hi=0; return p->reason;
    }
    result=shen_admission_check(v,s->shell,p);
    if (result==SHEN_ADMIT_OK) s->phase=SHEN_OWN_REGISTERING;
    return result;
}
unsigned shen_owned_registration_observe(struct shen_owned *s, unsigned line,
    unsigned categories, unsigned slot_pointer) {
    if (!s || s->phase!=SHEN_OWN_REGISTERING) return 0;
    if (line!=1u || categories!=1u || slot_pointer!=s->shell) return 0;
    s->phase=SHEN_OWN_MANAGED; return 1;
}
unsigned shen_owned_abort(struct shen_owned *s, const struct shen_cleanup_ops *ops) {
    unsigned shell, param, local;
    if (!s) return SHEN_CLEAN_ARGUMENT;
    if (s->phase==SHEN_OWN_CLEANED) return SHEN_CLEAN_ALREADY;
    if (s->phase!=SHEN_OWN_LOCAL && s->phase!=SHEN_OWN_TRANSFERRED)
        return SHEN_CLEAN_FORBIDDEN;
    local=s->phase==SHEN_OWN_LOCAL;
    if (!ops || (s->shell && !ops->delete_shell) || (local && !ops->delete_param))
        return SHEN_CLEAN_ARGUMENT;
    shell=s->shell; param=s->param;
    /* Close before callbacks, including synchronous reentry from destructor. */
    s->phase=SHEN_OWN_CLEANED; s->setup_ok=0; s->shell=0; s->param=0;
    if (shell) ops->delete_shell(shell);
    if (local) ops->delete_param(param);
    return SHEN_CLEAN_DONE;
}
