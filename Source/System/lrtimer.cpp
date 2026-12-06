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
 * Low-Resolution Timer Manager — C++ translation.
 *
 * Design Patterns:
 *   Active Object — timers are managed in a sorted intrusive list.  The
 *   hardware GPT fires at LRTMR_FREQUENCY (100 Hz); the ISR walks the list
 *   and posts ET_ONTIMER events or calls direct callbacks.
 *
 *   Strategy — TF_DIRECT flag selects in-ISR callback vs. event-queue
 *   dispatch, letting callers choose latency vs. safety trade-off.
 *
 * SOLID:
 *   SRP — owns timer lifecycle (create/start/stop/destroy/setInterval).
 *   OCP — new timer behaviours added via TMRFLAGS without touching core.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "lrtimer.h"

#define LRTMININTERVAL  (1000000 / LRTMR_FREQUENCY)

LRT& Lrt = LRT::GetInstance();

pDLIST TimersList = nullptr;

/* ---- GPT interrupt handler (called from hardware ISR) -------------------- */

void LRT::GPTHandler()
{
    if (TimersList == nullptr) return;

    pDLITEM tmrItem = DL_GetFirstItem(TimersList);

    while (tmrItem != nullptr)
    {
        pTIMER tmpLRT = static_cast<pTIMER>(tmrItem->Data);

        if (tmpLRT != nullptr)
        {
            if (tmpLRT->Flags & TF_ENABLED)
            {
                uint32_t CurrTicks  = Usc.GetCurrentTicks();
                uint32_t DeltaTicks = CurrTicks - tmpLRT->StartTicks;

                if (DeltaTicks >= tmpLRT->Interval)
                {
                    if (tmpLRT->Handler != nullptr)
                    {
                        if (tmpLRT->Flags & TF_DIRECT)
                        {
                            tmpLRT->Handler(tmpLRT);
                            /* Handler may have called LRT_Destroy — check node */
                            if (static_cast<volatile void *>(tmrItem->Data) == nullptr)
                            {
                                pDLITEM tmpItem = tmrItem;
                                tmrItem = DL_GetNextItem(tmpItem);
                                DL_DeleteItem(TimersList, tmpItem);
                                continue;
                            }
                        }
                        else
                        {
                            Em.PostEvent(ET_ONTIMER, nullptr, &tmpLRT, sizeof(pTIMER));
                        }
                    }
                    if (tmpLRT->Flags & TF_AUTOREPEAT)
                    {
                        tmpLRT->StartTicks = CurrTicks;
                    }
                    else
                    {
                        pDLITEM tmpItem = DL_GetNextItem(tmrItem);
                        tmpLRT->Flags = static_cast<TMRFLAGS>(tmpLRT->Flags & ~TF_ENABLED);
                        DL_MoveItemToIndex(TimersList, TimersList->Count, tmrItem);
                        tmrItem = tmpItem;
                        continue;
                    }
                }
            }
            else break;  /* Non-enabled timers are kept at the tail */
        }
        else
        {
            pDLITEM tmpItem = tmrItem;
            tmrItem = DL_GetNextItem(tmpItem);
            DL_DeleteItem(TimersList, tmpItem);
            continue;
        }
        tmrItem = DL_GetNextItem(tmrItem);
    }
}

/* ---- public API ---------------------------------------------------------- */

boolean LRT::Initialize()
{
    Gpt.InitializeTimers();

    if (TimersList == nullptr) TimersList = DL_Create();
    if (TimersList != nullptr)
    {
        if (Gpt.SetupTimer(LRTMRHWTIMER, LRTMR_FREQUENCY, true, GPTHandler, true) &&
            Gpt.StartTimer(LRTMRHWTIMER))
            return true;
        Gpt.SetupTimer(LRTMRHWTIMER, 0, false, nullptr, false);
    }
    TimersList = DL_Delete(TimersList, false);
    return false;
}

pTIMER LRT::Create(uint32_t Interval, void (*Handler)(pTIMER), TMRFLAGS Flags)
{
    pTIMER tmpTimer = nullptr;

    if (Interval && (TimersList != nullptr))
    {
        Interval *= 1000;
        if (Interval < LRTMININTERVAL) Interval = LRTMININTERVAL;

        tmpTimer = static_cast<pTIMER>(malloc(sizeof(TTIMER)));
        if (tmpTimer != nullptr)
        {
            tmpTimer->Flags      = Flags;
            tmpTimer->Interval   = Interval;
            tmpTimer->StartTicks = Usc.GetCurrentTicks();
            tmpTimer->Handler    = Handler;

            uint32_t insertIdx = (Flags & TF_ENABLED) ? 0 : TimersList->Count;
            if (!DL_AddItemAtIndexPtr(TimersList, insertIdx, &tmpTimer->ListHeader))
            {
                free(tmpTimer);
                tmpTimer = nullptr;
            }
        }
    }
    return tmpTimer;
}

boolean LRT::Destroy(pTIMER Timer)
{
    if ((Timer != nullptr) &&
        (DL_GetItemIndex(TimersList, &Timer->ListHeader) != -1))
    {
        uint32_t intflags = __disable_interrupts();

        __secure_memset(&Timer->Flags, 0x00, sizeof(TTIMER) - offsetof(TTIMER, Flags));

        if (__is_in_isr_mode())
        {
            /* Deferred removal — LRT_GPTHandler cleans up null-Data nodes */
            Timer->ListHeader.Data = nullptr;
            DL_MoveItemToIndex(TimersList, 0, &Timer->ListHeader);
        }
        else
        {
            DL_DeleteItem(TimersList, &Timer->ListHeader);
        }
        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean LRT::Start(pTIMER Timer)
{
    if (Timer != nullptr)
    {
        uint32_t iflags = __disable_interrupts();
        if (Timer->Flags & TF_ENABLED) Timer->Flags = static_cast<TMRFLAGS>(Timer->Flags & ~TF_ENABLED);
        Timer->StartTicks = Usc.GetCurrentTicks();
        Timer->Flags = static_cast<TMRFLAGS>(Timer->Flags | TF_ENABLED);
        DL_MoveItemToIndex(TimersList, 0, &Timer->ListHeader);
        __restore_interrupts(iflags);
        return true;
    }
    return false;
}

boolean LRT::Stop(pTIMER Timer)
{
    if (Timer != nullptr)
    {
        if (Timer->Flags & TF_ENABLED)
        {
            uint32_t iflags = __disable_interrupts();
            Timer->Flags = static_cast<TMRFLAGS>(Timer->Flags & ~TF_ENABLED);
            DL_MoveItemToIndex(TimersList, TimersList->Count, &Timer->ListHeader);
            __restore_interrupts(iflags);
        }
        return true;
    }
    return false;
}

boolean LRT::SetMode(pTIMER Timer, TMRFLAGS Flags)
{
    if (Timer != nullptr)
    {
        uint32_t iflags = __disable_interrupts();
        if ((Timer->Flags ^ Flags) & TF_ENABLED)
            DL_MoveItemToIndex(TimersList,
                               (Flags & TF_ENABLED) ? 0 : TimersList->Count,
                               &Timer->ListHeader);
        Timer->Flags = Flags;
        if (Flags & TF_ENABLED) Timer->StartTicks = Usc.GetCurrentTicks();
        __restore_interrupts(iflags);
        return true;
    }
    return false;
}

boolean LRT::SetInterval(pTIMER Timer, uint32_t Interval)
{
    if (Timer != nullptr)
    {
        uint32_t iflags = __disable_interrupts();
        Timer->Interval = 1000u * Interval;
        if (Timer->Flags & TF_ENABLED) Timer->StartTicks = Usc.GetCurrentTicks();
        __restore_interrupts(iflags);
        return true;
    }
    return false;
}
