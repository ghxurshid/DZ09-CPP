/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2023 - 2019 AJScorp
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
#ifndef _GDIUTILS_H_
#define _GDIUTILS_H_

#define RGB_565(v)                  static_cast<TCOLOR>((((v) & 0xF80000u) >> 8) | (((v) & 0xFC00u) >> 5) | (((v) & 0xF8u)) >> 3)
/* __typeof__ works in both GCC C and GCC C++ modes */
#define NORMALIZEVAL(c0, c1)        do\
                                    {\
                                        __typeof__(c0) tval;\
\
                                        if ((c0) > (c1))\
                                        {\
                                            tval = (c0);\
                                            (c0) = (c1);\
                                            (c1) = tval;\
                                        }\
                                    }\
                                    while(0)

/* Value-Object builder helpers — kept as free functions because they are
 * named-argument constructors for plain aggregate types and have no state. */
extern TPOINT Point(int16_t x, int16_t y);
extern TRECT Rect(int16_t l, int16_t t, int16_t r, int16_t b);
extern TSIZEXY SizeXY(uint16_t sx, uint16_t sy);

/* Stateless geometric predicates — kept as free functions for the same
 * reason: no associated state, used pervasively (including macro-style). */
extern boolean IsRectsOverlaps(pRECT a, pRECT b);
extern boolean IsPointInRect(pPOINT Pt, pRECT Rct);
extern boolean IsRectCollapsed(pRECT rct);

#endif /* _GDIUTILS_H_ */
