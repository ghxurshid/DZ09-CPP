// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2026 AJScorp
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
 * Navigator — see navigator.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "navigator.h"

Navigator& Nav = Navigator::GetInstance();

pGUIOBJECT Navigator::SharedLayer            = nullptr;
pcUISCREEN Navigator::Stack[NAV_MAX_DEPTH]   = { nullptr };
uint8_t    Navigator::Trans[NAV_MAX_DEPTH]   = { QT_NONE };
uint8_t    Navigator::DefTrans               = QT_PARALLAX_LEFT;
int32_t    Navigator::TopIdx                 = -1;

/*============================================================================
 * Transitions (private)
 *============================================================================*/

boolean Navigator::Enter(pcUISCREEN Screen)
{
    if ((Screen == nullptr) || (Screen->Init == nullptr) || (Screen->Show == nullptr))
        return false;

    if (!Screen->Init())
    {
        DebugPrint("Nav: '%s' Init failed\r\n", (Screen->Name != nullptr) ? Screen->Name : "?");
        return false;
    }
    Screen->Show();
    DebugPrint("Nav: entered '%s'\r\n", (Screen->Name != nullptr) ? Screen->Name : "?");
    return true;
}

void Navigator::Leave(pcUISCREEN Screen)
{
    if (Screen == nullptr) return;
    if (Screen->Hide    != nullptr) Screen->Hide();
    if (Screen->Destroy != nullptr) Screen->Destroy();
}

/*============================================================================
 * Public
 *============================================================================*/

boolean Navigator::Initialize(pcUISCREEN Home)
{
    /* Tear down anything already on the stack (defensive — normally called
     * exactly once at boot). */
    while (TopIdx >= 0) Leave(Stack[TopIdx--]);

    /* Create the one content layer all screens share for the app's
     * lifetime. Cleared to the boot theme's background (screens cover it
     * with their own root-window fill, so this only shows through gaps). */
    if (SharedLayer == nullptr)
    {
        SharedLayer = Guiw.CreateLayer(LCDIF_LAYER0,
                                       Rect(0, 0, static_cast<int16_t>(LCD_XRESOLUTION - 1),
                                                  static_cast<int16_t>(LCD_YRESOLUTION - 1)),
                                       CF_RGB565, 0xFF, Thm.Palette().Background);
        if (SharedLayer == nullptr)
        {
            DebugPrint("Nav: shared layer alloc failed\r\n");
            return false;
        }
        /* The layer must be visible for its child screen windows to show. */
        Guio.SetObjectVisibility(SharedLayer, true);
    }

    if (!Enter(Home)) return false;

    Stack[0] = Home;
    TopIdx   = 0;
    return true;
}

pGUIOBJECT Navigator::ContentLayer() const
{
    return SharedLayer;
}

/*----------------------------------------------------------------------------
 * Every stack change follows the same shape: freeze the current frame
 * (QTransition::Begin), tear down / build screens — their paints go to an
 * offscreen buffer — then animate old → new (QTransition::Run). If memory
 * for the transition is short, Begin returns false and the change is just
 * instant, exactly like before transitions existed.
 *--------------------------------------------------------------------------*/
boolean Navigator::Push(pcUISCREEN Screen, uint32_t Transition)
{
    if (Screen == nullptr) return false;
    QTransition::Finish();
    if (TopIdx + 1 >= NAV_MAX_DEPTH)
    {
        DebugPrint("Nav: stack full, cannot push '%s'\r\n",
                   (Screen->Name != nullptr) ? Screen->Name : "?");
        return false;
    }

    const uint32_t T    = (Transition == NAV_TRANSITION_DEFAULT) ? DefTrans : Transition;
    const boolean  Anim = (TopIdx >= 0) && QTransition::Begin(LCDIF_LAYER0, T);

    if (TopIdx >= 0) Leave(Stack[TopIdx]);

    if (!Enter(Screen))
    {
        /* New screen refused to build — restore the one we just left so the
         * user is never stranded on a blank layer. */
        if (TopIdx >= 0) Enter(Stack[TopIdx]);
        if (Anim) QTransition::Finish();
        return false;
    }

    Stack[++TopIdx] = Screen;
    Trans[TopIdx]   = static_cast<uint8_t>(T);
    if (Anim) QTransition::Run();
    return true;
}

void Navigator::Pop()
{
    QTransition::Finish();
    if (TopIdx <= 0) return;            /* at (or below) the root — stay put */

    const boolean Anim = QTransition::Begin(LCDIF_LAYER0, QTransition::Reverse(Trans[TopIdx]));
    Leave(Stack[TopIdx]);
    Stack[TopIdx] = nullptr;
    TopIdx--;
    Enter(Stack[TopIdx]);
    if (Anim) QTransition::Run();
}

void Navigator::PopToRoot()
{
    QTransition::Finish();
    if (TopIdx <= 0) return;

    const boolean Anim = QTransition::Begin(LCDIF_LAYER0, QTransition::Reverse(Trans[TopIdx]));
    while (TopIdx > 0)
    {
        Leave(Stack[TopIdx]);
        Stack[TopIdx] = nullptr;
        TopIdx--;
    }
    Enter(Stack[0]);
    if (Anim) QTransition::Run();
}

boolean Navigator::Replace(pcUISCREEN Screen, uint32_t Transition)
{
    if (Screen == nullptr) return false;
    if (TopIdx < 0) return Push(Screen, QT_NONE);
    QTransition::Finish();

    const uint32_t T    = (Transition == NAV_TRANSITION_DEFAULT) ? DefTrans : Transition;
    const boolean  Anim = QTransition::Begin(LCDIF_LAYER0, T);
    Leave(Stack[TopIdx]);
    if (!Enter(Screen))
    {
        Enter(Stack[TopIdx]);
        if (Anim) QTransition::Finish();
        return false;
    }
    Stack[TopIdx] = Screen;             /* Trans[] kept: Pop still unwinds  */
    if (Anim) QTransition::Run();
    return true;
}

void Navigator::Reload()
{
    QTransition::Finish();
    if (TopIdx < 0) return;
    const boolean Anim = QTransition::Begin(LCDIF_LAYER0, QT_FADE);
    Leave(Stack[TopIdx]);
    Enter(Stack[TopIdx]);
    if (Anim) QTransition::Run();
}

void Navigator::SetDefaultTransition(uint32_t Transition)
{
    if (Transition < QT_COUNT) DefTrans = static_cast<uint8_t>(Transition);
}

uint32_t Navigator::DefaultTransition() const
{
    return DefTrans;
}

pcUISCREEN Navigator::Current() const
{
    return (TopIdx >= 0) ? Stack[TopIdx] : nullptr;
}

int32_t Navigator::Depth() const
{
    return TopIdx + 1;
}

boolean Navigator::AtRoot() const
{
    return (TopIdx <= 0);
}
