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
 * WatchFace — see watchface.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "watchface.h"
#include "uikit.h"
#include "../settings.h"

WatchFace& Wf = WatchFace::GetInstance();

/*--- static storage ---*/
pGUIOBJECT WatchFace::FaceRoot  = nullptr;
pGUIOBJECT WatchFace::TimeLabel = nullptr;
pGUIOBJECT WatchFace::SecLabel  = nullptr;
pGUIOBJECT WatchFace::DateLabel = nullptr;
pTIMER     WatchFace::TickTimer = nullptr;
char       WatchFace::TimeBuf[12] = "--:--:--";
char       WatchFace::SecBuf[8]   = ":--";
char       WatchFace::DateBuf[20] = "----/--/--";
TWFSTYLE   WatchFace::Style       = WFS_DEFAULT;
boolean    WatchFace::Built       = false;
boolean    WatchFace::Visible     = false;

/*--- layout constants (single source of truth for label rectangles) ---*/
namespace
{
    constexpr int16_t SCREEN_W = static_cast<int16_t>(LCD_XRESOLUTION);
    constexpr int16_t SCREEN_H = static_cast<int16_t>(LCD_YRESOLUTION);
    constexpr int16_t MAX_X    = SCREEN_W - 1;
    constexpr int16_t MAX_Y    = SCREEN_H - 1;

    const TRECT TIME_RECT = {{ {0,  85}, {MAX_X, 115} }};
    const TRECT SEC_RECT  = {{ {0, 120}, {MAX_X, 140} }};
    const TRECT DATE_RECT = {{ {0, 155}, {MAX_X, 180} }};

    constexpr uint32_t TICK_INTERVAL_MS = 1000;
}

/*============================================================================
 * ScreenBase lifecycle
 *============================================================================*/

boolean WatchFace::Initialize()
{
    if (Built) return true;

    /* Pick up the persisted style before building labels so the first
     * paint matches what the user previously chose. */
    Style = Cfg.GetWatchFaceStyle();

    DebugPrint("WatchFace: building UI tree...\r\n");

    FaceRoot = UiKit::CreateScreenRoot();
    if (FaceRoot == nullptr)
    {
        DebugPrint("WatchFace: root alloc failed\r\n");
        return false;
    }

    const TPALETTE  &P         = Thm.Palette();
    const TCOLOR     BG_COLOR  = P.Background;
    const TTEXTCOLOR TimeColor = TextColor(P.TextPrimary,   BG_COLOR);
    const TTEXTCOLOR DateColor = TextColor(P.TextSecondary, BG_COLOR);
    const TTXTALIGN  AlignCC   = static_cast<TTXTALIGN>(AH_CENTER | AV_CENTER);

    TimeLabel = Guil.CreateLabel(FaceRoot, TIME_RECT,
                                 Text(DEFAULTFONT, TimeBuf, AlignCC, TimeColor),
                                 P.TextPrimary,
                                 static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    SecLabel  = Guil.CreateLabel(FaceRoot, SEC_RECT,
                                 Text(DEFAULTFONT, SecBuf, AlignCC, TimeColor),
                                 P.TextPrimary,
                                 static_cast<TGOFLAGS>(GF_ENABLED));   /* hidden by default */

    DateLabel = Guil.CreateLabel(FaceRoot, DATE_RECT,
                                 Text(DEFAULTFONT, DateBuf, AlignCC, DateColor),
                                 P.TextSecondary,
                                 static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));

    if ((TimeLabel == nullptr) || (SecLabel == nullptr) || (DateLabel == nullptr))
    {
        DebugPrint("WatchFace: label alloc failed\r\n");
        Destroy();
        return false;
    }

    TickTimer = Lrt.Create(TICK_INTERVAL_MS, &WatchFace::OnTick,
                           static_cast<TMRFLAGS>(TF_AUTOREPEAT));
    if (TickTimer == nullptr)
    {
        DebugPrint("WatchFace: timer alloc failed\r\n");
        Destroy();
        return false;
    }

    ApplyStyleVisibility();
    Built = true;
    return true;
}

void WatchFace::Show()
{
    if (!Built || Visible) return;

    Guiw.MoveWindowTreeToTop(FaceRoot);
    Guio.SetObjectVisibility(FaceRoot, true);
    Redraw();                         /* paint immediately, don't wait 1 s */
    Lrt.Start(TickTimer);
    Visible = true;
}

void WatchFace::Hide()
{
    if (!Built || !Visible) return;

    Lrt.Stop(TickTimer);
    Guio.SetObjectVisibility(FaceRoot, false);
    Visible = false;
}

void WatchFace::Destroy()
{
    if (TickTimer != nullptr) { Lrt.Destroy(TickTimer); TickTimer = nullptr; }

    /* DestroyObject on the root window cascades to all child labels via the
     * ET_GODESTROY → Gui.OnDestroyHandler → Gui_DestroyChildTree path. The
     * Navigator's shared layer is left intact. */
    if (FaceRoot != nullptr) Guio.DestroyObject(FaceRoot);

    FaceRoot = TimeLabel = SecLabel = DateLabel = nullptr;
    Built = Visible = false;
}

/*============================================================================
 * Style (Strategy)
 *============================================================================*/

void WatchFace::SetStyle(TWFSTYLE NewStyle)
{
    if (NewStyle >= WFS_NUMSTYLES || NewStyle == Style) return;

    Style = NewStyle;
    if (Built)
    {
        ApplyStyleVisibility();
        Redraw();
    }
}

TWFSTYLE WatchFace::GetStyle() const
{
    return Style;
}

void WatchFace::ApplyStyleVisibility()
{
    if (SecLabel == nullptr) return;

    const boolean SecVisible = (Style == WFS_HMS_BIG);
    Guio.SetObjectVisibility(SecLabel, SecVisible);
}

/*============================================================================
 * Tick + Redraw
 *============================================================================*/

void WatchFace::OnTick(pTIMER /*Timer*/)
{
    Redraw();
}

void WatchFace::Redraw()
{
    if (!Built) return;

    const TDATETIME Dt = Rtc.GetDateTime();

    switch (Style)
    {
    case WFS_DIGITAL_FULL:
        FormatHMS(Dt, TimeBuf);
        FormatDateNumeric(Dt, DateBuf);
        Guio.SetObjectCaption(TimeLabel, TimeBuf);
        Guio.SetObjectCaption(DateLabel, DateBuf);
        break;

    case WFS_DIGITAL_COMPACT:
        FormatHM(Dt, TimeBuf);
        FormatDateNamed(Dt, DateBuf);
        Guio.SetObjectCaption(TimeLabel, TimeBuf);
        Guio.SetObjectCaption(DateLabel, DateBuf);
        break;

    case WFS_HMS_BIG:
        FormatHM(Dt, TimeBuf);
        FormatSecOnly(Dt, SecBuf);
        FormatDateNumeric(Dt, DateBuf);
        Guio.SetObjectCaption(TimeLabel, TimeBuf);
        Guio.SetObjectCaption(SecLabel,  SecBuf);
        Guio.SetObjectCaption(DateLabel, DateBuf);
        break;

    default:
        break;
    }
}

/*============================================================================
 * Formatters — pure, no allocation, no I/O
 *============================================================================*/

void WatchFace::TwoDigits(uint8_t Value, char *Out)
{
    Out[0] = static_cast<char>('0' + ((Value / 10u) % 10u));
    Out[1] = static_cast<char>('0' + (Value % 10u));
}

uint8_t WatchFace::DisplayHour(uint8_t Hour24)
{
    if (Cfg.GetUse24h()) return Hour24;
    const uint8_t H = static_cast<uint8_t>(Hour24 % 12u);
    return (H == 0u) ? 12u : H;
}

void WatchFace::FormatHMS(const TDATETIME &Dt, char *Buf)
{
    TwoDigits(DisplayHour(Dt.Time.Hour), Buf + 0);
    Buf[2] = ':';
    TwoDigits(Dt.Time.Min,  Buf + 3);
    Buf[5] = ':';
    TwoDigits(Dt.Time.Sec,  Buf + 6);
    Buf[8] = '\0';
}

void WatchFace::FormatHM(const TDATETIME &Dt, char *Buf)
{
    TwoDigits(DisplayHour(Dt.Time.Hour), Buf + 0);
    Buf[2] = ':';
    TwoDigits(Dt.Time.Min,  Buf + 3);
    Buf[5] = '\0';
}

void WatchFace::FormatSecOnly(const TDATETIME &Dt, char *Buf)
{
    Buf[0] = ':';
    TwoDigits(Dt.Time.Sec, Buf + 1);
    Buf[3] = '\0';
}

void WatchFace::FormatDateNumeric(const TDATETIME &Dt, char *Buf)
{
    TwoDigits(Dt.Date.Day,   Buf + 0);
    Buf[2] = '/';
    TwoDigits(Dt.Date.Month, Buf + 3);
    Buf[5] = '/';
    const uint16_t Y = Dt.Date.Year;
    Buf[6] = static_cast<char>('0' + ((Y / 1000u) % 10u));
    Buf[7] = static_cast<char>('0' + ((Y / 100u)  % 10u));
    Buf[8] = static_cast<char>('0' + ((Y / 10u)   % 10u));
    Buf[9] = static_cast<char>('0' + (Y % 10u));
    Buf[10] = '\0';
}

void WatchFace::FormatDateNamed(const TDATETIME &Dt, char *Buf)
{
    /* "Sat 23 May" — fixed width 10 chars + NUL */
    const char *Dow = DayShortName(Dt.Date.DoW);
    const char *Mon = MonthShortName(Dt.Date.Month);

    Buf[0] = Dow[0];
    Buf[1] = Dow[1];
    Buf[2] = Dow[2];
    Buf[3] = ' ';
    TwoDigits(Dt.Date.Day, Buf + 4);
    Buf[6] = ' ';
    Buf[7] = Mon[0];
    Buf[8] = Mon[1];
    Buf[9] = Mon[2];
    Buf[10] = '\0';
}

const char *WatchFace::DayShortName(uint8_t DoW)
{
    static const char *const Names[7] =
    { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    return (DoW < 7u) ? Names[DoW] : "---";
}

const char *WatchFace::MonthShortName(uint8_t Month)
{
    static const char *const Names[12] =
    { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    return ((Month >= 1u) && (Month <= 12u)) ? Names[Month - 1u] : "---";
}

/*============================================================================
 * Screen descriptor (Navigator adapter)
 *============================================================================*/

namespace
{
    boolean ScrInit()    { return Wf.Initialize(); }
    void    ScrShow()    { Wf.Show(); }
    void    ScrHide()    { Wf.Hide(); }
    void    ScrDestroy() { Wf.Destroy(); }
}

const TUISCREEN WatchFaceScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "WatchFace" };
