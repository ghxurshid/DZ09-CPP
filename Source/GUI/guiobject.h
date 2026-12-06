/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2019 AJScorp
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
#ifndef _GUIOBJECT_H_
#define _GUIOBJECT_H_

#include "patterns.hpp"

typedef enum tag_GOTYPE
{
    GO_UNKNOWN,
    GO_WINDOW,
    GO_BUTTON,
    GO_LABEL,

    GO_NUMTYPES
} TGOTYPE;

typedef enum tag_GOFLAGS
{
    GF_ENABLED    = (1 << 0),
    GF_VISIBLE    = (1 << 1),
    GF_TOPMOST    = (1 << 2),
    GF_FRAMED     = (1 << 3),
    GF_AUTOREPEAT = (1 << 4)
} TGOFLAGS;

typedef struct tag_GUIOBJECT *pGUIOBJECT;
typedef struct tag_GUIOBJECT
{
    TDLITEM    ListHeader;
    TRECT      Position;
    pGUIOBJECT Parent;
    TGOTYPE    Type;
    boolean    Enabled;
    boolean    Visible;
    boolean    InheritedEnabled;
    boolean    InheritedVisible;
    int32_t    Tag;
    void       (*OnPress)(pGUIOBJECT, pPOINT);
    void       (*OnRelease)(pGUIOBJECT, pPOINT);
    void       (*OnMove)(pGUIOBJECT, pPOINT);
    void       (*OnClick)(pGUIOBJECT, pPOINT);
    void       (*OnPaint)(pGUIOBJECT, pRECT);
    void       (*OnDestroy)(pGUIOBJECT);
} TGUIOBJECT, *pGUIOBJECT;

#include "guiwin.h"
#include "guibutton.h"
#include "guilabel.h"

class GuiObj : public Singleton<GuiObj>
{
    friend class Singleton<GuiObj>;
public:
    static TRECT       CalculateClientArea(pGUIOBJECT Object);
    static pGUIOBJECT  GetObjectFromPoint(pPOINT pt, pGUIOBJECT *RootParent);
    static pGUIOBJECT  GetTopNonWindowObject(pGUIOBJECT Parent, pDLITEM *ObjectItem);
    static boolean     SetObjectHandlerOnPress(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT));
    static boolean     SetObjectHandlerOnRelease(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT));
    static boolean     SetObjectHandlerOnMove(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT));
    static boolean     SetObjectHandlerOnClick(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT));
    static boolean     SetObjectHandlerOnPaint(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pRECT));
    static boolean     SetObjectHandlerOnDestroy(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT));
    static boolean     GetObjectPosition(pGUIOBJECT Object, pRECT Position);
    static boolean     SetObjectPosition(pGUIOBJECT Object, pRECT Position);
    static boolean     GetObjectEnabled(pGUIOBJECT Object);
    static boolean     SetObjectEnabled(pGUIOBJECT Object, boolean Enabled);
    static boolean     GetObjectVisibility(pGUIOBJECT Object);
    static boolean     SetObjectVisibility(pGUIOBJECT Object, boolean Visible);
    static pTEXT       GetObjectText(pGUIOBJECT Object);
    static boolean     SetObjectText(pGUIOBJECT Object, TTEXT ObjectText);
    static pBFC_FONT   GetObjectFont(pGUIOBJECT Object);
    static boolean     SetObjectFont(pGUIOBJECT Object, pBFC_FONT ObjectFont);
    static pTEXTCOLOR  GetObjectTextColor(pGUIOBJECT Object);
    static boolean     SetObjecTextColor(pGUIOBJECT Object, TTEXTCOLOR Color);
    static char       *GetObjectCaption(pGUIOBJECT Object);
    static boolean     SetObjectCaption(pGUIOBJECT Object, char *Caption);
    static pGUIOBJECT  GetObjectActive();
    static void        SetObjectActive(pGUIOBJECT Object, boolean Invalidate);
    static void        UpdateActiveState(pGUIOBJECT Object, boolean Active);
    static void        DrawObjectDefault(pGUIOBJECT Object, pRECT Clip);
    static void       *DestroyObject(pGUIOBJECT Object);
};

extern GuiObj& Guio;

#endif /* _GUIOBJECT_H_ */
