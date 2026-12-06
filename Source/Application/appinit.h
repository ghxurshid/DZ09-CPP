/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2019 AJScorp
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
#ifndef _APPINIT_H_
#define _APPINIT_H_

#include "patterns.hpp"

class APP : public Singleton<APP>
{
    friend class Singleton<APP>;
public:
    static boolean Initialize();

    /* Single power-key policy for the whole app (installed last so it wins
     * over SleepMgr's own hook): wake if asleep, otherwise navigate back.
     * Runs in main-loop context via [[pwrkey]]. */
    static void OnPowerKey();
};

extern APP& App;

#endif /* _APPINIT_H_ */
