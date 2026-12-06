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
 * USB — USB 1.1 Device Controller
 *
 * Purpose:
 *   Low-level USB device endpoint manager. Sits below the USB 9 device-
 *   framework (`usb9.cpp` — descriptor handling, SETUP processing) and
 *   above the bare MT6261 USB1.1 device peripheral. Drives the bulk/
 *   interrupt endpoints used by the CDC ACM class (PL2303 emulation)
 *   for the debug COM port over USB.
 *
 * Public API (subset):
 *   Initialize()                          register IRQ + reset FIFOs.
 *   EnableDevice() / DisableDevice()      VBUS sense + D+ pull-up.
 *   OnCableDisconnect()                   force-detach housekeeping.
 *   SetOnStateChangeHandler(fn)           callback on USB state changes
 *                                         (Default → Address → Configured).
 *   SetDeviceAddress(addr)
 *   SetDeviceState(state) / GetDeviceState() / IsDeviceActive()
 *   SetupEndpoint(ep, type, dir, max_pkt) per-EP configuration.
 *   SetEndpointEnabled(ep, on)
 *   ControlEPStall(ep, on)
 *   PrepareDataReceive  / DataReceive  / GetOUTDataLength / UpdateEPState
 *   PrepareDataTransmit / DataTransmit / GetDataAmount
 *   Get/SetEPStage(ep, stage)             SETUP/IN/OUT/STATUS tracking.
 *
 * Endpoint topology (driven by usb.h EPFIFOSize[]):
 *   EP0 control (default), EP1–EP4 bulk/interrupt, with shared FIFO sizes
 *   reused for OUT (indices 5, 6) — see EPFIFOSize[] for the layout.
 *
 * Threats / hazards:
 *   - VBUS handling: PMU.TurnOnVUSB must be enabled BEFORE EnableDevice;
 *     otherwise the host enumerates a zero-power device or fails outright.
 *   - Endpoint FIFO sizes are HARDWARE-PARTITIONED — choosing a larger
 *     FIFO than the silicon allots silently truncates packets.
 *   - The IRQ handler is in a hot path: SETUP packets can arrive every
 *     ~1 ms during enumeration. Anything heavy posted to the event queue
 *     from there risks back-pressure.
 *   - DataReceive / DataTransmit return partial counts when the FIFO
 *     wraps mid-packet — callers must loop.
 *   - PMU may yank VUSB on low battery; OnCableDisconnect MUST be wired
 *     (currently called from PMU::InterruptHandler) or the stack leaks
 *     endpoint state.
 *   - Re-Initialize() while a previous enumeration is alive will leave
 *     the host confused — disconnect first.
 *
 * Design Patterns:
 *   Singleton — single device controller.
 *   Observer  — state-change handler + EP completion callbacks.
 *   Layered   — usb9 (USB 2.0 framework) sits above this MT6261-specific
 *               peripheral driver. Includes usb9.h so the framework's
 *               descriptor types are visible to ISRs.
 * SOLID:
 *   SRP — endpoint mechanics only; class implementations (CDC) layer above.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "usb9.h"
#include "usb.h"

USB& Usb = USB::GetInstance();

const uint8_t EPFIFOSize[USB_EPNUM] =
{
    USB_EP0_FIFOSIZE,
    USB_EP1_FIFOSIZE,
    USB_EP2_FIFOSIZE,
    USB_EP3_FIFOSIZE,
    USB_EP4_FIFOSIZE,
    USB_EP1_FIFOSIZE,
    USB_EP2_FIFOSIZE
};

/* Globals — usb9.cpp / usbdevice_cdc.cpp index EPState[] directly. */
TEPSTATE EPState[USB_EPNUM];

static void (*USB_OnDeviceActive)(boolean Active);
static TUSBSTATE USBDeviceState;
static TUSBSETUP SetupBuffer;

void USB::EPFIFORead(TEP Endpoint, uint32_t Count, void *Data)
{
    uint8_t *DestPointer = static_cast<uint8_t *>(Data);

    if (Endpoint >= USB_EP1OUT) Endpoint = static_cast<TEP>(Endpoint - USB_EP1OUT + USB_EP1IN);
    USB_INDEX = Endpoint;

    while(Count--)
        if (DestPointer != nullptr) *DestPointer++ = USB_EPn_FIFO(Endpoint);
        else if (USB_EPn_FIFO(Endpoint)) {};
}

void USB::EPFIFOWrite(TEP Endpoint, uint32_t Count, void *Data)
{
    uint8_t *SrcPointer = static_cast<uint8_t *>(Data);

    USB_INDEX = Endpoint;

    while(Count--)
        USB_EPn_FIFO(Endpoint) = *SrcPointer++;
}

void USB::EP0Handler(uint8_t EPAddress)
{
    (void)EPAddress;

    if (EPState[USB_EP0].Stage == EPSTAGE_IDLE)
    {
        uint32_t Count = Usb.GetOUTDataLength(USB_EP0);

        if (Count >= sizeof(TUSBSETUP))
        {
            EPFIFORead(USB_EP0, sizeof(TUSBSETUP), &SetupBuffer);
            USB9_HandleSetupRequest(&SetupBuffer);
        }
        else if (Count) Usb.UpdateEPState(USB_EP0, USB_DIR_OUT, true, true);
    }
    else if (EPState[USB_EP0].Stage == EPSTAGE_OUT)
    {
        if (Usb.DataReceive(USB_EP0))
        {
            USB9_HandleSetupRequest(&SetupBuffer);
            EPState[USB_EP0].Stage = EPSTAGE_IDLE;
        }
    }
    if (EPState[USB_EP0].Stage == EPSTAGE_IN)
    {
        if (Usb.DataTransmit(USB_EP0))
            EPState[USB_EP0].Stage = EPSTAGE_IDLE;
    }
}

void USB::ResetDevice()
{
    USB_POWER = USWRSTENAB;

    USB_RSTCTRL = USWRST;
    USB_RSTCTRL = 0;

    USB_FADDR = UUPD;
    USB_INTRINE = 0;
    USB_INTROUTE = 0;
    USB_INTRUSBE = UISUSP | UIRESUME | UIRESET;

    Usb.SetDeviceState(USB_DEVICE_IDLE);

    memset(EPState, 0x00, sizeof(EPState));

    if (!USB9_InterfaceInitialize())
    {
        DebugPrint("Can not initialize USB device interface.\r\n");
        Usb.DisableDevice();
    }
    else
    {
        Usb.SetupEndpoint(USB_EP0, EP0Handler, USB_EP0_FIFOSIZE);
        Usb.SetEndpointEnabled(USB_EP0, true);
    }
}

boolean USB::GetInterruptFlags(uint8_t *IntUSB, uint8_t *IntIN, uint8_t *IntOUT)
{
    *IntUSB = USB_INTRUSB & USB_INTRUSBE;
    *IntIN  = USB_INTRIN & USB_INTRINE;
    *IntOUT = USB_INTROUT & USB_INTROUTE;

    return *IntUSB || *IntIN || *IntOUT;
}

void USB::EPDefaultHandler(uint8_t EPAddress)
{
    uint8_t EPIndex = EPAddress & ~USB_DIR_MASK;
    uint8_t tmpCSR;

    USB_INDEX = EPIndex;
    if (!EPIndex)
    {
        tmpCSR = USB_EP0_CSR;
        if (tmpCSR & UE0SENTSTALL) USB_EP0_CSR = tmpCSR & ~UE0SENTSTALL;
        if (tmpCSR & UE0SETUPEND) USB_EP0_CSR = UE0SSETUPEND;
    }
    else if ((EPAddress & USB_DIR_MASK) == USB_DIR_IN)
    {
        tmpCSR = USB_EP_INCSR1;
        USB_EP_INCSR1 = tmpCSR & ~UISENTSTALL;
    }
    else
    {
        tmpCSR = USB_EP_OUTCSR1;
        USB_EP_OUTCSR1 = tmpCSR & ~UOSENTSTALL;
    }
}

void USB::InterruptHandler()
{
    uint8_t IntFlagsUSB, IntFlagsIN, IntFlagsOUT;
    uint8_t i;

    while(GetInterruptFlags(&IntFlagsUSB, &IntFlagsIN, &IntFlagsOUT))
    {
        if (IntFlagsUSB & UIRESET)
        {
            ResetDevice();
            return;
        }
        if (IntFlagsUSB & UIRESUME)
        {
            USB_INTRUSBE = UISUSP | UIRESET;
            USB_POWER = URESUME | USWRSTENAB;
        }
        for(i = 0; (i < USB_EPNUM) && (IntFlagsIN || IntFlagsOUT); i++)
        {
            uint8_t EPIndex = USB_INDEX = EPIndex = USB_EPENUM2INDEX(i);

            if ((i < USB_EP1OUT) && (IntFlagsIN & (1 << EPIndex)))
            {
                IntFlagsIN  &= ~(1 << EPIndex);
                EPDefaultHandler(EPIndex | USB_DIR_IN);
                if (EPState[i].EventHandler != nullptr) EPState[i].EventHandler(EPIndex | USB_DIR_IN);
            }
            if ((i >= USB_EP1OUT) && (IntFlagsOUT & (1 << EPIndex)))
            {
                IntFlagsOUT &= ~(1 << EPIndex);
                EPDefaultHandler(EPIndex | USB_DIR_OUT);
                if (EPState[i].EventHandler != nullptr) EPState[i].EventHandler(EPIndex | USB_DIR_OUT);
            }
        }

        if (IntFlagsUSB & UISUSPEND)
        {
            USB_INTRUSBE = UIRESUME | UIRESET;
            USB_POWER = USUSPENAB | USWRSTENAB;
        }
    }
}

void USB::Initialize()
{
#if !defined(_NO_USB_DRIVER_)
    DebugPrint("USB driver initialization.\r\n");
    memset(&EPState, 0x00, sizeof(EPState));

    DisableDevice();

    Nvic.RegisterIRQ(IRQ_USB_CODE, InterruptHandler, IRQ_SENS_LEVEL, true, true);
#else
    DisableDevice();
#endif
}

void USB::EnableDevice()
{
#if !defined(_NO_USB_DRIVER_)
    if (USBDeviceState == USB_DEVICE_OFF)
    {
        Pmu.TurnOnVUSB(true);
        Pctl.PowerUp(PD_USB);
//        PLL_SetUPLLEnabled(true);
        Usc.Pause_us(50);
        USB_U1PHYCR1 &= ~U1PHYCR1_RG_USB11_PHY_REV_7;
        USB_U1PHYCR0 |= U1PHYCR0_USB11_FSLS_ENBGRI;
        Usc.Pause_us(10);
        USB_PHY_CONTROL = UPHY_CONTROL_PUDP;
        SetDeviceState(USB_DEVICE_IDLE);
        Nvic.EnableIRQ(IRQ_USB_CODE);
        DebugPrint("USB device enabled.\r\n");
    }
#endif
}

void USB::DisableDevice()
{
    if (USBDeviceState != USB_DEVICE_OFF)
    {
        Nvic.DisableIRQ(IRQ_USB_CODE);

        SetDeviceState(USB_DEVICE_OFF);
        USB9_InterfaceInitialize();

        USB_PHY_CONTROL &= ~UPHY_CONTROL_PUDP;
        USB_U1PHYCR0 &= ~U1PHYCR0_USB11_FSLS_ENBGRI;
        USB_U1PHYCR1 |= U1PHYCR1_RG_USB11_PHY_REV_7;
        Pmu.TurnOnVUSB(false);
//        PLL_SetUPLLEnabled(false);
        Pctl.PowerDown(PD_USB);
        DebugPrint("USB device disabled.\r\n");
    }
}

void USB::OnCableDisconnect()
{
#if !defined(_NO_USB_DRIVER_)
    if (IsDeviceActive()) ResetDevice();
#endif
}

void USB::SetDeviceAddress(uint8_t Address)
{
    USB_FADDR = Address;
    SetDeviceState(USB_DEVICE_ADDRESSED);
}

void USB::SetDeviceState(TUSBSTATE State)
{
    if (USBDeviceState != State)
    {
        boolean PrevActive = IsDeviceActive();
        boolean NowActive;

        USBDeviceState = State;
        NowActive = IsDeviceActive();
        if ((USB_OnDeviceActive != nullptr) && (PrevActive != NowActive))
            USB_OnDeviceActive(NowActive);
    }
}

TUSBSTATE USB::GetDeviceState()
{
    return USBDeviceState;
}

boolean USB::IsDeviceActive()
{
    return (USBDeviceState == USB_DEVICE_CONFIGURED);
}

void USB::SetOnStateChangeHandler(void (*Handler)(boolean Active))
{
#if !defined(_NO_USB_DRIVER_)
    USB_OnDeviceActive = Handler;
#endif
}

boolean USB::SetupEndpoint(TEP Endpoint, void (*Handler)(uint8_t), uint8_t MaxPacketSize)
{
    TUSBDIR Direction = USB_DIR_IN;

    if ((Endpoint >= USB_EPNUM) || (Handler == nullptr)) return false;

    MaxPacketSize = min(MaxPacketSize, EPFIFOSize[Endpoint]);

    USB_INDEX = USB_EPENUM2INDEX(Endpoint);
    if (Endpoint > USB_EP0)
    {
        if (Endpoint < USB_EP1OUT)
        {
            USB_EP_INCSR1 = UICLRDATATOG;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = UABORTPKTEN | UIFLUSHFIFO;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = UABORTPKTEN | UIFLUSHFIFO;
            USB_EP_INCSR1 &= ~UABORTPKTEN;
            USB_EP_INMAXP = MaxPacketSize;
        }
        else if ((Endpoint == USB_EP1OUT) || (Endpoint == USB_EP2OUT))
        {
            USB_EP_OUTCSR1 = UOCLRDATATOG;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = UOFLUSHFIFO;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = UOFLUSHFIFO;
            USB_EP_OUTMAXP = MaxPacketSize;
            Direction = USB_DIR_OUT;
        }
        else return false;
    }

    memset(&EPState[Endpoint], 0x00, sizeof(TEPSTATE));

    EPState[Endpoint].Stage = EPSTAGE_IDLE;
    EPState[Endpoint].EPType = Direction;
    EPState[Endpoint].EventHandler = Handler;
    EPState[Endpoint].PacketSize = MaxPacketSize;
    return true;
}

boolean USB::SetEndpointEnabled(TEP Endpoint, boolean Enable)
{
    uint8_t EPIndex;

    if ((Endpoint >= USB_EPNUM) || (EPState[Endpoint].EventHandler == nullptr)) return false;

    USB_INDEX = EPIndex = USB_EPENUM2INDEX(Endpoint);
    if ((EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_IN)
    {
        if (Enable)
        {
            USB_EP_INCSR1 = UICLRDATATOG;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = UABORTPKTEN | UIFLUSHFIFO;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = UABORTPKTEN | UIFLUSHFIFO;
            USB_EP_INCSR1 &= ~UABORTPKTEN;
            USB_EP_INCSR2 = 0;
            USB_INTRINE |= 1 << EPIndex;
        }
        else
        {
            USB_INTRINE &= ~(1 << EPIndex);
            USB_EP_INCSR2 = 0;
        }
        return true;
    }
    else if ((Endpoint == USB_EP1OUT) || (Endpoint == USB_EP2OUT))
    {
        if (Enable)
        {
            USB_EP_OUTCSR1 = UOCLRDATATOG;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = UOFLUSHFIFO;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = UOFLUSHFIFO;
            USB_EP_OUTCSR2 = 0;
            USB_INTROUTE |= 1 << EPIndex;
        }
        else
        {
            USB_INTROUTE &= ~(1 << EPIndex);
            USB_EP_OUTCSR2 = 0;
        }
        return true;
    }
    return false;
}

uint32_t USB::GetOUTDataLength(TEP Endpoint)
{
    uint32_t DataLength = 0;
    uint8_t  tmpCSR;

    if (Endpoint == USB_EP0)
    {
        USB_INDEX = Endpoint;
        tmpCSR = USB_EP0_CSR;
        if (tmpCSR & UE0OUTPKTRDY) DataLength = USB_EP0_COUNT;
    }
    else if ((Endpoint == USB_EP1OUT) || (Endpoint == USB_EP2OUT))
    {
        uint32_t EPIndex = Endpoint - USB_EP1OUT + USB_EP1IN;

        USB_INDEX = EPIndex;
        tmpCSR = USB_EP_OUTCSR1;
        if (tmpCSR & UE0OUTPKTRDY) DataLength = (UCOUNTH(USB_EP_COUNTH) << 8) | USB_EP_COUNTL;
    }
    return DataLength;
}

void USB::UpdateEPState(TEP Endpoint, TUSBDIR Transaction, boolean SendStall, boolean DataEnd)
{
    uint8_t tmpCSR;

    if (Endpoint == USB_EP0)
    {
        tmpCSR = ((Transaction & USB_DIR_MASK) == USB_DIR_OUT) ? UE0SOUTPKTRDY : UE0INPKTRDY;

        USB_INDEX = Endpoint;
        if (SendStall) tmpCSR |= UE0SENDSTALL;
        if (DataEnd) tmpCSR |= UE0DATAEND;

        USB_EP0_CSR = tmpCSR;
    }
    else if (Endpoint < USB_EPNUM)
    {
        USB_INDEX = USB_EPENUM2INDEX(Endpoint);
        if ((EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_IN)
        {
            tmpCSR = USB_EP_INCSR1;
            if ((Transaction & USB_DIR_MASK) == USB_DIR_IN) tmpCSR |= UINPKTRDY;
            if (SendStall) tmpCSR |= UISENDSTALL;

            USB_EP_INCSR1 = tmpCSR;
        }
        else if ((Endpoint == USB_EP1OUT) || (Endpoint == USB_EP2OUT))
        {
            tmpCSR = USB_EP_OUTCSR1;
            if ((Transaction & USB_DIR_MASK) == USB_DIR_OUT) tmpCSR &= ~UOUTPKTRDY;
            if (SendStall) tmpCSR |= UISENDSTALL;

            USB_EP_OUTCSR1 = tmpCSR;
        }
    }
}

void USB::ControlEPStall(TEP Endpoint, boolean Enable)
{
    uint8_t tmpCSR;

    if (Endpoint == USB_EP0) return;

    USB_INDEX = USB_EPENUM2INDEX(Endpoint);
    if (Enable)
    {
        if ((EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_IN)
        {
            tmpCSR = USB_EP_INCSR1;
            tmpCSR |= UISENDSTALL;
            USB_EP_INCSR1 = tmpCSR;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = tmpCSR | UABORTPKTEN | UIFLUSHFIFO;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = tmpCSR | UABORTPKTEN | UIFLUSHFIFO;
            EPState[Endpoint].Stalled = false;
        }
        else if ((Endpoint == USB_EP1OUT) || (Endpoint == USB_EP2OUT))
        {
            tmpCSR = USB_EP_OUTCSR1;
            tmpCSR |= UOSENDSTALL;
            USB_EP_OUTCSR1 = tmpCSR;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = tmpCSR | UOFLUSHFIFO;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = tmpCSR | UOFLUSHFIFO;
            EPState[Endpoint].Stalled = false;
        }
    }
    else
    {
        if ((EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_IN)
        {
            tmpCSR = USB_EP_INCSR1;
            tmpCSR &= ~UISENDSTALL;
            USB_EP_INCSR1 = tmpCSR;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = tmpCSR | UABORTPKTEN | UIFLUSHFIFO;
            if (USB_EP_INCSR1 & UINPKTRDY) USB_EP_INCSR1 = tmpCSR | UABORTPKTEN | UIFLUSHFIFO;
            EPState[Endpoint].Stalled = true;
        }
        else if ((Endpoint == USB_EP1OUT) || (Endpoint == USB_EP2OUT))
        {
            tmpCSR = USB_EP_OUTCSR1;
            tmpCSR &= ~UOSENDSTALL;
            USB_EP_OUTCSR1 = tmpCSR;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = tmpCSR | UOFLUSHFIFO;
            if (USB_EP_OUTCSR1 & UOUTPKTRDY) USB_EP_OUTCSR1 = tmpCSR | UOFLUSHFIFO;
            EPState[Endpoint].Stalled = true;
        }
    }
}

void USB::PrepareDataReceive(TEP Endpoint, void *DataBuffer, uint32_t MaxDataLength)
{
    if ((Endpoint < USB_EPNUM) &&
            ((Endpoint == USB_EP0) || (EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_OUT))
    {
        EPState[Endpoint].DataBuffer = static_cast<uint8_t *>(DataBuffer);
        EPState[Endpoint].DataPosition = static_cast<uint8_t *>(DataBuffer);
        EPState[Endpoint].DataLength = MaxDataLength;
        EPState[Endpoint].Stage = ((DataBuffer != nullptr) && MaxDataLength) ? EPSTAGE_OUT : EPSTAGE_IDLE;
    }
}

boolean USB::DataReceive(TEP Endpoint)
{
    boolean LastPacket = false;

    if ((Endpoint < USB_EPNUM) &&
            ((Endpoint == USB_EP0) || (EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_OUT) &&
            (EPState[Endpoint].DataBuffer != nullptr) && (EPState[Endpoint].DataPosition != nullptr))
    {
        pEPSTATE EPInfo = &EPState[Endpoint];
        uint32_t Count = GetOUTDataLength(Endpoint);
        uint32_t TotalReceived = (uintptr_t)EPInfo->DataPosition - (uintptr_t)EPInfo->DataBuffer;

        LastPacket = (Count < EPInfo->PacketSize);

        if (TotalReceived < EPInfo->DataLength)
        {
            uint32_t ReadCount = min(Count, EPInfo->DataLength - TotalReceived);

            EPFIFORead(Endpoint, ReadCount, EPInfo->DataPosition);
            EPInfo->DataPosition += ReadCount;
            Count -= ReadCount;
        }
        if (Count) EPFIFORead(Endpoint, Count, nullptr);

        UpdateEPState(Endpoint, USB_DIR_OUT, false, LastPacket);
    }
    return LastPacket;
}

void USB::PrepareDataTransmit(TEP Endpoint, void *DataBuffer, uint32_t DataLength)
{
    if ((Endpoint < USB_EPNUM) &&
            ((Endpoint == USB_EP0) || (EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_IN))
    {
        EPState[Endpoint].DataBuffer = static_cast<uint8_t *>(DataBuffer);
        EPState[Endpoint].DataPosition = static_cast<uint8_t *>(DataBuffer);
        EPState[Endpoint].DataLength = DataLength;
        EPState[Endpoint].Stage = ((DataBuffer != nullptr) && DataLength) ? EPSTAGE_IN : EPSTAGE_IDLE;
    }
}

boolean USB::DataTransmit(TEP Endpoint)
{
    boolean LastPacket = false;

    if ((Endpoint < USB_EPNUM) &&
            ((Endpoint == USB_EP0) || (EPState[Endpoint].EPType & USB_DIR_MASK) == USB_DIR_IN))
    {
        pEPSTATE EPInfo = &EPState[Endpoint];
        uint32_t Count = min(EPInfo->DataLength, EPInfo->PacketSize);

        LastPacket = (Count < EPInfo->PacketSize);
        if (Count && (EPInfo->DataPosition != nullptr))
        {
            EPFIFOWrite(Endpoint, Count, EPInfo->DataPosition);

            EPInfo->DataLength -= Count;
            EPInfo->DataPosition += Count;
        }
        UpdateEPState(Endpoint, USB_DIR_IN, false, LastPacket);
    }
    return LastPacket;
}

uint32_t USB::GetDataAmount(TEP Endpoint)
{
    if ((Endpoint < USB_EPNUM) &&
            (EPState[Endpoint].DataBuffer != nullptr) && (EPState[Endpoint].DataPosition != nullptr) &&
            ((uintptr_t)EPState[Endpoint].DataPosition > (uintptr_t)EPState[Endpoint].DataBuffer))
    {
        return ((uintptr_t)EPState[Endpoint].DataPosition - (uintptr_t)EPState[Endpoint].DataBuffer);
    }
    return 0;
}

TEPSTAGE USB::GetEPStage(TEP Endpoint)
{
    uint32_t intflags = __disable_interrupts();
    TEPSTAGE Stage = (Endpoint < USB_EPNUM) ? EPState[Endpoint].Stage : EPSTAGE_IDLE;

    __restore_interrupts(intflags);

    return Stage;
}

boolean USB::SetEPStage(TEP Endpoint, TEPSTAGE Stage)
{
    if ((Endpoint < USB_EPNUM) && (Stage <= EPSTAGE_IN))
    {
        uint32_t intflags = __disable_interrupts();

        EPState[Endpoint].Stage = Stage;
        __restore_interrupts(intflags);
        return true;
    }
    return false;
}
