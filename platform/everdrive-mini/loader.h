#ifndef SLOT_MINI_LOADER_H
#define SLOT_MINI_LOADER_H
#include "handover.h"
extern void SlotMini_Return(unsigned action) __attribute__((noreturn,long_call));
/* Superseded replacement-loader fixtures; never linked by build_mini.py. */
const char *SlotMini_Load(const char *path,unsigned platform,unsigned save,unsigned rtc,int stock);
int SlotMini_Recover(void);
void SlotMini_Reset(void) __attribute__((noreturn,long_call));
#define SLOT_MINI_EMULATOR "/GBASYS/emu/SLOTGB.GBA"
#endif
