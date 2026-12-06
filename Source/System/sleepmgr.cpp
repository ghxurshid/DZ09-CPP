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
 * SleepMgr — see sleepmgr.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "sleepmgr.h"

SleepMgr& Slp = SleepMgr::GetInstance();

pTIMER        SleepMgr::PollTimer    = nullptr;
TSLEEPSTATE   SleepMgr::State        = SM_ACTIVE;
pSLEEPHANDLER SleepMgr::SleepHandler = nullptr;
pSLEEPHANDLER SleepMgr::WakeHandler  = nullptr;

constexpr uint32_t POLL_INTERVAL_MS = 1000;

void SleepMgr::Initialize()
{
    if (PollTimer == nullptr)
    {
        PollTimer = Lrt.Create(POLL_INTERVAL_MS, &SleepMgr::OnPoll,
                               static_cast<TMRFLAGS>(TF_AUTOREPEAT));
        if (PollTimer != nullptr) Lrt.Start(PollTimer);
    }

    /* No PWRKEY hook here on purpose — the application owns that policy
     * (see the header). We only react to the backlight stage. */

    State = SM_ACTIVE;
}

TSLEEPSTATE SleepMgr::GetState() { return State; }
boolean     SleepMgr::IsLocked() { return State == SM_SLEEPING; }

void SleepMgr::SetOnSleepHandler(pSLEEPHANDLER Handler) { SleepHandler = Handler; }
void SleepMgr::SetOnWakeHandler (pSLEEPHANDLER Handler) { WakeHandler  = Handler; }

void SleepMgr::WakeUp()
{
    BL_RestartBacklightTimer(true);
    SetState(SM_ACTIVE);
}

void SleepMgr::ForceSleep()
{
    /* BL_TurnOn(false), not SetupValue(0): SetupValue overwrites the user's
     * saved brightness and leaves Stage at BS_FULL, so OnPoll would undo the
     * sleep on its next tick and every later wake would restore a brightness
     * of zero. TurnOn(false) stops the reduce timer and moves Stage to
     * BS_OFF while BLState.Value survives for the next wake. */
    BL_TurnOn(false);
    SetState(SM_SLEEPING);
}

void SleepMgr::OnPoll(pTIMER /*Timer*/)
{
    const TBLSTAGE Stage = Bl.GetBacklightStage();
    TSLEEPSTATE Want;

    switch (Stage)
    {
    case BS_FULL:    Want = SM_ACTIVE;   break;
    case BS_REDUCED: Want = SM_DIMMED;   break;
    case BS_OFF:     Want = SM_SLEEPING; break;
    default:         Want = State;       break;
    }

    if (Want != State) SetState(Want);
}

void SleepMgr::SetState(TSLEEPSTATE NewState)
{
    if (NewState == State) return;

    const TSLEEPSTATE Prev = State;
    State = NewState;

    if (State == SM_SLEEPING)
    {
        Gui.SetLockState(true);
        if (SleepHandler != nullptr) SleepHandler();
        EnterDeepSleep();
    }
    else if (Prev == SM_SLEEPING)
    {
        Gui.SetLockState(false);
        if (WakeHandler != nullptr) WakeHandler();
    }
}

void SleepMgr::EnterDeepSleep()
{
    /* TODO — real CPU sleep:
     *
     *   1. Pctl.PowerDown(...) on every block not needed for wake:
     *        - LCDIF (Lcdif.DisableInterface() if not already done by BL)
     *        - USB (Usb.DisableDevice())
     *        - SD MSDC, USART, AUXADC, SPI, …
     *      Keep alive: NVIC, RTC, GPT (for wake), PMU (PWRKEY EINT).
     *   2. Disable cache + flush dirty lines.
     *   3. WFI / chip-specific sleep instruction.
     *   4. On resume, retrace step 1 in reverse to re-enable peripherals
     *      and re-initialise any peripheral that doesn't retain state.
     *
     * Today this is a no-op — we just stay in main loop with the LCD
     * off. Battery drain is reduced (BL off, no SPI traffic) but the
     * CPU still runs at full frequency. */
    DebugPrint("SleepMgr: entering shallow sleep (LCD off, GUI locked)\r\n");
}
