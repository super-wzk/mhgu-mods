/* Developer GU adapter. No FU scheduling, target filtering or damage policy. */
#ifndef GU_SHEN_SHELL_ATTACK_H
#define GU_SHEN_SHELL_ATTACK_H
struct shen_shell_guard;
struct shen_attack_window { unsigned open, failed; };
struct shen_attack_input {
    unsigned gu_flags, kill_requested, phase, resource_ready;
};
struct shen_attack_ops {
    /* arm: call original slot80 once, then return actual slot0 enabled byte. */
    unsigned (*arm)(void *shell);
    void (*disarm)(void *shell);
};
enum shen_attack_result { SHEN_ATTACK_IDLE, SHEN_ATTACK_ARMED,
    SHEN_ATTACK_DISARMED, SHEN_ATTACK_STOPPED, SHEN_ATTACK_FAILED };
unsigned shen_shell_attack_update(struct shen_attack_window *s,
    struct shen_shell_guard *life, const struct shen_attack_input *in,
    const struct shen_attack_ops *ops, void *shell);
#endif
