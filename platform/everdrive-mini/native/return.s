/* Adapted from ValadAmoleo/Amoleo-OS @ b7da734217d193bf255be27dc14034289856478d; GPL-3.0-or-later. */
@ Put the stock menu's memory back and return into its stub with r0 = action.
@ Runs from cartridge memory and uses no RAM until the copies are done.
#include "handover.h"
    .section .text.x5_return,"ax",%progbits
    .arm
    .align 2
    .global SlotMini_Return
    .type SlotMini_Return,%function
SlotMini_Return:
    mov r12,r0
    mov r3,#0x04000000
    mov r2,#0
    str r2,[r3,#0x208]          @ IME off
    strh r2,[r3,#0xBA]          @ DMA 0-3 off
    strh r2,[r3,#0xC6]
    strh r2,[r3,#0xD2]
    strh r2,[r3,#0xDE]
    add r1,r3,#0x100
    strh r2,[r1,#0x02]          @ timers off
    strh r2,[r1,#0x06]
    strh r2,[r1,#0x0A]
    strh r2,[r1,#0x0E]
    strh r2,[r3,#0x84]          @ sound off
    add r3,r3,#0xD4             @ DMA3
    ldr r0,=SLOT_MINI_SNAP_EWRAM
    mov r1,#0x02000000
    ldr r2,=0x84000000          @ 32-bit, 0x10000 words
    bl copy
    ldr r0,=SLOT_MINI_SNAP_IWRAM
    mov r1,#0x03000000
    ldr r2,=0x84002000
    bl copy
    ldr r0,=SLOT_MINI_SNAP_VRAM
    mov r1,#0x06000000
    ldr r2,=0x84006000
    bl copy
    ldr r0,=SLOT_MINI_SNAP_PAL
    mov r1,#0x05000000
    ldr r2,=0x84000100
    bl copy
    ldr r0,=SLOT_MINI_SNAP_STATE
    mov r3,#0x04000000
    ldr r1,[r0,#16]             @ waitcnt
    add r2,r3,#0x200
    strh r1,[r2,#0x04]
    ldr r1,[r0,#20]             @ dispcnt
    strh r1,[r3]
    ldr r1,[r0,#24]             @ bg0cnt, bg1cnt
    str r1,[r3,#0x08]
    ldr r1,[r0,#28]             @ bg2cnt, bg3cnt
    str r1,[r3,#0x0C]
    mov r1,#0
    add r2,r3,#0x10
    str r1,[r2],#4              @ scroll
    str r1,[r2],#4
    str r1,[r2],#4
    str r1,[r2],#4
    mov r1,#0xff
    strh r1,[r3,#0x50]          @ remain black through native launch
    mov r1,#16
    strh r1,[r3,#0x54]
    ldr r1,[r0,#12]             @ dispstat
    strh r1,[r3,#0x04]
    add r2,r3,#0x200
    mvn r1,#0
    strh r1,[r2,#0x02]          @ acknowledge pending interrupts
    ldr r1,[r0,#8]              @ ie
    strh r1,[r2,#0x00]
    ldr sp,[r0,#0]
    ldr r1,[r0,#4]              @ ime
    strh r1,[r2,#0x08]
    mov r0,r12
    ldmfd sp!,{r4-r11,lr}
    bx lr
copy:
    str r0,[r3]
    str r1,[r3,#4]
    str r2,[r3,#8]
    nop
    nop
    bx lr
    .ltorg
