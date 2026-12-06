/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2019 AJScorp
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
#ifndef _LRTIMER_H_
#define _LRTIMER_H_

typedef enum tag_MRFLAGS
{
    TF_NONE       = 0,
    TF_ENABLED    = (1 << 0),
    TF_AUTOREPEAT = (1 << 1),
    TF_DIRECT     = (1 << 2)
} TMRFLAGS;

typedef struct tag_TIMER *pTIMER;
typedef struct tag_TIMER
{
    TDLITEM    ListHeader;
    TMRFLAGS   Flags;
    uint32_t   Interval;
    uint32_t   StartTicks;
    void       (*Handler)(pTIMER);
} TTIMER, *pTIMER;

#include "patterns.hpp"

class LRT : public Singleton<LRT>
{
    friend class Singleton<LRT>;
public:
    static boolean Initialize();
    static pTIMER  Create(uint32_t Interval, void (*Handler)(pTIMER), TMRFLAGS Flags);
    static boolean Destroy(pTIMER Timer);
    static boolean Start(pTIMER Timer);
    static boolean Stop(pTIMER Timer);
    static boolean SetMode(pTIMER Timer, TMRFLAGS Flags);
    static boolean SetInterval(pTIMER Timer, uint32_t Interval);

    /* Registered with Gpt.SetupTimer — must be a free-callable fn pointer */
    static void GPTHandler();
};

extern LRT& Lrt;

#endif /* _LRTIMER_H_ */
