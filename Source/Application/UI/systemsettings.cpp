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
 * SystemSettings — see systemsettings.h for design rationale.
 *---------------------------------------------------------------------------*/
#include <cstring>
#include "systemconfig.h"
#include "systemsettings.h"
#include "uikit.h"
#include "scrolllist.h"
#include "watchface.h"
#include "../settings.h"

SystemSettings& Sys = SystemSettings::GetInstance();

pGUIOBJECT SystemSettings::Root    = nullptr;
boolean    SystemSettings::Built   = false;
boolean    SystemSettings::Visible = false;

namespace
{
    enum { ROW_STYLE = 0, ROW_CLOCK = 1, ROW_RESET = 2, ROW_COUNT = 3 };

    /* One caption buffer per row (regenerated on each ItemText call so the
     * displayed value tracks the live setting). */
    char RowBuf[ROW_COUNT][28];

    const char *StyleName(TWFSTYLE Style)
    {
        switch (Style)
        {
        case WFS_DIGITAL_FULL:    return "Full";
        case WFS_DIGITAL_COMPACT: return "Compact";
        case WFS_HMS_BIG:         return "Big";
        default:                  return "?";
        }
    }
}

boolean SystemSettings::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    UiKit::AddHeader(Root, "SYSTEM");

    if (!Lst.Initialize(Root, UiKit::BodyRect()))
    {
        Destroy();
        return false;
    }
    Lst.SetItemSource(&SystemSettings::ItemCount, &SystemSettings::ItemText);
    Lst.SetOnSelect(&SystemSettings::OnSelect);

    Built = true;
    return true;
}

void SystemSettings::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Lst.Show();
    Gui.Invalidate(Root);
    Visible = true;
}

void SystemSettings::Hide()
{
    if (!Built || !Visible) return;
    Lst.Hide();
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void SystemSettings::Destroy()
{
    Lst.Destroy();
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = nullptr;
    Built = Visible = false;
}

int32_t SystemSettings::ItemCount()
{
    return ROW_COUNT;
}

const char *SystemSettings::ItemText(int32_t Index)
{
    if ((Index < 0) || (Index >= ROW_COUNT)) return nullptr;
    char *B = RowBuf[Index];

    switch (Index)
    {
    case ROW_STYLE:
        strcpy(B, "Watch: ");
        strcat(B, StyleName(Cfg.GetWatchFaceStyle()));
        break;
    case ROW_CLOCK:
        strcpy(B, Cfg.GetUse24h() ? "Clock: 24-hour" : "Clock: 12-hour");
        break;
    case ROW_RESET:
        strcpy(B, "Restore defaults");
        break;
    default:
        B[0] = '\0';
        break;
    }
    return B;
}

void SystemSettings::OnSelect(int32_t Index)
{
    switch (Index)
    {
    case ROW_STYLE:
    {
        TWFSTYLE Next = static_cast<TWFSTYLE>((Cfg.GetWatchFaceStyle() + 1) % WFS_NUMSTYLES);
        Cfg.SetWatchFaceStyle(Next);
        Cfg.Save();
        Lst.Refresh();
        break;
    }
    case ROW_CLOCK:
        Cfg.SetUse24h(!Cfg.GetUse24h());
        Cfg.Save();
        Lst.Refresh();
        break;
    case ROW_RESET:
        Cfg.RestoreDefaults();
        Cfg.Save();
        /* Re-apply the reset values that drive live subsystems. */
        Thm.SetActive(Cfg.GetThemeId());
        BL_SetupValue(Cfg.GetBacklightPercent());
        Nav.Reload();               /* rebuild this screen with new palette */
        break;
    default:
        break;
    }
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Sys.Initialize(); }
    void    ScrShow()    { Sys.Show(); }
    void    ScrHide()    { Sys.Hide(); }
    void    ScrDestroy() { Sys.Destroy(); }
}

const TUISCREEN SystemSettingsScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "SystemSettings" };
