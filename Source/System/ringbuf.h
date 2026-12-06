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
#ifndef _RINGBUF_H_
#define _RINGBUF_H_

typedef struct tag_RINGBUF
{
    uint8_t  *Head;
    uint8_t  *Tail;
    uint32_t BufferSize;
    uint8_t  Buffer[];
} TRINGBUF, *pRINGBUF;

#include "patterns.hpp"

class RB : public Singleton<RB>
{
    friend class Singleton<RB>;
public:
    static pRINGBUF Create(uint32_t BufferSize);
    static pRINGBUF Destroy(pRINGBUF RingBuffer);
    static uint32_t WriteByte(pRINGBUF RingBuffer, uint8_t Data);
    static uint32_t WriteData(pRINGBUF RingBuffer, uint8_t *Data, uint32_t Count);
    static uint32_t ReadByte(pRINGBUF RingBuffer, uint8_t *Data);
    static uint32_t ReadData(pRINGBUF RingBuffer, uint8_t *Data, uint32_t Count);
    static uint32_t GetCurrentDataCount(pRINGBUF RingBuffer);
    static uint32_t GetCurrentFreeSpace(pRINGBUF RingBuffer);
    static void     FlashBuffer(pRINGBUF RingBuffer);

private:
    RB() = default;
};

extern RB& Rb;

#endif /* _RINGBUF_H_ */
