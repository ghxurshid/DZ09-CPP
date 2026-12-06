// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
/*---------------------------------------------------------------------------
 * GUI object base — C++ translation.
 *
 * Design Patterns:
 *   Template Method / Dispatch Table — per-type operations (CalcClientArea,
 *   DrawDefault, SetActive, GetActive, GetText, SetText, Destroy) are stored
 *   in static function-pointer tables indexed by TGOTYPE.  New widget types
 *   only add a new entry without touching the dispatcher (OCP).
 *
 *   Composite — objects form a tree; operations recursively descend into
 *   child lists (UpdateChildPositions, UpdateChildTreeInheritance).
 *
 * SOLID:
 *   SRP — owns generic GUI object property access and active-object tracking.
 *   ISP — per-property getters/setters keep callers from needing the full
 *         object struct.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "guiobject.h"

GuiObj& Guio = GuiObj::GetInstance();

static pGUIOBJECT ActiveObject;

static void GuiObj_UpdateChildPositions(pGUIOBJECT Object, pPOINT dXY)
{
    pDLIST ChildList = &reinterpret_cast<pWIN>(Object)->ChildObjects;

    if (DL_GetItemsCount(ChildList))
    {
        pDLITEM tmpItem = DL_GetFirstItem(ChildList);

        while (tmpItem != nullptr)
        {
            pGUIOBJECT tmpObject = static_cast<pGUIOBJECT>(tmpItem->Data);

            if (tmpObject != nullptr)
            {
                tmpObject->Position.l = static_cast<int16_t>(tmpObject->Position.l + dXY->x);
                tmpObject->Position.r = static_cast<int16_t>(tmpObject->Position.r + dXY->x);
                tmpObject->Position.t = static_cast<int16_t>(tmpObject->Position.t + dXY->y);
                tmpObject->Position.b = static_cast<int16_t>(tmpObject->Position.b + dXY->y);

                if (GuiWin::IsWindowObject(tmpObject))
                    GuiObj_UpdateChildPositions(tmpObject, dXY);
            }
            tmpItem = DL_GetNextItem(tmpItem);
        }
    }
}

static pGUIOBJECT GuiObj_GetObjectRecursive(pGUIOBJECT Parent, pPOINT pt)
{
    pDLIST     ChildList = &reinterpret_cast<pWIN>(Parent)->ChildObjects;
    pDLITEM    tmpDLItem = DL_GetLastItem(ChildList);
    pGUIOBJECT ResObject;

    while (tmpDLItem != nullptr)
    {
        pGUIOBJECT tmpObject;

        ResObject = static_cast<pGUIOBJECT>(tmpDLItem->Data);
        if ((ResObject != nullptr) && ResObject->Visible &&
                IsPointInRect(pt, &ResObject->Position))
        {
            if (GuiWin::IsWindowObject(ResObject))
            {
                tmpObject = GuiObj_GetObjectRecursive(ResObject, pt);
                if (tmpObject != nullptr) ResObject = tmpObject;
            }
            return ResObject;
        }
        tmpDLItem = DL_GetPrevItem(tmpDLItem);
    }
    return nullptr;
}

static void GuiObj_UpdateChildTreeInheritance(pGUIOBJECT Object)
{
    pDLIST ChildList = &reinterpret_cast<pWIN>(Object)->ChildObjects;

    if (DL_GetItemsCount(ChildList))
    {
        pDLITEM tmpItem = DL_GetFirstItem(ChildList);

        while (tmpItem != nullptr)
        {
            pGUIOBJECT tmpObject = static_cast<pGUIOBJECT>(tmpItem->Data);

            if (tmpObject != nullptr)
            {
                tmpObject->InheritedEnabled = Object->Enabled && Object->InheritedEnabled;
                tmpObject->InheritedVisible = Object->Visible && Object->InheritedVisible;

                if ((reinterpret_cast<uintptr_t>(tmpObject) ==
                     reinterpret_cast<uintptr_t>(Guio.GetObjectActive())) &&
                        (!tmpObject->InheritedEnabled || !tmpObject->InheritedVisible))
                    Guio.SetObjectActive(nullptr, false);

                if (GuiWin::IsWindowObject(tmpObject))
                    GuiObj_UpdateChildTreeInheritance(tmpObject);
            }
            tmpItem = DL_GetNextItem(tmpItem);
        }
    }
}

TRECT GuiObj::CalculateClientArea(pGUIOBJECT Object)
{
    TRECT ObjectRect;

    if ((Object != nullptr) &&
            (Object->Type < GO_NUMTYPES) && (Object->Type != GO_UNKNOWN))
    {
        static void (*const CalcClientArea[GO_NUMTYPES])(pGUIOBJECT, pRECT) =
        {
            nullptr,
            &GuiWin::CalcClientAreaWindow,
            &GuiBtn::CalcClientAreaButton,
            nullptr
        };

        if (CalcClientArea[Object->Type] != nullptr)
            CalcClientArea[Object->Type](Object, &ObjectRect);
        else ObjectRect = Object->Position;
    }
    else ObjectRect = Rect(-1, -1, -1, -1);

    return ObjectRect;
}

pGUIOBJECT GuiObj::GetObjectFromPoint(pPOINT pt, pGUIOBJECT *RootParent)
{
    pGUIOBJECT Object = nullptr, RootObject = nullptr;

    if (pt != nullptr)
    {
        int32_t i;

        for (i = LCDIF_NUMLAYERS - 1; i >= 0; i--)
        {
            TPOINT tmpPoint;

            if ((GUILayer[i] == nullptr) || !GUILayer[i]->Visible) continue;

            tmpPoint = Gdi.ScreenToLayerPt(static_cast<TVLINDEX>(i), pt);

            if (IsPointInRect(&tmpPoint, &GUILayer[i]->Position))
            {
                pDLIST  ChildList;
                pDLITEM tmpDLItem;

                Object = RootObject = GUILayer[i];

                ChildList = &reinterpret_cast<pWIN>(GUILayer[i])->ChildObjects;
                tmpDLItem = DL_GetLastItem(ChildList);
                while (tmpDLItem != nullptr)
                {
                    pGUIOBJECT tmpRoot = static_cast<pGUIOBJECT>(tmpDLItem->Data);

                    if ((tmpRoot != nullptr) && tmpRoot->Visible &&
                            IsPointInRect(&tmpPoint, &tmpRoot->Position))
                    {
                        if ((Object = GuiObj_GetObjectRecursive(tmpRoot, &tmpPoint)) == nullptr)
                            Object = tmpRoot;
                        RootObject = tmpRoot;
                        break;
                    }
                    tmpDLItem = DL_GetPrevItem(tmpDLItem);
                }
                break;
            }
        }
    }
    if (RootParent != nullptr) *RootParent = RootObject;

    return Object;
}

pGUIOBJECT GuiObj::GetTopNonWindowObject(pGUIOBJECT Parent, pDLITEM *ObjectItem)
{
    pGUIOBJECT Result = nullptr;
    pDLITEM    ResObjectItem = nullptr;

    if ((Parent != nullptr) && GuiWin::IsWindowObject(Parent))
    {
        pGUIOBJECT Object;
        pDLITEM    tmpDLItem;

        tmpDLItem = DL_GetLastItem(&reinterpret_cast<pWIN>(Parent)->ChildObjects);
        while (tmpDLItem != nullptr)
        {
            Object = static_cast<pGUIOBJECT>(tmpDLItem->Data);
            if ((Object != nullptr) && (Object->Type != GO_UNKNOWN) &&
                    !GuiWin::IsWindowObject(Object))
            {
                Result = Object;
                ResObjectItem = tmpDLItem;
                break;
            }
            tmpDLItem = DL_GetPrevItem(tmpDLItem);
        }
    }
    if (ObjectItem != nullptr) *ObjectItem = ResObjectItem;

    return Result;
}

boolean GuiObj::SetObjectHandlerOnPress(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT))
{
    if (Object != nullptr) { Object->OnPress = Handler; return true; }
    return false;
}

boolean GuiObj::SetObjectHandlerOnRelease(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT))
{
    if (Object != nullptr) { Object->OnRelease = Handler; return true; }
    return false;
}

boolean GuiObj::SetObjectHandlerOnMove(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT))
{
    if (Object != nullptr) { Object->OnMove = Handler; return true; }
    return false;
}

boolean GuiObj::SetObjectHandlerOnClick(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pPOINT))
{
    if (Object != nullptr) { Object->OnClick = Handler; return true; }
    return false;
}

boolean GuiObj::SetObjectHandlerOnPaint(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT, pRECT))
{
    if (Object != nullptr) { Object->OnPaint = Handler; return true; }
    return false;
}

boolean GuiObj::SetObjectHandlerOnDestroy(pGUIOBJECT Object, void (*Handler)(pGUIOBJECT))
{
    if (Object != nullptr) { Object->OnDestroy = Handler; return true; }
    return false;
}

boolean GuiObj::GetObjectPosition(pGUIOBJECT Object, pRECT Position)
{
    if (Object == nullptr) return false;

    if (Position != nullptr)
    {
        if (Object->Parent != nullptr)
            *Position = Gdi.GlobalToLocalRct(&Object->Position, &Object->Parent->Position.lt);
        else if (!Lcdif.GetLayerPosition(reinterpret_cast<pWIN>(Object)->Layer, Position))
            return false;
    }
    return true;
}

boolean GuiObj::SetObjectPosition(pGUIOBJECT Object, pRECT Position)
{
    if ((Object == nullptr) || (Position == nullptr)) return false;

    if (Object->Parent == nullptr)
    {
        TRECT   NewPosition = *Position;
        TRECT   OldPosition;
        boolean ChangedPitch, ChangedHeight;
        boolean Result;

        NORMALIZEVAL(NewPosition.l, NewPosition.r);
        NORMALIZEVAL(NewPosition.t, NewPosition.b);

        ChangedPitch  = (Object->Position.r - Object->Position.l) !=
                        (NewPosition.r - NewPosition.l);
        ChangedHeight = (Object->Position.b - Object->Position.t) !=
                        (NewPosition.b - NewPosition.t);

        GetObjectPosition(Object, &OldPosition);
        OldPosition = Gdi.GlobalToLocalRct(&OldPosition, &OldPosition.lt);

        Result = Lcdif.SetLayerPosition(reinterpret_cast<pWIN>(Object)->Layer,
                                        NewPosition, true);
        if (Result)
        {
            Object->Position = Gdi.GlobalToLocalRct(&NewPosition, &NewPosition.lt);

            if (Object->Visible)
            {
                if (ChangedPitch) Gui.Invalidate(Object);
                else if (ChangedHeight)
                {
                    TRECT  ScreenRect   = Gdi.LocalToGlobalRct(&OldPosition, &NewPosition.lt);
                    pRLIST UpdateRects  = Gdi.SUBRectangles(&Object->Position, &OldPosition);

                    ScreenRect = Gdi.GlobalToLocalRct(&ScreenRect, &LCDScreen.ScreenOffset);
                    Lcdif.UpdateRectangle(ScreenRect);

                    if (UpdateRects != nullptr)
                    {
                        uint32_t i;

                        for (i = 0; i < UpdateRects->Count; i++)
                            Gui.InvalidateArea(Object, &UpdateRects->Item[i]);

                        Gdi.DeleteRList(UpdateRects);
                    }
                }
            }
        }
        return Result;
    }
    else
    {
        TRECT NewPosition = Gdi.LocalToGlobalRct(Position, &Object->Parent->Position.lt);

        NORMALIZEVAL(NewPosition.l, NewPosition.r);
        NORMALIZEVAL(NewPosition.t, NewPosition.b);

        if (memcmp(&Object->Position, &NewPosition, sizeof(TRECT)) != 0)
        {
            TPOINT dXY        = Gdi.GlobalToLocalPt(&NewPosition.lt, &Object->Position.lt);
            pRLIST UpdateRects = Gdi.SUBRectangles(&Object->Position, &NewPosition);

            Object->Position = NewPosition;

            if (GuiWin::IsWindowObject(Object))
                GuiObj_UpdateChildPositions(Object, &dXY);
            Gui.Invalidate(Object);

            if (UpdateRects != nullptr)
            {
                uint32_t i;

                for (i = 0; i < UpdateRects->Count; i++)
                    Gui.InvalidateArea(Object->Parent, &UpdateRects->Item[i]);

                Gdi.DeleteRList(UpdateRects);
            }
        }
    }
    return true;
}

boolean GuiObj::GetObjectEnabled(pGUIOBJECT Object)
{
    return ((Object != nullptr) && Object->Enabled);
}

boolean GuiObj::SetObjectEnabled(pGUIOBJECT Object, boolean Enabled)
{
    if (Object == nullptr) return false;
    if (Object->Enabled != Enabled)
    {
        Object->Enabled = Enabled;
        if (Object->Parent != nullptr)
        {
            if (!Enabled && (reinterpret_cast<uintptr_t>(Object) ==
                             reinterpret_cast<uintptr_t>(GetObjectActive())))
                SetObjectActive(nullptr, false);

            if (GuiWin::IsWindowObject(Object))
                GuiObj_UpdateChildTreeInheritance(Object);

            Gui.Invalidate(Object);
        }
    }
    return true;
}

boolean GuiObj::GetObjectVisibility(pGUIOBJECT Object)
{
    return ((Object != nullptr) && Object->Visible);
}

boolean GuiObj::SetObjectVisibility(pGUIOBJECT Object, boolean Visible)
{
    if (Object == nullptr) return false;
    if (Object->Visible != Visible)
    {
        Object->Visible = Visible;

        if (!Visible && (reinterpret_cast<uintptr_t>(Object) ==
                         reinterpret_cast<uintptr_t>(GetObjectActive())))
            SetObjectActive(nullptr, false);

        if (Object->Parent == nullptr)
        {
            if (GuiWin::IsWindowObject(Object))
            {
                GuiObj_UpdateChildTreeInheritance(Object);
                if (Visible)
                {
                    Lcdif.SetLayerEnabled(reinterpret_cast<pWIN>(Object)->Layer,
                                          Visible, false);
                    Gui.Invalidate(Object);
                }
                else Lcdif.SetLayerEnabled(reinterpret_cast<pWIN>(Object)->Layer,
                                           Visible, true);
            }
        }
        else
        {
            if (GuiWin::IsWindowObject(Object))
                GuiObj_UpdateChildTreeInheritance(Object);

            Gui.Invalidate(Object);
        }
    }
    return true;
}

pTEXT GuiObj::GetObjectText(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr,
            nullptr,
            &GuiBtn::GetTextButton,
            &GuiLbl::GetTextLabel
        };

        if (GetTextObject[Object->Type] != nullptr)
            return GetTextObject[Object->Type](Object);
    }
    return nullptr;
}

boolean GuiObj::SetObjectText(pGUIOBJECT Object, TTEXT ObjectText)
{
    boolean Result = false;

    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        static boolean (*const SetTextObject[GO_NUMTYPES])(pGUIOBJECT, pTEXT) =
        {
            nullptr,
            nullptr,
            &GuiBtn::SetTextButton,
            &GuiLbl::SetTextLabel
        };

        if (SetTextObject[Object->Type] != nullptr)
        {
            Gdif.UpdateTextExtent(&ObjectText);

            if ((Result = SetTextObject[Object->Type](Object, &ObjectText)) == true)
                Gui.Invalidate(Object);
        }
    }
    return Result;
}

pBFC_FONT GuiObj::GetObjectFont(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetTextButton, &GuiLbl::GetTextLabel
        };

        if (GetTextObject[Object->Type] != nullptr)
        {
            pTEXT tmpText = GetTextObject[Object->Type](Object);
            return (tmpText != nullptr) ? tmpText->Font : nullptr;
        }
    }
    return nullptr;
}

boolean GuiObj::SetObjectFont(pGUIOBJECT Object, pBFC_FONT ObjectFont)
{
    boolean Result = false;

    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        pTEXT  ObjectText;
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetTextButton, &GuiLbl::GetTextLabel
        };

        if ((GetTextObject[Object->Type] != nullptr) &&
                ((ObjectText = GetTextObject[Object->Type](Object)) != nullptr))
        {
            ObjectText->Font = ObjectFont;
            Gdif.UpdateTextExtent(ObjectText);
            Gui.Invalidate(Object);
            Result = true;
        }
    }
    return Result;
}

pTEXTCOLOR GuiObj::GetObjectTextColor(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetTextButton, &GuiLbl::GetTextLabel
        };

        if (GetTextObject[Object->Type] != nullptr)
        {
            pTEXT tmpText = GetTextObject[Object->Type](Object);
            return (tmpText != nullptr) ? &tmpText->Color : nullptr;
        }
    }
    return nullptr;
}

boolean GuiObj::SetObjecTextColor(pGUIOBJECT Object, TTEXTCOLOR Color)
{
    boolean Result = false;

    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        pTEXT  tmpText;
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetTextButton, &GuiLbl::GetTextLabel
        };

        if ((GetTextObject[Object->Type] != nullptr) &&
                ((tmpText = GetTextObject[Object->Type](Object)) != nullptr))
        {
            TTEXT  ObjectText = *tmpText;
            static boolean (*const SetTextObject[GO_NUMTYPES])(pGUIOBJECT, pTEXT) =
            {
                nullptr, nullptr, &GuiBtn::SetTextButton, &GuiLbl::SetTextLabel
            };

            ObjectText.Color = Color;
            if (SetTextObject[Object->Type] != nullptr)
                Result = SetTextObject[Object->Type](Object, &ObjectText);

            if (Result) Gui.Invalidate(Object);
        }
    }
    return Result;
}

char *GuiObj::GetObjectCaption(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetTextButton, &GuiLbl::GetTextLabel
        };

        if (GetTextObject[Object->Type] != nullptr)
        {
            pTEXT tmpText = GetTextObject[Object->Type](Object);
            return (tmpText != nullptr) ? tmpText->Text : nullptr;
        }
    }
    return nullptr;
}

boolean GuiObj::SetObjectCaption(pGUIOBJECT Object, char *Caption)
{
    boolean Result = false;

    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES))
    {
        pTEXT  ObjectText;
        static pTEXT (*const GetTextObject[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetTextButton, &GuiLbl::GetTextLabel
        };

        if ((GetTextObject[Object->Type] != nullptr) &&
                ((ObjectText = GetTextObject[Object->Type](Object)) != nullptr))
        {
            if ((ObjectText->Text != nullptr) && IsDynamicMemory(ObjectText->Text))
                free(ObjectText->Text);

            ObjectText->Text = nullptr;

            if ((Caption != nullptr) && IsStackMemory(Caption))
            {
                uint32_t CaptionLength = static_cast<uint32_t>(strlen(Caption));
                char     *NewCaption   = static_cast<char *>(malloc(CaptionLength + 1u));

                if (NewCaption != nullptr)
                {
                    memcpy(NewCaption, Caption, CaptionLength);
                    NewCaption[CaptionLength] = '\0';
                }
                Caption = NewCaption;
            }
            ObjectText->Text = Caption;
            Gdif.UpdateTextExtent(ObjectText);

            Gui.Invalidate(Object);
            Result = true;
        }
    }
    return Result;
}

pGUIOBJECT GuiObj::GetObjectActive()
{
    return ActiveObject;
}

void GuiObj::SetObjectActive(pGUIOBJECT Object, boolean Invalidate)
{
    if (reinterpret_cast<uintptr_t>(Object) != reinterpret_cast<uintptr_t>(ActiveObject))
    {
        static void (*const SetActive[GO_NUMTYPES])(pGUIOBJECT, boolean) =
        {
            nullptr, nullptr, &GuiBtn::SetActiveButton, nullptr
        };

        if (ActiveObject != nullptr)
        {
            if (SetActive[ActiveObject->Type] != nullptr)
            {
                SetActive[ActiveObject->Type](ActiveObject, false);
                if (Invalidate) Gui.Invalidate(ActiveObject);
            }
        }
        if ((Object != nullptr) && (Object->Type < GO_NUMTYPES) && ((ActiveObject = Object) != nullptr))
        {
            if (SetActive[ActiveObject->Type] != nullptr)
            {
                SetActive[ActiveObject->Type](ActiveObject, true);
                if (Invalidate) Gui.Invalidate(ActiveObject);
            }
        }
        else ActiveObject = nullptr;
    }
}

void GuiObj::UpdateActiveState(pGUIOBJECT Object, boolean Active)
{
    if ((ActiveObject != nullptr) &&
        (reinterpret_cast<uintptr_t>(Object) == reinterpret_cast<uintptr_t>(ActiveObject)))
    {
        static void (*const SetActive[GO_NUMTYPES])(pGUIOBJECT, boolean) =
        {
            nullptr, nullptr, &GuiBtn::SetActiveButton, nullptr
        };
        static boolean (*const GetActive[GO_NUMTYPES])(pGUIOBJECT) =
        {
            nullptr, nullptr, &GuiBtn::GetActiveButton, nullptr
        };

        if ((SetActive[ActiveObject->Type] != nullptr) &&
            (GetActive[ActiveObject->Type] != nullptr) &&
            (GetActive[ActiveObject->Type](ActiveObject) != Active))
        {
            SetActive[ActiveObject->Type](ActiveObject, Active);
            Gui.Invalidate(ActiveObject);
        }
    }
}

void GuiObj::DrawObjectDefault(pGUIOBJECT Object, pRECT Clip)
{
    if ((Object != nullptr) && (Object->Type < GO_NUMTYPES) && (Clip != nullptr))
    {
        static void (*const DrawDefault[GO_NUMTYPES])(pGUIOBJECT, pRECT) =
        {
            nullptr,
            &GuiWin::DrawDefaultWindow,
            &GuiBtn::DrawDefaultButton,
            &GuiLbl::DrawDefaultLabel
        };

        if (DrawDefault[Object->Type] != nullptr)
            DrawDefault[Object->Type](Object, Clip);
    }
}

void *GuiObj::DestroyObject(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type != GO_UNKNOWN) && (Object->Type < GO_NUMTYPES))
    {
        TGODESTROYEV DestroyEvent = {nullptr};

        SetObjectVisibility(Object, false);

        DestroyEvent.Object = Object;
        Em.PostEvent(ET_GODESTROY, nullptr, &DestroyEvent, sizeof(TGODESTROYEV));
    }
    return nullptr;
}
