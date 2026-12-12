#ifndef SHEN_HOOK_BASE
#define SHEN_HOOK_BASE 0x200000
#endif
.syntax unified
.arm
.text
.macro save
 push {r0-r3,r12,lr}
 vpush {d0-d7}
.endm
.macro restore
 vpop {d0-d7}
 pop {r0-r3,r12,lr}
.endm
.global shen_projectile_ready_hook
shen_projectile_ready_hook:
 push {r4,lr}
 mov r4,r0
 adr lr,1f
 push {r4,r5,fp,lr}
 ldr pc,2f
1:
 save
 mov r0,r4
 bl shen_projectile_native_ready
 restore
 pop {r4,pc}
2: .word (SHEN_HOOK_BASE+0x43d6c)

.macro retired name,resume
.global \name
\name:
 save
 bl shen_projectile_visual_retired
 restore
 push {r4,lr}
 adr lr,1f
 push {r4,lr}
 ldr pc,2f
1:
 save
 bl shen_projectile_retired_complete
 restore
 pop {r4,pc}
2: .word \resume
.endm
retired shen_projectile_parent_hook,(SHEN_HOOK_BASE+0x42020)
retired shen_projectile_child_hook,(SHEN_HOOK_BASE+0x43c80)

.global shen_projectile_draw_hook
shen_projectile_draw_hook:
 save
 bl shen_projectile_render_prepare
 cmp r0,#2
 restore
 bxeq lr
 ldrb r3,[r0,#0x46]
 ldr pc,1f
1: .word (SHEN_HOOK_BASE+0xa956dc)

.global shen_projectile_matrix_hook
shen_projectile_matrix_hook:
 save
 bl shen_projectile_render_matrix
 cmp r0,#0
 restore
 bxne lr
 push {r4-r11,lr}
 ldr pc,1f
1: .word (SHEN_HOOK_BASE+0xa6d3b8)

.global shen_projectile_uv_hook
shen_projectile_uv_hook:
 save
 mov r0,r9
 mov r1,r6
 bl shen_projectile_render_uv
 restore
 ldr pc,1f
1: .word (SHEN_HOOK_BASE+0xc90380)
