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
 * Utf8 — see utf8.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "utf8.h"

Utf8& U8 = Utf8::GetInstance();

static boolean IsContinuation(uint8_t b) { return (b & 0xC0u) == 0x80u; }

size_t Utf8::DecodeChar(const char *p, uint32_t *CpOut)
{
    if ((p == nullptr) || (*p == '\0')) { if (CpOut) *CpOut = 0; return 0; }

    const uint8_t b0 = static_cast<uint8_t>(p[0]);
    uint32_t Cp = UTF8_REPLACEMENT;
    size_t   N  = 0;

    if (b0 < 0x80u)            { Cp = b0;                       N = 1; }
    else if ((b0 & 0xE0u) == 0xC0u) { Cp = b0 & 0x1Fu;          N = 2; }
    else if ((b0 & 0xF0u) == 0xE0u) { Cp = b0 & 0x0Fu;          N = 3; }
    else if ((b0 & 0xF8u) == 0xF0u) { Cp = b0 & 0x07u;          N = 4; }
    else
    {
        /* Malformed lead byte. */
        if (CpOut) *CpOut = UTF8_REPLACEMENT;
        return 0;
    }

    for (size_t i = 1; i < N; ++i)
    {
        const uint8_t bi = static_cast<uint8_t>(p[i]);
        if (!IsContinuation(bi))
        {
            if (CpOut) *CpOut = UTF8_REPLACEMENT;
            return i;   /* partial — consume what we read */
        }
        Cp = (Cp << 6) | (bi & 0x3Fu);
    }

    if (CpOut) *CpOut = Cp;
    return N;
}

const char *Utf8::NextChar(const char *p)
{
    if ((p == nullptr) || (*p == '\0')) return nullptr;
    uint32_t cp;
    const size_t n = DecodeChar(p, &cp);
    return p + ((n == 0) ? 1u : n);
}

size_t Utf8::ByteWidth(uint32_t Codepoint)
{
    if (Codepoint < 0x80u)        return 1;
    if (Codepoint < 0x800u)       return 2;
    if (Codepoint < 0x10000u)     return 3;
    if (Codepoint < 0x110000u)    return 4;
    return 0;
}

size_t Utf8::Encode(uint32_t Cp, char *Buf)
{
    if (Buf == nullptr) return 0;

    if (Cp < 0x80u)
    {
        Buf[0] = static_cast<char>(Cp);
        return 1;
    }
    if (Cp < 0x800u)
    {
        Buf[0] = static_cast<char>(0xC0u | (Cp >> 6));
        Buf[1] = static_cast<char>(0x80u | (Cp & 0x3Fu));
        return 2;
    }
    if (Cp < 0x10000u)
    {
        Buf[0] = static_cast<char>(0xE0u | (Cp >> 12));
        Buf[1] = static_cast<char>(0x80u | ((Cp >> 6) & 0x3Fu));
        Buf[2] = static_cast<char>(0x80u | (Cp & 0x3Fu));
        return 3;
    }
    if (Cp < 0x110000u)
    {
        Buf[0] = static_cast<char>(0xF0u | (Cp >> 18));
        Buf[1] = static_cast<char>(0x80u | ((Cp >> 12) & 0x3Fu));
        Buf[2] = static_cast<char>(0x80u | ((Cp >> 6)  & 0x3Fu));
        Buf[3] = static_cast<char>(0x80u | (Cp & 0x3Fu));
        return 4;
    }
    return 0;
}

size_t Utf8::CharCount(const char *s)
{
    if (s == nullptr) return 0;
    size_t Count = 0;
    while (*s != '\0')
    {
        uint32_t cp;
        const size_t n = DecodeChar(s, &cp);
        s += (n == 0) ? 1u : n;
        ++Count;
    }
    return Count;
}

boolean Utf8::IsValid(const char *s)
{
    if (s == nullptr) return false;
    while (*s != '\0')
    {
        uint32_t cp;
        const size_t n = DecodeChar(s, &cp);
        if ((n == 0) || (cp == UTF8_REPLACEMENT)) return false;
        s += n;
    }
    return true;
}
