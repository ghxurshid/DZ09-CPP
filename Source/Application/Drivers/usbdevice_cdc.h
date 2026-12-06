/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020 AJScorp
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
#ifndef _USBDEVICE_CDC_H_
#define _USBDEVICE_CDC_H_

#include "patterns.hpp"

typedef enum tag_CDCSTATUS
{
    CDC_OK,
    CDC_FAILED,
    CDC_CONNECTED,
    CDC_DISCONNECTED,
    CDC_TXTIMEOUT,
} TCDCSTATUS;

typedef struct tag_CDCEVENTER
{
    volatile uint32_t OutBufferSize;
    void (*OnStatusChange)(TCDCSTATUS Status);                                                      // These handlers will be called from the interrupt.
    void (*OnDataReceived)(uint32_t ReceivedCount);                                                 // -
    void (*OnDataTransmitted)(uint32_t TransmittedCount);                                           // -
} TCDCEVENTER, *pCDCEVENTER;

class USBCDC : public Singleton<USBCDC>
{
    friend class Singleton<USBCDC>;
public:
    static void       *Initialize();
    static TCDCSTATUS  Open(pCDCEVENTER EventerInfo);
    static TCDCSTATUS  Close(pCDCEVENTER EventerInfo);
    static uint32_t    Read(pCDCEVENTER EventerInfo, uint8_t *DataPtr, uint32_t Count);
    static uint32_t    Write(pCDCEVENTER EventerInfo, uint8_t *DataPtr, uint32_t Count);
    static TCDCSTATUS  FlashRXBuffer(pCDCEVENTER EventerInfo);
    static TCDCSTATUS  FlashTXBuffer(pCDCEVENTER EventerInfo);
};

extern USBCDC& UsbCdc;

#endif /* _USBDEVICE_CDC_H_ */
