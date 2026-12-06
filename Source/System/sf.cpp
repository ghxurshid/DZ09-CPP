// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2024 - 2022 AJScorp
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
 * Serial Flash driver — C++ translation.
 *
 * Design Patterns:
 *   Strategy — SFI_DeviceCmdAddrWrite is a function pointer that selects
 *   between 3-byte and 4-byte address commands at runtime (OCP: open for
 *   extension via new address modes without touching erase/write logic).
 *
 *   Template Method — SF_Erase orchestrates block-boundary alignment,
 *   blank-check, and sector/block erase in a fixed algorithm; the concrete
 *   erase helpers (SF_EraseBlock4K/32K/64K) fill the variant steps.
 *
 * SOLID:
 *   SRP — owns serial-flash lifecycle (init, read, write, erase) only.
 *   OCP — device config table (DFConfigList) extended by adding rows.
 *   DIP — callers depend on SF_Read/SF_Write/SF_Erase abstractions; the
 *         SFI HAL detail is hidden behind SFI_DeviceCmdAddrWrite pointer.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "sf.h"

extern uintptr_t __ROMBase;

pDFCONFIG FlashConfig;
size_t    FlashCapacity;
boolean   (*SFI_DeviceCmdAddrWrite)(TSFI_CS, uint8_t, uint32_t, uint8_t *, size_t);

/* ---- private helpers (placed in RAM for flash-write safety) -------------- */

static void __ramfunc SF_DevWaitReady(TSFI_CS CS)
{
    uint8_t tmpSR;

    do
    {
        Sfi.DeviceCommandRead(CS, DF_CMD_READ_SR, &tmpSR, 1);
    }
    while (tmpSR & DF_BUSY);
}

static boolean __ramfunc SF_BlankCheck(void *Address, size_t Count)
{
    uint8_t *pData = reinterpret_cast<uint8_t *>(
        reinterpret_cast<uintptr_t>(Address) + reinterpret_cast<uintptr_t>(&__ROMBase));
    uint8_t ns = static_cast<uint8_t>(
        (sizeof(int) - reinterpret_cast<uintptr_t>(Address)) & (sizeof(int) - 1u));

    for (; ns && (Count > 0); Count--, ns--)
        if (*pData++ != 0xFF)
            return false;
    for (; Count >= 4; Count -= 4, pData += 4)
        if (*reinterpret_cast<uint32_t *>(pData) != 0xFFFFFFFFu)
            return false;
    for (; Count > 0; Count--)
        if (*pData++ != 0xFF)
            return false;

    return true;
}

static void __ramfunc SF_EraseBlock64K(TSFI_CS CS, void *Address)
{
    uint32_t intflags = __disable_interrupts();

    Sfi.DeviceCommandWrite(CS, DF_CMD_WREN, nullptr, 0);
    SFI_DeviceCmdAddrWrite(CS, DF_CMD_ERASE_BLOCK64,
                           reinterpret_cast<uintptr_t>(Address), nullptr, 0);
    SF_DevWaitReady(CS);

    __restore_interrupts(intflags);
}

static void __ramfunc SF_EraseBlock32K(TSFI_CS CS, void *Address)
{
    uint32_t intflags = __disable_interrupts();

    Sfi.DeviceCommandWrite(CS, DF_CMD_WREN, nullptr, 0);
    SFI_DeviceCmdAddrWrite(CS, DF_CMD_ERASE_BLOCK32,
                           reinterpret_cast<uintptr_t>(Address), nullptr, 0);
    SF_DevWaitReady(CS);

    __restore_interrupts(intflags);
}

static void __ramfunc SF_EraseBlock4K(TSFI_CS CS, void *Address)
{
    uint32_t intflags = __disable_interrupts();

    Sfi.DeviceCommandWrite(CS, DF_CMD_WREN, nullptr, 0);
    SFI_DeviceCmdAddrWrite(CS, DF_CMD_ERASE_SECTOR,
                           reinterpret_cast<uintptr_t>(Address), nullptr, 0);
    SF_DevWaitReady(CS);

    __restore_interrupts(intflags);
}

static void __ramfunc SF_WriteBlock(TSFI_CS CS, void *Address, uint8_t *Data, size_t Count)
{
    uint32_t intflags = __disable_interrupts();

    Sfi.DeviceCommandWrite(CS, DF_CMD_WREN, nullptr, 0);
    SFI_DeviceCmdAddrWrite(CS, DF_CMD_PAGE_PROG,
                           reinterpret_cast<uintptr_t>(Address), Data, Count);
    SF_DevWaitReady(CS);
    __restore_interrupts(intflags);
}

/* ---- public API ---------------------------------------------------------- */

SF& Sf = SF::GetInstance();

uint32_t __ramfunc SF::DevReadID(TSFI_CS CS)
{
    uint32_t tmpDeviceID = 0;
    uint32_t intflags    = __disable_interrupts();

    Sfi.DeviceCommandRead(CS, DF_CMD_READ_ID, reinterpret_cast<uint8_t *>(&tmpDeviceID), 3);
    __restore_interrupts(intflags);

    return tmpDeviceID;
}

boolean __ramfunc SF::WriteStatus(TSFI_CS CS, uint8_t *Data, size_t Count)
{
    boolean Result = false;

    if ((FlashConfig != nullptr) && (Data != nullptr) && Count)
    {
        uint32_t intflags = __disable_interrupts();

        Result  = Sfi.DeviceCommandWrite(CS, DF_CMD_WREN,     nullptr, 0);
        Result &= Sfi.DeviceCommandWrite(CS, DF_CMD_WRITE_SR, Data, Count);
        __restore_interrupts(intflags);
    }
    return Result;
}

size_t __ramfunc SF::Read(TSFI_CS CS, void *Address, uint8_t *Data, size_t Count)
{
    if ((CS < SFI_CSNUM) && (Data != nullptr) &&
        (reinterpret_cast<uintptr_t>(Address) < FlashCapacity))
    {
        uint8_t *pReadData = reinterpret_cast<uint8_t *>(
            reinterpret_cast<uintptr_t>(&__ROMBase) +
            reinterpret_cast<uintptr_t>(Address));

        Count = min(Count, FlashCapacity - reinterpret_cast<uintptr_t>(Address));
        memcpy(Data, pReadData, Count);
    }
    else Count = 0;

    return Count;
}

size_t __ramfunc SF::Write(TSFI_CS CS, void *Address, uint8_t *Data, size_t Count)
{
    if ((CS < SFI_CSNUM) && (Data != nullptr) &&
        (reinterpret_cast<uintptr_t>(Address) < FlashCapacity))
    {
        uint8_t *bAddress = static_cast<uint8_t *>(Address);

        Count = min(Count, FlashCapacity - reinterpret_cast<uintptr_t>(bAddress));

        while (Count)
        {
            uint32_t nBytes = FlashConfig->PageSize -
                (reinterpret_cast<uintptr_t>(bAddress) & (FlashConfig->PageSize - 1u));

            nBytes = static_cast<uint32_t>(min(min(static_cast<size_t>(nBytes), Count),
                                               static_cast<size_t>(SFI_MAXDATALOAD)));

            SF_WriteBlock(CS, bAddress, Data, nBytes);

            bAddress += nBytes;
            Data     += nBytes;
            Count    -= nBytes;
        }
    }
    else Count = 0;

    return Count;
}

boolean __ramfunc SF::Erase(TSFI_CS CS, void *Address, size_t Count)
{
    boolean Result = false;

    if ((CS < SFI_CSNUM) &&
        (reinterpret_cast<uintptr_t>(Address) < FlashCapacity) &&
        FlashConfig->EraseSupport)
    {
        uint8_t  *bAddress  = static_cast<uint8_t *>(Address);
        uint32_t  AlignMask = (FlashConfig->EraseSupport & BR_4K)  ? BLOCK4K_MASK  :
                              (FlashConfig->EraseSupport & BR_32K) ? BLOCK32K_MASK :
                              (FlashConfig->EraseSupport & BR_64K) ? BLOCK64K_MASK : 0u;

        if (AlignMask)
        {
            size_t   nStart, nEnd, nBlocks;
            uint8_t *pStart = nullptr, *pEnd = nullptr;
            uint32_t blockGranularity =
                (FlashConfig->EraseSupport & BR_4K)  ? 1u  :
                (FlashConfig->EraseSupport & BR_32K) ? 8u  :
                (FlashConfig->EraseSupport & BR_64K) ? 16u : 0u;

            Count   = min(Count, FlashCapacity - reinterpret_cast<uintptr_t>(bAddress));
            nStart  = reinterpret_cast<uintptr_t>(bAddress) & AlignMask;
            bAddress = reinterpret_cast<uint8_t *>(
                reinterpret_cast<uintptr_t>(bAddress) & ~static_cast<uintptr_t>(AlignMask));
            nBlocks = (nStart + Count + AlignMask) / (AlignMask + 1u);
            nEnd    = nBlocks * (AlignMask + 1u) - (nStart + Count);

            nBlocks *= blockGranularity;

            if (nStart && !SF_BlankCheck(bAddress, nStart) &&
                ((pStart = static_cast<uint8_t *>(malloc(nStart))) != nullptr))
                Read(CS, bAddress, pStart, nStart);

            if (nEnd && !SF_BlankCheck(
                reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(bAddress) + nStart + Count),
                nEnd) &&
                ((pEnd = static_cast<uint8_t *>(malloc(nEnd))) != nullptr))
                Read(CS,
                    reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(bAddress) + nStart + Count),
                    pEnd, nEnd);

            while (nBlocks)
            {
                if ((FlashConfig->EraseSupport & BR_64K) &&
                    !(reinterpret_cast<uintptr_t>(bAddress) & BLOCK64K_MASK) &&
                    (nBlocks >= 16))
                {
                    if (!SF_BlankCheck(bAddress, BLOCK64K_MASK + 1u))
                        SF_EraseBlock64K(CS, bAddress);
                    nBlocks  -= 16;
                    bAddress += BLOCK64K_MASK + 1;
                }
                else if ((FlashConfig->EraseSupport & BR_32K) &&
                         !(reinterpret_cast<uintptr_t>(bAddress) & BLOCK32K_MASK) &&
                         (nBlocks >= 8))
                {
                    if (!SF_BlankCheck(bAddress, BLOCK32K_MASK + 1u))
                        SF_EraseBlock32K(CS, bAddress);
                    nBlocks  -= 8;
                    bAddress += BLOCK32K_MASK + 1;
                }
                else
                {
                    if (!SF_BlankCheck(bAddress, BLOCK4K_MASK + 1u))
                        SF_EraseBlock4K(CS, bAddress);
                    nBlocks--;
                    bAddress += BLOCK4K_MASK + 1;
                }
            }

            bAddress = reinterpret_cast<uint8_t *>(
                reinterpret_cast<uintptr_t>(Address) & ~static_cast<uintptr_t>(AlignMask));

            if (pStart != nullptr)
            {
                Write(CS, bAddress, pStart, nStart);
                free(pStart);
            }
            if (pEnd != nullptr)
            {
                Write(CS,
                    reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(bAddress) + nStart + Count),
                    pEnd, nEnd);
                free(pEnd);
            }
            Result = true;
        }
    }
    return Result;
}

size_t SF::GetCapacity()
{
    return FlashCapacity;
}

boolean SF::Initialize()
{
    boolean Result = false;

    do
    {
        uint32_t  DeviceID = DevReadID(SFI_CS0);
        TSFIMODE  ItfMode  = Sfi.GetInterfaceMode(SFI_CS0);
        pDFCONFIG pConfig  = const_cast<pDFCONFIG>(DFConfigList);
        const char *s;

        if      (ItfMode == SFM_SPI) s = "SPI";
        else if (ItfMode == SFM_QPI) s = "QPI";
        else
        {
            DebugPrint(" Current interface mode: UNKNOWN!\r\n");
            break;
        }
        DebugPrint(" Current interface mode: %s\r\n", s);

        if (DeviceID && (DeviceID != 0xFFFFFFFFu))
            DebugPrint(" Found device with ID: (0x%02X, 0x%02X, 0x%02X)\r\n",
                       DeviceID & 0xFFu,
                       (DeviceID >> 8) & 0xFFu,
                       (DeviceID >> 16) & 0xFFu);
        else
        {
            DebugPrint(" Something went wrong, can not read device ID!\r\n");
            break;
        }

        FlashConfig          = nullptr;
        FlashCapacity        = 0;
        SFI_DeviceCmdAddrWrite = nullptr;

        while (pConfig->DeviceID != 0)
            if (pConfig->DeviceID == DeviceID)
            {
                FlashConfig = pConfig;
                DebugPrint(" Found supported device \"%s\"\r\n", FlashConfig->DeviceName);
                break;
            }
            else pConfig++;

        if (FlashConfig != nullptr)
        {
            FlashCapacity          = pConfig->PageSize * pConfig->TotalPages;
            SFI_DeviceCmdAddrWrite = pConfig->Address4Bytes ?
                                     &SFI::DeviceCmdAddr4Write :
                                     &SFI::DeviceCmdAddr3Write;

            DebugPrint(" Total capacity - %u KiB\r\n",
                       static_cast<unsigned>(FlashCapacity >> 10));

            DebugPrint(" Applying SF device configuration...");
            Sfi.ConfigureInterface(SFI_CS0, pConfig);
            DebugPrint("Complete.\r\n");
        }
        else
        {
            DebugPrint(" No configuration found for device (0x%02X, 0x%02X, 0x%02X)\r\n",
                       DeviceID & 0xFFu,
                       (DeviceID >> 8) & 0xFFu,
                       (DeviceID >> 16) & 0xFFu);
            break;
        }
        Result = true;
    }
    while (0);

    if (!Result) DebugPrint(" SFI initialization failed.\r\n");

    return Result;
}
