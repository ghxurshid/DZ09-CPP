// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
 * PwrKey — see pwrkey.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "pwrkey.h"

PwrKey& Pwk = PwrKey::GetInstance();

pPWRKEYHANDLER PwrKey::PressList  [PWK_MAX_SUBSCRIBERS] = { nullptr };
pPWRKEYHANDLER PwrKey::ReleaseList[PWK_MAX_SUBSCRIBERS] = { nullptr };

void PwrKey::Initialize()
{
    for (uint32_t i = 0; i < PWK_MAX_SUBSCRIBERS; i++)
    {
        PressList[i]   = nullptr;
        ReleaseList[i] = nullptr;
    }
    Pmu.SetPWRKEYHandler(&PwrKey::OnPmuPwrKey);
}

boolean PwrKey::Add(pPWRKEYHANDLER *List, pPWRKEYHANDLER Handler)
{
    if (Handler == nullptr) return false;

    int32_t Free = -1;

    for (uint32_t i = 0; i < PWK_MAX_SUBSCRIBERS; i++)
    {
        if (List[i] == Handler) return true;                /* idempotent */
        if ((List[i] == nullptr) && (Free < 0)) Free = static_cast<int32_t>(i);
    }

    if (Free < 0)
    {
        DebugPrint("PwrKey: subscriber list full, handler dropped\r\n");
        return false;
    }

    List[Free] = Handler;
    return true;
}

void PwrKey::Remove(pPWRKEYHANDLER *List, pPWRKEYHANDLER Handler)
{
    if (Handler == nullptr) return;

    for (uint32_t i = 0; i < PWK_MAX_SUBSCRIBERS; i++)
        if (List[i] == Handler) List[i] = nullptr;
}

boolean PwrKey::AddOnPress  (pPWRKEYHANDLER Handler) { return Add(PressList,   Handler); }
boolean PwrKey::AddOnRelease(pPWRKEYHANDLER Handler) { return Add(ReleaseList, Handler); }

void PwrKey::RemoveOnPress  (pPWRKEYHANDLER Handler) { Remove(PressList,   Handler); }
void PwrKey::RemoveOnRelease(pPWRKEYHANDLER Handler) { Remove(ReleaseList, Handler); }

void PwrKey::ProcessEvent(TPWREVKIND Kind)
{
    /* Default behavior: wake the backlight on any edge so the user can
     * see the screen come back. Subscribers run after, in order. */
    BL_RestartBacklightTimer(true);

    const pPWRKEYHANDLER *List = (Kind == PEK_PRESS) ? PressList : ReleaseList;

    /* A handler may unsubscribe itself (or another) while we iterate, so
     * re-read the slot rather than caching the list. */
    for (uint32_t i = 0; i < PWK_MAX_SUBSCRIBERS; i++)
        if (List[i] != nullptr) List[i]();
}

void PwrKey::OnPmuPwrKey(boolean Pressed)
{
    /* Runs in IRQ context — only post an event, do not call into GUI/heap
     * paths beyond what Em.PostEvent itself does. */
    const TPWREVKIND Kind = Pressed ? PEK_PRESS : PEK_RELEASE;
    Em.PostEvent(ET_PWRKEY, nullptr, const_cast<TPWREVKIND *>(&Kind), sizeof(Kind));
}
