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
 * MainMenu — see mainmenu.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "mainmenu.h"
#include "uikit.h"
#include "scrolllist.h"
#include "watchface.h"
#include "settingsmenu.h"
#include "aboutscreen.h"
#include "gallery.h"
#include "carremote.h"

MainMenu& Mm = MainMenu::GetInstance();

pGUIOBJECT MainMenu::Root    = nullptr;
boolean    MainMenu::Built   = false;
boolean    MainMenu::Visible = false;

namespace
{
    const char *const ITEMS[] = { "Watch Face", "Classic Key", "UI Gallery", "Settings", "About" };
    constexpr int32_t COUNT   = 5;
}

boolean MainMenu::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    UiKit::AddHeader(Root, "MENU");

    if (!Lst.Initialize(Root, UiKit::BodyRect()))
    {
        Destroy();
        return false;
    }
    Lst.SetItemSource(&MainMenu::ItemCount, &MainMenu::ItemText);
    Lst.SetOnSelect(&MainMenu::OnSelect);

    Built = true;
    return true;
}

void MainMenu::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Lst.Show();
    Gui.Invalidate(Root);
    Visible = true;
}

void MainMenu::Hide()
{
    if (!Built || !Visible) return;
    Lst.Hide();
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void MainMenu::Destroy()
{
    Lst.Destroy();
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = nullptr;
    Built = Visible = false;
}

int32_t MainMenu::ItemCount()
{
    return COUNT;
}

const char *MainMenu::ItemText(int32_t Index)
{
    return ((Index >= 0) && (Index < COUNT)) ? ITEMS[Index] : nullptr;
}

void MainMenu::OnSelect(int32_t Index)
{
    switch (Index)
    {
    case 0: Nav.Push(&WatchFaceScreen);    break;
    case 1: Nav.Push(&CarRemoteScreen);    break;
    case 2: Nav.Push(&GalleryScreen, QT_ZOOM_IN); break;
    case 3: Nav.Push(&SettingsMenuScreen); break;
    case 4: Nav.Push(&AboutScreenScreen);  break;
    default: break;
    }
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Mm.Initialize(); }
    void    ScrShow()    { Mm.Show(); }
    void    ScrHide()    { Mm.Hide(); }
    void    ScrDestroy() { Mm.Destroy(); }
}

const TUISCREEN MainMenuScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "MainMenu" };
