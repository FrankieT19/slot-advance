/* slot. advance: cartridge shelves on the DS Style backend. GPL-3.0-or-later. */
#ifndef SLOT_FRONTEND_H
#define SLOT_FRONTEND_H
#include "slot_render.h"
#include "slot_format.h"
#include "mixed_cache.h"
#include "slot_timing.h"
#include "slot_transition.h"
#include "return.h"
#include "slot_clock.h"
#include "slot_game_options_io.h"
#define SLOT_DIR "/SYSTEM/SLOT"
#ifndef SLOT_CONFIG
#define SLOT_CONFIG "/SLOTADV/SETTINGS.TXT"
#define SLOT_CONFIG_TMP "/SLOTADV/SETTINGS.TMP"
#define SLOT_CONFIG_BAK "/SLOTADV/SETTINGS.BAK"
#endif
#ifndef SLOT_EMULATOR_GUIDE
#define SLOT_EMULATOR_GUIDE "Copy edgba from the update"
#endif
/* Pro RAM1: artwork after favourites, below the file table/save cache. */
#define SLOT_CACHE_BASE 0x08680000
#define SLOT_CACHE_STRIDE 0x6000
#define SLOT_STAGE (pReadCache+240*160*2)
#define SLOT_CACHE_PIXELS 12288
#define SLOT_NORMAL_CACHE_SLOTS 5
#define SLOT_CACHE_SLOTS 32
_Static_assert(SLOT_CACHE_BASE+SLOT_CACHE_STRIDE*SLOT_CACHE_SLOTS <= LAUNCHER_FILE_LIST_PSRAM_ADDRESS,"PSRAM overlap");
_Static_assert(240*160*2+SLOT_CACHE_STRIDE<=MAX_pReadCache_size,"EWRAM scratch overflow");
_Static_assert(104*112<=SLOT_CACHE_PIXELS,"Cartridge too big");
typedef struct { int index; unsigned valid, missing; } SlotCache;
static SlotCache slot_cache[SLOT_CACHE_SLOTS];
/* Bound SD reads to 24 rows on every shelf. */
#define SLOT_ART_ROWS 24
#define SLOT_MIXED_ART_ROWS 24
static FIL slot_art_file EWRAM_BSS;
static uint16_t slot_art_pixels[120*SLOT_MIXED_ART_ROWS] EWRAM_BSS __attribute__((aligned(4)));
/* Dedicated job storage must never alias the live renderer's fast banks. */
static uint16_t slot_art_stage[SLOT_CACHE_PIXELS] EWRAM_BSS __attribute__((aligned(4)));
static unsigned slot_art_active,slot_art_bank,slot_art_row,slot_art_changed;
static void Slot_CancelArt(void)
{if(slot_art_active){f_close(&slot_art_file);slot_art_active=0;}}
static unsigned slot_index[SLOT_SHELF_COUNT];
static unsigned slot_return_key=SLOT_DEFAULT_RETURN_KEY,slot_menu_keys=SLOT_DEFAULT_MENU_KEYS;
static unsigned slot_animations=1,slot_wrap=1,slot_remember=1,slot_addon=1;
static unsigned slot_last_platform=0,slot_last_shelf,slot_config_dirty=0,slot_warning=0;
static unsigned slot_skipped=0,slot_scan_error=0;
static char slot_library[3][MAX_path_len] EWRAM_BSS;
static char slot_title[100] EWRAM_BSS;
static char slot_path[300] EWRAM_BSS;
static char slot_line[384] EWRAM_BSS;
static unsigned slot_scan_missing=0,slot_initial_scan;
static unsigned slot_count;
static const char *slot_toast;
static unsigned slot_toast_start;
#include "favourites.h"

#include "slot_theme_io.h"

static void Slot_ReadUsername(void)
{
    unsigned char data[64];UINT got;FRESULT result;
    slot_username[0]=0;
    if(f_open(&gfile,"/USERNAME.TXT",FA_READ)!=FR_OK)return;
    result=f_read(&gfile,data,sizeof(data),&got);f_close(&gfile);
    if(result==FR_OK)Slot_ParseUsername(data,got,slot_username);
}

static void Slot_Present(void)
{
    VBlankIntrWait();
    dmaCopy(slot_frame+slot_redraw_top*240,VideoBuffer+slot_redraw_top*240,(slot_redraw_bottom-slot_redraw_top)*240*2);
}
static void Slot_PresentShelf(void)
{
    const char *text=slot_toast;
    if(text && slot_redraw_top<23){
        int width=(int)Slot_TextWidth(text)+20;
        Slot_Rect((240-width)/2,5,width,18,Slot_CustomActive()?Slot_PanelGround():slot_theme==2?SLOT_RGB(232,228,220):SLOT_RGB(40,33,34));
        Slot_Centred(text,8,Slot_CustomActive()?Slot_PanelInk():Slot_Ink());
    }
    Slot_Present();
}

static void Slot_Toast(const char *message)
{
    slot_toast=message;
    slot_toast_start=slot_vblanks;
}
static void Slot_ResetCache(void)
{
    Slot_CancelArt();slot_art_changed=0;
    Slot_InvalidateFast();
    unsigned i; for(i=0;i<SLOT_CACHE_SLOTS;i++) { slot_cache[i].valid=0; slot_cache[i].index=-1; }
}
static int Slot_Normalize(int index)
{
    return Slot_IndexForCount(index,slot_count,slot_wrap);
}
static void Slot_Stem(unsigned index,char *out,unsigned size)
{
    char *dot;
    snprintf(out,size,"%s",Slot_GameFilename(index));
    dot=strrchr(out,'.'); if(dot) *dot=0;
}
static void Slot_ReadTitle(void)
{
    slot_title[0]=0;
    if(slot_count)Slot_Stem(slot_index[slot_platform],slot_title,sizeof(slot_title));
}
static unsigned Slot_LoadBMP(const char *path,uint16_t *destination,unsigned platform)
{
    unsigned char header[54]; UINT got; unsigned w,h,y; FRESULT result;
    result=f_open(&gfile,path,FA_READ);
    if(result!=FR_OK) return 0;
    result=f_read(&gfile,header,sizeof(header),&got);
    if(result!=FR_OK || got!=sizeof(header) ||
       !Slot_BMPValid(header,f_size(&gfile),slot_widths[platform],slot_heights[platform])) {
        f_close(&gfile); return 0;
    }
    w=Slot_Le32(header+18); h=Slot_Le32(header+22);
    /* The read stage aliases only drawing bank zero. Preserve the other
       neighbours instead of reloading every sprite whenever the shelf moves. */
    slot_fast_source[0]=0;Slot_InvalidateFastSource(destination);
    result=f_read(&gfile,SLOT_STAGE,w*h*2,&got);
    if(result!=FR_OK || got!=w*h*2){f_close(&gfile);return 0;}
    f_close(&gfile);
    Slot_DecodeBMP555((uint16_t*)SLOT_STAGE,w*h);
    /* Reverse locally, then one MCU transaction for the complete cartridge. */
    for(y=0;y<h/2;y++) {
        uint16_t *top=(uint16_t*)SLOT_STAGE+y*w,*bottom=(uint16_t*)SLOT_STAGE+(h-1-y)*w;
        memcpy(slot_art_pixels,top,w*2);memcpy(top,bottom,w*2);memcpy(bottom,slot_art_pixels,w*2);
    }
    dmaCopy(SLOT_STAGE,destination,w*h*2);
    return 1;
}
static SlotCache *Slot_GetCache(int index)
{
    unsigned i; index=Slot_Normalize(index);
    if(index<0) return 0;
    for(i=0;i<SLOT_CACHE_SLOTS;i++) if(slot_cache[i].valid && slot_cache[i].index==index) return &slot_cache[i];
    return 0;
}
static const uint16_t *Slot_CachedPixels(SlotCache *cache)
{
    unsigned i=(unsigned)(cache-slot_cache);
    return (const uint16_t*)(SLOT_CACHE_BASE+i*SLOT_CACHE_STRIDE);
}
static void Slot_LoadFallback(uint16_t *pixels,const char *name,unsigned platform)
{
    uint16_t *output=pixels;
    Slot_InvalidateFastSource(output);slot_fast_source[0]=0;pixels=(uint16_t*)SLOT_STAGE;
    unsigned w=slot_widths[platform],h=slot_heights[platform],row,col,n;
    unsigned panel_x=platform==0?16:15,panel_y=platform==0?17:platform==1?32:37;
    unsigned panel_w=platform==0?88:74,panel_h=platform==0?45:66;
    unsigned cells=(panel_w-8)/6,len=(unsigned)strlen(name),lines=(len+cells-1)/cells;
    if(lines>(panel_h-4)/12)lines=(panel_h-4)/12;
    Slot_InvalidateFastSource(pixels);dmaCopy(Slot_Fallback(platform),pixels,w*h*2);
    for(n=0;n<lines;n++) {
        unsigned count=len-n*cells;if(count>cells)count=cells;
        unsigned x=panel_x+(panel_w-count*6)/2,y=panel_y+(panel_h-lines*12)/2+n*12,i;
        for(i=0;i<count;i++) {
            unsigned c=(unsigned char)name[n*cells+i];if(c<32 || c>126)c='?';
            for(row=0;row<12;row++)for(col=0;col<6;col++)
                if(slot_font[c][row]&(128>>col))pixels[(y+row)*w+x+i*6+col]=SLOT_RGB(40,40,47);
        }
    }
    dmaCopy(pixels,output,w*h*2);
}
/* Retain distant ready images as well as the prefetch window. Never evict
   a visible/prefetched neighbour just because another slot was used recently. */
static unsigned Slot_CacheBank(int centre,const int *wanted,unsigned count)
{
    unsigned i,j,bank=SLOT_CACHE_SLOTS,best=0;
    for(i=0;i<SLOT_CACHE_SLOTS;i++)if(!slot_cache[i].valid)return i;
    for(i=0;i<SLOT_CACHE_SLOTS;i++){
        unsigned keep=0,distance=(unsigned)abs(slot_cache[i].index-centre);
        for(j=0;j<count;j++)if(slot_cache[i].index==wanted[j])keep=1;
        if(keep)continue;
        if(slot_wrap && distance>slot_count/2)distance=slot_count-distance;
        if(bank==SLOT_CACHE_SLOTS || distance>best){best=distance;bank=i;}
    }
    return bank;
}
static void Slot_FillCacheWindow(int centre,unsigned count)
{
    int wanted[SLOT_CACHE_SLOTS];unsigned i,j;
    if(count>SLOT_CACHE_SLOTS)count=SLOT_CACHE_SLOTS;
    if(count>slot_count)count=slot_count;
    for(j=0;j<count;j++){
        int relative=j?(j&1?(int)(j+1)/2:-(int)j/2):0;
        int first=centre-(int)(count-1)/2;
        if(first<0)first=0;
        if((unsigned)first>slot_count-count)first=slot_count-count;
        wanted[j]=slot_wrap?Slot_Normalize(centre+relative):first+(int)j;
    }
    for(j=0;j<count;j++){
        int index=wanted[j];unsigned platform;
        if(index<0 || Slot_GetCache(index))continue;
        i=Slot_CacheBank(centre,wanted,count);if(i==SLOT_CACHE_SLOTS)break;
        platform=Slot_GamePlatform(index);Slot_Stem(index,slot_line,sizeof(slot_line));
        snprintf(slot_path,sizeof(slot_path),SLOT_DIR "/%s/%s/%s.bmp",slot_skeuo?"CARTS":"CARTS_FLAT",slot_platform_names[platform],slot_line);
        slot_cache[i].missing=!Slot_LoadBMP(slot_path,(uint16_t*)(SLOT_CACHE_BASE+i*SLOT_CACHE_STRIDE),platform);
        if(slot_cache[i].missing)Slot_LoadFallback((uint16_t*)(SLOT_CACHE_BASE+i*SLOT_CACHE_STRIDE),slot_line,platform);
        slot_cache[i].index=index;slot_cache[i].valid=1;
    }
}
static void Slot_FillCacheAround(int centre,int radius){Slot_FillCacheWindow(centre,2*radius+1);}
static void Slot_FillCache(void){Slot_FillCacheAround((int)slot_index[slot_platform],2);}
static void Slot_WarmCache(void)
{
    Slot_CancelArt();
    Slot_FillCacheWindow((int)slot_index[slot_platform],slot_count<SLOT_CACHE_SLOTS?slot_count:SLOT_CACHE_SLOTS);
}
static void Slot_FinishArt(unsigned missing)
{
    SlotCache *cache=&slot_cache[slot_art_bank];
    Slot_CancelArt();
    if(missing){Slot_Stem(cache->index,slot_line,sizeof(slot_line));Slot_LoadFallback((uint16_t*)Slot_CachedPixels(cache),slot_line,Slot_GamePlatform(cache->index));}
    Slot_InvalidateFastSource(Slot_CachedPixels(cache));
    cache->valid=1;cache->missing=missing;slot_art_changed=1;
}
static void Slot_RequestArtAround(int centre)
{
    static const int order[]={0,1,-1,2,-2,3,-3,4,-4};
    unsigned count=sizeof(order)/sizeof(*order);
    int wanted[9];unsigned j,bank;
    for(j=0;j<count;j++)wanted[j]=Slot_Normalize(centre+order[j]);
    if(slot_art_active) {
        for(j=0;j<count;j++)if(slot_cache[slot_art_bank].index==wanted[j])return;
        Slot_CancelArt(); /* Fast manual taps can leave a pending cart behind. */
    }
    for(j=0;j<count;j++)if(wanted[j]>=0 && !Slot_GetCache(wanted[j])) {
        unsigned char header[54];UINT got;unsigned platform=Slot_GamePlatform(wanted[j]);
        bank=Slot_CacheBank(centre,wanted,count);
        if(bank==SLOT_CACHE_SLOTS)return;
        slot_art_bank=bank;slot_art_row=0;slot_cache[bank].valid=0;slot_cache[bank].index=wanted[j];
        Slot_InvalidateFastSource(Slot_CachedPixels(&slot_cache[bank]));
        Slot_Stem(wanted[j],slot_line,sizeof(slot_line));
        snprintf(slot_path,sizeof(slot_path),SLOT_DIR "/%s/%s/%s.bmp",slot_skeuo?"CARTS":"CARTS_FLAT",slot_platform_names[platform],slot_line);
        if(f_open(&slot_art_file,slot_path,FA_READ)!=FR_OK){Slot_FinishArt(1);return;}
        slot_art_active=1;
        if(f_read(&slot_art_file,header,sizeof(header),&got)!=FR_OK || got!=sizeof(header) ||
           !Slot_BMPValid(header,f_size(&slot_art_file),slot_widths[platform],slot_heights[platform]))Slot_FinishArt(1);
        return;
    }
}
static void Slot_PumpArt(void)
{
    unsigned w,h,rows,y,platform;UINT got;
    if(!slot_art_active)return;
    platform=Slot_GamePlatform(slot_cache[slot_art_bank].index);
    w=slot_widths[platform];h=slot_heights[platform];rows=h-slot_art_row;
    unsigned limit=slot_platform==SLOT_FAVOURITES?SLOT_MIXED_ART_ROWS:SLOT_ART_ROWS;
    if(rows>limit)rows=limit;
    if(f_read(&slot_art_file,slot_art_pixels,w*rows*2,&got)!=FR_OK || got!=w*rows*2){Slot_FinishArt(1);return;}
    Slot_DecodeBMP555(slot_art_pixels,w*rows);
    for(y=0;y<rows;y++)memcpy(slot_art_stage+(h-1-slot_art_row-y)*w,slot_art_pixels+y*w,w*2);
    slot_art_row+=rows;
    if(slot_art_row==h){
        dmaCopy(slot_art_stage,(uint16_t*)Slot_CachedPixels(&slot_cache[slot_art_bank]),w*h*2);
        Slot_FinishArt(0);
    }
}
static void Slot_DrawShelf(int centre_index,int progress,int drop,unsigned ticks)
{
    const uint16_t *sources[5]={0};
    unsigned platforms[5];
    int d;
    for(d=-2;d<=2;d++) {
        int index=Slot_Normalize(centre_index+d);
        if((d==0 || (slot_count>1 && !drop)) && index>=0) {
            SlotCache *cache=Slot_GetCache(index);
            platforms[d+2]=Slot_GamePlatform(index);
            sources[d+2]=cache?Slot_CachedPixels(cache):Slot_Fallback(platforms[d+2]);
        }
    }
    Slot_DrawShelfCarts(sources,platforms,progress,drop);
    if(!slot_partial_motion || drop)Slot_Chrome(slot_count,slot_index[slot_platform],0,ticks,
                slot_scan_error?"SD read error: restart to retry":slot_warning?
                (slot_platform==SLOT_FAVOURITES?"More favourites on the card":"512 game limit: more files exist"):
                slot_skipped?"Skipped long names: see guide":0);

    if(slot_show_titles && !drop && slot_count && !slot_scan_error && !slot_warning && !slot_skipped){
        char title[41];unsigned cells=228/(slot_chunky_font?8:6);
        int top=slot_redraw_top,bottom=slot_redraw_bottom;
        Slot_BackgroundRange(128,141);
        snprintf(title,sizeof(title),"%.*s",(int)cells,slot_title);
        if(strlen(slot_title)>cells)memcpy(title+cells-3,"...",3);
        Slot_Centred(title,128,Slot_Ink());
        slot_redraw_top=top<128?top:128;slot_redraw_bottom=bottom>141?bottom:141;
    }

}
static void Slot_ConfigSet(const char *name,unsigned value)
{
    if(!strcmp(name,"Skeuomorphic") && value<2)slot_skeuo=value;
    else if(!strcmp(name,"Theme") && value<4) slot_theme=value;
    else if(!strcmp(name,"Animations") && value<2) slot_animations=value;
    else if(!strcmp(name,"Wrap") && value<2) slot_wrap=value;
    else if(!strcmp(name,"Sounds") && value<2) launcher_sounds_enabled=value;
    else if(!strcmp(name,"Remember") && value<2) slot_remember=value;
    else if(!strcmp(name,"Addons") && value<2) slot_addon=value;
    else if(!strcmp(name,"Reset") && value<2) gl_reset_on=value;
    else if(!strcmp(name,"States") && value<2) gl_rts_on=value;
    else if(!strcmp(name,"Sleep") && value<2) gl_sleep_on=value;
    else if(!strcmp(name,"Platform") && value<3) slot_last_platform=value;
    else if(!strcmp(name,"GBA") && value<MAX_files) slot_index[0]=value;
    else if(!strcmp(name,"GB") && value<MAX_files) slot_index[1]=value;
    else if(!strcmp(name,"GBC") && value<MAX_files) slot_index[2]=value;
    else if(!strcmp(name,"Clock") && value<2) slot_clock_visible=value;
    else if(!strcmp(name,"Shelf")) slot_last_shelf=value;
    else if(!strcmp(name,"Favourite")) slot_index[SLOT_FAVOURITES]=value;
    else if(!strcmp(name,"Font"))slot_chunky_font=value;
    else if(!strcmp(name,"Titles"))slot_show_titles=value;
    else if(!strcmp(name,"ReturnKey"))slot_return_key=value;
    else if(!strcmp(name,"MenuKeys"))slot_menu_keys=value;
}
static const char *const slot_config_keys[]={"Theme","Animations","Wrap","Sounds","Remember","Addons","Reset","States","Sleep","Platform","GBA","GB","GBC","Skeuomorphic","Clock","Shelf","Favourite","Font","Titles","ReturnKey","MenuKeys"};
enum { SLOT_CONFIG_KEY_COUNT=sizeof(slot_config_keys)/sizeof(*slot_config_keys),
       SLOT_CONFIG_SHELF=15, SLOT_CONFIG_FAVOURITE=16 };
static int Slot_ConfigKey(const char *name)
{
    unsigned i; for(i=0;i<SLOT_CONFIG_KEY_COUNT;i++) if(!strcmp(name,slot_config_keys[i])) return (int)i;
    return -1;
}
static unsigned Slot_ReadConfigFile(const char *path)
{
    unsigned seen=0,ended=0,valid=1,value,pending[SLOT_CONFIG_KEY_COUNT],i,legacy,version;
    if(f_open(&gfile,path,FA_READ)!=FR_OK) return 0;
    if(!f_gets(slot_line,sizeof(slot_line),&gfile)) { f_close(&gfile); return 0; }
    slot_line[strcspn(slot_line,"\r\n")]=0;
    legacy=!strcmp(slot_line,"SlotOmega=1");
    version=legacy?1:!strcmp(slot_line,"SlotOmega=2")?2:!strcmp(slot_line,"SlotOmega=3")?3:0;
    if(!version) { f_close(&gfile); return 0; }
    /* Validate a complete snapshot before changing live settings. A truncated
       primary file cannot poison values restored from the previous snapshot. */
    while(f_gets(slot_line,sizeof(slot_line),&gfile)) {
        char *equals=strchr(slot_line,'='); int k;
        if(!equals || slot_line[0]=='#' || slot_line[0]==';') continue;
        *equals++=0; k=Slot_ConfigKey(slot_line);
        if(k>=0) {
            unsigned limit=2;
            if(k==0)limit=4;
            if(k==9)limit=3;
            if(k>=10 && k<=12)limit=MAX_files;
            if(k==SLOT_CONFIG_FAVOURITE)limit=SLOT_FAVOURITE_CAPACITY;
            if(k==SLOT_CONFIG_SHELF)limit=SLOT_SHELF_COUNT;
            if(k==19 || k==20)limit=SLOT_KEY_MASK+1;
            if(!Slot_ParseNatural(equals,&value) || value>=limit ||
               (k==19 && !Slot_SingleKey(value)) || (k==20 && !Slot_MenuKeysValid(value))) { valid=0; break; }
            seen|=1u<<k;pending[k]=value;
        } else if(!strcmp(slot_line,"End")) {
            if(!Slot_ParseNatural(equals,&value) || value!=1) valid=0;
            ended=1;
        }
    }
    /* Existing settings files have no Clock entry and keep the clock visible. */
    if(f_error(&gfile) || !ended || (seen&16383)!=(version<3?8191:16383)) valid=0;
    if(f_close(&gfile)!=FR_OK) valid=0;
    if(valid) {
        slot_clock_visible=1;slot_chunky_font=1;slot_show_titles=0;
        slot_return_key=SLOT_DEFAULT_RETURN_KEY;slot_menu_keys=SLOT_DEFAULT_MENU_KEYS;
        slot_index[SLOT_FAVOURITES]=0;
        for(i=0;i<SLOT_CONFIG_KEY_COUNT;i++)if(seen&(1u<<i))Slot_ConfigSet(slot_config_keys[i],pending[i]);
        if(!(seen&(1u<<SLOT_CONFIG_SHELF)))slot_last_shelf=slot_last_platform;
        if(version<3){slot_skeuo=1;slot_config_dirty=1;}
        if(legacy){slot_addon=1;gl_reset_on=1;slot_config_dirty=1;}
    }
    return valid;
}
static void Slot_ReadConfig(void)
{
    if(!Slot_ReadConfigFile(SLOT_CONFIG)) Slot_ReadConfigFile(SLOT_CONFIG_BAK);
    slot_platform=slot_remember?slot_last_shelf:0;
    if(!slot_remember) memset(slot_index,0,sizeof(slot_index));
}
static unsigned Slot_SaveConfig(void)
{
    unsigned length; UINT written; FRESULT result;
    if(!slot_config_dirty) return 1;
    f_mkdir("/SYSTEM"); f_mkdir(SLOT_DIR);
    length=snprintf(slot_line,sizeof(slot_line),
        "SlotOmega=3\nTheme=%u\nAnimations=%u\nWrap=%u\nSounds=%u\nRemember=%u\nAddons=%u\nReset=%u\nStates=%u\nSleep=%u\nPlatform=%u\nGBA=%u\nGB=%u\nGBC=%u\nSkeuomorphic=%u\nClock=%u\nShelf=%u\nFavourite=%u\nFont=%u\nTitles=%u\nReturnKey=%u\nMenuKeys=%u\nEnd=1\n",
        slot_theme,slot_animations,slot_wrap,launcher_sounds_enabled,slot_remember,slot_addon,
        gl_reset_on,gl_rts_on,gl_sleep_on,slot_platform==SLOT_FAVOURITES?slot_last_platform:slot_platform,
        slot_index[0],slot_index[1],slot_index[2],slot_skeuo,slot_clock_visible,slot_platform,slot_index[SLOT_FAVOURITES],slot_chunky_font,slot_show_titles,slot_return_key,slot_menu_keys);
    if(length>=sizeof(slot_line) || f_open(&gfile,SLOT_CONFIG_TMP,FA_CREATE_ALWAYS|FA_WRITE)!=FR_OK) return 0;
    result=f_write(&gfile,slot_line,length,&written);
    if(f_close(&gfile)!=FR_OK || result!=FR_OK || written!=length) return 0;
    if(!Slot_CommitSnapshot(SLOT_CONFIG,SLOT_CONFIG_TMP,SLOT_CONFIG_BAK))return 0;
    slot_config_dirty=0; return 1;
}
static void Slot_Message(const char *title,const char *line)
{
    Slot_Background(); Slot_Centred(title,62,Slot_Ink()); Slot_Centred(line,82,Slot_Ink()); Slot_Present();
}
static FRESULT Slot_OpenShelfDirectory(void)
{
    const char *patterns[3]={"/Games/%s","/ROMS/%s","/%s"}; unsigned n;
    FRESULT first=FR_NO_PATH;
    for(n=0;n<3;n++) {
        FRESULT result;
        snprintf(slot_library[slot_platform],MAX_path_len,patterns[n],slot_platform_names[slot_platform]);
        result=f_opendir(&dir,slot_library[slot_platform]);
        if(result==FR_OK)return result;
        if(!n)first=result;
    }
    snprintf(slot_library[slot_platform],MAX_path_len,"/Games/%s",slot_platform_names[slot_platform]);
    return first;
}
static unsigned Slot_ScanShelf(unsigned show_blank,unsigned skip_empty)
{
    FRESULT result;
    SetPSRampage(0);
    slot_count=0; slot_warning=0; slot_skipped=0; slot_scan_error=0;slot_scan_missing=0;
    if(slot_initial_scan)show_blank=0;
    if(show_blank && !skip_empty){Slot_BlankShelf();Slot_Present();show_blank=0;}
    if(slot_platform==SLOT_FAVOURITES){
        slot_count=Slot_ScanFavourites();
        goto done;
    }
    result=Slot_OpenShelfDirectory();
    slot_scan_missing=Slot_FileMissing(result);
    if(result!=FR_OK) { slot_scan_error=!slot_scan_missing; goto done; }
    while(1) {
        result=f_readdir(&dir,&fileinfo);
        if(result!=FR_OK || !fileinfo.fname[0]) break;
        if(fileinfo.fattrib&(AM_DIR|AM_HID|AM_SYS) || fileinfo.fname[0]=='.') continue;
        if(Slot_ROMPlatform(fileinfo.fname)!=(int)slot_platform)continue;
        if(strlen(fileinfo.fname)>=sizeof(pFilename_temp.filename)) { slot_skipped++; continue; }
        if(slot_count>=MAX_files) { slot_warning=1; continue; }
        if(show_blank){Slot_BlankShelf();Slot_Present();show_blank=0;}
        Launcher_StoreFileRecord(slot_count++,fileinfo.fname,fileinfo.fsize);
    }
    if(result!=FR_OK) slot_scan_error=1;
    f_closedir(&dir);
    Sort_file(slot_count);
 done:
    if(skip_empty && !slot_count && !slot_scan_error)return 0;
    if(show_blank){Slot_BlankShelf();Slot_Present();}
    Slot_ResetCache();
    if(slot_index[slot_platform]>=slot_count)
        slot_index[slot_platform]=slot_platform==SLOT_FAVOURITES && slot_count?slot_count-1:0;
    folder_total=0; game_total_SD=slot_platform==SLOT_FAVOURITES?0:slot_count; recents_view_active=0;
    if(slot_platform!=SLOT_FAVOURITES){
        snprintf(currentpath,sizeof(currentpath),"%s",slot_library[slot_platform]);
        f_chdir(currentpath);
    }
    /* At rest only the selected cart and its immediate neighbours are visible. */
    Slot_ReadTitle();Slot_WarmCache();
    return 1;
}
static void Slot_Scan(void){Slot_ScanShelf(1,0);}
static unsigned Slot_ChangeShelf(int direction)
{
    unsigned original=slot_platform,n;
    unsigned count=slot_count,warning=slot_warning,skipped=slot_skipped;
    unsigned error=slot_scan_error,missing=slot_scan_missing;
    Slot_ClearNav();
    for(n=1;n<SLOT_SHELF_COUNT;n++) {
        slot_platform=(original+(direction>0?n:SLOT_SHELF_COUNT-n))%SLOT_SHELF_COUNT;
        if(Slot_ScanShelf(1,1)) {
            if(slot_platform!=SLOT_FAVOURITES)slot_last_platform=slot_platform;
            slot_config_dirty=1;return 1;
        }
    }
    slot_platform=original;slot_count=count;slot_warning=warning;slot_skipped=skipped;
    slot_scan_error=error;slot_scan_missing=missing;
    return 0;
}
static unsigned Slot_FavouriteKey(void)
{
    unsigned removed,index=slot_index[slot_platform];
    unsigned platform=Slot_GamePlatform(index);
    const char *message=Slot_ToggleFavourite(index,&removed);
    if(removed && slot_platform==SLOT_FAVOURITES){
        Slot_ClearNav();
        if(slot_favourite_list_valid){
            unsigned i;
            slot_count=--slot_favourite_count;
            memmove(slot_favourite_order+index,slot_favourite_order+index+1,
                    (slot_count-index)*sizeof(*slot_favourite_order));
            for(i=0;i<SLOT_CACHE_SLOTS;i++)if(slot_cache[i].valid){
                if(slot_cache[i].index==(int)index)slot_cache[i].valid=0;
                else if(slot_cache[i].index>(int)index)slot_cache[i].index--;
            }
            if(index>=slot_count)slot_index[slot_platform]=slot_count?slot_count-1:0;
        }else Slot_ScanShelf(0,0);
        if(!slot_count){
            slot_platform=slot_last_platform=platform;
            Slot_ScanShelf(0,0);
            if(!slot_count)Slot_ChangeShelf(1);
        }
        slot_config_dirty=1;
        if(slot_remember)Slot_SaveConfig();
        Slot_Toast(message);
        return 1;
    }
    Slot_Toast(message);
    return 0;
}
static void Slot_Play(void)
{
    unsigned frame,start,sounded=0,index;
    if(!slot_count) return;
    index=slot_index[slot_platform];
    Slot_ClearNav();
    /* Start from the displayed cache. Card access belongs after the insert. */
    if(slot_animations) {
        slot_partial_motion=1;start=slot_vblanks;
        do {
            unsigned elapsed=slot_vblanks-start+1;
            if(!sounded && elapsed>=SLOT_INSERT_FRAMES-6){UIAudio_PlaySfx(UI_SFX_LAUNCH);sounded=1;}
            frame=elapsed>=SLOT_INSERT_FRAMES?256:elapsed*256/SLOT_INSERT_FRAMES;
            Slot_DrawShelf(slot_index[slot_platform],0,frame,0);Slot_Present();UIAudio_Update();
        }while(frame<256);
        slot_partial_motion=0;
    } else {UIAudio_PlaySfx(UI_SFX_LAUNCH);Slot_DrawShelf(slot_index[slot_platform],0,256,0);Slot_Present();}
    slot_loading_dark=slot_theme!=2;
    Launcher_BeginLaunchScreen();
    Slot_CancelArt();
    if(!SlotEd_EmulatorReady(Slot_GamePlatform(index))){
        Slot_Message("GB/GBC emulator missing",SLOT_EMULATOR_GUIDE);wait_btn();return;
    }
    slot_config_dirty=1;
    if(!Slot_SaveConfig()) {
        Launcher_EndLaunchIndicator();
        Slot_Message("Settings could not be saved","B: return");wait_btn();
        Slot_DrawShelf(slot_index[slot_platform],0,256,0);Slot_Present();
        Launcher_BeginLaunchScreen();
    }
    Slot_ArmReturn(Slot_GameFilename(index),Slot_GamePlatform(index),gl_reset_on?SLOT_RETURN_HOLD_ENABLED:0);
#ifdef __arm__
    Slot_SetAddonOptions(slot_theme,0,0);
#endif
    /* Stock DS Style copies the chosen filename into EWRAM before game loading
       overwrites PSRAM. Keep its save, patch, emulator and hardware boot paths. */
    launcher_carousel_animations=0; launcher_active_page=SD_list;
    gl_boot_mode_pref=slot_addon?2:1;
    SD_list_MENU(index,0,0xBB);
    slot_favourite_list_valid=0; /* Loading can overwrite the PSRAM tables. */
    Slot_ArmReturn("",3,0);
    Launcher_EndLaunchIndicator();
    slot_frame=(uint16_t*)pReadCache;
    SetMode(MODE_3|BG2_ENABLE); Slot_Scan();
}
static unsigned Slot_RefreshClock(void);
static unsigned Slot_OptionsPath(char path[256])
{
    int n;
    unsigned index=slot_index[slot_platform];
    if(!slot_count || Slot_GamePlatform(index)!=0)return 0;
    if(slot_platform==SLOT_FAVOURITES)n=snprintf(path,256,"%s",Slot_FavouriteAt(index)->path);
    else n=snprintf(path,256,"%s/%s",currentpath,Slot_GameFilename(index));
    return n>0 && n<256;
}
#ifdef SLOT_EVERDRIVE_MINI
#include "../everdrive-mini/game_menu.h"
#else
#include "slot_game_menu.h"
#endif
static void Slot_ShowAbout(void)
{
    unsigned armed=0;
    Slot_About();
#ifdef SLOT_ED_TEST_BUILD
    Slot_Centred(slot_ed_running_firmware_test==SLOT_ED_TEST_BUILD_ID?
        "IRQ test 5: firmware OK":"IRQ test 5: FW mismatch",128,slot_theme==2?0x1084:0x7fff);
#endif
    Slot_Present();
    while(1) {
        VBlankIntrWait();UIAudio_Update();scanKeys();
        if(Slot_DialogCanClose(&armed,keysHeld(),keysDown()))return;
    }
}
#ifdef SLOT_EVERDRIVE_MINI
#include "../everdrive-mini/settings.h"
static void Slot_SettingsMenu(void){SlotMini_SettingsMenu();}
#else
#include "settings.h"
static void Slot_SettingsMenu(void){SlotEd_SettingsMenu();}
#endif
static unsigned Slot_RefreshClock(void)
{
    unsigned char time[3];char next[6];unsigned hh,mm;
    rtc_enable();rtc_gettime(time);rtc_disenable();
    hh=UNBCD(time[0]&0x3f);mm=UNBCD(time[1]&0x7f);
    if(hh>23 || mm>59)strcpy(next,"--:--");else snprintf(next,sizeof(next),"%02u:%02u",hh,mm);
    if(!strcmp(next,slot_time))return 0;
    memcpy(slot_time,next,6);return 1;
}

static void Slot_EjectReplay(void)
{
    unsigned start,elapsed,frame;
    Slot_ClearNav();slot_partial_motion=0;
    Slot_DrawShelf(slot_index[slot_platform],0,256,0);Slot_Present();
#ifdef __arm__
    Slot_FadeIn();
#endif
    if(slot_animations) {
        start=slot_vblanks;
        while(slot_vblanks-start<SLOT_EJECT_HOLD_FRAMES){VBlankIntrWait();UIAudio_Update();}
        UIAudio_PlaySfx(UI_SFX_EJECT);start=slot_vblanks;
        do {
            elapsed=slot_vblanks-start+1;
            frame=elapsed>=SLOT_EJECT_FRAMES?0:(SLOT_EJECT_FRAMES-elapsed)*256/SLOT_EJECT_FRAMES;
            Slot_DrawShelf(slot_index[slot_platform],0,frame,0);Slot_Present();UIAudio_Update();
        }while(frame);
    } else {UIAudio_PlaySfx(UI_SFX_EJECT);Slot_DrawShelf(slot_index[slot_platform],0,0,0);Slot_Present();}
    slot_return_pending=0;
    /* The Select that requested the reboot must not enter another UI action. */
    scanKeys();
}
static unsigned Slot_SelectReturnCart(void)
{
    unsigned i=slot_index[slot_platform];
    if(i>=slot_count || Slot_GamePlatform(i)!=slot_return_platform ||
       strcasecmp(Slot_GameFilename(i),slot_return_filename)){
        for(i=0;i<slot_count;i++)
            if(Slot_GamePlatform(i)==slot_return_platform &&
               !strcasecmp(Slot_GameFilename(i),slot_return_filename))break;
    }
    if(i==slot_count)return 0;
    slot_index[slot_platform]=i;Slot_ReadTitle();Slot_FillCache();
    return 1;
}
static void Slot_Run(void)
{
    unsigned redraw=1,nav_index,steps,ejected=0;int pose=0,last_pose=0,last_base=0;
    slot_frame=(uint16_t*)pReadCache;slot_platform=0;slot_toast=0;slot_favourite_list_valid=0;
    gl_show_Thumbnail=LAUNCHER_VIEW_LIST;launcher_sounds_enabled=1;gl_reset_on=1;
    Slot_ReadUsername();Slot_ReadConfig();Slot_ReadCustomTheme();Slot_RefreshClock();
    if(slot_return_pending)
        slot_platform=slot_last_shelf==SLOT_FAVOURITES?SLOT_FAVOURITES:slot_return_platform;
#ifdef __arm__
    /* Keep the splash visible while the directory and the decoded cache warm.
       ROM-return starts black and uses the same prepared cache before eject. */
    slot_initial_scan=1;
#endif
    Slot_Scan();setRepeat(10,4);
    if(slot_return_pending) {
        slot_return_pending=Slot_SelectReturnCart();
        if(slot_platform==SLOT_FAVOURITES && !slot_return_pending){
            slot_platform=slot_return_platform;Slot_Scan();
            slot_return_pending=Slot_SelectReturnCart();
        }
    }
    if(!slot_count && !Slot_ChangeShelf(1) && slot_platform==SLOT_FAVOURITES){
        slot_platform=slot_last_platform;Slot_ScanShelf(0,0);
    }
#ifdef __arm__
    slot_initial_scan=0;
    if(!slot_return_pending)Slot_FadeBlack();
#endif
    if(!slot_count)Slot_Empty(slot_platform==SLOT_FAVOURITES?"Favourites":slot_library[slot_platform],slot_scan_error?"SD read error":0);
    else if(slot_return_pending){Slot_EjectReplay();ejected=1;}
    else Slot_DrawShelf(slot_index[slot_platform],0,0,0);
    Slot_PresentShelf();
#ifdef __arm__
    if(!ejected)Slot_FadeIn();
#endif
    redraw=0;last_base=(int)slot_index[slot_platform];
    Slot_ResumeNav(slot_count,slot_index[slot_platform],slot_wrap,slot_animations);
    while(1) {
        unsigned down,art_changed=slot_art_changed,save_shelf=0;int base,fraction,modal=0;
        slot_art_changed=0;
        UIAudio_Update();scanKeys();down=keysDown();
        Slot_NavSnapshot(&nav_index,&pose,&steps);
        if(slot_index[slot_platform]!=nav_index){slot_index[slot_platform]=nav_index;slot_config_dirty=1;Slot_ReadTitle();}
        if(slot_vblanks%60==0 && Slot_RefreshClock())redraw=1;
        if(slot_toast && slot_vblanks-slot_toast_start>=60){slot_toast=0;redraw=1;}
        /* Persist shelf switches, while leaving horizontal movement free of writes. */
        if(down&(KEY_L|KEY_R|KEY_UP|KEY_DOWN)) {
            slot_toast=0;
            Slot_CancelArt();Slot_ClearNav();
            save_shelf=Slot_ChangeShelf(down&(KEY_L|KEY_UP)?-1:1) && slot_remember;
            modal=1;
        } else if(down&KEY_START) {
            slot_toast=0;
            Slot_CancelArt();Slot_ClearNav();Slot_SettingsMenu();modal=1;
        } else if((down&KEY_B) && slot_count && Slot_GamePlatform(slot_index[slot_platform])==0){
            slot_toast=0;Slot_CancelArt();Slot_ClearNav();Slot_CartBack();modal=1;
        } else if(down&KEY_A) {slot_toast=0;Slot_Play();modal=1;}
        else if((down&KEY_SELECT) && slot_count){modal=Slot_FavouriteKey();redraw=1;}
        if(modal){Slot_ReadTitle();Slot_ResumeNav(slot_count,slot_index[slot_platform],slot_wrap,slot_animations);nav_index=slot_index[slot_platform];pose=0;redraw=1;}
        base=(int)nav_index+(pose>>8);fraction=pose-(pose>>8)*256;
        if(redraw || art_changed || pose!=last_pose || base!=last_base) {
            slot_partial_motion=!redraw;
            if(!slot_count)Slot_Empty(slot_platform==SLOT_FAVOURITES?"Favourites":slot_library[slot_platform],slot_scan_error?"SD read error":0);
            else Slot_DrawShelf(base,fraction,0,0);
            Slot_PresentShelf();slot_partial_motion=0;redraw=0;last_pose=pose;last_base=base;
        } else VBlankIntrWait();
        if(save_shelf && !Slot_SaveConfig()){
            Slot_Toast("Could not remember shelf");redraw=1;
        }
        /* Keep the prefetch window centred on the animated pose. */
        Slot_RequestArtAround(base+(fraction>=128));Slot_PumpArt();
    }
}
#endif
