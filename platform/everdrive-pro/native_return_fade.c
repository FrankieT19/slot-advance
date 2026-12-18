/* Called from MICC only after a committed hold exit, at VBlank with all
   game DMA stopped. Menu PSRAM may now be mapped without disrupting it.
   This stage runs from menu ROM, leaving the game's RAM and native save
   handling alone. Ordinary in-game-menu requests never enter this code. */
#include <stdint.h>
#include "slot_emulator_fade.h"
#ifdef SLOT_ED_RETURN_TEST
extern void SlotEd_TestReturnBegin(void);
extern void SlotEd_TestReturnWrite(uint16_t value);
extern uint16_t SlotEd_TestReturnRead(void);
#define FIFO_WRITE(value) SlotEd_TestReturnWrite(value)
#define STATUS_READ() SlotEd_TestReturnRead()
#else
#define FIFO_WRITE(value) (ed[0]=(value))
#define STATUS_READ() ed[2]
#endif

static void capture_without_white(void)
{
    volatile uint16_t *ed=(volatile uint16_t*)0x08000080;
    /* One-byte FCI write: change only the committed return's live MICC
       MOVS r2,#0xa0 (forced blank) to MOVS r2,#0 (black backdrop after fade).
       The normal menu's code is installed unchanged at every launch/resume. */
    static const uint8_t command[]={0x2b,0xd4,0x33,0xcc,0x10,
        0,0,0,0,0xe4,0,0x85,0x08,1,0,0,0,0x10,0x13,0,0,0,0};
    unsigned i;uint16_t a,b;
    for(i=0;i<sizeof(command);i++)FIFO_WRITE(command[i]);
    do{a=STATUS_READ();b=STATUS_READ();}while((a&1) && a!=b);
}

void SlotEd_ReturnFade(void)
{
    *(volatile uint16_t*)0x04000208=0;
#ifdef SLOT_ED_RETURN_TEST
    SlotEd_TestReturnBegin();
#endif
    *(volatile uint16_t*)0x04000084=0;
    Slot_EmulatorFadeBlack();
    capture_without_white();
}
