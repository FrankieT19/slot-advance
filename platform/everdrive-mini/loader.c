/* Prepare in ROM; stream from IWRAM once the frontend can be overwritten. */
#include <stdint.h>
#include <string.h>
#include "fatfs/ff.h"
#include "vendor/cart/cart.h"
#include "vendor/savesd.h"
#include "vendor/savexfer.h"
#include "vendor/savetype.h"
#include "loader.h"
#ifdef SLOT_MINI_TEST
#define RAM
uint16_t *SlotMini_TestRegister16(uint32_t address);
uint32_t *SlotMini_TestRegister32(uint32_t address);
void SlotMini_TestTerminal(int result) __attribute__((noreturn));
void SlotMini_TestBegin(void);
#define HW16(address) (*SlotMini_TestRegister16(address))
#define HW32(address) (*SlotMini_TestRegister32(address))
#else
#define RAM __attribute__((section(".iwram"),long_call,noinline))
#define HW16(address) (*(volatile uint16_t*)(address))
#define HW32(address) (*(volatile uint32_t*)(address))
#endif
#define MAX_RUNS 512
typedef struct {uint32_t sector,bytes,destination;} MiniRun;
static MiniRun runs[MAX_RUNS] __attribute__((section(".sbss")));
#define clmt ((DWORD*)savesd_buf)
#define CLMT_WORDS (MAX_RUNS*2+2)
static unsigned run_count,total_bytes,save_kind,has_rtc;
static unsigned char block[2048+SIG_KEEP] __attribute__((aligned(4),section(".sbss")));
static unsigned char header[192];

int SlotMini_Recover(void)
{
    savesd_kreg_warn=0;savesd_dump_pending();
    return savesd_idle();
}
static int map_file(FIL *file,unsigned destination)
{
    uint32_t remaining=f_size(file);FATFS *fs=file->obj.fs;
    if(!remaining || remaining>0x2000000u-destination)return 0;
    file->cltbl=clmt;clmt[0]=CLMT_WORDS;
    if(f_lseek(file,CREATE_LINKMAP)!=FR_OK)return 0;
    for(unsigned k=1;k+1<clmt[0] && clmt[k] && remaining;k+=2){
        if(run_count==MAX_RUNS || clmt[k+1]<2)return 0;
        uint32_t bytes=clmt[k]*(uint32_t)fs->csize*512;
        if(bytes>remaining)bytes=remaining;
        MiniRun *r=&runs[run_count++];
        r->sector=fs->database+(clmt[k+1]-2)*(uint32_t)fs->csize;
        r->bytes=bytes;r->destination=destination;
        destination+=bytes;remaining-=bytes;
    }
    return !remaining;
}
static uint32_t fingerprint(const unsigned char *p,unsigned n)
{uint32_t h=2166136261u;while(n--)h=(h^*p++)*16777619u;return h;}
/* Never return to ROM after the first write. Even an SD read error could
   happen after the game has replaced our code or static artwork. */
static void stream_game(void) RAM __attribute__((noreturn));
static void stream_game(void)
{
    unsigned copied=0;
    HW16(0x04000208)=0;
    HW16(0x04000082)=0;
    HW32(0x040000c4)=0;
    HW16(0x04000102)=0;
    HW16(0x04000106)=0;
#ifdef SLOT_MINI_TEST
    SlotMini_TestBegin();
#endif
    cart_set_big_rom(0);
    for(unsigned i=0;i<run_count;i++){
        uint32_t sector=runs[i].sector,left=runs[i].bytes,dst=runs[i].destination;
        while(left){
            unsigned bytes=left>2048?2048:left;
            unsigned sectors=(bytes+511)>>9;
            if(sd_read(sector,block,sectors))goto failed;
            if(bytes&1)block[bytes]=0xff;
            unsigned offset=0;
            while(offset<bytes){
                unsigned chunk=bytes-offset,room=0x1000000u-((dst+offset)&0xffffffu);
                if(chunk>room)chunk=room;
                cart_set_rom_bank((dst+offset)>>24);
                cart_copy_to_rom(block+offset,(void*)(0x08000000u+((dst+offset)&0xffffffu)),(chunk+1)&~1u);
                offset+=chunk;
            }
            dst+=bytes;left-=bytes;copied+=bytes;sector+=sectors;
        }
    }
    if(sd_stop() || copied!=total_bytes)goto failed;
    cart_set_rom_bank(0);cart_set_big_rom(total_bytes>0x1000000u);
    cart_set_rtc(has_rtc);cart_set_save(save_kind);cart_seal();SlotMini_Reset();
failed:
    /* Black rather than executing a partly overwritten frontend. Restart
       retries pending-save recovery before another game can be launched. */
    HW16(0x04000050)=0xff;
    HW16(0x04000054)=16;
#ifdef SLOT_MINI_TEST
    SlotMini_TestTerminal(2);
#endif
    for(;;){};
}
const char *SlotMini_Load(const char *path,unsigned platform,unsigned save,unsigned rtc,int stock)
{
    FIL file;UINT got;FRESULT result;unsigned db=DB_NONE,length=0;unsigned char rank=0,rtc_sig=0;
    run_count=0;total_bytes=0;has_rtc=0;save_kind=0;
    if(!SlotMini_Recover())return "Pending save needs attention";
    if(platform){
        if(f_open(&file,SLOT_MINI_EMULATOR,FA_READ)!=FR_OK)return "GB/GBC emulator is missing";
        unsigned size=f_size(&file);
        result=f_read(&file,header,sizeof(header),&got);
        int ok=result==FR_OK && got==sizeof(header) && header[0xb2]==0x96 && !(size&3) && map_file(&file,0);
        if(f_close(&file)!=FR_OK)ok=0;
        if(!ok)return "GB/GBC emulator is invalid";
        total_bytes=size;
    }
    if(f_open(&file,path,FA_READ)!=FR_OK)return "Game could not be opened";
    unsigned size=f_size(&file),prefix=total_bytes;
    int ok=size>=(platform?0x150:192) && size<=0x2000000u-prefix;
    if(ok && !platform){
        ok=f_read(&file,header,sizeof(header),&got)==FR_OK && got==sizeof(header) && header[0xb2]==0x96;
        if(ok && !stock){
            save_rank=0;save_rtc_sig=0;unsigned keep=0;
            ok=f_lseek(&file,0)==FR_OK;
            while(ok && f_tell(&file)<size){
                ok=f_read(&file,block+SIG_KEEP,2048,&got)==FR_OK && got>0;
                if(ok)scan_save_chunk(block,got,&keep);
            }
            rank=save_rank;rtc_sig=save_rtc_sig;
        }
    }
    if(ok)ok=map_file(&file,prefix);
    if(f_close(&file)!=FR_OK)ok=0;
    if(!ok)return "Invalid or fragmented game";
    total_bytes+=size;
    if(!stock){
        db=platform?DB_SRM:savesd_rank_to_db(rank);
        if(!platform && save && save!=255)db=save==5?DB_NONE:save;
        has_rtc=platform?0:rtc==1?1:rtc==2?0:rtc_sig;
        save_kind=savesd_bi_type(db);
        length=savesd_prepare_ex(path,db,platform!=0);
        if(savesd_read_error)return "Save could not be read";
        if(sd_stop_safe())return "SD card read failed";
        /* Restore and verify BEFORE marking this game pending. A failed
           ROM load can therefore never write the previous game's save into it. */
        uint32_t expected=fingerprint(savesd_buf,length);
        savexfer_to_cart(save_kind,savesd_buf,length);
        savexfer_from_cart(save_kind,savesd_buf,length);
        if(fingerprint(savesd_buf,length)!=expected)return "Save could not be restored";
        if(!savesd_register_ex(path,header,total_bytes,db,has_rtc,platform!=0))return "Save registry write failed";
    }
    if(sd_stop_safe())return "SD card write failed";
    stream_game();
}
