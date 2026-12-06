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
 * Vibrator — see vibrator.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "vibrator.h"

Vibrator& Vib = Vibrator::GetInstance();

pTIMER         Vibrator::StepTimer = nullptr;
const uint16_t *Vibrator::Seq      = nullptr;
size_t         Vibrator::SeqCount  = 0;
size_t         Vibrator::SeqIdx    = 0;
boolean        Vibrator::Repeat    = false;
boolean        Vibrator::MotorOn   = false;
boolean        Vibrator::Active    = false;

const uint16_t Vibrator::PatternShort [2] = { 100,    0 };
const uint16_t Vibrator::PatternDouble[4] = { 150,  120, 150,   0 };
const uint16_t Vibrator::PatternAlarm [6] = { 500,  200, 500, 200, 500, 0 };

static uint16_t BuzzOneShot[2] = { 0, 0 };

void Vibrator::Initialize()
{
    if (StepTimer != nullptr) return;
    StepTimer = Lrt.Create(1, &Vibrator::OnTick, TF_NONE);
    /* Interval is rewritten before each Start; 1 ms is just a placeholder. */
}

void Vibrator::Buzz(uint32_t DurationMs)
{
    if (DurationMs == 0) { Stop(); return; }
    if (DurationMs > 0xFFFFu) DurationMs = 0xFFFFu;

    BuzzOneShot[0] = static_cast<uint16_t>(DurationMs);
    BuzzOneShot[1] = 0;
    PlayPattern(BuzzOneShot, 2, false);
}

void Vibrator::PlayPattern(const uint16_t *NewSeq, size_t Count, boolean DoRepeat)
{
    if ((StepTimer == nullptr) || (NewSeq == nullptr) || (Count == 0))
    {
        Stop();
        return;
    }

    Lrt.Stop(StepTimer);
    Seq      = NewSeq;
    SeqCount = Count;
    SeqIdx   = 0;
    Repeat   = DoRepeat;
    Active   = true;
    StepForward();
}

void Vibrator::Stop()
{
    if (StepTimer != nullptr) Lrt.Stop(StepTimer);
    SetMotor(false);
    Active = false;
    Seq    = nullptr;
}

boolean Vibrator::IsPlaying()
{
    return Active;
}

void Vibrator::StepForward()
{
    if (!Active || (Seq == nullptr)) return;

    /* End of sequence? */
    if (SeqIdx >= SeqCount)
    {
        if (Repeat) SeqIdx = 0;
        else        { Stop(); return; }
    }

    const uint16_t Ms = Seq[SeqIdx];
    const boolean  WantOn = ((SeqIdx % 2u) == 0u);   /* even = ON, odd = OFF */
    ++SeqIdx;

    /* A zero-length terminator means "end now". */
    if (Ms == 0)
    {
        if (Repeat && (SeqIdx >= SeqCount)) { SeqIdx = 0; StepForward(); return; }
        Stop();
        return;
    }

    SetMotor(WantOn);
    Lrt.SetInterval(StepTimer, Ms);
    Lrt.Start(StepTimer);
}

void Vibrator::OnTick(pTIMER /*Timer*/)
{
    /* TF_NONE → single-shot. Re-arm by calling Start() in StepForward. */
    Lrt.Stop(StepTimer);
    StepForward();
}

void Vibrator::SetMotor(boolean On)
{
    if (MotorOn != On)
    {
        MotorOn = On;
        Pmu.SetVibrationOutput(On);
    }
}
