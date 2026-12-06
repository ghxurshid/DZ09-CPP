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
 * SleepMgr — power-state coordinator.
 *
 * Purpose:
 *   Wraps the lower-level backlight timer (BL) and GUI lock state into
 *   a single state machine the application can reason about:
 *
 *     SM_ACTIVE  — backlight at full brightness, GUI handles touches,
 *                  CPU running normally.
 *     SM_DIMMED  — BL has stepped down to BS_REDUCED. Touches still
 *                  register but a "wake" event is fired on the first
 *                  one so callers can do "first tap dismisses the dim".
 *     SM_SLEEPING — BL = BS_OFF, GUI is locked (touches ignored), PWRKEY
 *                  is the only way to wake. Optionally a deep CPU sleep
 *                  is entered for power saving.
 *
 *   Transitions are driven by polling Bl.GetBacklightStage() every
 *   second from an LRT timer. PWRKEY events (via [[pwrkey]]) and
 *   user activity (BL_RestartBacklightTimer in touch handlers) move
 *   the FSM back toward SM_ACTIVE.
 *
 * Who owns the PWRKEY policy:
 *   Not this class. SleepMgr exposes WakeUp() / ForceSleep() and lets the
 *   application decide what the key means, because the key is overloaded —
 *   on this firmware it is also the back button ([[navigator]]). A handler
 *   here would have to guess the navigation state, and two subscribers
 *   each acting on the same press produce a double action (wake *and*
 *   navigate back). APP::OnPowerKey in appinit.cpp is the single arbiter.
 *
 * Public API:
 *   Initialize()                    poll-timer setup.
 *   GetState()                      current TSLEEPSTATE.
 *   WakeUp()                        force the FSM back to SM_ACTIVE.
 *   ForceSleep()                    immediately drop to SM_SLEEPING
 *                                   (Lock screen via PWRKEY long-press
 *                                   would call this).
 *   SetOnSleepHandler(fn)           callback fired on entry to SM_SLEEPING.
 *   SetOnWakeHandler(fn)            callback fired on exit FROM sleep.
 *   IsLocked()                      shortcut for state == SM_SLEEPING.
 *
 * Threats / hazards:
 *   - Polling adds a 1 Hz wakeup. With more aggressive power tuning this
 *     could be replaced by a wake-on-BL-stage-change interrupt, if BL
 *     ever exposes one.
 *   - **Deep CPU sleep is currently a stub** — entering it requires:
 *       1. Stopping every non-essential peripheral via Pctl.PowerDown.
 *       2. Configuring RTC alarm or PWRKEY EINT as wake source.
 *       3. Issuing the SoC-specific WFI/sleep sequence (TBD).
 *     Today SM_SLEEPING just LCD-off + GUI-lock. The PowerDown step is
 *     marked TODO in EnterDeepSleep().
 *   - The OnSleep/OnWake callbacks fire from main loop context; safe
 *     for malloc, GUI calls, debug print.
 *   - WakeUp() bypasses the FSM and forces SM_ACTIVE; if PWRKEY callbacks
 *     were going to fire next, they may now see ACTIVE not SLEEPING.
 *     Callers should treat WakeUp() as idempotent.
 *   - The BL idle timer thresholds (BACKLIGHTREDUCE / BACKLIGHTOFF) are
 *     compile-time in appconfig.h. SleepMgr does NOT override them.
 *
 * Design Patterns:
 *   State Machine — ACTIVE ↔ DIMMED ↔ SLEEPING.
 *   Observer      — OnSleep / OnWake callbacks.
 *   Singleton     — one power-state manager.
 *
 * SOLID:
 *   SRP — power state only; the actual brightness/PWM is BL's job, the
 *         actual GUI lock primitive lives in Gui.SetLockState.
 *---------------------------------------------------------------------------*/
#ifndef _SLEEPMGR_H_
#define _SLEEPMGR_H_

#include "patterns.hpp"

typedef enum tag_SLEEPSTATE
{
    SM_ACTIVE   = 0,
    SM_DIMMED   = 1,
    SM_SLEEPING = 2
} TSLEEPSTATE;

typedef void (*pSLEEPHANDLER)();

class SleepMgr : public Singleton<SleepMgr>
{
    friend class Singleton<SleepMgr>;
public:
    static void Initialize();

    static TSLEEPSTATE GetState();
    static boolean     IsLocked();

    static void WakeUp();
    static void ForceSleep();

    static void SetOnSleepHandler(pSLEEPHANDLER Handler);
    static void SetOnWakeHandler (pSLEEPHANDLER Handler);

private:
    SleepMgr() = default;

    static void OnPoll(pTIMER Timer);
    static void SetState(TSLEEPSTATE NewState);
    static void EnterDeepSleep();             /* TODO: real WFI */

    static pTIMER       PollTimer;
    static TSLEEPSTATE  State;
    static pSLEEPHANDLER SleepHandler;
    static pSLEEPHANDLER WakeHandler;
};

extern SleepMgr& Slp;

#endif /* _SLEEPMGR_H_ */
