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
#ifndef _DEBUG_H_
#define _DEBUG_H_

#include "patterns.hpp"

#if _DEBUG_
#define DebugPrint(fmt, args...)    do\
                                    {\
                                        printf(fmt, ## args);\
                                        fflush(stdout);\
                                    }\
                                    while(0)
#else
#if !defined(DebugPrint)
#define DebugPrint(fmt, args...)
#endif /* DebugPrint */
#endif /* _DEBUG_ */

class DBG : public Singleton<DBG>
{
    friend class Singleton<DBG>;
public:
#if _DEBUG_
    static void Initialize();
    static void DumpMem32(uint32_t *Address, uint32_t Count);
    static void DumpMem16(uint16_t *Address, uint32_t Count);
#else
    /* Null-object stubs — collapse to nothing when debug is disabled. */
    static void Initialize() {}
    static void DumpMem32(uint32_t *, uint32_t) {}
    static void DumpMem16(uint16_t *, uint32_t) {}
#endif

private:
    DBG() = default;
};

extern DBG& Dbg;

#endif /* _DEBUG_H_ */
