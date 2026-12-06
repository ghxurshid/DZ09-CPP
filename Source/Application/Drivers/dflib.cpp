// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 AJScorp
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
 * Device flash configuration table — C++ translation.
 *
 * Design Patterns:
 *   Table-Driven (Data-Driven Design) — DFConfigList is a null-terminated
 *   array of device descriptors; SF_Initialize searches it at runtime so
 *   new flash chips only need a new table entry (OCP).
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"

uint8_t GD25LQ64PRE[]  = {0x01, 0x06, 0x01, 0x50, 0x03, 0x01, 0x02, 0x02,
                           0x01, 0x38, 0x00};
uint8_t GD25LQ64POST[] = {0x02, 0xC0, 0x22, 0x00};

/* GD25LQ32 (4 MiB) — the 32 Mbit member of the same GigaDevice 1.8 V
 * family as the GD25LQ64: identical command set (QE in SR2 via 01h, 50h
 * volatile write enable, 38h enter QPI, C0h read parameters), so it shares
 * the init sequences and SFI timing. Added for the MT6260DA / 4 MiB board.
 * Any other part is reported on UART ("No configuration found for device
 * (0x.., 0x.., 0x..)") and left in the mode the boot ROM configured — add a
 * verified entry for it rather than guessing: a wrong QPI sequence breaks
 * execute-in-place immediately. */
const TDFCONFIG DFConfigList[] =
{
    {
        0x001760C8u, const_cast<char *>("GD25LQ64"), false, 256, 32768, static_cast<TBSRANGE>(BR_64K | BR_32K | BR_4K),
        GD25LQ64PRE, GD25LQ64POST,
        0x00010000u, 0x0C0B5771u, 0x52F80210u, 0x00000001u, 0x00000000u,
        0x13000013u, 0x00040004u
    },
    {
        0x001660C8u, const_cast<char *>("GD25LQ32"), false, 256, 16384, static_cast<TBSRANGE>(BR_64K | BR_32K | BR_4K),
        GD25LQ64PRE, GD25LQ64POST,
        0x00010000u, 0x0C0B5771u, 0x52F80210u, 0x00000001u, 0x00000000u,
        0x13000013u, 0x00040004u
    },
    { 0x00000000u }
};
