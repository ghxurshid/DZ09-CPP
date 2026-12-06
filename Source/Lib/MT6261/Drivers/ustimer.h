/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
#ifndef _USTIMER_H_
#define _USTIMER_H_

#include "patterns.hpp"

#define USC_FREQUENCY               1000000

#define USCNT_CON                   (*(volatile uint32_t *)(TOPSM_BASE + 0x0080))
#define USC_START                   (1 << 0)
#define USC_STOP                    (0 << 0)
#define USC_KEY                     (0x1153 << 16)
#define F32K_FM                     (*(volatile uint32_t *)(TOPSM_BASE + 0x0084))
#define USCNTI_VAL                  (*(volatile uint32_t *)(TOPSM_BASE + 0x0088))

#define USCNT_START_CODE            (USC_KEY | USC_START)
#define USCNT_STOP_CODE             (USC_KEY | USC_STOP)

class USC : public Singleton<USC>
{
    friend class Singleton<USC>;
public:
    void     StartCounter();
    void     StopCounter();
    uint32_t GetCurrentTicks();
    void     Pause_us(uint32_t us);

private:
    USC() = default;
};

extern USC& Usc;

#endif /* _USTIMER_H_ */
