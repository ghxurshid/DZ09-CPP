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
 * GUI subsystem — C++ translation.
 *
 * Design Patterns:
 *   Observer — pen events (press/release/move) are dispatched from the event
 *   queue to the GUI subsystem which locates the hit object and calls its
 *   registered handler callbacks.
 *
 *   Composite — the GUI object tree (layers → windows → child objects) is
 *   traversed recursively for hit-testing and invalidation.
 *
 *   Template Method — OnPaintHandler orchestrates a fixed update sequence
 *   (compute dirty region → walk child tree → call draw callbacks).
 *
 * SOLID:
 *   SRP — owns event dispatch and paint invalidation only; drawing is
 *   delegated to per-object Draw callbacks.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gui.h"

GUI& Gui = GUI::GetInstance();

static boolean GUILocked;

static boolean Gui_IsObjectVisibleAcrossParents(pPAINTEV PEvent)
{
    boolean    IsStillVisible = false;
    pGUIOBJECT Object;

    if ((PEvent != nullptr) && ((Object = PEvent->Object) != nullptr))
    {
        if (Object->Parent == nullptr)
        {
            /* In case of layer */
            IsStillVisible = Gdi.ANDRectangles(&PEvent->UpdateRect, &Object->Position) &&
                             ((Object->Parent != nullptr) || GuiWin::IsWindowObject(Object));
        }
        else IsStillVisible = true;

        while (IsStillVisible && (Object->Parent != nullptr))
        {
            TRECT ObjectPosition = Guio.CalculateClientArea(Object->Parent);

            IsStillVisible = Gdi.ANDRectangles(&PEvent->UpdateRect, &ObjectPosition) &&
                             GuiWin::IsWindowObject(Object->Parent);
            Object = Object->Parent;
        }
    }
    return IsStillVisible;
}

static boolean Gui_SubTopChildObjectsFromRegion(pDLIST Region, pGUIOBJECT Object)
{
    if (Object->Parent != nullptr)
    {
        pDLIST  ChildList = &reinterpret_cast<pWIN>(Object->Parent)->ChildObjects;
        pDLITEM tmpDLItem = DL_GetLastItem(ChildList);

        while ((tmpDLItem != nullptr) && DL_GetItemsCount(Region))
        {
            pGUIOBJECT tmpObject = static_cast<pGUIOBJECT>(tmpDLItem->Data);

            if (reinterpret_cast<uintptr_t>(tmpObject) == reinterpret_cast<uintptr_t>(Object)) break;

            if ((tmpObject != nullptr) && tmpObject->Visible)
            {
                if (!Gdi.SUBRectFromRegion(Region, &tmpObject->Position)) break;
            }
            tmpDLItem = DL_GetPrevItem(tmpDLItem);
        }
    }
    return DL_GetItemsCount(Region) != 0;
}

static void Gui_UpdateObjectByRegion(pDLIST Region, pGUIOBJECT Object, pRECT Clip)
{
    pDLITEM  tmpItem = DL_GetFirstItem(Region);
    TVLINDEX Layer;

    Layer = GuiWin::IsWindowObject(Object) ?
            reinterpret_cast<pWIN>(Object)->Layer :
            reinterpret_cast<pWIN>(Object->Parent)->Layer;

    while (tmpItem != nullptr)
    {
        if (tmpItem->Data != nullptr)
        {
            TRECT UpdateRect = static_cast<pRECTITEM>(tmpItem->Data)->Rct;

            if (Gdi.ANDRectangles(&UpdateRect, Clip))
            {
                if (Object->OnPaint != nullptr) Object->OnPaint(Object, &UpdateRect);
                else Guio.DrawObjectDefault(Object, &UpdateRect);

                UpdateRect = Gdi.LocalToGlobalRct(&UpdateRect, &LCDScreen.VLayer[Layer].LayerOffset);
                UpdateRect = Gdi.GlobalToLocalRct(&UpdateRect, &LCDScreen.ScreenOffset);
                Lcdif.UpdateRectangle(UpdateRect);
            }
        }
        tmpItem = DL_GetNextItem(tmpItem);
    }
}

static boolean Gui_UpdateChildTree(pDLIST Region, pGUIOBJECT Object, pRECT Clip)
{
    pDLITEM    tmpItem = DL_GetLastItem(&reinterpret_cast<pWIN>(Object)->ChildObjects);
    pGUIOBJECT tmpObject;
    TRECT      tmpWinRect = Guio.CalculateClientArea(Object);

    while ((tmpItem != nullptr) && ((tmpObject = static_cast<pGUIOBJECT>(tmpItem->Data)) != nullptr))
    {
        TRECT tmpObjectRect = tmpObject->Position;

        if ((tmpObject->Visible) && Gdi.ANDRectangles(&tmpObjectRect, &tmpWinRect))
        {
            if (GuiWin::IsWindowObject(tmpObject))
            {
                if (!Gui_UpdateChildTree(Region, tmpObject, &tmpObjectRect)) break;
            }
            else Gui_UpdateObjectByRegion(Region, tmpObject, &tmpObjectRect);
            Gdi.SUBRectFromRegion(Region, &tmpObjectRect);
        }
        if (!DL_GetItemsCount(Region)) break;
        tmpItem = DL_GetPrevItem(tmpItem);
    }
    Gui_UpdateObjectByRegion(Region, Object, Clip);

    return DL_GetItemsCount(Region) != 0;
}

static void *Gui_DestroySingleObject(pGUIOBJECT Object)
{
    uint32_t intflags;

    if (Object->Parent != nullptr)
    {
        pDLIST  ChildList = &reinterpret_cast<pWIN>(Object->Parent)->ChildObjects;
        pDLITEM tmpItem = DL_FindItemByData(ChildList, Object, nullptr);

        if (tmpItem != nullptr)
        {
            static void (*const DestroyObject[GO_NUMTYPES])(pGUIOBJECT) =
            {
                nullptr,
                &GuiWin::DestroyWindow,
                &GuiBtn::DestroyButton,
                &GuiLbl::DestroyLabel
            };

            if (Object->OnDestroy != nullptr) Object->OnDestroy(Object);
            if (DestroyObject[Object->Type] != nullptr)
                DestroyObject[Object->Type](Object);

            intflags = __disable_interrupts();
            DL_DeleteItem(ChildList, tmpItem);
            __secure_memset(Object, 0x00, sizeof(TGUIOBJECT));
            Object = nullptr;

            __restore_interrupts(intflags);
        }
    }
    else if (GuiWin::IsWindowObject(Object))
    {
        TVLINDEX LayerIndex = reinterpret_cast<pWIN>(Object)->Layer;

        if (LayerIndex < LCDIF_NUMLAYERS)
        {
            Guio.SetObjectVisibility(Object, false);

            if (Object->OnDestroy != nullptr) Object->OnDestroy(Object);

            intflags = __disable_interrupts();
            Lcdif.SetupLayer(LayerIndex, Point(0, 0), 0, 0, CF_8IDX, 0, 0);
            __secure_memset(Object, 0x00, sizeof(TGUIOBJECT));
            free(Object);
            GUILayer[LayerIndex] = Object = nullptr;

            __restore_interrupts(intflags);
        }
    }
    return Object;
}

static void Gui_DestroyChildTree(pGUIOBJECT Object)
{
    pDLIST  ChildList = &reinterpret_cast<pWIN>(Object)->ChildObjects;
    pDLITEM tmpItem;
    static void (*const DestroyObject[GO_NUMTYPES])(pGUIOBJECT) =
    {
        nullptr,
        &GuiWin::DestroyWindow,
        &GuiBtn::DestroyButton,
        &GuiLbl::DestroyLabel
    };

    while ((tmpItem = DL_GetLastItem(ChildList)) != nullptr)
    {
        pGUIOBJECT tmpObject = static_cast<pGUIOBJECT>(tmpItem->Data);
        uint32_t   intflags;

        if (GuiWin::IsWindowObject(tmpObject)) Gui_DestroyChildTree(tmpObject);

        if (tmpObject->OnDestroy != nullptr) tmpObject->OnDestroy(tmpObject);
        if (DestroyObject[Object->Type] != nullptr)
            DestroyObject[Object->Type](Object);

        intflags = __disable_interrupts();
        DL_DeleteLastItem(ChildList);
        __secure_memset(tmpObject, 0x00, sizeof(TGUIOBJECT));

        __restore_interrupts(intflags);
    }
}

void GUI::SetLockState(boolean Locked)
{
    GUILocked = Locked;
}

boolean GUI::IsLocked()
{
    return GUILocked;
}

boolean GUI::Initialize()
{
    boolean Result;

    DebugPrint("GUI subsystem initialization:\r\n");

    GUILocked = true;

    Fm.Initialize();

    DebugPrint(" LCD interface initialization...");
    Result = Lcdif.Initialize();

    BL_Initialize();

    if (Result)
    {
        TSDRV_Initialize();

        Lcdif.UpdateRectangleBlocked(&LCDScreen.ScreenRgn);
        Usc.Pause_us(LCD_REDRAWTIME);
    }
    else DebugPrint("GUI initialization failed!\r\n");

    return Result;
}

void GUI::Invalidate(pGUIOBJECT Object)
{
    TPAINTEV PaintEvent = {nullptr, {{0, 0, 0, 0}}};

    if ((Object != nullptr) && Object->InheritedVisible)
    {
        PaintEvent.Object     = Object;
        PaintEvent.UpdateRect = Object->Position;

        if (Gui_IsObjectVisibleAcrossParents(&PaintEvent))
            Em.PostEvent(ET_ONPAINT, nullptr, &PaintEvent, sizeof(TPAINTEV));
    }
}

void GUI::InvalidateArea(pGUIOBJECT Object, pRECT Rct)
{
    TPAINTEV PaintEvent = {nullptr, {{0, 0, 0, 0}}};

    if ((Object != nullptr) && Object->InheritedVisible && (Rct != nullptr))
    {
        PaintEvent.Object = Object;

        if (Object->Parent != nullptr)
            PaintEvent.UpdateRect = Gdi.LocalToGlobalRct(Rct, &Object->Parent->Position.lt);
        else if (Lcdif.IsLayerInitialized(reinterpret_cast<pWIN>(Object)->Layer) && Object->Visible)
            PaintEvent.UpdateRect = *Rct;
        else return;

        NORMALIZEVAL(PaintEvent.UpdateRect.l, PaintEvent.UpdateRect.r);
        NORMALIZEVAL(PaintEvent.UpdateRect.t, PaintEvent.UpdateRect.b);

        if (Gui_IsObjectVisibleAcrossParents(&PaintEvent))
            Em.PostEvent(ET_ONPAINT, nullptr, &PaintEvent, sizeof(TPAINTEV));
    }
}

void GUI::OnPaintHandler(pPAINTEV Event)
{
    if ((Event != nullptr) &&
            (GuiWin::IsWindowObject(Event->Object) || (Event->Object->Parent != nullptr)))
    {
        TVLINDEX Layer = GuiWin::IsWindowObject(Event->Object) ?
                         reinterpret_cast<pWIN>(Event->Object)->Layer :
                         reinterpret_cast<pWIN>(Event->Object->Parent)->Layer;

        if ((GUILayer[Layer] != nullptr) &&
                Gdi.ANDRectangles(&Event->UpdateRect, &LCDScreen.VLayer[Layer].LayerRgn))
        {
            pDLIST    UpdateRgn = DL_Create();
            pRECTITEM SeedRect  = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));

            if ((UpdateRgn != nullptr) && (SeedRect != nullptr) &&
                    DL_AddItemPtr(UpdateRgn, &SeedRect->ListHeader))
            {
                pGUIOBJECT tmpObject;

                SeedRect->Rct = Event->UpdateRect;

                if (Event->Object->Parent != nullptr)
                {
                    tmpObject = Event->Object;
                    while (tmpObject->Parent != nullptr)
                    {
                        if (!Gui_SubTopChildObjectsFromRegion(UpdateRgn, tmpObject)) break;
                        tmpObject = tmpObject->Parent;
                    }
                }

                if (DL_GetItemsCount(UpdateRgn))
                {
                    if (GuiWin::IsWindowObject(Event->Object))
                    {
                        if (Event->Object->Visible)
                        {
                            Gui_UpdateChildTree(UpdateRgn, Event->Object,
                                                &Event->Object->Position);
                        }
                        else if (Event->Object->Parent != nullptr)
                        {
                            Gui_UpdateChildTree(UpdateRgn, Event->Object->Parent,
                                                &Event->Object->Position);
                        }
                    }
                    else if (Event->Object->Parent != nullptr)
                    {
                        if (Event->Object->Visible)
                            Gui_UpdateObjectByRegion(UpdateRgn, Event->Object,
                                                     &Event->Object->Position);
                        else
                        {
                            Gui_UpdateChildTree(UpdateRgn, Event->Object->Parent,
                                                &Event->Object->Position);
                        }
                    }
                }
            }
            else free(SeedRect);

            DL_Delete(UpdateRgn, false);
        }
    }
}

void GUI::OnPenPressHandler(pEVENT Event)
{
    if (!GUILocked && (Guio.GetObjectActive() == nullptr))
    {
        pPENEVENT  PenEvent   = reinterpret_cast<pPENEVENT>(Event->Param);
        pGUIOBJECT RootParent;
        pGUIOBJECT Object = Guio.GetObjectFromPoint(&PenEvent->PXY, &RootParent);

        if (Object != nullptr)
        {
            TVLINDEX   Layer = reinterpret_cast<pWIN>(RootParent)->Layer;
            TPOINT     OnPressXY;
            pGUIOBJECT ParentToInvalidate = GuiWin::MoveWindowTreeToTop(
                GuiWin::IsWindowObject(Object) ? Object : Object->Parent);

            if ((Object->Enabled) && (Object->InheritedEnabled))
            {
                PenEvent->PXY = Gdi.ScreenToLayerPt(Layer, &PenEvent->PXY);
                OnPressXY = Gdi.GlobalToLocalPt(&PenEvent->PXY, &Object->Position.lt);

                Guio.SetObjectActive(Object, ParentToInvalidate == nullptr);
                if (Object->OnPress != nullptr) Object->OnPress(Object, &OnPressXY);
            }
            Invalidate(ParentToInvalidate);
        }
        else Guio.SetObjectActive(nullptr, true);
    }
    BL_RestartBacklightTimer(false);
}

void GUI::OnPenReleaseHandler(pEVENT Event)
{
    pGUIOBJECT Object;

    if (!GUILocked && ((Object = Guio.GetObjectActive()) != nullptr))
        do
        {
            pPENEVENT PenEvent = reinterpret_cast<pPENEVENT>(Event->Param);
            TVLINDEX  Layer;
            TPOINT    OnReleaseXY;

            if (GuiWin::IsWindowObject(Object))   Layer = reinterpret_cast<pWIN>(Object)->Layer;
            else if (Object->Parent != nullptr)   Layer = reinterpret_cast<pWIN>(Object->Parent)->Layer;
            else
            {
                Guio.SetObjectActive(nullptr, true);
                break;
            }

            Guio.SetObjectActive(nullptr, true);

            if ((Object->Enabled) && (Object->InheritedEnabled))
            {
                PenEvent->PXY = Gdi.ScreenToLayerPt(Layer, &PenEvent->PXY);
                OnReleaseXY   = Gdi.GlobalToLocalPt(&PenEvent->PXY, &Object->Position.lt);

                if ((Object->OnClick != nullptr) &&
                        (IsPointInRect(&PenEvent->PXY, &Object->Position)))
                    Object->OnClick(Object, &OnReleaseXY);
                if (Object->OnRelease != nullptr) Object->OnRelease(Object, &OnReleaseXY);
            }
        }
        while (0);
    BL_RestartBacklightTimer(true);
}

void GUI::OnPenMoveHandler(pEVENT Event)
{
    pGUIOBJECT Object;

    if (!GUILocked && ((Object = Guio.GetObjectActive()) != nullptr))
    {
        pPENEVENT PenEvent = reinterpret_cast<pPENEVENT>(Event->Param);
        TVLINDEX  Layer;
        TPOINT    OnMoveXY;

        if (GuiWin::IsWindowObject(Object))   Layer = reinterpret_cast<pWIN>(Object)->Layer;
        else if (Object->Parent != nullptr)   Layer = reinterpret_cast<pWIN>(Object->Parent)->Layer;
        else
        {
            Guio.SetObjectActive(nullptr, true);
            return;
        }

        if ((Object->Enabled) && (Object->InheritedEnabled))
        {
            PenEvent->PXY = Gdi.ScreenToLayerPt(Layer, &PenEvent->PXY);
            OnMoveXY      = Gdi.GlobalToLocalPt(&PenEvent->PXY, &Object->Position.lt);

            if (Object->OnMove != nullptr) Object->OnMove(Object, &OnMoveXY);
            Guio.UpdateActiveState(Object, IsPointInRect(&PenEvent->PXY, &Object->Position));
        }
    }
    BL_RestartBacklightTimer(false);
}

void GUI::OnDestroyHandler(pGODESTROYEV Event)
{
    if ((Event != nullptr) && (Event->Object != nullptr))
    {
        pGUIOBJECT Object = static_cast<pGUIOBJECT>(Event->Object);

        if (GuiWin::IsWindowObject(Object)) Gui_DestroyChildTree(Object);
        Gui_DestroySingleObject(Object);
    }
}
