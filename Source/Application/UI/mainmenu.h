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
 * MainMenu — the app launcher, reached from the home screen's menu button.
 *
 * A themed [[scrolllist]] of top-level destinations (Watch Face, Settings,
 * About). Selecting a row pushes the matching screen onto the [[navigator]];
 * the back chevron / power-key pops back to the vehicle remote.
 *
 * Design Patterns:
 *   Singleton       — one launcher.
 *   Template Method — ScreenBase<MainMenu> lifecycle ([[iscreen]]).
 *   Strategy        — the ScrollList item source is this screen's table.
 *
 * SOLID:
 *   SRP — presents the launcher list and routes selections; owns no
 *         destination logic beyond Nav.Push.
 *---------------------------------------------------------------------------*/
#ifndef _MAINMENU_H_
#define _MAINMENU_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

class MainMenu : public Singleton<MainMenu>, public ScreenBase<MainMenu>
{
    friend class Singleton<MainMenu>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    MainMenu() = default;

    static int32_t      ItemCount();
    static const char  *ItemText(int32_t Index);
    static void         OnSelect(int32_t Index);

    static pGUIOBJECT Root;
    static boolean    Built;
    static boolean    Visible;
};

extern MainMenu& Mm;
extern const TUISCREEN MainMenuScreen;

#endif /* _MAINMENU_H_ */
