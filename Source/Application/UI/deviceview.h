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
 * DeviceView — the control screen of one device, laid out per type:
 *
 *   Car      Lock (tap) · Unlock / Trunk / Start (hold) · Find · Panic (hold)
 *   TV       D-pad + OK (also a swipe touchpad) · volume / channel rockers ·
 *            Back · Home · Mute · Power — the minimal set every TV needs
 *   Climate  temperature dial with detent haptics · power · fan · mode
 *   Lights   brightness ring + slider · power · Max · tone
 *   Gate     live door-position ring · hold to open/close · Stop
 *   Speaker  offline empty state with Link → transport controls
 *
 * Header: back · name · signal dot (green / amber weak / red offline) ·
 * pin star. Every action gives haptic feedback; risky ones need a hold and
 * teach it ("Hold it") when tapped. Failures shake the panel, roll the
 * control back and explain the cause with a fix (RemoteUi::ShowFailure).
 *
 * Design Patterns: Singleton, Observer (hub listener), Strategy (per-type
 * builders). SOLID: SRP — controls for one device; state lives in the hub.
 *---------------------------------------------------------------------------*/
#ifndef _DEVICEVIEW_H_
#define _DEVICEVIEW_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"
#include "remoteui.h"

class DeviceView : public Singleton<DeviceView>, public ScreenBase<DeviceView>
{
    friend class Singleton<DeviceView>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

    /* Push the control screen of Dev (circle-reveals from the last tap). */
    static void Open(int32_t Dev, uint32_t Transition = QT_CIRCLE_REVEAL);

private:
    DeviceView() = default;

    static void BuildCar    (QItem &B);
    static void BuildTv     (QItem &B);
    static void BuildClimate(QItem &B);
    static void BuildLight  (QItem &B);
    static void BuildGate   (QItem &B);
    static void BuildSpeaker(QItem &B);
    static void ClearRefs();
    static void Refresh();

    static void OnHub     (uint32_t Event, int32_t Dev, uint32_t Cmd, int32_t Arg);
    static void OnAction  (QItem &Sender);
    static void OnTooShort(QItem &Sender);
    static void OnDPad    (QItem &Sender);
    static void OnDial    (QItem &Sender);
    static void OnPower   (QItem &Sender);
    static void OnFan     (QItem &Sender);
    static void OnTabs    (QItem &Sender);
    static void OnSlider  (QItem &Sender);
    static void OnPin     (QItem &Sender);
    static void Toast     (const char *Text, uint32_t Icon);

    static int32_t     CurDev;
    static pGUIOBJECT  Root;
    static QScene     *Scene;
    static QContainer *Body;
    static QRectangle *Dot;
    /* per-type widgets (nullptr when not on this layout) */
    static QLabel        *StateLbl, *VolLbl, *ChLbl;
    static QHoldButton   *HoldMain, *HoldEngine;
    static QButton       *MuteBtn, *PowerBtn, *PlayBtn, *LinkBtn;
    static QDial         *Dial;
    static QSwitch       *PowerSw;
    static QSpinBox      *Fan;
    static QTabBar       *Tabs;
    static QProgressRing *Ring;
    static QSlider       *Slider;
    static QBusyIndicator *Busy;
    static QAnimId        GateAnim;
    static boolean        OnlineLayout;
    static boolean        Built;
    static boolean        Visible;
};

extern DeviceView& Dvw;
extern const TUISCREEN DeviceViewScreen;

#endif /* _DEVICEVIEW_H_ */
