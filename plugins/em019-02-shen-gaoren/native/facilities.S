/* Relocated 002 fortress facility continuations. */
.syntax unified
.arm
.fpu vfpv3-d16
.text
.macro SHEN_ADDR reg, offset
    ldr \reg, 1f
0:  ldr \reg, [pc, \reg]
    b 2f
    .align 2
1:  .word shen_game_base - (0b + 8)
2:  movw ip, #:lower16:\offset
    movt ip, #:upper16:\offset
    add \reg, \reg, ip
.endm
.macro SHEN_IP offset
    push {r0, lr}
    SHEN_ADDR r0, \offset
    mov ip, r0
    pop {r0, lr}
.endm
.macro SHEN_JUMP offset
    push {r0, ip}
    SHEN_ADDR r0, \offset
    str r0, [sp, #-4]
    pop {r0, ip}
    ldr pc, [sp, #-12]
.endm
.macro SHEN_CALL offset
    SHEN_IP \offset
    blx ip
.endm
.global shen_facility_init_tramp
.align 2
shen_facility_init_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_init_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    SHEN_JUMP 0x534c
.Lshen_facility_init_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    SHEN_JUMP 0x5a20
.ltorg
.global shen_facility_tick_tramp
.align 2
shen_facility_tick_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_tick_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    SHEN_JUMP 0x5370
.Lshen_facility_tick_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    SHEN_JUMP 0x5a28
.ltorg
.global shen_facility_spear_resource_tramp
.align 2
shen_facility_spear_resource_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_spear_resource_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    cmp r0, #2
    bne .Lshen_facility_spear_resource_replay
    ldr r0, [r8, #0x10]
    add r1, r0, #3
    mov r0, r5
    SHEN_IP 0x4a2f14
    blx r12
    ldr r2, [r8, #0x10]
    adr r1, .Lshen_facility_spear_resource_ids
    add r1, r1, r2, lsl #1
    ldrh r1, [r1]
    SHEN_JUMP 0x492b6c
.Lshen_facility_spear_resource_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
.Lshen_facility_spear_resource_replay:
    sub r0, r0, #10
    .inst 0xe3500011
    SHEN_JUMP 0x492ab8
.ltorg
.Lshen_facility_spear_resource_ids:
    .hword 0xd405, 0xd41a, 0xd41e, 0xd430
.global shen_facility_ballista_a_tramp
.align 2
shen_facility_ballista_a_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_ballista_a_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    cmp r0, #2
    moveq r0, #26
    sub r0, r0, #9
    .inst 0xe3500012
    SHEN_JUMP 0x4940e8
.Lshen_facility_ballista_a_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    sub r0, r0, #9
    .inst 0xe3500012
    SHEN_JUMP 0x4940e8
.ltorg
.global shen_facility_ballista_b_tramp
.align 2
shen_facility_ballista_b_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_ballista_b_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    cmp r0, #2
    moveq r0, #26
    sub r0, r0, #9
    .inst 0xe3500012
    SHEN_JUMP 0x4941f0
.Lshen_facility_ballista_b_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    sub r0, r0, #9
    .inst 0xe3500012
    SHEN_JUMP 0x4941f0
.ltorg
.global shen_facility_spawn_tramp
.align 2
shen_facility_spawn_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_spawn_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    cmp r8, #2
    bne .Lshen_facility_spawn_replay
    orr r0, r0, #2
    mov fp, #4
    mov sl, #5
    mov r7, #1
    SHEN_JUMP 0x5025f0
.Lshen_facility_spawn_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
.Lshen_facility_spawn_replay:
    @ The incoming SUB/CMP and any DE selector have already run.
    @ The custom-type mismatch above did its own CMP. Re-test r1 on both paths.
    cmp r1, #17
    bhi .Lshen_spawn_out
    lsl r1,r1,#2
    SHEN_JUMP 0x502520
.Lshen_spawn_out:
    SHEN_JUMP 0x502994
.ltorg
.global shen_facility_camera_tramp
.align 2
shen_facility_camera_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_camera_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    cmp r0, #2
    bne .Lshen_facility_camera_replay
    adr r1, .Lshen_facility_camera_record
    mov r6, #800
    vmov.f32 s0, #1.0
    mov r2, #1
    SHEN_JUMP 0x503b44
.Lshen_facility_camera_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
.Lshen_facility_camera_replay:
    sub r1, r0, #10
    .inst 0xe3510011
    SHEN_JUMP 0x503abc
.ltorg
.align 2
.Lshen_facility_camera_record:
    .word 0x42673240
    .word 0x00000000
    .word 0x00000000
    .word 0x00000000
    .word 0x44c62000
    .word 0x452d9000
    .word 0x455b9000
    .word 0x00000000
    .word 0x44a90000
    .word 0x45210000
    .word 0x4545c000
    .word 0x00000000
    .word 0x00000000
    .word 0x3f800000
    .word 0x00000000
    .word 0x00000000
.global shen_facility_duration_tramp
.align 2
shen_facility_duration_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_duration_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    vmov s0, r6
    vcvt.f32.u32 s0, s0
    vstr s0, [r4, #0x374]
    SHEN_JUMP 0x503b74
.Lshen_facility_duration_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    movw r0, #0
    movt r0, #0x4370
    SHEN_JUMP 0x503b70
.ltorg
.global shen_facility_cooldown_tramp
.align 2
shen_facility_cooldown_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_cooldown_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    add r0, r0, #4
    movw r1, #0x8889
    .inst 0xe350003c
    SHEN_JUMP 0x504020
.Lshen_facility_cooldown_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    movw r1, #0x8889
    .inst 0xe350003c
    SHEN_JUMP 0x504020
.ltorg
.global shen_facility_ready_tramp
.align 2
shen_facility_ready_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_ready_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    tst r1, #2
    beq .Lshen_facility_ready_done
    vldr s0, [r4, #0x370]
    mov r5, #3
    vcmpe.f32 s0, #0
    vmrs APSR_nzcv, fpscr
    bhi .Lshen_facility_ready_update
    mov r5, #5
    cmp r2, #1
    beq .Lshen_facility_ready_update
    mov r1, #0
    mov r2, #1
    SHEN_IP 0x3a5ed0
    blx r12
    cmp r0, #0
    bne .Lshen_facility_ready_update
    mov r0, #1
    mov r1, #12
    mov r2, #0
    SHEN_IP 0x65dd68
    blx r12
.Lshen_facility_ready_update:
    str r5, [r4, #0x36c]
    SHEN_ADDR r0, 0x1838d28
    ldr r0, [r0]
    ldr r0, [r0]
    SHEN_IP 0x3a3740
    blx r12
    cmp r0, #0
    bne .Lshen_facility_ready_done
    SHEN_JUMP 0x503dc4
.Lshen_facility_ready_done:
    SHEN_JUMP 0x50409c
.Lshen_facility_ready_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    tst r1, #2
    beq .Lshen_facility_ready_original_done
    SHEN_JUMP 0x5040c8
.Lshen_facility_ready_original_done:
    SHEN_JUMP 0x50409c
.ltorg
.global shen_facility_flags_get_tramp
.align 2
shen_facility_flags_get_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_flags_get_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    push {r2, r12}
    mrs r2, apsr
    SHEN_IP 0x162bd64
    cmp r0, r12
    bne .Lshen_facility_flags_get_other
    msr APSR_nzcvqg, r2
    pop {r2, r12}
    movw r0, #0x31d
    bx lr
.Lshen_facility_flags_get_other:
    msr APSR_nzcvqg, r2
    pop {r2, r12}
    ldrh r0, [r0]
    bx lr
.Lshen_facility_flags_get_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    ldrh r0, [r0]
    bx lr
.ltorg
.global shen_facility_flags_register_tramp
.align 2
shen_facility_flags_register_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_flags_register_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    movw r5, #0x31d
    .inst 0xe3150001
    SHEN_JUMP 0x4febc8
.Lshen_facility_flags_register_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    ldrh r5, [r0]
    .inst 0xe3150001
    SHEN_JUMP 0x4febc8
.ltorg
.global shen_facility_flags_spawn_tramp
.align 2
shen_facility_flags_spawn_tramp:
    push {r0-r12, lr}
    mrs r0, apsr
    vmrs r1, fpscr
    push {r0, r1}
    vpush {d0-d7}
    bl shen_facility_scope
    cmp r0, #0
    beq .Lshen_facility_flags_spawn_normal
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
    movw r1, #0x31d
    tst r1,#4
    b .Lshen_flags_store
.Lshen_facility_flags_spawn_normal:
    vpop {d0-d7}
    pop {r0, r1}
    vmsr fpscr, r1
    msr APSR_nzcvqg, r0
    pop {r0-r12, lr}
.Lshen_flags_store:
    str r1,[sp,#4]
    beq .Lshen_flags_skip
    SHEN_JUMP 0x502620
.Lshen_flags_skip:
    SHEN_JUMP 0x5026a0
.ltorg

/* The draw submits with r3 -> matrix, r6 -> UV, and saved generator at sp+44.
 * Resume at the original BL so the shared renderer retains its caller PC. */
.macro SHEN_FX_SUBMIT name, resume
.global \name
.hidden \name
.type \name,%function
\name:
    push {r0-r3, ip, lr}
    vpush {d0-d7}
    ldr r0, [sp, #156]
    mov r2, r3
    mov r3, r6
    bl shen_fx_draw_packet
    vpop {d0-d7}
    pop {r0-r3, ip, lr}
    str r0, [sp, #4]
    ldr r0, [sp, #0x38]
    SHEN_JUMP \resume
.endm
SHEN_FX_SUBMIT shen_fx_submit_first, 0xa95d0c
SHEN_FX_SUBMIT shen_fx_submit_second, 0xa96fa4

/* Rebuild the argument registers from the two displaced instructions.
 * The saved native return identifies the caller and the bypass continuation. */
.macro SHEN_BODY_QUERY name, owner, resume
.global \name
.hidden \name
.type \name,%function
\name:
    ldr r2, [r0, #0x370]
    mov r0, \owner
    push {r0, ip}
    SHEN_ADDR lr, \resume
    pop {r0, ip}
    b shen_body_condition_entry
.endm
SHEN_BODY_QUERY shen_body_query_push, r5, 0x16c31c
SHEN_BODY_QUERY shen_body_query_hurt, sl, 0x17d090
SHEN_BODY_QUERY shen_body_query_contact, sb, 0x17eb2c
