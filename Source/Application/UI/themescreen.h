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
 * ThemeScreen — pick the active colour theme, applied live.
 *
 * Lists every [[theme]] preset with a swatch; selecting one switches the
 * active palette, persists it via [[settings]], and reloads the screen so
 * the whole UI (including this picker) instantly re-colours.
 *
 * Design Patterns: Singleton, Template Method (ScreenBase), Strategy (theme
 * presets), Observer (Nav.Reload rebuilds on change). SOLID: SRP — theme
 * selection only.
 *---------------------------------------------------------------------------*/
#ifndef _THEMESCREEN_H_
#define _THEMESCREEN_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

class ThemeScreen : public Singleton<ThemeScreen>, public ScreenBase<ThemeScreen>
{
    friend class Singleton<ThemeScreen>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    ThemeScreen() = default;

    /* Custom-drawn rows (swatch + name + active tick). */
    static void OnListPaint  (pGUIOBJECT Obj, pRECT Clip);
    static void OnListPress  (pGUIOBJECT Obj, pPOINT Pt);
    static void OnListRelease(pGUIOBJECT Obj, pPOINT Pt);
    static void OnListClick  (pGUIOBJECT Obj, pPOINT Pt);

    static int32_t RowFromLocalY(pGUIOBJECT Obj, int16_t Y);

    static pGUIOBJECT Root;
    static pGUIOBJECT ListWin;
    static int16_t    PressRow;
    static boolean    Built;
    static boolean    Visible;
};

extern ThemeScreen& Ths;
extern const TUISCREEN ThemeScreenScreen;

#endif /* _THEMESCREEN_H_ */
