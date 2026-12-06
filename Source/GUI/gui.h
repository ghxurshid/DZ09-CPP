/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2024 - 2019 AJScorp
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
#ifndef _GUI_H_
#define _GUI_H_

#include "patterns.hpp"

typedef struct tag_PENEVENT
{
    uint32_t PenIndex;
    TPOINT   PXY;
} TPENEVENT, *pPENEVENT;

typedef struct tag_PAINTEV
{
    pGUIOBJECT Object;
    TRECT      UpdateRect;
    TVLINDEX   Layer;
} TPAINTEV, *pPAINTEV;

typedef struct tag_GODESTROYEV
{
    pGUIOBJECT Object;
} TGODESTROYEV, *pGODESTROYEV;

class GUI : public Singleton<GUI>
{
    friend class Singleton<GUI>;
public:
    static void    SetLockState(boolean Locked);
    static boolean IsLocked();
    static boolean Initialize();
    static void    Invalidate(pGUIOBJECT Object);
    static void    InvalidateArea(pGUIOBJECT Object, pRECT Rct);
    static void    OnPaintHandler(pPAINTEV Event);
    static void    OnPenPressHandler(pEVENT Event);
    static void    OnPenMoveHandler(pEVENT Event);
    static void    OnPenReleaseHandler(pEVENT Event);
    static void    OnDestroyHandler(pGODESTROYEV Event);
};

extern GUI& Gui;

#endif /* _GUI_H_ */
