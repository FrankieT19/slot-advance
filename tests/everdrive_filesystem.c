/* Exercise the real facade with the SDK's single physical file mocked. */
#include <assert.h>
#include <string.h>
#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef int32_t s32;typedef volatile u16 vu16;
#include "../platform/everdrive-pro/filesystem.h"
typedef struct {char name[300],data[1024];unsigned size,exists;} MockFile;
static MockFile files[8];static int active=-1;static unsigned cursor,copy_fault,close_fault;
static int find(const char *name){int i;for(i=0;i<8;i++)if(files[i].exists&&!strcmp(files[i].name,name))return i;return -1;}
u8 ed_fs_file_open(u8 *name,u8 mode){
    int i=find((char*)name);assert(active==-1);
    if(i>=0 && (mode&FA_CREATE_NEW))return FR_EXIST;
    if(i<0){if(!(mode&(FA_CREATE_NEW|FA_CREATE_ALWAYS|FA_OPEN_ALWAYS)))return FR_NO_FILE;
        for(i=0;i<8 && files[i].exists;i++);assert(i<8);
        memset(&files[i],0,sizeof(files[i]));strcpy(files[i].name,(char*)name);files[i].exists=1;}
    if(mode&FA_CREATE_ALWAYS)files[i].size=0;
    active=i;cursor=0;return 0;
}
u8 ed_fs_file_close(void){assert(active>=0);active=-1;return close_fault?FR_DISK_ERR:0;}
u32 ed_fs_file_available(void){assert(active>=0);return files[active].size-cursor;}
u8 ed_fs_file_set_ptr(u32 position){assert(active>=0);cursor=position;return 0;}
u8 ed_fs_file_read(void *data,u32 length){assert(active>=0 && cursor+length<=files[active].size);memcpy(data,files[active].data+cursor,length);cursor+=length;return 0;}
u8 ed_fs_file_write(void *data,u32 length){assert(active>=0 && cursor+length<1024);memcpy(files[active].data+cursor,data,length);cursor+=length;if(cursor>files[active].size)files[active].size=cursor;return 0;}
u8 ed_fs_file_info(u8 *name,FileInfo *info){int i=find((char*)name);if(i<0 && strcmp((char*)name,"Games"))return FR_NO_FILE;info->size=i<0?0:files[i].size;info->is_dir=i<0?AT_DIR:0;strcpy((char*)info->file_name,(char*)name);return 0;}
u8 ed_fs_file_del(u8 *name){int i=find((char*)name);if(i<0)return FR_NO_FILE;files[i].exists=0;return 0;}
u8 ed_fs_file_copy(u8 *from,u8 *to,u8 mode){int src=find((char*)from),i;(void)mode;assert(active==-1);if(copy_fault)return FR_DISK_ERR;if(src<0)return FR_NO_FILE;if(find((char*)to)>=0)return FR_EXIST;for(i=0;i<8&&files[i].exists;i++);assert(i<8);files[i]=files[src];strcpy(files[i].name,(char*)to);return 0;}
u8 ed_fs_dir_make(u8 *path){(void)path;return 0;}
u8 ed_fs_dir_load(u8 *path,u8 options){(void)path;(void)options;return 0;}
void ed_fs_dir_get_size(u16 *size){*size=0;}
void ed_fs_dir_get_recs(u16 start,u16 count,u16 limit){(void)start;(void)count;(void)limit;}
u8 ed_fs_rx_next_rec(FileInfo *info){(void)info;return FR_NO_FILE;}

__declspec(dllexport) int run_tests(void){
    FIL a,b,c;FILINFO info;UINT got;char data[64];
    assert(f_open(&a,"/A",FA_CREATE_ALWAYS|FA_WRITE)==0);
    assert(f_write(&a,"one\ntwo\nthree\n",14,&got)==0 && got==14);assert(f_close(&a)==0);
    assert(f_open(&a,"/A",FA_READ)==0);assert(f_gets(data,sizeof(data),&a)&&!strcmp(data,"one\n"));
    assert(f_open(&b,"/B",FA_CREATE_ALWAYS|FA_WRITE)==0);assert(f_write(&b,"hello",5,&got)==0);
    assert(f_read(&a,data,4,&got)==0 && got==4 && !memcmp(data,"two\n",4));
    assert(f_write(&b," world",6,&got)==0);assert(f_close(&b)==0);
    assert(f_gets(data,sizeof(data),&a)&&!strcmp(data,"three\n"));assert(!f_gets(data,sizeof(data),&a));assert(f_close(&a)==0);
    assert(f_open(&b,"/B",FA_READ)==0);assert(f_read(&b,data,sizeof(data),&got)==0&&got==11&&!memcmp(data,"hello world",11));
    assert(f_read(&b,data,sizeof(data),&got)==0&&got==0);assert(f_close(&b)==0);
    assert(f_stat("/Games",&info)==0 && info.fattrib==AM_DIR);
    assert(f_stat("/B",&info)==0 && info.fattrib==0 && info.fsize==11);
    assert(f_rename("/B","/BAK")==0 && find("B")==-1 && find("BAK")>=0);
    copy_fault=1;assert(f_rename("/BAK","/B")==FR_DISK_ERR && find("BAK")>=0);copy_fault=0;
    assert(f_open(&a,"/A",FA_READ)==0);close_fault=1;
    assert(f_open(&c,"/BAK",FA_READ)==FR_DISK_ERR && !slot_ed_open_file);close_fault=0;
    assert(f_chdir("/Games")==0);assert(f_open(&c,"Test",FA_CREATE_NEW|FA_WRITE)==0&&!strcmp(c.path,"Games/Test"));assert(f_close(&c)==0);
    assert(f_read(&c,data,1,&got)==FR_INVALID_NAME && got==0);
    assert(f_rename("/missing","/none")==FR_NO_FILE);
    return 0;
}
