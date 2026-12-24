/* Adapted from ValadAmoleo/Amoleo-OS @ b7da734217d193bf255be27dc14034289856478d; GPL-3.0-or-later. */
/* Shared by the stub in the stock menu and the front end it loads. */
#define SLOT_MINI_FRONTEND_ADDRESS 0x08400000
#define SLOT_MINI_FRONTEND_CODE    0x4d544c53 /* "SLTM" in the ROM header */
#define SLOT_MINI_SNAP_EWRAM 0x08C00000
#define SLOT_MINI_SNAP_IWRAM 0x08C40000
#define SLOT_MINI_SNAP_VRAM  0x08C48000
#define SLOT_MINI_SNAP_PAL   0x08C60000
#define SLOT_MINI_SNAP_STATE 0x08C60400 /* sp, ime, ie, dispstat, waitcnt, dispcnt, bg0-3cnt */
#define SLOT_MINI_MAILBOX    0x08C61000 /* path[256] */
#define SLOT_MINI_LAUNCH  1
#define SLOT_MINI_BROWSER 2
