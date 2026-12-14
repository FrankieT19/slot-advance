/* Version-pinned bridge for the stock v26.1026 menu. Called only at the
   normal file-browser boundary, after stock initialisation/save recovery.
   SST dispatch remains inside the stock menu. */
#include <gba_types.h>
#include <string.h>
#include "vendor/everdrive.h"
#include "bridge.h"

typedef unsigned (*PrepareRom)(const char*,unsigned);
typedef unsigned (*StartRom)(unsigned);
typedef unsigned (*StockBrowser)(void);

static unsigned native_browser(void)
{
    return ((StockBrowser)0x02006011)();
}

unsigned SlotEd_MenuHook(unsigned mode)
{
    SlotEdMailbox mailbox;
    unsigned result;
    memcpy(&mailbox,(const void*)SLOT_ED_MAILBOX_ADDRESS,sizeof(mailbox));
    if(!SlotEd_Valid(&mailbox)){
        memset(&mailbox,0,sizeof(mailbox));
        mailbox.magic=SLOT_ED_MAGIC;
        strcpy(mailbox.path,SLOT_ED_PAYLOAD_PATH);
    }
    if(mode==BMOD_GBA_REBOOT && mailbox.action==SLOT_ED_BROWSER)return native_browser();
    if(mode==BMOD_GBA_REBOOT && mailbox.action==SLOT_ED_LAUNCH){
        /* Consume before starting. A launch error cannot create a reboot loop. */
        mailbox.action=SLOT_ED_IDLE;
        mailbox.checksum=SlotEd_Checksum(&mailbox);
        ed_fci_wr(SLOT_ED_MAILBOX_FCI,&mailbox,sizeof(mailbox));
        result=((PrepareRom)0x02003071)(mailbox.path,1);
        if(!result)result=((StartRom)0x02003275)(SLOT_ED_NATIVE_NORMAL);
        return result;
    }
    mailbox.action=SLOT_ED_IDLE;mailbox.boot_mode=mode;
    mailbox.checksum=SlotEd_Checksum(&mailbox);
    ed_fci_wr(SLOT_ED_MAILBOX_FCI,&mailbox,sizeof(mailbox));
    result=ed_fs_file_open((u8*)SLOT_ED_PAYLOAD_PATH,FA_READ);
    if(result)return native_browser();
    unsigned size=ed_fs_file_available();
    if(size<192 || size>0x200000){ed_fs_file_close();return native_browser();}
    result=ed_fs_file_read_fci(SLOT_ED_PAYLOAD_FCI,size);
    if(ed_fs_file_close())result=1;
    if(result)return native_browser();
    /* Enter the payload's normal CRT. Its data/BSS replace stock work RAM.
       Every later native operation reboots through the stock CRT first. */
    __asm__ volatile("bx %0"::"r"(SLOT_ED_PAYLOAD_ADDRESS):"memory");
    __builtin_unreachable();
}
