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
 * CarRemote — see carremote.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "carremote.h"
#include "uikit.h"
#include "mainmenu.h"
#include "vibrator.h"
#include "../settings.h"

CarRemote& Car = CarRemote::GetInstance();

/*--- static storage ---*/
pGUIOBJECT CarRemote::Root        = nullptr;
pGUIOBJECT CarRemote::Header      = nullptr;
pGUIOBJECT CarRemote::MenuBtn     = nullptr;
pGUIOBJECT CarRemote::Pill        = nullptr;
pGUIOBJECT CarRemote::Tiles[CA_COUNT] = { nullptr };
pGUIOBJECT CarRemote::PressedObj  = nullptr;
boolean    CarRemote::DoorsLocked = true;
boolean    CarRemote::EngineOn    = false;
boolean    CarRemote::Built       = false;
boolean    CarRemote::Visible     = false;

namespace
{
    struct TTILEDEF
    {
        int32_t     Action;
        int16_t     l, t, r, b;
        const char *Label;
    };

    /* 2 columns x 3 rows, below the header + status strip. */
    const TTILEDEF TILES[CA_COUNT] =
    {
        { CA_LOCK,     8,  84, 116, 129, "LOCK"   },
        { CA_UNLOCK, 123,  84, 231, 129, "UNLOCK" },
        { CA_TRUNK,    8, 135, 116, 180, "TRUNK"  },
        { CA_START,  123, 135, 231, 180, "START"  },
        { CA_FIND,     8, 186, 116, 231, "FIND"   },
        { CA_PANIC,  123, 186, 231, 231, "PANIC"  }
    };

    const TRECT HEADER_RECT = {{ {  0, 22 }, { 239, 56 } }};
    const TRECT MENU_RECT   = {{ {200, 26 }, { 234, 52 } }};
    const TRECT PILL_RECT   = {{ {  0, 60 }, { 239, 80 } }};

    /* 3-px diagonal stroke (for chevrons / triangles). */
    void Stroke(TVLINDEX Layer, int16_t ax, int16_t ay, int16_t bx, int16_t by, TCOLOR Color)
    {
        for (int16_t k = 0; k < 3; ++k)
        {
            TPOINT A = { static_cast<int16_t>(ax + k), ay };
            TPOINT B = { static_cast<int16_t>(bx + k), by };
            Gdi.DrawLine(Layer, A, B, Color);
        }
    }
}

/*============================================================================
 * Lifecycle
 *============================================================================*/

boolean CarRemote::Initialize()
{
    if (Built) return true;

    DebugPrint("CarRemote: building UI tree...\r\n");

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) { DebugPrint("CarRemote: root alloc failed\r\n"); return false; }

    const TPALETTE &P = Thm.Palette();
    const TGOFLAGS  Vis = static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE);

    Header = Guiw.CreateWindow(Root, HEADER_RECT, nullptr, P.Surface, Vis);
    MenuBtn = Guiw.CreateWindow(Root, MENU_RECT, nullptr, P.Surface, Vis);
    Pill   = Guiw.CreateWindow(Root, PILL_RECT, nullptr, P.Background, Vis);
    if ((Header == nullptr) || (MenuBtn == nullptr) || (Pill == nullptr))
    {
        DebugPrint("CarRemote: header alloc failed\r\n");
        Destroy();
        return false;
    }
    Guio.SetObjectHandlerOnPaint(Header, &CarRemote::OnHeaderPaint);
    Guio.SetObjectHandlerOnPaint(Pill,   &CarRemote::OnPillPaint);
    Guio.SetObjectHandlerOnPaint(MenuBtn, &CarRemote::OnHeaderPaint);   /* strip bg */
    Guio.SetObjectHandlerOnClick(MenuBtn, &CarRemote::OnMenuClick);

    for (int32_t i = 0; i < CA_COUNT; ++i)
    {
        const TTILEDEF &D = TILES[i];
        TRECT R = {{ { D.l, D.t }, { D.r, D.b } }};

        pGUIOBJECT Tile = Guiw.CreateWindow(Root, R, nullptr, P.Surface, Vis);
        if (Tile == nullptr)
        {
            DebugPrint("CarRemote: tile alloc failed\r\n");
            Destroy();
            return false;
        }
        Tile->Tag = D.Action;
        Guio.SetObjectHandlerOnPaint  (Tile, &CarRemote::OnTilePaint);
        Guio.SetObjectHandlerOnPress  (Tile, &CarRemote::OnTilePress);
        Guio.SetObjectHandlerOnRelease(Tile, &CarRemote::OnTileRelease);
        Guio.SetObjectHandlerOnClick  (Tile, &CarRemote::OnTileClick);
        Tiles[i] = Tile;
    }

    Built = true;
    return true;
}

void CarRemote::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    Visible = true;
}

void CarRemote::Hide()
{
    if (!Built || !Visible) return;
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void CarRemote::Destroy()
{
    if (Root != nullptr) Guio.DestroyObject(Root);
    Root = Header = MenuBtn = Pill = PressedObj = nullptr;
    for (int32_t i = 0; i < CA_COUNT; ++i) Tiles[i] = nullptr;
    Built = Visible = false;
}

/*============================================================================
 * Header / menu / status strip
 *============================================================================*/

void CarRemote::OnHeaderPaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || !Obj->Visible) return;

    const TVLINDEX  Layer_ = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P      = Thm.Palette();
    TRECT           Win    = Obj->Position;

    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win)) Gdi.FillRectangle(Layer_, Bg, P.Surface);

    if (Obj == MenuBtn)
    {
        IconHamburger(Layer_, static_cast<int16_t>((Win.l + Win.r) / 2),
                      static_cast<int16_t>((Win.t + Win.b) / 2), P.Primary);
        return;
    }

    /* Header proper: accent tab on the left + title. */
    UiKit::FillR(Layer_, Win.l, Win.t, static_cast<int16_t>(Win.l + 4), Win.b, P.Primary);
    UiKit::HairLine(Layer_, Win.l, Win.r, Win.b, P.Separator);

    TRECT TitleRect = Win;
    TitleRect.l = static_cast<int16_t>(Win.l + 12);
    TitleRect.r = static_cast<int16_t>(Win.r - 40);
    TTEXT Txt = Text(DEFAULTFONT, const_cast<char *>("MY VEHICLE"),
                     static_cast<TTXTALIGN>(AH_LEFT | AV_CENTER),
                     TextColor(P.TextPrimary, P.Surface));
    pRLIST Back = Gdif.DrawText(Layer_, &Txt, &TitleRect, Clip, P.TextPrimary, P.Surface);
    if (Back != nullptr) Gdi.DeleteRList(Back);
}

void CarRemote::OnPillPaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || !Obj->Visible) return;

    const TVLINDEX  Layer_ = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P      = Thm.Palette();
    TRECT           Win    = Obj->Position;

    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win)) Gdi.FillRectangle(Layer_, Bg, P.Background);

    const TCOLOR Accent = DoorsLocked ? P.Danger : P.Success;
    const int16_t Cy    = static_cast<int16_t>((Win.t + Win.b) / 2);

    IconPadlock(Layer_, static_cast<int16_t>(Win.l + 20), Cy, DoorsLocked, Accent);

    TRECT TextRect = Win;
    TextRect.l = static_cast<int16_t>(Win.l + 40);
    UiKit::LeftText(Layer_, &TextRect, Clip,
                    DoorsLocked ? "DOORS LOCKED" : "DOORS UNLOCKED",
                    Accent, P.Background);
}

void CarRemote::OnMenuClick(pGUIOBJECT /*Obj*/, pPOINT /*Pt*/)
{
    if (Cfg.GetVibrationEnabled()) Vib.Buzz(30);
    Nav.Push(&MainMenuScreen);
}

/*============================================================================
 * Tiles
 *============================================================================*/

void CarRemote::OnTilePaint(pGUIOBJECT Obj, pRECT Clip)
{
    if ((Obj == nullptr) || (Clip == nullptr) || !Obj->Visible) return;

    const TVLINDEX  Layer_ = reinterpret_cast<pWIN>(Obj->Parent)->Layer;
    const TPALETTE &P      = Thm.Palette();
    const int32_t   Action = Obj->Tag;
    TRECT           Win    = Obj->Position;

    const boolean Pressed = (Obj == PressedObj);
    const boolean Active  = ((Action == CA_LOCK)   &&  DoorsLocked) ||
                            ((Action == CA_UNLOCK)  && !DoorsLocked) ||
                            ((Action == CA_START)   &&  EngineOn);
    const TCOLOR  Accent  = AccentFor(Action);

    /* Face: pressed → SurfaceAlt, active → solid accent, else Surface. */
    TCOLOR Face = Pressed ? P.SurfaceAlt : (Active ? Accent : P.Surface);
    TCOLOR Fg   = Active  ? clWhite : Accent;
    TCOLOR TxtC = Active  ? clWhite : P.TextPrimary;

    TRECT Bg = *Clip;
    if (Gdi.ANDRectangles(&Bg, &Win)) Gdi.FillRectangle(Layer_, Bg, Face);
    Gdi.DrawFrame(Layer_, &Win, Clip, P.Separator);

    const int16_t Cx = static_cast<int16_t>((Win.l + Win.r) / 2);
    const int16_t Cy = static_cast<int16_t>(Win.t + 15);
    DrawTileIcon(Layer_, Action, Cx, Cy, Fg);

    const char *Label = TILES[(Action < CA_COUNT) ? Action : 0].Label;
    if (Action == CA_START) Label = EngineOn ? "STOP" : "START";

    TRECT LabelRect = Win;
    LabelRect.t = static_cast<int16_t>(Win.t + 27);
    UiKit::CenterText(Layer_, &LabelRect, Clip, Label, TxtC, Face);
}

void CarRemote::OnTilePress(pGUIOBJECT Obj, pPOINT /*Pt*/)
{
    PressedObj = Obj;
    Gui.Invalidate(Obj);
}

void CarRemote::OnTileRelease(pGUIOBJECT Obj, pPOINT /*Pt*/)
{
    PressedObj = nullptr;
    Gui.Invalidate(Obj);
}

void CarRemote::OnTileClick(pGUIOBJECT Obj, pPOINT /*Pt*/)
{
    if (Obj != nullptr) Perform(Obj->Tag);
}

void CarRemote::Perform(int32_t Action)
{
    const boolean Haptic = Cfg.GetVibrationEnabled();

    switch (Action)
    {
    case CA_LOCK:
        if (!DoorsLocked) { DoorsLocked = true;  if (Haptic) Vib.Buzz(60); }
        break;
    case CA_UNLOCK:
        if (DoorsLocked)  { DoorsLocked = false; if (Haptic) Vib.Buzz(60); }
        break;
    case CA_TRUNK:
        if (Haptic) Vib.PlayPattern(Vib.PatternDouble, 4, false);
        break;
    case CA_START:
        EngineOn = !EngineOn;
        if (Haptic) Vib.PlayPattern(Vib.PatternDouble, 4, false);
        break;
    case CA_FIND:
        if (Haptic) Vib.PlayPattern(Vib.PatternDouble, 4, false);
        break;
    case CA_PANIC:
        if (Haptic) Vib.PlayPattern(Vib.PatternAlarm, 6, false);
        break;
    default:
        break;
    }

    /* Repaint state-bearing surfaces. */
    if (Pill != nullptr)            Gui.Invalidate(Pill);
    if (Tiles[CA_LOCK]  != nullptr) Gui.Invalidate(Tiles[CA_LOCK]);
    if (Tiles[CA_UNLOCK]!= nullptr) Gui.Invalidate(Tiles[CA_UNLOCK]);
    if (Tiles[CA_START] != nullptr) Gui.Invalidate(Tiles[CA_START]);
}

/*============================================================================
 * Icons (bold-line style, composed from filled bars + strokes)
 *============================================================================*/

TCOLOR CarRemote::AccentFor(int32_t Action)
{
    const TPALETTE &P = Thm.Palette();
    switch (Action)
    {
    case CA_LOCK:   return P.Danger;
    case CA_UNLOCK: return P.Success;
    case CA_TRUNK:  return P.Warning;
    case CA_START:  return P.Primary;
    case CA_FIND:   return P.Primary;
    case CA_PANIC:  return P.Danger;
    default:        return P.Primary;
    }
}

void CarRemote::DrawTileIcon(TVLINDEX Layer_, int32_t Action, int16_t cx, int16_t cy, TCOLOR Color)
{
    switch (Action)
    {
    case CA_LOCK:   IconPadlock(Layer_, cx, cy, true,  Color); break;
    case CA_UNLOCK: IconPadlock(Layer_, cx, cy, false, Color); break;
    case CA_TRUNK:  IconTrunk  (Layer_, cx, cy,        Color); break;
    case CA_START:  IconPlay   (Layer_, cx, cy, EngineOn, Color); break;
    case CA_FIND:   IconTarget (Layer_, cx, cy,        Color); break;
    case CA_PANIC:  IconWarning(Layer_, cx, cy,        Color); break;
    default: break;
    }
}

void CarRemote::IconPadlock(TVLINDEX Layer_, int16_t cx, int16_t cy, boolean Locked, TCOLOR Color)
{
    /* Body */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 10), static_cast<int16_t>(cy - 1),
                 static_cast<int16_t>(cx + 10), static_cast<int16_t>(cy + 11), Color);
    /* Shackle: inverted-U. Right leg lifts when unlocked. */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 7), static_cast<int16_t>(cy - 13),
                 static_cast<int16_t>(cx - 4), static_cast<int16_t>(cy - 1), Color);       /* left leg  */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 7), static_cast<int16_t>(cy - 13),
                 static_cast<int16_t>(cx + 7), static_cast<int16_t>(cy - 10), Color);       /* top bar   */
    if (Locked)
        UiKit::FillR(Layer_, static_cast<int16_t>(cx + 4), static_cast<int16_t>(cy - 13),
                     static_cast<int16_t>(cx + 7), static_cast<int16_t>(cy - 1), Color);    /* right leg */
    else
        UiKit::FillR(Layer_, static_cast<int16_t>(cx + 4), static_cast<int16_t>(cy - 15),
                     static_cast<int16_t>(cx + 7), static_cast<int16_t>(cy - 6), Color);    /* lifted    */
}

void CarRemote::IconTrunk(TVLINDEX Layer_, int16_t cx, int16_t cy, TCOLOR Color)
{
    /* Car rear body + an up-chevron for the raised hatch. */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 12), static_cast<int16_t>(cy + 4),
                 static_cast<int16_t>(cx + 12), static_cast<int16_t>(cy + 11), Color);
    Stroke(Layer_, static_cast<int16_t>(cx - 8), static_cast<int16_t>(cy + 1),
           cx, static_cast<int16_t>(cy - 9), Color);
    Stroke(Layer_, cx, static_cast<int16_t>(cy - 9),
           static_cast<int16_t>(cx + 8), static_cast<int16_t>(cy + 1), Color);
}

void CarRemote::IconPlay(TVLINDEX Layer_, int16_t cx, int16_t cy, boolean Running, TCOLOR Color)
{
    if (Running)
    {
        /* Stop square. */
        UiKit::FillR(Layer_, static_cast<int16_t>(cx - 8), static_cast<int16_t>(cy - 8),
                     static_cast<int16_t>(cx + 8), static_cast<int16_t>(cy + 8), Color);
        return;
    }
    /* Right-pointing play triangle, row by row. */
    for (int16_t dy = -9; dy <= 9; ++dy)
    {
        const int16_t adx = static_cast<int16_t>((dy < 0) ? -dy : dy);
        const int16_t rx  = static_cast<int16_t>(cx - 8 + (18 - 2 * adx));
        UiKit::FillR(Layer_, static_cast<int16_t>(cx - 8), static_cast<int16_t>(cy + dy), rx,
                     static_cast<int16_t>(cy + dy), Color);
    }
}

void CarRemote::IconTarget(TVLINDEX Layer_, int16_t cx, int16_t cy, TCOLOR Color)
{
    /* Outer ring (4 bars). */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 11), static_cast<int16_t>(cy - 11),
                 static_cast<int16_t>(cx + 11), static_cast<int16_t>(cy - 8), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 11), static_cast<int16_t>(cy + 8),
                 static_cast<int16_t>(cx + 11), static_cast<int16_t>(cy + 11), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 11), static_cast<int16_t>(cy - 11),
                 static_cast<int16_t>(cx - 8), static_cast<int16_t>(cy + 11), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx + 8), static_cast<int16_t>(cy - 11),
                 static_cast<int16_t>(cx + 11), static_cast<int16_t>(cy + 11), Color);
    /* Centre dot. */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 2), static_cast<int16_t>(cy - 2),
                 static_cast<int16_t>(cx + 2), static_cast<int16_t>(cy + 2), Color);
}

void CarRemote::IconWarning(TVLINDEX Layer_, int16_t cx, int16_t cy, TCOLOR Color)
{
    /* Triangle outline. */
    Stroke(Layer_, cx, static_cast<int16_t>(cy - 11),
           static_cast<int16_t>(cx - 11), static_cast<int16_t>(cy + 9), Color);
    Stroke(Layer_, cx, static_cast<int16_t>(cy - 11),
           static_cast<int16_t>(cx + 11), static_cast<int16_t>(cy + 9), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 11), static_cast<int16_t>(cy + 9),
                 static_cast<int16_t>(cx + 11), static_cast<int16_t>(cy + 11), Color);
    /* Exclamation. */
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 1), static_cast<int16_t>(cy - 4),
                 static_cast<int16_t>(cx + 1), static_cast<int16_t>(cy + 3), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 1), static_cast<int16_t>(cy + 5),
                 static_cast<int16_t>(cx + 1), static_cast<int16_t>(cy + 7), Color);
}

void CarRemote::IconHamburger(TVLINDEX Layer_, int16_t cx, int16_t cy, TCOLOR Color)
{
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 9), static_cast<int16_t>(cy - 7),
                 static_cast<int16_t>(cx + 9), static_cast<int16_t>(cy - 5), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 9), static_cast<int16_t>(cy - 1),
                 static_cast<int16_t>(cx + 9), static_cast<int16_t>(cy + 1), Color);
    UiKit::FillR(Layer_, static_cast<int16_t>(cx - 9), static_cast<int16_t>(cy + 5),
                 static_cast<int16_t>(cx + 9), static_cast<int16_t>(cy + 7), Color);
}

/*============================================================================
 * Screen descriptor (Navigator adapter)
 *============================================================================*/

namespace
{
    boolean ScrInit()    { return Car.Initialize(); }
    void    ScrShow()    { Car.Show(); }
    void    ScrHide()    { Car.Hide(); }
    void    ScrDestroy() { Car.Destroy(); }
}

const TUISCREEN CarRemoteScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "CarRemote" };
