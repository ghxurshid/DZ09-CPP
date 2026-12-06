/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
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
 * RGU — Reset Generator Unit / Hardware Watchdog
 *
 * Purpose:
 *   Owns the MT6261's RGU peripheral — the watchdog timer (WDT) and the
 *   software-reset registers. WDT is the heartbeat that protects against
 *   firmware lock-ups: code must `Rgu.RestartWDT()` more often than
 *   WDTINTERVAL (set in systemconfig.h, default 2 s) or the chip resets.
 *
 * Public API:
 *   SetWDTInterval(seconds, enable)  configure timeout (≤ RGUINTERVAL_MAX=31s)
 *   EnableWDT() / DisableWDT()       gate the WDT after configuration
 *   RestartWDT()                     "feed" the dog — called every main loop
 *   ReadWDTStatus()                  WDT_REASON_HW / SW / NONE after reset
 *   RaiseWDTSWReset()                self-reboot the chip immediately
 *
 * Threats / hazards:
 *   - Forgetting RestartWDT() in any long loop → hardware reset.  Disabling
 *     interrupts for > WDTINTERVAL also triggers it.
 *   - WDT register writes require key constants (WDMKEY/WDLKEY/WDTRKEY).
 *     Writing without the key is silently ignored — verify by reading back.
 *   - RaiseWDTSWReset() does NOT return.  Callers must save volatile state
 *     (settings, USB buffers) before invoking it.
 *
 * Design Patterns:
 *   Singleton — one physical RGU instance.
 * SOLID:
 *   SRP — watchdog + software-reset only; nothing else.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "rgu.h"

RGU& Rgu = RGU::GetInstance();

void RGU::SetWDTInterval(uint8_t Interval, boolean Enable)                                          // Interval in seconds
{
    Interval = min(Interval, RGUINTERVAL_MAX);

    WDT_MODE = WDMKEY;
    WDT_LENGTH = WDLKEY | TIMEOUT(Interval);                                                        // Set timeout value
    RestartWDT();
    if (Enable) WDT_MODE = WDMKEY | ENABLE;                                                         // Enable WDT
}

void RGU::EnableWDT()
{
    if (WDT_MODE & ENABLE) return;
    WDT_MODE = WDMKEY;
    RestartWDT();
    WDT_MODE = WDMKEY | ENABLE;
}

void RGU::DisableWDT()
{
    WDT_MODE = WDMKEY;
}

TWDTREASON RGU::ReadWDTStatus()
{
    if      (WDT_STA & HW_WDT) return WDT_REASON_HW;
    else if (WDT_STA & SW_WDT) return WDT_REASON_SW;

    return WDT_REASON_NONE;
}

void RGU::RestartWDT()
{
    WDT_RESTART = WDTRKEY;
}

void RGU::RaiseWDTSWReset()
{
    WDT_SWRST = WDSWRKEY;
}
