// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2024 - 2020 AJScorp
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
 * Ring (circular) buffer — C++ translation.
 *
 * Design Patterns:
 *   Value Object — TRINGBUF is a plain data structure; all mutation goes
 *   through the procedural API so ISR callers can use it without vtable
 *   overhead.
 *
 * SOLID:
 *   SRP — owns ring-buffer lifecycle and read/write only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "ringbuf.h"

RB& Rb = RB::GetInstance();

pRINGBUF RB::Create(uint32_t BufferSize)
{
    pRINGBUF tmpRingBuf = nullptr;

    if (BufferSize)
    {
        tmpRingBuf = static_cast<pRINGBUF>(malloc(sizeof(TRINGBUF) + BufferSize));

        if (tmpRingBuf == nullptr) return nullptr;

        tmpRingBuf->Head       = tmpRingBuf->Buffer;
        tmpRingBuf->Tail       = nullptr;   /* nullptr == Zero data size */
        tmpRingBuf->BufferSize = BufferSize;
    }
    return tmpRingBuf;
}

pRINGBUF RB::Destroy(pRINGBUF RingBuffer)
{
    if (RingBuffer != nullptr)
    {
        uint32_t intflags = __disable_interrupts();

        if (IsDynamicMemory(RingBuffer)) free(RingBuffer);
        __restore_interrupts(intflags);
    }
    return nullptr;
}

uint32_t RB::WriteByte(pRINGBUF RingBuffer, uint8_t Data)
{
    uint32_t WCount = 0;

    if (RingBuffer != nullptr)
    {
        uint32_t  intflags = __disable_interrupts();
        uintptr_t Buflimit = reinterpret_cast<uintptr_t>(RingBuffer->Buffer) + RingBuffer->BufferSize;

        *RingBuffer->Head++ = Data;

        if (RingBuffer->Tail == RingBuffer->Head - 1) RingBuffer->Tail++;           /* Buffer overflow */
        else if (RingBuffer->Tail == nullptr) RingBuffer->Tail = RingBuffer->Head - 1; /* 1st byte placed */

        if (reinterpret_cast<uintptr_t>(RingBuffer->Head) >= Buflimit)
            RingBuffer->Head -= RingBuffer->BufferSize;
        if (RingBuffer->Tail != nullptr &&
            reinterpret_cast<uintptr_t>(RingBuffer->Tail) >= Buflimit)
            RingBuffer->Tail -= RingBuffer->BufferSize;

        WCount++;

        __restore_interrupts(intflags);
    }
    return WCount;
}

uint32_t RB::WriteData(pRINGBUF RingBuffer, uint8_t *Data, uint32_t Count)
{
    uint32_t WCount = 0;

    if ((RingBuffer != nullptr) && (Data != nullptr) && Count)
    {
        uint32_t  intflags = __disable_interrupts();
        uintptr_t Buflimit = reinterpret_cast<uintptr_t>(RingBuffer->Buffer) + RingBuffer->BufferSize;

        if (Count >= RingBuffer->BufferSize)
        {
            Data  = &Data[Count - RingBuffer->BufferSize];
            Count = RingBuffer->BufferSize;
            RingBuffer->Head = RingBuffer->Buffer;
            RingBuffer->Tail = nullptr;
        }
        if (RingBuffer->Tail == nullptr) RingBuffer->Tail = RingBuffer->Head;

        WCount = Count;
        while (Count)
        {
            uint32_t NWrite = min(Count,
                static_cast<uint32_t>(Buflimit - reinterpret_cast<uintptr_t>(RingBuffer->Head)));

            memcpy(RingBuffer->Head, Data, NWrite);
            Data             += NWrite;
            Count            -= NWrite;
            RingBuffer->Head += NWrite;
            if (reinterpret_cast<uintptr_t>(RingBuffer->Head) >= Buflimit)
                RingBuffer->Head -= RingBuffer->BufferSize;
        }
        __restore_interrupts(intflags);
    }
    return WCount;
}

uint32_t RB::ReadByte(pRINGBUF RingBuffer, uint8_t *Data)
{
    uint32_t RCount = 0;

    if ((RingBuffer != nullptr) && (Data != nullptr))
    {
        uint32_t intflags = __disable_interrupts();

        if (RingBuffer->Tail != nullptr)
        {
            uintptr_t Buflimit = reinterpret_cast<uintptr_t>(RingBuffer->Buffer) + RingBuffer->BufferSize;

            *Data = *RingBuffer->Tail++;

            if (reinterpret_cast<uintptr_t>(RingBuffer->Tail) >= Buflimit)
                RingBuffer->Tail -= RingBuffer->BufferSize;
            if (RingBuffer->Tail == RingBuffer->Head) RingBuffer->Tail = nullptr;

            RCount++;
        }
        __restore_interrupts(intflags);
    }
    return RCount;
}

uint32_t RB::ReadData(pRINGBUF RingBuffer, uint8_t *Data, uint32_t Count)
{
    uint32_t RCount = 0;

    if ((RingBuffer != nullptr) && (Data != nullptr) && Count)
    {
        uint32_t  intflags = __disable_interrupts();
        uint32_t  nRead    = min(Count, GetCurrentDataCount(RingBuffer));
        uintptr_t Buflimit = reinterpret_cast<uintptr_t>(RingBuffer->Buffer) + RingBuffer->BufferSize;

        RCount = nRead;
        while (nRead)
        {
            uint32_t NRead = min(nRead,
                static_cast<uint32_t>(Buflimit - reinterpret_cast<uintptr_t>(RingBuffer->Tail)));

            memcpy(Data, RingBuffer->Tail, NRead);
            Data             += NRead;
            nRead            -= NRead;
            RingBuffer->Tail += NRead;
            if (reinterpret_cast<uintptr_t>(RingBuffer->Tail) >= Buflimit)
                RingBuffer->Tail -= RingBuffer->BufferSize;
        }
        if (RingBuffer->Tail == RingBuffer->Head) RingBuffer->Tail = nullptr;

        __restore_interrupts(intflags);
    }
    return RCount;
}

uint32_t RB::GetCurrentDataCount(pRINGBUF RingBuffer)
{
    int32_t DSize = 0;

    if (RingBuffer != nullptr)
    {
        uint32_t intflags = __disable_interrupts();

        if (RingBuffer->Tail == nullptr) DSize = 0;
        else if (RingBuffer->Head == RingBuffer->Tail) DSize = static_cast<int32_t>(RingBuffer->BufferSize);
        else
        {
            DSize = static_cast<int32_t>(
                reinterpret_cast<uintptr_t>(RingBuffer->Head) -
                reinterpret_cast<uintptr_t>(RingBuffer->Tail));

            if (DSize < 0) DSize = static_cast<int32_t>(RingBuffer->BufferSize) + DSize;
        }
        __restore_interrupts(intflags);
    }
    return static_cast<uint32_t>(DSize);
}

uint32_t RB::GetCurrentFreeSpace(pRINGBUF RingBuffer)
{
    uint32_t n = 0;

    if (RingBuffer != nullptr)
    {
        uint32_t intflags = __disable_interrupts();

        n = RingBuffer->BufferSize - GetCurrentDataCount(RingBuffer);
        __restore_interrupts(intflags);
    }
    return n;
}

void RB::FlashBuffer(pRINGBUF RingBuffer)
{
    if (RingBuffer != nullptr)
    {
        uint32_t intflags = __disable_interrupts();

        RingBuffer->Head = RingBuffer->Buffer;
        RingBuffer->Tail = nullptr;
        __restore_interrupts(intflags);
    }
}
