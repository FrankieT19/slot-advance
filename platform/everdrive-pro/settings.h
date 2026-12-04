#ifndef SLOT_ED_SETTINGS_H
#define SLOT_ED_SETTINGS_H
static void Slot_ShowAbout(void);
static void SlotEd_Help(void)
{
    static const char *const lines[]={"Left/Right: choose game","L/R or Up/Down: change shelf",
        "A: play   Start: settings","Select: original EverDrive menu","B: back / original GBA options",
        "In-game: use EverDrive hotkeys","Exit Game: return to shelf"};
    unsigned i,armed=0;
    Slot_Background();Slot_Centred("Help",15,Slot_Ink());
    for(i=0;i<sizeof(lines)/sizeof(*lines);i++)Slot_Text(lines[i],15,34+i*14,Slot_Ink());
    Slot_Present();
    while(1){
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(Slot_DialogCanClose(&armed,keysHeld(),keysDown()))return;
    }
}
static void SlotEd_SettingsMenu(void)
{
    static const char *const labels[]={"Appearance","Skeuomorphic","Animation","Wrap carousel",
                                      "UI sounds","Remember shelf","Show clock","EverDrive menu","Help","About"};
    unsigned selected=0,dirty=1,armed=0;
    while(1){
        unsigned down,repeat;
        if(dirty){
            const char *values[]={slot_theme==0?"Wood":slot_theme==1?"Dark":"Light",
                slot_skeuo?"On":"Off",slot_animations?"On":"Off",slot_wrap?"On":"Off",
                launcher_sounds_enabled?"On":"Off",slot_remember?"On":"Off",
                slot_clock_visible?"On":"Off",">","",""};
            Slot_Settings(labels,values,10,selected);Slot_Present();dirty=0;
        }
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(!armed){armed=!keysHeld();continue;}
        down=keysDown();repeat=keysDownRepeat()|down;
        if(down&KEY_B){
            if(!Slot_SaveConfig()){Slot_Message("Settings write failed","Check card space");wait_btn();}
            Slot_ResetCache();Slot_FillCache();Slot_ClearNav();return;
        }
        if(repeat&KEY_UP){selected=(selected+9)%10;dirty=1;}
        if(repeat&KEY_DOWN){selected=(selected+1)%10;dirty=1;}
        if(down&(KEY_A|KEY_LEFT|KEY_RIGHT)){
            switch(selected){
                case 0:slot_theme=(slot_theme+(down&KEY_LEFT?2:1))%3;break;
                case 1:slot_skeuo^=1;break;
                case 2:slot_animations^=1;break;
                case 3:slot_wrap^=1;break;
                case 4:launcher_sounds_enabled^=1;break;
                case 5:slot_remember^=1;break;
                case 6:slot_clock_visible^=1;break;
                case 7:if(down&KEY_A)SlotEd_NativeMenu();break;
                case 8:if(down&KEY_A)SlotEd_Help();break;
                case 9:if(down&KEY_A)Slot_ShowAbout();break;
            }
            if(selected<7){slot_config_dirty=1;Slot_SaveConfig();}
            dirty=1;
        }
    }
}
#endif
