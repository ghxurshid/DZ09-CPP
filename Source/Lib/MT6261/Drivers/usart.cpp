/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * USART — Universal Synchronous/Asynchronous Receiver/Transmitter
 *
 * Purpose:
 *   Three independent UART modules on the MT6261 (USART1/2/3). USART1
 *   is wired to the debug header (GPIO10 RX / GPIO11 TX @ 460 800 8N1)
 *   and feeds the DBG class's logging output. USART2/3 are free.
 *
 * Public API (per-module index):
 *   GetPDCode(idx)                       PD bit for PCTL.
 *   GetContext(idx)                      per-module USARTINFO[] entry.
 *   Initialize(idx, baud, parity, ...)   bring module online.
 *   Enable/DisableInterrupts(idx,mask)   per-irq mask control.
 *   FlashRX(idx) / FlashTX(idx)          purge the hardware FIFOs.
 *   SendChar(idx, ch)                    polled byte (blocks until TXE).
 *   SendString(idx, str)                 polled C-string (NUL-terminated).
 *   SendBufferPoll(idx, buf, n)          polled buffer.
 *   SendBufferInt(idx, buf, n)           interrupt-driven async.
 *
 * Threats / hazards:
 *   - Polled sends block CPU — heavy logging in fast paths starves the
 *     main loop and trips the watchdog. Prefer SendBufferInt for >64 B.
 *   - The interrupt-driven path uses static per-module context buffers;
 *     re-issuing SendBufferInt while a previous send is in-flight
 *     overwrites pointers — caller must check completion (no API for
 *     that yet — track it in your own state).
 *   - Init order: PCTL must ungate the USART module (via GetPDCode)
 *     BEFORE Initialize, otherwise register writes go to vacuum.
 *   - GPIO mux for RX/TX is the CALLER's responsibility (`Gpio.Setup`).
 *   - Baud rates outside 1200…921 600 are not validated — bad dividers
 *     produce garbled frames.
 *
 * Design Patterns:
 *   Singleton-of-instances — one class manages all 3 hardware modules
 *                            via an explicit `idx` parameter.
 * SOLID:
 *   SRP — UART framing only; protocol layers (CDC, command parsers)
 *         live above.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "usart.h"

USART& Usart = USART::GetInstance();

TUSART_CONTEXT USART::USARTINFO[USART_MODULES] =
{
    {USART1, PD_UART1},
    {USART2, PD_UART2},
    {USART3, PD_UART3}
};

int32_t USART::GetPDCode(TUSART Index)
{
    if (Index < USART_MODULES) return USARTINFO[Index].PD_Code;
    else return -1;
}

pUSART_CONTEXT USART::GetContext(TUSART Index)
{
    if (Index >= USART_MODULES) return nullptr;
    else return &USARTINFO[Index];
}

boolean USART::Initialize(TUSART Index, uint32_t Speed, void (*Handler)(void), uint32_t Flags)
{
    uint32_t IRQ_CODE;
    volatile TUSARTREGS *usartRegs;

    if      (Index == USART_MODULE1) IRQ_CODE = IRQ_UART1_CODE;
    else if (Index == USART_MODULE2) IRQ_CODE = IRQ_UART2_CODE;
    else if (Index == USART_MODULE3) IRQ_CODE = IRQ_UART3_CODE;
    else return false;

#ifdef USEINTERRUPTS
    Nvic.UnregisterIRQ(IRQ_CODE);
#endif
    Pctl.PowerUp(USARTINFO[Index].PD_Code);
    usartRegs = USARTINFO[Index].USART;

    usartRegs->LCR = U_WLS(WLS_8);

    usartRegs->DMA_EN = 0x00;
    usartRegs->AUTOBAUD_EN = 0x00;
    usartRegs->IER = 0x00;
    usartRegs->MCR = 0x00;
    usartRegs->FCR = CLRT | CLRR;
    usartRegs->LSR = usartRegs->LSR & ~U_DR;
    usartRegs->HIGHSPEED = USPEED(USPEED_16);
    usartRegs->RATEFIX_AD = FREQ_SEL_26 | AUTOBAUDRATEFIX_52 | RATEFIX_52;

    if (Speed)
    {
        uint32_t BR = (USARTDEFCLOCK + (USARTDEFOVS * Speed) / 2) / (USARTDEFOVS * Speed);

        if (BR <= 1) return false;

        usartRegs->LCR |= U_DLAB;
        usartRegs->DLM = (BR >> 8) & 0xFF;
        usartRegs->DLL = BR & 0xFF;
        usartRegs->LCR &= ~U_DLAB;
    }
    else
    {
        Pctl.PowerDown(USARTINFO[Index].PD_Code);
        return false;
    }

#ifdef USEINTERRUPTS
    EnableInterrupts(Index, static_cast<TUSART_FLAGS>(Flags));

    if (Flags & (USART_TXInt_EnFlag | USART_RXInt_EnFlag | USART_ERRInt_EnFlag))
    {
        if  (Handler != nullptr)
        {
            Nvic.RegisterIRQ(IRQ_CODE, Handler, IRQ_SENS_EDGE, true, true);
        }
    }
#endif

    if (!(Flags & USART_EnFlag))
    {
        Pctl.PowerDown(USARTINFO[Index].PD_Code);
    }
    return true;
}

void USART::EnableInterrupts(TUSART Index, TUSART_FLAGS Flags)
{
    if (Index < USART_MODULES)
    {
#ifdef USEINTERRUPTS
        uint32_t intflags = __disable_interrupts();
        uint8_t  tmpLCR = USARTINFO[Index].USART->LCR;

        USARTINFO[Index].USART->LCR &= ~U_DLAB;

        if (Flags & USART_TXInt_EnFlag)  USARTINFO[Index].USART->IER |= ETBEI;
        if (Flags & USART_RXInt_EnFlag)  USARTINFO[Index].USART->IER |= ERBFI;
        if (Flags & USART_ERRInt_EnFlag) USARTINFO[Index].USART->IER |= ELSI;
        USARTINFO[Index].USART->LCR = tmpLCR;

        __restore_interrupts(intflags);
#endif
    }
}

void USART::DisableInterrupts(TUSART Index, TUSART_FLAGS Flags)
{
    if (Index < USART_MODULES)
    {
#ifdef USEINTERRUPTS
        uint32_t intflags = __disable_interrupts();
        uint8_t  tmpLCR = USARTINFO[Index].USART->LCR;

        USARTINFO[Index].USART->LCR &= ~U_DLAB;

        if (Flags & USART_TXInt_EnFlag) USARTINFO[Index].USART->IER &= ~ETBEI;
        if (Flags & USART_RXInt_EnFlag) USARTINFO[Index].USART->IER &= ~ERBFI;
        if (Flags & USART_ERRInt_EnFlag) USARTINFO[Index].USART->IER &= ~ELSI;
        USARTINFO[Index].USART->LCR = tmpLCR;

        __restore_interrupts(intflags);
#endif
    }
}

void USART::FlashRX(TUSART Index)
{
    if ((Index < USART_MODULES) && (USARTINFO[Index].USART->FCR_RD & FIFOEN))
        USARTINFO[Index].USART->FCR = CLRR | FIFOEN;
}

void USART::FlashTX(TUSART Index)
{
    if ((Index < USART_MODULES) && (USARTINFO[Index].USART->FCR_RD & FIFOEN))
        USARTINFO[Index].USART->FCR = CLRT | FIFOEN;
}

void USART::SendChar(TUSART Index, char c)
{
    if (Index < USART_MODULES)
    {
        volatile TUSARTREGS *tmpUSART = USARTINFO[Index].USART;

        while(!(tmpUSART->LSR & U_TEMT));
        tmpUSART->TXB = c;
    }
}

void USART::SendString(TUSART Index, char *Str)
{
    if (Str != nullptr)
        while (*Str != '\0') SendChar(Index, *Str++);
}

void USART::SendBufferPoll(TUSART Index)
{
    pUSART_CONTEXT USARTInf;

    if (Index >= USART_MODULES) return;
    USARTInf = &USARTINFO[Index];

    if (USARTInf->USART_TX_Buffer != nullptr)
    {
        volatile TUSARTREGS *tmpUSART = USARTInf->USART;
        uint8_t  *Data;

        DisableInterrupts(Index, USART_TXInt_EnFlag);

        Data = USARTInf->USART_TX_Buffer + USARTInf->USART_TX_Index;

        while(USARTInf->USART_TX_Index < USARTInf->USART_TX_Count)
        {
            while (!(tmpUSART->LSR & U_TEMT));
            tmpUSART->TXB = *Data++;
            USARTInf->USART_TX_Index++;
        }
        USARTInf->USART_TX_Index = 0;
        USARTInf->USART_TX_Count = 0;
    }
}

void USART::SendBufferInt(TUSART Index)
{
    pUSART_CONTEXT USARTInf;

    if (Index >= USART_MODULES) return;
    USARTInf = &USARTINFO[Index];

    if (USARTInf->USART_TX_Buffer != nullptr)
    {
        uint32_t Sent = 0;
        uint8_t  *Data;

        DisableInterrupts(Index, USART_TXInt_EnFlag);

        Data = USARTInf->USART_TX_Buffer + USARTInf->USART_TX_Index;

        while((USARTInf->USART->LSR & U_TEMT) &&
                (Sent < (USARTInf->USART_TX_Count - USARTInf->USART_TX_Index)))
        {
            USARTInf->USART->TXB = *Data++;
            USARTInf->USART_TX_Index++;
            Sent++;
        }
        EnableInterrupts(Index, USART_TXInt_EnFlag);
    }
}
