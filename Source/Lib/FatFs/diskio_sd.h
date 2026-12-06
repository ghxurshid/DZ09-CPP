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
 * diskio_sd — bridge from FatFs's diskio.h to the SD driver.
 *
 * This file is the project's port layer for FatFs (ChaN, elm-chan.org).
 *
 * Integration checklist (one-time setup):
 *
 *   1. Download FatFs upstream (R0.15 or later) from
 *      http://elm-chan.org/fsw/ff/00index_e.html and drop the source
 *      files into this directory:
 *
 *          Source/Lib/FatFs/
 *            ├── ff.c           (upstream — core FAT logic)
 *            ├── ff.h           (upstream)
 *            ├── ffconf.h       (upstream — edit options as below)
 *            ├── ffunicode.c    (upstream — only if LFN+Unicode)
 *            ├── diskio_sd.h    (this file)
 *            └── diskio_sd.cpp  (this project — implements disk_*)
 *
 *   2. Tune `ffconf.h`:
 *          #define FF_FS_READONLY    0
 *          #define FF_FS_MINIMIZE    0
 *          #define FF_USE_LFN        1   // long filenames
 *          #define FF_CODE_PAGE      437
 *          #define FF_MAX_SS         512
 *          #define FF_LBA64          0
 *          #define FF_VOLUMES        1
 *
 *   3. Extend the SD driver with block I/O — see TODO list below.
 *
 *   4. Define `_FATFS_ENABLED_` in `Source/Application/appconfig.h` to
 *      activate the diskio_sd.cpp body. Add ff.c (and ffconf.h, ff.h)
 *      as units in `DZ09.ebp`.
 *
 * TODO — SD driver gaps blocking FatFs:
 *   The current SD driver (`Source/Application/Drivers/sdcard.{h,cpp}`)
 *   exposes only `Initialize(TMSDC)`. Before FatFs can read a card we
 *   need (in `class SD`):
 *
 *     boolean ReadBlocks (uint32_t LBA, uint8_t *Dst, uint32_t Count);
 *     boolean WriteBlocks(uint32_t LBA, const uint8_t *Src, uint32_t Count);
 *     boolean Sync       ();
 *     boolean GetCardInfo(uint32_t *BlockCount, uint16_t *BlockSize);
 *     boolean IsCardPresent();
 *
 *   These should wrap the existing `Msdc.*` HAL on the MT6261. Until
 *   they exist, `disk_read`/`disk_write` return RES_NOTRDY.
 *
 * Design Patterns:
 *   Adapter — converts FatFs's C-linkage `disk_*` calls to the project's
 *             C++ Singleton-method calls (`Sd.ReadBlocks(...)`, etc.).
 *
 * SOLID:
 *   SRP — adapter only; no FAT logic, no caching, no SD-specific quirks.
 *   DIP — FatFs depends on the disk_* surface; the SD driver depends on
 *         the MT6261 MSDC HAL. This file is the only thing that knows
 *         both sides.
 *---------------------------------------------------------------------------*/
#ifndef _DISKIO_SD_H_
#define _DISKIO_SD_H_

/* Compile-time toggle. Define in appconfig.h once upstream FatFs + the
 * SD block-I/O API are in place. */
#include "appconfig.h"

#ifdef _FATFS_ENABLED_

#ifdef __cplusplus
extern "C" {
#endif

#include "ff.h"             /* upstream — required when enabled            */
#include "diskio.h"         /* upstream — DSTATUS / DRESULT / LBA_t types  */

/* The disk_* prototypes themselves come from FatFs's diskio.h. This file
 * only declares helpers internal to the project port (none currently). */

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* _FATFS_ENABLED_ */

#endif /* _DISKIO_SD_H_ */
