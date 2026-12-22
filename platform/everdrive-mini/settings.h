#ifndef SLOT_MINI_SETTINGS_H
#define SLOT_MINI_SETTINGS_H
static void Slot_ShowAbout(void);
static unsigned Slot_RefreshClock(void);
#include "slot_clock_menu.h"
static void SlotEd_Help(void)
{
    static const char *const lines[]={"Left/Right: choose game","L/R or Up/Down: shelf",
        "A: play   Start: settings","Select: toggle favourite","B: game options / back",
        "GB/GBC menu: L+R","Power off/on: return"};
    unsigned armed=0;
    Slot_Background();Slot_Centred("Help",15,Slot_Ink());
    Slot_TextColumn(lines,7,34,13,Slot_Ink());
    Slot_Present();
    while(1){
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(Slot_DialogCanClose(&armed,keysHeld(),keysDown()))return;
    }
}
static void SlotMini_SettingsMenu(void)
{
    static const char *const labels[]={"Appearance","Skeuomorphic","Animation","Wrap carousel",
                                      "UI sounds","Remember shelf","Show clock","Font","Show titles","Set date and time","EverDrive menu","Help","About"};
    enum { total=sizeof(labels)/sizeof(*labels) };
    unsigned selected=0,dirty=1,armed=0,original_style=slot_skeuo;
    while(1){
        unsigned down,repeat;
        if(dirty){
            const char *values[]={Slot_ThemeName(),
                slot_skeuo?"On":"Off",slot_animations?"On":"Off",slot_wrap?"On":"Off",
                launcher_sounds_enabled?"On":"Off",slot_remember?"On":"Off",
                slot_clock_visible?"On":"Off",slot_chunky_font?"Chunky":"Thin",slot_show_titles?"On":"Off",">",">","",""};
            Slot_Settings(labels,values,total,selected);Slot_Present();dirty=0;
        }
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(!armed){armed=!keysHeld();continue;}
        down=keysDown();repeat=keysDownRepeat()|down;
        if(down&KEY_B){
            if(!Slot_SaveConfig()){Slot_Message("Settings write failed","Check card space");wait_btn();}
            if(original_style!=slot_skeuo){Slot_BlankShelf();Slot_Present();Slot_ResetCache();Slot_WarmCache();}
            Slot_ClearNav();return;
        }
        if(repeat&KEY_UP){selected=(selected+total-1)%total;dirty=1;}
        if(repeat&KEY_DOWN){selected=(selected+1)%total;dirty=1;}
        if(down&(KEY_A|KEY_LEFT|KEY_RIGHT)){
            switch(selected){
                case 0:Slot_CycleTheme(down&KEY_LEFT?-1:1);break;
                case 1:slot_skeuo^=1;break;
                case 2:slot_animations^=1;break;
                case 3:slot_wrap^=1;break;
                case 4:launcher_sounds_enabled^=1;break;
                case 5:slot_remember^=1;break;
                case 6:slot_clock_visible^=1;break;
                case 7:slot_chunky_font^=1;break;
                case 8:slot_show_titles^=1;break;
                case 9:if(down&KEY_A)Slot_ClockMenu();break;
                case 10:if(down&KEY_A)SlotEd_NativeMenu();break;
                case 11:if(down&KEY_A)SlotEd_Help();break;
                case 12:if(down&KEY_A)Slot_ShowAbout();break;
            }
            if(selected<9){slot_config_dirty=1;Slot_SaveConfig();}
            dirty=1;
        }
    }
}
#endif
