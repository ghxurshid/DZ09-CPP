// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2024 - 2021 AJScorp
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
 * GUI Button widget — C++ translation.
 *
 * Design Patterns:
 *   Observer — button auto-repeat uses a low-resolution timer (ITimerCallback
 *   pattern); the timer fires GuiBtn_TimerHandler which calls OnClick on
 *   the active object.
 *
 *   State — Pressed/Released visual state is toggled by SetActiveButton.
 *
 * SOLID:
 *   SRP — owns button lifecycle, auto-repeat logic, and draw callback only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "guiobject.h"
#include "guibutton.h"

#define BUTTONLONGDELAY     1000
#define BUTTONAUTOREPEAT    75

GuiBtn& Guib = GuiBtn::GetInstance();

static pTIMER     ButtonTimer;
static pGUIOBJECT ArepeatButton;
static boolean    ButtonDelayDone;

static void GuiBtn_DisableTimer(void)
{
    Lrt.Stop(ButtonTimer);
    Lrt.Destroy(ButtonTimer);
    ButtonTimer    = nullptr;
    ArepeatButton  = nullptr;
}

static void GuiBtn_TimerHandler(pTIMER Timer)
{
    if ((reinterpret_cast<uintptr_t>(Guio.GetObjectActive()) ==
         reinterpret_cast<uintptr_t>(ArepeatButton)) &&
            reinterpret_cast<pBUTTON>(ArepeatButton)->Autorepeat &&
            (ArepeatButton->OnClick != nullptr))
    {
        TPOINT DummyPoint = {0, 0};

        if (!ButtonDelayDone)
        {
            ButtonDelayDone = true;
            Lrt.SetInterval(Timer, BUTTONAUTOREPEAT);
        }
        ArepeatButton->OnClick(ArepeatButton, &DummyPoint);
    }
    else GuiBtn_DisableTimer();
}

void GuiBtn::DrawDefaultButton(pGUIOBJECT Object, pRECT Clip)
{
    pBUTTON  Button = reinterpret_cast<pBUTTON>(Object);
    TRECT    ButtonRect;
    TVLINDEX Layer;

    if ((Object == nullptr) || !Object->Visible ||
            (Object->Type != GO_BUTTON) || (Clip == nullptr)) return;

    ButtonRect = Object->Position;
    Layer      = reinterpret_cast<pWIN>(Object->Parent)->Layer;

    Gdi.Draw3DFrame(Layer, &ButtonRect, Clip, clWhite, clGray, Button->Pressed);
    CalcClientAreaButton(Object, &ButtonRect);

    if (!IsRectCollapsed(&ButtonRect))
    {
        if (Button->Caption.Text != nullptr)
        {
            pRLIST BackRects = Gdif.DrawText(
                reinterpret_cast<pWIN>(Button->Head.Parent)->Layer,
                &Button->Caption,
                &ButtonRect,
                Clip,
                (Button->Head.Enabled && Button->Head.InheritedEnabled) ?
                    Button->Caption.Color.ForeColor : clGray,
                Button->Caption.Color.BackColor);

            if (BackRects != nullptr)
            {
                uint32_t i;

                for (i = 0; i < BackRects->Count; i++)
                    Gdi.FillRectangle(Layer, BackRects->Item[i], Button->ForeColor);

                Gdi.DeleteRList(BackRects);
                return;
            }
        }
        if (Gdi.ANDRectangles(&ButtonRect, Clip))
            Gdi.FillRectangle(Layer, ButtonRect, Button->ForeColor);
    }
}

pGUIOBJECT GuiBtn::CreateButton(pGUIOBJECT Parent, TRECT Position, TTEXT Caption,
                                TCOLOR ForeColor, TGOFLAGS Flags)
{
    pBUTTON Button;
    boolean Result = false;

    if ((Parent == nullptr) ||
            !GuiWin::IsWindowObject(Parent) || GuiWin::IsLayerObject(Parent)) return nullptr;

    Button = static_cast<pBUTTON>(malloc(sizeof(TBUTTON)));
    if (Button != nullptr)
    {
        pDLIST ObjectsList = &reinterpret_cast<pWIN>(Parent)->ChildObjects;

        memset(Button, 0x00, sizeof(TBUTTON));

        NORMALIZEVAL(Position.l, Position.r);
        NORMALIZEVAL(Position.t, Position.b);

        Button->Head.Position = Gdi.LocalToGlobalRct(&Position, &Parent->Position.lt);
        Button->Head.Parent   = Parent;
        Button->Head.Enabled  = !!(Flags & GF_ENABLED);
        Button->Head.Visible  = !!(Flags & GF_VISIBLE);
        Button->Head.InheritedEnabled = Parent->Enabled && Parent->InheritedEnabled;
        Button->Head.InheritedVisible = Parent->Visible && Parent->InheritedVisible;

        Button->ForeColor  = ForeColor;
        Button->Autorepeat = !!(Flags & GF_AUTOREPEAT);

        Gdif.UpdateTextExtent(&Caption);
        Button->Caption = Caption;
        Button->Caption.Color.BackColor = Button->ForeColor;

        if (!ObjectsList->Count)
        {
            Result = DL_AddItemPtr(ObjectsList, &Button->Head.ListHeader);
        }
        else
        {
            pDLITEM tmpDLItem;

            Guio.GetTopNonWindowObject(Parent, &tmpDLItem);

            Result = (tmpDLItem == nullptr) ?
                     DL_AddItemAtIndexPtr(ObjectsList, 0, &Button->Head.ListHeader) :
                     DL_InsertItemAfterPtr(ObjectsList, tmpDLItem, &Button->Head.ListHeader);
        }

        if (Result)
        {
            Button->Head.Type = GO_BUTTON;
            if (Button->Head.Visible && Button->Head.InheritedVisible)
                Gui.Invalidate(reinterpret_cast<pGUIOBJECT>(Button));
        }
        else
        {
            free(Button);
            Button = nullptr;
        }
    }
    return reinterpret_cast<pGUIOBJECT>(Button);
}

void GuiBtn::DestroyButton(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type == GO_BUTTON))
    {
        pBUTTON Button = reinterpret_cast<pBUTTON>(Object);

        if ((Button->Caption.Font != nullptr) && IsDynamicMemory(Button->Caption.Font))
            free(Button->Caption.Font);
        Button->Caption.Font = nullptr;

        if ((Button->Caption.Text != nullptr) && IsDynamicMemory(Button->Caption.Text))
            free(Button->Caption.Text);
        Button->Caption.Text = nullptr;
    }
}

void GuiBtn::CalcClientAreaButton(pGUIOBJECT Object, pRECT ClientArea)
{
    if ((Object != nullptr) && (ClientArea != nullptr))
    {
        ClientArea->l = static_cast<int16_t>(Object->Position.l + 1);
        ClientArea->t = static_cast<int16_t>(Object->Position.t + 1);
        ClientArea->r = static_cast<int16_t>(Object->Position.r - 1);
        ClientArea->b = static_cast<int16_t>(Object->Position.b - 1);
    }
}

pTEXT GuiBtn::GetTextButton(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type == GO_BUTTON))
    {
        reinterpret_cast<pBUTTON>(Object)->Caption.Color.BackColor =
            reinterpret_cast<pBUTTON>(Object)->ForeColor;
        return &reinterpret_cast<pBUTTON>(Object)->Caption;
    }
    return nullptr;
}

boolean GuiBtn::SetTextButton(pGUIOBJECT Object, pTEXT ObjectText)
{
    if ((Object != nullptr) && (Object->Type == GO_BUTTON) && (ObjectText != nullptr))
    {
        reinterpret_cast<pBUTTON>(Object)->Caption = *ObjectText;
        reinterpret_cast<pBUTTON>(Object)->Caption.Color.BackColor =
            reinterpret_cast<pBUTTON>(Object)->ForeColor;
        return true;
    }
    return false;
}

void GuiBtn::SetActiveButton(pGUIOBJECT Object, boolean Active)
{
    if ((Object != nullptr) && (Object->Type == GO_BUTTON))
    {
        reinterpret_cast<pBUTTON>(Object)->Pressed = Active;

        if (Active && reinterpret_cast<pBUTTON>(Object)->Autorepeat)
        {
            ButtonDelayDone = false;
            ButtonTimer = Lrt.Create(BUTTONLONGDELAY, GuiBtn_TimerHandler,
                                     static_cast<TMRFLAGS>(TF_AUTOREPEAT | TF_ENABLED));
            ArepeatButton = (ButtonTimer != nullptr) ? Object : nullptr;
        }
        else if (ButtonTimer != nullptr)
            GuiBtn_DisableTimer();
    }
}

boolean GuiBtn::GetActiveButton(pGUIOBJECT Object)
{
    return ((Object != nullptr) && (Object->Type == GO_BUTTON)) ?
           reinterpret_cast<pBUTTON>(Object)->Pressed : false;
}
