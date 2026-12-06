/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2026 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * Bare-metal C++ ABI runtime stubs.
 *
 * These symbols are pulled in by the compiler when generating code for
 * function-local static initialization (Meyers singleton, etc.) and for
 * memory-barrier intrinsics on ARMv5TE (which has no DMB instruction).
 * libgcc would normally provide them, but the linker is invoked with
 * -eb_lib=n which excludes libgcc — so we provide our own definitions.
 *
 * Single-core ARM9 with no RTOS: init races are impossible, the guards
 * collapse to a one-shot "did this run yet?" check, and the memory
 * barrier is a no-op.
 *---------------------------------------------------------------------------*/

extern "C" int __cxa_guard_acquire(__INT64_TYPE__ *g) noexcept
{
    return !*reinterpret_cast<volatile char *>(g);
}

extern "C" void __cxa_guard_release(__INT64_TYPE__ *g) noexcept
{
    *reinterpret_cast<volatile char *>(g) = 1;
}

extern "C" void __cxa_guard_abort(__INT64_TYPE__ *) noexcept {}

extern "C" void __sync_synchronize() noexcept {}
