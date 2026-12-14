.syntax unified
.arm
.fpu neon
.text
.align 2

/* A 16-byte entry preserves ip and lr before using ip as a slot number. */
.macro DEFINE_HOOK_STUB idx
.global mhgu_hook_stub_\idx
.type mhgu_hook_stub_\idx,%function
mhgu_hook_stub_\idx:
    push {r12, lr}
    movw r12, #\idx
    b arm_cpu_bridge
    nop
.endm

/* A 16-byte dispatch_lookup(pc) thunk: binds target index so fn(c) calls the
 * requested PC even when caller did not overwrite c->pc (e.g. WaterAbyssal
 * motion_changed_hook calling lookup(MAIN+0xca22c)(c)). */
.macro DEFINE_LOOKUP_STUB idx
.global mhgu_lookup_stub_\idx
.type mhgu_lookup_stub_\idx,%function
mhgu_lookup_stub_\idx:
    mov r1, r0
    movw r0, #\idx
    b mhgu_guest_lookup_call
    nop
.endm

.global arm_cpu_bridge
.type arm_cpu_bridge,%function
arm_cpu_bridge:
    /* Reserve a 2048-byte redzone below the caller's sp so existing C hooks
     * that write guest scratch at (saved.r[13] - 32) or (saved.r[13] - 1024)
     * never overwrite the live Cpu struct or C stack frames. */
    sub sp, sp, #2048
    sub sp, sp, #512
    stmia sp, {r0-r11}
    mov r0, r12
    ldr r2, [sp, #2560]
    str r2, [sp, #48]
    add r2, sp, #2560
    add r2, r2, #8
    str r2, [sp, #52]
    ldr r2, [sp, #2564]
    str r2, [sp, #56]
    mrs r2, APSR
    str r2, [sp, #108]
    vmrs r2, fpscr
    str r2, [sp, #92]
    add r2, sp, #256
    vstmia r2!, {d0-d15}
    vstmia r2, {d16-d31}
    mov r1, sp
    bl mhgu_guest_dispatch
    add r2, sp, #256
    vldmia r2!, {d0-d15}
    vldmia r2, {d16-d31}
    /* A passthrough or quest predicate mid-hook can request a tail.
     * Reuse the entry stub's consumed ip word for the final destination. */
    ldr r2, [sp, #128]
    cmp r2, #0
    ldreq r2, [sp, #56]
    ldr r1, [sp, #52]
    str r2, [r1, #-8]
    ldr r2, [sp, #92]
    vmsr fpscr, r2
    ldr r2, [sp, #108]
    msr APSR_nzcvqg, r2
    ldr lr, [sp, #56]
    ldmia sp, {r0-r12}
    ldr sp, [sp, #52]
    ldr pc, [sp, #-8]
.size arm_cpu_bridge, .-arm_cpu_bridge

/* Invoke on a separate, aligned stack frame BELOW the bridge's C frames.
 * Switching to cpu.r13 would let the callee overwrite the live Cpu/dispatcher.
 * Copy 16 stack words (including the fifth argument); preserve the caller's
 * r4-r11/d8-d15, and marshal the complete guest integer/VFP register bank. */
.global arm_call_tramp
.type arm_call_tramp,%function
arm_call_tramp:
    push {r4-r11, lr}
    sub sp, sp, #4
    vpush {d8-d15}
    sub sp, sp, #80
    str r1, [sp, #64]
    str r0, [sp, #68]
    ldr r2, [r1, #52]
    mov r3, #0
1:
    ldr r4, [r2, r3]
    str r4, [sp, r3]
    add r3, r3, #4
    cmp r3, #64
    bne 1b
    add r2, r1, #256
    vldmia r2!, {d0-d15}
    vldmia r2, {d16-d31}
    mov r12, r1
    ldmia r12, {r0-r11}
    ldr r12, [r12, #48]
    ldr lr, [sp, #68]
    blx lr
    push {r0-r12, lr}
    ldr r12, [sp, #120]
    mov r2, sp
    mov r3, #0
2:
    ldr r0, [r2, r3]
    str r0, [r12, r3]
    add r3, r3, #4
    cmp r3, #52
    bne 2b
    add r12, r12, #256
    vstmia r12!, {d0-d15}
    vstmia r12, {d16-d31}
    add sp, sp, #136
    vpop {d8-d15}
    add sp, sp, #4
    pop {r4-r11, pc}
.size arm_call_tramp, .-arm_call_tramp

.include "hook_stubs.inc"

/* These existing dynamically generated veneers must also be executable code
 * owned by the plugin, so Forge/dispatch can enter them on every platform. */
.section .text.guest_arena,"ax",%progbits
.balign 0x40000
.global mhgu_guest_arena
mhgu_guest_arena:
.space 0x80000
