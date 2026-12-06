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
 * StatusBar — see statusbar.h for design rationale.
 *---------------------------------------------------------------------------*/
#include <cstring>           /* strcmp, strcpy                              */
#include "systemconfig.h"
#include "statusbar.h"

StatusBar& Sb = StatusBar::GetInstance();

/*--- static storage ---*/
pGUIOBJECT StatusBar::BarLayer     = nullptr;
pGUIOBJECT StatusBar::BatteryLabel = nullptr;
pGUIOBJECT StatusBar::ChargeLabel  = nullptr;
pGUIOBJECT StatusBar::TimeLabel    = nullptr;
pTIMER     StatusBar::TickTimer    = nullptr;
char       StatusBar::BatteryBuf  [8] = "---%";
char       StatusBar::ChargeBuf   [4] = "";
char       StatusBar::TimeBuf     [8] = "--:--";
char       StatusBar::BatteryPrev [8] = "";
char       StatusBar::ChargePrev  [4] = "";
char       StatusBar::TimePrev    [8] = "";
boolean    StatusBar::Built   = false;
boolean    StatusBar::Visible = false;

namespace
{
    constexpr int16_t BAR_W = static_cast<int16_t>(LCD_XRESOLUTION);
    constexpr int16_t BAR_H = STATUSBAR_HEIGHT;

    /* Layer position (full width across the top of the screen). */
    const TRECT LAYER_RECT = {{ {0, 0}, {static_cast<int16_t>(BAR_W - 1),
                                         static_cast<int16_t>(BAR_H - 1)} }};

    /* Label rectangles in layer-local coordinates. */
    const TRECT BAT_RECT  = {{ {2,  1}, {70,  static_cast<int16_t>(BAR_H - 2)} }};
    const TRECT CHRG_RECT = {{ {90, 1}, {150, static_cast<int16_t>(BAR_H - 2)} }};
    const TRECT TIME_RECT = {{ {170,1}, {static_cast<int16_t>(BAR_W - 3),
                                         static_cast<int16_t>(BAR_H - 2)} }};

    constexpr uint32_t TICK_INTERVAL_MS = 1000;
    constexpr TCOLOR BG_COLOR = clBlack;
    constexpr TCOLOR FG_COLOR = clSilver;
    constexpr TCOLOR FG_CHRG  = clMidGreen;
}

/*============================================================================
 * Lifecycle
 *============================================================================*/

boolean StatusBar::Initialize()
{
    if (Built) return true;

    DebugPrint("StatusBar: building UI tree...\r\n");

    BarLayer = Guiw.CreateLayer(LCDIF_LAYER1, LAYER_RECT,
                                CF_RGB565, 0xFF, BG_COLOR);
    if (BarLayer == nullptr)
    {
        DebugPrint("StatusBar: layer alloc failed\r\n");
        return false;
    }

    const TTEXTCOLOR TxtColor  = TextColor(FG_COLOR, BG_COLOR);
    const TTEXTCOLOR ChrgColor = TextColor(FG_CHRG,  BG_COLOR);
    const TTXTALIGN  AlignLC   = static_cast<TTXTALIGN>(AH_LEFT   | AV_CENTER);
    const TTXTALIGN  AlignCC   = static_cast<TTXTALIGN>(AH_CENTER | AV_CENTER);
    const TTXTALIGN  AlignRC   = static_cast<TTXTALIGN>(AH_RIGHT  | AV_CENTER);

    BatteryLabel = Guil.CreateLabel(BarLayer, BAT_RECT,
                                    Text(DEFAULTFONT, BatteryBuf, AlignLC, TxtColor),
                                    FG_COLOR,
                                    static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    ChargeLabel  = Guil.CreateLabel(BarLayer, CHRG_RECT,
                                    Text(DEFAULTFONT, ChargeBuf, AlignCC, ChrgColor),
                                    FG_CHRG,
                                    static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    TimeLabel    = Guil.CreateLabel(BarLayer, TIME_RECT,
                                    Text(DEFAULTFONT, TimeBuf, AlignRC, TxtColor),
                                    FG_COLOR,
                                    static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    if ((BatteryLabel == nullptr) || (ChargeLabel == nullptr) || (TimeLabel == nullptr))
    {
        DebugPrint("StatusBar: label alloc failed\r\n");
        Destroy();
        return false;
    }

    TickTimer = Lrt.Create(TICK_INTERVAL_MS, &StatusBar::OnTick,
                           static_cast<TMRFLAGS>(TF_AUTOREPEAT));
    if (TickTimer == nullptr)
    {
        DebugPrint("StatusBar: timer alloc failed\r\n");
        Destroy();
        return false;
    }

    Built = true;
    return true;
}

void StatusBar::Show()
{
    if (!Built || Visible) return;

    Guio.SetObjectVisibility(BarLayer, true);
    Redraw();
    Lrt.Start(TickTimer);
    Visible = true;
}

void StatusBar::Hide()
{
    if (!Built || !Visible) return;

    Lrt.Stop(TickTimer);
    Guio.SetObjectVisibility(BarLayer, false);
    Visible = false;
}

void StatusBar::Destroy()
{
    if (TickTimer != nullptr) { Lrt.Destroy(TickTimer); TickTimer = nullptr; }
    if (BarLayer  != nullptr) Guio.DestroyObject(BarLayer);

    BarLayer = BatteryLabel = ChargeLabel = TimeLabel = nullptr;
    Built = Visible = false;
}

/*============================================================================
 * Refresh
 *============================================================================*/

void StatusBar::OnTick(pTIMER /*Timer*/)
{
    Redraw();
}

void StatusBar::Redraw()
{
    if (!Built) return;

    /* Battery percent */
    FormatPercent(Pmu.GetBatteryChargeLevel(), BatteryBuf);
    if (strcmp(BatteryBuf, BatteryPrev) != 0)
    {
        strcpy(BatteryPrev, BatteryBuf);
        Guio.SetObjectCaption(BatteryLabel, BatteryBuf);
    }

    /* Charging indicator */
    const char *Want = Pmu.IsChargerConnected() ? "CHG" : "";
    if (strcmp(Want, ChargePrev) != 0)
    {
        strcpy(ChargeBuf,  Want);
        strcpy(ChargePrev, Want);
        Guio.SetObjectCaption(ChargeLabel, ChargeBuf);
    }

    /* Time HH:MM */
    const TDATETIME Dt = Rtc.GetDateTime();
    FormatTimeHM(Dt, TimeBuf);
    if (strcmp(TimeBuf, TimePrev) != 0)
    {
        strcpy(TimePrev, TimeBuf);
        Guio.SetObjectCaption(TimeLabel, TimeBuf);
    }
}

/*============================================================================
 * Formatters
 *============================================================================*/

void StatusBar::TwoDigits(uint8_t Value, char *Out)
{
    Out[0] = static_cast<char>('0' + ((Value / 10u) % 10u));
    Out[1] = static_cast<char>('0' + (Value % 10u));
}

void StatusBar::FormatPercent(uint16_t Percent, char *Buf)
{
    if (Percent > 100u) Percent = 100u;
    if (Percent >= 100u)
    {
        Buf[0] = '1'; Buf[1] = '0'; Buf[2] = '0'; Buf[3] = '%'; Buf[4] = '\0';
    }
    else if (Percent >= 10u)
    {
        Buf[0] = static_cast<char>('0' + Percent / 10u);
        Buf[1] = static_cast<char>('0' + Percent % 10u);
        Buf[2] = '%'; Buf[3] = '\0';
    }
    else
    {
        Buf[0] = static_cast<char>('0' + Percent);
        Buf[1] = '%'; Buf[2] = '\0';
    }
}

void StatusBar::FormatTimeHM(const TDATETIME &Dt, char *Buf)
{
    TwoDigits(Dt.Time.Hour, Buf + 0);
    Buf[2] = ':';
    TwoDigits(Dt.Time.Min,  Buf + 3);
    Buf[5] = '\0';
}
