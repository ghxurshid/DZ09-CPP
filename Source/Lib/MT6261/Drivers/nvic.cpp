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
 * NVIC — Nested Vector Interrupt Controller (and ADIE sub-controller)
 *
 * Purpose:
 *   Routes the MT6261's ~50 hardware interrupt sources to C handlers.
 *   Owns the IRQ / FIQ / EINT (external interrupt) tables and the ADIE
 *   sub-block (analog-die interrupts: charger, battery, PWRKEY, RTC).
 *   Every driver that needs an ISR registers it here via RegisterIRQ /
 *   RegisterEINT.
 *
 * Public API:
 *   Initialize()                       mask all sources, install vectors.
 *   RegisterIRQ(num, fn, edge/level)   bind a handler to an IRQ source.
 *   UnregisterIRQ(num)                 detach + mask.
 *   RegisterEINT / UnregisterEINT      same for external GPIO interrupts.
 *   EnableIRQ / DisableIRQ             mask control.
 *   ChangeInterruptMode(num, mode)     edge ↔ level retune.
 *   GetIRQStatus2(), GetFIQStatus2()   currently-pending source number.
 *   SetIRQ_EOI(num)                    acknowledge / end-of-interrupt.
 *   ADIE / EINTC / AEINTC handlers     extern "C" dispatchers — called
 *                                      from exchandlers.s top-level vector.
 *
 * Threats / hazards:
 *   - Handlers MUST be free C-style functions (or static class methods);
 *     non-static C++ methods cannot fit `void(*)()` signature.
 *   - Registering before Initialize() corrupts the global tables — call
 *     Nvic.Initialize() once at boot, then drivers may register at will.
 *   - Forgetting SetIRQ_EOI(num) at the end of an IRQ handler will leave
 *     the source latched and re-fire forever.
 *   - The IRQ enable / source mask uses two 32-bit registers (MASK0 +
 *     MASK1); RegisterIRQ uses __ctz/__clz to pick the bit — always pass
 *     symbolic names from `adienvic.h` (IRQ_xxx) not raw numbers.
 *   - EINT handlers see the same source twice (level mode) until the
 *     GPIO that fed them is cleared in software.  Drivers that use level
 *     EINT must acknowledge their own GPIO.
 *
 * Design Patterns:
 *   Singleton — one CIRQ + one ADIE NV/IC on the chip.
 *   Observer  — handlers subscribe by source number.
 * SOLID:
 *   SRP — interrupt routing only; no per-driver policy here.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "nvic.h"

NVIC& Nvic = NVIC::GetInstance();

/* Handler tables — file-scope so the extern "C" handlers can reach them
 * without needing class friendship. */
static TIRQHANDLER  IRQHandlers[NUM_IRQ_SOURCES];
static TEINTHANDLER EINTHandlers[NUM_EINT_SOURCES];
static TIRQHANDLER  AIRQHandlers[ADIE_NUM_IRQ_SOURCES];
static TEINTHANDLER AEINTHandlers[NUM_ADIE_EINT_SOURCES];

uint32_t NVIC::GetIRQStatus2()  { return IRQ_STA2; }
uint32_t NVIC::GetFIQStatus2()  { return FIQ_STA2; }
uint32_t NVIC::GetEINTStatus2() { return __ctz(EINT_STATUS); }
uint32_t NVIC::GetAIRQStatus2() { return ADIE_IRQ_STA2; }
uint32_t NVIC::GetAEINTStatus2(){ return __ctz(ADIE_EINT_STATUS & 0xFFFF); }

void NVIC::SetIRQ_EOI(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_IRQ_SOURCES) IRQ_EOI2 = SourceIdx;
}

void NVIC::SetAIRQ_EOI(uint32_t SourceIdx)
{
    if (SourceIdx < ADIE_NUM_IRQ_SOURCES) ADIE_IRQ_EOI2 = SourceIdx;
}

void NVIC::SetEINT_EOI(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_EINT_SOURCES) EINT_INTACK = (1 << SourceIdx);
}

void NVIC::SetAEINT_EOI(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_ADIE_EINT_SOURCES) ADIE_EINT_INTACK = (1 << SourceIdx);
}

void NVIC::UnmaskIRQ2(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_IRQ_SOURCES)
    {
        if (SourceIdx < 32)
        {
            IRQ_MASK_CLR0 = (1 << SourceIdx);
            return;
        }
        SourceIdx -= 32;
        IRQ_MASK_CLR1 = (1 << SourceIdx);
        return;
    }
    if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
    {
        SourceIdx -= TOTAL_IRQ_SOURCES;
        ADIE_IRQ_MASK_CLR = (1 << SourceIdx);
    }
}

void NVIC::MaskIRQ2(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_IRQ_SOURCES)
    {
        if (SourceIdx < 32)
        {
            IRQ_MASK_SET0 = (1 << SourceIdx);
            return;
        }
        SourceIdx -= 32;
        IRQ_MASK_SET1 = (1 << SourceIdx);
        return;
    }
    if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
    {
        SourceIdx -= TOTAL_IRQ_SOURCES;
        ADIE_IRQ_MASK_SET = (1 << SourceIdx);
    }
}

void NVIC::SetIRQSenseEdge(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_IRQ_SOURCES)
    {
        if (SourceIdx < 32)
        {
            IRQ_SENS_CLR0 = (1 << SourceIdx);
            return;
        }
        SourceIdx -= 32;
        IRQ_SENS_CLR1 = (1 << SourceIdx);
        return;
    }
    if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
    {
        SourceIdx -= TOTAL_IRQ_SOURCES;
        ADIE_IRQ_SENS_CLR = (1 << SourceIdx);
    }
}

void NVIC::SetIRQSenseLevel(uint32_t SourceIdx)
{
    if (SourceIdx < NUM_IRQ_SOURCES)
    {
        if (SourceIdx < 32)
        {
            IRQ_SENS_SET0 = (1 << SourceIdx);
            return;
        }
        SourceIdx -= 32;
        IRQ_SENS_SET1 = (1 << SourceIdx);
        return;
    }
    if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
    {
        SourceIdx -= TOTAL_IRQ_SOURCES;
        ADIE_IRQ_SENS_SET = (1 << SourceIdx);
    }
}

void NVIC::UnmaskEINT2(uint32_t SourceIdx)
{
    if      (SourceIdx < NUM_EINT_SOURCES) EINT_MASK_CLR = (1 << SourceIdx);
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;
        ADIE_EINT_MASK_CLR = (1 << SourceIdx);
    }
}

void NVIC::MaskEINT2(uint32_t SourceIdx)
{
    if      (SourceIdx < NUM_EINT_SOURCES) EINT_MASK_SET = (1 << SourceIdx);
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;
        ADIE_EINT_MASK_SET = (1 << SourceIdx);
    }
}

void NVIC::SetEINTSenseEdge(uint32_t SourceIdx)
{
    if      (SourceIdx < NUM_EINT_SOURCES) EINT_SENS_CLR = (1 << SourceIdx);
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;
        ADIE_EINT_SENS_CLR = (1 << SourceIdx);
    }
}

void NVIC::SetEINTSenseLevel(uint32_t SourceIdx)
{
    if      (SourceIdx < NUM_EINT_SOURCES) EINT_SENS_SET = (1 << SourceIdx);
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;
        ADIE_EINT_SENS_SET = (1 << SourceIdx);
    }
}

void NVIC::SetEINTPolarity(uint32_t SourceIdx, uint8_t Polarity)
{
    if (Polarity)
    {
        if      (SourceIdx < NUM_EINT_SOURCES) EINT_CON(SourceIdx) |= EINT_POLH;
        else if (SourceIdx < GLB_EINT_SOURCES)
        {
            SourceIdx -= NUM_EINT_SOURCES;
            ADIE_EINT_CON(SourceIdx) |= ADIE_EINT_POLH;
        }
    }
    else
    {
        if      (SourceIdx < NUM_EINT_SOURCES) EINT_CON(SourceIdx) &= ~EINT_POLH;
        else if (SourceIdx < GLB_EINT_SOURCES)
        {
            SourceIdx -= NUM_EINT_SOURCES;
            ADIE_EINT_CON(SourceIdx) &= ~ADIE_EINT_POLH;
        }
    }
}

void NVIC::EnableEINT_D0Event2(uint32_t SourceIdx)
{
    if      (SourceIdx < NUM_EINT_SOURCES) EINT_D0EN |= (1 << SourceIdx);
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;
        ADIE_EINT_D0EN |= (1 << SourceIdx);
    }
}

void NVIC::DisableEINT_D0Event2(uint32_t SourceIdx)
{
    if      (SourceIdx < NUM_EINT_SOURCES) EINT_D0EN &= ~(1 << SourceIdx);
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;
        ADIE_EINT_D0EN &= ~(1 << SourceIdx);
    }
}

void NVIC::SetEINTDebounce(uint32_t SourceIdx, uint16_t Debounce)
{
    boolean Masked;

    if (SourceIdx < NUM_EINT_SOURCES)
    {
        Masked = (EINT_MASK & (1 << SourceIdx)) ? true : false;
        if (!Masked) MaskEINT2(SourceIdx);
        EINT_CON(SourceIdx) = Debounce & ~EINT_DEBEN;
        Usc.Pause_us(50);
        EINT_CON(SourceIdx) = Debounce;
        SetEINT_EOI(SourceIdx);
        if (!Masked) UnmaskEINT2(SourceIdx);
    }
    else if (SourceIdx < GLB_EINT_SOURCES)
    {
        SourceIdx -= NUM_EINT_SOURCES;

        Masked = (ADIE_EINT_MASK & (1 << SourceIdx)) ? true : false;
        if (!Masked) MaskEINT2(SourceIdx + NUM_EINT_SOURCES);
        ADIE_EINT_CON(SourceIdx) &= ~(ADIE_EINT_PSMASK | ADIE_EINT_DEBEN);
        Usc.Pause_us(50);
        ADIE_EINT_CON(SourceIdx) = Debounce;
        Usc.Pause_us(50);
        ADIE_EINT_DBCRST |= 1 << SourceIdx;
        Usc.Pause_us(50);
        SetAEINT_EOI(SourceIdx);
        if (!Masked) UnmaskEINT2(SourceIdx + NUM_EINT_SOURCES);
    }
}

void NVIC::ChangeInterruptMode(uint32_t SourceIdx, boolean ModeIRQ)
{
    uint32_t intflags = __disable_interrupts();

    do
    {
        if (SourceIdx < NUM_IRQ_SOURCES)
        {
            if (SourceIdx < 32)
            {
                if (ModeIRQ) IRQ_FSEL0 &= ~(1 << SourceIdx);
                else IRQ_FSEL0 |= (1 << SourceIdx);
                break;
            }
            SourceIdx -= 32;
            if (ModeIRQ) IRQ_FSEL1 &= ~(1 << SourceIdx);
            else IRQ_FSEL1 |= (1 << SourceIdx);
            break;
        }
        if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
        {
            SourceIdx -= TOTAL_IRQ_SOURCES;
            if (ModeIRQ) ADIE_IRQ_FSEL &= ~(1 << SourceIdx);
            else ADIE_IRQ_FSEL |= (1 << SourceIdx);
        }
    }
    while(0);

    __restore_interrupts(intflags);
}

extern "C" void NVIC_C_IRQ_Handler(void)
{
    uint32_t IRQSrcIdx;

    while((IRQSrcIdx = NVIC::GetIRQStatus2()) != NOIRQ)
    {
        IRQSrcIdx &= IRQMASK;
        if (IRQHandlers[IRQSrcIdx].Handler != nullptr)
            IRQHandlers[IRQSrcIdx].Handler();
        else
        {
            DebugPrint("\r\nUnhandled IRQ 0x%02X", IRQSrcIdx);
        }
        NVIC::SetIRQ_EOI(IRQSrcIdx);
    }
}

extern "C" void NVIC_C_FIQ_Handler(void)
{
    uint32_t FIQSrcIdx;

    while((FIQSrcIdx = NVIC::GetFIQStatus2()) != NOFIQ)
    {
        FIQSrcIdx &= IRQMASK;
        if (IRQHandlers[FIQSrcIdx].Handler != nullptr)
            IRQHandlers[FIQSrcIdx].Handler();
        else
        {
            DebugPrint("\r\nUnhandled FIQ 0x%02X", FIQSrcIdx);
        }
        NVIC::SetIRQ_EOI(FIQSrcIdx);
    }
}

void NVIC::ADIE_C_IRQ_Handler()
{
    uint32_t AIRQSrcIdx;

    while((AIRQSrcIdx = GetAIRQStatus2()) != NOIRQ)
    {
        AIRQSrcIdx &= AIRQMASK;
        if (AIRQHandlers[AIRQSrcIdx].Handler != nullptr)
            AIRQHandlers[AIRQSrcIdx].Handler();
        else
        {
            DebugPrint("\r\nUnhandled AIRQ 0x%02X", AIRQSrcIdx);
        }
        SetAIRQ_EOI(AIRQSrcIdx);
    }
}

void NVIC::EINTCHandler()
{
    uint32_t EINTSrcIdx = GetEINTStatus2();

    if ((EINTSrcIdx < NUM_EINT_SOURCES) && (EINTHandlers[EINTSrcIdx].Handler != nullptr))
        EINTHandlers[EINTSrcIdx].Handler();
    else
    {
        DebugPrint("\r\nUnhandled EINT 0x%02X", EINTSrcIdx);
    }
    SetEINT_EOI(EINTSrcIdx);
}

void NVIC::AEINTCHandler()
{
    uint32_t AEINTSrcIdx = GetAEINTStatus2();

    if ((AEINTSrcIdx < NUM_ADIE_EINT_SOURCES) && (AEINTHandlers[AEINTSrcIdx].Handler != nullptr))
        AEINTHandlers[AEINTSrcIdx].Handler();
    else
    {
        DebugPrint("\r\nUnhandled AEINT 0x%02X", AEINTSrcIdx);
    }
    SetAEINT_EOI(AEINTSrcIdx);
}

void NVIC::Initialize()
{
    uint32_t i, intflags = __disable_interrupts();

    IRQ_MASK_SET0 = IRQ_MASK0_ALL;
    IRQ_MASK_SET1 = IRQ_MASK1_ALL;
    EINT_MASK_SET = EINT_MASK_ALL;
    EINT_D0EN = 0;

    ADIE_IRQ_MASK_SET = ADIE_IRQ_MASK_ALL;
    ADIE_EINT_MASK_SET = ADIE_EINT_MASK_ALL;
    ADIE_EINT_D0EN = 0;

    for(i = 0; i < MAX_IRQ_SELECTIONS; i++)
        IRQ_SEL(i, i);

    memset(IRQHandlers, 0x00, sizeof(IRQHandlers));
    memset(EINTHandlers, 0x00, sizeof(EINTHandlers));

    for(i = 0; i < MAX_ADIE_IRQ_SELECTIONS; i++)
        ADIE_IRQ_SEL(i, i);

    memset(AIRQHandlers, 0x00, sizeof(AIRQHandlers));
    memset(AEINTHandlers, 0x00, sizeof(AEINTHandlers));

    while((i = GetIRQStatus2()) != NOIRQ) SetIRQ_EOI(i);
    while((i = GetAIRQStatus2()) != NOIRQ) SetAIRQ_EOI(i);

    EINT_INTACK = EINT_MASK_ALL;
    ADIE_EINT_INTACK = ADIE_EINT_MASK_ALL;
    RegisterIRQ(IRQ_EINT_CODE, EINTCHandler, IRQ_SENS_EDGE, true, true);
    RegisterIRQ(IRQ_ADIE_EINT_CODE, AEINTCHandler, IRQ_SENS_EDGE, true, true);
    RegisterIRQ(IRQ_DIE2DIE_CODE, ADIE_C_IRQ_Handler, IRQ_SENS_LEVEL, true, true);

    __restore_interrupts(intflags);
}

boolean NVIC::RegisterIRQ(uint32_t SourceIdx, void (*Handler)(void),
                          uint8_t Sense, boolean ModeIRQ, boolean Enable)
{
    if (SourceIdx < NUM_IRQ_SOURCES)
    {
        if (Handler == nullptr)  UnregisterIRQ(SourceIdx);
        else
        {
            uint32_t intflags = __disable_interrupts();

            IRQHandlers[SourceIdx].Handler = Handler;
            if (Sense == IRQ_SENS_EDGE) SetIRQSenseEdge(SourceIdx);
            else SetIRQSenseLevel(SourceIdx);
            (Enable) ? UnmaskIRQ2(SourceIdx) : MaskIRQ2(SourceIdx);

            ChangeInterruptMode(SourceIdx, ModeIRQ);

            __restore_interrupts(intflags);
        }
        return true;
    }
    else if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
    {
        if (Handler == nullptr) UnregisterIRQ(SourceIdx);
        else
        {
            uint32_t intflags = __disable_interrupts();

            SourceIdx -= TOTAL_IRQ_SOURCES;
            AIRQHandlers[SourceIdx].Handler = Handler;

            SourceIdx += TOTAL_IRQ_SOURCES;
            if (Sense == IRQ_SENS_EDGE) SetIRQSenseEdge(SourceIdx);
            else SetIRQSenseLevel(SourceIdx);
            (Enable) ? UnmaskIRQ2(SourceIdx) : MaskIRQ2(SourceIdx);

            __restore_interrupts(intflags);
        }
        return true;
    }
    return false;
}

boolean NVIC::UnregisterIRQ(uint32_t SourceIdx)
{
    uint32_t intflags;

    if (SourceIdx < NUM_IRQ_SOURCES)
    {
        intflags = __disable_interrupts();
        MaskIRQ2(SourceIdx);
        IRQHandlers[SourceIdx].Handler = nullptr;
        __restore_interrupts(intflags);
        return true;
    }
    if ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES))
    {
        intflags = __disable_interrupts();
        MaskIRQ2(SourceIdx);
        AIRQHandlers[SourceIdx - TOTAL_IRQ_SOURCES].Handler = nullptr;
        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean NVIC::RegisterEINT(uint32_t SourceIdx, void (*Handler)(void), uint8_t Sense,
                           uint8_t Polarity, uint16_t Debounce, boolean Enable)
{
    uint32_t intflags;

    if (SourceIdx < NUM_EINT_SOURCES)
    {
        if (Handler == nullptr)
        {
            UnregisterEINT(SourceIdx);
            return true;
        }

        if (EINTHandlers[SourceIdx].Handler == Handler) return true;

        intflags = __disable_interrupts();
        EINTHandlers[SourceIdx].Handler = Handler;
        if (Sense == EINT_SENS_EDGE) SetEINTSenseEdge(SourceIdx);
        else SetEINTSenseLevel(SourceIdx);
        SetEINTPolarity(SourceIdx, !!Polarity);
        SetEINTDebounce(SourceIdx, Debounce);

        (Enable) ? EnableEINT_D0Event2(SourceIdx) : DisableEINT_D0Event2(SourceIdx);
        (Enable) ?         UnmaskEINT2(SourceIdx) :            MaskEINT2(SourceIdx);

        __restore_interrupts(intflags);
        return true;
    }
    if (SourceIdx < GLB_EINT_SOURCES)
    {
        if (Handler == nullptr)
        {
            UnregisterEINT(SourceIdx);
            return true;
        }

        if (AEINTHandlers[SourceIdx - NUM_EINT_SOURCES].Handler == Handler) return true;

        intflags = __disable_interrupts();
        AEINTHandlers[SourceIdx - NUM_EINT_SOURCES].Handler = Handler;

        if (Sense == ADIE_EINT_SENS_EDGE) SetEINTSenseEdge(SourceIdx);
        else SetEINTSenseLevel(SourceIdx);
        SetEINTDebounce(SourceIdx, Debounce);
        SetEINTPolarity(SourceIdx, !!Polarity);
        ADIE_EINT_DBCRST = (1 << (SourceIdx - NUM_EINT_SOURCES));

        (Enable) ? EnableEINT_D0Event2(SourceIdx) : DisableEINT_D0Event2(SourceIdx);
        (Enable) ?         UnmaskEINT2(SourceIdx) :            MaskEINT2(SourceIdx);

        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean NVIC::UnregisterEINT(uint32_t SourceIdx)
{
    uint32_t intflags;

    if (SourceIdx < NUM_EINT_SOURCES)
    {
        intflags = __disable_interrupts();
        MaskEINT2(SourceIdx);
        EINTHandlers[SourceIdx].Handler = nullptr;
        SetEINTDebounce(SourceIdx, 0x0000);
        __restore_interrupts(intflags);
        return true;
    }
    if (SourceIdx < GLB_EINT_SOURCES)
    {
        intflags = __disable_interrupts();
        MaskEINT2(SourceIdx);
        AEINTHandlers[SourceIdx - NUM_EINT_SOURCES].Handler = nullptr;
        SetEINTDebounce(SourceIdx, 0x0000);
        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean NVIC::EnableEINT(uint32_t SourceIdx)
{
    if (SourceIdx < GLB_EINT_SOURCES)
    {
        uint32_t intflags = __disable_interrupts();

        EnableEINT_D0Event2(SourceIdx);
        UnmaskEINT2(SourceIdx);

        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean NVIC::DisableEINT(uint32_t SourceIdx)
{
    if (SourceIdx < GLB_EINT_SOURCES)
    {
        uint32_t intflags = __disable_interrupts();

        DisableEINT_D0Event2(SourceIdx);
        MaskEINT2(SourceIdx);

        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean NVIC::EnableIRQ(uint32_t SourceIdx)
{
    if ((SourceIdx < NUM_IRQ_SOURCES) || ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES)))
    {
        uint32_t intflags = __disable_interrupts();

        UnmaskIRQ2(SourceIdx);

        __restore_interrupts(intflags);
        return true;
    }
    return false;
}

boolean NVIC::DisableIRQ(uint32_t SourceIdx)
{
    if ((SourceIdx < NUM_IRQ_SOURCES) || ((SourceIdx >= TOTAL_IRQ_SOURCES) && (SourceIdx < GLB_IRQ_SOURCES)))
    {
        uint32_t intflags = __disable_interrupts();

        MaskIRQ2(SourceIdx);

        __restore_interrupts(intflags);
        return true;
    }
    return false;
}
