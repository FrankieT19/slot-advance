/* Actual FatFs adapter with SDK calls simulated; no inserted card is used. */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
static unsigned init_calls,attach_calls,attached,reads,closes,copies,writes;
static unsigned fail_init,fail_read,fail_close,fail_write,failures,checks;
static void dmaCopy(const void *src,void *dst,unsigned size){copies++;memcpy(dst,src,size);}
#include "../diskio.c"
unsigned char ed_init(void){return 0;}
unsigned char diskInit(void){init_calls++;return fail_init;}
void diskAttach(unsigned char type){attach_calls++;attached=type;}
unsigned char diskRead(unsigned sector,unsigned char *data,unsigned short count)
{reads++;if(fail_read)return 1;for(unsigned i=0;i<count*512;i++)data[i]=(sector+i)&255;return 0;}
unsigned char diskWrite(unsigned sector,void *data,unsigned short count){writes++;return fail_write;}
unsigned char diskCloseRW(void){closes++;return fail_close;}
#define CHECK(c) do{checks++;if(!(c)){failures++;printf("disk check failed at %u\n",__LINE__);}}while(0)
static void reset(unsigned note)
{
    *(volatile uint16_t*)0x080000d0=note;
    init_calls=attach_calls=reads=closes=copies=writes=0;
    fail_init=fail_read=fail_close=fail_write=ready=0;
}
__declspec(dllexport) int run_tests(void)
{
    void *ram=VirtualAlloc((void*)0x02000000,0x40000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    void *cart=VirtualAlloc((void*)0x08000000,0x20000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    CHECK(ram && cart);if(!ram || !cart)return 1;
    for(unsigned type=0;type<4;type++)if(type!=1){
        reset(type);CHECK(disk_initialize(0)==0 && !init_calls && attach_calls==1 && attached==type);
    }
    reset(0xff);CHECK(disk_initialize(0)==0 && init_calls==1 && !attach_calls);
    reset(0xfe);CHECK(disk_initialize(0)==0 && init_calls==1 && !attach_calls);
    reset(0xff);fail_init=9;CHECK(disk_initialize(0)==STA_NOINIT && slot_sd_error==9);
    CHECK(disk_read(0,ram,1,1)==RES_NOTRDY);
    reset(3);CHECK(disk_initialize(1)==STA_NOINIT);CHECK(disk_initialize(0)==0);
    CHECK(direct(ram) && !direct((char*)ram+1) && !direct(cart));
    CHECK(disk_read(0,ram,5,2)==RES_OK && reads==1 && closes==1 && !copies);
    CHECK(((unsigned char*)ram)[0]==5 && ((unsigned char*)ram)[1023]==4);
    reads=closes=copies=0;
    CHECK(disk_read(0,cart,7,2)==RES_OK && reads==2 && closes==2 && copies==2);
    CHECK(((unsigned char*)cart)[0]==7 && ((unsigned char*)cart)[512]==8);
    reads=closes=copies=0;
    CHECK(disk_read(0,(char*)ram+1,10,1)==RES_OK && !copies && reads==1 && closes==1);
    CHECK(((unsigned char*)ram)[1]==10);
    fail_read=1;closes=0;CHECK(disk_read(0,cart,2,1)==RES_ERROR && closes==1);
    fail_read=0;fail_close=1;CHECK(disk_read(0,ram,2,1)==RES_ERROR);
    fail_close=0;CHECK(disk_read(0,ram,0,0)==RES_PARERR);
    CHECK(disk_write(0,ram,2,1)==RES_OK && writes==1);
    fail_write=1;CHECK(disk_write(0,cart,2,1)==RES_ERROR);
    fail_write=0;fail_close=1;CHECK(disk_ioctl(0,CTRL_SYNC,0)==RES_ERROR);
    fail_close=0;CHECK(disk_ioctl(0,CTRL_SYNC,0)==RES_OK);
    CHECK(disk_ioctl(0,GET_SECTOR_COUNT,ram)==RES_PARERR);
    VirtualFree(ram,0,MEM_RELEASE);VirtualFree(cart,0,MEM_RELEASE);
    printf("Native Mini disk adapter: %u checks, %u failures\n",checks,failures);return failures?1:0;
}
