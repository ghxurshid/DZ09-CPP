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
 * Theme — semantic colour palette registry.
 *
 * Callers paint by ROLE (Background, Surface, Primary, Danger, …) instead
 * of by literal colour. A single table maps each role to a concrete TCOLOR
 * per theme, so switching themes recolours the entire UI from one place.
 *
 * Colour encoding:
 *   The panel's native TCOLOR byte order is 0xAABBGGRR — verified against
 *   the clXXX table in gditypes.h (clRed = 0xFF0000FF has the red channel
 *   in the low byte, clBlue = 0xFFFF0000 has blue in byte 2). THEME_ARGB /
 *   THEME_RGB build values in that order so custom colours match.
 *
 * Applying a theme change:
 *   Colours are read by screens at build/paint time (the GUI has no notion
 *   of "recolour this existing label"). The convention is therefore:
 *     Thm.SetActive(id)  → Nav.Reload()  → the active screen and the status
 *   bar are destroyed and rebuilt, picking up the new palette. This keeps
 *   the model simple (no per-widget colour observers) at the cost of one
 *   rebuild per theme switch — which is user-driven and infrequent.
 *
 * Design Patterns:
 *   Singleton — one active palette per device.
 *   Strategy  — each theme is an interchangeable TPALETTE preset; adding a
 *               new theme is one enum value + one Presets[] row (OCP).
 *   Flyweight — presets are shared const data; screens hold references.
 *
 * SOLID:
 *   SRP — owns the colour table and which one is active. No drawing.
 *   DIP — UI code depends on role names, not on concrete colours.
 *---------------------------------------------------------------------------*/
#ifndef _THEME_H_
#define _THEME_H_

#include "gditypes.h"       /* TCOLOR                                        */
#include "patterns.hpp"

/* Compose a TCOLOR from 8-bit channels in the panel's 0xAABBGGRR order. */
#define THEME_ARGB(a, r, g, b)  static_cast<TCOLOR>((((a) & 0xFFu) << 24) | \
                                                    (((b) & 0xFFu) << 16) | \
                                                    (((g) & 0xFFu) << 8)  | \
                                                     ((r) & 0xFFu))
#define THEME_RGB(r, g, b)      THEME_ARGB(0xFFu, (r), (g), (b))

typedef enum tag_THEMEID
{
    TH_CARBON   = 0,        /* dark graphite, red accent — sporty car key    */
    TH_MIDNIGHT = 1,        /* deep blue, aqua accent                        */
    TH_DAYLIGHT = 2,        /* light background, blue accent                 */
    TH_STEALTH  = 3,        /* tactical green-on-black                        */

    TH_NUMTHEMES
} TTHEMEID;

#define TH_DEFAULT      TH_CARBON

/* Semantic colour roles. Keep this stable — screens reference the fields
 * by name; reordering is harmless, renaming ripples through every screen. */
typedef struct tag_PALETTE
{
    TCOLOR      Background;      /* screen backdrop                          */
    TCOLOR      Surface;         /* card / button face                       */
    TCOLOR      SurfaceAlt;      /* pressed / selected face                  */
    TCOLOR      Primary;         /* brand accent / primary action fill       */
    TCOLOR      OnPrimary;       /* text / icon drawn on a Primary fill      */
    TCOLOR      Danger;          /* lock / panic                             */
    TCOLOR      Success;         /* unlock / charging / confirmation         */
    TCOLOR      Warning;         /* trunk / caution                          */
    TCOLOR      TextPrimary;     /* main text                                */
    TCOLOR      TextSecondary;   /* secondary / dim text                     */
    TCOLOR      Separator;       /* hairlines, list dividers                 */
    const char *Name;            /* label for the theme picker               */
} TPALETTE, *pPALETTE;

class Theme : public Singleton<Theme>
{
    friend class Singleton<Theme>;
public:
    /* Set the active palette from a persisted id (falls back to default
     * when the id is out of range). Safe to call before any GUI exists. */
    void Initialize(TTHEMEID Id);

    /* Runtime switch — does NOT persist (caller decides when to Save). */
    void SetActive(TTHEMEID Id);

    TTHEMEID GetActiveId() const;

    /* The live palette — the one screens should paint from. */
    const TPALETTE &Palette() const;

    /* Any preset by id (for the picker's live preview swatches). */
    static const TPALETTE &Get(TTHEMEID Id);
    static const char     *NameOf(TTHEMEID Id);

private:
    Theme() = default;

    static const TPALETTE Presets[TH_NUMTHEMES];
    static TTHEMEID        Active;
};

extern Theme& Thm;

#endif /* _THEME_H_ */
