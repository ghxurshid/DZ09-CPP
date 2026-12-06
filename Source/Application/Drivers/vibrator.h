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
 * Vibrator — high-level vibration pattern player.
 *
 * Purpose:
 *   PMU exposes only `SetVibrationOutput(on/off)` — a bare on/off switch
 *   on the VIBR rail. This class layers timed patterns on top: "buzz
 *   200 ms", "double-pulse for incoming SMS", "long buzz for alarm".
 *   The sequence is stepped by an LRT timer, so the API call returns
 *   immediately and the actual on/off transitions happen asynchronously
 *   in the main loop.
 *
 * Public API:
 *   Initialize()                           one-shot setup; creates timer.
 *   Buzz(DurationMs)                       single vibration; cancels any
 *                                          pattern currently playing.
 *   PlayPattern(Seq, Count, Repeat)        Seq[] alternates on/off in ms
 *                                          starting with ON. Repeat=true
 *                                          loops until Stop().
 *   Stop()                                 immediately silence the motor
 *                                          and abort any pattern.
 *   IsPlaying()                            true while a sequence is active.
 *
 *   Convenience presets (small static const arrays):
 *     PatternShort, PatternDouble, PatternAlarm
 *
 * Threats / hazards:
 *   - PMU must be initialised first (Pmu.Initialize). Calling Buzz before
 *     it returns no vibration; no error.
 *   - PatternSeq must outlive the playback — the class stores a pointer,
 *     not a copy. Static const arrays are the safe choice; stack arrays
 *     will be invalid by the next tick.
 *   - Long vibrations drain the battery quickly (vibrator motor draws
 *     ~80 mA at full voltage). Cap user-driven patterns to a few seconds.
 *   - The motor is wired to a regulator (VIBRVOLTAGE in systemconfig.h);
 *     mass and inertia mean very short pulses (< 30 ms) are inaudible.
 *   - Stop() called from ISR context is safe (just disables the timer
 *     and writes one PMU register); other methods are main-loop only.
 *   - Re-issuing PlayPattern while one is in flight overwrites state —
 *     the old pattern is silently cancelled (intended).
 *
 * Design Patterns:
 *   Singleton — one physical motor.
 *   Strategy  — patterns are caller-supplied arrays (Seq).
 *
 * SOLID:
 *   SRP — temporal control of the vibrator; no UI policy (alerting,
 *         silent-mode) — that belongs to the notifications layer.
 *---------------------------------------------------------------------------*/
#ifndef _VIBRATOR_H_
#define _VIBRATOR_H_

#include "patterns.hpp"

class Vibrator : public Singleton<Vibrator>
{
    friend class Singleton<Vibrator>;
public:
    static void Initialize();

    static void Buzz(uint32_t DurationMs);

    /* Seq alternates ON then OFF durations in milliseconds.
     * Count must be even (or the trailing odd entry is treated as ON
     * followed by an implicit short OFF). */
    static void PlayPattern(const uint16_t *Seq, size_t Count, boolean Repeat);

    static void    Stop();
    static boolean IsPlaying();

    /* Built-in presets — safe to pass to PlayPattern. */
    static const uint16_t PatternShort [2];
    static const uint16_t PatternDouble[4];
    static const uint16_t PatternAlarm [6];

private:
    Vibrator() = default;

    static void OnTick(pTIMER Timer);
    static void SetMotor(boolean On);
    static void StepForward();

    static pTIMER         StepTimer;
    static const uint16_t *Seq;
    static size_t         SeqCount;
    static size_t         SeqIdx;
    static boolean        Repeat;
    static boolean        MotorOn;
    static boolean        Active;
};

extern Vibrator& Vib;

#endif /* _VIBRATOR_H_ */
