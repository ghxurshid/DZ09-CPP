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
 * Toast — see toast.h for design rationale.
 *---------------------------------------------------------------------------*/
#include <cstring>
#include "systemconfig.h"
#include "toast.h"

Toast& Tst = Toast::GetInstance();

pGUIOBJECT Toast::Layer        = nullptr;
pGUIOBJECT Toast::MsgLabel     = nullptr;
pTIMER     Toast::DismissTimer = nullptr;
char       Toast::TextBuf[TOAST_MAX_TEXT_LEN] = "";
boolean    Toast::Visible      = false;

namespace
{
    constexpr int16_t SCREEN_W  = static_cast<int16_t>(LCD_XRESOLUTION);
    constexpr int16_t SCREEN_H  = static_cast<int16_t>(LCD_YRESOLUTION);
    constexpr int16_t BAR_H     = TOAST_HEIGHT_PX;
    constexpr int16_t BAR_T     = static_cast<int16_t>((SCREEN_H - BAR_H) / 2);
    constexpr int16_t BAR_B     = static_cast<int16_t>(BAR_T + BAR_H - 1);

    const TRECT LAYER_RECT = {{ {0, BAR_T}, {static_cast<int16_t>(SCREEN_W - 1), BAR_B} }};
    const TRECT LABEL_RECT = {{ {4, 2},     {static_cast<int16_t>(SCREEN_W - 5),
                                              static_cast<int16_t>(BAR_H - 3)} }};

    constexpr TCOLOR BG_COLOR = clDarkGray;
    constexpr TCOLOR FG_COLOR = clWhite;
}

void Toast::Initialize()
{
    if (DismissTimer == nullptr)
        DismissTimer = Lrt.Create(TOAST_DEFAULT_MS, &Toast::OnTimer, TF_NONE);
}

boolean Toast::EnsureBuilt()
{
    if (Layer != nullptr) return true;

    Layer = Guiw.CreateLayer(LCDIF_LAYER3, LAYER_RECT, CF_RGB565, 0xFF, BG_COLOR);
    if (Layer == nullptr) return false;

    MsgLabel = Guil.CreateLabel(Layer, LABEL_RECT,
                                Text(DEFAULTFONT, TextBuf,
                                     static_cast<TTXTALIGN>(AH_CENTER | AV_CENTER),
                                     TextColor(FG_COLOR, BG_COLOR)),
                                FG_COLOR,
                                static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));
    if (MsgLabel == nullptr)
    {
        Destroy();
        return false;
    }

    Guio.SetObjectVisibility(Layer, false);
    return true;
}

void Toast::Show(const char *Text, uint32_t DurationMs)
{
    if ((Text == nullptr) || (*Text == '\0')) { Hide(); return; }
    if (!EnsureBuilt())                       { return; }

    if (DismissTimer == nullptr)
    {
        DismissTimer = Lrt.Create(TOAST_DEFAULT_MS, &Toast::OnTimer, TF_NONE);
        if (DismissTimer == nullptr) return;
    }

    /* Copy text into our buffer so caller doesn't need to keep theirs. */
    size_t i = 0;
    while ((i < (TOAST_MAX_TEXT_LEN - 1u)) && (Text[i] != '\0'))
    {
        TextBuf[i] = Text[i];
        ++i;
    }
    TextBuf[i] = '\0';

    Guio.SetObjectCaption(MsgLabel, TextBuf);
    Guio.SetObjectVisibility(Layer, true);
    Visible = true;

    Lrt.Stop(DismissTimer);
    Lrt.SetInterval(DismissTimer, (DurationMs == 0) ? TOAST_DEFAULT_MS : DurationMs);
    Lrt.Start(DismissTimer);
}

void Toast::Hide()
{
    if (!Visible) return;
    if (DismissTimer != nullptr) Lrt.Stop(DismissTimer);
    if (Layer        != nullptr) Guio.SetObjectVisibility(Layer, false);
    Visible = false;
}

boolean Toast::IsVisible()
{
    return Visible;
}

void Toast::OnTimer(pTIMER /*Timer*/)
{
    Hide();
}

void Toast::Destroy()
{
    if (Layer != nullptr) { Guio.DestroyObject(Layer); Layer = nullptr; MsgLabel = nullptr; }
    Visible = false;
}
