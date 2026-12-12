.syntax unified
.arm
.fpu neon
.text
.align 2
.global molten_boundary_0
.hidden molten_boundary_0
molten_boundary_0:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#0
bl molten_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global molten_boundary_1
.hidden molten_boundary_1
molten_boundary_1:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#1
bl molten_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global molten_boundary_2
.hidden molten_boundary_2
molten_boundary_2:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#2
bl molten_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global molten_boundary_3
.hidden molten_boundary_3
molten_boundary_3:
@ Private PSL slot. Keep incoming SP at frame+52 for the fifth argument.
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#3
bl molten_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global molten_boundary_4
.hidden molten_boundary_4
molten_boundary_4:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#4
bl molten_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global molten_boundary_5
.hidden molten_boundary_5
molten_boundary_5:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#5
bl molten_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global molten_boundary_call
.hidden molten_boundary_call
.align 2
molten_boundary_call:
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
.global molten_boundary_entries
.hidden molten_boundary_entries
molten_boundary_entries:
.word molten_boundary_0
.word molten_boundary_1
.word molten_boundary_2
.word molten_boundary_3
.word molten_boundary_4
.word molten_boundary_5
