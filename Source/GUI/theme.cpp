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
 * Theme — see theme.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "theme.h"

Theme& Thm = Theme::GetInstance();

TTHEMEID Theme::Active = TH_DEFAULT;

/*--- Palette presets ---------------------------------------------------------
 * Ordered by TTHEMEID. Each row is a full role table; the picker shows them
 * in this order. Colours are hand-tuned for the 18-bit ILI9341 panel (they
 * are truncated to RGB565 by the layer format, so avoid subtle low-bit
 * distinctions).
 *---------------------------------------------------------------------------*/
const TPALETTE Theme::Presets[TH_NUMTHEMES] =
{
    /* TH_CARBON — graphite body, hot-red action. Reads like a sports-car
     * key fob: dark, high-contrast, one aggressive accent. */
    {
        /* Background    */ THEME_RGB(0x0C, 0x0C, 0x0E),
        /* Surface       */ THEME_RGB(0x1E, 0x1E, 0x22),
        /* SurfaceAlt    */ THEME_RGB(0x32, 0x32, 0x38),
        /* Primary       */ THEME_RGB(0xE0, 0x24, 0x24),
        /* OnPrimary     */ THEME_RGB(0xFF, 0xFF, 0xFF),
        /* Danger        */ THEME_RGB(0xE0, 0x24, 0x24),
        /* Success       */ THEME_RGB(0x24, 0xC0, 0x48),
        /* Warning       */ THEME_RGB(0xF0, 0xA0, 0x18),
        /* TextPrimary   */ THEME_RGB(0xF4, 0xF4, 0xF6),
        /* TextSecondary */ THEME_RGB(0x9A, 0x9A, 0xA2),
        /* Separator     */ THEME_RGB(0x3A, 0x3A, 0x40),
        /* Name          */ "Carbon"
    },

    /* TH_MIDNIGHT — deep navy with an aqua accent. Calmer, "premium EV". */
    {
        /* Background    */ THEME_RGB(0x08, 0x0C, 0x18),
        /* Surface       */ THEME_RGB(0x14, 0x1C, 0x30),
        /* SurfaceAlt    */ THEME_RGB(0x22, 0x30, 0x50),
        /* Primary       */ THEME_RGB(0x24, 0xA6, 0xE0),
        /* OnPrimary     */ THEME_RGB(0x04, 0x10, 0x1C),
        /* Danger        */ THEME_RGB(0xE0, 0x44, 0x44),
        /* Success       */ THEME_RGB(0x24, 0xC8, 0x88),
        /* Warning       */ THEME_RGB(0xF0, 0xB0, 0x30),
        /* TextPrimary   */ THEME_RGB(0xF0, 0xF4, 0xFC),
        /* TextSecondary */ THEME_RGB(0x8C, 0x9C, 0xB8),
        /* Separator     */ THEME_RGB(0x28, 0x38, 0x54),
        /* Name          */ "Midnight"
    },

    /* TH_DAYLIGHT — light body for bright ambient / sunlight readability. */
    {
        /* Background    */ THEME_RGB(0xEC, 0xEE, 0xF0),
        /* Surface       */ THEME_RGB(0xFF, 0xFF, 0xFF),
        /* SurfaceAlt    */ THEME_RGB(0xD6, 0xDA, 0xE0),
        /* Primary       */ THEME_RGB(0x12, 0x6C, 0xD8),
        /* OnPrimary     */ THEME_RGB(0xFF, 0xFF, 0xFF),
        /* Danger        */ THEME_RGB(0xD0, 0x20, 0x20),
        /* Success       */ THEME_RGB(0x08, 0x94, 0x38),
        /* Warning       */ THEME_RGB(0xC8, 0x82, 0x00),
        /* TextPrimary   */ THEME_RGB(0x16, 0x18, 0x1C),
        /* TextSecondary */ THEME_RGB(0x54, 0x58, 0x60),
        /* Separator     */ THEME_RGB(0xC4, 0xC8, 0xD0),
        /* Name          */ "Daylight"
    },

    /* TH_STEALTH — monochrome-green tactical HUD on pure black. */
    {
        /* Background    */ THEME_RGB(0x00, 0x00, 0x00),
        /* Surface       */ THEME_RGB(0x0A, 0x16, 0x0A),
        /* SurfaceAlt    */ THEME_RGB(0x14, 0x28, 0x14),
        /* Primary       */ THEME_RGB(0x30, 0xE0, 0x30),
        /* OnPrimary     */ THEME_RGB(0x00, 0x18, 0x00),
        /* Danger        */ THEME_RGB(0xF0, 0x80, 0x00),
        /* Success       */ THEME_RGB(0x30, 0xE0, 0x30),
        /* Warning       */ THEME_RGB(0xF0, 0xC0, 0x00),
        /* TextPrimary   */ THEME_RGB(0x50, 0xF0, 0x50),
        /* TextSecondary */ THEME_RGB(0x28, 0x90, 0x28),
        /* Separator     */ THEME_RGB(0x18, 0x40, 0x18),
        /* Name          */ "Stealth"
    }
};

void Theme::Initialize(TTHEMEID Id)
{
    Active = (Id < TH_NUMTHEMES) ? Id : TH_DEFAULT;
    DebugPrint("Theme: active = %s\r\n", Presets[Active].Name);
}

void Theme::SetActive(TTHEMEID Id)
{
    if (Id < TH_NUMTHEMES) Active = Id;
}

TTHEMEID Theme::GetActiveId() const
{
    return Active;
}

const TPALETTE &Theme::Palette() const
{
    return Presets[Active];
}

const TPALETTE &Theme::Get(TTHEMEID Id)
{
    return Presets[(Id < TH_NUMTHEMES) ? Id : TH_DEFAULT];
}

const char *Theme::NameOf(TTHEMEID Id)
{
    return Presets[(Id < TH_NUMTHEMES) ? Id : TH_DEFAULT].Name;
}
