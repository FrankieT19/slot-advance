#include <gba.h>
#include <stdint.h>
#include <string.h>
extern const unsigned char control_start[],control_end[];
static unsigned char code[156] EWRAM_BSS __attribute__((aligned(4)));
static unsigned char io[0x204] EWRAM_BSS __attribute__((aligned(4)));
static volatile unsigned *const result=(unsigned*)0x0203ff00;
static volatile unsigned next_action;
static unsigned checks,forwards;
#define CHECK(x) do{checks++;if(!(x)){result[0]=0xbad;result[1]=__LINE__;for(;;){}}}while(0)
static __attribute__((target("thumb"),noinline)) unsigned sample(unsigned unused){return next_action;}
static void game_irq(void){forwards++;CHECK(*(volatile unsigned short*)0x0200008e==0xaa);}
static void poll(unsigned action,unsigned cheats)
{
    unsigned i;
    memcpy(code,control_start,156);
    for(i=0;i<156;i+=4){
        if(*(unsigned*)(code+i)==0x08800499)*(unsigned*)(code+i)=(unsigned)sample;
        if(*(unsigned*)(code+i)==0xe3a01302)*(unsigned*)(code+i)=0xe3a01402;
    }
    code[0x24]=cheats;next_action=action;
    *(unsigned*)(io+0x200)=0x10000;
    *(unsigned*)0x03007ff4=(unsigned)game_irq;
    register void *r0 __asm__("r0")=io;
    __asm__ volatile("mov lr,pc\n\tbx %1":"+r"(r0):"r"(code):"r1","r2","r3","r12","lr","cc","memory");
}
int main(void)
{
    unsigned cycle,cheats;
    REG_IME=0;
    for(cheats=0;cheats<2;cheats++)for(cycle=0;cycle<4;cycle++){
        volatile unsigned *capture=(unsigned*)0x0203ff20,*cheat=(unsigned*)0x0203ff24;
        unsigned before=*capture,cbefore=*cheat,old=forwards;
        poll(0,cheats);result[2]=*capture;result[3]=*cheat;result[4]=forwards;result[5]=old;result[6]=cheats;CHECK(*capture==before && *cheat==cbefore+cheats && forwards==old+1);
        cbefore=*cheat;poll(1,cheats);result[2]=*capture;result[3]=*cheat;result[4]=forwards;result[5]=old;result[6]=cheats;CHECK(*capture==before+1 && *cheat==cbefore && forwards==old+2);
        poll(2,cheats);result[2]=*capture;result[3]=*cheat;result[4]=forwards;result[5]=old;result[6]=cheats;CHECK(*capture==before+2 && *cheat==cbefore && forwards==old+3);
    }
    result[0]=0x600d;result[1]=checks;for(;;){}
}
