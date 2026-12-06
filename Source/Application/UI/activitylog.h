/*
* This file is part of the DZ09 project.
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
* General Public License for more details.
*/
/*---------------------------------------------------------------------------
 * ActivityLog — what the remote did and whether it worked: "Gate Open ·
 * 14:32 · Failed". Answers "did my car actually lock?" after the fact.
 * Empty state explains itself; Clear is reversible from the snackbar.
 * Opening this screen marks the home screen's activity badge as seen.
 *
 * Design Patterns: Singleton, Template Method (ScreenBase).
 *---------------------------------------------------------------------------*/
#ifndef _ACTIVITYLOG_H_
#define _ACTIVITYLOG_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"
#include "remoteui.h"

class ActivityLog : public Singleton<ActivityLog>, public ScreenBase<ActivityLog>
{
    friend class Singleton<ActivityLog>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    ActivityLog() = default;
    static void OnClear  (QItem &Sender);
    static void OnRestore(QItem &Sender);

    static pGUIOBJECT Root;
    static QScene    *Scene;
    static boolean    Built;
    static boolean    Visible;
};

extern ActivityLog& Alog;
extern const TUISCREEN ActivityScreen;

#endif /* _ACTIVITYLOG_H_ */
