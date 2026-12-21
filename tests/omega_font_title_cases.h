static void omega_font_title_tests(void)
{
    unsigned i,x,y,changed;uint16_t *before=malloc(240*160*2);
    slot_chunky_font=0;slot_show_titles=0;
    /* Main Settings: up seven reaches Font, up six reaches Show titles. */
    events(KEY_UP,KEY_UP,KEY_UP,KEY_UP,KEY_UP);mock_keys[5]=KEY_UP;mock_keys[6]=KEY_UP;
    mock_keys[7]=KEY_A;mock_keys[8]=KEY_B;Slot_SettingsMenu();CHECK(slot_chunky_font==1);
    slot_chunky_font=0;Slot_ReadConfig();CHECK(slot_chunky_font==1);
    events(KEY_UP,KEY_UP,KEY_UP,KEY_UP,KEY_UP);mock_keys[5]=KEY_UP;
    mock_keys[6]=KEY_A;mock_keys[7]=KEY_B;Slot_SettingsMenu();CHECK(slot_show_titles==1);
    slot_show_titles=0;Slot_ReadConfig();CHECK(slot_show_titles==1);
    memset(slot_frame,0,240*160*2);Slot_Text("A",5,5,0x1234);
    for(y=0;y<8;y++)for(x=0;x<8;x++)CHECK(slot_frame[(7+y)*240+5+x]==((slot_unscii['A'-32][y]&(128>>x))?0x1234:0));
    CHECK(Slot_TextWidth("Testing")==56);slot_chunky_font=0;CHECK(Slot_TextWidth("Testing")==42);
    slot_platform=0;slot_index[0]=0;slot_count=1;
    Launcher_StoreFileRecord(0,"A long game title that will need truncation at either font width.gba",1);Slot_ReadTitle();
    for(i=0;i<2;i++){
        slot_chunky_font=i;slot_show_titles=0;slot_partial_motion=0;Slot_ResetCache();Slot_FillCache();
        Slot_DrawShelf(0,0,0,0);memcpy(before,slot_frame,240*160*2);slot_show_titles=1;
        Slot_DrawShelf(0,0,0,0);changed=0;
        for(y=0;y<160;y++)for(x=0;x<240;x++)if(before[y*240+x]!=slot_frame[y*240+x]){CHECK(y>=128 && y<141);changed++;}
        CHECK(changed>10 && slot_redraw_bottom>=141);
        strcpy(slot_title,"Changed title");slot_partial_motion=1;Slot_DrawShelf(0,0,0,0);memcpy(before,slot_frame,240*160*2);
        slot_partial_motion=0;Slot_DrawShelf(0,0,0,0);CHECK(!memcmp(before,slot_frame,240*160*2));
    }
    slot_chunky_font=slot_show_titles=0;slot_count=0;Slot_ResetCache();free(before);
}
