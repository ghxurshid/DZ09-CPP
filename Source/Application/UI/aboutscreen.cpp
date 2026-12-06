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
 * AboutScreen — see aboutscreen.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "aboutscreen.h"
#include "uikit.h"

#define FW_VERSION      "Firmware 1.0"

AboutScreen& Abt = AboutScreen::GetInstance();

pGUIOBJECT AboutScreen::Root    = nullptr;
pGUIOBJECT AboutScreen::Panel   = nullptr;
boolean    AboutScreen::Built   = false;
boolean    AboutScreen::Visible = false;

boolean AboutScreen::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    UiKit::AddHeader(Root, "ABOUT");

    Panel = Guiw.CreateWindow(Root, UiKit::BodyRect(), nullptr, Thm.Palette().Background,
                              static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));
    if (Panel == nullptr)
    {
        Destroy();
        return false;
    }
    Guio.SetObjectHandlerOnPaint(Panel, &AboutScreen::OnPanelPaint);

    Built = true;
    return true;
}

void AboutScreen::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    Visible = true;
}

void AboutScreen::Hide()
{
    if (!Built || !Visible) return;
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void AboutScreen::Destroy()
{
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = Panel = nullptr;
    Built = Visible = false;
}

void AboutScreen::OnPanelPaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || !Obj->Visible) return;

    const TVLINDEX  Layer = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P     = Thm.Palette();
    TRECT           Win   = Obj->Position;

    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win)) Gdi.FillRectangle(Layer, Bg, P.Background);

    struct TLINE { const char *Str; TCOLOR Color; };
    const TLINE Lines[] =
    {
        { "DZ09 REMOTE",      P.Primary       },
        { "Smart Car Key",    P.TextSecondary },
        { FW_VERSION,         P.TextPrimary   },
        { BOARD_SOC_NAME " / ILI9341", P.TextSecondary },
        { Thm.NameOf(Thm.GetActiveId()), P.TextPrimary }
    };
    const int32_t N = 5;
    const int16_t BandH = 26;
    const int16_t TotalH = static_cast<int16_t>(N * BandH);
    int16_t y = static_cast<int16_t>(Win.t + ((Win.b - Win.t + 1 - TotalH) / 2));

    for (int32_t i = 0; i < N; ++i)
    {
        TRECT Band = {{ { Win.l, y }, { Win.r, static_cast<int16_t>(y + BandH - 1) } }};
        UiKit::CenterText(Layer, &Band, Clip, Lines[i].Str, Lines[i].Color, P.Background);
        y = static_cast<int16_t>(y + BandH);
    }
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Abt.Initialize(); }
    void    ScrShow()    { Abt.Show(); }
    void    ScrHide()    { Abt.Hide(); }
    void    ScrDestroy() { Abt.Destroy(); }
}

const TUISCREEN AboutScreenScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "About" };
