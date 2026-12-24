/* Adapted from ValadAmoleo/Amoleo-OS @ b7da734217d193bf255be27dc14034289856478d; GPL-3.0-or-later. */
/* Takes the place of the stock menu's file browser (and fits in the space of
   its diagnostics menu): load our front end, let it choose, then start the
   game with the stock menu's own code. Holding B at power on skips it all. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#include "handover.h"

#define STOCK(type,offset) ((type)(0x02000000u+(offset)+1u))
#define CLEAR()        STOCK(void(*)(void),0x6a3c)()
#define LINE(row)      STOCK(void(*)(unsigned),0x6bac)(row)
#define PRINT(text)    STOCK(void(*)(const char*),0x6e70)(text)
#define OPEN(path)     STOCK(int(*)(const char*,int),0x35d8)(path,1)
#define SIZE()         STOCK(u32(*)(void),0x373c)()
#define READ(to,bytes) STOCK(int(*)(void*,u32),0x3630)(to,bytes)
#define CLOSE()        STOCK(int(*)(void),0x361c)()
#define MOUNT()        STOCK(int(*)(void),0x3410)()
#define STOP_READ()    STOCK(int(*)(void),0x1f7c)()
#define SELECT(path)   STOCK(int(*)(char*,int),0x252c)(path,1)
#define COMMIT()       STOCK(int(*)(void),0x24b0)()
#define START()        STOCK(int(*)(void),0x2764)()
#define NATIVE_BROWSER() STOCK(int(*)(void),0x30ec)()
static int BROWSER(void) { *(volatile u16*)0x04000050=0;*(volatile u16*)0x04000054=0;return NATIVE_BROWSER(); }
#define KEYS()         (~*(volatile u16*)0x04000130u&0x3ffu)

#define SlotMini_Handover() ((int(*)(void))SLOT_MINI_HANDOVER_ENTRY)()

static void show(const char *text,int code)
{
    static const char hex[]="0123456789ABCDEF";
    char line[3];
    line[0]=hex[(code>>4)&15];line[1]=hex[code&15];line[2]=0;
    *(volatile u16*)0x04000050=0;*(volatile u16*)0x04000054=0;
    CLEAR();
    LINE(7);PRINT(text);
    LINE(9);PRINT(line);
    LINE(11);PRINT("B: stock menu");
    while(!(KEYS()&2));
    while(KEYS()&2);
}

__attribute__((section(".text.entry"),used))
int SlotMini_NativeEntry(void)
{
    char path[256];
    const char *from=(const char*)SLOT_MINI_MAILBOX;
    unsigned i;
    int result;
    if(KEYS()&2) return BROWSER();
    *(volatile u16*)0x04000050=0xff;*(volatile u16*)0x04000054=16;
    result=OPEN("SLOTADV/MINI.BIN");
    if(!result){
        result=SIZE()!=SLOT_MINI_FRONTEND_BYTES?1:READ((void*)SLOT_MINI_FRONTEND_ADDRESS,SLOT_MINI_FRONTEND_BYTES);
        int closed=CLOSE();if(!result)result=closed;
    }
    if(result || *(volatile u32*)(SLOT_MINI_FRONTEND_ADDRESS+0xAC)!=SLOT_MINI_FRONTEND_CODE){
        show("slot. advance not loaded",result);
        return BROWSER();
    }
    result=STOP_READ();
    if(result){show("SD read failed",result);return BROWSER();}
    result=SlotMini_Handover();
    i=(unsigned)MOUNT();
    if(i){show("Card error",(int)i);return BROWSER();}
    if(result!=SLOT_MINI_LAUNCH) return BROWSER();
    for(i=0;i<sizeof(path)-1 && from[i];i++) path[i]=from[i];
    path[i]=0;
    result=SELECT(path);
    if(!result){
        u16 options=*(volatile u16*)(SLOT_MINI_MAILBOX+256);
        u8 *reg=*(u8**)0x0300006cu;
        if(!reg[0x15f] && options){
            unsigned save=options&255,rtc=options>>8;
            if(save)reg[0x15d]=save==5?0:save;
            if(rtc)reg[0x15e]=rtc==1;
            result=COMMIT();
        }
        if(!result)result=START();
    }
    show("Game did not start",result);
    return BROWSER();
}
