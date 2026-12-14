.syntax unified
.thumb
.section .text,"ax",%progbits
.global SlotEd_HookLoader
.type SlotEd_HookLoader,%function
.thumb_func
SlotEd_HookLoader:
    @ No MCU accesses until the entire hook and its driver are in IWRAM.
    @ Preserve r0 (boot mode), r4 (callee-saved) and the native return LR.
    push {r4}
    ldr r1,=SLOT_ED_HOOK_IMAGE_ROM
    ldr r2,=SLOT_ED_HOOK_IMAGE_RAM
    ldr r3,=SLOT_ED_HOOK_IMAGE_END
1:
    cmp r2,r3
    bhs 2f
    ldmia r1!,{r4}
    stmia r2!,{r4}
    b 1b
2:
    pop {r4}
    ldr r3,=SLOT_ED_HOOK_ENTRY
    bx r3
.ltorg
