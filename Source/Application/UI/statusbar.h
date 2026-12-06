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
 * StatusBar — persistent overlay at the top of the screen.
 *
 * Lives on LCDIF_LAYER1, occupying only the top STATUSBAR_HEIGHT pixels.
 * Layers under it (e.g. WatchFace on LCDIF_LAYER0) remain visible in the
 * area below.
 *
 * Contents:
 *   - left   : battery percentage (e.g. "85%")
 *   - centre : "CHG" indicator when charging or USB connected
 *   - right  : current time "HH:MM"
 *
 * Updates: driven by a 1 Hz LRT tick; cheap because labels only repaint
 * when their caption string actually changes (GuiObj::SetObjectCaption
 * always invalidates, so we cache previous strings and skip if equal).
 *
 * Design Patterns:
 *   Singleton       — single status bar instance.
 *   Template Method — ScreenBase<StatusBar> CRTP contract.
 *
 * SOLID:
 *   SRP — owns the status-bar UI tree and its tick refresh; reads sensors
 *         (PMU, RTC) but writes no state outside itself.
 *---------------------------------------------------------------------------*/
#ifndef _STATUSBAR_H_
#define _STATUSBAR_H_

#include "patterns.hpp"
#include "iscreen.h"

#define STATUSBAR_HEIGHT    22                  /* pixels                    */

class StatusBar : public Singleton<StatusBar>, public ScreenBase<StatusBar>
{
    friend class Singleton<StatusBar>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    StatusBar() = default;

    static void OnTick(pTIMER Timer);
    static void Redraw();

    static void FormatPercent(uint16_t Percent, char *Buf);
    static void FormatTimeHM (const TDATETIME &Dt, char *Buf);
    static void TwoDigits    (uint8_t Value, char *Out);

    /* GUI tree */
    static pGUIOBJECT BarLayer;
    static pGUIOBJECT BatteryLabel;
    static pGUIOBJECT ChargeLabel;
    static pGUIOBJECT TimeLabel;

    /* Tick */
    static pTIMER     TickTimer;

    /* Caption buffers (.bss). Previous-value cache lets us skip repaint
     * when nothing changed visually (avoids GuiObj::SetObjectCaption's
     * unconditional Invalidate). */
    static char       BatteryBuf [8];
    static char       ChargeBuf  [4];
    static char       TimeBuf    [8];
    static char       BatteryPrev[8];
    static char       ChargePrev [4];
    static char       TimePrev   [8];

    static boolean    Built;
    static boolean    Visible;
};

extern StatusBar& Sb;

#endif /* _STATUSBAR_H_ */
