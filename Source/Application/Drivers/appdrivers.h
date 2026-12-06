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
#ifndef _APPDRIVERS_H_
#define _APPDRIVERS_H_

/* LCD driver */
#if defined(_LCD_DRIVER_ASSIGNED_)
#undefine _LCD_DRIVER_ASSIGNED_
#endif
#if defined(_ILI9341_LCD_DRIVER_)
#include "ili9341.h"
#define LCDDRV_Initialize()                 Ili9341.Initialize()
#define LCDDRV_Sleep()                      Ili9341.SleepLCD()
#define LCDDRV_Resume()                     Ili9341.ResumeLCD()
#define LCDDRV_SetOutputWindow(a)           Ili9341.SetOutputWindow(a)
#define _LCD_DRIVER_ASSIGNED_
#define _BACKLIGHT_DRIVER_
#endif
#if defined(_NO_LCD_DRIVER_)
#if defined(_LCD_DRIVER_ASSIGNED_)
#error Duplicate LCD driver definition!
#else
#define LCDDRV_Initialize()                 false
#define LCDDRV_Sleep()
#define LCDDRV_Resume()
#define LCDDRV_SetOutputWindow(a)           nullptr
#define _LCD_DRIVER_ASSIGNED_
#endif
#endif
#if !defined(_LCD_DRIVER_ASSIGNED_)
#error LCD driver not assigned!
#endif

/* Touch screen driver */
#if defined(_TS_DRIVER_ASSIGNED_)
#undefine _TS_DRIVER_ASSIGNED_
#endif
#if defined(_FT6236_TS_DRIVER_)
#include "ft6236.h"
#define TSDRV_Initialize()                  Ft6236.Initialize()
#define TSDRV_Sleep()                       Ft6236.Sleep()
#define TSDRV_Resume()                      Ft6236.Resume()
#define _TS_DRIVER_ASSIGNED_
#endif
#if defined(_NO_TS_DRIVER_)
#if defined(_TS_DRIVER_ASSIGNED_)
#error Duplicate touch screen driver definition!
#else
#define TSDRV_Initialize()                  false
#define TSDRV_Sleep()
#define TSDRV_Resume()
#define _TS_DRIVER_ASSIGNED_
#endif
#endif
#if !defined(_TS_DRIVER_ASSIGNED_)
#error Touch screen driver not assigned!
#endif

/* Backlight driver */
#if defined(_BACKLIGHT_DRIVER_)
#include "backlight.h"
#define BL_Initialize()                     Bl.Initialize()
#define BL_SetupValue(v)                    Bl.SetupValue(v)
#define BL_TurnOn(v)                        Bl.TurnOn(v)
#define BL_RestartBacklightTimer(v)         Bl.RestartBacklightTimer(v)
#define BL_GetBacklightStage()              Bl.GetBacklightStage()
#else
#define BL_Initialize()
#define BL_SetupValue(v)
#define BL_TurnOn(v)
#define BL_RestartBacklightTimer(v)
#define BL_GetBacklightStage()              false
#endif

/* USB interface driver */
#if defined(_USB_DRIVER_ASSIGNED_)
#undefine _USB_DRIVER_ASSIGNED_
#endif
#if defined(_USB_CDC_DRIVER_)
#include "usbdevice_cdc.h"
#define USB_ITF_Initialize()                UsbCdc.Initialize()
#define _USB_DRIVER_ASSIGNED_
#endif
#if defined(_NO_USB_DRIVER_)
#if defined(_USB_DRIVER_ASSIGNED_)
#error Duplicate USB driver definition!
#else
#define USB_ITF_Initialize()                nullptr
#define _USB_DRIVER_ASSIGNED_
#endif
#endif
#if !defined(_USB_DRIVER_ASSIGNED_)
#error USB interface driver not assigned!
#endif

/* SD card interface driver */
#if defined(_SD_DRIVER_ASSIGNED_)
#undefine _SD_DRIVER_ASSIGNED_
#endif
#if defined(_SD_CARD_DRIVER_)
#include "sdcard.h"
#define SD_CardInitialize(Interface)        Sd.Initialize(Interface)
#define _SD_DRIVER_ASSIGNED_
#endif
#if defined(_NO_SD_CARD_DRIVER_)
#if defined(_SD_DRIVER_ASSIGNED_)
#error Duplicate SD card driver definition!
#else
#define SD_CardInitialize(Interface)        false
#define _SD_DRIVER_ASSIGNED_
#endif
#endif
#if !defined(_SD_DRIVER_ASSIGNED_)
#error SD card interface driver not assigned!
#endif

#include "dflib.h"

#endif /* _APPDRIVERS_H_ */
