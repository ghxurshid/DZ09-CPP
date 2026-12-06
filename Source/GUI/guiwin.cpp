// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2024 - 2020 AJScorp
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
 * GUI window (TWIN) — C++ translation.
 *
 * Design Patterns:
 *   Composite — windows own a child-object list; layer objects are the root
 *   of each display-layer tree.
 *
 *   Z-Order (Strategy) — Topmost windows are pushed to the list tail by
 *   GuiWin_MoveWindowToTop; the insertion policy is encapsulated here.
 *
 * SOLID:
 *   SRP — owns window/layer lifecycle and z-order management only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "guiobject.h"
#include "guiwin.h"

GuiWin& Guiw = GuiWin::GetInstance();

pGUIOBJECT GUILayer[LCDIF_NUMLAYERS];

static boolean GuiWin_MoveWindowToTop(pGUIOBJECT Object)
{
    pDLIST  ChildList  = &reinterpret_cast<pWIN>(Object->Parent)->ChildObjects;
    int32_t CurrentZIndex, NewZIndex = static_cast<int32_t>(ChildList->Count) - 1;
    pDLITEM ObjectItem = DL_FindItemByDataReverse(ChildList, Object, &CurrentZIndex);

    if (!reinterpret_cast<pWIN>(Object)->Topmost)
    {
        pDLITEM tmpDLItem = DL_GetLastItem(ChildList);

        while (tmpDLItem != nullptr)
        {
            pGUIOBJECT tmpObject = static_cast<pGUIOBJECT>(tmpDLItem->Data);

            if ((tmpObject == nullptr) ||
                    !GuiWin::IsWindowObject(tmpObject) ||
                    !reinterpret_cast<pWIN>(tmpObject)->Topmost)
                break;
            tmpDLItem = DL_GetPrevItem(tmpDLItem);
            NewZIndex--;
        }
    }
    if (CurrentZIndex != NewZIndex)
        DL_MoveItemToIndex(ChildList, static_cast<uint32_t>(NewZIndex), ObjectItem);

    return (CurrentZIndex != NewZIndex);
}

void GuiWin::DrawDefaultWindow(pGUIOBJECT Object, pRECT Clip)
{
    pWIN  Win = reinterpret_cast<pWIN>(Object);
    TRECT WinRect;

    if ((Object == nullptr) || !Object->Visible ||
            !IsWindowObject(Object) || (Clip == nullptr)) return;

    WinRect = Object->Position;
    if (Win->Framed)
        Gdi.DrawFrame(Win->Layer, &WinRect, Clip, clWhite);

    CalcClientAreaWindow(Object, &WinRect);

    if (!IsRectCollapsed(&WinRect) && Gdi.ANDRectangles(&WinRect, Clip))
        Gdi.FillRectangle(Win->Layer, WinRect, Win->ForeColor);
}

pGUIOBJECT GuiWin::CreateLayer(TVLINDEX Layer, TRECT Position, TCFORMAT CFormat,
                               uint8_t GlobalAlpha, TCOLOR ForeColor)
{
    if (Layer >= LCDIF_NUMLAYERS) return nullptr;

    if (GUILayer[Layer] == nullptr)
    {
        boolean Result  = false;
        pWIN    LObject = static_cast<pWIN>(malloc(sizeof(TWIN)));

        if (LObject != nullptr)
        {
            memset(LObject, 0x00, sizeof(TWIN));

            NORMALIZEVAL(Position.l, Position.r);
            NORMALIZEVAL(Position.t, Position.b);

            LObject->Head.Position = Gdi.GlobalToLocalRct(&Position, &Position.lt);
            LObject->Head.Enabled  = true;
            LObject->Head.Visible  = false;
            LObject->Head.InheritedEnabled = true;
            LObject->Head.InheritedVisible = true;
            LObject->Layer    = Layer;
            LObject->ForeColor = ForeColor;

            Result = Lcdif.SetupLayer(Layer, Position.lt,
                                      Position.r - Position.l + 1,
                                      Position.b - Position.t + 1,
                                      CFormat, GlobalAlpha, ForeColor);

            if (!Result) free(LObject);
            else
            {
                uint32_t intflags = __disable_interrupts();

                LObject->Head.Type = GO_WINDOW;
                GUILayer[Layer]    = reinterpret_cast<pGUIOBJECT>(LObject);
                __restore_interrupts(intflags);
            }
        }
    }
    return GUILayer[Layer];
}

pGUIOBJECT GuiWin::CreateWindow(pGUIOBJECT Parent, TRECT Position,
                                boolean (*Handler)(pEVENT, pGUIOBJECT),
                                TCOLOR ForeColor, TGOFLAGS Flags)
{
    pWIN    Win;
    boolean Result = false;

    if ((Parent == nullptr) || !IsWindowObject(Parent)) return nullptr;

    Win = static_cast<pWIN>(malloc(sizeof(TWIN)));
    if (Win != nullptr)
    {
        pDLIST ObjectsList = &reinterpret_cast<pWIN>(Parent)->ChildObjects;

        memset(Win, 0x00, sizeof(TWIN));

        NORMALIZEVAL(Position.l, Position.r);
        NORMALIZEVAL(Position.t, Position.b);

        Win->Head.Position = Gdi.LocalToGlobalRct(&Position, &Parent->Position.lt);
        Win->Head.Parent   = Parent;
        Win->Head.Enabled  = (Flags & GF_ENABLED) != 0;
        Win->Head.Visible  = (Flags & GF_VISIBLE) != 0;
        Win->Head.InheritedEnabled = Parent->Enabled && Parent->InheritedEnabled;
        Win->Head.InheritedVisible = Parent->Visible && Parent->InheritedVisible;

        Win->Topmost      = (Flags & GF_TOPMOST) != 0;
        Win->Framed       = (Flags & GF_FRAMED)  != 0;
        Win->Layer        = reinterpret_cast<pWIN>(Parent)->Layer;
        Win->ForeColor    = ForeColor;
        Win->EventHandler = Handler;

        if (Win->Topmost)
        {
            Result = DL_AddItemPtr(ObjectsList, &Win->Head.ListHeader);
        }
        else
        {
            pDLITEM tmpItem = DL_GetLastItem(ObjectsList);

            while (tmpItem != nullptr)
            {
                pGUIOBJECT tmpObject = static_cast<pGUIOBJECT>(tmpItem->Data);

                if ((tmpObject != nullptr) &&
                        (!IsWindowObject(tmpObject) ||
                         !reinterpret_cast<pWIN>(tmpObject)->Topmost))
                {
                    Result = DL_InsertItemAfterPtr(ObjectsList, tmpItem,
                                                   &Win->Head.ListHeader);
                    break;
                }
                tmpItem = DL_GetPrevItem(tmpItem);
            }
            if (tmpItem == nullptr)
                Result = DL_AddItemAtIndexPtr(ObjectsList, 0, &Win->Head.ListHeader);
        }

        if (Result)
        {
            Win->Head.Type = GO_WINDOW;
            if (Win->Head.Visible && Win->Head.InheritedVisible)
                Gui.Invalidate(reinterpret_cast<pGUIOBJECT>(Win));
        }
        else
        {
            free(Win);
            Win = nullptr;
        }
    }
    return reinterpret_cast<pGUIOBJECT>(Win);
}

void GuiWin::DestroyWindow(pGUIOBJECT Object)
{
    (void)Object;
}

boolean GuiWin::IsLayerObject(pGUIOBJECT Object)
{
    uint32_t i;

    if ((Object != nullptr) && IsWindowObject(Object))
        for (i = 0; i < LCDIF_NUMLAYERS; i++)
            if (reinterpret_cast<uintptr_t>(Object) ==
                reinterpret_cast<uintptr_t>(GUILayer[i]))
                return true;

    return false;
}

boolean GuiWin::IsWindowObject(pGUIOBJECT Object)
{
    return ((Object != nullptr) && (Object->Type == GO_WINDOW));
}

int32_t GuiWin::GetWindowZIndex(pGUIOBJECT Win)
{
    int32_t ZL = -1;

    if ((Win != nullptr) && IsWindowObject(Win) &&
            (reinterpret_cast<pWIN>(Win)->Layer < LCDIF_NUMLAYERS) &&
            (GUILayer[reinterpret_cast<pWIN>(Win)->Layer] != nullptr))
    {
        DL_FindItemByData(
            &reinterpret_cast<pWIN>(GUILayer[reinterpret_cast<pWIN>(Win)->Layer])->ChildObjects,
            Win, &ZL);
    }
    return ZL;
}

pGUIOBJECT GuiWin::GetTopWindow(pGUIOBJECT Parent, boolean Topmost, pDLITEM *ObjectItem)
{
    pGUIOBJECT Result = nullptr;

    if ((Parent != nullptr) && IsWindowObject(Parent))
    {
        pGUIOBJECT Object;
        pDLITEM    tmpDLItem;

        tmpDLItem = DL_GetLastItem(&reinterpret_cast<pWIN>(Parent)->ChildObjects);
        if (Topmost)
        {
            Object = (tmpDLItem == nullptr) ?
                     nullptr : static_cast<pGUIOBJECT>(tmpDLItem->Data);
            Result = ((Object != nullptr) &&
                      IsWindowObject(Object) &&
                      reinterpret_cast<pWIN>(Object)->Topmost) ? Object : nullptr;
            if (ObjectItem != nullptr)
                *ObjectItem = (Result != nullptr) ? tmpDLItem : nullptr;
        }
        else
        {
            while (tmpDLItem != nullptr)
            {
                Object = static_cast<pGUIOBJECT>(tmpDLItem->Data);
                if (Object != nullptr)
                {
                    if (!IsWindowObject(Object)) break;
                    if (!reinterpret_cast<pWIN>(Object)->Topmost)
                    {
                        Result = Object;
                        if (ObjectItem != nullptr) *ObjectItem = tmpDLItem;
                        break;
                    }
                }
                tmpDLItem = DL_GetPrevItem(tmpDLItem);
            }
        }
    }
    return Result;
}

pGUIOBJECT GuiWin::MoveWindowTreeToTop(pGUIOBJECT Object)
{
    pGUIOBJECT ObjectToInvalidate = nullptr;

    if ((Object != nullptr) &&
            IsWindowObject(Object) && !IsLayerObject(Object))
    {
        while (Object->Parent != nullptr)
        {
            if (GuiWin_MoveWindowToTop(Object) &&
                    Object->Visible && Object->InheritedVisible)
                ObjectToInvalidate = Object;

            Object = Object->Parent;
        }
    }
    return ObjectToInvalidate;
}

void GuiWin::CalcClientAreaWindow(pGUIOBJECT Object, pRECT ClientArea)
{
    if ((Object != nullptr) && (ClientArea != nullptr))
    {
        if (reinterpret_cast<pWIN>(Object)->Framed)
        {
            ClientArea->l = static_cast<int16_t>(Object->Position.l + 1);
            ClientArea->t = static_cast<int16_t>(Object->Position.t + 1);
            ClientArea->r = static_cast<int16_t>(Object->Position.r - 1);
            ClientArea->b = static_cast<int16_t>(Object->Position.b - 1);
        }
        else *ClientArea = Object->Position;
    }
}
