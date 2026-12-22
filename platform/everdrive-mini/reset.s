.section .iwram,"ax",%progbits
.arm
.align 2
.global SlotMini_Reset
.type SlotMini_Reset,%function
SlotMini_Reset:
    mov r0,#0
    ldr r1,=0x04000208
    strh r0,[r1]
    ldr r1,=0x040000b8
    str r0,[r1]
    str r0,[r1,#12]
    str r0,[r1,#24]
    str r0,[r1,#36]
    ldr r1,=0x04000102
    strh r0,[r1]
    strh r0,[r1,#4]
    strh r0,[r1,#8]
    strh r0,[r1,#12]
    ldr r1,=0x04000084
    strh r0,[r1]
    @ The BIOS reset clears display state; force black backdrop throughout.
    ldr r1,=0x04000050
    ldr r2,=0x00ff
    strh r2,[r1]
    mov r2,#16
    strh r2,[r1,#4]
    ldr r1,=0x03007ffa
    strb r0,[r1]
    mov r0,#0xfc
    swi 0x010000
    swi 0x000000
1:  b 1b
.size SlotMini_Reset,.-SlotMini_Reset
