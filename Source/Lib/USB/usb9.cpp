// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2024 - 2019 AJScorp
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
 * USB chapter-9 standard request handler — C++ translation.
 *
 * Design Patterns:
 *   Dispatch Table — USB9_HandleSetupRequest dispatches to class/vendor/
 *   standard handlers via bmRequestType; USB9_HandleStdRequest dispatches
 *   on bRequest.
 *
 * SOLID:
 *   SRP — owns USB chapter-9 protocol only; device-class logic is
 *         delegated through TUSBDRIVERINTERFACE callbacks.
 *   DIP — depends on the abstract TUSBDRIVERINTERFACE, not on CDC or HID.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "usb.h"
#include "usb9.h"

static pUSBDRIVERINTERFACE DevInterface;
static uint8_t U9Buffer[2];                                                                         // Used only for USB_GET_STATUS request

static boolean USB9_GetDescriptor(pUSBSETUP Setup)
{
    boolean Error = false;

    if (Setup->bmRequestType != USB_CMD_STDDEVIN)
        Error = true;
    else
    {
        switch (Setup->wValue & USB_CMD_DESCMASK)
        {
        case USB_CMD_DEVICE:
            Usb.PrepareDataTransmit(USB_EP0, DevInterface->DeviceDescriptor,
                                    min(static_cast<uint16_t>(DEV_LENGTH), Setup->wLength));
            break;
        case USB_CMD_CONFIG:
            Usb.PrepareDataTransmit(USB_EP0, DevInterface->ConfigDescriptor,
                                    min(DevInterface->ConfigDescriptor->wTotalLength, Setup->wLength));
            break;
        case USB_CMD_STRING:
        {
            uint8_t        Index = static_cast<uint8_t>(Setup->wValue & 0x00FFu);
            pUSB_STR_DESCR String = DevInterface->GetStringDescriptor(Index);

            if (String == nullptr) Error = true;
            else Usb.PrepareDataTransmit(USB_EP0, String,
                                         min(static_cast<uint16_t>(String->bLength), Setup->wLength));
        }
        break;
        default:
            Error = true;
            break;
        }
    }
    return Error;
}

static boolean USB9_ClearFeature(pUSBSETUP Setup)
{
    boolean Error = false;

    switch (Setup->bmRequestType & USB_FS_MASK)
    {
    case USB_FS_ENDPOINT:
    {
        uint8_t EPIndex = static_cast<uint8_t>(Setup->wIndex & USB_EPNUM_MASK);

        if (EPIndex > USB_EPMAXINDEX) Error = true;
        else
        {
            if (((Setup->wIndex & USB_DIR_MASK) == USB_DIR_OUT) && EPIndex)
                EPIndex += USB_EPMAXINDEX;
            if (EPIndex < USB_EPNUM) Usb.ControlEPStall(static_cast<TEP>(EPIndex), false);
            else Error = true;
        }
    }
    break;
    case USB_FS_DEVICE:                                                                             // Remote Wakeup / Self Powered features
    case USB_FS_INTERFACE:
        Error = true;
        break;
    }
    return Error;
}

static boolean USB9_SetFeature(pUSBSETUP Setup)
{
    boolean Error = false;

    switch (Setup->bmRequestType & USB_FS_MASK)
    {
    case USB_FS_ENDPOINT:
    {
        uint8_t EPIndex = static_cast<uint8_t>(Setup->wIndex & USB_EPNUM_MASK);

        if (EPIndex > USB_EPMAXINDEX) Error = true;
        else
        {
            if (((Setup->wIndex & USB_DIR_MASK) == USB_DIR_OUT) && EPIndex)
                EPIndex += USB_EPMAXINDEX;
            if (EPIndex < USB_EPNUM) Usb.ControlEPStall(static_cast<TEP>(EPIndex), true);
            else Error = true;
        }
    }
    break;
    case USB_FS_DEVICE:                                                                             // Remote Wakeup / Self Powered features
    case USB_FS_INTERFACE:
        Error = true;
        break;
    }
    return Error;
}

static boolean USB9_GetStatus(pUSBSETUP Setup)
{
    boolean Error = false;

    switch (Setup->bmRequestType & USB_FS_MASK)
    {
    case USB_FS_ENDPOINT:
    {
        uint8_t EPIndex = static_cast<uint8_t>(Setup->wIndex & USB_EPNUM_MASK);

        if (EPIndex > USB_EPMAXINDEX) Error = true;
        else
        {
            if (((Setup->wIndex & USB_DIR_MASK) == USB_DIR_OUT) && EPIndex)
                EPIndex += USB_EPMAXINDEX;
            if (EPIndex < USB_EPNUM)
            {
                U9Buffer[0] = EPState[EPIndex].Stalled;
                U9Buffer[1] = 0;
                Usb.PrepareDataTransmit(USB_EP0, static_cast<void *>(U9Buffer), 2);
            }
            else Error = true;
        }
    }
    break;
    case USB_FS_DEVICE:
        Usb.PrepareDataTransmit(USB_EP0,
                                const_cast<void *>(static_cast<const void *>(DevInterface->DeviceStatus)),
                                2);
        break;
    case USB_FS_INTERFACE:
        U9Buffer[0] = U9Buffer[1] = 0;
        Usb.PrepareDataTransmit(USB_EP0, static_cast<void *>(U9Buffer), 2);
        break;
    }
    return Error;
}

static void USB9_HandleStdRequest(pUSBSETUP Setup)
{
    boolean Error = false;

    switch (Setup->bRequest)
    {
    case USB_SET_ADDRESS:
        Usb.SetDeviceAddress(Setup->wValue);
        break;
    case USB_GET_DESCRIPTOR:
        Error = USB9_GetDescriptor(Setup);
        break;
    case USB_GET_CONFIGURATION:
        Usb.PrepareDataTransmit(USB_EP0,
                                const_cast<void *>(static_cast<const void *>(DevInterface->ConfigIndex)),
                                1);
        break;
    case USB_GET_STATUS:
        Error = USB9_GetStatus(Setup);
        break;
    case USB_CLEAR_FEATURE:
        Error = USB9_ClearFeature(Setup);
        break;
    case USB_SET_FEATURE:
        Error = USB9_SetFeature(Setup);
        break;
    case USB_SET_CONFIGURATION:
        if (Usb.GetDeviceState() < USB_DEVICE_ADDRESSED) Error = true;
        else
        {
            uint8_t ConfigIndex = static_cast<uint8_t>(Setup->wValue);

            if (ConfigIndex > DevInterface->DeviceDescriptor->bNumConfigurations) Error = true;
            else
            {
                DevInterface->SetConfiguration(ConfigIndex);
                Usb.SetDeviceState((ConfigIndex) ? USB_DEVICE_CONFIGURED : USB_DEVICE_ADDRESSED);
            }
        }
        break;
    case USB_GET_INTERFACE:
        if ((Usb.GetDeviceState() < USB_DEVICE_CONFIGURED) ||
                (DevInterface->GetAltInterface == nullptr)) Error = true;
        else
        {
            uint8_t *AltInterfIndex = DevInterface->GetAltInterface(static_cast<uint8_t>(Setup->wIndex));

            if (AltInterfIndex == nullptr) Error = true;
            else Usb.PrepareDataTransmit(USB_EP0, AltInterfIndex, 1);
        }
        break;
    case USB_SET_INTERFACE:
        if ((Usb.GetDeviceState() < USB_DEVICE_CONFIGURED) ||
                (DevInterface->SetAltInterface == nullptr)) Error = true;
        else Error = !DevInterface->SetAltInterface(static_cast<uint8_t>(Setup->wIndex),
                                                    static_cast<uint8_t>(Setup->wValue));
        break;
    case USB_SET_DESCRIPTOR:
    case USB_SYNCH_FRAME:
    default:
        Error = true;
        break;
    }
    Usb.UpdateEPState(USB_EP0, USB_DIR_OUT, Error, Usb.GetEPStage(USB_EP0) == EPSTAGE_IDLE);
}

void USB9_HandleSetupRequest(pUSBSETUP Setup)
{
    switch (Setup->bmRequestType & USB_CMD_TYPEMASK)
    {
    case USB_CMD_STDREQ:
        USB9_HandleStdRequest(Setup);
        break;
    case USB_CMD_CLASSREQ:
        if (DevInterface->InterfaceReqHandler != nullptr)
            DevInterface->InterfaceReqHandler(Setup);
        else Usb.UpdateEPState(USB_EP0, USB_DIR_OUT, true, false);
        break;
    case USB_CMD_VENDREQ:
        if (DevInterface->VendorReqHandler != nullptr)
            DevInterface->VendorReqHandler(Setup);
        else Usb.UpdateEPState(USB_EP0, USB_DIR_OUT, true, false);
        break;
    default:
        Usb.UpdateEPState(USB_EP0, USB_DIR_OUT, true, false);
        break;
    }
}

boolean USB9_InterfaceInitialize(void)
{
#if !defined(_NO_USB_DRIVER_)
    DevInterface = static_cast<pUSBDRIVERINTERFACE>(USB_ITF_Initialize());

    return (DevInterface != nullptr);
#else
    return false;
#endif
}
