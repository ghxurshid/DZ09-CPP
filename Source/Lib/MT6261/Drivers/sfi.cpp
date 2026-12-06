/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * SFI — Serial Flash Interface (low-level MAC for the boot SPI flash)
 *
 * Purpose:
 *   Direct hardware MAC (Memory-Address Command) driver for the GD25LQ64
 *   serial flash that holds the firmware. Sits below the higher-level
 *   `SF` class — SF formats READ/WRITE/ERASE commands and pushes them
 *   into SFI which talks to the silicon. Used during boot to fetch the
 *   2nd-stage image, and at runtime by Settings + (eventually) user
 *   resources stored in SF.
 *
 * Public API:
 *   GetInterfaceMode(CS)               current MAC mode (SPI / dual / quad)
 *   ConfigureInterface(CS, DFConfig)   apply manufacturer-specific timings
 *   DeviceCommandRead(CS, cmd, buf, n) one-byte cmd, read n bytes
 *   DeviceCommandWrite(CS, cmd, buf,n) one-byte cmd, write n bytes
 *   DeviceCmdAddr3Write / DeviceCmdAddr4Write(CS, cmd, addr, buf, n)
 *                                      cmd + 3- or 4-byte address + data
 *
 * Threats / hazards:
 *   - Some routines are placed in __ramfunc — they must NOT execute from
 *     SF while SF itself is being reprogrammed (flash cannot read while
 *     being written). The linker script puts these in TCM/RAM at boot.
 *     Do not refactor without checking they stay out of XIP.
 *   - Erase / write commands need DF_CMD_WREN beforehand; the higher-
 *     level SF wrapper handles that. Calling DeviceCmdAddr3Write with
 *     a write opcode without WREN silently does nothing.
 *   - Polling for DF_BUSY=0 after writes can take ms — the watchdog
 *     must be fed during long erases (RestartWDT between sectors).
 *   - CS argument: only SFI_CS0 is wired on this board. Other values
 *     return immediately or hit undefined hardware.
 *
 * Design Patterns:
 *   Singleton — one SFI MAC on the SoC.
 * SOLID:
 *   SRP — silicon-level command framing only; SF owns higher protocol.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "sfi.h"

SFI& Sfi = SFI::GetInstance();

void __ramfunc SFI::MaskAHBChannel(boolean Mask)
{
    if (Mask) RW_SFI_MISC_CTL3 = RW_SFI_MISC_CTL3 | SFI_CH2_TRANS_MASK;
    else      RW_SFI_MISC_CTL3 = RW_SFI_MISC_CTL3 & ~SFI_CH2_TRANS_MASK;
}

void __ramfunc SFI::MACEnable(TSFI_CS CS)
{
    uint32_t Value;

    MaskAHBChannel(true);

    Value = RW_SFI_MAC_CTL;
    if (GetInterfaceMode(CS) == SFM_QPI)
        Value |= SFI_MAC_SIO_SEL;

    Value |= SFI_MAC_EN;

    while(!(RW_SFI_MISC_CTL3 & SFI_CH2_TRANS_IDLE)) {}
    while(!(RW_SFI_MISC_CTL & SFI_REQ_IDLE)) {}

    RW_SFI_MAC_CTL = Value;
}

void __ramfunc SFI::MACTrigger(TSFI_CS CS)
{
    (void)CS;
    RW_SFI_MAC_CTL = RW_SFI_MAC_CTL | SFI_TRIG | SFI_MAC_EN;

    while(!(RW_SFI_MAC_CTL & SFI_WIP_READY)) {}
    while(RW_SFI_MAC_CTL & SFI_WIP) {}
}

void __ramfunc SFI::MACLeave()
{
    RW_SFI_MAC_CTL &= ~(SFI_TRIG | SFI_MAC_SIO_SEL | SFI_MAC_SEL);
    while(RW_SFI_MAC_CTL & SFI_WIP_READY) {}

    RW_SFI_MAC_CTL &= ~SFI_MAC_EN;
    while(RW_SFI_MAC_CTL & SFI_MAC_EN) {}

    MaskAHBChannel(false);
}

void __ramfunc SFI::MACWaitReady(TSFI_CS CS)
{
    MACTrigger(CS);
    MACLeave();
}

void __ramfunc SFI::SendCmdList(TSFI_CS CS, uint8_t *CmdList)
{
    while(*CmdList)
    {
        DeviceCommandWrite(CS, CmdList[1], &CmdList[2], *CmdList - 1);
        CmdList += *CmdList + 1;
    }
}

TSFIMODE __ramfunc SFI::GetInterfaceMode(TSFI_CS CS)
{
    if (CS == SFI_CS0) return (RW_SFI_DIRECT_CTL & SFI_QPI_EN) ? SFM_QPI : SFM_SPI;
    else return SFM_UNKNOWN;
}

boolean __ramfunc SFI::DeviceCommandRead(TSFI_CS CS, uint8_t Command, uint8_t *InData, size_t InCount)
{
    if (CS < SFI_CSNUM)
    {
        if (InData == nullptr) InCount = 0;
        else if (InCount >= SFI_GPRAMSIZE - 1)
            InCount = SFI_GPRAMSIZE - 1;

        RW_SFI_GPRAM_DATA(0) = Command;
        RW_SFI_MAC_OUTL = 1;
        RW_SFI_MAC_INL = InCount;
        MACEnable(CS);
        MACWaitReady(CS);

        if ((InData != nullptr) && InCount)
        {
            uint32_t GPRAMPtr = 0;
            uint32_t i = 1, tmpData = RW_SFI_GPRAM_DATA(GPRAMPtr++) >> 8;

            while(InCount)
            {
                for(; (i < 4) && InCount; i++, InCount--)
                {
                    *InData++ = tmpData;
                    tmpData >>= 8;
                }
                i = 0;
                tmpData = RW_SFI_GPRAM_DATA(GPRAMPtr++);
            }
        }
        return true;
    }
    else return false;
}

boolean __ramfunc SFI::DeviceCommandWrite(TSFI_CS CS, uint8_t Command, uint8_t *OutData, size_t OutCount)
{
    if (CS < SFI_CSNUM)
    {
        size_t TotalLength = 1;

        if ((OutData != nullptr) && OutCount)
        {
            uint32_t tmpData = Command, GPRAMPtr = 0;
            uint32_t i = 8;

            if (OutCount >= SFI_GPRAMSIZE - TotalLength)
                OutCount = SFI_GPRAMSIZE - TotalLength;

            TotalLength += OutCount;

            while(OutCount)
            {
                for(; (i < 32) && OutCount; i += 8, OutCount--)
                {
                    tmpData |= *OutData++ << i;
                }
                i = 0;
                RW_SFI_GPRAM_DATA(GPRAMPtr++) = tmpData;
                tmpData = 0;
            }
        }
        else RW_SFI_GPRAM_DATA(0) = Command;

        MACEnable(CS);
        RW_SFI_MAC_OUTL = TotalLength;
        RW_SFI_MAC_INL = 0;
        MACWaitReady(CS);

        return true;
    }
    else return false;
}

boolean __ramfunc SFI::DeviceCmdAddr3Write(TSFI_CS CS, uint8_t Command, uint32_t Address,
        uint8_t *OutData, size_t OutCount)
{
    if (CS < SFI_CSNUM)
    {
        uint32_t GPRAMPtr = 0;
        uint32_t tmpData = swab32(Address) & ~0x000000FF | Command;
        size_t   TotalLength = 4;

        RW_SFI_GPRAM_DATA(GPRAMPtr++) = tmpData;

        if ((OutData != nullptr) && OutCount)
        {
            uint32_t i;

            if (OutCount >= SFI_GPRAMSIZE - TotalLength)
                OutCount = SFI_GPRAMSIZE - TotalLength;

            TotalLength += OutCount;

            while(OutCount)
            {
                tmpData = 0;
                for(i = 0; (i < 32) && OutCount; i += 8, OutCount--)
                {
                    tmpData |= *OutData++ << i;
                }
                RW_SFI_GPRAM_DATA(GPRAMPtr++) = tmpData;
            }
        }

        MACEnable(CS);
        RW_SFI_MAC_OUTL = TotalLength;
        RW_SFI_MAC_INL = 0;
        MACWaitReady(CS);

        return true;
    }
    else return false;
}

boolean __ramfunc SFI::DeviceCmdAddr4Write(TSFI_CS CS, uint8_t Command, uint32_t Address,
        uint8_t *OutData, size_t OutCount)
{
    if (CS < SFI_CSNUM)
    {
        uint32_t GPRAMPtr = 0;
        uint32_t tmpData = Address & 0x000000FF;
        size_t   TotalLength = 5;

        Address = swab32(Address);
        RW_SFI_GPRAM_DATA(GPRAMPtr++) = (Address << 8) | Command;

        if ((OutData != nullptr) && OutCount)
        {
            uint32_t i = 8;

            if (OutCount >= SFI_GPRAMSIZE - TotalLength)
                OutCount = SFI_GPRAMSIZE - TotalLength;

            TotalLength += OutCount;

            while(OutCount)
            {
                for(; (i < 32) && OutCount; i += 8, OutCount--)
                {
                    tmpData |= *OutData++ << i;
                }
                i = 0;
                RW_SFI_GPRAM_DATA(GPRAMPtr++) = tmpData;
                tmpData = 0;
            }
        }
        else RW_SFI_GPRAM_DATA(0) = tmpData;

        MACEnable(CS);
        RW_SFI_MAC_OUTL = TotalLength;
        RW_SFI_MAC_INL = 0;
        MACWaitReady(CS);

        return true;
    }
    else return false;
}

boolean __ramfunc SFI::ConfigureInterface(TSFI_CS CS, pDFCONFIG Config)
{
    if ((CS < SFI_CSNUM) && (Config != nullptr))
    {
        TDFCONFIG NewConfig = *Config;
        uint32_t  intflags = __disable_interrupts();
        uint32_t  tmpValue;

        SendCmdList(CS, NewConfig.PreInitSequence);

        RW_SFI_MAC_CTL = NewConfig.SFI_MAC_CTL;
        RW_SFI_DIRECT_CTL = NewConfig.SFI_DIRECT_CTL;
        RW_SFI_MISC_CTL = NewConfig.SFI_MISC_CTL;
        RW_SFI_MISC_CTL2 = NewConfig.SFI_MISC_CTL2;
        RW_SFI_DLY_CTL2 = NewConfig.SFI_DLY_CTL_2;
        RW_SFI_DLY_CTL3 = NewConfig.SFI_DLY_CTL_3;

        tmpValue = SFIO_CFG0 & 0xFFF8FFF8;
        SFIO_CFG0 = tmpValue | NewConfig.DRIVING;
        tmpValue = SFIO_CFG1 & 0xFFF8FFF8;
        SFIO_CFG1 = tmpValue | NewConfig.DRIVING;
        tmpValue = SFIO_CFG2 & 0xFFF8FFF8;
        SFIO_CFG2 = tmpValue | NewConfig.DRIVING;

        SendCmdList(CS, NewConfig.PostInitSequence);

        __restore_interrupts(intflags);
        return true;
    }
    else return false;
}
