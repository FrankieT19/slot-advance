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
    push {r2,r3,r12,lr}
    adr lr,1f
    ldr r1,=0x08800499
    bx r1
1:  pop {r2,r3,r12,lr}
    cmp r0,#0
    cmpeq r2,#0
    beq 3f
    push {lr}
    adr lr,2f
    mov r1,#0x08800000
    cmp r0,#0
    addeq r1,r1,#0x600       @ normal poll: run native cheats if enabled
    mov r0,#0x04000000
    bx r1                   @ menu/return: native capture at +0
2:  pop {lr}
3:  mov r1,#0x08000000
    mov r2,#0xaa
    strh r2,[r1,#0x8e]
    mov r0,#0x04000000
    ldr pc,[r0,#-12]
    .ltorg
    .org SlotEd_IrqTemplate+0x9c
.global SlotEd_IrqTemplateEnd
SlotEd_IrqTemplateEnd:
