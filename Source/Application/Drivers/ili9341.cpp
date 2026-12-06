// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2025 - 2019 AJScorp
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
 * ILI9341 LCD controller driver — C++ translation.
 *
 * Design Patterns:
 *   Template Method — SetOutputWindow allocates and fills a command buffer
 *   following a fixed protocol (CASET → RASET → RAMWR); callers pass only
 *   the rectangle.
 *
 * SOLID:
 *   SRP — owns ILI9341 hardware command sequences only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "appconfig.h"
#include "ili9341.h"

ILI9341& Ili9341 = ILI9341::GetInstance();

boolean ILI9341::Initialize()
{
    Lcdif.WriteCommand(ILI9341_PCONTROL1);
    Lcdif.WriteData(VRH(0x23));

    Lcdif.WriteCommand(ILI9341_PCONTROL2);
    Lcdif.WriteData(BT(0x10));

    Lcdif.WriteCommand(ILI9341_VCOMCONTROL1);
    Lcdif.WriteData(VMH(0x3E));
    Lcdif.WriteData(VMH(0x28));

    Lcdif.WriteCommand(ILI9341_MADCTL);
    Lcdif.WriteData(MC_RGB);

    Lcdif.WriteCommand(ILI9341_PIXFMT);
    Lcdif.WriteData(DPI(DPI18bit) | DBI(DBI18bit));

    Lcdif.WriteCommand(ILI9341_FRAMERATE);
    Lcdif.WriteData(DIVA(0x00));
    Lcdif.WriteData(RTNA(0x18));

    Lcdif.WriteCommand(ILI9341_DFUNCCONTROL);
    Lcdif.WriteData(PTG(0x02) | PT(0x00));
    Lcdif.WriteData(REV | ISC(0x02));
    Lcdif.WriteData(NL(0x1D));

    Lcdif.WriteCommand(ILI9341_SLPOUT);
    Lcdif.WriteCommand(ILI9341_DISPON);

    return true; /* ID read not supported; assume success */
}

void ILI9341::SleepLCD()
{
    Lcdif.WriteCommand(ILI9341_DISPOFF);
    Lcdif.WriteCommand(ILI9341_SLPIN);
}

void ILI9341::ResumeLCD()
{
    Lcdif.WriteCommand(ILI9341_SLPOUT);
    Lcdif.WriteCommand(ILI9341_DISPON);
}

pLCDCMD ILI9341::SetOutputWindow(pRECT Rct)
{
    pLCDCMD Command = nullptr;

    if (Rct != nullptr)
    {
        uint32_t i = 0;

        Command = static_cast<pLCDCMD>(
            malloc(sizeof(TLCDCMD) + ILI9341_SETWINCMDSIZE * sizeof(uint32_t)));
        if (Command != nullptr)
        {
            Command->CMDCount   = ILI9341_SETWINCMDSIZE;
            Command->UpdateRect = *Rct;

            Command->CmdArray[i++] = LCDIF_COMM(ILI9341_CASET) | LCDIF_CMD;
            Command->CmdArray[i++] = LCDIF_COMM(CASSH(Rct->l))  | LCDIF_DATA;
            Command->CmdArray[i++] = LCDIF_COMM(CASSL(Rct->l))  | LCDIF_DATA;
            Command->CmdArray[i++] = LCDIF_COMM(CASEH(Rct->r))  | LCDIF_DATA;
            Command->CmdArray[i++] = LCDIF_COMM(CASEL(Rct->r))  | LCDIF_DATA;

            Command->CmdArray[i++] = LCDIF_COMM(ILI9341_RASET)  | LCDIF_CMD;
            Command->CmdArray[i++] = LCDIF_COMM(RASSH(Rct->t + ILI9341_ROWSHIFT)) | LCDIF_DATA;
            Command->CmdArray[i++] = LCDIF_COMM(RASSL(Rct->t + ILI9341_ROWSHIFT)) | LCDIF_DATA;
            Command->CmdArray[i++] = LCDIF_COMM(RASEH(Rct->b + ILI9341_ROWSHIFT)) | LCDIF_DATA;
            Command->CmdArray[i++] = LCDIF_COMM(RASEL(Rct->b + ILI9341_ROWSHIFT)) | LCDIF_DATA;

            Command->CmdArray[i++] = LCDIF_COMM(ILI9341_RAMWR)  | LCDIF_CMD;
        }
    }
    return Command;
}
