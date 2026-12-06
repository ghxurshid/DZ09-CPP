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
 * RemoteUi — shared presentation for the universal-remote screens: the
 * per-device icon/colour language, the standard header, the device tile,
 * and the failure dialog.
 *
 * Failure dialog (NN/g error guidance): says WHAT happened and WHAT TO DO,
 * and offers the fix as the primary button — "Offline → Connect", "No
 * reply (weak signal) → move closer → Retry" — instead of a generic error.
 *
 * Device tile: one glance gives name, live state, on/off tint, favourite
 * star and an orbiting spinner while a command is in flight. Tap the icon
 * disc → quick toggle (Changed); tap the rest → open (Clicked); hold →
 * quick-actions sheet (Held).
 *---------------------------------------------------------------------------*/
#ifndef _REMOTEUI_H_
#define _REMOTEUI_H_

#include "quick.h"
#include "remotehub.h"

class RemoteUi
{
public:
    static uint32_t IconOf(uint32_t Type);
    static QColor   TintOf(uint32_t Type);
    static uint32_t SceneIcon(int32_t Scene);
    static QColor   SignalColor(const TRDEVICE &d);

    /* Back arrow (pops the navigator) + title. Returns the title label. */
    static QLabel  &Header(QItem &Root, const char *Title);

    /* Explain a failed command and offer the fix (Connect / Retry). One
     * dialog at a time; call ResetFailure() from the screen's Destroy. */
    static void     ShowFailure(QScene &Scene, int32_t Dev, uint32_t Cmd, int32_t Arg);
    static void     ResetFailure();

private:
    static void OnBack(QItem &Sender);
    static void OnFailAnswer(QItem &Sender);
};

class QDeviceTile : public QItemT<QDeviceTile>
{
public:
    static QDeviceTile &Create(QItem &Parent, int32_t Dev);
    void    Refresh();                              /* re-read the hub     */
    int32_t DeviceIndex() const { return DevIdx; }
    struct
    {
        TQRIPPLE Ripple = { 0, 0, 0, 0 };
        int16_t  Phase = 0;                         /* pending spinner     */
    } P;
    static const TQITEMCLASS Meta;
private:
    int8_t  DevIdx = 0;
    QAnimId Spin = 0;
    boolean HoldFired = false;
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

#endif /* _REMOTEUI_H_ */
