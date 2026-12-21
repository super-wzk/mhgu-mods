.syntax unified
.arm
.fpu neon
.text
.macro bridge idx
.align 2
.global jhen_boundary_\idx
.hidden jhen_boundary_\idx
jhen_boundary_\idx:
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
bl jhen_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldr r2,[sp,#60]
msr APSR_nzcvq,r2
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.endm
bridge 0
bridge 1
bridge 5
bridge 18
bridge 19
bridge 20
bridge 21
bridge 22
bridge 23
bridge 24
bridge 25
bridge 26
bridge 27
bridge 28
bridge 29
bridge 33
bridge 34
bridge 35
bridge 36
bridge 37
bridge 38
bridge 39
bridge 40
bridge 53
bridge 43
bridge 44
bridge 46
bridge 47
bridge 48
bridge 49
bridge 50
bridge 54
bridge 55
bridge 56
bridge 57
bridge 58
bridge 60
bridge 61
bridge 63
bridge 64
bridge 68
bridge 70
bridge 71
bridge 73
bridge 74
bridge 75
bridge 76
bridge 77
bridge 78
bridge 79
bridge 80
bridge 81
bridge 82
bridge 83
bridge 84
bridge 85
bridge 86
bridge 8
bridge 9
bridge 10
bridge 13
bridge 16

// GU tail paths. Restore exactly the displaced epilogue before dispatch.
notice_tail:
    mov r1,r4
    pop {r4,r5,r6,lr}
    b jhen_boundary_5
facility_tail:
    add sp,sp,#4
    pop {r4-r11,lr}
    b jhen_boundary_21
// The three local resource calls used to share the global stage lookup.
shell_call:
    bl jhen_boundary_64
    str r0,[r4]
    mov r0,#1
    pop {r4,pc}
.macro jump_gu offset
    ldr ip,1f
2:  ldr ip,[pc,ip]
    push {r0}
    ldr r0,3f
    add ip,ip,r0
    pop {r0}
    bx ip
1:  .word g_main_base-(2b+8)
3:  .word \offset
.endm
// GU 500A18: the SDK call has already returned. r4=slot, r8=stage,
// r9=mode, [original sp]=loop. GU tests r5 at 500A20. Keep all four
// inputs to the native scheduler, including its original release path.
jhen_prop_result:
    cmp r0,#0
    bne 8f
    push {r1-r3,lr}
    mov r0,r4
    bl jhen_missing_prop
    pop {r1-r3,lr}
8:  mov r5,r0
    mov r7,#0
    jump_gu 0x500a20

// The next two words belong to Dire. Non-Jhen calls reconstruct the
// literal pair and continue there. Jhen has a private model and skips
// only the native resource query, returning at its MOV r5,r0.
.macro ballista literal, query, result
    push {r0-r3,ip,lr}
    bl jhen_ballista_scope
    cmp r0,#0
    pop {r0-r3,ip,lr}
    beq 4f
    mov r0,r5
    push {ip,lr}
    bl jhen_boundary_64
    pop {ip,lr}
    jump_gu \result
4:  ldr ip,6f
5:  ldr ip,[pc,ip]
    ldr r0,7f
    ldr r2,[ip,r0]
    jump_gu \query
6:  .word g_main_base-(5b+8)
7:  .word \literal
.endm
// GU 2D9D34: only the immediate, synchronous 1731 dispatch marked by
// bridge 85 may skip the inventory debit. 2D9D60 reads the item via r5.
// No earlier flags are live: 2D9D68 compares the reloaded item.
.hidden jhen_binder_owner
binder_inventory:
    movw r0,#0x2520
    ldr r5,.Lbinder_owner_delta
.Lbinder_load_owner:
    ldr r5,[pc,r5]
    cmp r5,r4
    mov r5,r4
    bne .Lbinder_stock
    add r5,r4,r0
    jump_gu 0x2d9d60
.Lbinder_owner_delta:
    .word jhen_binder_owner-(.Lbinder_load_owner+8)
.Lbinder_stock:
    jump_gu 0x2d9d3c
ballista_a:
    ballista 0x1839354,0x494188,0x494190
ballista_b:
    ballista 0x1839354,0x494290,0x494298
.hidden g_main_base
.global jhen_boundary_call
.hidden jhen_boundary_call
.align 2
jhen_boundary_call:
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



// aMap02 DTI factory after resolving the GU table. Its caller saved r4/lr.
map_created:
    add r1,r1,#8
    str r1,[r0]
    push {r0,r1}
    bl jhen_map_instance
    pop {r0,r1}
    pop {r4,pc}

.hidden jhen_resume
// Like Nef's local entries, unwind only the prefix already consumed.
// Rebuild that prefix and both displaced words once on native fallback.
.macro resume idx
    ldr ip,1f
0:  add ip,pc,ip
    ldr pc,[ip,#(4*\idx)]
1:  .word jhen_resume-(0b+8)
.endm

@ hook_quest_unlock_check GU 0x58a60 + 0x8
local_0:
    add sp, sp, #0x28
    pop {r4, r5, r6, r7, r8, lr}
    b jhen_boundary_0
replay_0:
    .inst 0xe92d41f0
    .inst 0xe24dd028
    .inst 0xe1a05001
    .inst 0xe1a04000
    resume 0

@ hook_build_arc_path GU 0x68310 + 0x8
local_1:
    pop {r4, r5, r6, r7, fp, lr}
    b jhen_boundary_1
replay_1:
    .inst 0xe92d48f0
    movw r0,#2556
    movt r0,#381
    .inst 0xe1a05001
    .inst 0xe1a01002
    resume 1

@ hook_uenemy_ai_think GU 0x82ddc + 0x8
local_18:
    add sp, sp, #8
    pop {r4, r5, r6, r7, r8, lr}
    b jhen_boundary_18
replay_18:
    .inst 0xe92d41f0
    .inst 0xe24dd008
    .inst 0xe1a04000
    .inst 0xe3a05000
    resume 18

@ hook_uenemy_floor_snap GU 0xbf340 + 0x10
local_19:
    mov r0,r4
    pop {r4, r5, fp, lr}
    b jhen_boundary_19
replay_19:
    .inst 0xe92d4830
    .inst 0xe1a04000
    .inst 0xe3010428
    .inst 0xe1a05004
    .inst 0xe7b51000
    .inst 0xe5d105bc
    resume 19

@ hook_uenemy_slope_snap GU 0xbe010 + 0x8
local_20:
    pop {r4, r5, r6, r7, r8, sb, sl, fp, lr}
    b jhen_boundary_20
replay_20:
    .inst 0xe92d4ff0
    .inst 0xe28db01c
    .inst 0xe24dd004
    .inst 0xed2d8b0c
    resume 20

@ hook_apply_parts GU 0x72d34 + 0x10
local_22:
    pop {r4, r5, r6, r7, r8, sb, fp, lr}
    b jhen_boundary_22
replay_22:
    .inst 0xe92d4bf0
    .inst 0xe1a08000
    .inst 0xe3510000
    .inst 0xe3010420
    .inst 0xe7980000
    resume 22

@ hook_sync_visibility GU 0x723d4 + 0x8
local_23:
    pop {r4, lr}
    b jhen_boundary_23
replay_23:
    .inst 0xe92d4010
    .inst 0xe1a04000
    .inst 0xe30103c4
    .inst 0xe7940000
    resume 23

@ 4A18B4 remains available to DE. Its native continuation and vanilla
@ have consumed push {r4,r5,fp,lr}, mov r4,r0. Restore caller before C.
local_24:
    pop {r4,r5,fp,lr}
    b jhen_boundary_24
replay_24:
    push {r4,r5,fp,lr}
    mov r4,r0
    ldr r0,=0x0139c510  @ GU [4A1AD8], PC relative operand of 4A18C4
    mov r5,r4
    resume 24
    .ltorg

@ hook_ucamera_update GU 0x1de34 + 0x8
local_26:
    pop {r4, r5, r6, lr}
    b jhen_boundary_26
replay_26:
    .inst 0xe92d4070
    .inst 0xe1a04000
    .inst 0xe1a05004
    .inst 0xe5f50230
    resume 26

@ hook_cam_apply GU 0x149c0 + 0x8
local_27:
    add sp, sp, #4
    pop {r4, r5, r6, r7, r8, sb, sl, fp, lr}
    b jhen_boundary_27
replay_27:
    .inst 0xe92d4ff0
    .inst 0xe24dd004
    .inst 0xed2d8b0e
    .inst 0xe24dd010
    resume 27

@ hook_cam_event_reset GU 0x1e954 + 0x10
local_28:
    mov r0,r4
    pop {r4, r5, r6, lr}
    b jhen_boundary_28
replay_28:
    .inst 0xe92d4070
    .inst 0xe1a04000
    .inst 0xe3a06000
    .inst 0xe5940234
    .inst 0xe3500000
    resume 28

@ hook_mss_command GU 0x4d74f8 + 0xc
local_36:
    b jhen_boundary_36
replay_36:
    .inst 0xe5d23001
    .inst 0xe3530001
    resume 36

@ hook_cabin_follow GU 0x24e54 + 0x8
local_39:
    add sp, sp, #4
    pop {r4, r5, r6, r7, r8, sb, sl, fp, lr}
    b jhen_boundary_39
replay_39:
    .inst 0xe92d4ff0
    .inst 0xe24dd004
    .inst 0xed2d8b10
    .inst 0xe24dd010
    resume 39

@ hook_jhen_sand_timed GU 0x2806e0 + 0x8
local_43:
    pop {r4, r5, fp, lr}
    b jhen_boundary_43
replay_43:
    .inst 0xe92d4830
    .inst 0xe1a04000
    .inst 0xe301047c
    .inst 0xe0845000
    resume 43

@ hook_jhen_sand_floor GU 0x29febc + 0x8
local_44:
    pop {r4, r5, r6, r7, r8, sl, fp, lr}
    b jhen_boundary_44
replay_44:
    .inst 0xe92d4df0
    .inst 0xe28db018
    .inst 0xed2d8b02
    .inst 0xe24dd058
    resume 44

@ hook_jhen_sand_terrain GU 0x2e9720 + 0x8
local_46:
    vpop {d8, d9, d10, d11, d12}
    pop {r4, r5, fp, lr}
    b jhen_boundary_46
replay_46:
    .inst 0xe92d4830
    .inst 0xed2d8b0a
    .inst 0xe24dd020
    .inst 0xe1a04000
    resume 46

@ hook_jhen_sand_yaw GU 0x2807a0 + 0x8
local_47:
    b jhen_boundary_47
replay_47:
    .inst 0xe30114a4
    .inst 0xe7902001
    .inst 0xe30114a8
    .inst 0xe7901001
    resume 47

@ hook_jhen_sand_slope GU 0x2e91fc + 0x8
local_48:
    pop {r4, r5, r6, r7, r8, sb, fp, lr}
    b jhen_boundary_48
replay_48:
    .inst 0xe92d4bf0
    .inst 0xe28db018
    .inst 0xed2d8b0a
    .inst 0xe24dd078
    resume 48

@ hook_jhen_sand_prompt GU 0x60ebc0 + 0x8
local_58:
    pop {r4, r5, r6, r7, r8, sl, fp, lr}
    b jhen_boundary_58
replay_58:
    .inst 0xe92d4df0
    .inst 0xe28db018
    .inst 0xed2d8b08
    .inst 0xe24dd020
    resume 58

@ hook_stage_ground_actor GU 0x18192c + 0x8
local_61:
    add sp, sp, #0x18
    pop {r4, r5, r6, r7, r8, lr}
    b jhen_boundary_61
replay_61:
    .inst 0xe92d41f0
    .inst 0xe24dd018
    .inst 0xe1a06001
    .inst 0xe1a07000
    resume 61

@ hook_jhen_camera_quake GU 0x22350 + 0x8
local_63:
    vpop {d8, d9}
    pop {r4, r5, fp, lr}
    b jhen_boundary_63
replay_63:
    .inst 0xe92d4830
    .inst 0xed2d8b04
    .inst 0xe1a04000
    .inst 0xe5d40a09
    resume 63

@ hook_jhen_shell_contact GU 0x4a2360 + 0x8
local_68:
    pop {r4, lr}
    b jhen_boundary_68
replay_68:
    .inst 0xe92d4010
    .inst 0xe1a04000
    .inst 0xe301036c
    .inst 0xe7940000
    resume 68

@ hook_jhen_area_exit_check GU 0x50005c + 0x8
local_70:
    pop {r4, r5, r6, r7, r8, sb, sl, fp, lr}
    b jhen_boundary_70
replay_70:
    .inst 0xe92d4ff0
    .inst 0xe28db01c
    .inst 0xe24dd004
    .inst 0xed2d8b04
    resume 70

@ 4FED50 can tail-branch within the interpreter. Intercept after
@ the prologue, not via the entry dispatcher it can bypass.
local_73:
    add sp, sp, #0x24
    pop {r4-r11, lr}
    b jhen_boundary_73
replay_73:
    .inst 0xe92d4ff0
    .inst 0xe24dd024
    .inst 0xe3a0a000
    .inst 0xe30011a2
    resume 73

@ hook_jhen_ballista_setup GU 0x49406c + 0x8
local_74:
    add sp, sp, #8
    pop {r4, r5, r6, lr}
    b jhen_boundary_74
replay_74:
    .inst 0xe92d4070
    .inst 0xe24dd008
    .inst 0xe1a04000
    .inst 0xe3010370
    resume 74

@ hook_jhen_facility_init GU 0x492a6c + 0x8
local_75:
    vpop {d8}
    pop {r4, r5, r6, r7, r8, sb, sl, lr}
    b jhen_boundary_75
replay_75:
    .inst 0xe92d47f0
    .inst 0xed2d8b02
    .inst 0xe1a08001
    .inst 0xe1a05000
    resume 75

@ hook_jhen_facility_motion GU 0x492db4 + 0x8
local_76:
    pop {r4, r5, r6, r7, r8, sb, fp, lr}
    b jhen_boundary_76
replay_76:
    .inst 0xe92d4bf0
    .inst 0xe28db018
    .inst 0xed2d8b10
    .inst 0xe24dd0f0
    resume 76

@ hook_jhen_facility_ready GU 0x503b88 + 0x8
local_77:
    b jhen_boundary_77
replay_77:
    ldrb r1,[r0,#0x1a2]
    tst r1,#2
    moveq r0,#0
    bxeq lr
    ldr r1,[r0,#0x36c]
    cmp r1,#5
    moveq r0,#1
    movne r0,#0
    bx lr

@ hook_jhen_facility_fire GU 0x503bb0 + 0x8
local_78:
    b jhen_boundary_78
replay_78:
    .inst 0xe30011a2
    .inst 0xe1a02000
    .inst 0xe1b210b1
    .inst 0xe3811004
    resume 78

@ hook_jhen_facility_damage GU 0x97ddc + 0x18
local_80:
    mov r0,r9
    add sp, sp, #0x50
    vpop {d8, d9, d10, d11}
    add sp, sp, #4
    pop {r4, r5, r6, r7, r8, sb, sl, fp, lr}
    b jhen_boundary_80
replay_80:
    .inst 0xe92d4ff0
    .inst 0xe24dd004
    .inst 0xed2d8b08
    .inst 0xe24dd050
    .inst 0xe1a09000
    .inst 0xe3010428
    .inst 0xe1a0a009
    .inst 0xe7ba6000
    resume 80

@ hook_jhen_facility_hunter_motion GU 0x281998 + 0x8
local_83:
    vpop {d8, d9}
    pop {r4, r5, fp, lr}
    b jhen_boundary_83
replay_83:
    .inst 0xe92d4830
    .inst 0xed2d8b04
    .inst 0xe1a05000
    .inst 0xe1a04001
    resume 83

.section .data.rel.ro,"aw",%progbits
.align 2
.global jhen_boundary_entries
.hidden jhen_boundary_entries
jhen_boundary_entries:
.word local_0
.word local_1
.word 0
.word 0
.word 0
.word notice_tail
.word 0
.word 0
.word jhen_boundary_8
.word jhen_boundary_9
.word jhen_boundary_10
.word 0
.word 0
.word jhen_boundary_13
.word 0
.word 0
.word jhen_boundary_16
.word 0
.word local_18
.word local_19
.word local_20
.word facility_tail
.word local_22
.word local_23
.word local_24
.word jhen_boundary_25
.word local_26
.word local_27
.word local_28
.word jhen_boundary_29
.word 0
.word 0
.word 0
.word jhen_boundary_33
.word jhen_boundary_34
.word jhen_boundary_35
.word local_36
.word jhen_boundary_37
.word jhen_boundary_38
.word local_39
.word jhen_boundary_40
.word 0
.word 0
.word local_43
.word local_44
.word 0
.word local_46
.word local_47
.word local_48
.word jhen_boundary_49
.word jhen_boundary_50
.word 0
.word 0
.word jhen_boundary_53
.word jhen_boundary_54
.word jhen_boundary_55
.word jhen_boundary_56
.word jhen_boundary_57
.word local_58
.word 0
.word jhen_boundary_60
.word local_61
.word 0
.word local_63
.word shell_call
.word 0
.word 0
.word 0
.word local_68
.word 0
.word local_70
.word jhen_boundary_71
.word 0
.word local_73
.word local_74
.word local_75
.word local_76
.word local_77
.word local_78
.word jhen_boundary_79
.word local_80
.word jhen_boundary_81
.word jhen_boundary_82
.word local_83
.word jhen_boundary_84
.word jhen_boundary_85
.word jhen_boundary_86
.word ballista_a
.word ballista_b
.word map_created
.word binder_inventory
.word jhen_prop_result

.global jhen_replays
.hidden jhen_replays
jhen_replays:
.word replay_0
.word replay_1
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word replay_18
.word replay_19
.word replay_20
.word 0
.word replay_22
.word replay_23
.word replay_24
.word 0
.word replay_26
.word replay_27
.word replay_28
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word replay_36
.word 0
.word 0
.word replay_39
.word 0
.word 0
.word 0
.word replay_43
.word replay_44
.word 0
.word replay_46
.word replay_47
.word replay_48
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word 0
.word replay_58
.word 0
.word 0
.word replay_61
.word 0
.word replay_63
.word 0
.word 0
.word 0
.word 0
.word replay_68
.word 0
.word replay_70
.word 0
.word 0
.word replay_73
.word replay_74
.word replay_75
.word replay_76
.word replay_77
.word replay_78
.word 0
.word replay_80
.word 0
.word 0
.word replay_83
.word 0
.word 0
.word 0
