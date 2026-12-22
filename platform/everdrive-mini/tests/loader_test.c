/* Production loader, real FatFs, simulated SD/save chip/PSRAM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#define SLOT_MINI_TEST 1
#include "../loader.c"
#include "fatfs/diskio.h"
#include "../vendor/savesd.c"
#include "../vendor/krikzz_reg.c"
#define NSEC 131072u
static unsigned char disk[NSEC][512],psram[0x2000002],chip[131072];
unsigned char savesd_buf[SAVE_BUF_MAX];
static FATFS fs;
static jmp_buf terminal;
static unsigned bank,writes,read_calls,fail_read,fail_restore,phase_started,checks,errors;
static unsigned save_mode,rtc_mode,big_mode,sealed;
static uint32_t regs[0x100];
#define CHECK(c,what) do{checks++;if(!(c)){errors++;printf("FAIL: %s\n",what);}}while(0)
uint16_t *SlotMini_TestRegister16(uint32_t a){return (uint16_t*)&regs[(a&0x3ff)>>2];}
uint32_t *SlotMini_TestRegister32(uint32_t a){return &regs[(a&0x3ff)>>2];}
void SlotMini_TestTerminal(int result){longjmp(terminal,result);}
void SlotMini_TestBegin(void){phase_started=1;}
void SlotMini_Reset(void){SlotMini_TestTerminal(1);}
DSTATUS disk_initialize(BYTE d){return 0;}
DSTATUS disk_status(BYTE d){return 0;}
DRESULT disk_read(BYTE d,BYTE *b,LBA_t s,UINT n)
{if(s>NSEC || n>NSEC-s)return RES_ERROR;memcpy(b,disk[s],n*512);return RES_OK;}
DRESULT disk_write(BYTE d,const BYTE *b,LBA_t s,UINT n)
{if(s>NSEC || n>NSEC-s)return RES_ERROR;memcpy(disk[s],b,n*512);return RES_OK;}
DRESULT disk_ioctl(BYTE d,BYTE c,void *b)
{if(c==GET_SECTOR_COUNT)*(DWORD*)b=NSEC;else if(c==GET_BLOCK_SIZE)*(DWORD*)b=1;else if(c==GET_SECTOR_SIZE)*(WORD*)b=512;return RES_OK;}
int sd_read(uint32_t sector,void *b,unsigned n)
{read_calls++;return fail_read==read_calls?SD_E_READ:disk_read(0,b,sector,n)==RES_OK?0:SD_E_READ;}
int sd_stop(void){return 0;}
int sd_stop_safe(void){return 0;}
int storage_write_batch(int on){return 0;}
void cart_set_save(unsigned n){save_mode=n;}
void cart_set_rtc(int n){rtc_mode=n;}
void cart_set_big_rom(int n){big_mode=n;}
void cart_set_rom_bank(int n){bank=n;}
void cart_seal(void){sealed=1;}
void cart_copy_to_rom(const void *src,void *dst,uint32_t bytes)
{
    uintptr_t address=(uintptr_t)dst;unsigned offset=(unsigned)(address-0x08000000)+bank*0x1000000;
    if(address<0x08000000 || address+bytes>0x09000000 || offset+bytes>sizeof(psram))SlotMini_TestTerminal(3);
    memcpy(psram+offset,src,bytes);writes++;
}
void savexfer_to_cart(unsigned char type,unsigned char *src,unsigned len)
{memcpy(chip,src,len);if(fail_restore && len)chip[0]^=1;}
void savexfer_from_cart(unsigned char type,unsigned char *dst,unsigned len){memcpy(dst,chip,len);}
void savexfer_eeprom_shadow(unsigned char *dst,unsigned len)
{for(unsigned i=0;i<len;i++)dst[i]=0xfe|((chip[i>>3]>>(7-(i&7)))&1);}
static void fresh(void)
{
    unsigned char work[4096];
    f_mount(0,"",0);memset(disk,0,sizeof disk);
    MKFS_PARM parameters={.fmt=FM_FAT32|FM_SFD,.au_size=512};
    CHECK(f_mkfs("",&parameters,work,sizeof work)==FR_OK,"format test card");
    CHECK(f_mount(&fs,"",1)==FR_OK,"mount test card");
    f_mkdir("GBASYS");f_mkdir("GBASYS/sys");f_mkdir("GBASYS/emu");f_mkdir("GBASYS/save");
    f_mkdir("Games");f_mkdir("Games/GBA");f_mkdir("Games/GB");
    memset(chip,0x5a,sizeof chip);memset(psram,0xcc,sizeof psram);
    writes=read_calls=fail_read=fail_restore=phase_started=sealed=0;
    bank=save_mode=rtc_mode=big_mode=0;savesd_kreg_warn=0;
}
static unsigned char pattern(unsigned offset){return (unsigned char)((offset*13u+(offset>>12)*7u)%251);}
static void romfile(const char *path,unsigned size,int gba,int signature)
{
    FIL file;UINT n;unsigned char data[2048];
    CHECK(f_open(&file,path,FA_WRITE|FA_CREATE_ALWAYS)==FR_OK,"create ROM");
    for(unsigned base=0;base<size;){
        unsigned count=size-base;if(count>sizeof data)count=sizeof data;
        for(unsigned i=0;i<count;i++)data[i]=pattern(base+i);
        if(!base && gba)data[0xb2]=0x96;
        /* Split both save/RTC signatures across 2 KiB read boundaries. */
        if(signature){
            const char *signatures[]={"FLASH1M_V123","SIIRTC_V001"};
            for(unsigned s=0;s<2;s++)for(unsigned j=0;j<11;j++){
                unsigned at=(s+1)*2048-4+j;
                if(at>=base && at<base+count)data[at-base]=signatures[s][j];
            }
        }
        CHECK(f_write(&file,data,count,&n)==FR_OK && n==count,"write ROM");base+=count;
    }
    CHECK(f_close(&file)==FR_OK,"close ROM");
}
static int launch(const char *path,unsigned platform,unsigned save,unsigned rtc,int stock)
{
    int result=setjmp(terminal);
    if(result)return result;
    const char *error=SlotMini_Load(path,platform,save,rtc,stock);
    CHECK(error!=0,"preflight returns an error message");return 0;
}
static int matches(unsigned start,unsigned size,int gba)
{for(unsigned i=0;i<size;i++)if(psram[start+i]!=(gba && i==0xb2?0x96:pattern(i)))return 0;return 1;}
__declspec(dllexport) int run_tests(void)
{
    unsigned sizes[]={192,512,32769,0xffffff,0x1000000,0x1000001,0x2000000};
    for(unsigned i=0;i<sizeof sizes/sizeof *sizes;i++){
        fresh();romfile("Games/GBA/Test.gba",sizes[i],1,0);
        CHECK(launch("/Games/GBA/Test.gba",0,5,0,0)==1,"GBA launch reaches BIOS reset");
        CHECK(matches(0,sizes[i],1),"complete ROM including final byte and upper bank");
        CHECK(bank==0 && sealed && big_mode==(sizes[i]>0x1000000),"final cartridge configuration");
        CHECK(save_mode==CART_SAVE_NONE,"explicit no-save override");
        if(sizes[i]&1)CHECK(psram[sizes[i]]==0xff,"odd ROM is padded safely");
    }
    fresh();romfile(SLOT_MINI_EMULATOR,76036,1,0);
    romfile("Games/GB/Test.gb",0x1000000,0,0);
    CHECK(launch("/Games/GB/Test.gb",1,0,0,0)==1,"emulator launch");
    CHECK(matches(0,76036,1) && matches(76036,0x1000000,0),"non-sector-aligned emulator append crosses 16 MiB correctly");
    CHECK(save_mode==CART_SAVE_SRAM && !rtc_mode,"emulator hardware settings");
    fresh();romfile("Games/GBA/Test.gba",8192,1,1);
    CHECK(launch("/Games/GBA/Test.gba",0,0,0,0)==1,"signature-detected launch");
    CHECK(save_mode==CART_SAVE_FLASH128 && rtc_mode,"save and RTC signatures spanning read boundaries");
    fresh();romfile("Games/GBA/Test.gba",8192,1,0);fail_read=2;
    CHECK(launch("/Games/GBA/Test.gba",0,5,0,0)==2 && writes==1,"mid-load SD failure never returns to overwritten frontend");
    CHECK(!sealed,"failed image is never started");
    fresh();romfile("Games/GBA/Test.gba",8192,1,0);fail_read=1;
    CHECK(launch("/Games/GBA/Test.gba",0,5,0,0)==2 && !writes,"first destructive-phase read failure stays in RAM");
    fresh();romfile("Games/GBA/Test.gba",8192,1,0);fail_restore=1;
    CHECK(launch("/Games/GBA/Test.gba",0,2,0,0)==0 && !phase_started && !writes,"save readback failure blocks ROM writes");
    fresh();romfile("Games/GBA/Test.gba",8192,1,0);
    f_mkdir("GBASYS/sys/registery.tmp");f_mkdir("GBASYS/sys/registery.tmp/x");
    CHECK(launch("/Games/GBA/Test.gba",0,2,0,0)==0 && !phase_started,"registry write failure blocks game launch");
    CHECK(!savesd_idle(),"failed registration cannot silently switch games");
    for(unsigned i=0;i<32768;i++)if(chip[i]!=0xff){CHECK(0,"pending record matches restored target, never old save");break;}
    fresh();romfile("Games/GBA/Test.gba",0x2000001,1,0);
    CHECK(launch("/Games/GBA/Test.gba",0,0,0,0)==0 && !phase_started,"reject games beyond 32 MiB");
    fresh();
    FIL file,other;UINT count;unsigned char data[512]={0};
    f_open(&file,"Games/GBA/Test.gba",FA_WRITE|FA_CREATE_ALWAYS);
    f_open(&other,"fragment.bin",FA_WRITE|FA_CREATE_ALWAYS);
    for(unsigned i=0;i<520;i++){
        data[0xb2]=i?0:0x96;
        f_write(&file,data,512,&count);f_sync(&file);
        f_write(&other,data,512,&count);f_sync(&other);
    }
    f_close(&file);f_close(&other);
    CHECK(launch("/Games/GBA/Test.gba",0,5,0,0)==0 && !phase_started,"oversized fragment map is rejected before ROM writes");
    printf("Mini loader: %u checks, %u failures\n",checks,errors);return errors?1:0;
}
