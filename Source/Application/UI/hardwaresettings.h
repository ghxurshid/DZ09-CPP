/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2026 AJScorp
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
 * HardwareSettings — device knobs (backlight brightness, vibration).
 *
 * A [[scrolllist]] whose rows drive real peripherals: brightness cycles and
 * applies to the [[backlight]] immediately; vibration toggles the haptics
 * gate honoured by the remote; "Test vibration" pulses the motor. All
 * changes persist via [[settings]].
 *
 * Design Patterns: Singleton, Template Method (ScreenBase), Command. SOLID:
 * SRP — hardware knobs only.
 *---------------------------------------------------------------------------*/
#ifndef _HARDWARESETTINGS_H_
#define _HARDWARESETTINGS_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

class HardwareSettings : public Singleton<HardwareSettings>, public ScreenBase<HardwareSettings>
{
    friend class Singleton<HardwareSettings>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    HardwareSettings() = default;

    static int32_t     ItemCount();
    static const char *ItemText(int32_t Index);
    static void        OnSelect(int32_t Index);

    static pGUIOBJECT Root;
    static boolean    Built;
    static boolean    Visible;
};

extern HardwareSettings& Hw;
extern const TUISCREEN HardwareSettingsScreen;

#endif /* _HARDWARESETTINGS_H_ */
