/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * MSDC — Memory-card / SD / MMC Host Controller
 *
 * Purpose:
 *   Two MSDC host blocks on the MT6261 (MSDC0 / MSDC1). On the DZ09 PCB
 *   MSDC0 is wired to the microSD slot (4-bit data lines, card-detect).
 *   This driver is currently a **minimal stub** — only IsMultiLineSupported
 *   is exposed. Real block I/O (CMD0/CMD8/ACMD41/CMD17/CMD24) lives in
 *   the higher-level SD application driver, which still needs to grow
 *   ReadBlocks/WriteBlocks before FatFs can mount the card. See
 *   [[Source/Lib/FatFs/diskio_sd.h]] for the gap list.
 *
 * Public API:
 *   IsMultiLineSupported(itf)   true only for MSDC0 (which has DAT1–DAT3).
 *
 * Threats / hazards:
 *   - This is a stub. Driving the controller directly via MSDC register
 *     pokes works but bypasses card-state-machine sanity. Real usage
 *     needs the full command/response sequencer.
 *   - The two static `MSDCCONTEXT` entries are pre-baked with the MT6261
 *     PD codes — do not reorder MSDC0/MSDC1.
 *   - The disabled (#if 0) MSDC_Reset / MSDC_ClockInit live as a reference
 *     of what a real init looks like — they have dependencies (USC for
 *     reset settle, PCTL for clock gate) that aren't wired up yet.
 *   - PMU.TurnOnVMC + Pmu.SetVoltageVMC must precede card access (powers
 *     the SD socket). Forgetting this returns NORESP for every command.
 *
 * Design Patterns:
 *   Singleton-of-instances — one class manages both MSDC modules.
 * SOLID:
 *   SRP — host-controller register access only; FAT logic and card-state
 *         machine belong above.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "msdc.h"

MSDC& Msdc = MSDC::GetInstance();

static TMSDCCONTEXT MSDCCONTEXT[MSDC_ITFNUM] =
{
    {MSDC0, PD_MSDC},
    {MSDC1, PD_MSDC2}
};

#if 0  /* unused — kept for future use */
static TMSDCCONTEXT *MSDC_GetModuleContext(TMSDC Index)
{
    if (Index >= MSDC_ITFNUM) return nullptr;
    else return &MSDCCONTEXT[Index];
}

static void MSDC_Reset(TMSDCCONTEXT *Context)
{
    Context->MSDC->MSDC_CFG |= MSDC_RST;
    Usc.Pause_us(2000);
    Context->MSDC->MSDC_CFG &= ~(MSDC_RST | MSDC_EN);
}

static void MSDC_ClockInit(TMSDCCONTEXT *Context)
{
    Context->MSDC->CLK_RED &= ~MSDC_CLKPAD_RED;
    Context->MSDC->SDC_CFG  = (Context->MSDC->SDC_CFG & ~SDC_DTOC(-1)) | SDC_DTOC(80);
}
#endif

boolean MSDC::IsMultiLineSupported(TMSDC Index)
{
    return (Index == MSDC_ITF0) ? true : false;
}
