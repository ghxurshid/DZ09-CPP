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
 * WatchFace — home screen showing current time and date.
 *
 * Design Patterns:
 *   Singleton       — one home screen instance, following project convention.
 *   Template Method — implements the [[iscreen]] (ScreenBase) CRTP contract
 *                     (Initialize/Show/Hide/Destroy lifecycle).
 *   Strategy        — the visual layout is selected by TWFSTYLE; each style
 *                     is a private static formatter + label arrangement.
 *                     Adding a new style is one enum entry + one switch
 *                     arm (OCP).
 *
 * SOLID:
 *   SRP — owns the watch-face UI tree, its 1 Hz tick timer, and time/date
 *         formatting. No business logic beyond that.
 *   LSP — satisfies the ScreenBase<WatchFace> contract (enforced at compile
 *         time via CRTP — missing method = compile error).
 *---------------------------------------------------------------------------*/
#ifndef _WATCHFACE_H_
#define _WATCHFACE_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

typedef enum tag_WFSTYLE
{
    WFS_DIGITAL_FULL    = 0,    /* HH:MM:SS  /  DD/MM/YYYY                    */
    WFS_DIGITAL_COMPACT = 1,    /* HH:MM     /  Sat 23 May                    */
    WFS_HMS_BIG         = 2,    /* HH:MM big + :SS small  /  DD/MM/YYYY       */

    WFS_NUMSTYLES
} TWFSTYLE;

#define WFS_DEFAULT     WFS_DIGITAL_FULL

class WatchFace : public Singleton<WatchFace>, public ScreenBase<WatchFace>
{
    friend class Singleton<WatchFace>;
public:
    /* ScreenBase contract (resolved statically — no virtuals). */
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

    /* Style selection — to be driven by Settings layer once available. */
    void     SetStyle(TWFSTYLE Style);
    TWFSTYLE GetStyle() const;

private:
    WatchFace() = default;

    /* Timer callback (free-callable signature required by Lrt.Create). */
    static void OnTick(pTIMER Timer);

    /* Pull RTC, re-format strings, repaint visible labels. */
    static void Redraw();

    /* Apply current style: show the labels this style uses, hide others. */
    static void ApplyStyleVisibility();

    /* Formatters — pure functions, no side effects, no allocation. */
    static void        FormatHMS         (const TDATETIME &Dt, char *Buf);
    static void        FormatHM          (const TDATETIME &Dt, char *Buf);
    static void        FormatSecOnly     (const TDATETIME &Dt, char *Buf);
    static void        FormatDateNumeric (const TDATETIME &Dt, char *Buf);
    static void        FormatDateNamed   (const TDATETIME &Dt, char *Buf);
    static void        TwoDigits         (uint8_t Value, char *Out);
    static uint8_t     DisplayHour       (uint8_t Hour24);   /* honours 24h setting */
    static const char *DayShortName      (uint8_t DoW);
    static const char *MonthShortName    (uint8_t Month);

    /* GUI tree (FaceRoot is a full-screen window on the Navigator's shared
     * content layer; the labels are its children). */
    static pGUIOBJECT FaceRoot;
    static pGUIOBJECT TimeLabel;   /* big primary line (HH:MM:SS or HH:MM)   */
    static pGUIOBJECT SecLabel;    /* HMS_BIG only — separate :SS line       */
    static pGUIOBJECT DateLabel;   /* numeric or named date                  */

    /* Tick */
    static pTIMER     TickTimer;

    /* String buffers (.bss — caption pointer reused across ticks; see
     * GuiObj::SetObjectCaption: non-stack, non-dynamic memory pointers are
     * stored verbatim, so no per-tick malloc/free occurs). */
    static char       TimeBuf[12];
    static char       SecBuf[8];
    static char       DateBuf[20];

    /* State */
    static TWFSTYLE   Style;
    static boolean    Built;
    static boolean    Visible;
};

extern WatchFace& Wf;
extern const TUISCREEN WatchFaceScreen;

#endif /* _WATCHFACE_H_ */
