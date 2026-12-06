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
 * GUI Label widget — C++ translation.
 *
 * Design Patterns:
 *   Template Method — DrawDefaultLabel follows the same draw contract as
 *   other widget draw functions: measure clip, draw text, fill remainder.
 *
 * SOLID:
 *   SRP — owns label lifecycle, caption storage, and draw callback only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "guiobject.h"
#include "guilabel.h"

GuiLbl& Guil = GuiLbl::GetInstance();

void GuiLbl::DrawDefaultLabel(pGUIOBJECT Object, pRECT Clip)
{
    pLABEL   Label = reinterpret_cast<pLABEL>(Object);
    TRECT    LabelRect;
    TVLINDEX Layer;

    if ((Object == nullptr) || !Object->Visible ||
            (Object->Type != GO_LABEL) || (Clip == nullptr)) return;

    LabelRect = Object->Position;
    Layer     = reinterpret_cast<pWIN>(Object->Parent)->Layer;

    if (Label->Caption.Text != nullptr)
    {
        pRLIST BackRects = Gdif.DrawText(
            reinterpret_cast<pWIN>(Label->Head.Parent)->Layer,
            &Label->Caption,
            &LabelRect,
            Clip,
            (Label->Head.Enabled && Label->Head.InheritedEnabled) ?
                Label->Caption.Color.ForeColor : clGray,
            Label->Caption.Color.BackColor);

        if (BackRects != nullptr)
        {
            uint32_t i;

            for (i = 0; i < BackRects->Count; i++)
                Gdi.FillRectangle(Layer, BackRects->Item[i], Label->ForeColor);

            Gdi.DeleteRList(BackRects);
            return;
        }
    }
    if (Gdi.ANDRectangles(&LabelRect, Clip))
        Gdi.FillRectangle(Layer, LabelRect, Label->ForeColor);
}

pGUIOBJECT GuiLbl::CreateLabel(pGUIOBJECT Parent, TRECT Position, TTEXT Caption,
                               TCOLOR ForeColor, TGOFLAGS Flags)
{
    pLABEL  Label;
    boolean Result = false;

    if ((Parent == nullptr) ||
            !GuiWin::IsWindowObject(Parent) || GuiWin::IsLayerObject(Parent)) return nullptr;

    Label = static_cast<pLABEL>(malloc(sizeof(TLABEL)));
    if (Label != nullptr)
    {
        pDLIST ObjectsList = &reinterpret_cast<pWIN>(Parent)->ChildObjects;

        memset(Label, 0x00, sizeof(TLABEL));

        NORMALIZEVAL(Position.l, Position.r);
        NORMALIZEVAL(Position.t, Position.b);

        Label->Head.Position = Gdi.LocalToGlobalRct(&Position, &Parent->Position.lt);
        Label->Head.Parent   = Parent;
        Label->Head.Enabled  = !!(Flags & GF_ENABLED);
        Label->Head.Visible  = !!(Flags & GF_VISIBLE);
        Label->Head.InheritedEnabled = Parent->Enabled && Parent->InheritedEnabled;
        Label->Head.InheritedVisible = Parent->Visible && Parent->InheritedVisible;

        Label->ForeColor = ForeColor;

        Gdif.UpdateTextExtent(&Caption);
        Label->Caption = Caption;
        Label->Caption.Color.BackColor = Label->ForeColor;

        if (!ObjectsList->Count)
        {
            Result = DL_AddItemPtr(ObjectsList, &Label->Head.ListHeader);
        }
        else
        {
            pDLITEM tmpDLItem;

            Guio.GetTopNonWindowObject(Parent, &tmpDLItem);

            Result = (tmpDLItem == nullptr) ?
                     DL_AddItemAtIndexPtr(ObjectsList, 0, &Label->Head.ListHeader) :
                     DL_InsertItemAfterPtr(ObjectsList, tmpDLItem, &Label->Head.ListHeader);
        }

        if (Result)
        {
            Label->Head.Type = GO_LABEL;
            if (Label->Head.Visible && Label->Head.InheritedVisible)
                Gui.Invalidate(reinterpret_cast<pGUIOBJECT>(Label));
        }
        else
        {
            free(Label);
            Label = nullptr;
        }
    }
    return reinterpret_cast<pGUIOBJECT>(Label);
}

void GuiLbl::DestroyLabel(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type == GO_LABEL))
    {
        pLABEL Label = reinterpret_cast<pLABEL>(Object);

        if ((Label->Caption.Font != nullptr) && IsDynamicMemory(Label->Caption.Font))
            free(Label->Caption.Font);
        Label->Caption.Font = nullptr;

        if ((Label->Caption.Text != nullptr) && IsDynamicMemory(Label->Caption.Text))
            free(Label->Caption.Text);
        Label->Caption.Text = nullptr;
    }
}

pTEXT GuiLbl::GetTextLabel(pGUIOBJECT Object)
{
    if ((Object != nullptr) && (Object->Type == GO_LABEL))
    {
        reinterpret_cast<pLABEL>(Object)->Caption.Color.BackColor =
            reinterpret_cast<pLABEL>(Object)->ForeColor;
        return &reinterpret_cast<pLABEL>(Object)->Caption;
    }
    return nullptr;
}

boolean GuiLbl::SetTextLabel(pGUIOBJECT Object, pTEXT ObjectText)
{
    if ((Object != nullptr) && (Object->Type == GO_LABEL) && (ObjectText != nullptr))
    {
        reinterpret_cast<pLABEL>(Object)->Caption = *ObjectText;
        reinterpret_cast<pLABEL>(Object)->Caption.Color.BackColor =
            reinterpret_cast<pLABEL>(Object)->ForeColor;
        return true;
    }
    return false;
}
