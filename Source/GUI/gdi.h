/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2021, 2020, 2019 AJScorp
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
#ifndef _GDI_H_
#define _GDI_H_

#include "gdiutils.h"
#include "patterns.hpp"

class GDI : public Singleton<GDI>
{
    friend class Singleton<GDI>;
public:
    /* Drawing primitives */
    static void   FillRectangle(TVLINDEX Layer, TRECT Rct, TCOLOR Color);
    static void   DrawLine(TVLINDEX Layer, TPOINT P0, TPOINT P1, TCOLOR Color);
    static void   SetPixel(TVLINDEX Layer, TPOINT P, TCOLOR Color);
    static void   DrawFrame(TVLINDEX Layer, pRECT Client, pRECT Clip, TCOLOR Color);
    static void   Draw3DFrame(TVLINDEX Layer, pRECT Client, pRECT Clip, TCOLOR LightColor,
                              TCOLOR ShadowColor, boolean Pressed);
    static void   FillRectangleX(pLCONTEXT lc, pRECT Rct, TCOLOR Color);

    /* Region/rectangle list primitives */
    static pRLIST CreateRList();
    static pRLIST DeleteRList(pRLIST RList);

    /* Coordinate conversions */
    static TPOINT LocalToGlobalPt(pPOINT pt, pPOINT Offset);
    static TPOINT GlobalToLocalPt(pPOINT pt, pPOINT Offset);
    static TRECT  LocalToGlobalRct(pRECT rct, pPOINT Offset);
    static TRECT  GlobalToLocalRct(pRECT rct, pPOINT Offset);
    static TPOINT ScreenToLayerPt(TVLINDEX Layer, pPOINT pt);

    /* Set algebra on rectangles / regions */
    static boolean ANDRectangles(pRECT a, pRECT b);
    static pDLIST  ADDRectangles(pRECT a, pRECT b);
    static pRLIST  SUBRectangles(pRECT a, pRECT b);
    static boolean ADDRectToRegion(pDLIST Region, pRECT Rct);
    static boolean SUBRectFromRegion(pDLIST Region, pRECT Rct);

private:
    GDI() = default;
};

extern GDI& Gdi;

#endif /* _GDI_H_ */
