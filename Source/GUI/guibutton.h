/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2021 AJScorp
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
#ifndef _GUIBUTTON__H_
#define _GUIBUTTON__H_

#include "patterns.hpp"

typedef struct tag_BUTTON
{
    TGUIOBJECT Head;
    TTEXT      Caption;
    boolean    Autorepeat;
    boolean    Pressed;
    TCOLOR     ForeColor;
} TBUTTON, *pBUTTON;

class GuiBtn : public Singleton<GuiBtn>
{
    friend class Singleton<GuiBtn>;
public:
    static void       DrawDefaultButton(pGUIOBJECT Object, pRECT Clip);
    static pGUIOBJECT CreateButton(pGUIOBJECT Parent, TRECT Position, TTEXT Caption,
                                   TCOLOR ForeColor, TGOFLAGS Flags);
    static void       DestroyButton(pGUIOBJECT Object);
    static void       CalcClientAreaButton(pGUIOBJECT Object, pRECT ClientArea);
    static pTEXT      GetTextButton(pGUIOBJECT Object);
    static boolean    SetTextButton(pGUIOBJECT Object, pTEXT ObjectText);
    static void       SetActiveButton(pGUIOBJECT Object, boolean Active);
    static boolean    GetActiveButton(pGUIOBJECT Object);
};

extern GuiBtn& Guib;

#endif /* _GUIBUTTON__H_ */
