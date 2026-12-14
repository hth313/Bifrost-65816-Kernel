/**
 * @file toolbox_bdev.h
 * @author your name (you@domain.com)
 * @brief Connector module to allow FatFS to use Foenix Toolkit block devices
 * @version 0.1
 * @date 2024-07-06
 *
 * @copyright Copyright (c) 2024
 *
 */

#include <stdio.h>
#include <ctype.h>
#include <errno.h>

#include "toolbox_bdev.h"
#include "block.h"
#include "rtc.h"

/**
 * @brief Convert Toolkit Block Device result codes to FatFS result codes
 *
 * @param result Toolkit result code
 * @return DRESULT a corresponding result code
 */
static DRESULT bdev_to_fatfs(int result) {
  if (result < 0) {
    switch(result) {
    case -EROFS:
      return RES_WRPRT;

    case -ENODEV:
    case -EBUSY:
      return RES_NOTRDY;

    case -EINVAL:
      return RES_PARERR;

    default:
      return RES_ERROR;
    }
  }

  return RES_OK;
}

DSTATUS disk_initialize(BYTE pdrv) {
  return (DSTATUS)bdev_init(pdrv);
}

DSTATUS disk_status(BYTE pdrv) {
  DSTATUS result = (DSTATUS)bdev_status(pdrv);
  return result;
}

DRESULT disk_read(BYTE pdrv, BYTE* buff, LBA_t sector, UINT count) {
  int result = bdev_read(pdrv, sector, buff, 512 * count);

  return bdev_to_fatfs(result);
}

DRESULT disk_write(BYTE pdrv, const BYTE* buff, LBA_t sector, UINT count) {
  int result = bdev_write(pdrv, sector, buff, 512 * count);
  return bdev_to_fatfs(result);
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void* buff) {
  int result = bdev_ioctrl(pdrv, cmd, buff, 0);
  return bdev_to_fatfs(result);
}

DWORD get_fattime(void) {
  struct tm t;
  rtc_get_time(&t);

  /* FatFS epoch is 1980 (tm_year is since 1900, so subtract 80); tm_mon is 0..11 (+1) */
  int year = (t.tm_year >= 80) ? (t.tm_year - 80) : 0;

  return ((DWORD)year << 25)
    | ((DWORD)(t.tm_mon + 1) << 21)
    | ((DWORD)t.tm_mday << 16)
    | ((DWORD)t.tm_hour << 11)
    | ((DWORD)t.tm_min << 5)
    | ((DWORD)t.tm_sec >> 1);
}
