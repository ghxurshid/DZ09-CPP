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
 * SystemSettings — software preferences (watch style, clock format, reset).
 *
 * A [[scrolllist]] of "tap to change" rows: each row shows its current value
 * and cycles/toggles it on tap, persisting via [[settings]]. See
 * [[systemsettings]] in the design docs.
 *
 * Design Patterns: Singleton, Template Method (ScreenBase), Command (per-row
 * mutation). SOLID: SRP — software preferences only (hardware knobs live in
 * [[hardwaresettings]]).
 *---------------------------------------------------------------------------*/
#ifndef _SYSTEMSETTINGS_H_
#define _SYSTEMSETTINGS_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

class SystemSettings : public Singleton<SystemSettings>, public ScreenBase<SystemSettings>
{
    friend class Singleton<SystemSettings>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    SystemSettings() = default;

    static int32_t     ItemCount();
    static const char *ItemText(int32_t Index);
    static void        OnSelect(int32_t Index);

    static pGUIOBJECT Root;
    static boolean    Built;
    static boolean    Visible;
};

extern SystemSettings& Sys;
extern const TUISCREEN SystemSettingsScreen;

#endif /* _SYSTEMSETTINGS_H_ */
