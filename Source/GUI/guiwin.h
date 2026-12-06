/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2020 AJScorp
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

#ifndef _GUIWIN_H_
#define _GUIWIN_H_

#include "patterns.hpp"

typedef struct tag_WIN *pWIN;
typedef struct tag_WIN
{
    TGUIOBJECT  Head;
    boolean     Topmost;
    boolean     Framed;
    TVLINDEX    Layer;
    TCOLOR      ForeColor;
    TDLIST      ChildObjects;
    boolean     (*EventHandler)(pEVENT, pGUIOBJECT);
} TWIN, *pWIN;

extern pGUIOBJECT GUILayer[LCDIF_NUMLAYERS];

class GuiWin : public Singleton<GuiWin>
{
    friend class Singleton<GuiWin>;
public:
    static void       DrawDefaultWindow(pGUIOBJECT Object, pRECT Clip);
    static pGUIOBJECT CreateLayer(TVLINDEX Layer, TRECT Position, TCFORMAT CFormat,
                                  uint8_t GlobalAlpha, TCOLOR ForeColor);
    static pGUIOBJECT CreateWindow(pGUIOBJECT Parent, TRECT Position,
                                   boolean (*Handler)(pEVENT, pGUIOBJECT),
                                   TCOLOR ForeColor, TGOFLAGS Flags);
    static void       DestroyWindow(pGUIOBJECT Object);
    static boolean    IsLayerObject(pGUIOBJECT Object);
    static boolean    IsWindowObject(pGUIOBJECT Object);
    static int32_t    GetWindowZIndex(pGUIOBJECT Win);
    static pGUIOBJECT GetTopWindow(pGUIOBJECT Parent, boolean Topmost, pDLITEM *ObjectItem);
    static pGUIOBJECT MoveWindowTreeToTop(pGUIOBJECT Object);
    static void       CalcClientAreaWindow(pGUIOBJECT Object, pRECT ClientArea);
};

extern GuiWin& Guiw;

#endif /* _GUIWIN_H_ */
