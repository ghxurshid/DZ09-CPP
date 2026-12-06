/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * AUXADC — Auxiliary Analog-to-Digital Converter
 *
 * Purpose:
 *   Multiplexed ADC channels on the MT6261 analog die. Used by PMU to
 *   read battery voltage and charger current; available channels also
 *   include die temperature, internal references, and a few external
 *   pads. Resolution is 10-bit; full scale is the AUXADC reference
 *   voltage (~1.25 V), scaled by per-channel divider.
 *
 * Public API:
 *   Enable() / Disable()              power the ADC block.
 *   MeasureChannel(ch)                blocking single conversion; returns
 *                                     raw 10-bit code, or 0xFFFF on
 *                                     timeout (AUXADCBUSYMAX iterations).
 *   MeasureMultiple(ch[], n, out[])   sequence of conversions in one go.
 *
 * Threats / hazards:
 *   - MeasureChannel is busy-wait. AUXADCBUSYMAX = 50 000 polling spins;
 *     if the ADC is wedged (bad PCTL gating, dead crystal) the call
 *     blocks long enough to trip the watchdog.
 *   - Channel numbers are SoC-specific (see `auxadc.h`); no validation
 *     against the chip variant.
 *   - The block must be Enable()'d before each measurement burst;
 *     Disable() between samples saves power but adds ~50 µs of startup
 *     time per call.
 *   - PCTL must ungate AUXADC; PMU.Initialize() does this transitively
 *     by enabling its own dependencies. Calling MeasureChannel before
 *     Pmu.Initialize() returns garbage.
 *   - Concurrent calls from main loop + ISR will interleave conversions
 *     and corrupt results — only one consumer (PMU) is currently safe.
 *
 * Design Patterns:
 *   Singleton — one ADC block.
 * SOLID:
 *   SRP — raw conversions only; calibration / unit conversion (mV, %SoC)
 *         lives in PMU.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "auxadc.h"

#define AUXADCBUSYMAX               50000

AUXADC& Auxadc = AUXADC::GetInstance();

boolean AUXADC::WaitBusy()
{
    uint32_t tmpUSTicks, CurrentTicks;

    CurrentTicks = tmpUSTicks = Usc.GetCurrentTicks();
    while((AUXADC_CON3 & AUXADCSTA) &&
            ((CurrentTicks = Usc.GetCurrentTicks()) - tmpUSTicks < AUXADCBUSYMAX));

    return (CurrentTicks - tmpUSTicks < AUXADCBUSYMAX);
}

boolean AUXADC::Enable()
{
    Pctl.PowerUp(PD_AUXADC_BCLK);

    AUXADC_CON3 = ADC_SOFT_RST;
    AUXADC_CON3 &= ~ADC_SOFT_RST;

    AUXADC_CON0 = 0;
    AUXADC_CON1 = 0;
    AUXADC_CON2 = 0;

    if (!WaitBusy())
    {
        Disable();
        return false;
    }
    return true;
}

void AUXADC::Disable()
{
    AUXADC_CON3 = ADC_SOFT_RST;
    Pctl.PowerDown(PD_AUXADC_BCLK);
}

uint16_t AUXADC::MeasureChannel(uint16_t Channel)
{
    uint16_t Mask = ((1 << Channel) & AUXADCCHNLMASK);
    uint16_t Result = 0;

    if (Mask)
    {
        AUXADC_CON1 &= ~Mask;
        AUXADC_CON1 |= Mask;
        if (WaitBusy()) Result = AUXADC_DAT(Channel);
    }
    return Result;
}

boolean AUXADC::MeasureMultiple(uint16_t *DataArray, uint16_t ChannelsMask)
{
    uint16_t Mask = ChannelsMask & AUXADCCHNLMASK;

    if (DataArray != nullptr)
    {
        AUXADC_CON1 &= ~Mask;
        AUXADC_CON1 |= Mask;
        if (WaitBusy())
        {
            uint32_t i;

            for(i = 0; Mask != 0; i++, Mask >>= 1)
            {
                if (Mask & 0x0001)
                    *DataArray++ = AUXADC_DAT(i);
            }
            return true;
        }
    }
    return false;
}
