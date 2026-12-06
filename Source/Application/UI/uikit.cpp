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
 * UiKit — see uikit.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "uikit.h"
#include "navigator.h"

/* A screen root fills the whole panel; its parent (the shared layer) sits at
 * (0,0), so child rectangles are expressed directly in screen coordinates. */

const char *UiKit::HeaderTitle = "";

/*============================================================================
 * Raster primitives
 *============================================================================*/

void UiKit::FillR(TVLINDEX Layer, int16_t l, int16_t t, int16_t r, int16_t b, TCOLOR Color)
{
    if ((r < l) || (b < t)) return;
    TRECT Rct = {{ {l, t}, {r, b} }};
    Gdi.FillRectangle(Layer, Rct, Color);
}

void UiKit::HairLine(TVLINDEX Layer, int16_t l, int16_t r, int16_t y, TCOLOR Color)
{
    TPOINT P0 = { l, y };
    TPOINT P1 = { r, y };
    Gdi.DrawLine(Layer, P0, P1, Color);
}

void UiKit::ChevronLeft(TVLINDEX Layer, int16_t cx, int16_t cy, int16_t size, TCOLOR Color)
{
    const int16_t h = static_cast<int16_t>(size / 2);

    /* Two 3-px-thick diagonal strokes forming "‹". */
    for (int16_t k = 0; k < 3; ++k)
    {
        TPOINT A = { static_cast<int16_t>(cx + h + k), static_cast<int16_t>(cy - h) };
        TPOINT B = { static_cast<int16_t>(cx - h + k), cy };
        TPOINT C = { static_cast<int16_t>(cx + h + k), static_cast<int16_t>(cy + h) };
        Gdi.DrawLine(Layer, A, B, Color);
        Gdi.DrawLine(Layer, B, C, Color);
    }
}

void UiKit::CenterText(TVLINDEX Layer, pRECT Area, pRECT Clip, const char *Str,
                       TCOLOR Fg, TCOLOR Bg)
{
    if ((Str == nullptr) || (Area == nullptr) || (Clip == nullptr)) return;

    TTEXT Txt = Text(DEFAULTFONT, const_cast<char *>(Str),
                     static_cast<TTXTALIGN>(AH_CENTER | AV_CENTER),
                     TextColor(Fg, Bg));
    pRLIST Back = Gdif.DrawText(Layer, &Txt, Area, Clip, Fg, Bg);
    if (Back != nullptr) Gdi.DeleteRList(Back);
}

size_t UiKit::Utoa(uint32_t Value, char *Out)
{
    char   Tmp[11];
    size_t n = 0;

    if (Value == 0)
    {
        Out[0] = '0';
        Out[1] = '\0';
        return 1;
    }
    while ((Value != 0) && (n < sizeof(Tmp)))
    {
        Tmp[n++] = static_cast<char>('0' + (Value % 10u));
        Value /= 10u;
    }
    for (size_t i = 0; i < n; ++i) Out[i] = Tmp[n - 1 - i];
    Out[n] = '\0';
    return n;
}

void UiKit::LeftText(TVLINDEX Layer, pRECT Area, pRECT Clip, const char *Str,
                     TCOLOR Fg, TCOLOR Bg)
{
    if ((Str == nullptr) || (Area == nullptr) || (Clip == nullptr)) return;

    TRECT Inset = *Area;
    Inset.l = static_cast<int16_t>(Inset.l + 6);

    TTEXT Txt = Text(DEFAULTFONT, const_cast<char *>(Str),
                     static_cast<TTXTALIGN>(AH_LEFT | AV_CENTER),
                     TextColor(Fg, Bg));
    pRLIST Back = Gdif.DrawText(Layer, &Txt, &Inset, Clip, Fg, Bg);
    if (Back != nullptr) Gdi.DeleteRList(Back);
}

/*============================================================================
 * Screen scaffolding
 *============================================================================*/

TRECT UiKit::BodyRect()
{
    return Rect(0, static_cast<int16_t>(StatusH + HeaderH),
               static_cast<int16_t>(ScreenW - 1), static_cast<int16_t>(ScreenH - 1));
}

pGUIOBJECT UiKit::CreateScreenRoot()
{
    pGUIOBJECT Layer = Nav.ContentLayer();
    if (Layer == nullptr) return nullptr;

    const TPALETTE &P = Thm.Palette();
    return Guiw.CreateWindow(Layer,
                             Rect(0, 0, static_cast<int16_t>(ScreenW - 1),
                                        static_cast<int16_t>(ScreenH - 1)),
                             nullptr, P.Background,
                             static_cast<TGOFLAGS>(GF_ENABLED));   /* hidden until Show */
}

pGUIOBJECT UiKit::AddHeader(pGUIOBJECT Root, const char *Title)
{
    if (Root == nullptr) return nullptr;

    HeaderTitle = (Title != nullptr) ? Title : "";

    const TPALETTE &P = Thm.Palette();
    pGUIOBJECT Hdr = Guiw.CreateWindow(Root,
                                       Rect(0, StatusH,
                                            static_cast<int16_t>(ScreenW - 1),
                                            static_cast<int16_t>(StatusH + HeaderH - 1)),
                                       nullptr, P.Surface,
                                       static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));
    if (Hdr != nullptr)
    {
        Guio.SetObjectHandlerOnPaint(Hdr, &UiKit::OnHeaderPaint);
        Guio.SetObjectHandlerOnClick(Hdr, &UiKit::OnHeaderClick);
    }
    return Hdr;
}

void UiKit::OnHeaderPaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || !Obj->Visible) return;

    const TVLINDEX  Layer = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P     = Thm.Palette();
    TRECT           Win   = Obj->Position;

    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win))
        Gdi.FillRectangle(Layer, Bg, P.Surface);

    /* Back chevron on the left. */
    ChevronLeft(Layer, static_cast<int16_t>(Win.l + 18),
                static_cast<int16_t>((Win.t + Win.b) / 2), 14, P.Primary);

    /* Bottom hairline separator. */
    HairLine(Layer, Win.l, Win.r, Win.b, P.Separator);

    /* Title, centred (leaving room for the chevron). */
    TRECT TitleRect = Win;
    TitleRect.l = static_cast<int16_t>(Win.l + 34);
    TitleRect.r = static_cast<int16_t>(Win.r - 34);
    CenterText(Layer, &TitleRect, Clip, HeaderTitle, P.TextPrimary, P.Surface);
}

void UiKit::OnHeaderClick(pGUIOBJECT /*Obj*/, pPOINT /*Pt*/)
{
    Nav.Pop();
}
