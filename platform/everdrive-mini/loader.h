#ifndef SLOT_MINI_LOADER_H
#define SLOT_MINI_LOADER_H
/* A non-null error is returned only while the frontend is still intact. */
const char *SlotMini_Load(const char *path,unsigned platform,unsigned save,unsigned rtc,int stock);
int SlotMini_Recover(void);
void SlotMini_Reset(void) __attribute__((noreturn,long_call));
#define SLOT_MINI_EMULATOR "/GBASYS/emu/SLOTGB.GBA"
#endif
