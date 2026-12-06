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
 * Gestures — tap / double-tap / long-press / swipe recogniser.
 *
 * Purpose:
 *   The raw touch driver (FT6236) and the GUI dispatch only surface
 *   primitive events: OnPress / OnMove / OnRelease. Anything richer
 *   (swipe-left to go back, long-press to open context menu, double-tap
 *   to lock) needs a recogniser that aggregates those primitives over
 *   time and distance. This class is that recogniser.
 *
 * Usage model:
 *   Attach(window) installs OnPress/OnMove/OnRelease handlers on the
 *   given window. Then while the user touches that window the class
 *   buffers the gesture, classifies it on release (or on the long-press
 *   timer firing), and calls back via the registered Handler:
 *
 *     Gst.Attach(MyScreen);
 *     Gst.SetHandler(&MyScreen_OnGesture);
 *     ...
 *     void MyScreen_OnGesture(TGESTURE g) {
 *       switch (g) { case GST_SWIPE_LEFT: Nav.GoBack(); ... }
 *     }
 *
 * Public API:
 *   Initialize()                          one-shot timer setup.
 *   Attach(Window)                        install on a window. Replaces
 *                                          any previous binding.
 *   Detach()                              uninstall + clear handler.
 *   SetHandler(fn)                        callback fires on classification.
 *   SetTapThresholdPx / SetSwipeMinPx / SetLongPressMs / SetDoubleTapMs
 *                                          tune thresholds at runtime
 *                                          (defaults are sensible).
 *
 * Recognised gestures (TGESTURE):
 *   GST_TAP, GST_DOUBLE_TAP, GST_LONG_PRESS,
 *   GST_SWIPE_LEFT, GST_SWIPE_RIGHT, GST_SWIPE_UP, GST_SWIPE_DOWN
 *
 * Threats / hazards:
 *   - Only one window can have gestures attached at a time (Singleton).
 *     A second Attach() detaches the previous window silently — caller
 *     is responsible for re-attaching when navigation pops back.
 *   - Long-press fires from an LRT timer in main loop context. If the
 *     main loop is starved (heavy redraw, malloc storm) the timer fires
 *     late and long-press feels mushy.
 *   - Double-tap requires the second tap within DoubleTapMs from the
 *     first release. If the user is slow, two single-taps fire instead.
 *   - Swipe vs tap is decided by total displacement: > SwipeMinPx in any
 *     axis → swipe; else → tap. Diagonal swipes are classified by the
 *     dominant axis.
 *   - The recogniser does NOT consume the underlying OnPress/Release —
 *     if the window also has OnClick handlers they fire too. Either
 *     remove those when attaching, or design handlers to coexist.
 *   - Detach() while a gesture is mid-flight (finger still down) cancels
 *     it; the in-flight Handler call is skipped.
 *
 * Design Patterns:
 *   State Machine — Idle → Pressed → (Moving | LongPressed) → Idle.
 *   Strategy      — caller-provided Handler decides app behaviour.
 *   Singleton     — one global recogniser.
 *
 * SOLID:
 *   SRP — gesture classification only; navigation/UI policy is upstream.
 *---------------------------------------------------------------------------*/
#ifndef _GESTURES_H_
#define _GESTURES_H_

#include "patterns.hpp"

typedef enum tag_GESTURE
{
    GST_NONE = 0,
    GST_TAP,
    GST_DOUBLE_TAP,
    GST_LONG_PRESS,
    GST_SWIPE_LEFT,
    GST_SWIPE_RIGHT,
    GST_SWIPE_UP,
    GST_SWIPE_DOWN
} TGESTURE;

typedef void (*pGESTUREHANDLER)(TGESTURE Gesture);

class Gestures : public Singleton<Gestures>
{
    friend class Singleton<Gestures>;
public:
    void Initialize();

    void Attach(pGUIOBJECT Window);
    void Detach();
    void SetHandler(pGESTUREHANDLER Handler);

    /* Threshold tuning (defaults: tap=8px, swipe=30px, long=800ms, dbl=350ms) */
    void SetTapThresholdPx (uint16_t Px);
    void SetSwipeMinPx     (uint16_t Px);
    void SetLongPressMs    (uint32_t Ms);
    void SetDoubleTapMs    (uint32_t Ms);

private:
    Gestures() = default;

    static void OnPress  (pGUIOBJECT Obj, pPOINT Pt);
    static void OnMove   (pGUIOBJECT Obj, pPOINT Pt);
    static void OnRelease(pGUIOBJECT Obj, pPOINT Pt);
    static void OnLongPressTimer(pTIMER Timer);

    static void Fire(TGESTURE g);
    static int16_t Abs16(int16_t v);

    static pGUIOBJECT     AttachedWin;
    static pGESTUREHANDLER Handler;
    static pTIMER         LongPressTimer;

    /* Tunables */
    static uint16_t TapThreshPx;
    static uint16_t SwipeMinPx;
    static uint32_t LongPressMs;
    static uint32_t DoubleTapMs;

    /* Gesture state */
    static boolean  Down;
    static boolean  LongFired;
    static TPOINT   StartPt;
    static TPOINT   CurrentPt;
    static uint32_t LastTapTicks;
};

extern Gestures& Gst;

#endif /* _GESTURES_H_ */
