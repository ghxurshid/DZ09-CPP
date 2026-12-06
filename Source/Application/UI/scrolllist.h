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
 * ScrollList — vertical, touch-driven list-of-strings widget.
 *
 * Rendering model:
 *   The widget is a single TWIN container with a custom OnPaint that
 *   draws the rows itself — no per-item GUI objects. The data source
 *   is a pair of callbacks supplied by the caller (Strategy):
 *
 *     int32_t      (*GetCount)();
 *     const char * (*GetItem) (int32_t Index);
 *
 *   This means showing 1 000 items costs the same memory as showing 5.
 *
 * Interaction:
 *   - Press starts a potential drag, recording start Y and start scroll
 *     offset.
 *   - Move updates scroll offset by delta-Y.
 *   - Release: if total drag distance < SCROLL_TAP_THRESHOLD_PX, treat
 *     as a tap on whichever row was under the press point — fire the
 *     selection callback.
 *
 * Constraints:
 *   Singleton — only one ScrollList instance at a time. Sufficient for
 *   the current navigation model (menu screens push/pop one at a time).
 *   When two simultaneous lists are needed, store self-pointer in the
 *   container's TGUIOBJECT.Tag and look it up from static handlers.
 *
 * Design Patterns:
 *   Singleton — project convention.
 *   Strategy  — item source callbacks decouple list from data layout.
 *   Observer  — caller registers a selection-handler callback.
 *
 * SOLID:
 *   SRP — owns viewport scrolling, rendering, and gesture interpretation.
 *         The data layer (items themselves) is the caller's concern.
 *   OCP — new item layouts (icons, multi-line) can be added by extending
 *         OnPaint without changing the public API.
 *---------------------------------------------------------------------------*/
#ifndef _SCROLLLIST_H_
#define _SCROLLLIST_H_

#include "patterns.hpp"

#define SCROLLLIST_ROW_HEIGHT       30      /* px — fixed for all rows       */
#define SCROLLLIST_TAP_THRESH_PX    8       /* drag distance below = tap     */

typedef int32_t      (*pLISTCOUNTFN) ();
typedef const char * (*pLISTITEMFN)  (int32_t Index);
typedef void         (*pLISTSELECTFN)(int32_t Index);

class ScrollList : public Singleton<ScrollList>
{
    friend class Singleton<ScrollList>;
public:
    /* Attach the list to a parent (layer or window). Position is in
     * parent-local coordinates. Returns false on alloc failure. */
    boolean Initialize(pGUIOBJECT Parent, TRECT Position);

    /* Required: caller plugs in its data source before showing. */
    void    SetItemSource(pLISTCOUNTFN GetCount, pLISTITEMFN GetItem);

    /* Optional: selection handler. nullptr = clicks are ignored. */
    void    SetOnSelect  (pLISTSELECTFN Handler);

    void    Show();
    void    Hide();
    void    Destroy();

    /* Force a re-render — call after the underlying item set changes. */
    void    Refresh();

    /* Scroll programmatically. Clamped to valid range. */
    void    ScrollTo(int32_t TopRowIndex);

private:
    ScrollList() = default;

    /* GUI event handlers — registered on Container. */
    static void OnPaint  (pGUIOBJECT Obj, pRECT Clip);
    static void OnPress  (pGUIOBJECT Obj, pPOINT Pt);
    static void OnMove   (pGUIOBJECT Obj, pPOINT Pt);
    static void OnRelease(pGUIOBJECT Obj, pPOINT Pt);

    /* Helpers */
    static void    ClampScroll();
    static int32_t MaxScrollPx();
    static int32_t RowFromY(int16_t LocalY);

    /* GUI tree */
    static pGUIOBJECT Container;

    /* Data source */
    static pLISTCOUNTFN  GetCountFn;
    static pLISTITEMFN   GetItemFn;
    static pLISTSELECTFN OnSelectFn;

    /* Viewport */
    static int32_t ScrollPx;        /* pixels scrolled from top              */
    static int32_t ViewportH;       /* container height in px                */

    /* Gesture */
    static int16_t PressStartY;     /* local Y where press began             */
    static int32_t PressStartScroll;/* ScrollPx snapshot at press            */
    static int16_t LastDragY;       /* tracking move events                  */
    static int32_t TotalDragPx;     /* abs cumulative for tap detection      */

    static boolean Built;
    static boolean Visible;
};

extern ScrollList& Lst;

#endif /* _SCROLLLIST_H_ */
