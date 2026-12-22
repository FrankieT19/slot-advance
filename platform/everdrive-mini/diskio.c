/* Mini block device for the shared FatFs filesystem. */
#include "fatfs/ff.h"
#include "fatfs/diskio.h"
#include "vendor/cart/cart.h"
static DSTATUS status=STA_NOINIT;
DSTATUS disk_initialize(BYTE drive){if(drive)return STA_NOINIT;status=sd_init()?STA_NOINIT:0;return status;}
DSTATUS disk_status(BYTE drive){return drive?STA_NOINIT:status;}
DRESULT disk_read(BYTE drive,BYTE *data,LBA_t sector,UINT count)
{if(drive || status)return RES_NOTRDY;return sd_read_safe(sector,data,count)?RES_ERROR:RES_OK;}
#if !FF_FS_READONLY
DRESULT disk_write(BYTE drive,const BYTE *data,LBA_t sector,UINT count)
{if(drive || status)return RES_NOTRDY;return sd_write(sector,data,count)?RES_ERROR:RES_OK;}
#endif
DRESULT disk_ioctl(BYTE drive,BYTE command,void *data)
{(void)data;if(drive || status)return RES_NOTRDY;return command==CTRL_SYNC?(sd_stop_safe()?RES_ERROR:RES_OK):RES_PARERR;}
#if !FF_FS_NORTC
DWORD get_fattime(void){return (2026-1980)<<25|1<<21|1<<16;}
#endif
