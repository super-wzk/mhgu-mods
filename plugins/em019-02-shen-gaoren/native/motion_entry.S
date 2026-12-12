.syntax unified
.arm
.text
.align 2
.global shen_sdk_motion_entry
.hidden shen_sdk_motion_entry
.type shen_sdk_motion_entry,%function
shen_sdk_motion_entry:
    push {r0-r4, lr}
    mov r0, lr
    bl shen_sdk_motion_return
    cmp r0, #0
    pop {r0-r4, lr}
    bne shen_sdk_motion
    b shen_sdk_original_motion
.size shen_sdk_motion_entry, .-shen_sdk_motion_entry

/* Replay the last argument move before GU's BL and supply its return offset.
 * LR is available as scratch here because the displaced BL overwrites it. */
.macro SHEN_PART_CALL name, dest, source, site
.global \name
.hidden \name
.type \name,%function
\name:
    mov \dest, \source
    ldr lr, =(\site + 4)
    b shen_sdk_part_entry
.size \name, .-\name
.endm
SHEN_PART_CALL shen_sdk_part_171b70, r3, sb, 0x171b70
SHEN_PART_CALL shen_sdk_part_1733b8, r3, fp, 0x1733b8
SHEN_PART_CALL shen_sdk_part_174208, r3, r7, 0x174208
SHEN_PART_CALL shen_sdk_part_175300, r3, fp, 0x175300
SHEN_PART_CALL shen_sdk_part_17777c, r0, r5, 0x17777c
.ltorg

.type shen_sdk_part_entry,%function
shen_sdk_part_entry:
    sub sp, sp, #72
    stmia sp, {r0-r12}
    add ip, sp, #72
    str ip, [sp, #52]
    mov r0, sp
    mov r1, lr
    bl shen_sdk_part_damage
    ldr lr, [sp, #56]
    add sp, sp, #72
    bx lr
.size shen_sdk_part_entry, .-shen_sdk_part_entry

/* Resume after the two overwritten instructions. The original CMP feeds the
 * adjacent BEQ and must therefore be replayed after the C call. */
.global shen_sdk_reaction_entry
.hidden shen_sdk_reaction_entry
.type shen_sdk_reaction_entry,%function
shen_sdk_reaction_entry:
    ldrh r1, [r0, r1]
    push {r0-r3, ip, lr}
    mov r0, r4
    bl shen_sdk_reaction
    sub sp, sp, #8
    str r0, [sp]
    add sp, sp, #8
    pop {r0-r3, ip, lr}
    cmp r1, #0
    ldr pc, [sp, #-32]
.size shen_sdk_reaction_entry, .-shen_sdk_reaction_entry

.global shen_sdk_timeout_entry
.hidden shen_sdk_timeout_entry
.type shen_sdk_timeout_entry,%function
shen_sdk_timeout_entry:
    push {r1-r4, ip, lr}
    mov r0, r4
    bl shen_sdk_timeout
    str r0, [sp, #-4]
    ldr r1, [sp, #-4]
    and r0, r1, #0xff
    cmp r0, #0x68
    moveq r0, #1
    movne r0, #0
    strb r0, [r4, #0x52]
    pop {r1-r4, ip, lr}
    ldr pc, [sp, #-28]

.global shen_sdk_corpse_entry
.hidden shen_sdk_corpse_entry
.type shen_sdk_corpse_entry,%function
shen_sdk_corpse_entry:
    push {r4, lr}
    bl shen_sdk_corpse
    pop {r4, lr}
    push {r0-r2, lr}
    bl shen_sdk_corpse_continue
    str r0, [sp, #-4]
    pop {r0-r2, lr}
    ldr pc, [sp, #-20]

.macro SHEN_INTERIOR name, helper
.global \name
.hidden \name
.type \name,%function
\name:
    sub sp, sp, #72
    stmia sp, {r0-r12}
    add r0, sp, #72
    str r0, [sp, #52]
    str lr, [sp, #56]
    mrs r0, apsr
    str r0, [sp, #64]
    vpush {d0-d15}
    vmrs r0, fpscr
    push {r0, r1}
    mov r0, #0
    add r1, sp, #136
    bl \helper
    str r0, [sp, #204]
    pop {r0, r1}
    vmsr fpscr, r0
    vpop {d0-d15}
    ldr r0, [sp, #64]
    msr APSR_nzcvqg, r0
    ldr lr, [sp, #56]
    ldmia sp, {r0-r12}
    add sp, sp, #72
    ldr pc, [sp, #-4]
.size \name, .-\name
.endm
SHEN_INTERIOR shen_hp_hit_entry, shen_sdk_hp_hit
SHEN_INTERIOR shen_hp_poison_entry, shen_sdk_hp_poison
SHEN_INTERIOR shen_body_damage_entry, shen_sdk_body_damage
SHEN_INTERIOR shen_body_condition_entry, shen_body_condition_hook
SHEN_INTERIOR shen_foot_result_entry, shen_sdk_foot_result

.global shen_castle_hud_entry
.hidden shen_castle_hud_entry
.type shen_castle_hud_entry,%function
shen_castle_hud_entry:
    push {r1-r3, ip, lr}
    sub sp, sp, #68
    stmia sp, {r0-r3}
    mov r0, #0
    mov r1, sp
    bl shen_castle_hud_hook
    ldr r0, [sp]
    add sp, sp, #68
    pop {r1-r3, ip, pc}

SHEN_INTERIOR shen_castle_rows_entry, shen_sdk_castle_rows
SHEN_INTERIOR shen_castle_detail_entry, shen_sdk_castle_detail
SHEN_INTERIOR shen_castle_items_entry, shen_sdk_castle_items
