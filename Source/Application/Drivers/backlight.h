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
#ifndef _BACKLIGHT_H_
#define _BACKLIGHT_H_

#include "patterns.hpp"

typedef enum tag_BLMODE
{
    BM_ISINK,
    BM_PWM,
    BM_MODES
} TBLMODE;

typedef enum tag_BLSTAGE
{
    BS_OFF,
    BS_REDUCED,
    BS_FULL
} TBLSTAGE;

typedef struct tag_BLSTATE
{
    uint32_t Value;
    TBLSTAGE Stage;
    TBLMODE  Mode;
} TBLSTATE;

class BL : public Singleton<BL>
{
    friend class Singleton<BL>;
public:
    static void     Initialize();
    static void     SetBacklightMode(TBLMODE Mode);
    static void     SetupValue(uint32_t Value);
    static void     TurnOn(boolean TurnOn);
    static void     RestartBacklightTimer(boolean UnlockGUI);
    static TBLSTAGE GetBacklightStage();
};

extern BL& Bl;

#endif /* _BACKLIGHT_H_ */
