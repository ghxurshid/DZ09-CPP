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
 * ScrollList — see scrolllist.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "scrolllist.h"

ScrollList& Lst = ScrollList::GetInstance();

/*--- static storage ---*/
pGUIOBJECT    ScrollList::Container        = nullptr;
pLISTCOUNTFN  ScrollList::GetCountFn       = nullptr;
pLISTITEMFN   ScrollList::GetItemFn        = nullptr;
pLISTSELECTFN ScrollList::OnSelectFn       = nullptr;
int32_t       ScrollList::ScrollPx         = 0;
int32_t       ScrollList::ViewportH        = 0;
int16_t       ScrollList::PressStartY      = 0;
int32_t       ScrollList::PressStartScroll = 0;
int16_t       ScrollList::LastDragY        = 0;
int32_t       ScrollList::TotalDragPx      = 0;
boolean       ScrollList::Built            = false;
boolean       ScrollList::Visible          = false;

/* Colours are pulled live from the active [[theme]] at paint time so the
 * list re-tints when the palette changes (Nav.Reload rebuilds the screen). */

/*============================================================================
 * Lifecycle
 *============================================================================*/

boolean ScrollList::Initialize(pGUIOBJECT Parent, TRECT Position)
{
    if (Built) return true;
    if ((Parent == nullptr) || !GuiWin::IsWindowObject(Parent)) return false;

    DebugPrint("ScrollList: building UI tree...\r\n");

    Container = Guiw.CreateWindow(Parent, Position, nullptr, Thm.Palette().Background,
                                  static_cast<TGOFLAGS>(GF_ENABLED));   /* hidden until Show */
    if (Container == nullptr)
    {
        DebugPrint("ScrollList: window alloc failed\r\n");
        return false;
    }

    Guio.SetObjectHandlerOnPaint  (Container, &ScrollList::OnPaint);
    Guio.SetObjectHandlerOnPress  (Container, &ScrollList::OnPress);
    Guio.SetObjectHandlerOnMove   (Container, &ScrollList::OnMove);
    Guio.SetObjectHandlerOnRelease(Container, &ScrollList::OnRelease);

    ViewportH = Position.b - Position.t + 1;
    ScrollPx  = 0;
    Built = true;
    return true;
}

void ScrollList::SetItemSource(pLISTCOUNTFN GetCount, pLISTITEMFN GetItem)
{
    GetCountFn = GetCount;
    GetItemFn  = GetItem;
    if (Built) ClampScroll();
}

void ScrollList::SetOnSelect(pLISTSELECTFN Handler)
{
    OnSelectFn = Handler;
}

void ScrollList::Show()
{
    if (!Built || Visible) return;
    Guio.SetObjectVisibility(Container, true);
    Visible = true;
}

void ScrollList::Hide()
{
    if (!Built || !Visible) return;
    Guio.SetObjectVisibility(Container, false);
    Visible = false;
}

void ScrollList::Destroy()
{
    if (Container != nullptr) Guio.DestroyObject(Container);
    Container = nullptr;
    GetCountFn = nullptr; GetItemFn = nullptr; OnSelectFn = nullptr;
    Built = Visible = false;
}

void ScrollList::Refresh()
{
    if (!Built) return;
    ClampScroll();
    Gui.Invalidate(Container);
}

void ScrollList::ScrollTo(int32_t TopRowIndex)
{
    if (!Built) return;
    ScrollPx = TopRowIndex * SCROLLLIST_ROW_HEIGHT;
    ClampScroll();
    Gui.Invalidate(Container);
}

/*============================================================================
 * Painting
 *============================================================================*/

void ScrollList::OnPaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || (GetCountFn == nullptr)) return;

    const TVLINDEX  Layer = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P     = Thm.Palette();
    const TCOLOR    BG_COLOR  = P.Background;
    const TCOLOR    FG_COLOR  = P.TextPrimary;
    const TCOLOR    SEP_COLOR = P.Separator;
    TRECT           Win   = Obj->Position;
    const int32_t   Count = GetCountFn();

    /* Background fill across the clip region. */
    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win))
        Gdi.FillRectangle(Layer, Bg, BG_COLOR);

    if ((Count <= 0) || (GetItemFn == nullptr)) return;

    const int32_t FirstRow = ScrollPx / SCROLLLIST_ROW_HEIGHT;
    const int32_t Offset   = ScrollPx - (FirstRow * SCROLLLIST_ROW_HEIGHT);

    for (int32_t Row = FirstRow; Row < Count; ++Row)
    {
        const int16_t RowTopRel = static_cast<int16_t>((Row - FirstRow) * SCROLLLIST_ROW_HEIGHT - Offset);
        const int16_t RowTopAbs = static_cast<int16_t>(Win.t + RowTopRel);
        if (RowTopAbs >= Win.b) break;

        TRECT RowRect;
        RowRect.l = Win.l;
        RowRect.t = RowTopAbs;
        RowRect.r = Win.r;
        RowRect.b = static_cast<int16_t>(RowTopAbs + SCROLLLIST_ROW_HEIGHT - 1);
        if (RowRect.b > Win.b) RowRect.b = Win.b;

        TRECT ClippedRect = RowRect;
        if (!Gdi.ANDRectangles(&ClippedRect, Clip)) continue;

        const char *Caption = GetItemFn(Row);
        if (Caption != nullptr)
        {
            TTEXT Txt = Text(DEFAULTFONT,
                             const_cast<char *>(Caption),
                             static_cast<TTXTALIGN>(AH_LEFT | AV_CENTER),
                             TextColor(FG_COLOR, BG_COLOR));

            /* Inset 6 px on the left so text doesn't kiss the edge. */
            TRECT TextRect = RowRect;
            TextRect.l = static_cast<int16_t>(TextRect.l + 6);

            pRLIST Back = Gdif.DrawText(Layer, &Txt, &TextRect, &ClippedRect,
                                        FG_COLOR, BG_COLOR);
            if (Back != nullptr) Gdi.DeleteRList(Back);
        }

        /* Bottom separator line. */
        if (RowRect.b < Win.b)
        {
            TPOINT P0 = { RowRect.l, RowRect.b };
            TPOINT P1 = { RowRect.r, RowRect.b };
            Gdi.DrawLine(Layer, P0, P1, SEP_COLOR);
        }
    }
}

/*============================================================================
 * Gesture
 *============================================================================*/

void ScrollList::OnPress(pGUIOBJECT /*Obj*/, pPOINT Pt)
{
    if (Pt == nullptr) return;

    PressStartY      = Pt->y;
    PressStartScroll = ScrollPx;
    LastDragY        = Pt->y;
    TotalDragPx      = 0;
}

void ScrollList::OnMove(pGUIOBJECT Obj, pPOINT Pt)
{
    if ((Obj == nullptr) || (Pt == nullptr)) return;

    const int32_t DragDelta = LastDragY - Pt->y;       /* drag up = scroll down */
    LastDragY    = Pt->y;
    ScrollPx     = PressStartScroll + (PressStartY - Pt->y);
    TotalDragPx += (DragDelta < 0) ? -DragDelta : DragDelta;

    ClampScroll();
    Gui.Invalidate(Obj);
}

void ScrollList::OnRelease(pGUIOBJECT /*Obj*/, pPOINT Pt)
{
    if (Pt == nullptr) return;

    if ((TotalDragPx < SCROLLLIST_TAP_THRESH_PX) && (OnSelectFn != nullptr))
    {
        const int32_t Row = RowFromY(PressStartY);
        if (Row >= 0) OnSelectFn(Row);
    }
}

/*============================================================================
 * Helpers
 *============================================================================*/

void ScrollList::ClampScroll()
{
    const int32_t MaxPx = MaxScrollPx();
    if (ScrollPx < 0)      ScrollPx = 0;
    if (ScrollPx > MaxPx)  ScrollPx = MaxPx;
}

int32_t ScrollList::MaxScrollPx()
{
    if (GetCountFn == nullptr) return 0;
    const int32_t Count   = GetCountFn();
    const int32_t TotalH  = Count * SCROLLLIST_ROW_HEIGHT;
    const int32_t MaxPx   = TotalH - ViewportH;
    return (MaxPx > 0) ? MaxPx : 0;
}

int32_t ScrollList::RowFromY(int16_t LocalY)
{
    /* LocalY is local to the Container window. */
    if (GetCountFn == nullptr) return -1;
    const int32_t Count = GetCountFn();
    const int32_t Row   = (LocalY + ScrollPx) / SCROLLLIST_ROW_HEIGHT;
    return ((Row >= 0) && (Row < Count)) ? Row : -1;
}
