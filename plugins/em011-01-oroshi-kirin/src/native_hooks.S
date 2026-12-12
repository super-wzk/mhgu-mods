.syntax unified
.arm
.fpu neon
.text
.align 2
.global oroshi_boundary_0
.hidden oroshi_boundary_0
oroshi_boundary_0:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#0
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_1
.hidden oroshi_boundary_1
oroshi_boundary_1:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#1
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_2
.hidden oroshi_boundary_2
oroshi_boundary_2:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#2
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_3
.hidden oroshi_boundary_3
oroshi_boundary_3:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#3
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_4
.hidden oroshi_boundary_4
oroshi_boundary_4:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#4
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_5
.hidden oroshi_boundary_5
oroshi_boundary_5:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#5
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_6
.hidden oroshi_boundary_6
oroshi_boundary_6:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#6
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
.global oroshi_boundary_7
.hidden oroshi_boundary_7
oroshi_boundary_7:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#7
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.align 2
@ Bridge 8 is entered only from the private Shell01 virtual slot 84.
.global oroshi_boundary_8_pillar
.hidden oroshi_boundary_8_pillar
oroshi_boundary_8_pillar:
sub sp,sp,#208
stmia sp,{r0-r12}
str lr,[sp,#56]
add r0,sp,#208
str r0,[sp,#52]
add r0,sp,#64
vstmia r0,{d0-d15}
mov r0,sp
mov r1,#8
bl oroshi_boundary_dispatch
add ip,sp,#64
vldmia ip,{d0-d15}
ldmia sp,{r0-r12}
ldr lr,[sp,#56]
add sp,sp,#208
bx lr
.global oroshi_boundary_call
.hidden oroshi_boundary_call
.align 2
oroshi_boundary_call:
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
.global oroshi_boundary_entries
.hidden oroshi_boundary_entries
oroshi_boundary_entries:
.word oroshi_boundary_0
.word oroshi_boundary_1
.word oroshi_boundary_2
.word oroshi_boundary_3
.word oroshi_boundary_4
.word oroshi_boundary_5
.word oroshi_boundary_6
.word oroshi_boundary_7
.word oroshi_boundary_8_pillar
