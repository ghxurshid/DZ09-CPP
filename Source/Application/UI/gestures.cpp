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
 * Gestures — see gestures.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gestures.h"

Gestures& Gst = Gestures::GetInstance();

pGUIOBJECT      Gestures::AttachedWin     = nullptr;
pGESTUREHANDLER Gestures::Handler         = nullptr;
pTIMER          Gestures::LongPressTimer  = nullptr;

uint16_t Gestures::TapThreshPx  = 8;
uint16_t Gestures::SwipeMinPx   = 30;
uint32_t Gestures::LongPressMs  = 800;
uint32_t Gestures::DoubleTapMs  = 350;

boolean  Gestures::Down         = false;
boolean  Gestures::LongFired    = false;
TPOINT   Gestures::StartPt      = { 0, 0 };
TPOINT   Gestures::CurrentPt    = { 0, 0 };
uint32_t Gestures::LastTapTicks = 0;

void Gestures::Initialize()
{
    if (LongPressTimer == nullptr)
        LongPressTimer = Lrt.Create(LongPressMs, &Gestures::OnLongPressTimer, TF_NONE);
}

void Gestures::Attach(pGUIOBJECT Window)
{
    if (Window == nullptr) return;
    Detach();

    AttachedWin = Window;
    Guio.SetObjectHandlerOnPress  (Window, &Gestures::OnPress);
    Guio.SetObjectHandlerOnMove   (Window, &Gestures::OnMove);
    Guio.SetObjectHandlerOnRelease(Window, &Gestures::OnRelease);
}

void Gestures::Detach()
{
    if (AttachedWin != nullptr)
    {
        Guio.SetObjectHandlerOnPress  (AttachedWin, nullptr);
        Guio.SetObjectHandlerOnMove   (AttachedWin, nullptr);
        Guio.SetObjectHandlerOnRelease(AttachedWin, nullptr);
        AttachedWin = nullptr;
    }
    if (LongPressTimer != nullptr) Lrt.Stop(LongPressTimer);
    Down = LongFired = false;
}

void Gestures::SetHandler        (pGESTUREHANDLER H) { Handler = H; }
void Gestures::SetTapThresholdPx (uint16_t Px)       { TapThreshPx = Px; }
void Gestures::SetSwipeMinPx     (uint16_t Px)       { SwipeMinPx  = Px; }
void Gestures::SetLongPressMs    (uint32_t Ms)       { LongPressMs = Ms; }
void Gestures::SetDoubleTapMs    (uint32_t Ms)       { DoubleTapMs = Ms; }

void Gestures::OnPress(pGUIOBJECT /*Obj*/, pPOINT Pt)
{
    if (Pt == nullptr) return;
    Down       = true;
    LongFired  = false;
    StartPt    = *Pt;
    CurrentPt  = *Pt;

    if (LongPressTimer != nullptr)
    {
        Lrt.SetInterval(LongPressTimer, LongPressMs);
        Lrt.Start(LongPressTimer);
    }
}

void Gestures::OnMove(pGUIOBJECT /*Obj*/, pPOINT Pt)
{
    if ((Pt == nullptr) || !Down) return;
    CurrentPt = *Pt;

    const int16_t Dx = Abs16(static_cast<int16_t>(Pt->x - StartPt.x));
    const int16_t Dy = Abs16(static_cast<int16_t>(Pt->y - StartPt.y));

    /* Cancel pending long-press once the user clearly intends to swipe. */
    if (((Dx > TapThreshPx) || (Dy > TapThreshPx)) && (LongPressTimer != nullptr))
        Lrt.Stop(LongPressTimer);
}

void Gestures::OnRelease(pGUIOBJECT /*Obj*/, pPOINT Pt)
{
    if (!Down) return;
    Down = false;

    if (LongPressTimer != nullptr) Lrt.Stop(LongPressTimer);
    if (LongFired) return;   /* long-press already fired — release is no-op */

    const int16_t Dx = static_cast<int16_t>(((Pt != nullptr) ? Pt->x : CurrentPt.x) - StartPt.x);
    const int16_t Dy = static_cast<int16_t>(((Pt != nullptr) ? Pt->y : CurrentPt.y) - StartPt.y);
    const int16_t ADx = Abs16(Dx);
    const int16_t ADy = Abs16(Dy);

    /* Swipe? */
    if ((ADx >= SwipeMinPx) || (ADy >= SwipeMinPx))
    {
        if (ADx >= ADy)
            Fire((Dx > 0) ? GST_SWIPE_RIGHT : GST_SWIPE_LEFT);
        else
            Fire((Dy > 0) ? GST_SWIPE_DOWN  : GST_SWIPE_UP);
        return;
    }

    /* Tap — check for double-tap. */
    const uint32_t Now = Usc.GetCurrentTicks() / 1000u;   /* µs → ms */
    if ((LastTapTicks != 0) && ((Now - LastTapTicks) <= DoubleTapMs))
    {
        Fire(GST_DOUBLE_TAP);
        LastTapTicks = 0;
    }
    else
    {
        Fire(GST_TAP);
        LastTapTicks = Now;
    }
}

void Gestures::OnLongPressTimer(pTIMER /*Timer*/)
{
    if (!Down) return;
    Lrt.Stop(LongPressTimer);
    LongFired = true;
    Fire(GST_LONG_PRESS);
}

void Gestures::Fire(TGESTURE g)
{
    if (Handler != nullptr) Handler(g);
}

int16_t Gestures::Abs16(int16_t v)
{
    return (v < 0) ? static_cast<int16_t>(-v) : v;
}
