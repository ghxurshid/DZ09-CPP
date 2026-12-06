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
 * RemoteHome — the universal remote's home dashboard (navigator root).
 *
 *   header    greeting by time of day · activity (badge = unseen) · menu
 *   tip       one-time, dismissible coach card (first visit per boot)
 *   SCENES    Away / Home / Movie / Night — one tap runs several commands;
 *             the snackbar offers UNDO (reversible, per Wear OS guidance)
 *   DEVICES   tiles, favourites first then most recently used — sorted
 *             only when the screen is built, so nothing jumps under the
 *             finger; tap icon = toggle, tap tile = open, hold = sheet
 *
 * Design Patterns: Singleton, Observer (hub listener), Template Method
 * (ScreenBase). SOLID: SRP — dashboard composition only.
 *---------------------------------------------------------------------------*/
#ifndef _REMOTEHOME_H_
#define _REMOTEHOME_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"
#include "remoteui.h"

class RemoteHome : public Singleton<RemoteHome>, public ScreenBase<RemoteHome>
{
    friend class Singleton<RemoteHome>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

    /* Device-type-aware quick action (shared with the quick sheet). */
    static void QuickAction(int32_t Dev);

private:
    RemoteHome() = default;

    static void Refresh();
    static void OnHub(uint32_t Event, int32_t Dev, uint32_t Cmd, int32_t Arg);
    static void OnScene(QItem &Sender);
    static void OnUndo(QItem &Sender);
    static void OnTileOpen(QItem &Sender);
    static void OnTileToggle(QItem &Sender);
    static void OnTileHold(QItem &Sender);
    static void OnSheet(QItem &Sender);
    static void OnActivity(QItem &Sender);
    static void OnMenu(QItem &Sender);
    static void OnTipClose(QItem &Sender);
    static void RelayoutCb(void *Ctx);

    static pGUIOBJECT   Root;
    static QScene      *Scene;
    static QListView   *List;
    static QLabel      *DevCaption;
    static QBadge      *Badge;
    static QSheet      *Sheet;
    static QRectangle  *Tip;
    static QDeviceTile *Tiles[RH_MAX_DEVICES];
    static int32_t      NTiles;
    static int32_t      SheetDev;
    static boolean      TipDismissed;
    static boolean      FirstShow;
    static boolean      Built;
    static boolean      Visible;
};

extern RemoteHome& Rhm;
extern const TUISCREEN RemoteHomeScreen;

#endif /* _REMOTEHOME_H_ */
