/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2021 - 2020 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * PWM — Pulse-Width Modulation channels (PWM1 … PWM4)
 *
 * Purpose:
 *   Four PWM generators clocked from the 32 kHz crystal. The DZ09 uses
 *   one channel to dim the LCD backlight (via ISINK) when the backlight
 *   driver is in BM_PWM mode; the other channels are free for buzzer
 *   tones, vibrator patterns, or user mods.
 *
 * Public API:
 *   SetupChannel(idx, clock_src, count, threshold, polarity, opts)
 *                                  one-shot configuration.
 *   SetPowerDown(idx, enable)      gate the channel without losing config.
 *   SetCount(idx, count)           period in clock ticks (32 kHz units).
 *   SetThreshold(idx, threshold)   on-time within the period.
 *   SetDutyCycle(idx, percent)     0–100, computed from count.
 *
 * Threats / hazards:
 *   - Output GPIO must be muxed by the caller (`Gpio.Setup(pin, mode)`).
 *     PWM block toggling a pin still set to a different function does
 *     nothing visible.
 *   - count / threshold are 16-bit; at the 32 kHz clock a period of
 *     65535 → ≈ 2 s. Long-period dimming needs another approach.
 *   - SetDutyCycle floors below 1 % to fully off — the LCD backlight
 *     driver caps the low end at BLMINVALUE for the same reason.
 *   - PCTL must ungate the PWM block before SetupChannel; this is done
 *     once in pmu.cpp's setup path (PWM and ISINK share infrastructure).
 *   - The PWM_CONTEXT table is static — re-using a channel without
 *     SetupChannel risks running with stale parameters.
 *
 * Design Patterns:
 *   Singleton-of-instances — one class manages all 4 channels.
 * SOLID:
 *   SRP — wave generation only; what the wave drives (LED, motor) is
 *         the consumer's concern.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "pwm.h"

PWM& Pwm = PWM::GetInstance();

TPWM_CONTEXT PWM::PWMINFO[PWM_CHANNELS] =
{
    {const_cast<TPWMREGS *>(PWM1), PD_PWM1},
    {const_cast<TPWMREGS *>(PWM2), PD_PWM2},
    {const_cast<TPWMREGS *>(PWM3), PD_PWM3},
    {const_cast<TPWMREGS *>(PWM4), PD_PWM4},
};

boolean PWM::SetupChannel(TPWM Index, uint16_t Count, uint16_t Threshold, TPWM_FLAGS Flags)
{
    if (Index >= PWM_CHANNELS) return false;
    else
    {
        pPWMREGS pwmRegs = PWMINFO[Index].PWM;

        pwmRegs->Ctrl = (Flags & PWF_FSEL_32K) ? PWM_CLKSEL_32K : PWM_CLKSEL_13M;
        PWMINFO[Index].Threshold = PWM_THRESH(Threshold);

        if (Index == PWM_CHANNEL2)
        {
            /* PWM2 setup */
            PWMINFO[Index].Threshold &= PWM2_DUTY_MASK;
            if (PWMINFO[Index].Threshold > PWM2_DUTY_100) PWMINFO[Index].Threshold = PWM2_DUTY_100;
        }
        else
        {
            /* PWM1, PWM2, PWM4 setup */
            pwmRegs->Ctrl |= PWM_CLKDIV(Flags & PWF_CLKDIV8);
            pwmRegs->Count = PWM_COUNT(Count);
            if (((uintptr_t)pwmRegs == PWM3_BASE) && (Flags & PWF_ALW_HIGH))
                pwmRegs->Ctrl |= PWM3_ALWAYS_HIGH;
        }
        pwmRegs->Threshold = PWM_THRESH(Threshold);
        SetPowerDown(Index, !!(Flags & PWF_ENABLED));
        PWMINFO[Index].Flags = Flags;
    }
    return true;
}

boolean PWM::SetPowerDown(TPWM Index, boolean PowerDown)
{
    if (Index >= PWM_CHANNELS) return false;
    else
    {
        boolean AlreadyInState = !(PWMINFO[Index].Flags & PWF_ENABLED);

        if (AlreadyInState ^ PowerDown)
        {
            PWMINFO[Index].PWM->Threshold = (PowerDown) ? 0 : PWMINFO[Index].Threshold;

            if (PowerDown)
            {
                Pctl.PowerDown(PWMINFO[Index].PD_Code);
                PWMINFO[Index].Flags = static_cast<TPWM_FLAGS>(PWMINFO[Index].Flags & ~PWF_ENABLED);
            }
            else
            {
                Pctl.PowerUp(PWMINFO[Index].PD_Code);
                PWMINFO[Index].Flags = static_cast<TPWM_FLAGS>(PWMINFO[Index].Flags | PWF_ENABLED);
            }
        }
    }
    return true;
}

boolean PWM::SetCount(TPWM Index, uint16_t Count)
{
    if (Index >= PWM_CHANNELS) return false;
    else if (Index >= PWM_CHANNEL2) return true;
    else
    {
        PWMINFO[Index].PWM->Count = PWM_COUNT(Count);
    }
    return true;
}

boolean PWM::SetThreshold(TPWM Index, uint16_t Threshold)
{
    if (Index >= PWM_CHANNELS) return false;
    else if (Index >= PWM_CHANNEL2)
    {
        PWMINFO[Index].Threshold &= PWM2_DUTY_MASK;
        if (PWMINFO[Index].Threshold > PWM2_DUTY_100) PWMINFO[Index].Threshold = PWM2_DUTY_100;
    }
    PWMINFO[Index].Threshold = PWM_THRESH(Threshold);
    PWMINFO[Index].PWM->Threshold = PWMINFO[Index].Threshold;

    return true;
}

boolean PWM::SetDutyCycle(TPWM Index, uint32_t Duty)                                                // Duty in percents [0..100]
{
    if (Index >= PWM_CHANNELS) return false;
    else if (Index == PWM_CHANNEL2)
    {
        if (Duty < 50) PWMINFO[Index].Threshold = PWM2_DUTY_0;
        else if (Duty < 100) PWMINFO[Index].Threshold = PWM2_DUTY_50;
        else PWMINFO[Index].Threshold = PWM2_DUTY_100;
    }
    else
    {
        Duty = min(Duty, 100);
        if (PWMINFO[Index].PWM->Count)
            PWMINFO[Index].Threshold = PWM_THRESH((Duty * (PWMINFO[Index].PWM->Count - 1)) / 100);
        else PWMINFO[Index].Threshold = 0;
    }
    PWMINFO[Index].PWM->Threshold = PWMINFO[Index].Threshold;

    return true;
}
