/* slot. advance on the EverDrive GBA Mini register/SD interface. */
#include <gba.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "fatfs/ff.h"
#include "sdk/everdrive.h"
#include "vendor/rtc.h"
#include "loader.h"
#define SLOT_EVERDRIVE_MINI 1
#define SLOT_CONFIG "/SLOTADV/MINI.TXT"
#define SLOT_CONFIG_TMP "/SLOTADV/MINI.TMP"
#define SLOT_CONFIG_BAK "/SLOTADV/MINI.BAK"
#define SLOT_EMULATOR_GUIDE "Copy GBASYS/emu to card"
#define SLOT_GAME_PREFS_DIR "/SYSTEM/SLOT/MINI/GAMES"
#define MAX_files 512
#define MAX_path_len 256
#define MAX_pReadCache_size 0x20000
#define LAUNCHER_FILE_LIST_PSRAM_ADDRESS 0x087A0000u
#define LAUNCHER_VIEW_LIST 0
#define SD_list 0
#define VideoBuffer ((u16*)0x06000000)
typedef struct {char filename[100];unsigned filesize;} FM_FILE_FS;
#define pFilename_buffer ((FM_FILE_FS*)LAUNCHER_FILE_LIST_PSRAM_ADDRESS)
static FM_FILE_FS pFilename_temp;
unsigned char pReadCache[MAX_pReadCache_size] EWRAM_BSS;
static signed char g_ui_audio_buffer[8192] EWRAM_BSS __attribute__((aligned(4)));
static char currentpath[256];
static unsigned folder_total,game_total_SD,recents_view_active,launcher_active_page;
static unsigned gl_show_Thumbnail,launcher_carousel_animations,launcher_sounds_enabled=1,slot_loading_dark;
static unsigned gl_reset_on,gl_rts_on,gl_sleep_on,gl_boot_mode_pref;
static FIL gfile;static DIR dir;static FILINFO fileinfo;
static FATFS filesystem;
static void delay(unsigned ticks){while(ticks--)__asm__ volatile("nop");}
#include "slot_audio_driver.h"
static void UIAudio_PlayBack(void){}
static void SetPSRampage(unsigned page){(void)page;}
static void Launcher_StoreFileRecord(unsigned index,const char *name,unsigned size)
{
    FM_FILE_FS *records=(FM_FILE_FS*)pReadCache;
    memset(&pFilename_temp,0,sizeof(pFilename_temp));
    size_t length=strlen(name);
    if(length>=sizeof(pFilename_temp.filename))return;
    memcpy(pFilename_temp.filename,name,length+1);
    pFilename_temp.filesize=size;
    memcpy(&records[index],&pFilename_temp,sizeof(pFilename_temp));
}
static void Sort_file(unsigned count)
{
    unsigned gap,i,j;
    FM_FILE_FS *records=(FM_FILE_FS*)pReadCache;
    FM_FILE_FS item,probe;
    /* The framebuffer is scratch while the already-presented blank shelf is
       scanned. Sort locally, then transfer once instead of one MCU command
       for every comparison/move in a large library. */
    for(gap=count/2;gap;gap/=2)for(i=gap;i<count;i++){
        memcpy(&item,&records[i],sizeof(item));
        for(j=i;j>=gap;j-=gap){
            memcpy(&probe,&records[j-gap],sizeof(probe));
            if(strcasecmp(probe.filename,item.filename)<=0)break;
            memcpy(&records[j],&probe,sizeof(probe));
        }
        memcpy(&records[j],&item,sizeof(item));
    }
    if(count)dmaCopy(records,pFilename_buffer,count*sizeof(*records));
}

#define UNBCD(x) (((x)&15)+(((x)>>4)*10))
static unsigned bcd(unsigned n){return (n/10)*16+n%10;}
static void rtc_enable(void){}
static void rtc_disenable(void){ed_rtc_off();}
static void rtc_get(unsigned char datetime[7])
{
    rtc_t t;if(!rtc_read(&t)){memset(datetime,0xff,7);return;}
    const unsigned char *d=(const unsigned char*)&t;
    for(unsigned i=0;i<7;i++)datetime[i]=bcd(d[i]);
}
static void rtc_gettime(unsigned char time[3]){unsigned char d[7];rtc_get(d);memcpy(time,d+4,3);}
static void rtc_set(unsigned char datetime[7]){rtc_t t;memcpy(&t,datetime,7);rtc_write(&t);}
static void wait_btn(void)
{
    unsigned armed=0;
    do{VBlankIntrWait();UIAudio_Update();scanKeys();if(!keysHeld())armed=1;}
    while(!armed || !(keysDown()&(KEY_A|KEY_B)));
}
static void Launcher_BeginLaunchScreen(void){}
static void Launcher_EndLaunchIndicator(void){}
static void Slot_SetAddonOptions(unsigned t,unsigned h,unsigned m){(void)t;(void)h;(void)m;}
static unsigned SD_list_MENU(unsigned index,unsigned select,unsigned recent);
/* Native Mini OS resolves the emulator from GBASYS/emu. */
static unsigned SlotEd_EmulatorReady(unsigned platform){(void)platform;return 1;}
#include "../everdrive-pro/frontend.h"
static void SlotMini_Error(const char *message)
{REG_BLDCNT=0;REG_BLDY=0;UIAudio_Init();Slot_Message(message,"Check the SD card");wait_btn();}
unsigned char diskCloseRW(void);
extern unsigned slot_sd_error;
static void SlotMini_Leave(unsigned action)
{
    Slot_CancelArt();
    if(f_mount(0,"",0)!=FR_OK || diskCloseRW()){
        SlotMini_Error("SD card did not finish");UIAudio_Stop();SlotMini_Return(SLOT_MINI_BROWSER);
    }
    Slot_FadeBlack();UIAudio_Stop();SlotMini_Return(action);
}
static void SlotEd_NativeMenu(void)
{
    Slot_CancelArt();Slot_ClearNav();
    if(!Slot_SaveConfig()){SlotMini_Error("Settings write failed");return;}
    SlotMini_Leave(SLOT_MINI_BROWSER);
}
static unsigned SD_list_MENU(unsigned index,unsigned select,unsigned recent)
{
    (void)select;(void)recent;char path[256];SlotGameOptions game;
    int n=slot_platform==SLOT_FAVOURITES?snprintf(path,sizeof(path),"%s",Slot_FavouriteAt(index)->path):
        snprintf(path,sizeof(path),"%s/%s",currentpath,Slot_GameFilename(index));
    if(n<1 || n>255){SlotMini_Error("Game path is too long");return 0;}
    if(!Slot_GameLoad(path,&game)){SlotMini_Error("Game options unavailable");return 0;}
    /* Cartridge RAM accepts halfword writes, never C library byte stores. */
    const unsigned char *from=(const unsigned char*)path;
    volatile uint16_t *to=(volatile uint16_t*)SLOT_MINI_MAILBOX;
    memset(path+n,0,sizeof(path)-n);
    for(unsigned i=0;i<sizeof(path);i+=2)*to++=from[i]|((uint16_t)from[i+1]<<8);
    *(volatile uint16_t*)(SLOT_MINI_MAILBOX+256)=(Slot_GamePlatform(index)?0:Slot_GameSaveType(&game)|(game.features<<8));
    SlotMini_Leave(SLOT_MINI_LAUNCH);return 0;
}
int main(void)
{
    REG_IME=0;REG_DISPCNT=MODE_3|BG2_ENABLE;REG_BLDCNT=0xff;REG_BLDY=16;
    irqInit();irqSet(IRQ_VBLANK,Slot_VBlank);irqEnable(IRQ_VBLANK);UIAudio_Init();
    slot_frame=(uint16_t*)pReadCache;
    if(f_mount(&filesystem,"",1)!=FR_OK){
        SlotMini_Error("SD card could not be read");UIAudio_Stop();SlotMini_Return(SLOT_MINI_BROWSER);
    }
    /* The native menu has already completed any pending save backup. */
    Slot_BootSplash();f_mkdir("/SLOTADV");
    f_mkdir("/SYSTEM");f_mkdir("/SYSTEM/SLOT");f_mkdir("/SYSTEM/SLOT/MINI");
    Slot_Run();
}
