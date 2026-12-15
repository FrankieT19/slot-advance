#include <gba.h>
#include <stdint.h>
#include <string.h>
extern const unsigned char control_start[],control_end[];
static unsigned char code[352] EWRAM_BSS __attribute__((aligned(4)));
static unsigned char io[0x204] EWRAM_BSS __attribute__((aligned(4)));
static volatile unsigned *const result=(unsigned*)0x0203ff00;
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){result[0]=0xbad;result[1]=__LINE__;for(;;){}}}while(0)
static unsigned *state(void){return (unsigned*)(code+0x14c);}
static void poll(unsigned held,unsigned frame)
{
    register void *r0 __asm__("r0")=io;
    register unsigned r2 __asm__("r2")=0;
    *(unsigned*)(io+0x130)=held^0x3ff;
    *(unsigned*)(io+0x200)=frame?0x10000:0x10000000;
    __asm__ volatile("mov lr,pc\n\tbx %2":"+r"(r0),"+r"(r2):"r"(code):"r1","r3","lr","cc","memory");
}
static void reset(unsigned hold,unsigned menu)
{
    memcpy(code,control_start,control_end-control_start);
    /* Replace the native context-capture tail call with bx lr in this fixture.
       The action flag and release gate are real; MCU/context copy is not. */
    unsigned i;
    for(i=0;i<0x14c;i+=4)if(*(unsigned*)(code+i)==0xe3a0f522)*(unsigned*)(code+i)=0xe12fff1e;
    for(i=0;i<0x14c;i+=4)if(*(unsigned*)(code+i)==0x08061020)*(unsigned*)(code+i)=(unsigned)state();
    state()[0]=state()[1]=state()[2]=0;state()[3]=hold;state()[4]=menu;
}
int main(void)
{
    unsigned i,key;
    irqInit();irqEnable(IRQ_VBLANK);
    for(key=1;key<=512;key<<=1){
        unsigned menu=key==1?12:3;
        reset(key,menu);
        for(i=0;i<179;i++){poll(key,1);CHECK(!state()[0]);poll(key,0);CHECK(!state()[0]);}
        poll(key,1);CHECK(state()[0]==2 && state()[2]);
        state()[0]=0;for(i=0;i<200;i++)poll(key,1);CHECK(!state()[0]);
        poll(0,1);for(i=0;i<180;i++)poll(key,1);CHECK(state()[0]==2);
        reset(key,menu);for(i=0;i<170;i++)poll(key,1);poll(0,1);
        for(i=0;i<179;i++)poll(key,1);CHECK(!state()[0]);
        poll(menu,1);CHECK(state()[0]==1 && !state()[1]);
        state()[0]=0;poll(menu,1);CHECK(!state()[0]);poll(0,1);poll(menu,1);CHECK(state()[0]==1);
    }
    reset(0,12);for(i=0;i<400;i++)poll(4,1);CHECK(!state()[0]);poll(12,1);CHECK(state()[0]==1);
    result[0]=0x600d;result[1]=checks;for(;;){}
}
