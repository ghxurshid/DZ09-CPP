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
 * DateTime — calendrical arithmetic on TDATETIME values.
 *
 * Purpose:
 *   The RTC class reads/writes wall-clock time but performs no arithmetic.
 *   Anything that needs to compute "alarm fires 8 hours from now" or
 *   "what day-of-week was 2026-06-15" lives here. Pure functions — no
 *   side effects, no I/O, no allocation.
 *
 * Public API:
 *   IsLeapYear(year)                   true if Gregorian leap year.
 *   DaysInMonth(year, month)           28..31; month 1..12.
 *   DayOfYear(date)                    1..366.
 *   DayOfWeek(date)                    0=Sunday .. 6=Saturday (Zeller).
 *   ToUnixTime(dt)                     seconds since 1970-01-01 UTC.
 *   FromUnixTime(unix)                 TDATETIME from seconds since epoch.
 *   AddSeconds(dt, sec)                arithmetic on the full datetime.
 *   AddDays(date, days)                arithmetic on the date portion only.
 *   Compare(a, b)                      -1 / 0 / +1.
 *   IsValidDate(date)                  range-check fields.
 *   IsValidTime(time)                  range-check fields.
 *   IsValid(dt)                        both of the above.
 *   FormatISO8601(dt, buf, size)       "2026-06-21T12:34:56" (19+NUL).
 *
 * Threats / hazards:
 *   - Year range supported: 1970..2099. Outside this range the Unix-time
 *     conversions overflow uint32_t / become incorrect for the Julian
 *     transition. RTC itself starts at RTC_INITIAL_YEAR=2000, so 1970..
 *     1999 are only useful as "before epoch" markers.
 *   - DayOfWeek does NOT use the RTC's DoW byte — it recomputes from
 *     the date so it works on synthetic dates (alarm targets, etc.).
 *     For RTC-read dates the two should agree; if not, the RTC value
 *     was probably set wrong (`Rtc.SetDateTime` recomputes DoW anyway).
 *   - AddSeconds with negative deltas works (signed math) but the result
 *     must still land in the valid year range or it's clamped/wrapped.
 *   - FormatISO8601 requires a buffer ≥ 20 bytes; smaller buffers are
 *     truncated mid-token (the function returns the bytes written so
 *     the caller can detect this).
 *
 * Design Patterns:
 *   Pure utility namespace — no state, no Singleton needed; kept as a
 *   class for project consistency (so the call style matches the rest).
 *
 * SOLID:
 *   SRP — date arithmetic only; reading/setting wall time lives in RTC.
 *---------------------------------------------------------------------------*/
#ifndef _DATETIME_H_
#define _DATETIME_H_

#include "patterns.hpp"
#include "mt6261.h"     /* TDATETIME comes from rtc.h via mt6261.h */

class DateTime : public Singleton<DateTime>
{
    friend class Singleton<DateTime>;
public:
    static boolean   IsLeapYear   (uint16_t Year);
    static uint8_t   DaysInMonth  (uint16_t Year, uint8_t Month);
    static uint16_t  DayOfYear    (const TDATE &Date);
    static uint8_t   DayOfWeek    (const TDATE &Date);   /* 0=Sun..6=Sat   */

    static uint32_t  ToUnixTime   (const TDATETIME &Dt);
    static TDATETIME FromUnixTime (uint32_t Unix);

    static TDATETIME AddSeconds   (const TDATETIME &Dt, int32_t Seconds);
    static TDATE     AddDays      (const TDATE &Date,   int32_t Days);

    static int32_t   Compare      (const TDATETIME &A, const TDATETIME &B);

    static boolean   IsValidDate  (const TDATE &Date);
    static boolean   IsValidTime  (const TTIME &Time);
    static boolean   IsValid      (const TDATETIME &Dt);

    static size_t    FormatISO8601(const TDATETIME &Dt, char *Buf, size_t BufSize);

private:
    DateTime() = default;

    static const uint8_t DaysInMonthTable[13];
};

extern DateTime& Dtm;

#endif /* _DATETIME_H_ */
