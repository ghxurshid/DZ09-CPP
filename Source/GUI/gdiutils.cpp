// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
/*---------------------------------------------------------------------------
 * GDI utility functions — C++ translation.
 *
 * Design Patterns:
 *   Value Object — TPOINT / TRECT / TSIZEXY are plain aggregate value types;
 *   builder helpers (Point, Rect, SizeXY) create them with named arguments.
 *
 * SOLID:
 *   SRP — owns rectangle/region arithmetic and pixel-access utilities only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gdi.h"

static void GDI_MergeRectsInRegion(pDLIST Region)
{
    pDLITEM ModItem, CmpItem;
    pRECT   ModRect, CmpRect;

    if ((Region == nullptr) || (DL_GetItemsCount(Region) <= 1)) return;

    ModItem = DL_GetFirstItem(Region);
    CmpItem = DL_GetNextItem(ModItem);

    while ((ModItem != nullptr) && (CmpItem != nullptr))
    {
        ModRect = &static_cast<pRECTITEM>(ModItem->Data)->Rct;
        while (CmpItem != nullptr)
        {
            CmpRect = &static_cast<pRECTITEM>(CmpItem->Data)->Rct;

            if ((ModRect->t == CmpRect->t) && (ModRect->b == CmpRect->b) &&
                    ((ModRect->l - CmpRect->r == 1) || (CmpRect->l - ModRect->r == 1)))
            {
                pDLITEM tmpItem = DL_GetNextItem(CmpItem);

                ModRect->l = min(ModRect->l, CmpRect->l);
                ModRect->r = max(ModRect->r, CmpRect->r);

                DL_DeleteItem(Region, CmpItem);
                CmpItem = tmpItem;
                continue;
            }
            CmpItem = DL_GetNextItem(CmpItem);
        }
        ModItem = DL_GetNextItem(ModItem);
        CmpItem = DL_GetNextItem(ModItem);
    }
}

/* a in b or b in a, a = larger rectangle. File-local; not part of public API. */
static boolean GDI_IsRectInRect(pRECT a, pRECT b)
{
    if ((a == nullptr) || (b == nullptr)) return false;
    if (!IsRectsOverlaps(a, b)) return false;

    if (IsPointInRect(&a->lt, b) && IsPointInRect(&a->rb, b))
    {
        memcpy(a, b, sizeof(TRECT));
        return true;
    }
    else if (IsPointInRect(&b->lt, a) && IsPointInRect(&b->rb, a))
    {
        return true;
    }
    return false;
}

static uint8_t *GDI_GetPixelPtr(pLCONTEXT lc, TPOINT pt)
{
    uint8_t *p = static_cast<uint8_t *>(lc->FrameBuffer);

    return &p[(pt.y * (lc->LayerRgn.r - lc->LayerRgn.l + 1) + pt.x) * lc->BPP];
}

TPOINT Point(int16_t x, int16_t y)
{
    TPOINT Result = {x, y};

    return Result;
}

TRECT Rect(int16_t l, int16_t t, int16_t r, int16_t b)
{
    TRECT Result = {l, t, r, b};

    return Result;
}

TSIZEXY SizeXY(uint16_t sx, uint16_t sy)
{
    TSIZEXY Result;

    Result.sx = sx;
    Result.sy = sy;

    return Result;
}

boolean IsRectsOverlaps(pRECT a, pRECT b)
{
    if ((a != nullptr) && (b != nullptr))
    {
        if ((a->l > a->r) || (a->t > a->b)) return false;
        if ((b->l > b->r) || (b->t > b->b)) return false;
        if ((a->l > b->r) || (a->r < b->l)) return false;
        if ((a->t > b->b) || (a->b < b->t)) return false;
        return true;
    }
    return false;
}

boolean IsPointInRect(pPOINT Pt, pRECT Rct)
{
    return ((Rct != nullptr) && (Pt != nullptr) &&
            (Pt->x >= Rct->l) && (Pt->x <= Rct->r) &&
            (Pt->y >= Rct->t) && (Pt->y <= Rct->b)) ? true : false;
}

boolean IsRectCollapsed(pRECT rct)
{
    return (rct == nullptr) ||
           (rct->l > rct->r) || (rct->t > rct->b);
}

pRLIST GDI::CreateRList()
{
    pRLIST tmpRList = static_cast<pRLIST>(malloc(sizeof(TRLIST)));

    if (tmpRList != nullptr)
        tmpRList->Count = 0;

    return tmpRList;
}

pRLIST GDI::DeleteRList(pRLIST RList)
{
    free(RList);
    return nullptr;
}

TPOINT GDI::LocalToGlobalPt(pPOINT pt, pPOINT Offset)
{
    TPOINT Res = {0, 0};

    if (pt != nullptr)
    {
        if (Offset != nullptr)
        {
            Res.x = static_cast<int16_t>(Offset->x + pt->x);
            Res.y = static_cast<int16_t>(Offset->y + pt->y);
        }
        else
        {
            Res.x = pt->x;
            Res.y = pt->y;
        }
    }
    return Res;
}

TPOINT GDI::GlobalToLocalPt(pPOINT pt, pPOINT Offset)
{
    TPOINT Res = {0, 0};

    if (pt != nullptr)
    {
        if (Offset != nullptr)
        {
            Res.x = static_cast<int16_t>(pt->x - Offset->x);
            Res.y = static_cast<int16_t>(pt->y - Offset->y);
        }
        else
        {
            Res.x = pt->x;
            Res.y = pt->y;
        }
    }
    return Res;
}

TRECT GDI::LocalToGlobalRct(pRECT rct, pPOINT Offset)
{
    TRECT Res = {{0, 0, 0, 0}};

    if (rct != nullptr)
    {
        if (Offset != nullptr)
        {
            Res.l = static_cast<int16_t>(Offset->x + rct->l);
            Res.t = static_cast<int16_t>(Offset->y + rct->t);
            Res.r = static_cast<int16_t>(Offset->x + rct->r);
            Res.b = static_cast<int16_t>(Offset->y + rct->b);
        }
        else
        {
            Res.l = rct->l;
            Res.t = rct->t;
            Res.r = rct->l;
            Res.b = rct->t;
        }
    }
    return Res;
}

TRECT GDI::GlobalToLocalRct(pRECT rct, pPOINT Offset)
{
    TRECT Res = {{0, 0, 0, 0}};

    if (rct != nullptr)
    {
        if (Offset != nullptr)
        {
            Res.l = static_cast<int16_t>(rct->l - Offset->x);
            Res.t = static_cast<int16_t>(rct->t - Offset->y);
            Res.r = static_cast<int16_t>(rct->r - Offset->x);
            Res.b = static_cast<int16_t>(rct->b - Offset->y);
        }
        else
        {
            Res.l = rct->l;
            Res.t = rct->t;
            Res.r = rct->l;
            Res.b = rct->t;
        }
    }
    return Res;
}

TPOINT GDI::ScreenToLayerPt(TVLINDEX Layer, pPOINT pt)
{
    TPOINT Res;

    if ((pt == nullptr) || (Layer >= LCDIF_NUMLAYERS) || (GUILayer[Layer] == nullptr))
        Res.x = Res.y = 0;
    else
    {
        Res.x = static_cast<int16_t>(pt->x + LCDScreen.ScreenOffset.x -
                                     LCDScreen.VLayer[Layer].LayerOffset.x);
        Res.y = static_cast<int16_t>(pt->y + LCDScreen.ScreenOffset.y -
                                     LCDScreen.VLayer[Layer].LayerOffset.y);
    }
    return Res;
}

/* a = a & b */
boolean GDI::ANDRectangles(pRECT a, pRECT b)
{
    if ((a != nullptr) && (b != nullptr))
    {
        if (IsRectsOverlaps(a, b))
        {
            a->l = max(a->l, b->l);
            a->r = min(a->r, b->r);
            a->t = max(a->t, b->t);
            a->b = min(a->b, b->b);
            return true;
        }
    }
    return false;
}

/* a + b */
pDLIST GDI::ADDRectangles(pRECT a, pRECT b)
{
    pDLIST    ResRects = nullptr;
    pRECTITEM tmpRectA, tmpRectB;

    if ((a == nullptr) || (b == nullptr)) return nullptr;
    if (!IsRectsOverlaps(a, b))
    {
        ResRects = DL_Create();
        if (ResRects != nullptr)
        {
            tmpRectA = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
            tmpRectB = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
            if ((tmpRectA == nullptr) || (tmpRectB == nullptr))
            {
                free(tmpRectA);
                free(tmpRectB);
                free(ResRects);
                return nullptr;
            }
            tmpRectA->Rct = *a;
            tmpRectB->Rct = *b;
            DL_AddItemPtr(ResRects, &tmpRectA->ListHeader);
            DL_AddItemPtr(ResRects, &tmpRectB->ListHeader);
        }
    }
    else
    {
        if (GDI_IsRectInRect(a, b))
        {
            tmpRectA = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
            if (tmpRectA != nullptr)
            {
                ResRects = DL_Create();
                tmpRectA->Rct = *a;
                if (ResRects != nullptr) DL_AddItemPtr(ResRects, &tmpRectA->ListHeader);
                else
                {
                    free(tmpRectA);
                    return nullptr;
                }
            }
        }
        else
        {
            pRLIST tmpRList = SUBRectangles(a, b);

            if (tmpRList != nullptr)
            {
                if (tmpRList->Count &&
                        ((ResRects = DL_Create()) != nullptr))
                {
                    uint32_t i;

                    for (i = 0; i < tmpRList->Count; i++)
                    {
                        tmpRectB = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
                        if (tmpRectB != nullptr)
                        {
                            tmpRectB->Rct = tmpRList->Item[i];
                            DL_AddItemPtr(ResRects, &tmpRectB->ListHeader);
                        }
                    }
                    tmpRectB = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
                    if (tmpRectB != nullptr)
                    {
                        tmpRectB->Rct = *b;
                        DL_AddItemPtr(ResRects, &tmpRectB->ListHeader);
                    }
                }
                free(tmpRList);
            }
        }
    }
    return ResRects;
}

/* a - b */
pRLIST GDI::SUBRectangles(pRECT a, pRECT b)
{
    pRLIST Rlist = CreateRList();

    if (Rlist == nullptr) return nullptr;
    if ((a == nullptr) || (b == nullptr)) return Rlist;

    if (!IsRectsOverlaps(a, b))
    {
        Rlist->Item[Rlist->Count++] = *a;
        return Rlist;
    }

    if ((b->r - b->l) >= 0)
    {
        if ((b->t - a->t) > 0)
        {
            /* Top horizontal rectangle */
            Rlist->Item[Rlist->Count].l = a->l;
            Rlist->Item[Rlist->Count].t = a->t;
            Rlist->Item[Rlist->Count].r = a->r;
            Rlist->Item[Rlist->Count].b = static_cast<int16_t>(b->t - 1);
            Rlist->Count++;
        }
        if ((a->b - b->b) > 0)
        {
            /* Bottom horizontal rectangle */
            Rlist->Item[Rlist->Count].l = a->l;
            Rlist->Item[Rlist->Count].t = static_cast<int16_t>(b->b + 1);
            Rlist->Item[Rlist->Count].r = a->r;
            Rlist->Item[Rlist->Count].b = a->b;
            Rlist->Count++;
        }
    }
    if ((a->b - a->t) >= 0)
    {
        if ((a->r - b->r) > 0)
        {
            /* Right vertical rectangle */
            Rlist->Item[Rlist->Count].l = static_cast<int16_t>(b->r + 1);
            Rlist->Item[Rlist->Count].t = max(a->t, b->t);
            Rlist->Item[Rlist->Count].r = a->r;
            Rlist->Item[Rlist->Count].b = min(a->b, b->b);
            Rlist->Count++;
        }
        if ((b->l - a->l) > 0)
        {
            /* Left vertical rectangle */
            Rlist->Item[Rlist->Count].l = a->l;
            Rlist->Item[Rlist->Count].t = max(a->t, b->t);
            Rlist->Item[Rlist->Count].r = static_cast<int16_t>(b->l - 1);
            Rlist->Item[Rlist->Count].b = min(a->b, b->b);
            Rlist->Count++;
        }
    }
    return Rlist;
}

boolean GDI::ADDRectToRegion(pDLIST Region, pRECT Rct)
{
    pRECTITEM tmpRectItem;

    if ((Region == nullptr) || (Rct == nullptr)) return false;

    if (DL_GetItemsCount(Region))
    {
        pDLITEM tmpItem = DL_GetFirstItem(Region);

        while (tmpItem != nullptr)
        {
            pRECT tmpRect = &static_cast<pRECTITEM>(tmpItem->Data)->Rct;

            if (IsRectsOverlaps(tmpRect, Rct))
            {
                pRLIST tmpList = SUBRectangles(tmpRect, Rct);

                if (tmpList != nullptr)
                {
                    if (tmpList->Count)
                    {
                        uint32_t i;

                        *tmpRect = tmpList->Item[0];

                        for (i = 1; i < tmpList->Count; i++)
                        {
                            pRECTITEM newItem = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
                            if (newItem != nullptr)
                            {
                                newItem->Rct = tmpList->Item[i];
                                DL_InsertItemBeforePtr(Region, tmpItem, &newItem->ListHeader);
                            }
                        }
                    }
                    else
                    {
                        pDLITEM tmpSUBItem = DL_GetNextItem(tmpItem);

                        DL_DeleteItem(Region, tmpItem);

                        tmpItem = tmpSUBItem;
                        free(tmpList);
                        continue;
                    }
                    free(tmpList);
                }
            }
            tmpItem = DL_GetNextItem(tmpItem);
        }
    }
    tmpRectItem = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));
    if (tmpRectItem != nullptr)
    {
        tmpRectItem->Rct = *Rct;
        if (!DL_AddItemPtr(Region, &tmpRectItem->ListHeader)) free(tmpRectItem);
        else return true;
    }
    return false;
}

boolean GDI::SUBRectFromRegion(pDLIST Region, pRECT Rct)
{
    if (Region == nullptr) return false;

    if (DL_GetItemsCount(Region) && (Rct != nullptr))
    {
        pDLITEM tmpItem = DL_GetFirstItem(Region);

        while (tmpItem != nullptr)
        {
            pRECT tmpRect = &static_cast<pRECTITEM>(tmpItem->Data)->Rct;

            if (IsRectsOverlaps(tmpRect, Rct))
            {
                pRLIST tmpList = SUBRectangles(tmpRect, Rct);

                if (tmpList != nullptr)
                {
                    if (tmpList->Count)
                    {
                        uint32_t i;

                        *tmpRect = tmpList->Item[0];

                        for (i = 1; i < tmpList->Count; i++)
                        {
                            pRECTITEM newItem = static_cast<pRECTITEM>(malloc(sizeof(TRECTITEM)));

                            if (newItem != nullptr)
                            {
                                newItem->Rct = tmpList->Item[i];
                                DL_InsertItemBeforePtr(Region, tmpItem, &newItem->ListHeader);
                            }
                        }
                    }
                    else
                    {
                        pDLITEM tmpSUBItem = DL_GetNextItem(tmpItem);

                        DL_DeleteItem(Region, tmpItem);

                        tmpItem = tmpSUBItem;
                        free(tmpList);
                        continue;
                    }
                    free(tmpList);
                }
            }
            tmpItem = DL_GetNextItem(tmpItem);
        }
        GDI_MergeRectsInRegion(Region);
    }
    return DL_GetItemsCount(Region) != 0;
}

void GDI::FillRectangleX(pLCONTEXT lc, pRECT Rct, TCOLOR Color)
{
    int32_t  x, y, dpx;

    if ((lc == nullptr) || (Rct == nullptr) || (lc->FrameBuffer == nullptr)) return;

    dpx = lc->LayerRgn.r - (Rct->r - Rct->l);

    switch (lc->ColorFormat)
    {
    case CF_RGB565:
    {
        uint16_t *p = reinterpret_cast<uint16_t *>(GDI_GetPixelPtr(lc, Rct->lt));

        Color = RGB_565(Color);
        for (y = Rct->t; y <= Rct->b; y++)
        {
            for (x = Rct->l; x <= Rct->r; x++) *p++ = static_cast<uint16_t>(Color);
            p += dpx;
        }
    }
    break;
    case CF_ARGB8888:
    case CF_PARGB8888:
    case CF_xRGB8888:
    {
        uint32_t *p = reinterpret_cast<uint32_t *>(GDI_GetPixelPtr(lc, Rct->lt));

        for (y = Rct->t; y <= Rct->b; y++)
        {
            for (x = Rct->l; x <= Rct->r; x++) *p++ = Color;
            p += dpx;
        }
    }
    break;
    default:
        break;
    }
}
