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
 * PLL — Phase-Locked Loop / System Clock Setup
 *
 * Purpose:
 *   Brings the MT6261's PLLs online and switches the ARM/MCU bus to the
 *   high-frequency clock.  Until Pll.Initialize() runs, the CPU clocks
 *   from the 26 MHz crystal directly — every peripheral that needs a
 *   fast clock (LCDIF, MSDC, USB, SF read DMA) is unusable.
 *
 * Public API:
 *   Initialize()  one-shot bring-up; must be called once, very early.
 *
 * Threats / hazards:
 *   - Boot-critical: must run before InitializeMemoryPool, NVIC bring-up,
 *     and any peripheral with PLL-derived clocks. Init() in System/init.cpp
 *     and DZ09_boot.cpp:main() handle the ordering — do not reorder.
 *   - The register magic numbers are MTK-supplied (mt6261_pll.c heritage);
 *     "fixing" them without datasheet reference will mis-tune the clock.
 *   - Interrupts MUST be disabled during the switchover.  The bootloader
 *     calls Pll.Initialize() before NVIC is up, so this is naturally safe.
 *     A re-init at runtime would need __disable_interrupts() around it.
 *   - The procedure includes Usc.Pause_us() calls — USC must already be
 *     running (`Usc.StartCounter()` precedes Pll.Initialize()).
 *
 * Design Patterns:
 *   Singleton — one PLL block on the SoC.
 * SOLID:
 *   SRP — clock-tree bring-up only; no per-peripheral gating (PCTL owns that).
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "pll.h"

PLL& Pll = PLL::GetInstance();

void PLL::Initialize()                                                                              // Copy-paste from mt6261_pll.c
{
    volatile uint32_t tmp;

    PLL_PLL_CON2 = 0x0000;
    PLL_PLL_CON3 = 0x0000;

    PLL_PLLTD_CON0 = 0x0000;

    Usc.Pause_us(1);

    tmp = PLL_UPLL_CON0;
    tmp  |= 0x0001;
    PLL_UPLL_CON0 = tmp;

    PLL_MPLL_CON0  = 0x1400;
    PLL_MPLL_CON1  = 0x0000;

    PLL_MDDS_CON0 = 0x0001;

    tmp = PLL_MPLL_CON0;
    tmp  |= 0x0001;
    PLL_MPLL_CON0  = tmp;

    Usc.Pause_us(50);

    tmp = PLL_PLL_CON4;
    tmp  &= 0xFFFB;
    PLL_PLL_CON4 = tmp;

    PLL_CLK_CONDH = 0xD000;

    PLL_CLK_CONDC = 0x8008;
    Usc.Pause_us(2);

    PLL_CLK_CONDC = 0xB620;

    Usc.Pause_us(50);
}
