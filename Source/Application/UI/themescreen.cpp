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
 * ThemeScreen — see themescreen.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "themescreen.h"
#include "uikit.h"
#include "../settings.h"

ThemeScreen& Ths = ThemeScreen::GetInstance();

pGUIOBJECT ThemeScreen::Root     = nullptr;
pGUIOBJECT ThemeScreen::ListWin  = nullptr;
int16_t    ThemeScreen::PressRow = -1;
boolean    ThemeScreen::Built    = false;
boolean    ThemeScreen::Visible  = false;

namespace
{
    constexpr int16_t ROW_H = 44;

    /* A mini "phone screen" swatch: the theme's Background with a Primary
     * accent bar and a Success dot, so each row previews the real palette. */
    void DrawSwatch(TVLINDEX Layer, int16_t l, int16_t t, const TPALETTE &Pi)
    {
        const int16_t w = 44;
        const int16_t h = 28;
        UiKit::FillR(Layer, l, t, static_cast<int16_t>(l + w), static_cast<int16_t>(t + h), Pi.Background);
        UiKit::FillR(Layer, l, t, static_cast<int16_t>(l + 6), static_cast<int16_t>(t + h), Pi.Primary);
        UiKit::FillR(Layer, static_cast<int16_t>(l + w - 12), static_cast<int16_t>(t + h - 12),
                     static_cast<int16_t>(l + w - 4),  static_cast<int16_t>(t + h - 4), Pi.Success);
    }

    /* A check mark from two strokes. */
    void DrawCheck(TVLINDEX Layer, int16_t cx, int16_t cy, TCOLOR Color)
    {
        for (int16_t k = 0; k < 3; ++k)
        {
            TPOINT A = { static_cast<int16_t>(cx - 8), static_cast<int16_t>(cy + k) };
            TPOINT B = { static_cast<int16_t>(cx - 2), static_cast<int16_t>(cy + 6 + k) };
            TPOINT C = { static_cast<int16_t>(cx + 8), static_cast<int16_t>(cy - 6 + k) };
            Gdi.DrawLine(Layer, A, B, Color);
            Gdi.DrawLine(Layer, B, C, Color);
        }
    }
}

boolean ThemeScreen::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    UiKit::AddHeader(Root, "THEMES");

    ListWin = Guiw.CreateWindow(Root, UiKit::BodyRect(), nullptr, Thm.Palette().Background,
                                static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));
    if (ListWin == nullptr)
    {
        Destroy();
        return false;
    }
    Guio.SetObjectHandlerOnPaint  (ListWin, &ThemeScreen::OnListPaint);
    Guio.SetObjectHandlerOnPress  (ListWin, &ThemeScreen::OnListPress);
    Guio.SetObjectHandlerOnRelease(ListWin, &ThemeScreen::OnListRelease);
    Guio.SetObjectHandlerOnClick  (ListWin, &ThemeScreen::OnListClick);

    PressRow = -1;
    Built = true;
    return true;
}

void ThemeScreen::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    Visible = true;
}

void ThemeScreen::Hide()
{
    if (!Built || !Visible) return;
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void ThemeScreen::Destroy()
{
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = ListWin = nullptr;
    Built = Visible = false;
}

void ThemeScreen::OnListPaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || !Obj->Visible) return;

    const TVLINDEX  Layer = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P     = Thm.Palette();
    TRECT           Win   = Obj->Position;
    const TTHEMEID  Active = Thm.GetActiveId();

    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win)) Gdi.FillRectangle(Layer, Bg, P.Background);

    for (int32_t i = 0; i < TH_NUMTHEMES; ++i)
    {
        const int16_t Top = static_cast<int16_t>(Win.t + i * ROW_H);
        const int16_t Bot = static_cast<int16_t>(Top + ROW_H - 1);
        if (Top > Win.b) break;

        TRECT Row = {{ { Win.l, Top }, { Win.r, Bot } }};
        TRECT RowClip = Row;
        if (!Gdi.ANDRectangles(&RowClip, Clip)) continue;

        const boolean Pressed = (i == PressRow);
        const TCOLOR  Face    = Pressed ? P.SurfaceAlt : P.Surface;
        Gdi.FillRectangle(Layer, RowClip, Face);

        const TPALETTE &Pi = Thm.Get(static_cast<TTHEMEID>(i));
        const int16_t   Cy = static_cast<int16_t>((Top + Bot) / 2);

        DrawSwatch(Layer, static_cast<int16_t>(Win.l + 8), static_cast<int16_t>(Cy - 14), Pi);

        TRECT NameRect = Row;
        NameRect.l = static_cast<int16_t>(Win.l + 64);
        NameRect.r = static_cast<int16_t>(Win.r - 30);
        UiKit::LeftText(Layer, &NameRect, &RowClip, Thm.NameOf(static_cast<TTHEMEID>(i)),
                        P.TextPrimary, Face);

        if (static_cast<TTHEMEID>(i) == Active)
            DrawCheck(Layer, static_cast<int16_t>(Win.r - 18), Cy, P.Primary);

        UiKit::HairLine(Layer, Win.l, Win.r, Bot, P.Separator);
    }
}

int32_t ThemeScreen::RowFromLocalY(pGUIOBJECT Obj, int16_t Y)
{
    if (Obj == nullptr) return -1;
    const int32_t Row = Y / ROW_H;
    return ((Row >= 0) && (Row < TH_NUMTHEMES)) ? Row : -1;
}

void ThemeScreen::OnListPress(pGUIOBJECT Obj, pPOINT Pt)
{
    if (Pt == nullptr) return;
    PressRow = static_cast<int16_t>(RowFromLocalY(Obj, Pt->y));
    Gui.Invalidate(Obj);
}

void ThemeScreen::OnListRelease(pGUIOBJECT Obj, pPOINT /*Pt*/)
{
    PressRow = -1;
    Gui.Invalidate(Obj);
}

void ThemeScreen::OnListClick(pGUIOBJECT Obj, pPOINT Pt)
{
    if (Pt == nullptr) return;

    const int32_t Row = RowFromLocalY(Obj, Pt->y);
    if (Row < 0) return;

    const TTHEMEID Id = static_cast<TTHEMEID>(Row);
    if (Id == Thm.GetActiveId()) return;   /* no-op if already active */

    Thm.SetActive(Id);
    Cfg.SetThemeId(Id);
    Cfg.Save();
    PressRow = -1;

    /* Rebuild this screen (and thereby the whole visible UI on next paint)
     * with the new palette. Safe: only this screen's window subtree is
     * recreated; the Navigator's shared layer persists. */
    Nav.Reload();
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Ths.Initialize(); }
    void    ScrShow()    { Ths.Show(); }
    void    ScrHide()    { Ths.Hide(); }
    void    ScrDestroy() { Ths.Destroy(); }
}

const TUISCREEN ThemeScreenScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "Themes" };
