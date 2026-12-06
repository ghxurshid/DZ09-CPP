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
 * PCTL — Peripheral Clock Gating Controller
 *
 * Purpose:
 *   Per-peripheral power-down (PD) bits — gates the clock to each block
 *   so unused peripherals draw no dynamic power. At boot every block is
 *   parked in PD; drivers call Pctl.PowerUp(...) when they bring their
 *   own hardware online (see ILI9341, FT6236, USB, MSDC, LCDIF, ...).
 *
 * Public API:
 *   Initialize()                       mask all peripherals on cold boot.
 *   GetPeripheralPowerStatus(PDBlock)  query gate state.
 *   PowerUp(PDBlock)   / PowerDown()   inline — toggle the gate.
 *
 * Threats / hazards:
 *   - Touching a peripheral while its clock is gated reads/writes zero
 *     silently and the CPU may stall — classic "why does my register
 *     write do nothing" bug.  Always PowerUp BEFORE configuring.
 *   - Re-enabling a block does not restore its registers — drivers must
 *     re-initialise.
 *   - The PD bit numbering is MT6261-specific; cross-references live in
 *     `pctl.h` (CNFG_PDN_CONx masks).
 *   - At low VBAT, ungating extra peripherals can brown-out the chip.
 *     Critical drivers (USB, MSDC) should check Pmu.GetBatteryVoltageMV().
 *
 * Design Patterns:
 *   Singleton — one PCTL block.
 * SOLID:
 *   SRP — clock-gate state only; no PLL tuning (PLL owns that).
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "pctl.h"

PCTL& Pctl = PCTL::GetInstance();

void PCTL::Initialize()
{
    CNFG_PDN_CON0_SET = CNFG_PDN0_MASK;
    CNFG_PDN_CON1_SET = CNFG_PDN1_MASK;
    CNFG_PDN_CON2_SET = CNFG_PDN2_MASK;

#if _DEBUG_
    {
        int32_t PDCode = Usart.GetPDCode(DBG_USARTn);

        if (PDCode != -1) PowerUp(PDCode);
    }
#endif

// TODO (scorp#1#): Analog CFGSYS needs to be researched
    ACFG_CLK_CON_SET = ACFG_CLK_MASK;
}

boolean PCTL::GetPeripheralPowerStatus(uint32_t Periph)
{
    if      (Periph <= PD_CNFG_MAX) return !(CNFG_PDN_CON(Periph >> 4) & (1 << (Periph & 0x0F)));
    else if (Periph <= PD_ACFG_MAX) return !(ACFG_CLK_CON & (1 << (Periph & 0x0F)));

    return false;
}
