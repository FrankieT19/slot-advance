/* Included after each frontend's shelf renderer and path adapter. */
static void Slot_CartBack(void)
{
    static const char *const features[]={"Auto","On","Off"};
    static const char *const saves[]={"Auto","EEPROM","SRAM","Flash 64K","Flash 128K","None"};
    SlotGameOptions game,next;char path[256];unsigned selected=0,dirty=1,armed=0,save_type;
    if(!Slot_OptionsPath(path))return;
    if(!Slot_GameLoad(path,&game)){
        Slot_Message("Game options unavailable","Check the SD card");wait_btn();return;
    }
    Slot_CancelArt();save_type=Slot_GameSaveType(&game);
    while(1){
        unsigned down;
        if(dirty){
            Slot_DrawShelf(slot_index[slot_platform],0,0,0);
            {const char *labels[]={"Save type","In-game RTC"};
             const char *values[]={saves[save_type],features[game.features]};
             Slot_OptionsPopup("Game options",selected,labels,values);}
            Slot_Present();dirty=0;
        }
        VBlankIntrWait();UIAudio_Update();scanKeys();down=keysDown();
        if(!armed){if(!keysHeld())armed=1;continue;}
        if(down&KEY_B){UIAudio_PlayBack();return;}
        if(down&(KEY_UP|KEY_DOWN)){selected^=1;dirty=1;UIAudio_PlaySfx(UI_SFX_MOVE);}
        else if(down&(KEY_A|KEY_LEFT|KEY_RIGHT)){
            unsigned value=!selected?save_type:game.features,limit=!selected?6:3;
            value=(value+(down&KEY_LEFT?limit-1:1))%limit;next=game;
            if(selected)next.features=value;
            else next.save_choice=value;
            if(!Slot_GameSave(&next)){
                Slot_Message("Options could not be saved","Check card space");wait_btn();
            }else{game=next;if(!selected)save_type=value;UIAudio_PlaySfx(UI_SFX_MOVE);}
            dirty=1;
        }
    }
}
