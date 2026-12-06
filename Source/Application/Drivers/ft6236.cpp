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
 * FT6236 capacitive touch controller driver — C++ translation.
 *
 * Design Patterns:
 *   Observer — FT6236_ISR reads raw touch data and posts ET_PEN* events to
 *   the EventManager queue; the GUI is the subscriber.
 *
 * SOLID:
 *   SRP — owns FT6236 hardware access and interrupt service only.
 *   DIP — callers depend on the generic Em.PostEvent / Nvic.RegisterEINT
 *         abstractions rather than on the chip register map directly.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "appconfig.h"
#include "ft6236.h"

/* Software I2C pin assignment for this module */
#ifdef SWI2C_SCL
#undef SWI2C_SCL
#endif
#ifdef SWI2C_SDA
#undef SWI2C_SDA
#endif
#ifdef SWI2C_BITDELAY
#undef SWI2C_BITDELAY
#endif

#define SWI2C_SDA       CPT_SDA
#define SWI2C_SCL       CPT_SCL
#define SWI2C_HALFBIT   1
#define SWI2C_BITDELAY  (2 * SWI2C_HALFBIT)

FT6236& Ft6236 = FT6236::GetInstance();

static boolean FT6236_PenPressed[FT6236_NUMPOFOINTS];
static TPOINT  FT6236_PenCoordinates[FT6236_NUMPOFOINTS];

static boolean FT6236_ReadData(uint8_t Register, uint8_t *Data, uint32_t Count)
{
    if (Data == nullptr) return false;
    if (Count)
    {
        boolean Res;

        SW_I2C_READDATA(FT6236_ADDRESS, Register, Data, Count, Res);
        return Res;
    }
    return true;
}

static void FT6236_ISR(void)
{
    uint8_t  TPData[6 * FT6236_NUMPOFOINTS + 1]; /* TD_STATUS + 6 bytes per point */
    uint32_t i, p;

    if (FT6236_ReadData(TD_STATUS, TPData, sizeof(TPData)))
    {
        for (i = 0; i < FT6236_NUMPOFOINTS; i++)
        {
            TPENEVENT TSEvent;

            p = i * 6u + 1u;
            TSEvent.PenIndex = TP_ID(TPData[p + 0x02u]);
            if (TSEvent.PenIndex >= FT6236_NUMPOFOINTS) continue;

            TSEvent.PXY.x = static_cast<int16_t>(PXHigh(TPData[p + 0x00u]) | TPData[p + 0x01u]);
            TSEvent.PXY.y = static_cast<int16_t>(PYHigh(TPData[p + 0x02u]) | TPData[p + 0x03u]);

            switch (PEventVal(TPData[p + 0x00u]))
            {
            case PE_PRESS:
                FT6236_PenCoordinates[TSEvent.PenIndex] = TSEvent.PXY;
                FT6236_PenPressed[TSEvent.PenIndex] = true;
                Em.PostEvent(ET_PENPRESS, nullptr, &TSEvent, sizeof(TPENEVENT));
                break;
            case PE_LIFTUP:
                if (FT6236_PenPressed[TSEvent.PenIndex])
                    Em.PostEvent(ET_PENRELEASE, nullptr, &TSEvent, sizeof(TPENEVENT));
                FT6236_PenPressed[TSEvent.PenIndex] = false;
                break;
            case PE_CONTACT:
                if (FT6236_PenPressed[TSEvent.PenIndex] &&
                        (FT6236_PenCoordinates[TSEvent.PenIndex].x != TSEvent.PXY.x) &&
                        (FT6236_PenCoordinates[TSEvent.PenIndex].y != TSEvent.PXY.y))
                {
                    FT6236_PenCoordinates[TSEvent.PenIndex] = TSEvent.PXY;
                    Em.PostEvent(ET_PENMOVE, nullptr, &TSEvent, sizeof(TPENEVENT));
                }
                break;
            case PE_NOEVENT:
                break;
            }
        }
    }
}

boolean FT6236::Initialize()
{
    boolean DeviceFound;

    DebugPrint(" TS driver initialization...");

    SetupSW_I2C_SCL(CPT_SCL, CPT_SCL_MODE);
    SetupSW_I2C_SDA(CPT_SDA, CPT_SDA_MODE);

    GPIO_SETMODE(CPT_RST, CPT_RST_MODE);
    GPIO_SETDIROUT(CPT_RST);

    GPIO_SETMODE(CPT_INT, CPT_INT_MODE);

    GPIO_DATAOUT(CPT_RST, 0);
    Usc.Pause_us(10000);
    GPIO_DATAOUT(CPT_RST, 1);

    SW_I2C_CHECKDEVICE(FT6236_ADDRESS, DeviceFound);
    if (DeviceFound &&
        Nvic.RegisterEINT(CPT_INT_NUM, FT6236_ISR, EINT_SENS_EDGE, EINT_POLLOW, 0, false))
    {
        Nvic.EnableEINT(CPT_INT_NUM);
        DebugPrint("found at address 0x%02X - Complete.\r\n", FT6236_ADDRESS);
        return true;
    }
    DebugPrint("Failed!\r\n");
    return false;
}

void FT6236::Sleep()
{
}

void FT6236::Resume()
{
}
