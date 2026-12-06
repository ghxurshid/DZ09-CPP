// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2020 AJScorp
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
 * Backlight (PMU) driver — C++ translation.
 *
 * Design Patterns:
 *   State — BLState.Stage tracks OFF / REDUCED / FULL backlight states;
 *   BL_HideTimerHandler is the state-transition callback.
 *
 *   Strategy — BLState.Mode selects ISINK vs. PWM output strategy;
 *   BL_UpdateValues encapsulates the per-strategy hardware calls.
 *
 * SOLID:
 *   SRP — owns backlight hardware lifecycle, dimming timer, and stage
 *         transitions only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "backlight.h"

BL& Bl = BL::GetInstance();

static TBLSTATE BLState;
static pTIMER   BLReduceTimer;

static void BL_UpdateValues(uint32_t Value, boolean TurnOn)
{
    Value = min(Value, 100u);

    if (BLState.Mode == BM_ISINK)
    {
        if      (Value < 20u) Pmu.SetISINKParameters(BACKLIGHTCHNL, IC_4mA,  TurnOn);
        else if (Value < 40u) Pmu.SetISINKParameters(BACKLIGHTCHNL, IC_8mA,  TurnOn);
        else if (Value < 60u) Pmu.SetISINKParameters(BACKLIGHTCHNL, IC_12mA, TurnOn);
        else if (Value < 80u) Pmu.SetISINKParameters(BACKLIGHTCHNL, IC_16mA, TurnOn);
        else                  Pmu.SetISINKParameters(BACKLIGHTCHNL, IC_20mA, TurnOn);
    }
    else if (BLState.Mode == BM_PWM)
    {
#ifndef BLMINVALUE
#define BLMINVALUE      0
#elif (BLMINVALUE >= 100)
#warning the BLMINVALUE value is set to >100%, redefined to 100%
#undef  BLMINVALUE
#define BLMINVALUE      100
#endif
        Pmu.SetISINKParameters(BACKLIGHTCHNL, IC_20mA, TurnOn);
        if (!TurnOn)
        {
            Pwm.SetPowerDown(LCD_PWMCHANNEL, true);
            Gui.SetLockState(true);
        }
        else
        {
            Value = BLMINVALUE + (Value * (100u - BLMINVALUE)) / 100u;
            Pwm.SetDutyCycle(LCD_PWMCHANNEL, Value);
            Pwm.SetPowerDown(LCD_PWMCHANNEL, false);
        }
    }
}

static void BL_HideTimerHandler(pTIMER Timer)
{
    if (BLState.Stage == BS_REDUCED)
    {
        BLState.Stage = BS_OFF;
        BL_UpdateValues(BLState.Value, false);
        Lrt.Stop(BLReduceTimer);
    }
    else
    {
        BLState.Stage = BS_REDUCED;
        BL_UpdateValues(BLState.Value / 3u, true);
        Lrt.SetInterval(BLReduceTimer, BACKLIGHTOFF);
    }
}

void BL::Initialize()
{
    BLReduceTimer = Lrt.Create(BACKLIGHTREDUCE, BL_HideTimerHandler,
                               static_cast<TMRFLAGS>(TF_DIRECT | TF_AUTOREPEAT));
    memset(&BLState, 0x00, sizeof(TBLSTATE));

    Pmu.DisableISINKs();
    Pwm.SetupChannel(LCD_PWMCHANNEL, BACKLIGHTCOUNT, 0,
                     static_cast<TPWM_FLAGS>(PWF_FSEL_32K | PWF_CLKDIV1));
    SetBacklightMode(BACKLIGHTMODE);

    TurnOn(false);
    SetupValue(BACKLIGHTDEFVAL);
}

void BL::SetBacklightMode(TBLMODE Mode)
{
    if (Mode < BM_MODES)
    {
        BLState.Mode = Mode;
        Pmu.SetISINKMode((BLState.Mode == BM_ISINK) ? false : true);
    }
}

void BL::SetupValue(uint32_t Value)
{
    uint32_t intflags = __disable_interrupts();

    BLState.Value = Value;

    if      (BLState.Stage == BS_FULL)    BL_UpdateValues(BLState.Value,        true);
    else if (BLState.Stage == BS_REDUCED) BL_UpdateValues(BLState.Value / 3u,   true);
    else                                  BL_UpdateValues(BLState.Value,         false);

    __restore_interrupts(intflags);
}

void BL::TurnOn(boolean TurnOn)
{
    if (!TurnOn)
    {
        uint32_t intflags = __disable_interrupts();

        Lrt.Stop(BLReduceTimer);
        BL_UpdateValues(BLState.Value, false);
        BLState.Stage = BS_OFF;
        __restore_interrupts(intflags);
    }
    else RestartBacklightTimer(true);
}

void BL::RestartBacklightTimer(boolean UnlockGUI)
{
    uint32_t intflags = __disable_interrupts();

    BLState.Stage = BS_FULL;
    Lrt.SetInterval(BLReduceTimer, BACKLIGHTREDUCE);
    Lrt.Start(BLReduceTimer);
    BL_UpdateValues(BLState.Value, true);
    if (UnlockGUI) Gui.SetLockState(false);
    __restore_interrupts(intflags);
}

TBLSTAGE BL::GetBacklightStage()
{
    return BLState.Stage;
}
