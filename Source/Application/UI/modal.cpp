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
 * Modal — see modal.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "modal.h"

Modal& Mod = Modal::GetInstance();

pGUIOBJECT     Modal::Layer       = nullptr;
pGUIOBJECT     Modal::TitleLabel  = nullptr;
pGUIOBJECT     Modal::BodyLabel   = nullptr;
pGUIOBJECT     Modal::YesBtn      = nullptr;
pGUIOBJECT     Modal::NoBtn       = nullptr;
pMODALCALLBACK Modal::Callback    = nullptr;
boolean        Modal::Visible     = false;

namespace
{
    constexpr int16_t SCREEN_W = static_cast<int16_t>(LCD_XRESOLUTION);
    constexpr int16_t SCREEN_H = static_cast<int16_t>(LCD_YRESOLUTION);

    /* Layer occupies a centred 220×140 region. */
    constexpr int16_t W  = 220;
    constexpr int16_t H  = 140;
    constexpr int16_t L  = static_cast<int16_t>((SCREEN_W - W) / 2);
    constexpr int16_t T  = static_cast<int16_t>((SCREEN_H - H) / 2);

    const TRECT LAYER_RECT = {{ {L,             T},             {static_cast<int16_t>(L + W - 1),
                                                                  static_cast<int16_t>(T + H - 1)} }};

    /* Layer-local rectangles. */
    const TRECT TITLE_RECT = {{ {6,   6}, {static_cast<int16_t>(W - 7), 28} }};
    const TRECT BODY_RECT  = {{ {6,  34}, {static_cast<int16_t>(W - 7), 92} }};
    const TRECT YES_RECT   = {{ {15,  100}, {100, 130} }};
    const TRECT NO_RECT    = {{ {120, 100}, {205, 130} }};
    const TRECT OK_RECT    = {{ {60,  100}, {160, 130} }};

    constexpr TCOLOR BG_COLOR    = clBtnFace;
    constexpr TCOLOR FG_TITLE    = clBlack;
    constexpr TCOLOR FG_BODY     = clDarkGray;
}

void Modal::Initialize()
{
    /* No work yet — layer is lazily allocated on first Show. */
}

boolean Modal::EnsureBuilt()
{
    if (Layer != nullptr) return true;

    Layer = Guiw.CreateLayer(LCDIF_LAYER2, LAYER_RECT, CF_RGB565, 0xFF, BG_COLOR);
    if (Layer == nullptr) return false;

    const TTEXTCOLOR TitleColor = TextColor(FG_TITLE, BG_COLOR);
    const TTEXTCOLOR BodyColor  = TextColor(FG_BODY,  BG_COLOR);
    const TTXTALIGN  AlignCC    = static_cast<TTXTALIGN>(AH_CENTER | AV_CENTER);

    static char EmptyBuf[1] = "";

    TitleLabel = Guil.CreateLabel(Layer, TITLE_RECT,
                                  Text(DEFAULTFONT, EmptyBuf, AlignCC, TitleColor),
                                  FG_TITLE,
                                  static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    BodyLabel  = Guil.CreateLabel(Layer, BODY_RECT,
                                  Text(DEFAULTFONT, EmptyBuf, AlignCC, BodyColor),
                                  FG_BODY,
                                  static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    YesBtn = Guib.CreateButton(Layer, YES_RECT,
                               Text(DEFAULTFONT, const_cast<char *>("Yes"),
                                    AlignCC, TitleColor),
                               clGreen,
                               static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    NoBtn  = Guib.CreateButton(Layer, NO_RECT,
                               Text(DEFAULTFONT, const_cast<char *>("No"),
                                    AlignCC, TitleColor),
                               clRed,
                               static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    if ((TitleLabel == nullptr) || (BodyLabel == nullptr) ||
        (YesBtn == nullptr) || (NoBtn == nullptr))
    {
        if (Layer != nullptr) Guio.DestroyObject(Layer);
        Layer = TitleLabel = BodyLabel = YesBtn = NoBtn = nullptr;
        return false;
    }

    Guio.SetObjectHandlerOnClick(YesBtn, &Modal::OnYesPressed);
    Guio.SetObjectHandlerOnClick(NoBtn,  &Modal::OnNoPressed);

    Guio.SetObjectVisibility(Layer, false);
    return true;
}

void Modal::ShowInternal(const char *Title, const char *Body,
                         boolean WithCancel, pMODALCALLBACK Cb)
{
    if (!EnsureBuilt()) return;

    /* Stash callback and update captions. */
    Callback = Cb;

    if (Title != nullptr) Guio.SetObjectCaption(TitleLabel, const_cast<char *>(Title));
    if (Body  != nullptr) Guio.SetObjectCaption(BodyLabel,  const_cast<char *>(Body));

    /* Layout — confirm uses two buttons (Yes+No); alert uses Yes only,
     * positioned in the centre. Position changes go through SetObjectPosition. */
    if (WithCancel)
    {
        TRECT R = YES_RECT;
        Guio.SetObjectPosition(YesBtn, &R);
        Guio.SetObjectVisibility(NoBtn, true);
        Guio.SetObjectCaption(YesBtn, const_cast<char *>("Yes"));
    }
    else
    {
        TRECT R = OK_RECT;
        Guio.SetObjectPosition(YesBtn, &R);
        Guio.SetObjectVisibility(NoBtn, false);
        Guio.SetObjectCaption(YesBtn, const_cast<char *>("OK"));
    }

    Guio.SetObjectVisibility(Layer, true);
    Visible = true;
}

void Modal::ShowAlert(const char *Title, const char *Body)
{
    ShowInternal(Title, Body, false, nullptr);
}

void Modal::ShowAlertCb(const char *Title, const char *Body, pMODALCALLBACK Cb)
{
    ShowInternal(Title, Body, false, Cb);
}

void Modal::ShowConfirm(const char *Title, const char *Body, pMODALCALLBACK Cb)
{
    ShowInternal(Title, Body, true, Cb);
}

void Modal::Hide()
{
    if (Layer != nullptr) Guio.SetObjectVisibility(Layer, false);
    Visible  = false;
    Callback = nullptr;
}

boolean Modal::IsVisible()
{
    return Visible;
}

void Modal::OnYesPressed(pGUIOBJECT /*Obj*/, pPOINT /*Pt*/)
{
    const pMODALCALLBACK Cb = Callback;
    Hide();
    if (Cb != nullptr) Cb(true);
}

void Modal::OnNoPressed(pGUIOBJECT /*Obj*/, pPOINT /*Pt*/)
{
    const pMODALCALLBACK Cb = Callback;
    Hide();
    if (Cb != nullptr) Cb(false);
}
