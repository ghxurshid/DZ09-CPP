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
 * UiKit — shared screen-building helpers and low-level drawing primitives.
 *
 * Every navigable screen needs the same skeleton: a full-screen content
 * layer on LCDIF_LAYER0 painted in the active theme's Background, and (for
 * anything below the home screen) a title bar with a tappable back chevron.
 * Centralising that here keeps the screens focused on their own content and
 * guarantees a consistent look as themes change.
 *
 * It also exposes a handful of raster helpers (bar/filled-rectangle, hair
 * lines, chevrons, centred text) so screens can draw crisp "bold line"
 * iconography from FillRectangle without each re-deriving the geometry.
 *
 * Design Patterns:
 *   Facade — one call (CreateContentLayer / AddHeader) hides the layer +
 *            window + label plumbing.
 *
 * SOLID:
 *   SRP — construction scaffolding + primitive drawing; no screen owns UI
 *         policy here.
 *   DRY — the header/back affordance exists in exactly one place.
 *---------------------------------------------------------------------------*/
#ifndef _UIKIT_H_
#define _UIKIT_H_

#include "patterns.hpp"
#include "statusbar.h"      /* STATUSBAR_HEIGHT */

class UiKit
{
public:
    /* Geometry (screen is square 240x240; the status bar overlays the top
     * STATUSBAR_HEIGHT pixels on LCDIF_LAYER1). */
    static const int16_t ScreenW   = static_cast<int16_t>(LCD_XRESOLUTION);
    static const int16_t ScreenH   = static_cast<int16_t>(LCD_YRESOLUTION);
    static const int16_t StatusH   = STATUSBAR_HEIGHT;
    static const int16_t HeaderH   = 34;

    /* A full-screen root window on the Navigator's shared content layer,
     * filled with the active theme Background. Every screen builds its
     * content as children of this root and destroys just this subtree on
     * teardown (the shared layer persists). Created hidden — the screen's
     * Show() makes it visible. Returns nullptr on alloc failure. */
    static pGUIOBJECT CreateScreenRoot();

    /* Add a title bar (Surface strip + back chevron + centred title) as a
     * child of a screen root. Tapping it pops the navigator. Title must
     * outlive the screen (string literal). */
    static pGUIOBJECT AddHeader(pGUIOBJECT Root, const char *Title);

    /* Content rectangle below the status bar + header — where lists and
     * body content live. */
    static TRECT BodyRect();

    /*--- raster helpers (layer-local == global; layers are full screen) ---*/

    /* Filled axis-aligned rectangle by edges (inclusive). */
    static void FillR(TVLINDEX Layer, int16_t l, int16_t t, int16_t r, int16_t b, TCOLOR Color);

    /* One-pixel horizontal separator across [l..r] at row y. */
    static void HairLine(TVLINDEX Layer, int16_t l, int16_t r, int16_t y, TCOLOR Color);

    /* A back "‹" chevron centred in the box, drawn from two bars. */
    static void ChevronLeft(TVLINDEX Layer, int16_t cx, int16_t cy, int16_t size, TCOLOR Color);

    /* Centre a single line of text inside Area, clipped to Clip. */
    static void CenterText(TVLINDEX Layer, pRECT Area, pRECT Clip, const char *Str,
                           TCOLOR Fg, TCOLOR Bg);

    /* Left-aligned text inside Area (6 px inset), clipped to Clip. */
    static void LeftText(TVLINDEX Layer, pRECT Area, pRECT Clip, const char *Str,
                         TCOLOR Fg, TCOLOR Bg);

    /* Unsigned decimal → string (no libc printf). Writes a NUL-terminated
     * number into Out (needs up to 11 bytes) and returns its length. */
    static size_t Utoa(uint32_t Value, char *Out);

private:
    /* Header paint/click handlers (single active header at a time). */
    static void OnHeaderPaint(pGUIOBJECT Obj, pRECT Clip);
    static void OnHeaderClick(pGUIOBJECT Obj, pPOINT Pt);

    static const char *HeaderTitle;
};

#endif /* _UIKIT_H_ */
