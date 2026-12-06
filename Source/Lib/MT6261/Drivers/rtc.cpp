/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * RTC — Real-Time Clock
 *
 * Purpose:
 *   Battery-backed wall-clock plus alarm and a handful of scratch
 *   registers (SPAR0/SPAR1/PDN1/PDN2). Continues to tick across main-
 *   power loss as long as the coin-cell on VRTC remains alive. Drives
 *   the watch face's time display and is the only source of monotonic
 *   real time across reboots.
 *
 * Public API (TDATETIME = TTIME{Sec,Min,Hour} + TDATE{Day,DoW,Month,Year}):
 *   Initialize()                       bring RTC into a usable state.
 *   IsValidState()                     false on a fresh / depleted battery.
 *   LockBBPower() / UnlockBBPower()    cut / restore main power latch.
 *   EnablePowerUp() / DisablePowerUp() arm RTC-alarm wake-up.
 *   GetDateTime() / SetDateTime()      read / write the wall clock.
 *   GetAlarmDateTime() / SetAlarmDateTime(..., UseInterrupt) — alarm.
 *   IsAlarmActive()                    has the alarm fired since last clear.
 *   SetCIIEnable(mask, enable)         per-field change-interrupt control.
 *   Sleep() / Resume()                 paired around deep-sleep.
 *
 * Threats / hazards:
 *   - All writes need the **unprotect sequence**: PROT=PROT1; PROT=PROT2;
 *     then write the target register; finally `WRTGR=WRTGR` and wait
 *     CBUSY=0. The class wraps this in private `Unprotect/UpdateContext`;
 *     never poke RTC registers directly.
 *   - On first power-on after a flat battery, RTC reads garbage. Always
 *     check `IsValidState()` before trusting GetDateTime().
 *   - SetDateTime ignores `DoW` — the class recomputes it (DayOfWeek).
 *   - LockBBPower() with the coin-cell missing immediately kills VRTC,
 *     dropping system power. Reserved for shutdown.
 *   - Year base is 2000 (RTC_INITIAL_YEAR). Pre-2000 dates can't be
 *     represented.
 *
 * Design Patterns:
 *   Singleton — one RTC block.
 *   Facade    — hides the 4-step unprotect-write-trigger-wait protocol.
 * SOLID:
 *   SRP — date/time + alarm only; settings persistence is elsewhere.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "rtc.h"

RTC& Rtc = RTC::GetInstance();

const uint8_t RTC::DayInMonth[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

void RTC::WaitCBUSY()
{
    while(RTC_BBPU & CBUSY);
}

void RTC::UpdateContext()
{
    RTC_WRTGR = WRTGR;
    WaitCBUSY();
}

void RTC::Unprotect()
{
    RTC_PROT = PROT1;
    UpdateContext();
    RTC_PROT = PROT2;
    UpdateContext();
}

void RTC::SetPowerkey()
{
    RTC_POWERKEY1 = POWERKEY1;
    RTC_POWERKEY2 = POWERKEY2;
    UpdateContext();
}

void RTC::SetOSC32CON(uint16_t Data)
{
    RTC_OSC32CON = OSC32KEY1;
    WaitCBUSY();
    RTC_OSC32CON = OSC32KEY2;
    WaitCBUSY();
    RTC_OSC32CON = Data;
    WaitCBUSY();
}

uint8_t RTC::DayOfWeek(pDATE Date)
{
    uint32_t a, y, m, dow;

    a = (14 - Date->Month) / 12;
    y = Date->Year - a;
    m = Date->Month + 12 * a - 2;
    dow = (7000 + (Date->Day + y + y / 4 - y / 100 + y / 400 + (31 * m) / 12)) % 7;

    return (!dow) ? 7 : dow;
}

boolean RTC::Initialize()
{
    SetOSC32CON(OSC32_RSV | EMB_MODE(0) | XOSCCALI(0x0F));
    Unprotect();

    if (!IsValidState())
    {
        TDATETIME DateTime;

        DebugPrint("settings invalid - ");

        SetPowerkey();

        RTC_BBPU = KEY_BBPU;
        UpdateContext();

        RTC_CON = LPEN(1) | LPSTA_RAW;
        UpdateContext();
        RTC_CON = LPEN(1) | LPRST; // -V525
        UpdateContext();
        RTC_CON = LPEN(1);
        UpdateContext();

        RTC_CII_EN = 0;
        RTC_IRQ_EN = 0;
        RTC_AL_MASK = YEA_MSK | MTH_MSK | DOM_MSK | DOW_MSK | HOU_MSK | MIN_MSK | SEC_MSK;
        UpdateContext();
        if (RTC_IRQ_STA) {}

        memset(&DateTime, 0x00, sizeof(DateTime));
        DateTime.Date.Day = 1;
        DateTime.Date.Month = 1;
        DateTime.Date.Year = RTC_INITIAL_YEAR;
        DateTime.Date.DoW = DayOfWeek(&DateTime.Date);
        SetDateTime(&DateTime);
        SetAlarmDateTime(&DateTime, false);

        DebugPrint("reconfigured!\r\n");
        return true;
    }
    DebugPrint("Complete.\r\n");
    return true;
}

boolean RTC::LockBBPower()
{
    RTC_BBPU = KEY_BBPU | AUTO | ((RTC_BBPU | BBPU) & 0xFF);
    UpdateContext();
    return (RTC_BBPU & BBPU) ? true : false;
}

boolean RTC::UnlockBBPower()
{
    RTC_BBPU = KEY_BBPU | ((RTC_BBPU & ~BBPU) & 0xFF);
    UpdateContext();
    return (RTC_BBPU & BBPU) ? false : true;
}

boolean RTC::EnablePowerUp()
{
    RTC_BBPU = KEY_BBPU | ((RTC_BBPU | PWREN) & 0xFF);
    UpdateContext();
    return (RTC_BBPU & PWREN) ? true : false;
}

boolean RTC::DisablePowerUp()
{
    RTC_BBPU = KEY_BBPU | ((RTC_BBPU & ~PWREN) & 0xFF);
    UpdateContext();
    return (RTC_BBPU & PWREN) ? false : true;
}

boolean RTC::IsValidState()
{
    return ((RTC_CON & VBAT_LPSTA_RAW) ||
            (RTC_POWERKEY1 != POWERKEY1) ||
            (RTC_POWERKEY2 != POWERKEY2)) ? false : true;
}

boolean RTC::IsAlarmActive()
{
    uint16_t AlmSTA;

    if (!IsValidState()) return false;

    AlmSTA = RTC_IRQ_EN & RTC_IRQ_STA;

    return ((RTC_BBPU & PWREN) && (AlmSTA & ALSTA)) ? true : false;
}

TDATETIME RTC::GetDateTime()
{
    TDATETIME DateTime;

    DateTime.Time.Sec   = RTC_TC_SEC;
    DateTime.Time.Min   = RTC_TC_MIN;
    DateTime.Time.Hour  = RTC_TC_HOU;

    DateTime.Date.Day   = RTC_TC_DOM;
    DateTime.Date.DoW   = RTC_TC_DOW;
    DateTime.Date.Month = RTC_TC_MTH;
    DateTime.Date.Year  = RTC_TC_YEA + RTC_INITIAL_YEAR;

    return DateTime;
}

boolean RTC::SetDateTime(pDATETIME DateTime)
{
    uint8_t leap;

    if (DateTime == nullptr) return false;
    if (DateTime->Date.Year > (RTC_INITIAL_YEAR + 127)) return false;
    if (!DateTime->Date.Month || (DateTime->Date.Month > 12)) return false;
    if ((DateTime->Time.Hour > 23) ||
            (DateTime->Time.Min > 59) || (DateTime->Time.Sec > 59)) return false;

    leap = (!(DateTime->Date.Year % 4) &&
            ((DateTime->Date.Year % 100) || !(DateTime->Date.Year % 400)) &&
            (DateTime->Date.Month == 2)) ? 1 : 0;

    if (DateTime->Date.Day && (DateTime->Date.Day <= DayInMonth[DateTime->Date.Month] + leap))
    {
        RTC_TC_SEC = DateTime->Time.Sec;
        RTC_TC_MIN = DateTime->Time.Min;
        RTC_TC_HOU = DateTime->Time.Hour;
        RTC_TC_YEA = DateTime->Date.Year - RTC_INITIAL_YEAR;
        RTC_TC_MTH = DateTime->Date.Month;
        RTC_TC_DOW = DayOfWeek(&DateTime->Date);
        RTC_TC_DOM = DateTime->Date.Day;

        UpdateContext();
        return true;
    }

    return false;
}

TDATETIME RTC::GetAlarmDateTime()
{
    TDATETIME DateTime;

    DateTime.Time.Sec   = RTC_AL_SEC;
    DateTime.Time.Min   = RTC_AL_MIN;
    DateTime.Time.Hour  = RTC_AL_HOU;

    DateTime.Date.Day   = RTC_AL_DOM;
    DateTime.Date.DoW   = RTC_AL_DOW;
    DateTime.Date.Month = RTC_AL_MTH;
    DateTime.Date.Year  = RTC_AL_YEA + RTC_INITIAL_YEAR;

    return DateTime;
}

boolean RTC::SetAlarmDateTime(pDATETIME DateTime, boolean UseInterrupt)
{
    uint8_t leap;

    if (DateTime == nullptr) return false;

    if ((DateTime->Time.Hour < 24) &&
            (DateTime->Time.Min  < 60) &&
            (DateTime->Time.Sec  < 60))
    {

        if (DateTime->Date.Year > (RTC_INITIAL_YEAR + 127)) return false;
        if (!DateTime->Date.Month || (DateTime->Date.Month > 12)) return false;

        leap = (!(DateTime->Date.Year % 4) &&
                ((DateTime->Date.Year % 100) || !(DateTime->Date.Year % 400)) &&
                (DateTime->Date.Month == 2)) ? 1 : 0;

        if (DateTime->Date.Day && (DateTime->Date.Day <= DayInMonth[DateTime->Date.Month] + leap))
        {
            uint32_t intflags;

            RTC_AL_HOU = DateTime->Time.Hour;
            RTC_AL_MIN = DateTime->Time.Min;
            RTC_AL_SEC = DateTime->Time.Sec;

            RTC_AL_YEA = DateTime->Date.Year - RTC_INITIAL_YEAR;
            RTC_AL_MTH = DateTime->Date.Month;
            RTC_AL_DOW = DayOfWeek(&DateTime->Date);
            RTC_AL_DOM = DateTime->Date.Day;

            intflags = __disable_interrupts();

            RTC_IRQ_EN = (UseInterrupt) ? RTC_IRQ_EN | AL_EN : RTC_IRQ_EN & ~AL_EN;
            RTC_AL_MASK = ~(YEA_MSK | MTH_MSK | DOM_MSK | HOU_MSK | MIN_MSK | SEC_MSK) & 0x7F;

            UpdateContext();
            __restore_interrupts(intflags);

            return true;
        }
    }
    return false;
}

void RTC::SetCIIEnable(uint16_t Intervals, boolean Enable)
{
    uint32_t intflags;

    Intervals &= (SECCII1_8 | SECCII1_4 | SECCII1_2 | YEACII |
                  MTHCII | DOWCII | DOMCII | HOUCII | MINCII | SECCII);

    intflags = __disable_interrupts();
    RTC_CII_EN = Intervals;
    RTC_IRQ_EN = (Enable) ? RTC_IRQ_EN | TC_EN : RTC_IRQ_EN & ~TC_EN;
    UpdateContext();
    __restore_interrupts(intflags);
}

void RTC::Sleep()
{
}

void RTC::Resume()
{
}
