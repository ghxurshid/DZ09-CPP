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
 * Anim — see anim.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "anim.h"

Anim& An = Anim::GetInstance();

Anim::TANIMSLOT Anim::Slots[ANIM_MAX]      = {};
pTIMER          Anim::TickTimer            = nullptr;
int32_t         Anim::ActiveCount          = 0;

void Anim::Initialize()
{
    if (TickTimer == nullptr)
    {
        TickTimer = Lrt.Create(ANIM_TICK_MS, &Anim::OnTick,
                               static_cast<TMRFLAGS>(TF_AUTOREPEAT));
        /* Timer remains stopped until first Start(). */
    }
}

uint32_t Anim::NowMs()
{
    return Usc.GetCurrentTicks() / 1000u;   /* µs → ms */
}

int32_t Anim::Start(int32_t From, int32_t To, uint32_t DurationMs,
                    pANIMSETTER Setter, void *Ctx,
                    pANIMEASING Easing, pANIMDONE OnDone)
{
    if ((Setter == nullptr) || (DurationMs == 0)) return 0;

    /* Find a free slot. */
    int32_t Idx = -1;
    for (int32_t i = 0; i < ANIM_MAX; ++i)
    {
        if (!Slots[i].Active) { Idx = i; break; }
    }
    if (Idx < 0) return 0;

    Slots[Idx].Active     = true;
    Slots[Idx].From       = From;
    Slots[Idx].To         = To;
    Slots[Idx].StartMs    = NowMs();
    Slots[Idx].DurationMs = DurationMs;
    Slots[Idx].Setter     = Setter;
    Slots[Idx].Ctx        = Ctx;
    Slots[Idx].Easing     = (Easing != nullptr) ? Easing : &Anim::EaseLinear;
    Slots[Idx].OnDone     = OnDone;

    if ((++ActiveCount == 1) && (TickTimer != nullptr)) Lrt.Start(TickTimer);

    /* Fire setter once with the start value so callers see immediate motion. */
    Setter(From, Ctx);

    return Idx + 1;     /* handles are 1-based so 0 means "none" */
}

void Anim::Stop(int32_t Handle)
{
    if ((Handle < 1) || (Handle > ANIM_MAX)) return;
    const int32_t i = Handle - 1;
    if (!Slots[i].Active) return;

    Slots[i].Active = false;
    if ((--ActiveCount <= 0) && (TickTimer != nullptr))
    {
        ActiveCount = 0;
        Lrt.Stop(TickTimer);
    }
}

void Anim::StopAll()
{
    for (int32_t i = 0; i < ANIM_MAX; ++i) Slots[i].Active = false;
    ActiveCount = 0;
    if (TickTimer != nullptr) Lrt.Stop(TickTimer);
}

boolean Anim::IsRunning(int32_t Handle)
{
    if ((Handle < 1) || (Handle > ANIM_MAX)) return false;
    return Slots[Handle - 1].Active;
}

void Anim::OnTick(pTIMER /*Timer*/)
{
    const uint32_t Now = NowMs();

    for (int32_t i = 0; i < ANIM_MAX; ++i)
    {
        TANIMSLOT &S = Slots[i];
        if (!S.Active) continue;

        const uint32_t Elapsed = Now - S.StartMs;

        if (Elapsed >= S.DurationMs)
        {
            /* Final tick — snap to To, mark done. */
            S.Setter(S.To, S.Ctx);
            S.Active = false;
            --ActiveCount;

            if (S.OnDone != nullptr) S.OnDone(S.Ctx);
            continue;
        }

        const int32_t Progress = S.Easing(Elapsed, S.DurationMs);   /* 0..1000 */
        const int32_t Range    = S.To - S.From;
        const int32_t Value    = S.From + (Range * Progress) / ANIM_PROGRESS_UNIT;
        S.Setter(Value, S.Ctx);
    }

    if (ActiveCount <= 0)
    {
        ActiveCount = 0;
        Lrt.Stop(TickTimer);
    }
}

/*============================================================================
 * Easings — all return 0..ANIM_PROGRESS_UNIT
 *============================================================================*/

int32_t Anim::EaseLinear(uint32_t Elapsed, uint32_t Duration)
{
    if (Duration == 0) return ANIM_PROGRESS_UNIT;
    if (Elapsed >= Duration) return ANIM_PROGRESS_UNIT;
    return static_cast<int32_t>((Elapsed * ANIM_PROGRESS_UNIT) / Duration);
}

int32_t Anim::EaseInQuad(uint32_t Elapsed, uint32_t Duration)
{
    /* t^2 where t in [0,1]; scaled so output is 0..1000. */
    const int32_t Lin = EaseLinear(Elapsed, Duration);
    return (Lin * Lin) / ANIM_PROGRESS_UNIT;
}

int32_t Anim::EaseOutQuad(uint32_t Elapsed, uint32_t Duration)
{
    /* 1 - (1-t)^2 */
    const int32_t Lin = EaseLinear(Elapsed, Duration);
    const int32_t Inv = ANIM_PROGRESS_UNIT - Lin;
    return ANIM_PROGRESS_UNIT - ((Inv * Inv) / ANIM_PROGRESS_UNIT);
}

int32_t Anim::EaseInOutQuad(uint32_t Elapsed, uint32_t Duration)
{
    const int32_t Lin  = EaseLinear(Elapsed, Duration);
    const int32_t Half = ANIM_PROGRESS_UNIT / 2;
    if (Lin < Half)
    {
        /* 2 * t^2 */
        return (2 * Lin * Lin) / ANIM_PROGRESS_UNIT;
    }
    else
    {
        /* 1 - 2 * (1-t)^2 */
        const int32_t Inv = ANIM_PROGRESS_UNIT - Lin;
        return ANIM_PROGRESS_UNIT - ((2 * Inv * Inv) / ANIM_PROGRESS_UNIT);
    }
}
