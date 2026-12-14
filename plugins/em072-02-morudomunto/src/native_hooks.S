.syntax unified
.arm
.fpu neon
.text
.align 2
.global moru_boundary_0
.hidden moru_boundary_0
moru_boundary_0:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#0
bl moru_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global moru_boundary_1
.hidden moru_boundary_1
moru_boundary_1:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#1
bl moru_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.global moru_boundary_call
.hidden moru_boundary_call
.align 2
moru_boundary_call:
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
.global moru_boundary_entries
.hidden moru_boundary_entries
moru_boundary_entries:
.word moru_boundary_0
.word moru_boundary_1
