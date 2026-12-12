/* ARM-state interior veneers. Original stack arguments are left untouched.
 * Frame: r0..r15, CPSR, continuation (72 bytes); then d0..d15 + FPSCR.
 * The context pointer is installed once, before any of these sites are used. */
.syntax unified
.arm
.fpu vfpv3-d16
.text
.macro SHEN_HOOK name, helper
.global \name
.type \name,%function
\name:
    sub sp, sp, #72
    stmia sp, {r0-r12}
    add r0, sp, #72
    str r0, [sp, #52]
    str lr, [sp, #56]
    mov r0, pc
    str r0, [sp, #60]
    mrs r0, cpsr
    str r0, [sp, #64]
    vpush {d0-d15}
    vmrs r0, fpscr
    push {r0,r1}
    ldr r0, =shen_native_hook_context
    ldr r0, [r0]
    add r1, sp, #136
    bl \helper
    str r0, [sp, #204]
    pop {r0,r1}
    vmsr fpscr, r0
    vpop {d0-d15}
    ldr r0, [sp, #64]
    msr cpsr_f, r0
    ldr lr, [sp, #56]
    ldmia sp, {r0-r12}
    add sp, sp, #72
    ldr pc, [sp, #-4]
.size \name, .-\name
.endm
#ifdef SHEN_RUNTIME_PACKAGE
#ifdef SHEN_COMBAT_VISUAL
SHEN_HOOK shen_combat_visual_veneer, shen_combat_visual_hook
#endif
#ifdef SHEN_COMBAT_PARTS
SHEN_HOOK shen_castle_hud_veneer, shen_castle_hud_hook
SHEN_HOOK shen_castle_rows_veneer, shen_castle_rows_hook
SHEN_HOOK shen_castle_detail_veneer, shen_castle_detail_hook
SHEN_HOOK shen_castle_items_veneer, shen_castle_items_hook
#endif
SHEN_HOOK shen_native_gate_veneer, shen_module_hook_gate
SHEN_HOOK shen_native_select_veneer, shen_module_hook_select
SHEN_HOOK shen_native_alloc_fail_veneer, shen_module_hook_alloc_fail
SHEN_HOOK shen_native_target_result_veneer, shen_module_hook_target_result
#ifdef SHEN_BODY_PORT
SHEN_HOOK shen_body_condition_veneer, shen_body_condition_hook
SHEN_HOOK shen_body_damage_veneer, shen_body_damage_hook
#endif
#ifdef SHEN_M2_INPUTS
SHEN_HOOK shen_m2_hp_hit_veneer, shen_m2_hp_hit_hook
SHEN_HOOK shen_m2_hp_poison_veneer, shen_m2_hp_poison_hook
#ifdef SHEN_M2_PARTS
SHEN_HOOK shen_m2_part_begin_veneer, shen_m2_part_begin_hook
SHEN_HOOK shen_m2_part_end_veneer, shen_m2_part_end_hook
#ifdef SHEN_M2_REACTIONS
SHEN_HOOK shen_m2_reaction_dispatch_veneer, shen_m2_reaction_dispatch_hook
#endif
#endif
#endif
#else
SHEN_HOOK shen_native_gate_veneer, shen_native_hook_gate
SHEN_HOOK shen_native_select_veneer, shen_native_hook_select
SHEN_HOOK shen_native_alloc_fail_veneer, shen_native_hook_alloc_fail
SHEN_HOOK shen_native_target_result_veneer, shen_native_hook_target_result
#endif
.bss
.balign 16
.global shen_native_hook_context
.type shen_native_hook_context,%object
shen_native_hook_context: .space 4
.size shen_native_hook_context,4
