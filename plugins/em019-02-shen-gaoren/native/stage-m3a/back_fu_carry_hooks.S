.syntax unified
.arm
.text
.global shen_back_original_ground
shen_back_original_ground:
    push {r4,r5,r6,r7,r8,r10,r11,lr}
    ldr pc, 1f
1: .word 0x4e8470
