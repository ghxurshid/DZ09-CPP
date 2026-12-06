// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
 * SettingsMenu — see settingsmenu.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "settingsmenu.h"
#include "uikit.h"
#include "scrolllist.h"
#include "themescreen.h"
#include "systemsettings.h"
#include "hardwaresettings.h"
#include "aboutscreen.h"

SettingsMenu& Setm = SettingsMenu::GetInstance();

pGUIOBJECT SettingsMenu::Root    = nullptr;
boolean    SettingsMenu::Built   = false;
boolean    SettingsMenu::Visible = false;

namespace
{
    const char *const ITEMS[] = { "Themes", "System", "Hardware", "About" };
    constexpr int32_t COUNT   = 4;
}

boolean SettingsMenu::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    UiKit::AddHeader(Root, "SETTINGS");

    if (!Lst.Initialize(Root, UiKit::BodyRect()))
    {
        Destroy();
        return false;
    }
    Lst.SetItemSource(&SettingsMenu::ItemCount, &SettingsMenu::ItemText);
    Lst.SetOnSelect(&SettingsMenu::OnSelect);

    Built = true;
    return true;
}

void SettingsMenu::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Lst.Show();
    Gui.Invalidate(Root);
    Visible = true;
}

void SettingsMenu::Hide()
{
    if (!Built || !Visible) return;
    Lst.Hide();
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void SettingsMenu::Destroy()
{
    Lst.Destroy();
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = nullptr;
    Built = Visible = false;
}

int32_t SettingsMenu::ItemCount()
{
    return COUNT;
}

const char *SettingsMenu::ItemText(int32_t Index)
{
    return ((Index >= 0) && (Index < COUNT)) ? ITEMS[Index] : nullptr;
}

void SettingsMenu::OnSelect(int32_t Index)
{
    switch (Index)
    {
    case 0: Nav.Push(&ThemeScreenScreen);       break;
    case 1: Nav.Push(&SystemSettingsScreen);    break;
    case 2: Nav.Push(&HardwareSettingsScreen);  break;
    case 3: Nav.Push(&AboutScreenScreen);       break;
    default: break;
    }
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Setm.Initialize(); }
    void    ScrShow()    { Setm.Show(); }
    void    ScrHide()    { Setm.Hide(); }
    void    ScrDestroy() { Setm.Destroy(); }
}

const TUISCREEN SettingsMenuScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "SettingsMenu" };
