// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
/*---------------------------------------------------------------------------
 * Debug / UART output — C++ translation.
 *
 * Design Patterns:
 *   Null Object — when _DEBUG_==0 the class methods collapse to inline
 *   no-ops in the header; callers are unaffected.
 *
 * SOLID:
 *   SRP — owns debug-output hardware initialisation and memory dump only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "debug.h"

DBG& Dbg = DBG::GetInstance();

#if _DEBUG_

void DBG::Initialize()
{
    Gpio.Setup(DBG_RXPIN, GPMODE(DBG_RXPIN_MODE));
    Gpio.Setup(DBG_TXPIN, GPMODE(DBG_TXPIN_MODE));

    Usart.Initialize(DBG_USARTn, DBG_BAUDRATE, nullptr, USART_EnFlag);
}

extern "C" int _write(int file, char *ptr, int len)
{
    int32_t        Count    = len;
    pUSART_CONTEXT USARTInf = Usart.GetContext(DBG_USARTn);

    if ((USARTInf != nullptr) && Count && (file == 1))  /* stdout */
    {
        USARTInf->USART_TX_Buffer = reinterpret_cast<uint8_t *>(ptr);
        USARTInf->USART_TX_Count  = Count;
        USARTInf->USART_TX_Index  = 0;
        Usart.SendBufferPoll(DBG_USARTn);
    }
    return len;
}

void DBG::DumpMem32(uint32_t *Address, uint32_t Count)
{
    uint32_t x, y;

    Address = reinterpret_cast<uint32_t *>(
        reinterpret_cast<uintptr_t>(Address) & ~(sizeof(uint32_t) - 1u));

    for (y = 0; y < Count; y += 16)
    {
        DebugPrint("%08X  ", reinterpret_cast<uint32_t>(Address));
        for (x = 0; x < 16; x += 4)
            DebugPrint("%08X ", *Address++);
        DebugPrint("\r\n");
    }
}

void DBG::DumpMem16(uint16_t *Address, uint32_t Count)
{
    uint32_t x, y;

    Address = reinterpret_cast<uint16_t *>(
        reinterpret_cast<uintptr_t>(Address) & ~(sizeof(uint32_t) - 1u));

    for (y = 0; y < Count; y += 16)
    {
        DebugPrint("%08X  ", reinterpret_cast<uint32_t>(Address));
        for (x = 0; x < 16; x += 2)
            DebugPrint("%04X ", *Address++);
        DebugPrint("\r\n");
    }
}

#endif /* _DEBUG_ */
