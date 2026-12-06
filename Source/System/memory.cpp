// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2025 - 2019 AJScorp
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
 * Memory management — TLSF-backed heap with interrupt-safe wrappers.
 *
 * C linkage is applied to malloc/free/realloc/calloc so that:
 *   1. HAL C drivers call the same allocator.
 *   2. The C++ operator new/delete (defined in patterns.hpp) delegate here.
 *
 * Design patterns:
 *   Facade — simple malloc/free API over the TLSF internals.
 *   IsDynamicMemory / IsStackMemory — used by GUI to distinguish ownership.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "tlsf.h"

static uint8_t MemoryPool[SYSMEMSIZE] __attribute__((aligned(8), section(".noinit")));

extern uintptr_t __stack_top,       __stack_limit;
extern uintptr_t __int_stack_top,   __int_stack_limit;

/* ---- pool lifecycle ------------------------------------------------------ */

extern "C" size_t InitializeMemoryPool(void)
{
    uint32_t iflags = __disable_interrupts();
    size_t   Result;

    destroy_memory_pool(MemoryPool);
    Result = init_memory_pool(SYSMEMSIZE, MemoryPool);

    __restore_interrupts(iflags);
    return Result;
}

/* ---- C allocator interface (extern "C" — must match stdlib declarations) - */

extern "C" void *malloc(size_t size)
{
    uint32_t iflags  = __disable_interrupts();
    void    *Result  = tlsf_malloc(size);

    __restore_interrupts(iflags);
    return Result;
}

extern "C" void free(void *ptr)
{
    uint32_t iflags = __disable_interrupts();

    tlsf_free(ptr);
    __restore_interrupts(iflags);
}

extern "C" void *realloc(void *ptr, size_t size)
{
    uint32_t iflags = __disable_interrupts();
    void    *Result = tlsf_realloc(ptr, size);

    __restore_interrupts(iflags);
    return Result;
}

extern "C" void *calloc(size_t nelem, size_t elem_size)
{
    uint32_t iflags = __disable_interrupts();
    void    *Result = tlsf_calloc(nelem, elem_size);

    __restore_interrupts(iflags);
    return Result;
}

/* ---- diagnostics --------------------------------------------------------- */

extern "C" uint32_t GetSysMemoryAddress(void)
{
    return reinterpret_cast<uint32_t>(&MemoryPool[0]);
}

extern "C" boolean IsDynamicMemory(void *Memory)
{
    return ((reinterpret_cast<uintptr_t>(Memory) >= reinterpret_cast<uintptr_t>(&MemoryPool[0])) &&
            (reinterpret_cast<uintptr_t>(Memory) <= reinterpret_cast<uintptr_t>(&MemoryPool[SYSMEMSIZE - 1])));
}

extern "C" boolean IsStackMemory(void *Memory)
{
    uintptr_t addr = reinterpret_cast<uintptr_t>(Memory);

    return (((addr >= reinterpret_cast<uintptr_t>(&__stack_limit)) &&
              (addr <  reinterpret_cast<uintptr_t>(&__stack_top))) ||
            ((addr >= reinterpret_cast<uintptr_t>(&__int_stack_limit)) &&
              (addr <  reinterpret_cast<uintptr_t>(&__int_stack_top))));
}

extern "C" size_t GetTotalUsedMemory(void)
{
    return get_used_size(MemoryPool);
}
