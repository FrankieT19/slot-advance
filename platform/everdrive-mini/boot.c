/* The stock Mini bootloader loads only 128 KiB of GBASYS/GBAOS.gba. */
#include <gba.h>
#include <stdio.h>
#include "fatfs/ff.h"
#include "vendor/cart/cart.h"
static FATFS fs;
static FIL file;
static unsigned short buffer[2048] EWRAM_BSS;
static void fail(const char *message)
{
    REG_BLDCNT=0;REG_BLDY=0;consoleDemoInit();
    iprintf("slot. advance - Mini\n\n%s\n\nCopy the complete SD_CARD\nfolder to the SD card.\n",message);
    for(;;){};
}
int main(void)
{
    REG_IME=0;REG_DISPCNT=MODE_3|BG2_ENABLE;REG_BLDCNT=0xff;REG_BLDY=16;
    REG_TM2CNT_H=0;REG_TM3CNT_H=0;REG_TM2CNT_L=0;REG_TM3CNT_L=0;
    REG_TM2CNT_H=0x83;REG_TM3CNT_H=0x84;
    cart_begin();
    if(f_mount(&fs,"",1)!=FR_OK)fail("Could not read the SD card.");
    if(f_open(&file,"/SLOTADV/MINI.BIN",FA_READ)!=FR_OK)fail("SLOTADV/MINI.BIN is missing.");
    unsigned size=f_size(&file),offset=0;UINT got;
    if(size<192 || size>0x200000)fail("MINI.BIN has the wrong size.");
    while(offset<size){
        unsigned count=size-offset;if(count>sizeof(buffer))count=sizeof(buffer);
        if(f_read(&file,buffer,count,&got)!=FR_OK || got!=count)fail("Could not load MINI.BIN.");
        if(!offset && ((unsigned char*)buffer)[0xb2]!=0x96)fail("MINI.BIN is not a GBA image.");
        if(count&1)((unsigned char*)buffer)[count]=0xff;
        cart_copy_to_rom(buffer,(void*)(0x08400000+offset),(count+1)&~1u);offset+=count;
    }
    if(f_close(&file)!=FR_OK || sd_stop_safe())fail("SD card read did not finish.");
    REG_TM2CNT_H=0;REG_TM3CNT_H=0;
    ((void(*)(void))0x08400000)();for(;;){};
}
