/* Only MCU FIFO effects are simulated. The test calls the production MICC
   freeze helper and the actual return-fade C stage on emulated GBA hardware. */
#include <gba.h>
#include <stdint.h>
#include "slot_emulator_fade.h"
extern const uint16_t slot_splash[];
static void UIAudio_Update(void){}
#define VideoBuffer ((void*)0x06000000)
#include "slot_transition.h"
#define RESULT ((volatile unsigned*)0x0203f000)
#define CHECK(x) do{if(!(x)){RESULT[0]=0xbad;RESULT[1]=__LINE__;for(;;){}}}while(0)
static uint16_t native_blank[6] EWRAM_BSS __attribute__((aligned(4)));
static uint16_t raster[192];
static unsigned packet_pos;
static const uint8_t expected[]={0x2b,0xd4,0x33,0xcc,0x10,
    0,0,0,0,0xe4,0,0x85,0x08,1,0,0,0,0x10,0x13,0,0,0,0};
void SlotEd_TestReturnBegin(void)
{
    CHECK(REG_VCOUNT>=160);
    CHECK(!((*(volatile uint16_t*)0x40000ba)|(*(volatile uint16_t*)0x40000c6)|(*(volatile uint16_t*)0x40000d2)|(*(volatile uint16_t*)0x40000de)));
    CHECK(!(REG_DISPCNT&0x80));
    RESULT[4]++;
}
void SlotEd_TestReturnWrite(uint16_t value)
{
    RESULT[5]=packet_pos;RESULT[6]=value;
    CHECK(packet_pos<sizeof(expected));
    CHECK(value==expected[packet_pos]);packet_pos++;
    if(packet_pos==sizeof(expected)){
        CHECK(REG_BLDCNT==0xff); /* BLDY is write-only on the GBA. */
        native_blank[0]=0x2200; /* MCU's one-byte live-MICC write. */
    }
}
uint16_t SlotEd_TestReturnRead(void){return 0xa0;}
int main(void)
{
    unsigned i,variant;int level;
    irqInit();irqEnable(IRQ_VBLANK);
    RESULT[0]=0x52464144;RESULT[1]=0;
    while(!RESULT[16])VBlankIntrWait();
    variant=RESULT[17];REG_IME=0;
    REG_DISPCNT=(variant&2?MODE_4:MODE_3)|BG2_ENABLE;
    REG_BLDCNT=0;REG_BLDY=0;
    if(variant&2){
        BG_PALETTE[0]=RGB5(31,31,31);BG_PALETTE[1]=RGB5(12,20,10);
        for(i=0;i<240*160/2;i++)((volatile uint16_t*)0x06000000)[i]=0x0101;
    }else{
        BG_PALETTE[0]=RGB5(31,31,31);
        for(i=0;i<240*160;i++)((volatile uint16_t*)0x06000000)[i]=RGB5(12,20,10);
    }
    if(variant&1){
        REG_DISPCNT|=WIN0_ENABLE;
        REG_WIN0H=120;REG_WIN0V=160;REG_WININ=0x1f;REG_WINOUT=0x1f;
    }
    native_blank[0]=0x22a0;native_blank[1]=0x4801;native_blank[2]=0x8002;
    native_blank[3]=0x4770;native_blank[4]=0;native_blank[5]=0x0400;
    RESULT[1]=1;
    while(RESULT[16]!=2){}
    while(REG_VCOUNT!=80){}
    if(variant&1){
        for(i=0;i<192;i++)raster[i]=256;
        REG_DMA0SAD=(unsigned)raster;REG_DMA0DAD=0x04000020;
        REG_DMA0CNT=1;(*(volatile uint16_t*)0x40000ba)=0xa240;
    }
    ((void(*)(unsigned))SLOT_TEST_FREEZE_ADDRESS)(0x04000000);
    CHECK(packet_pos==sizeof(expected));
    CHECK(REG_BLDCNT==0xff);
    CHECK(!((*(volatile uint16_t*)0x40000ba)|(*(volatile uint16_t*)0x40000c6)|(*(volatile uint16_t*)0x40000d2)|(*(volatile uint16_t*)0x40000de)));
    ((void(*)(void))((unsigned)native_blank|1))();
    CHECK(REG_DISPCNT==0);RESULT[1]=2;
    for(i=0;i<20;i++)Slot_EmulatorWaitBlank();
    REG_DISPCNT=MODE_3|BG2_ENABLE;
    for(i=0;i<240*160;i++)((volatile uint16_t*)0x06000000)[i]=RGB5(8,10,18);
    irqInit();irqEnable(IRQ_VBLANK);Slot_FadeIn();
    RESULT[1]=3;
    for(;;)VBlankIntrWait();
}
