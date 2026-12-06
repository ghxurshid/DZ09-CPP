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
 * HardwareSettings — see hardwaresettings.h for design rationale.
 *---------------------------------------------------------------------------*/
#include <cstring>
#include "systemconfig.h"
#include "hardwaresettings.h"
#include "uikit.h"
#include "scrolllist.h"
#include "vibrator.h"
#include "../settings.h"

HardwareSettings& Hw = HardwareSettings::GetInstance();

pGUIOBJECT HardwareSettings::Root    = nullptr;
boolean    HardwareSettings::Built   = false;
boolean    HardwareSettings::Visible = false;

namespace
{
    enum { ROW_BRIGHT = 0, ROW_VIBRATE = 1, ROW_TEST = 2, ROW_COUNT = 3 };

    char RowBuf[ROW_COUNT][28];

    /* Discrete brightness steps the row cycles through. */
    const uint8_t BRIGHT_STEPS[] = { 30, 50, 70, 100 };
    constexpr int32_t BRIGHT_NSTEPS = 4;

    uint8_t NextBrightness(uint8_t Current)
    {
        /* Pick the first step strictly greater than Current, wrapping to
         * the lowest step after the top. */
        for (int32_t i = 0; i < BRIGHT_NSTEPS; ++i)
            if (BRIGHT_STEPS[i] > Current) return BRIGHT_STEPS[i];
        return BRIGHT_STEPS[0];
    }
}

boolean HardwareSettings::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    UiKit::AddHeader(Root, "HARDWARE");

    if (!Lst.Initialize(Root, UiKit::BodyRect()))
    {
        Destroy();
        return false;
    }
    Lst.SetItemSource(&HardwareSettings::ItemCount, &HardwareSettings::ItemText);
    Lst.SetOnSelect(&HardwareSettings::OnSelect);

    Built = true;
    return true;
}

void HardwareSettings::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Lst.Show();
    Gui.Invalidate(Root);
    Visible = true;
}

void HardwareSettings::Hide()
{
    if (!Built || !Visible) return;
    Lst.Hide();
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void HardwareSettings::Destroy()
{
    Lst.Destroy();
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = nullptr;
    Built = Visible = false;
}

int32_t HardwareSettings::ItemCount()
{
    return ROW_COUNT;
}

const char *HardwareSettings::ItemText(int32_t Index)
{
    if ((Index < 0) || (Index >= ROW_COUNT)) return nullptr;
    char *B = RowBuf[Index];

    switch (Index)
    {
    case ROW_BRIGHT:
    {
        char Num[12];
        (void)UiKit::Utoa(Cfg.GetBacklightPercent(), Num);
        strcpy(B, "Brightness: ");
        strcat(B, Num);
        strcat(B, "%");
        break;
    }
    case ROW_VIBRATE:
        strcpy(B, Cfg.GetVibrationEnabled() ? "Vibration: On" : "Vibration: Off");
        break;
    case ROW_TEST:
        strcpy(B, "Test vibration");
        break;
    default:
        B[0] = '\0';
        break;
    }
    return B;
}

void HardwareSettings::OnSelect(int32_t Index)
{
    switch (Index)
    {
    case ROW_BRIGHT:
    {
        const uint8_t Next = NextBrightness(Cfg.GetBacklightPercent());
        Cfg.SetBacklightPercent(Next);
        Cfg.Save();
        BL_SetupValue(Next);            /* apply to the panel immediately */
        Lst.Refresh();
        break;
    }
    case ROW_VIBRATE:
    {
        const boolean On = !Cfg.GetVibrationEnabled();
        Cfg.SetVibrationEnabled(On);
        Cfg.Save();
        if (On) Vib.Buzz(40);           /* confirm the newly-enabled motor */
        Lst.Refresh();
        break;
    }
    case ROW_TEST:
        Vib.Buzz(150);                  /* always previews, even if gated  */
        break;
    default:
        break;
    }
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Hw.Initialize(); }
    void    ScrShow()    { Hw.Show(); }
    void    ScrHide()    { Hw.Hide(); }
    void    ScrDestroy() { Hw.Destroy(); }
}

const TUISCREEN HardwareSettingsScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "HardwareSettings" };
