/* Runs through the existing native MICC allocation. Capture/resume stays
   native, with its blank selector patched at upload; cheats keep +0x600. */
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
    @ Let the game finish its display/DMA work before optional cartridge IO.
    push {r3,r12,lr}
    adr lr,4f
    ldr pc,[r0,#-12]
4:
    msr cpsr_c,#0xd2         @ game handlers may have enabled nested IRQs
    mov r1,#0x08000000
    mov r2,#0xaf
    strh r2,[r1,#0x8e]
    @ Never wait for the MCU in a game IRQ. A later IRQ retries once idle.
    ldrh r2,[r1,#0x84]
    tst r2,#1
    movne r0,#0
    bne 1f
    mov r0,#0x04000000
    ldr r1,=0x0880049d
    bl .Lcall_r1
1:  mov r1,#0x08000000
    mov r2,#0xae
    strh r2,[r1,#0x8e]
    pop {r3,r12,lr}
    cmp r0,#0
.global SlotEd_IrqNoCheatsBranch
SlotEd_IrqNoCheatsBranch:
    beq 3f
    push {lr}
    adr lr,2f
    mov r1,#0x08800000
    cmp r0,#0
    addeq r1,r1,#0x600       @ normal poll: run native cheats if enabled
    mov r0,#0x04000000
.Lcall_r1:
    bx r1                   @ menu/return: native capture at +0
2:  pop {lr}
3:  mov r1,#0x08000000
    mov r2,#0xaa
    strh r2,[r1,#0x8e]
    bx lr                   @ original game IRQ has already run exactly once
    .ltorg
    .org SlotEd_IrqTemplate+0x9c
.global SlotEd_IrqTemplateEnd
SlotEd_IrqTemplateEnd:
