// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2025 - 2019 AJScorp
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
 * Event Manager — C++ translation.
 *
 * Design Patterns:
 *   Observer / Event Queue — events are posted asynchronously into a queue
 *   and processed in the main loop (EM_ProcessEvents).  The GUI, touch
 *   driver, and timer subsystems are the publishers; the GUI dispatch
 *   functions are the subscribers.
 *
 *   The event queue is backed by the intrusive DList, keeping every event
 *   allocation within the TLSF heap.
 *
 * SOLID:
 *   SRP — this module owns the event queue lifecycle and dispatch only.
 *   OCP — new event types are added via the TEVTYPE enum + a new case in
 *          EM_ProcessEvents without modifying existing dispatch logic.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "evmngr.h"

EM& Em = EM::GetInstance();

static pDLIST EventsList = nullptr;

pEVENT EM::GetTopEvent()
{
    pDLITEM tmpItem = DL_GetFirstItem(EventsList);
    return (tmpItem != nullptr) ? static_cast<pEVENT>(tmpItem->Data) : nullptr;
}

boolean EM::Initialize()
{
    if (EventsList == nullptr) EventsList = DL_Create();
    return (EventsList != nullptr);
}

boolean EM::PostEvent(TEVTYPE Type, void *Object, void *Param, uint32_t ParamSz)
{
    if (Param == nullptr) ParamSz = 0;

    pEVENT tmpEvent = static_cast<pEVENT>(malloc(sizeof(TEVENT) + ParamSz));
    if (tmpEvent != nullptr)
    {
        tmpEvent->Event   = Type;
        tmpEvent->Object  = Object;
        tmpEvent->ParamSz = ParamSz;
        if (Param != nullptr) memcpy(tmpEvent->Param, Param, ParamSz);
        if (DL_AddItemPtr(EventsList, &tmpEvent->ListHeader)) return true;
        else free(tmpEvent);
    }
    return false;
}

void EM::ProcessEvents()
{
    pEVENT tmpEvent;

    while ((tmpEvent = GetTopEvent()) != nullptr)
    {
        DL_ExcludeItem(EventsList, &tmpEvent->ListHeader);

        switch (tmpEvent->Event)
        {
        case ET_PENPRESS:
            if (tmpEvent->ParamSz == sizeof(TPENEVENT))
                Gui.OnPenPressHandler(tmpEvent);
            break;

        case ET_PENRELEASE:
            if (tmpEvent->ParamSz == sizeof(TPENEVENT))
                Gui.OnPenReleaseHandler(tmpEvent);
            break;

        case ET_PENMOVE:
            if (tmpEvent->ParamSz == sizeof(TPENEVENT))
                Gui.OnPenMoveHandler(tmpEvent);
            break;

        case ET_ONPAINT:
            if (tmpEvent->ParamSz == sizeof(TPAINTEV))
                Gui.OnPaintHandler(reinterpret_cast<pPAINTEV>(tmpEvent->Param));
            break;

        case ET_GODESTROY:
            if (tmpEvent->ParamSz == sizeof(TGODESTROYEV))
                Gui.OnDestroyHandler(reinterpret_cast<pGODESTROYEV>(tmpEvent->Param));
            break;

        case ET_PWRKEY:
            if (tmpEvent->ParamSz == sizeof(TPWREVKIND))
                Pwk.ProcessEvent(*reinterpret_cast<TPWREVKIND *>(tmpEvent->Param));
            break;

        case ET_ONTIMER:
            if (tmpEvent->ParamSz == sizeof(pTIMER))
            {
                pTIMER EvTimer = *reinterpret_cast<pTIMER *>(tmpEvent->Param);
                if (EvTimer->Handler != nullptr) EvTimer->Handler(EvTimer);
            }
            break;

        default:
            break;
        }
        free(tmpEvent);
    }
}
