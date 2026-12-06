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
 * Anim — property animator (value interpolation over time).
 *
 * Purpose:
 *   Smoothly transitions a scalar value from `from` to `to` over a given
 *   duration, calling back a setter function on every tick. Used for:
 *
 *     - Screen transitions   (slide a layer's X from 240 to 0)
 *     - Fades                (interpolate an alpha byte)
 *     - Inertia scrolling    (decelerate a ScrollList offset)
 *     - Progress indicators  (a battery icon filling up)
 *
 *   No floating point — all interpolation is integer math (scaled by
 *   1000) so it runs cheaply on the ARM9E.
 *
 * Tick rate:
 *   LRT timer at 33 ms (≈ 30 Hz). Plenty for an LCD repaint that itself
 *   takes ~75 ms (LCD_REDRAWTIME). Higher rates would burn battery for
 *   no visible benefit.
 *
 * Concurrency:
 *   A small fixed-size pool of slots (ANIM_MAX = 8). Start() returns a
 *   handle (>= 1); 0 means "pool full, nothing started". Stop(handle)
 *   cancels a specific animation.
 *
 * Public API:
 *   Initialize()                       allocate tick timer.
 *   Start(from, to, durationMs, setter, ctx, easing, onDone)
 *                                      → handle (1..ANIM_MAX) or 0.
 *   Stop(handle)                       cancel one animation (no onDone fires).
 *   StopAll()                          cancel everything.
 *   IsRunning(handle)                  state probe.
 *
 *   Built-in easings (functions returning 0..1000 progress):
 *     EaseLinear, EaseInQuad, EaseOutQuad, EaseInOutQuad.
 *
 * Threats / hazards:
 *   - The setter callback fires from main loop context (LRT tick).
 *     Long setters (e.g., full-frame redraw) starve other animations
 *     and degrade tick accuracy. Keep them O(1) — update one value +
 *     invalidate one rect.
 *   - The setter receives the INTERPOLATED value, not progress. Caller
 *     is responsible for mapping it to a target field.
 *   - `ctx` is a raw `void *` — caller must ensure it outlives the
 *     animation. Stack contexts WILL crash.
 *   - onDone fires AFTER the final setter call with value==to. If the
 *     setter triggered a navigation that destroyed the target, the
 *     onDone callback must handle that gracefully.
 *   - The pool is fixed; under heavy use Start() will return 0. Caller
 *     should check the return value — a missed animation should not
 *     leave UI in an inconsistent half-state.
 *   - Animations are NOT paused during SleepMgr's SM_SLEEPING — they
 *     continue ticking. Higher-level code (screen manager) should Stop
 *     animations on sleep to save battery.
 *
 * Design Patterns:
 *   Singleton — one tick scheduler.
 *   Strategy  — caller-supplied easing function and setter.
 *   Object Pool — fixed-size animation slots.
 *
 * SOLID:
 *   SRP — time interpolation only; what the value DRIVES is the caller's
 *         responsibility.
 *   OCP — new easings are new free functions; the engine doesn't change.
 *---------------------------------------------------------------------------*/
#ifndef _ANIM_H_
#define _ANIM_H_

#include "patterns.hpp"

#define ANIM_MAX            8                /* concurrent animation slots   */
#define ANIM_TICK_MS        33               /* ≈ 30 Hz                      */
#define ANIM_PROGRESS_UNIT  1000             /* easing scale (0..1000)       */

/* setter(value, ctx) — called every tick with the current interpolated value. */
typedef void    (*pANIMSETTER)(int32_t Value, void *Ctx);
/* onDone(ctx)        — called once when the animation completes (not on Stop). */
typedef void    (*pANIMDONE)  (void *Ctx);
/* easing(elapsed, duration) → 0..ANIM_PROGRESS_UNIT */
typedef int32_t (*pANIMEASING)(uint32_t Elapsed, uint32_t Duration);

class Anim : public Singleton<Anim>
{
    friend class Singleton<Anim>;
public:
    static void    Initialize();

    /* Returns 1..ANIM_MAX on success, 0 if the pool is full. */
    static int32_t Start(int32_t From, int32_t To, uint32_t DurationMs,
                         pANIMSETTER Setter, void *Ctx,
                         pANIMEASING Easing,        /* nullptr → EaseLinear */
                         pANIMDONE   OnDone);       /* nullptr OK */

    static void    Stop(int32_t Handle);
    static void    StopAll();
    static boolean IsRunning(int32_t Handle);

    /* Built-in easings. */
    static int32_t EaseLinear   (uint32_t Elapsed, uint32_t Duration);
    static int32_t EaseInQuad   (uint32_t Elapsed, uint32_t Duration);
    static int32_t EaseOutQuad  (uint32_t Elapsed, uint32_t Duration);
    static int32_t EaseInOutQuad(uint32_t Elapsed, uint32_t Duration);

private:
    Anim() = default;

    typedef struct
    {
        boolean     Active;
        int32_t     From;
        int32_t     To;
        uint32_t    StartMs;
        uint32_t    DurationMs;
        pANIMSETTER Setter;
        void        *Ctx;
        pANIMEASING Easing;
        pANIMDONE   OnDone;
    } TANIMSLOT;

    static void OnTick(pTIMER Timer);
    static uint32_t NowMs();

    static TANIMSLOT Slots[ANIM_MAX];
    static pTIMER    TickTimer;
    static int32_t   ActiveCount;
};

extern Anim& An;

#endif /* _ANIM_H_ */
