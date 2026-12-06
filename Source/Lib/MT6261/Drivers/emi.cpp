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
 * EMI — External Memory Interface / Boot-time Memory Remap
 *
 * Purpose:
 *   Controls how SRAM, SF (serial flash), and the boot ROM are mapped
 *   into the ARM9's address space. Used by the bootloader to flip from
 *   the BROM/SRAM image layout to the application-RAM layout after the
 *   2nd-stage image has been loaded.
 *
 * Public API:
 *   MemoryRemap(Mode)   one-shot remap; Mode values include:
 *                         MR_BOOTCODE  — BROM at low addresses (cold boot)
 *                         MR_FB0RB1    — SF flash first, RAM bank 1
 *                         MR_FB1RB0    — SF flash second, RAM bank 0 (app)
 *
 * Threats / hazards:
 *   - **Self-relocation**: code currently executing from the region being
 *     remapped will fault. The bootloader calls MemoryRemap from a thunk
 *     guaranteed to be in RAM or in an unmoved region.
 *   - Interrupts and cache MUST be off during the swap. The implementation
 *     disables both with USEINTERRUPTS guard + MPU_DisableCache() and
 *     restores afterwards — do not bypass that pattern.
 *   - Cache is invalidated implicitly by MPU_DisableCache(); stale lines
 *     from the old mapping would otherwise return wrong data.
 *   - Application code should never call this — only the bootloader does.
 *     Calling it post-boot from the app will likely lock up the chip.
 *
 * Design Patterns:
 *   Singleton — one EMI block.
 * SOLID:
 *   SRP — memory layout switch only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "emi.h"

EMI& Emi = EMI::GetInstance();

void EMI::MemoryRemap(MREMAP Mode)
{
    boolean CacheState;

#ifdef USEINTERRUPTS
    uint32_t intflags = __disable_interrupts();
#endif
    CacheState = MPU_DisableCache();
    EMI_REMAP = Mode & EMI_REMAP_MODE_MASK;
    MPU_RestoreCacheEnState(CacheState);
#ifdef USEINTERRUPTS
    __restore_interrupts(intflags);
#endif
}
