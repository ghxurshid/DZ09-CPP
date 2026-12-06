/*
* This file is part of the DZ09 project.
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
* General Public License for more details.
*/
/*---------------------------------------------------------------------------
 * Quick — a QtQuick-style UI toolkit for the DZ09 (one include).
 *
 *   #include "quick.h"
 *
 * 1. A screen hosts a scene (inside its normal root window):
 *
 *      Root  = UiKit::CreateScreenRoot();
 *      Scene = QScene::Create(Root, QMakeRect(0, 0, 240, 240), QStyle::Get().Background);
 *      QItem &page = Scene->Root();
 *      ...
 *      Destroy(): Scene->Destroy(); Guio.DestroyObject(Root);
 *
 * 2. Build with fluent factories (QtQuick property syntax → method chain):
 *
 *      QRectangle::Card(page).Geometry(12, 40, 216, 96)
 *          .Gradient(QHex(0x7F5AF0), QHex(0x2CB67D)).Gloss(50).Glow(QHex(0x7F5AF0), 10);
 *      QLabel::Create(page, "Hello").Font(QStyle::Get().FontTitle).CenterIn();
 *      QButton::Create(page, "Unlock").Icon(QI_UNLOCK).Geometry(20, 150, 200, 46)
 *          .OnClicked(&MyScreen::OnUnlock);
 *      QSwitch::Create(page, true).At(170, 100).OnChanged(&MyScreen::OnToggle);
 *
 *    Handlers are plain functions: static void OnToggle(QItem &s) {
 *        boolean on = static_cast<QSwitch &>(s).IsChecked(); }
 *    Use .Tag(n) / .User(ptr) to tell senders apart.
 *
 * 3. Animate (Behavior / NumberAnimation / SpringAnimation / groups):
 *
 *      QAnim::To(card, card.Y, 20);                              // 250 ms, OutCubic
 *      QAnim::To(card, card.P.Color, QHex(0xEF4565), 400);       // ColorAnimation
 *      QAnim::Spring(knob, knob.X, 180);                         // physics
 *      QAnim::Prop(icon, icon.ScaleQ8).From(200).To(256)
 *          .Duration(500).Easing(QE_OUT_ELASTIC).Start();
 *      QAnim::Sequential().Add(QAnim::Prop(a, a.X).To(100))
 *                         .Add(QAnim::Pause(200))
 *                         .Add(QAnim::Prop(a, a.Alpha).To(0)).Start();
 *      QFx::PopIn(card); QFx::Shake(pinField); QFx::Stagger(list.Content());
 *
 *    Easing: every QtQuick curve (QE_IN/OUT/INOUT/OUTIN × QUAD CUBIC QUART
 *    QUINT SINE EXPO CIRC ELASTIC BACK BOUNCE) + QE_FAST_OUT_SLOW_IN,
 *    QE_EMPHASIZED_DECELERATE / _ACCELERATE, QE_SMOOTH.
 *
 * 4. Navigate with transitions (StackView):
 *
 *      Nav.Push(&SettingsScreen);                    // default: parallax
 *      Nav.Push(&DetailScreen, QT_CIRCLE_REVEAL);    // from the tap point
 *      Nav.Pop();                                    // plays the reverse
 *      Nav.Replace(&HomeScreen, QT_FADE_THROUGH);
 *      Nav.SetDefaultTransition(QT_SLIDE_LEFT);
 *
 * 5. Popups:  QDialog::Show(*Scene, "Delete?", "This cannot be undone.",
 *                           "Delete", "Cancel", &OnAnswer);
 *             QToast::Show(*Scene, "Saved", QI_CHECK);
 *             QSheet &s = QSheet::Create(page, 120); ... s.Open();
 *
 * Hardware budget (MT6260DA/MT6261 + 240×240 serial LCD): a full-screen
 * frame takes ~40 ms to clock out, so full-screen motion runs ~20-25 fps;
 * small widgets update far faster because only dirty rects are sent.
 * Prefer animating small things, keep full-screen transitions ≤ 400 ms.
 * The SYSTEM target is -O0; the rasteriser/compositor are forced to -O2.
 *---------------------------------------------------------------------------*/
#ifndef _QUICK_H_
#define _QUICK_H_

#include "qtypes.h"
#include "qpainter.h"
#include "qitem.h"
#include "qanim.h"
#include "qcontrols.h"
#include "qviews.h"
#include "qtransition.h"

#endif /* _QUICK_H_ */
