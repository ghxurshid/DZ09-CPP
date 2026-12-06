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
 * PwrKey — application-level power-key dispatcher.
 *
 * Flow:
 *   PMU ISR  →  Pwk's static adapter posts ET_PWRKEY into the event queue
 *               with the press/release flag as the param.
 *   Em.ProcessEvents in main loop  →  Pwk.ProcessEvent(flag)
 *                                  →  fires the registered Press/Release
 *                                     application handler.
 *
 * Why a separate class:
 *   PMU's raw handler runs in interrupt context — heavy work (GUI, malloc,
 *   debug print) is unsafe there. Funnelling through the event queue moves
 *   the work to the main loop, where it is safe and serialized with the
 *   rest of the GUI events.
 *
 * Why a subscriber list and not a single slot:
 *   Several subsystems legitimately care about the key (sleep management,
 *   the navigation back action, a screen that wants to cancel an operation).
 *   With one slot the last registration silently discarded the earlier one,
 *   which is invisible at the call site and easy to reintroduce. Handlers
 *   fire in subscription order; each one decides for itself whether the
 *   current state concerns it. The list is a fixed-size array — no heap in
 *   a path that an ISR feeds.
 *
 * Design Patterns:
 *   Observer — Pwk listens to PMU and re-broadcasts on the event queue;
 *              subscribers register via AddOnPress / AddOnRelease.
 *   Adapter  — bridges ISR-context callback signature
 *              (void(*)(boolean Pressed)) to main-loop event dispatch.
 *
 * SOLID:
 *   SRP — owns power-key event routing only; no UI policy.
 *   OCP — new long-press / multi-press behaviors are added by registering
 *         a new handler; this class does not need editing.
 *---------------------------------------------------------------------------*/
#ifndef _PWRKEY_H_
#define _PWRKEY_H_

#include "patterns.hpp"

#define PWK_MAX_SUBSCRIBERS     4

typedef enum tag_PWREVKIND
{
    PEK_RELEASE = 0,
    PEK_PRESS   = 1
} TPWREVKIND;

typedef void (*pPWRKEYHANDLER)();

class PwrKey : public Singleton<PwrKey>
{
    friend class Singleton<PwrKey>;
public:
    /* Register with PMU and drop all subscribers. Call after Pmu.Initialize. */
    void Initialize();

    /* Subscribe a handler. Returns false when the list is full or the
     * handler is already subscribed; a nullptr handler is rejected.
     * Handlers fire in subscription order. */
    boolean AddOnPress  (pPWRKEYHANDLER Handler);
    boolean AddOnRelease(pPWRKEYHANDLER Handler);

    /* Unsubscribe. Silently ignores a handler that is not subscribed. */
    void RemoveOnPress  (pPWRKEYHANDLER Handler);
    void RemoveOnRelease(pPWRKEYHANDLER Handler);

    /* Called by EM::ProcessEvents on ET_PWRKEY. */
    void ProcessEvent(TPWREVKIND Kind);

private:
    PwrKey() = default;

    /* Adapter — registered with Pmu.SetPWRKEYHandler. Runs in ISR ctx. */
    static void OnPmuPwrKey(boolean Pressed);

    static boolean Add   (pPWRKEYHANDLER *List, pPWRKEYHANDLER Handler);
    static void    Remove(pPWRKEYHANDLER *List, pPWRKEYHANDLER Handler);

    static pPWRKEYHANDLER PressList  [PWK_MAX_SUBSCRIBERS];
    static pPWRKEYHANDLER ReleaseList[PWK_MAX_SUBSCRIBERS];
};

extern PwrKey& Pwk;

#endif /* _PWRKEY_H_ */
