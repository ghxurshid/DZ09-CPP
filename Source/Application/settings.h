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
 * Settings — persistent user preferences in serial flash.
 *
 * Storage layout (the last 8 KiB of the fitted serial flash, computed from
 * the capacity detected at boot — CAP = 4 MiB on the MT6260DA board, so
 * 0x3FE000..0x3FFFFF; 8 MiB on the original GD25LQ64 board):
 *
 *   ┌─────────────────────────┐ CAP - 0x2000  ── sector A (4 KiB)
 *   │  TSETTINGS  payload A   │
 *   ├─────────────────────────┤ CAP - 0x1000  ── sector B (4 KiB)
 *   │  TSETTINGS  payload B   │
 *   └─────────────────────────┘ CAP
 *
 * Robustness — A/B redundancy:
 *   On Save() the older sector is erased and rewritten while the newer
 *   sector remains intact. If power is lost mid-write the previous good
 *   copy is still loadable. On Load() the sector with the higher Counter
 *   and a valid magic+CRC wins.
 *
 * Wear:
 *   GD25LQ64 spec ≥ 100 000 erase cycles per sector. Two sectors used in
 *   alternation → ≥ 200 000 effective saves. Routine "set a preference"
 *   flows must not auto-save every keypress.
 *
 * Design Patterns:
 *   Singleton — single source of truth for runtime preference values.
 *   Memento   — A/B sectors are two snapshots; Save() commits a new one
 *               by overwriting the older one (safe rollback if mid-write
 *               power loss).
 *
 * SOLID:
 *   SRP — owns persistence + in-RAM cache only. Higher layers (Settings
 *         UI, watch face) read/write via typed accessors and decide
 *         when to flush.
 *   OCP — adding a new setting = 1 field in TSETTINGS + getter/setter
 *         + bump SETTINGS_VERSION (existing flash blobs become invalid
 *         and fall back to defaults — acceptable since user re-saves).
 *---------------------------------------------------------------------------*/
#ifndef _SETTINGS_H_
#define _SETTINGS_H_

#include "patterns.hpp"
#include "theme.h"           /* for TTHEMEID */
#include "UI/watchface.h"   /* for TWFSTYLE */

#define SETTINGS_MAGIC      0x53455454u    /* 'SETT' little-endian          */
#define SETTINGS_VERSION    2u             /* bump on incompatible layout   */

/* In-flash payload. Keep POD, little-endian, naturally aligned. */
typedef struct tag_SETTINGS
{
    uint32_t Magic;             /* must equal SETTINGS_MAGIC                */
    uint32_t Version;           /* must equal SETTINGS_VERSION              */
    uint32_t Counter;           /* monotonic — higher wins on A/B compare   */

    /* User-visible fields ----------------------------------------------- */
    TWFSTYLE WatchFaceStyle;    /* enum — watch face layout                 */
    TTHEMEID ThemeId;           /* enum — active colour theme               */
    uint8_t  BacklightPercent;  /* 10..100                                  */
    uint8_t  Use24h;            /* 0 = 12-hour clock, 1 = 24-hour           */
    uint8_t  VibrationEnabled;  /* 0 = silent, 1 = haptics on               */
    uint8_t  Reserved[1];

    /* Reserved space for future fields without bumping Version when the
     * new field can take 0 as a safe default. Always zero-initialised on
     * RestoreDefaults(). */
    uint8_t  Future[12];

    /* Trailer ----------------------------------------------------------- */
    uint16_t CRC16;             /* over Magic..Future                       */
    uint16_t Pad;
} TSETTINGS;

class Settings : public Singleton<Settings>
{
    friend class Singleton<Settings>;
public:
    /* Read both sectors, pick the newer valid one, or fall back to
     * factory defaults if neither is valid. Safe to call once Sf is
     * ready. */
    void Initialize();

    /* Atomically commit the in-RAM values to flash. Returns false on
     * SF error; in that case the previous on-flash copy is preserved. */
    boolean Save();

    /* Reset RAM copy to factory defaults. Does NOT touch flash —
     * caller must Save() to persist. */
    void RestoreDefaults();

    /* Typed accessors — preferred over exposing TSETTINGS directly. */
    TWFSTYLE GetWatchFaceStyle() const;
    void     SetWatchFaceStyle(TWFSTYLE Style);

    TTHEMEID GetThemeId() const;
    void     SetThemeId(TTHEMEID Id);

    uint8_t  GetBacklightPercent() const;
    void     SetBacklightPercent(uint8_t Percent);

    boolean  GetUse24h() const;
    void     SetUse24h(boolean On);

    boolean  GetVibrationEnabled() const;
    void     SetVibrationEnabled(boolean On);

private:
    Settings() = default;

    /* Low-level sector I/O. Returns true if the sector contained a
     * structurally valid record (magic + version + CRC match) and copied
     * it into Out. */
    static boolean ReadSector (uint32_t Address, TSETTINGS *Out);
    static boolean WriteSector(uint32_t Address, const TSETTINGS *In);

    static uint16_t ComputeCRC(const TSETTINGS *S);
    static void     FillDefaults(TSETTINGS *Out);

    /* RAM copy + bookkeeping. */
    static TSETTINGS Cache;
    static uint32_t  LastSavedAddress;   /* address of newest known-good   */
};

extern Settings& Cfg;

#endif /* _SETTINGS_H_ */
