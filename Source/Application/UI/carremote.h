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
 * CarRemote — the home screen: a vehicle key-fob remote.
 *
 * This is the device's primary identity — a smart remote control styled
 * after a car key fob. A 2x3 grid of large, high-contrast action tiles
 * (Lock, Unlock, Trunk, Start, Find, Panic) sits under a status pill that
 * reflects the vehicle's door/engine state. Every tile press gives haptic
 * feedback ([[vibrator]]) so it feels tactile like a physical fob.
 *
 * There is no real RF link on this hardware, so the actions drive a local
 * model (DoorsLocked / EngineOn) and haptics — the full interaction and UI
 * are exercised, ready to be wired to a transport (BLE/433 MHz) later.
 *
 * Each tile is a child TWIN with a shared paint/press/click handler that
 * branches on TGUIOBJECT.Tag (the action id) — no per-tile code, so adding
 * an action is one table row (OCP).
 *
 * Design Patterns:
 *   Singleton       — one home screen.
 *   Template Method — ScreenBase<CarRemote> lifecycle ([[iscreen]]).
 *   Command         — each tile maps a Tag to an action in Perform().
 *   State           — DoorsLocked / EngineOn drive the pill + tile look.
 *
 * SOLID:
 *   SRP — owns the remote UI tree and the local vehicle-state model.
 *   OCP — new actions are new table rows + one Perform() arm.
 *---------------------------------------------------------------------------*/
#ifndef _CARREMOTE_H_
#define _CARREMOTE_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"

typedef enum tag_CARACTION
{
    CA_LOCK   = 0,
    CA_UNLOCK = 1,
    CA_TRUNK  = 2,
    CA_START  = 3,
    CA_FIND   = 4,
    CA_PANIC  = 5,

    CA_COUNT
} TCARACTION;

class CarRemote : public Singleton<CarRemote>, public ScreenBase<CarRemote>
{
    friend class Singleton<CarRemote>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    CarRemote() = default;

    /* Shared tile handlers (branch on Obj->Tag). */
    static void OnTilePaint  (pGUIOBJECT Obj, pRECT Clip);
    static void OnTilePress  (pGUIOBJECT Obj, pPOINT Pt);
    static void OnTileRelease(pGUIOBJECT Obj, pPOINT Pt);
    static void OnTileClick   (pGUIOBJECT Obj, pPOINT Pt);

    /* Header + status pill + menu button. */
    static void OnHeaderPaint(pGUIOBJECT Obj, pRECT Clip);
    static void OnPillPaint  (pGUIOBJECT Obj, pRECT Clip);
    static void OnMenuClick  (pGUIOBJECT Obj, pPOINT Pt);

    /* Model mutation for one action + feedback. */
    static void Perform(int32_t Action);

    /* Icon renderers (bold-line style, drawn from filled bars). */
    static void IconPadlock(TVLINDEX Layer, int16_t cx, int16_t cy, boolean Locked, TCOLOR Color);
    static void IconTrunk  (TVLINDEX Layer, int16_t cx, int16_t cy, TCOLOR Color);
    static void IconPlay   (TVLINDEX Layer, int16_t cx, int16_t cy, boolean Running, TCOLOR Color);
    static void IconTarget (TVLINDEX Layer, int16_t cx, int16_t cy, TCOLOR Color);
    static void IconWarning(TVLINDEX Layer, int16_t cx, int16_t cy, TCOLOR Color);
    static void IconHamburger(TVLINDEX Layer, int16_t cx, int16_t cy, TCOLOR Color);

    static TCOLOR AccentFor(int32_t Action);
    static void   DrawTileIcon(TVLINDEX Layer, int32_t Action, int16_t cx, int16_t cy, TCOLOR Color);

    /* GUI tree (Root is a full-screen window on the Navigator's shared
     * content layer; all other objects are its children). */
    static pGUIOBJECT Root;
    static pGUIOBJECT Header;
    static pGUIOBJECT MenuBtn;
    static pGUIOBJECT Pill;
    static pGUIOBJECT Tiles[CA_COUNT];
    static pGUIOBJECT PressedObj;

    /* Vehicle model (local — no RF transport on this HW yet). */
    static boolean DoorsLocked;
    static boolean EngineOn;

    static boolean Built;
    static boolean Visible;
};

extern CarRemote& Car;
extern const TUISCREEN CarRemoteScreen;

#endif /* _CARREMOTE_H_ */
