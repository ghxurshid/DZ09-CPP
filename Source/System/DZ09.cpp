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
 * Main entry point — C++ translation.
 *
 * Design: The main loop follows the Event-Driven Architecture pattern.
 * Em.ProcessEvents() dispatches all queued events (touch, paint, timer)
 * keeping the MCU responsive without RTOS overhead.  The watchdog is
 * fed on every iteration to detect deadlocks.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"

/* Pure-virtual stub — satisfies the linker when -fno-rtti is active */
extern "C" void __cxa_pure_virtual(void)
{
    /* A pure virtual call is a programming error; halt here so a debugger
       can catch it cleanly instead of producing random behaviour. */
    while (true) {}
}

extern "C" int main(void)
{
    Init();

    while (true)
    {
        Em.ProcessEvents();

        /* Feed the hardware watchdog to confirm the main loop is alive */
        Rgu.RestartWDT();
    }
}
