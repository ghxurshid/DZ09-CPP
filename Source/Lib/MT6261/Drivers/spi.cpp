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
 * SPI — generic DMA-driven SPI master
 *
 * Purpose:
 *   Drives the MT6261's general-purpose SPI controller for non-LCD,
 *   non-SF peripherals (sensors, external flash on alternate buses,
 *   user mods). The LCD uses its own LCDIF SIF; the boot serial flash
 *   has its own SFI master — SPI is only for "other things on SPI".
 *
 * Public API:
 *   EnableInterface() / DisableInterface()
 *   SetupCS(active_high, hw/sw_cs)
 *   SetupSpeed(hz)                    capped at SPIMAXSPEED (32 MHz).
 *   SetupEndian(msb_first)
 *   SetupInterface(mode_flags)        CPOL/CPHA + 3- vs 4-wire.
 *   RXTXDataBufferDMA(tx, rx, len)    full-duplex DMA transfer; blocks
 *                                     until WaitBusy() observes idle.
 *                                     Max payload SPIMAXPACKETLENGTH=1024.
 *
 * Threats / hazards:
 *   - DMA buffers MUST live in CPU-coherent RAM. Cached SRAM segments
 *     produce stale reads — pre-clean / post-invalidate the cache or
 *     keep the buffer in a non-cached region.
 *   - Buffer length > SPIMAXPACKETLENGTH is silently truncated — caller
 *     must loop.
 *   - The block enters BUSY state on transfer start and clears on
 *     completion. `WaitBusy()` spins; if the peripheral's clock got
 *     gated by PCTL mid-transfer it will hang forever.
 *   - There is no per-instance state for multiple chip-selects — the
 *     caller must serialise transfers if multiple targets share the bus.
 *   - Touching the SPI registers from ISR context while a DMA transfer
 *     is mid-flight is undefined.
 *
 * Design Patterns:
 *   Singleton — one SPI master.
 * SOLID:
 *   SRP — bit-level transfers; chip-select sequencing belongs to per-
 *         device drivers.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "spi.h"

#define SPIMAXSPEED                 32000000
#define SPIMAXPACKETLENGTH          1024

SPI& Spi = SPI::GetInstance();

boolean SPI::WaitBusy()
{
    while(!(SPI_STATUS2 & SPI_STAT2_BUSY)) {}

    return true;
}

void SPI::Reset()
{
    if (Pctl.GetPeripheralPowerStatus(PD_SPI))
    {
        SPI_CMD |= SPI_CMD_RST;
        SPI_CMD &= ~SPI_CMD_RST;
    }
}

boolean SPI::SetupRXTX_DMA(void *RX_Dst, void *TX_Src)
{
    boolean Result = false;

    if (RX_Dst != nullptr)
    {
        SPI_RX_DST = reinterpret_cast<uint32_t>(RX_Dst);
        SPI_CMD |= SPI_RX_DMA_EN;
        Result = true;
    }
    else SPI_CMD &= ~SPI_RX_DMA_EN;

    if (TX_Src != nullptr)
    {
        SPI_TX_SRC = reinterpret_cast<uint32_t>(TX_Src);
        SPI_CMD |= SPI_TX_DMA_EN;
        Result = true;
    }
    else SPI_CMD &= ~SPI_TX_DMA_EN;

    return Result;
}

void SPI::EnableInterface()
{
    Pctl.PowerUp(PD_SPI);
    Reset();
}

void SPI::DisableInterface()
{
    Reset();
    Pctl.PowerDown(PD_SPI);
}

void SPI::SetupCS(uint8_t CSSetTime, uint8_t CSHoldTime, uint8_t CSIdleTime)
{
    if (Pctl.GetPeripheralPowerStatus(PD_SPI) && WaitBusy())
        SPI_CON0 = (SPI_CON0 & ~(SPI_CON0_SETTIME(-1) | SPI_CON0_HOLDTIME(-1)) | SPI_CON1_CSIDLE(-1)) |
                   SPI_CON0_SETTIME(CSSetTime) | SPI_CON0_HOLDTIME(CSHoldTime) | SPI_CON1_CSIDLE(CSIdleTime);
}

void SPI::SetupSpeed(uint32_t Speed)
{
    if (Pctl.GetPeripheralPowerStatus(PD_SPI) && WaitBusy())
    {
        uint32_t nTicks;

        Speed = min(Speed, SPIMAXSPEED);
        nTicks = min(510, ((2 * SPIMAXSPEED + Speed / 2) / Speed) - 2);
        SPI_CON0 = (SPI_CON0 & ~(SPI_CON0_HIGHTIME(-1) | SPI_CON0_LOWTIME(-1))) |
                   SPI_CON0_HIGHTIME(nTicks / 2) | SPI_CON0_LOWTIME(nTicks / 2 + (nTicks & 1));
    }
}

void SPI::SetupEndian(boolean RXReverse, boolean TXReverse, boolean RXMSB, boolean TXMSB)
{
    if (Pctl.GetPeripheralPowerStatus(PD_SPI) && WaitBusy())
    {
        uint32_t tmpCMD = SPI_CMD & ~(SPI_CMD_RX_ENDIAM | SPI_CMD_TX_ENDIAM |
                                      SPI_CMD_RXMSBF | SPI_CMD_TXMSBF);

        if (RXReverse) tmpCMD |= SPI_CMD_RX_ENDIAM;
        if (TXReverse) tmpCMD |= SPI_CMD_TX_ENDIAM;
        if (RXMSB) tmpCMD |= SPI_CMD_RXMSBF;
        if (TXMSB) tmpCMD |= SPI_CMD_TXMSBF;
        SPI_CMD = tmpCMD;
    }
}

void SPI::SetupInterface(TSCPOL CPOL, TSCPHA CPHA, boolean CSDeassertEn)
{
    if (Pctl.GetPeripheralPowerStatus(PD_SPI) && WaitBusy())
    {
        uint32_t tmpCMD = SPI_CMD & ~(SPI_CMD_CPHA_1 | SPI_CMD_CPOL_1 |
                                      SPI_CMD_CS_DEASSERT_EN);

        if (CPOL == CPOL_1) tmpCMD |= SPI_CMD_CPOL_1;
        if (CPHA == CPHA_1) tmpCMD |= SPI_CMD_CPHA_1;
        if (CSDeassertEn) tmpCMD |= SPI_CMD_CS_DEASSERT_EN;
        SPI_CMD = tmpCMD;
    }
}

boolean SPI::RXTXDataBufferDMA(void *RXData, void *TXData, uint32_t Count)
{
    if (!Count) return true;
    if (Pctl.GetPeripheralPowerStatus(PD_SPI) && WaitBusy())
    {
        uint32_t Status;
        uint32_t nBytes = min(Count, SPIMAXPACKETLENGTH);

        if (SetupRXTX_DMA(RXData, TXData))
        {
            if (Count > SPIMAXPACKETLENGTH) SPI_CMD |= SPI_CMD_PAUSE_EN;
            else SPI_CMD &= ~SPI_CMD_PAUSE_EN;

            SPI_CON1 = (SPI_CON1 & ~SPI_CON1_PACKLENGTH(-1)) | SPI_CON1_PACKLENGTH(nBytes - 1);
            SPI_CMD |= SPI_CMD_ACT;

            do
            {
                Status = SPI_STATUS1;
                if (Status & SPI_STAT1_PAUSE_IF)
                {
                    Count -= nBytes;
                    nBytes = min(Count, SPIMAXPACKETLENGTH);
                    if (Count <= SPIMAXPACKETLENGTH)
                    {
                        SPI_CON1 = (SPI_CON1 & ~SPI_CON1_PACKLENGTH(-1)) | SPI_CON1_PACKLENGTH(nBytes - 1);
                        SPI_CMD &= ~SPI_CMD_PAUSE_EN;
                    }
                    SPI_CMD |= SPI_CMD_RESUME;
                }
            }
            while(!(Status & SPI_STAT1_FINISH_IF));

            return true;
        }
    }
    return false;
}
