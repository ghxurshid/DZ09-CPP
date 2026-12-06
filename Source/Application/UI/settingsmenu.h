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
 * SettingsMenu — the settings hub: Themes, System, Hardware, About.
 *
 * A themed [[scrolllist]] whose rows push the matching sub-screen onto the
 * [[navigator]]. See [[settingsmenu]] in the design docs.
 *
 * Design Patterns: Singleton, Template Method (ScreenBase), Strategy (list
 * item source). SOLID: SRP — routing only; each sub-screen owns its policy.
 *---------------------------------------------------------------------------*/
#ifndef _SETTINGSMENU_H_
#define _SETTINGSMENU_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

class SettingsMenu : public Singleton<SettingsMenu>, public ScreenBase<SettingsMenu>
{
    friend class Singleton<SettingsMenu>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    SettingsMenu() = default;

    static int32_t     ItemCount();
    static const char *ItemText(int32_t Index);
    static void        OnSelect(int32_t Index);

    static pGUIOBJECT Root;
    static boolean    Built;
    static boolean    Visible;
};

extern SettingsMenu& Setm;
extern const TUISCREEN SettingsMenuScreen;

#endif /* _SETTINGSMENU_H_ */
