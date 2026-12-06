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
 * Settings — see settings.h for design rationale.
 *---------------------------------------------------------------------------*/
#include <cstddef>          /* offsetof                                     */
#include "systemconfig.h"
#include "settings.h"

Settings& Cfg = Settings::GetInstance();

TSETTINGS Settings::Cache            =
{
    0, 0, 0, WFS_DEFAULT, TH_DEFAULT, 0, 0, 0, {0}, {0}, 0, 0
};
uint32_t  Settings::LastSavedAddress = 0;

namespace
{
    constexpr uint32_t SETTINGS_SECTOR_SZ = 0x1000u;    /* 4 KiB SF erase block   */
    constexpr uint32_t SETTINGS_REGION_SZ = 2u * SETTINGS_SECTOR_SZ;

    /* The settings live in the LAST 8 KiB of whatever serial flash is fitted,
     * derived from the part detected at boot: 0x3FE000 on the 4 MiB flash of
     * the MT6260DA board, 0x7FE000 on the 8 MiB GD25LQ64 of the original
     * K91 board. 0 when the flash was not identified — Sf.* then rejects
     * every access (Address < FlashCapacity fails), so nothing is written. */
    uint32_t SectorA()
    {
        const uint32_t Cap = static_cast<uint32_t>(Sf.GetCapacity());
        return (Cap >= SETTINGS_REGION_SZ) ? (Cap - SETTINGS_REGION_SZ) : 0u;
    }
    uint32_t SectorB() { return SectorA() + SETTINGS_SECTOR_SZ; }

    constexpr uint8_t  BACKLIGHT_MIN = 10;
    constexpr uint8_t  BACKLIGHT_MAX = 100;
}

/*============================================================================
 * Lifecycle
 *============================================================================*/

void Settings::Initialize()
{
    TSETTINGS A;
    TSETTINGS B;
    const boolean OkA = ReadSector(SectorA(), &A);
    const boolean OkB = ReadSector(SectorB(), &B);

    if (OkA && OkB)
    {
        if (A.Counter >= B.Counter)
        {
            Cache = A;
            LastSavedAddress = SectorA();
        }
        else
        {
            Cache = B;
            LastSavedAddress = SectorB();
        }
        DebugPrint("Settings: loaded from SF (counter=%u, sector=%c)\r\n",
                   static_cast<unsigned>(Cache.Counter),
                   (LastSavedAddress == SectorA()) ? 'A' : 'B');
    }
    else if (OkA)
    {
        Cache = A;
        LastSavedAddress = SectorA();
        DebugPrint("Settings: loaded sector A (B invalid)\r\n");
    }
    else if (OkB)
    {
        Cache = B;
        LastSavedAddress = SectorB();
        DebugPrint("Settings: loaded sector B (A invalid)\r\n");
    }
    else
    {
        FillDefaults(&Cache);
        LastSavedAddress = 0;
        DebugPrint("Settings: no valid copy — using defaults (Save to persist)\r\n");
    }
}

boolean Settings::Save()
{
    if (Sf.GetCapacity() < SETTINGS_REGION_SZ)
    {
        DebugPrint("Settings: serial flash not identified, not saving\r\n");
        return false;
    }
    /* Write to the OTHER sector — leaves the current good copy intact
     * until the new one has been written and verified. */
    const uint32_t TargetAddress = (LastSavedAddress == SectorA())
                                 ? SectorB()
                                 : SectorA();

    Cache.Magic   = SETTINGS_MAGIC;
    Cache.Version = SETTINGS_VERSION;
    Cache.Counter = Cache.Counter + 1u;
    Cache.CRC16   = ComputeCRC(&Cache);

    if (!WriteSector(TargetAddress, &Cache))
    {
        DebugPrint("Settings: save failed (sector %c)\r\n",
                   (TargetAddress == SectorA()) ? 'A' : 'B');
        /* Counter was bumped in RAM but flash failed — revert to keep
         * RAM coherent with what's actually on flash. */
        Cache.Counter = Cache.Counter - 1u;
        return false;
    }

    LastSavedAddress = TargetAddress;
    DebugPrint("Settings: saved (counter=%u, sector=%c)\r\n",
               static_cast<unsigned>(Cache.Counter),
               (TargetAddress == SectorA()) ? 'A' : 'B');
    return true;
}

void Settings::RestoreDefaults()
{
    /* Preserve the counter so a subsequent Save() still wins over any
     * stale on-flash copy. */
    const uint32_t SavedCounter = Cache.Counter;
    FillDefaults(&Cache);
    Cache.Counter = SavedCounter;
}

/*============================================================================
 * Typed accessors
 *============================================================================*/

TWFSTYLE Settings::GetWatchFaceStyle() const     { return Cache.WatchFaceStyle; }
TTHEMEID Settings::GetThemeId() const            { return Cache.ThemeId; }
uint8_t  Settings::GetBacklightPercent() const   { return Cache.BacklightPercent; }
boolean  Settings::GetUse24h() const             { return Cache.Use24h != 0; }
boolean  Settings::GetVibrationEnabled() const   { return Cache.VibrationEnabled != 0; }

void Settings::SetWatchFaceStyle(TWFSTYLE Style)
{
    if (Style < WFS_NUMSTYLES) Cache.WatchFaceStyle = Style;
}

void Settings::SetThemeId(TTHEMEID Id)
{
    if (Id < TH_NUMTHEMES) Cache.ThemeId = Id;
}

void Settings::SetBacklightPercent(uint8_t Percent)
{
    if (Percent < BACKLIGHT_MIN) Percent = BACKLIGHT_MIN;
    if (Percent > BACKLIGHT_MAX) Percent = BACKLIGHT_MAX;
    Cache.BacklightPercent = Percent;
}

void Settings::SetUse24h(boolean On)           { Cache.Use24h = On ? 1u : 0u; }
void Settings::SetVibrationEnabled(boolean On) { Cache.VibrationEnabled = On ? 1u : 0u; }

/*============================================================================
 * Sector I/O
 *============================================================================*/

boolean Settings::ReadSector(uint32_t Address, TSETTINGS *Out)
{
    const size_t Got = Sf.Read(SFI_CS0,
                               reinterpret_cast<void *>(Address),
                               reinterpret_cast<uint8_t *>(Out),
                               sizeof(TSETTINGS));
    if (Got != sizeof(TSETTINGS)) return false;

    if (Out->Magic   != SETTINGS_MAGIC)   return false;
    if (Out->Version != SETTINGS_VERSION) return false;
    if (Out->CRC16   != ComputeCRC(Out))  return false;
    return true;
}

boolean Settings::WriteSector(uint32_t Address, const TSETTINGS *In)
{
    if (!Sf.Erase(SFI_CS0, reinterpret_cast<void *>(Address), SETTINGS_SECTOR_SZ))
        return false;

    const size_t Wrote = Sf.Write(SFI_CS0,
                                  reinterpret_cast<void *>(Address),
                                  const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>(In)),
                                  sizeof(TSETTINGS));
    if (Wrote != sizeof(TSETTINGS)) return false;

    /* Verify by reading back and checking CRC — guards against silent
     * write corruption (the most likely class of SF failure). */
    TSETTINGS Verify;
    return ReadSector(Address, &Verify) && (Verify.Counter == In->Counter);
}

/*============================================================================
 * Helpers
 *============================================================================*/

uint16_t Settings::ComputeCRC(const TSETTINGS *S)
{
    /* CRC covers everything from Magic up to (but not including) the
     * CRC16 field itself. */
    return Crc.Calculate16(const_cast<TSETTINGS *>(S),
                           offsetof(TSETTINGS, CRC16));
}

void Settings::FillDefaults(TSETTINGS *Out)
{
    Out->Magic            = SETTINGS_MAGIC;
    Out->Version          = SETTINGS_VERSION;
    Out->Counter          = 0;
    Out->WatchFaceStyle   = WFS_DEFAULT;
    Out->ThemeId          = TH_DEFAULT;
    Out->BacklightPercent = BACKLIGHTDEFVAL;   /* from appconfig.h */
    Out->Use24h           = 1;                 /* 24-hour clock by default   */
    Out->VibrationEnabled = 1;                 /* haptics on by default      */
    Out->Reserved[0]      = 0;
    for (size_t i = 0; i < sizeof(Out->Future); ++i) Out->Future[i] = 0;
    Out->CRC16 = 0;
    Out->Pad   = 0;
}
