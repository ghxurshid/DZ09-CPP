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
 * System initialisation — explicit sequencing, no dynamic/static constructors
 * are relied upon here.  Initialisation order mirrors hardware dependencies:
 *
 *   Debug UART → Memory Pool → NVIC → RTC → EventManager →
 *   TimerManager → PMU → Interrupts → Application
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "appinit.h"
#include "init.h"

void Init(void)
{
    boolean Result;

    Dbg.Initialize();
    DebugPrint("\r\n--System initialization--\r\n");

    Pmu.SetPWRKEYLongPressFunction(LPF_REBOOT, true);

    MPU_Initialize();
    Pctl.Initialize();
    Gpio.Initialize();

    Usc.StartCounter();

    DebugPrint("Initialize serial flash interface:\r\n");
    Sf.Initialize();

    DebugPrint("Initialize system memory pool - ");
    {
        size_t MemSize = InitializeMemoryPool();

        if (MemSize != static_cast<size_t>(-1))
            DebugPrint("%u KiB available\r\n", static_cast<unsigned>(MemSize / 1024));
        else
            DebugPrint("failed!\r\n");
    }

    DebugPrint("Initialize NVICs...");
    Nvic.Initialize();
    DebugPrint("Complete.\r\n");

    DebugPrint("Initialize real time clock...");
    Rtc.Initialize();

    DebugPrint("Initialize event manager...");
    Result = Em.Initialize();
    DebugPrint(Result ? "Complete.\r\n" : "Failed\r\n");

    DebugPrint("Initialize low resolution timers pool...");
    Result = Lrt.Initialize();
    DebugPrint(Result ? "Complete.\r\n" : "Failed\r\n");

    DebugPrint("Power management initialization");
    Pmu.Initialize();

    Pwk.Initialize();

    __enable_interrupts();
    App.Initialize();
}
