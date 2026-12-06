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
 * Modal — blocking confirm/alert dialog.
 *
 * Purpose:
 *   Pops a centred window that captures all touches until the user
 *   dismisses it. Two flavours:
 *     - Info / Alert: a single OK button (or tap-anywhere-on-dialog
 *       to dismiss).
 *     - Confirm: Yes + No buttons; result delivered via callback.
 *
 *   Lives on LCDIF_LAYER2, which sits above the application content
 *   (Layer 0) and the status bar (Layer 1) but below toast notifications
 *   (Layer 3).
 *
 * Public API:
 *   Initialize()                              one-shot timer/pool setup.
 *   ShowAlert  (Title, Body)                  single dismiss.
 *   ShowAlertCb(Title, Body, Cb)              dismiss → Cb(true).
 *   ShowConfirm(Title, Body, Cb)              Yes → Cb(true) / No → Cb(false).
 *   Hide()                                    force-close (no callback).
 *   IsVisible()                               state probe.
 *
 *   pMODALCALLBACK signature:  void (*Cb)(boolean Confirmed)
 *
 * Threats / hazards:
 *   - Modal blocks input to the layers below by virtue of occupying the
 *     upper layer. The lower layers continue to TICK (timers fire, watch
 *     face still updates). If the caller wants the screen "frozen" they
 *     must Hide() its periodic redraw.
 *   - Only one modal can be on screen at a time. ShowAlert / ShowConfirm
 *     while a previous one is up REPLACES it without calling the prior
 *     callback. This is intentional to prevent stuck dialogs.
 *   - Title and Body pointers are copied into the dialog's caption store
 *     (Guio.SetObjectCaption handles the copy); caller buffers may go
 *     out of scope after the call.
 *   - The callback is invoked from main loop context as a result of an
 *     OnClick event. Safe to do GUI work, malloc, post events from it.
 *   - Modal owns Layer 2; collisions with other code that also tries to
 *     use Layer 2 (e.g. an alarm-overlay screen) will misrender. Reserve
 *     Layer 2 for modals.
 *
 * Design Patterns:
 *   Singleton — one modal at a time.
 *   Observer  — caller registers a callback for the result.
 *
 * SOLID:
 *   SRP — show + return a result; no business logic about WHAT to confirm.
 *   OCP — adding modal types (yes/no/cancel) is one ShowX entry + one
 *         button arrangement; existing types unchanged.
 *---------------------------------------------------------------------------*/
#ifndef _MODAL_H_
#define _MODAL_H_

#include "patterns.hpp"

typedef void (*pMODALCALLBACK)(boolean Confirmed);

class Modal : public Singleton<Modal>
{
    friend class Singleton<Modal>;
public:
    static void Initialize();

    static void ShowAlert  (const char *Title, const char *Body);
    static void ShowAlertCb(const char *Title, const char *Body, pMODALCALLBACK Cb);
    static void ShowConfirm(const char *Title, const char *Body, pMODALCALLBACK Cb);

    static void    Hide();
    static boolean IsVisible();

private:
    Modal() = default;

    static boolean EnsureBuilt();
    static void    ShowInternal(const char *Title, const char *Body,
                                boolean WithCancel, pMODALCALLBACK Cb);

    static void OnYesPressed(pGUIOBJECT Obj, pPOINT Pt);
    static void OnNoPressed (pGUIOBJECT Obj, pPOINT Pt);

    static pGUIOBJECT  Layer;
    static pGUIOBJECT  TitleLabel;
    static pGUIOBJECT  BodyLabel;
    static pGUIOBJECT  YesBtn;
    static pGUIOBJECT  NoBtn;
    static pMODALCALLBACK Callback;
    static boolean     Visible;
};

extern Modal& Mod;

#endif /* _MODAL_H_ */
