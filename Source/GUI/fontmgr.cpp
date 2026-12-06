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
 * FontMgr — see fontmgr.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "fontmgr.h"

FontMgr& Fm = FontMgr::GetInstance();

pBFC_FONT FontMgr::Slots[FS_NUMSLOTS] = { nullptr, nullptr, nullptr, nullptr };
boolean   FontMgr::Ready              = false;

pBFC_FONT FontMgr::Default()
{
    /* The one font guaranteed to be linked in via Resource/fontlib.a. */
    return reinterpret_cast<pBFC_FONT>(const_cast<BFC_FONT *>(&fontCourier20h));
}

void FontMgr::Initialize()
{
    pBFC_FONT Def = Default();

    /* Until additional sizes ship in fontlib.a all slots map to the
     * default. Callers can still use semantic roles and will pick up
     * the new sizes automatically when this table is updated. */
    Slots[FS_SMALL]  = Def;
    Slots[FS_BODY]   = Def;
    Slots[FS_LARGE]  = Def;
    Slots[FS_XLARGE] = Def;

    Ready = true;
    DebugPrint("FontMgr: %u slots registered\r\n", static_cast<unsigned>(FS_NUMSLOTS));
}

void FontMgr::Register(TFONTSLOT Slot, pBFC_FONT Font)
{
    if (Slot >= FS_NUMSLOTS) return;
    Slots[Slot] = (Font != nullptr) ? Font : Default();
}

pBFC_FONT FontMgr::Get(TFONTSLOT Slot) const
{
    if (!Ready || (Slot >= FS_NUMSLOTS) || (Slots[Slot] == nullptr))
        return Default();
    return Slots[Slot];
}
