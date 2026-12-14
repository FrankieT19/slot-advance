/* Version-pinned bridge for the stock v26.1026 menu. Called only at the
   normal file-browser boundary, after stock initialisation/save recovery.
   SST dispatch remains inside the stock menu. */
#include <gba_types.h>
#include <string.h>
#include "vendor/everdrive.h"
#include "bridge.h"
#include "boot_diag.h"
extern void SlotEd_ResetStock(void) __attribute__((noreturn));

typedef unsigned (*PrepareRom)(const char*,unsigned);
typedef unsigned (*StartRom)(unsigned);
typedef unsigned (*StockBrowser)(void);

static unsigned native_browser(void)
{
    return ((StockBrowser)0x02006011)();
}

static void boot_failure(unsigned stage,const char *text,unsigned error)
{
    SlotEd_DiagStage(stage,text,error);SlotEd_DiagText("B: original EverDrive menu",12,114);
    /* Re-enter the native CRT to rebuild its graphics after the diagnostic. */
    while(1)if((~REG_KEYINPUT)&KEY_B){
        SlotEdMailbox mailbox={0};mailbox.magic=SLOT_ED_MAGIC;mailbox.action=SLOT_ED_BROWSER;
        strcpy(mailbox.path,SLOT_ED_PAYLOAD_PATH);mailbox.checksum=SlotEd_Checksum(&mailbox);
        ed_fci_wr(SLOT_ED_MAILBOX_FCI,&mailbox,sizeof(mailbox));
        ed_bootmod_set(BMOD_GBA_REBOOT);SlotEd_ResetStock();
    }
}

unsigned SlotEd_MenuHook(unsigned mode)
{
    SlotEdMailbox mailbox;
    unsigned result,interrupts=REG_IME;
    REG_IME=0;
    memcpy(&mailbox,(const void*)SLOT_ED_MAILBOX_ADDRESS,sizeof(mailbox));
    if(!SlotEd_Valid(&mailbox)){
        memset(&mailbox,0,sizeof(mailbox));
        mailbox.magic=SLOT_ED_MAGIC;
        strcpy(mailbox.path,SLOT_ED_PAYLOAD_PATH);
    }
    if(mode==BMOD_GBA_REBOOT && mailbox.action==SLOT_ED_BROWSER){REG_IME=interrupts;return native_browser();}
    if(mode==BMOD_GBA_REBOOT && mailbox.action==SLOT_ED_LAUNCH){
        /* Consume before starting. A launch error cannot create a reboot loop. */
        mailbox.action=SLOT_ED_IDLE;
        mailbox.checksum=SlotEd_Checksum(&mailbox);
        ed_fci_wr(SLOT_ED_MAILBOX_FCI,&mailbox,sizeof(mailbox));
        REG_IME=interrupts;
        result=((PrepareRom)0x02003071)(mailbox.path,1);
        if(!result)result=((StartRom)0x02003275)(SLOT_ED_NATIVE_NORMAL);
        return result;
    }
    SlotEd_DiagStage(1,"01: menu hook entered",mode);
    mailbox.action=SLOT_ED_IDLE;mailbox.boot_mode=mode;
    mailbox.checksum=SlotEd_Checksum(&mailbox);
    SlotEd_DiagStage(2,"02: writing boot record",0);
    ed_fci_wr(SLOT_ED_MAILBOX_FCI,&mailbox,sizeof(mailbox));
    SlotEd_DiagStage(3,"03: opening FRONTEND.BIN",0);
    result=ed_fs_file_open((u8*)SLOT_ED_PAYLOAD_PATH,FA_READ);
    if(result)boot_failure(0xe003,"Cannot open FRONTEND.BIN",result);
    SlotEd_DiagStage(4,"04: reading file size",0);
    unsigned size=ed_fs_file_available();
    if(size<192 || size>0x200000){ed_fs_file_close();boot_failure(0xe004,"Invalid frontend size",size);}
    SlotEd_DiagStage(5,"05: loading frontend",size);
    result=ed_fs_file_read_fci(SLOT_ED_PAYLOAD_FCI,size);
    SlotEd_DiagStage(6,"06: closing file",result);
    if(ed_fs_file_close())result=1;
    if(result)boot_failure(0xe006,"Frontend read failed",result);
    if(memcmp((const void*)(SLOT_ED_PAYLOAD_ADDRESS+0xac),"SLTP",4))
        boot_failure(0xe007,"Payload window mismatch",*(volatile unsigned*)(SLOT_ED_PAYLOAD_ADDRESS+0xac));
    SlotEd_DiagStage(7,"07: entering frontend",SLOT_ED_PAYLOAD_ADDRESS);
    /* Enter the payload's normal CRT. Its data/BSS replace stock work RAM.
       Every later native operation reboots through the stock CRT first. */
    __asm__ volatile("bx %0"::"r"(SLOT_ED_PAYLOAD_ADDRESS):"memory");
    __builtin_unreachable();
}
