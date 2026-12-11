/* Independent intro build only. Original camera work always runs. */
.syntax unified
.arm
.fpu vfpv3-d16
.text
.global shen_intro_camera_update_hook
.type shen_intro_camera_update_hook,%function
shen_intro_camera_update_hook:
    push {r4,lr}
    mov r4,r0
    ldr ip,=0x21de34
    blx ip
    mov r0,r4
    bl shen_intro_camera_sampled
    pop {r4,pc}
.size shen_intro_camera_update_hook,.-shen_intro_camera_update_hook

.global shen_intro_camera_reset_hook
.type shen_intro_camera_reset_hook,%function
shen_intro_camera_reset_hook:
    push {r0-r4,lr}
    mov r1,lr
    bl shen_intro_camera_reset
    pop {r0-r4,lr}
    /* Displaced native prologue; continue the unmodified reset body. */
    push {r4-r6,lr}
    ldr ip,=0x21e958
    bx ip
.size shen_intro_camera_reset_hook,.-shen_intro_camera_reset_hook
