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
 * DateTime — see datetime.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "datetime.h"

DateTime& Dtm = DateTime::GetInstance();

const uint8_t DateTime::DaysInMonthTable[13] =
{ 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

constexpr uint32_t SEC_PER_MIN  = 60u;
constexpr uint32_t SEC_PER_HOUR = 3600u;
constexpr uint32_t SEC_PER_DAY  = 86400u;
constexpr uint16_t EPOCH_YEAR   = 1970u;

boolean DateTime::IsLeapYear(uint16_t Year)
{
    return ((Year % 4u == 0u) && (Year % 100u != 0u)) || (Year % 400u == 0u);
}

uint8_t DateTime::DaysInMonth(uint16_t Year, uint8_t Month)
{
    if ((Month < 1u) || (Month > 12u)) return 0;
    if ((Month == 2u) && IsLeapYear(Year)) return 29u;
    return DaysInMonthTable[Month];
}

uint16_t DateTime::DayOfYear(const TDATE &Date)
{
    if (!IsValidDate(Date)) return 0;
    uint16_t Days = Date.Day;
    for (uint8_t m = 1; m < Date.Month; ++m)
        Days += DaysInMonth(Date.Year, m);
    return Days;
}

uint8_t DateTime::DayOfWeek(const TDATE &Date)
{
    /* Sakamoto's method — returns 0=Sun..6=Sat. */
    static const uint8_t T[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    uint16_t Y = Date.Year;
    if (Date.Month < 3u) Y -= 1u;
    return static_cast<uint8_t>((Y + Y/4u - Y/100u + Y/400u + T[Date.Month - 1u] + Date.Day) % 7u);
}

uint32_t DateTime::ToUnixTime(const TDATETIME &Dt)
{
    if (!IsValid(Dt) || (Dt.Date.Year < EPOCH_YEAR)) return 0;

    uint32_t Days = 0;
    for (uint16_t y = EPOCH_YEAR; y < Dt.Date.Year; ++y)
        Days += IsLeapYear(y) ? 366u : 365u;

    for (uint8_t m = 1; m < Dt.Date.Month; ++m)
        Days += DaysInMonth(Dt.Date.Year, m);

    Days += static_cast<uint32_t>(Dt.Date.Day - 1u);

    return Days * SEC_PER_DAY
           + static_cast<uint32_t>(Dt.Time.Hour) * SEC_PER_HOUR
           + static_cast<uint32_t>(Dt.Time.Min)  * SEC_PER_MIN
           + static_cast<uint32_t>(Dt.Time.Sec);
}

TDATETIME DateTime::FromUnixTime(uint32_t Unix)
{
    TDATETIME Out = {};

    uint32_t Days = Unix / SEC_PER_DAY;
    uint32_t Rem  = Unix % SEC_PER_DAY;

    Out.Time.Hour = static_cast<uint8_t>(Rem / SEC_PER_HOUR);  Rem %= SEC_PER_HOUR;
    Out.Time.Min  = static_cast<uint8_t>(Rem / SEC_PER_MIN);
    Out.Time.Sec  = static_cast<uint8_t>(Rem % SEC_PER_MIN);

    uint16_t Year = EPOCH_YEAR;
    while (true)
    {
        uint32_t Yd = IsLeapYear(Year) ? 366u : 365u;
        if (Days < Yd) break;
        Days -= Yd;
        ++Year;
    }
    Out.Date.Year = Year;

    uint8_t Month = 1;
    while (Month <= 12u)
    {
        uint8_t Md = DaysInMonth(Year, Month);
        if (Days < Md) break;
        Days -= Md;
        ++Month;
    }
    Out.Date.Month = Month;
    Out.Date.Day   = static_cast<uint8_t>(Days + 1u);
    Out.Date.DoW   = DayOfWeek(Out.Date);

    return Out;
}

TDATETIME DateTime::AddSeconds(const TDATETIME &In, int32_t Seconds)
{
    /* Easiest correct route: round-trip via Unix epoch. */
    uint32_t U = ToUnixTime(In);
    if (Seconds >= 0) U += static_cast<uint32_t>(Seconds);
    else if (static_cast<uint32_t>(-Seconds) > U) U = 0;
    else U -= static_cast<uint32_t>(-Seconds);
    return FromUnixTime(U);
}

TDATE DateTime::AddDays(const TDATE &Date, int32_t Days)
{
    TDATETIME Tmp = {};
    Tmp.Date = Date;
    Tmp.Time.Hour = Tmp.Time.Min = Tmp.Time.Sec = 0;
    Tmp = AddSeconds(Tmp, Days * static_cast<int32_t>(SEC_PER_DAY));
    return Tmp.Date;
}

int32_t DateTime::Compare(const TDATETIME &A, const TDATETIME &B)
{
    const uint32_t Ua = ToUnixTime(A);
    const uint32_t Ub = ToUnixTime(B);
    if (Ua < Ub) return -1;
    if (Ua > Ub) return  1;
    return 0;
}

boolean DateTime::IsValidDate(const TDATE &Date)
{
    if ((Date.Year < 1970u) || (Date.Year > 2099u))      return false;
    if ((Date.Month < 1u)  || (Date.Month > 12u))        return false;
    if ((Date.Day   < 1u)  || (Date.Day   > DaysInMonth(Date.Year, Date.Month))) return false;
    return true;
}

boolean DateTime::IsValidTime(const TTIME &Time)
{
    return (Time.Hour < 24u) && (Time.Min < 60u) && (Time.Sec < 60u);
}

boolean DateTime::IsValid(const TDATETIME &Dt)
{
    return IsValidDate(Dt.Date) && IsValidTime(Dt.Time);
}

static char *PutTwoDigits(char *p, uint8_t v)
{
    *p++ = static_cast<char>('0' + (v / 10u) % 10u);
    *p++ = static_cast<char>('0' + v % 10u);
    return p;
}

size_t DateTime::FormatISO8601(const TDATETIME &Dt, char *Buf, size_t BufSize)
{
    /* "YYYY-MM-DDTHH:MM:SS" — exactly 19 chars + NUL. */
    if ((Buf == nullptr) || (BufSize < 20u)) return 0;

    char *p = Buf;
    *p++ = static_cast<char>('0' + (Dt.Date.Year / 1000u) % 10u);
    *p++ = static_cast<char>('0' + (Dt.Date.Year / 100u)  % 10u);
    *p++ = static_cast<char>('0' + (Dt.Date.Year / 10u)   % 10u);
    *p++ = static_cast<char>('0' + (Dt.Date.Year)         % 10u);
    *p++ = '-';
    p = PutTwoDigits(p, Dt.Date.Month);
    *p++ = '-';
    p = PutTwoDigits(p, Dt.Date.Day);
    *p++ = 'T';
    p = PutTwoDigits(p, Dt.Time.Hour);
    *p++ = ':';
    p = PutTwoDigits(p, Dt.Time.Min);
    *p++ = ':';
    p = PutTwoDigits(p, Dt.Time.Sec);
    *p   = '\0';

    return 19u;
}
