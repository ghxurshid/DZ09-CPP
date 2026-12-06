/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2021 - 2020 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
#ifndef _PWM_H_
#define _PWM_H_

#include "patterns.hpp"

#define KPLED_PWMCHANNEL            PWM_CHANNEL2
#define LCD_PWMCHANNEL              PWM_CHANNEL3

typedef enum tag_PWM
{
    PWM_CHANNEL1,
    PWM_CHANNEL2,
    PWM_CHANNEL3,
    PWM_CHANNEL4,
    PWM_CHANNELS
} TPWM;

typedef enum tag_PWM_FLAGS
{
    PWF_CLKDIV1     = (0 << 0),
    PWF_CLKDIV2     = (1 << 0),
    PWF_CLKDIV4     = (2 << 0),
    PWF_CLKDIV8     = (3 << 0),
    PWF_ENABLED     = (1 << 2),
    PWF_FSEL_32K    = (1 << 3),
    PWF_ALW_HIGH    = (1 << 4)
} TPWM_FLAGS;

typedef struct tag_PWMREGS
{
    uint16x32_t Ctrl;
    uint16x32_t Count;
    uint16x32_t Threshold;
} TPWMREGS, *pPWMREGS;

typedef struct tag_PWM_CONTEXT
{
    TPWMREGS    *PWM;
    uint32_t    PD_Code;
    TPWM_FLAGS  Flags;
    uint16_t    Threshold;
    uint8_t     Duty;
} TPWM_CONTEXT, *pPWM_CONTEXT;

// CTRL
#define PWM_CLKDIV(v)               (((v) & 0x03) << 0)
#define PWM_CLKSEL_13M              (0 << 2)
#define PWM_CLKSEL_32K              (1 << 2)
#define PWM3_ALWAYS_HIGH            (1 << 3)
// COUNT
#define PWM_COUNT(v)                (((v) & 0x1FFF) << 0)
// THRESH
#define PWM_THRESH(v)               (((v) & 0x1FFF) << 0)
#define PWM2_DUTY_0                 (0 << 0)
#define PWM2_DUTY_50                (1 << 0)
#define PWM2_DUTY_100               (2 << 0)
#define PWM2_DUTY_MASK              0x03

#define PWM2_BASE                   (PWM23_BASE + 0x000C)
#define PWM3_BASE                   (PWM23_BASE + 0x0018)

#define PWM1                        ((volatile TPWMREGS *) PWM1_BASE)
#define PWM2                        ((volatile TPWMREGS *) PWM2_BASE)
#define PWM3                        ((volatile TPWMREGS *) PWM3_BASE)
#define PWM4                        ((volatile TPWMREGS *) PWM4_BASE)

class PWM : public Singleton<PWM>
{
    friend class Singleton<PWM>;
public:
    boolean SetupChannel(TPWM Index, uint16_t Count, uint16_t Threshold, TPWM_FLAGS Flags);
    boolean SetPowerDown(TPWM Index, boolean PowerDown);
    boolean SetCount(TPWM Index, uint16_t Count);
    boolean SetThreshold(TPWM Index, uint16_t Threshold);
    boolean SetDutyCycle(TPWM Index, uint32_t Duty);

private:
    PWM() = default;

    static TPWM_CONTEXT PWMINFO[PWM_CHANNELS];
};

extern PWM& Pwm;

#endif /* _PWM_H_ */
