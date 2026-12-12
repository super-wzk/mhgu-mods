#include "gu_shen_shell_attack.h"
unsigned shen_shell_continue(struct shen_shell_guard *, unsigned, unsigned);
/* Caller supplies a constructed, initially disarmed shell and working callbacks.
 * Only phase==2 opens the FU event descriptor window. Stage checks are per-target;
 * never turn a hunter's current area into a whole-shell enable/disable rule.
 * Callback failure is a GU setup fault, latched until destruction, not a FU rule.
 * The caller must enter the original kill chain on FAILED/STOPPED. The kill
 * override must latch life before original kill, including flag 0x2000 objects.
 * No animation, actor position/HP, timer, resource ID, or host AI is written.
 */
unsigned shen_shell_attack_update(struct shen_attack_window *s,
    struct shen_shell_guard *life, const struct shen_attack_input *in,
    const struct shen_attack_ops *ops, void *shell) {
    unsigned alive=shen_shell_continue(life, in->gu_flags,
                                       in->kill_requested || s->failed);
    unsigned wanted=alive && in->phase==2u && in->resource_ready;
    if (!wanted) {
        unsigned had_window=s->open;
        if (had_window) ops->disarm(shell);
        s->open=0;
        if (!alive) return SHEN_ATTACK_STOPPED;
        return had_window ? SHEN_ATTACK_DISARMED : SHEN_ATTACK_IDLE;
    }
    if (s->open) return SHEN_ATTACK_IDLE;
    if (!ops->arm(shell)) {
        ops->disarm(shell);
        s->failed=1;
        shen_shell_continue(life, in->gu_flags, 1);
        return SHEN_ATTACK_FAILED;
    }
    s->open=1;
    return SHEN_ATTACK_ARMED;
}
