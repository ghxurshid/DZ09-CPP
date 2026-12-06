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
 * AboutScreen — device / firmware information.
 *
 * A static info panel (product, firmware, SoC, panel, active theme). No
 * scrolling — a handful of centred labels on a themed root. Back pops.
 *
 * Design Patterns: Singleton, Template Method (ScreenBase). SOLID: SRP —
 * display device metadata only.
 *---------------------------------------------------------------------------*/
#ifndef _ABOUTSCREEN_H_
#define _ABOUTSCREEN_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

class AboutScreen : public Singleton<AboutScreen>, public ScreenBase<AboutScreen>
{
    friend class Singleton<AboutScreen>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    AboutScreen() = default;

    static void OnPanelPaint(pGUIOBJECT Obj, pRECT Clip);

    static pGUIOBJECT Root;
    static pGUIOBJECT Panel;
    static boolean    Built;
    static boolean    Visible;
};

extern AboutScreen& Abt;
extern const TUISCREEN AboutScreenScreen;

#endif /* _ABOUTSCREEN_H_ */
