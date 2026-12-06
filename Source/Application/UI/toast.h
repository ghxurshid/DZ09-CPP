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
 * Toast — transient self-dismissing message popup.
 *
 * Purpose:
 *   "Saved", "Volume +", "Cannot connect" — short user feedback that
 *   appears, lingers, and disappears without requiring interaction.
 *   Modeled on Android's toast notifications.
 *
 * Behaviour:
 *   - Owns a thin horizontal bar centred vertically on LCDIF_LAYER3
 *     (the topmost compositor layer — drawn above everything).
 *   - Show(text, ms) replaces any in-flight toast.
 *   - LRT timer auto-dismisses after `ms`. Hide() dismisses early.
 *   - The Toast layer is created lazily on first Show() and kept alive;
 *     subsequent shows just update visibility and the caption.
 *
 * Public API:
 *   Initialize()                       reserve the timer slot (optional).
 *   Show(Text, DurationMs)             display a toast for DurationMs;
 *                                       default DurationMs = 2000 if 0.
 *   Hide()                             dismiss immediately.
 *   IsVisible()                        current state.
 *
 * Threats / hazards:
 *   - The Text pointer is copied via Guio.SetObjectCaption; the caller
 *     does not need to keep the buffer alive (caption gets a malloc'd
 *     copy when the source is on stack; static-data pointers are stored
 *     verbatim — both are safe).
 *   - LCDIF_LAYER3 is the topmost layer. Anything that also tries to
 *     use Layer 3 (image preview, alarm screen) will collide. Convention:
 *     reserve Layer 3 for transient overlays; modal dialogs use Layer 2.
 *   - Re-issuing Show() while one is visible cancels the previous
 *     dismiss timer — that is intentional (latest message wins).
 *   - Cleanup of the layer on Destroy() goes through Guio.DestroyObject
 *     which posts an event; toast is not safe to Show() again until that
 *     event drains. In practice no caller destroys-then-shows-rapidly.
 *
 * Design Patterns:
 *   Singleton — only one toast on screen at a time.
 *   State Machine — Hidden ↔ Visible (no further states).
 *
 * SOLID:
 *   SRP — short-message overlay only. Persistent banners or dialogs
 *         live in Modal / future Notification class.
 *---------------------------------------------------------------------------*/
#ifndef _TOAST_H_
#define _TOAST_H_

#include "patterns.hpp"

#define TOAST_DEFAULT_MS    2000u
#define TOAST_HEIGHT_PX     34
#define TOAST_MAX_TEXT_LEN  48

class Toast : public Singleton<Toast>
{
    friend class Singleton<Toast>;
public:
    static void    Initialize();

    static void    Show(const char *Text, uint32_t DurationMs);
    static void    Hide();
    static boolean IsVisible();

private:
    Toast() = default;

    static void OnTimer(pTIMER Timer);
    static boolean EnsureBuilt();
    static void Destroy();

    static pGUIOBJECT Layer;
    static pGUIOBJECT MsgLabel;
    static pTIMER     DismissTimer;
    static char       TextBuf[TOAST_MAX_TEXT_LEN];
    static boolean    Visible;
};

extern Toast& Tst;

#endif /* _TOAST_H_ */
