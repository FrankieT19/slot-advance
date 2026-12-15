#ifndef SLOT_ED_SETTINGS_H
#define SLOT_ED_SETTINGS_H
static void Slot_ShowAbout(void);
static void SlotEd_Help(void)
{
    static const char *const lines[]={"Left/Right: choose game","L/R or Up/Down: shelf",
        "A: play   Start: settings","Select: toggle favourite","B: EverDrive GBA options",
        0,0};
    char hold[40],menu[40];unsigned first=slot_menu_keys&-slot_menu_keys;
    snprintf(hold,sizeof(hold),"Hold %s 3s: return",Slot_KeyName(slot_return_key));
    if(!gl_reset_on)strcpy(hold,"Hold to return: Off");
    snprintf(menu,sizeof(menu),"Menu: %s+%s",Slot_KeyName(first),Slot_KeyName(slot_menu_keys^first));
    unsigned i,armed=0;
    Slot_Background();Slot_Centred("Help",15,Slot_Ink());
    for(i=0;i<sizeof(lines)/sizeof(*lines);i++)Slot_Text(i==5?hold:i==6?menu:lines[i],15,34+i*13,Slot_Ink());
    Slot_Present();
    while(1){
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(Slot_DialogCanClose(&armed,keysHeld(),keysDown()))return;
    }
}
static void SlotEd_HotkeysMenu(void)
{
    static const char *const labels[]={"Hold to return","Return button","Menu button 1","Menu button 2"};
    unsigned selected=0,dirty=1,armed=0;
    while(1){
        unsigned first=slot_menu_keys&-slot_menu_keys,keys[]={slot_return_key,first,slot_menu_keys^first};
        unsigned down,repeat;
        if(dirty){
            const char *values[]={gl_reset_on?"On":"Off",Slot_KeyName(keys[0]),Slot_KeyName(keys[1]),Slot_KeyName(keys[2])};
            Slot_SettingsPage("In-game hotkeys",labels,values,4,selected);Slot_Present();dirty=0;
        }
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(!armed){armed=!keysHeld();continue;}
        down=keysDown();repeat=keysDownRepeat()|down;
        if(down&KEY_B)return;
        if(repeat&KEY_UP){selected=(selected+3)%4;dirty=1;}
        if(repeat&KEY_DOWN){selected=(selected+1)%4;dirty=1;}
        if(down&(KEY_A|KEY_LEFT|KEY_RIGHT)){
            if(!selected)gl_reset_on^=1;
            else{
                unsigned key=keys[selected-1],other=selected>1?keys[4-selected]:0;
                do{
                    if(down&KEY_LEFT)key=key==1?512:key>>1;
                    else key=key==512?1:key<<1;
                }while(other && !Slot_MenuKeysValid(key|other));
                keys[selected-1]=key;slot_return_key=keys[0];slot_menu_keys=keys[1]|keys[2];
            }
            slot_config_dirty=1;Slot_SaveConfig();dirty=1;
        }
    }
}
static void SlotEd_SettingsMenu(void)
{
    static const char *const labels[]={"Appearance","Skeuomorphic","Animation","Wrap carousel",
                                      "UI sounds","Remember shelf","Show clock","Font","Show titles","In-game hotkeys","EverDrive menu","Help","About"};
    enum { total=sizeof(labels)/sizeof(*labels) };
    unsigned selected=0,dirty=1,armed=0,original_style=slot_skeuo;
    while(1){
        unsigned down,repeat;
        if(dirty){
            const char *values[]={slot_theme==0?"Wood":slot_theme==1?"Dark":"Light",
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
                case 0:slot_theme=(slot_theme+(down&KEY_LEFT?2:1))%3;break;
                case 1:slot_skeuo^=1;break;
                case 2:slot_animations^=1;break;
                case 3:slot_wrap^=1;break;
                case 4:launcher_sounds_enabled^=1;break;
                case 5:slot_remember^=1;break;
                case 6:slot_clock_visible^=1;break;
                case 7:slot_chunky_font^=1;break;
                case 8:slot_show_titles^=1;break;
                case 9:if(down&KEY_A)SlotEd_HotkeysMenu();break;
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
