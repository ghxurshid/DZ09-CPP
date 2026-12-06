// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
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
 * Application entry point — C++ translation.
 *
 * SOLID:
 *   SRP — orchestrates high-level subsystem startup sequence only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "appinit.h"
#include "settings.h"
#include "Drivers/vibrator.h"
#include "UI/statusbar.h"
#include "UI/navigator.h"
#include "UI/carremote.h"
#include "UI/gestures.h"
#include "UI/toast.h"
#include "UI/modal.h"
#include "Remote/remotehub.h"
#include "UI/remotehome.h"

APP& App = APP::GetInstance();

boolean APP::Initialize()
{
    do
    {
        /* Load persisted user preferences (or factory defaults on
         * first boot). Must precede UI bring-up so screens that read
         * Cfg.* see the right values at construction. */
        Cfg.Initialize();

        /* Apply appearance + font registry before any screen is built. */
        Thm.Initialize(Cfg.GetThemeId());
        Fm.Initialize();

        if (!Gui.Initialize()) break;

        /* Backlight on at the user's saved brightness. */
        BL_TurnOn(true);
        BL_SetupValue(Cfg.GetBacklightPercent());

        Usb.Initialize();
        Usb.EnableDevice();

        /* Status bar overlays the top strip on every screen (LCDIF_LAYER1),
         * independent of the navigable content on LAYER0. */
        if (Sb.Initialize()) Sb.Show();

        /* Tier 2 services — none of these draw immediately; they're
         * available for application code to invoke on demand. */
        Vib.Initialize();
        Gst.Initialize();
        Tst.Initialize();
        Mod.Initialize();
        Slp.Initialize();
        An.Initialize();

        /* Bring up the navigation stack with the vehicle remote as the home
         * screen (the device's primary identity). Failure is non-fatal —
         * the USB CDC console and status bar stay alive. */
        /* Universal remote: the device dashboard is home; the classic car
         * key stays reachable from the menu. */
        Hub.Initialize();
        Nav.Initialize(&RemoteHomeScreen);

        /* Own the power-key policy at the app level — SleepMgr deliberately
         * installs no handler of its own, so this is the only arbiter. */
        Pwk.AddOnPress(&APP::OnPowerKey);

        return true;
    }
    while (0);

    return false;
}

void APP::OnPowerKey()
{
    /* The single power-key policy for the firmware. The PMU long-press
     * hardware reboot path bypasses this handler entirely.
     *
     *   asleep        → wake the screen, and nothing else: the press that
     *                   wakes must not also act on the screen underneath.
     *   away from home→ navigate back one level (the key is the back button).
     *   at home       → sleep, so the key is never a dead no-op. */
    if      (Slp.IsLocked()) Slp.WakeUp();
    else if (!Nav.AtRoot())  Nav.Pop();
    else
    {
        /* A screen transition holds the GUI lock and restores the previous
         * state when it ends — finish it first, or it would unlock the GUI
         * after SleepMgr has locked it. */
        QTransition::Finish();
        Slp.ForceSleep();
    }
}
