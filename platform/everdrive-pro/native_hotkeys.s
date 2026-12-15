/* Runs in the existing native MICC allocation. The first 0x498 bytes of the
   stock capture/resume handler and the entire cheat area remain unchanged. */
.syntax unified
.arm
.section .text,"ax",%progbits
.global SlotEd_IrqTemplate
SlotEd_IrqTemplate:
    ldr r1,[r0,#0x200]
    tst r1,#0x10000
    tsteq r1,#0x10000000
    ldreq pc,[r0,#-12]
    mov r1,#0xff             @ native combo installer still patches these bytes
    add r1,r1,#0xff00
    mov r1,#0x08000000
    mov r2,#0xae
    strh r2,[r1,#0x8e]
    mov r2,#0               @ set to one for the native cheats+menu template
    push {lr}
    adr lr,1f
    mov r1,#0x08800000
    add r1,r1,#0x4a0
    bx r1
1:  pop {lr}
    mov r1,#0x08000000
    mov r2,#0xaa
    strh r2,[r1,#0x8e]
    mov r0,#0x04000000
    ldr pc,[r0,#-12]
    .space 8
.global SlotEd_IrqTemplateEnd
SlotEd_IrqTemplateEnd:
/* Relocated to MICC + 4a0; only volatile r0-r2 may be changed on return. */
.global SlotEd_IrqControl
SlotEd_IrqControl:
    push {r3-r6,lr}
    mov r6,r2
    mov r1,#0x08000000
    mov r2,#0xad
    strh r2,[r1,#0x8e]       @ RAM1 state, leaving the game SRAM untouched
    ldr r3,=0x08061020
    ldr r4,[r0,#0x130]
    mvn r4,r4
    bic r4,r4,#0xfc00
    ldr r1,[r3,#12]          @ enabled hold button, or zero
    ldr r2,[r3,#16]          @ menu chord
    ldr r5,[r3,#8]           @ release gate after a menu/return
    cmp r5,#0
    beq 2f
    orr r5,r1,r2
    tst r4,r5
    mov r5,#0
    streq r5,[r3,#8]
    b 5f
2:  and r5,r4,r2
    cmp r5,r2
    moveq r5,#1
    beq 6f
    tst r4,r1
    beq 4f
    ldr r2,[r0,#0x200]
    tst r2,#0x10000          @ physical VBlanks, never repeated keypad IRQs
    beq 5f
    ldr r5,[r3,#4]
    add r5,r5,#1
    str r5,[r3,#4]
    cmp r5,#180
    movhs r5,#2
    bhs 6f
    b 5f
4:  mov r5,#0
    str r5,[r3,#4]
5:  mov r1,#0x08000000
    mov r2,#0xae
    strh r2,[r1,#0x8e]
    cmp r6,#0
    pop {r3-r6,lr}
    bxeq lr
    mov r1,#0x08800000
    add r1,r1,#0x600         @ original native cheat interpreter
    bx r1
6:  str r5,[r3]             @ 1: native menu, 2: native Exit Game
    mov r5,#0
    str r5,[r3,#4]
    mov r5,#1
    str r5,[r3,#8]
    mov r1,#0x08000000
    mov r2,#0xae
    strh r2,[r1,#0x8e]
    pop {r3-r6,lr}
    mov pc,#0x08800000       @ untouched stock context capture/resume
    .ltorg
    .org SlotEd_IrqControl+0x14c
.global SlotEd_IrqState
SlotEd_IrqState:
    .word 0,0,0,4,12
