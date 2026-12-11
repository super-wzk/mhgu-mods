.syntax unified
.arm
.fpu neon
.text
.align 2
.global lucent_boundary_0
.hidden lucent_boundary_0
lucent_boundary_0:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#0
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_1
.hidden lucent_boundary_1
lucent_boundary_1:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#1
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_2
.hidden lucent_boundary_2
lucent_boundary_2:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#2
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_3
.hidden lucent_boundary_3
lucent_boundary_3:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#3
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_4
.hidden lucent_boundary_4
lucent_boundary_4:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#4
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_5
.hidden lucent_boundary_5
lucent_boundary_5:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#5
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_6
.hidden lucent_boundary_6
lucent_boundary_6:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#6
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_7
.hidden lucent_boundary_7
lucent_boundary_7:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#7
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_8
.hidden lucent_boundary_8
lucent_boundary_8:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#8
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_9
.hidden lucent_boundary_9
lucent_boundary_9:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#9
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_11
.hidden lucent_boundary_11
lucent_boundary_11:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#11
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_12
.hidden lucent_boundary_12
lucent_boundary_12:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#12
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_13
.hidden lucent_boundary_13
lucent_boundary_13:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#13
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_14
.hidden lucent_boundary_14
lucent_boundary_14:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#14
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_15
.hidden lucent_boundary_15
lucent_boundary_15:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#15
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_16
.hidden lucent_boundary_16
lucent_boundary_16:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#16
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_17
.hidden lucent_boundary_17
lucent_boundary_17:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#17
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_18
.hidden lucent_boundary_18
lucent_boundary_18:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#18
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_19
.hidden lucent_boundary_19
lucent_boundary_19:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#19
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global lucent_boundary_20
.hidden lucent_boundary_20
lucent_boundary_20:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#20
bl lucent_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.global lucent_boundary_call
.hidden lucent_boundary_call
.align 2
lucent_boundary_call:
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
.global lucent_boundary_entries
.hidden lucent_boundary_entries
lucent_boundary_entries:
.word lucent_boundary_0
.word lucent_boundary_1
.word lucent_boundary_2
.word lucent_boundary_3
.word lucent_boundary_4
.word lucent_boundary_5
.word lucent_boundary_6
.word lucent_boundary_7
.word lucent_boundary_8
.word lucent_boundary_9
.word lucent_boundary_11
.word lucent_boundary_12
.word lucent_boundary_13
.word lucent_boundary_14
.word lucent_boundary_15
.word lucent_boundary_16
.word lucent_boundary_17
.word lucent_boundary_18
.word lucent_boundary_19
.word lucent_boundary_20
