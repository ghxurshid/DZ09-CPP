/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * USC — Microsecond Counter (busy-wait timing source)
 *
 * Purpose:
 *   Provides a free-running monotonic µs counter derived from the 26 MHz
 *   GPT, and a precise busy-wait helper used everywhere a driver needs
 *   to satisfy a hardware timing spec (reset pulse widths, I²C bit
 *   pacing, LCD redraw guard, etc.).
 *
 * Public API:
 *   StartCounter()             enable underlying GPT timebase.
 *   StopCounter()              halt the counter (rare; deep-sleep entry).
 *   GetCurrentTicks()          uint32_t µs since StartCounter. Wraps every
 *                              ~71 minutes — use unsigned subtraction for
 *                              elapsed-time math, never compare directly.
 *   Pause_us(us)               busy-wait at least `us` microseconds.
 *
 * Threats / hazards:
 *   - USC must be running BEFORE any driver does Pause_us. Boot order
 *     places StartCounter() right after Pctl.Initialize() — keep that.
 *   - Pause_us() is busy-loop — it does NOT yield. Long pauses (>5 ms)
 *     block interrupts only if the caller disabled them; otherwise main
 *     loop work is starved but interrupts still service.
 *   - Pause_us(0) is allowed and is a no-op.
 *   - USC_GetCurrentTicks is exported as extern "C" because asmutils.s
 *     calls it from assembly (must not be C++-mangled). Renaming it
 *     breaks the build.
 *   - The 26 MHz crystal accuracy is ±20 ppm; do not rely on Pause_us
 *     for sub-µs precision or long-term timekeeping (use RTC for that).
 *
 * Design Patterns:
 *   Singleton — single µs clock.
 *   Adapter   — wraps the raw GPT 26 MHz counter into a µs API.
 * SOLID:
 *   SRP — short-interval timing only; long intervals belong to LRT.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "ustimer.h"

USC& Usc = USC::GetInstance();

/* Free C symbol — required by asmutils.s (`bl USC_GetCurrentTicks`).
 * Not declared in the header so C++ callers must use Usc.GetCurrentTicks(). */
extern "C" uint32_t USC_GetCurrentTicks(void)
{
    return USCNTI_VAL;
}

void USC::StartCounter()
{
    USCNT_CON = USCNT_START_CODE;
}

void USC::StopCounter()
{
    USCNT_CON = USCNT_STOP_CODE;
}

uint32_t USC::GetCurrentTicks()
{
    return USC_GetCurrentTicks();
}

void USC::Pause_us(uint32_t us)
{
    if (USCNT_CON & USC_START)
    {
        volatile uint32_t PrevTime = GetCurrentTicks();

        while (GetCurrentTicks() - PrevTime < us);
    }
}
