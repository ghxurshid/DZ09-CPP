// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2026 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
* General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
*/
/*---------------------------------------------------------------------------
 * diskio_sd — implementation. Inert until _FATFS_ENABLED_ is defined.
 * See diskio_sd.h for the integration checklist.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "diskio_sd.h"

#ifdef _FATFS_ENABLED_

extern "C" {

#define PDRV_SD         0       /* only one physical drive: the SD slot    */

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != PDRV_SD) return STA_NOINIT;
    /* TODO: call Sd.Initialize(SD_ITF) once the driver exposes block I/O. */
    return STA_NOINIT;
}

DSTATUS disk_status(BYTE pdrv)
{
    if (pdrv != PDRV_SD) return STA_NOINIT;
    /* TODO: return 0 (OK) once SD card-detect + initialised state are
     * available from the driver. */
    return STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    (void)buff; (void)sector; (void)count;
    if (pdrv != PDRV_SD) return RES_PARERR;
    /* TODO: Sd.ReadBlocks(sector, buff, count) → RES_OK / RES_ERROR. */
    return RES_NOTRDY;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    (void)buff; (void)sector; (void)count;
    if (pdrv != PDRV_SD) return RES_PARERR;
    /* TODO: Sd.WriteBlocks(sector, buff, count) → RES_OK / RES_ERROR. */
    return RES_NOTRDY;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv != PDRV_SD) return RES_PARERR;

    switch (cmd)
    {
    case CTRL_SYNC:
        /* TODO: Sd.Sync() once the driver flushes pending writes. */
        return RES_OK;

    case GET_SECTOR_COUNT:
        /* TODO: *(LBA_t*)buff = capacity in 512-byte sectors. */
        (void)buff;
        return RES_NOTRDY;

    case GET_SECTOR_SIZE:
        if (buff != nullptr) *static_cast<WORD *>(buff) = 512;
        return RES_OK;

    case GET_BLOCK_SIZE:
        if (buff != nullptr) *static_cast<DWORD *>(buff) = 1;
        return RES_OK;

    default:
        return RES_PARERR;
    }
}

/* FatFs needs a real-time clock value packed as YYYYYYYMMMMDDDDDhhhhhmmmmmsssss / 2.
 * Wire to Rtc once enabled. */
DWORD get_fattime(void)
{
    /* TODO: return packed RTC datetime. Default: 2026-01-01 00:00:00. */
    return (((DWORD)(2026 - 1980)) << 25) | ((DWORD)1 << 21) | ((DWORD)1 << 16);
}

} /* extern "C" */

#endif /* _FATFS_ENABLED_ */
