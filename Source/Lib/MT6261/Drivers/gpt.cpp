/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2021 - 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * GPT — General-Purpose Hardware Timers (GPT1 / GPT2 / GPT4)
 *
 * Purpose:
 *   Owns the three usable hardware timers on the MT6261. GPT1 is the
 *   100 Hz tick that backs the LRT software-timer pool. GPT2 and GPT4
 *   are spare — used for ad-hoc precise delays or one-shot scheduling.
 *
 * Public API:
 *   InitializeTimers()                 reset all GPT blocks, mask IRQs.
 *   SetupTimer(idx, freq, handler)     pick frequency, install ISR.
 *   StartTimer(idx) / StopTimer(idx)   run / pause without losing config.
 *   DisableTimer(idx)                  full power-off; needs SetupTimer
 *                                      again before re-use.
 *   Get26MTicksCount()                 free-running 26 MHz tick counter
 *                                      (used by USC for µs timing).
 *   SleepTimers() / ResumeTimers()     paired calls around deep-sleep.
 *
 * Threats / hazards:
 *   - LRTMRHWTIMER (systemconfig.h, default GP_TIMER1) is reserved for
 *     the LRT pool — do not reassign or LRT-based timers stop firing
 *     and Em.ProcessEvents stops draining ET_ONTIMER events.
 *   - Handler signature is `void(*)()` — register only free / static
 *     functions. GPTHandler in LRT is the canonical example.
 *   - Timer registers are not re-clocked while the peripheral is in PD;
 *     PCTL must enable the GPT block before any setup call.
 *   - 26 MHz counter is unsigned 32-bit — wraps every ~165 s. USC handles
 *     the wrap with subtraction modulo 2^32, but other consumers must
 *     too.
 *
 * Design Patterns:
 *   Singleton — single GPT instance covers all three timers.
 * SOLID:
 *   SRP — hardware timers only; the software timer pool lives in LRT.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gpt.h"

GPT& Gpt = GPT::GetInstance();

TGPTSTATE GPT::GPTStatus = {};

uint16_t GPT::GetStatus()
{
    return GPTIMER_STA;
}

void GPT::PowerUp()
{
    Pctl.PowerUp(PD_GPT);
}

void GPT::PowerDown()
{
    Pctl.PowerDown(PD_GPT);
}

boolean GPT::IsPoweredUp()
{
    return Pctl.GetPeripheralPowerStatus(PD_GPT);
}

void GPT::UpdatePowerState()
{
    if (!GPTStatus.GPTEnabled) PowerDown();
}

void GPT::InterruptHandler()
{
    uint16_t Status = GetStatus();

    do
    {
        if ((Status & GPT1_TO) && (GPTStatus.GPT.GPT1_Handler != nullptr)) GPTStatus.GPT.GPT1_Handler();
        if ((Status & GPT2_TO) && (GPTStatus.GPT.GPT2_Handler != nullptr)) GPTStatus.GPT.GPT2_Handler();
        Status = GetStatus();
    }
    while (Status);
}

boolean GPT::RegisterInterrupt()
{
#ifdef USEINTERRUPTS
    GPTStatus.GPT.GPTIntsRegistered = Nvic.RegisterIRQ(IRQ_GPT_CODE, InterruptHandler,
                                      IRQ_SENS_EDGE, true, true);
#else
    GPTStatus.GPT.GPTIntsRegistered = false;
#endif
    return GPTStatus.GPT.GPTIntsRegistered;
}

boolean GPT::TryUnregisterInterrupt()
{
    if (!GPTStatus.GPT.GPTIntsRegistered) return true;
    if ((GPTStatus.GPT.GPT1_Handler != nullptr) ||
            (GPTStatus.GPT.GPT2_Handler != nullptr)) return false;

#ifdef USEINTERRUPTS
    GPTStatus.GPT.GPTIntsRegistered = !Nvic.UnregisterIRQ(IRQ_GPT_CODE);
#else
    GPTStatus.GPT.GPTIntsRegistered = false;
#endif
    return !GPTStatus.GPT.GPTIntsRegistered;
}

void GPT::InitializeTimers()
{
    if (GPTStatus.GPT.GPTIntsRegistered) TryUnregisterInterrupt();
    if (!IsPoweredUp()) PowerUp();
    GPTIMER1_CON = 0;
    GPTIMER2_CON = 0;
    if (!(GPTIMER4_CON & GPT4_LOCK)) GPTIMER4_CON &= ~GPT4_Enable;
    memset(&GPTStatus, 0x00, sizeof(GPTStatus));
    GPTStatus.GPT.GPT4_Enabled = !!(GPTIMER4_CON & GPT4_Enable);
    UpdatePowerState();
}

boolean GPT::StartTimer(TGPT Index)
{
    boolean Result = false;

    if (!IsPoweredUp()) PowerUp();

    switch (Index)
    {
    case GP_TIMER1:
        GPTIMER1_CON |= GPT_Enable;
        Result = GPTStatus.GPT.GPT1_Enabled = !!(GPTIMER1_CON & GPT_Enable);
        break;
    case GP_TIMER2:
        GPTIMER2_CON |= GPT_Enable;
        Result = GPTStatus.GPT.GPT2_Enabled = !!(GPTIMER2_CON & GPT_Enable);
        break;
    case GP_TIMER4:
        if (!(GPTIMER4_CON & GPT4_LOCK)) GPTIMER4_CON |= GPT4_Enable;
        Result = GPTStatus.GPT.GPT4_Enabled = !!(GPTIMER4_CON & GPT4_Enable);
        break;
    }

    UpdatePowerState();
    return Result;
}

boolean GPT::StopTimer(TGPT Index)
{
    boolean Result = false;

    if (!IsPoweredUp()) PowerUp();

    switch (Index)
    {
    case GP_TIMER1:
        GPTIMER1_CON &= ~GPT_Enable;
        Result = !(GPTStatus.GPT.GPT1_Enabled = (GPTIMER1_CON & GPT_Enable) ? true : false);
        break;
    case GP_TIMER2:
        GPTIMER2_CON &= ~GPT_Enable;
        Result = !(GPTStatus.GPT.GPT2_Enabled = (GPTIMER2_CON & GPT_Enable) ? true : false);
        break;
    case GP_TIMER4:
        if (!(GPTIMER4_CON & GPT4_LOCK)) GPTIMER4_CON &= ~GPT4_Enable;
        Result = !(GPTStatus.GPT.GPT4_Enabled = (GPTIMER4_CON & GPT_Enable) ? true : false);
        break;
    }

    UpdatePowerState();
    return Result;
}

boolean GPT::DisableTimer(TGPT Index)
{
    boolean Result = StopTimer(Index);

    if (Result && GPTStatus.GPT.GPTIntsRegistered)
    {
        switch (Index)
        {
        case GP_TIMER1:
            if (GPTStatus.GPT.GPT1_Handler != nullptr)
            {
                GPTStatus.GPT.GPT1_Handler = nullptr;
                TryUnregisterInterrupt();
            }
            break;
        case GP_TIMER2:
            if (GPTStatus.GPT.GPT2_Handler != nullptr)
            {
                GPTStatus.GPT.GPT2_Handler = nullptr;
                TryUnregisterInterrupt();
            }
            break;
        default:
            break;
        }
    }
    return Result;
}

uint32_t GPT::Get26MTicksCount()
{
    return (GPTStatus.GPT.GPT4_Enabled) ? GPTIMER4_DAT : 0;
}

boolean GPT::SetupTimer(TGPT Index, uint16_t Frequency, boolean Arepeat, void (*Handler)(void), boolean Start)
{
    boolean  Result = false;
    uint32_t GPTValue;

    switch (Index)
    {
    case GP_TIMER1:
        if (!IsPoweredUp()) PowerUp();
        GPTIMER1_CON = 0;
        GPTStatus.GPT.GPT1_Enabled = !!(GPTIMER1_CON & GPT_Enable);

        if (Frequency > (MAX_GPT_FREQ >> 1)) break;
        if (!Frequency)
        {
            GPTStatus.GPT.GPT1_Handler = nullptr;
            TryUnregisterInterrupt();
            break;
        }

        GPTValue = MAX_GPT_FREQ / Frequency - 1;
        if ((MAX_GPT_FREQ % Frequency) >= (Frequency >> 1)) GPTValue++;

        GPTStatus.GPT.GPT1_Handler = Handler;
        GPTStatus.GPT.GPT1_AutoRep = Arepeat;
        GPTStatus.GPT.GPT1_Prescaler = GPT_PS16384;
        GPTStatus.GPT.GPT1_Value = GPTValue;

        GPTIMER1_PS = GPT_PS(GPTStatus.GPT.GPT1_Prescaler);
        GPTIMER1_DAT = GPTStatus.GPT.GPT1_Value;

        if (!GPTStatus.GPT.GPTIntsRegistered && (Handler != nullptr)) RegisterInterrupt();
        else TryUnregisterInterrupt();

        GPTIMER1_CON = ((Arepeat) ? GPT_ARepeat : GPT_OneShot);
        if (Start) GPTIMER1_CON |= GPT_Enable;
        GPTStatus.GPT.GPT1_Enabled = !!(GPTIMER1_CON & GPT_Enable);
        Result = true;
        break;
    case GP_TIMER2:
        if (!IsPoweredUp()) PowerUp();
        GPTIMER2_CON = 0;
        GPTStatus.GPT.GPT2_Enabled = !!(GPTIMER2_CON & GPT_Enable);

        if (Frequency > (MAX_GPT_FREQ >> 1)) break;
        if (!Frequency)
        {
            GPTStatus.GPT.GPT2_Handler = nullptr;
            TryUnregisterInterrupt();
            break;
        }

        GPTValue = MAX_GPT_FREQ / Frequency - 1;
        if ((MAX_GPT_FREQ % Frequency) >= (Frequency >> 1)) GPTValue++;

        GPTStatus.GPT.GPT2_Handler = Handler;
        GPTStatus.GPT.GPT2_AutoRep = Arepeat;
        GPTStatus.GPT.GPT2_Prescaler = GPT_PS16384;
        GPTStatus.GPT.GPT2_Value = GPTValue;

        GPTIMER2_PS = GPT_PS(GPTStatus.GPT.GPT2_Prescaler);
        GPTIMER2_DAT = GPTStatus.GPT.GPT2_Value;

        if (!GPTStatus.GPT.GPTIntsRegistered && (Handler != nullptr)) RegisterInterrupt();
        else TryUnregisterInterrupt();

        GPTIMER2_CON = ((Arepeat) ? GPT_ARepeat : GPT_OneShot);
        if (Start) GPTIMER2_CON |= GPT_Enable;
        GPTStatus.GPT.GPT2_Enabled = !!(GPTIMER2_CON & GPT_Enable);
        Result = true;
        break;
    default:
        break;
    }

    UpdatePowerState();
    return Result;
}

void GPT::SleepTimers()
{
    if (GPTStatus.GPTEnabled)
    {
        if (GPTStatus.GPT.GPT1_Enabled) GPTIMER1_CON &= ~GPT_Enable;
        if (GPTStatus.GPT.GPT2_Enabled) GPTIMER2_CON &= ~GPT_Enable;
        if (!(GPTIMER4_CON & GPT4_LOCK) && GPTStatus.GPT.GPT4_Enabled) GPTIMER4_CON &= ~GPT4_Enable;
        PowerDown();
#ifdef USEINTERRUPTS
        if (GPTStatus.GPT.GPTIntsRegistered) Nvic.DisableIRQ(IRQ_GPT_CODE);
#endif
    }
}

void GPT::ResumeTimers()
{
    if (GPTStatus.GPTEnabled)
    {
        PowerUp();
        if (GPTStatus.GPT.GPT1_Enabled) GPTIMER1_CON |= GPT_Enable;
        if (GPTStatus.GPT.GPT2_Enabled) GPTIMER2_CON |= GPT_Enable;
        if (!(GPTIMER4_CON & GPT4_LOCK) && GPTStatus.GPT.GPT4_Enabled) GPTIMER4_CON |= GPT4_Enable;
#ifdef USEINTERRUPTS
        if (GPTStatus.GPT.GPTIntsRegistered) Nvic.EnableIRQ(IRQ_GPT_CODE);
#endif
    }
}
