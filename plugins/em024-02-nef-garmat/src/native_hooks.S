.syntax unified
.arm
.fpu neon
.text
.align 2
.hidden nef_resume
.macro NEF_WRAP idx
    sub sp,sp,#208
    stmia sp,{r0-r12}
    str lr,[sp,#56]
    mrs r2,apsr
    str r2,[sp,#60]
    add r0,sp,#208
    str r0,[sp,#52]
    add r0,sp,#64
    vstmia r0,{d0-d15}
    mov r0,sp
    mov r1,#\idx
    bl nef_boundary_dispatch
    add ip,sp,#64
    vldmia ip,{d0-d15}
    ldr r2,[sp,#60]
    msr APSR_nzcvq,r2
    ldmia sp,{r0-r12}
    ldr lr,[sp,#56]
    add sp,sp,#208
    bx lr
.endm

@ 0: hook_nef_model_draw, GU 0xc90b50
nef_boundary_0:
    NEF_WRAP 0

@ 1: hook_nef_model_submit, GU 0x8826fc
nef_boundary_1:
    NEF_WRAP 1

@ 2: hook_nef_particle_color, GU 0x327bac (installed at 0x327bb4)
nef_boundary_2:
    add sp,sp,#8
    pop {r4-r10,lr}
    NEF_WRAP 2
nef_replay_2:
    .inst 0xe92d47f0
    .inst 0xe24dd008
    .inst 0xe1a06001
    .inst 0xe1a01000
    ldr ip,1f
0:  add ip,pc,ip
    ldr pc,[ip,#8]
1:  .word nef_resume-(0b+8)

@ 3: hook_nef_hunter_damage, GU 0x2f0f04
nef_boundary_3:
    NEF_WRAP 3

@ 4: hook_nef_hp_hit, GU 0x174018 (melee HP pre-0x9dd40)
nef_boundary_4:
    .inst 0xe1a00009
    NEF_WRAP 4

@ 5: hook_nef_hp_hit, GU 0x1751a0 (palico HP pre-0x9dd40)
nef_boundary_5:
    .inst 0xe59d0048
    NEF_WRAP 5

@ 6: hook_nef_hp_hit, GU 0x177570 (projectile HP pre-0x9dd40)
nef_boundary_6:
    .inst 0xe1a0300b
    NEF_WRAP 6

@ 7: hook_nef_part_hit, GU 0x1741fc (melee part + BDD joint pre-0x9d6f8)
nef_boundary_7:
    .inst 0xe1a00009
    .inst 0xe1a02005
    NEF_WRAP 7

@ 8: hook_nef_part_hit, GU 0x1752f4 (palico part + BDD joint pre-0x9d6f8)
nef_boundary_8:
    .inst 0xe6bf2070
    .inst 0xe1a00005
    NEF_WRAP 8

@ 9: hook_nef_part_hit, GU 0x177770 (projectile part + BDD joint pre-0x9d6f8)
nef_boundary_9:
    .inst 0xe1a0200b
    .inst 0xe5d01008
    NEF_WRAP 9

.global nef_boundary_call
.hidden nef_boundary_call
.align 2
nef_boundary_call:
    push {r4-r11, lr}
    sub sp, sp, #4
    vpush {d8-d15}
    sub sp, sp, #32
    mov r4, r0
    mov r5, r1
    ldr r6, [r4, #52]
    mov r7, #0
1:  ldr r8, [r6, r7]
    str r8, [sp, r7]
    add r7, r7, #4
    cmp r7, #32
    blo 1b
    add r6, r4, #64
    vldmia r6, {d0-d7}
    ldmia r4, {r0-r3}
    blx r5
    stmia r4, {r0-r3}
    add r6, r4, #64
    vstmia r6, {d0-d7}
    add sp, sp, #32
    vpop {d8-d15}
    add sp, sp, #4
    pop {r4-r11, pc}

.section .data.rel.ro,"aw",%progbits
.align 2
.global nef_boundary_entries
.hidden nef_boundary_entries
nef_boundary_entries:
.word nef_boundary_0
.word nef_boundary_1
.word nef_boundary_2
.word nef_boundary_3
.word nef_boundary_4
.word nef_boundary_5
.word nef_boundary_6
.word nef_boundary_7
.word nef_boundary_8
.word nef_boundary_9

.global nef_replays
.hidden nef_replays
nef_replays:
.word 0
.word 0
.word nef_replay_2
.word 0
