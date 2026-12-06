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
 * QPainter::Icon — built-in vector icon set.
 *
 * Every icon is drawn from the AA primitives on a 48×48 design grid (double
 * the usual 24-unit icon grid, so half-units are integers) and scaled to the
 * requested Size, so one definition serves 16 px list glyphs and 64 px hero
 * icons alike. Strokes are ~1/12 of the size, like Material Symbols.
 *
 * Adding an icon: append to TQICON in qpainter.h and add a case below.
 *---------------------------------------------------------------------------*/
#pragma GCC optimize ("O2", "no-strict-aliasing")

#include "systemconfig.h"
#include "qpainter.h"

void QPainter::Icon(uint32_t Id, int32_t cx, int32_t cy, int32_t Size, QColor c)
{
    if ((Size <= 0) || (Id == QI_NONE) || (Id >= QI_COUNT)) return;

    /* Grid (0..48) → origin-relative Q6. */
    const int32_t bx = cx << 6, by = cy << 6;
    auto X  = [&](int32_t g) { return bx + ((g - 24) * Size * 4) / 3; };
    auto Y  = [&](int32_t g) { return by + ((g - 24) * Size * 4) / 3; };
    auto U  = [&](int32_t g) { return (g * Size * 4) / 3; };          /* length */
    const int32_t Sw = (Size * 64) / 12;                              /* stroke */

    auto L  = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1)
              { LineQ6(X(x0), Y(y0), X(x1), Y(y1), Sw, c); };
    auto Lw = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w)
              { LineQ6(X(x0), Y(y0), X(x1), Y(y1), U(w), c); };
    auto D  = [&](int32_t x, int32_t y, int32_t r)                    /* disc   */
              { LineQ6(X(x), Y(y), X(x), Y(y), 2 * U(r), c); };
    auto A  = [&](int32_t x, int32_t y, int32_t r, int32_t s, int32_t sp, int32_t w)
              { ArcCore(X(x) + (Ox << 6), Y(y) + (Oy << 6), U(r), (w > 0) ? U(w) : Sw, QDEG(s), QDEG(sp), c); };
    auto T  = [&](int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2)
              { TriangleQ6(X(x0), Y(y0), X(x1), Y(y1), X(x2), Y(y2), c); };
    auto F  = [&](int32_t x, int32_t y, int32_t w, int32_t h, int32_t r)
              { FillRound(X(x) >> 6, Y(y) >> 6, U(w) >> 6, U(h) >> 6, U(r) >> 6, c); };
    auto Rays = [&](int32_t r0, int32_t r1, int32_t n, int32_t w)
    {
        for (int32_t k = 0; k < n; ++k)
        {
            const int32_t a = (k * QANG_TURN) / n;
            const int32_t s = QSin(a), co = QCos(a);
            LineQ6(bx + ((U(r0) * s) >> 14), by - ((U(r0) * co) >> 14),
                   bx + ((U(r1) * s) >> 14), by - ((U(r1) * co) >> 14), U(w), c);
        }
    };

    switch (Id)
    {
    case QI_CHECK:          L(10, 25, 19, 34); L(19, 34, 38, 15); break;
    case QI_CLOSE:          L(14, 14, 34, 34); L(34, 14, 14, 34); break;
    case QI_PLUS:           L(24, 11, 24, 37); L(11, 24, 37, 24); break;
    case QI_MINUS:          L(11, 24, 37, 24); break;
    case QI_CHEVRON_LEFT:   L(29, 12, 17, 24); L(17, 24, 29, 36); break;
    case QI_CHEVRON_RIGHT:  L(19, 12, 31, 24); L(31, 24, 19, 36); break;
    case QI_CHEVRON_UP:     L(12, 29, 24, 17); L(24, 17, 36, 29); break;
    case QI_CHEVRON_DOWN:   L(12, 19, 24, 31); L(24, 31, 36, 19); break;
    case QI_ARROW_BACK:     L(11, 24, 37, 24); L(11, 24, 22, 13); L(11, 24, 22, 35); break;
    case QI_ARROW_FORWARD:  L(11, 24, 37, 24); L(37, 24, 26, 13); L(37, 24, 26, 35); break;
    case QI_MENU:           L(9, 14, 39, 14); L(9, 24, 39, 24); L(9, 34, 39, 34); break;
    case QI_MORE:           D(24, 11, 4); D(24, 24, 4); D(24, 37, 4); break;
    case QI_HOME:
        L(7, 24, 24, 8); L(24, 8, 41, 24);
        L(13, 20, 13, 39); L(35, 20, 35, 39); L(13, 39, 35, 39);
        Lw(24, 30, 24, 39, 6);
        break;
    case QI_SEARCH:         A(20, 20, 11, 0, 360, 0); L(28, 28, 39, 39); break;
    case QI_SETTINGS:
        A(24, 24, 11, 0, 360, 7);
        Rays(14, 18, 8, 7);
        break;
    case QI_POWER:          A(24, 26, 14, 35, 290, 0); L(24, 7, 24, 23); break;
    case QI_LOCK:
        F(11, 21, 26, 20, 4);
        A(24, 20, 8, 270, 180, 0); L(16, 20, 16, 23); L(32, 20, 32, 23);
        break;
    case QI_UNLOCK:
        F(11, 21, 26, 20, 4);
        A(24, 14, 8, 270, 180, 0); L(16, 14, 16, 23);
        break;
    case QI_PLAY:           T(15, 9, 39, 24, 15, 39); break;
    case QI_PAUSE:          Lw(17, 12, 17, 36, 7); Lw(31, 12, 31, 36, 7); break;
    case QI_STOP:           F(12, 12, 24, 24, 4); break;
    case QI_INFO:           A(24, 24, 18, 0, 360, 0); D(24, 15, 3); L(24, 22, 24, 34); break;
    case QI_WARNING:
        L(24, 7, 42, 39); L(42, 39, 6, 39); L(6, 39, 24, 7);
        L(24, 18, 24, 28); D(24, 33, 3);
        break;
    case QI_HEART:
        D(16, 18, 9); D(32, 18, 9);
        T(8, 21, 40, 21, 24, 39);
        break;
    case QI_STAR:
    {
        /* Inner disc + five tip triangles (a concave polygon split into
         * convex pieces whose shared edges sit inside the disc). */
        const int32_t Ro = U(19), Ri = U(8);
        const int32_t sx = bx, sy = by + U(2);
        LineQ6(sx, sy, sx, sy, 2 * Ri, c);
        for (int32_t k = 0; k < 5; ++k)
        {
            const int32_t a  = (k * QANG_TURN) / 5;
            const int32_t a0 = a - QANG_TURN / 10, a1 = a + QANG_TURN / 10;
            TriangleQ6(sx + ((Ri * QSin(a0)) >> 14), sy - ((Ri * QCos(a0)) >> 14),
                       sx + ((Ro * QSin(a))  >> 14), sy - ((Ro * QCos(a))  >> 14),
                       sx + ((Ri * QSin(a1)) >> 14), sy - ((Ri * QCos(a1)) >> 14), c);
        }
        break;
    }
    case QI_BELL:
        A(24, 21, 10, 270, 180, 0); L(14, 21, 14, 32); L(34, 21, 34, 32);
        L(9, 34, 39, 34); D(24, 40, 3);
        break;
    case QI_BLUETOOTH:
        L(15, 16, 32, 32); L(32, 32, 24, 40); L(24, 40, 24, 8); L(24, 8, 32, 16); L(32, 16, 15, 32);
        break;
    case QI_WIFI:
        A(24, 38, 8, 315, 90, 0); A(24, 38, 17, 315, 90, 0); A(24, 38, 26, 315, 90, 0);
        D(24, 38, 3);
        break;
    case QI_BATTERY:
    {
        const int32_t x0 = X(7) >> 6, y0 = Y(15) >> 6;
        const int32_t w  = U(31) >> 6, h = U(18) >> 6;
        Stroke(x0, y0, w, h, U(4) >> 6, (Sw + 32) >> 6, c);
        F(38, 20, 4, 8, 1);
        F(11, 19, 18, 10, 1);
        break;
    }
    case QI_SUN:            D(24, 24, 8); Rays(13, 18, 8, 0 + 4); break;
    case QI_MOON:           A(24, 24, 13, 180, 230, 9); break;
    case QI_CLOCK:          A(24, 24, 18, 0, 360, 0); L(24, 24, 24, 13); L(24, 24, 32, 29); break;
    case QI_USER:           D(24, 15, 8); A(24, 41, 7, 270, 180, 14); break;
    case QI_CAR:
        F(6, 23, 36, 12, 4);
        F(16, 13, 16, 11, 3); T(11, 24, 16, 13, 16, 24); T(32, 13, 37, 24, 32, 24);
        D(14, 36, 4); D(34, 36, 4);
        break;
    case QI_KEY:
        A(15, 24, 7, 0, 360, 0);
        L(22, 24, 41, 24); L(34, 24, 34, 31); L(40, 24, 40, 30);
        break;
    case QI_REFRESH:
    {
        A(24, 24, 15, 60, 290, 0);
        /* Arrow head tangent to the arc end, pointing clockwise. */
        const int32_t a  = QDEG(350);
        const int32_t s  = QSin(a), co = QCos(a);
        const int32_t ex = bx + ((U(15) * s) >> 14), ey = by - ((U(15) * co) >> 14);
        const int32_t tx = (U(7) * co) >> 14, ty = (U(7) * s) >> 14;      /* tangent */
        const int32_t nx = (U(6) * s) >> 14,  ny = -(U(6) * co) >> 14;    /* radial  */
        TriangleQ6(ex + tx, ey + ty, ex + nx, ey + ny, ex - nx, ey - ny, c);
        break;
    }
    case QI_TV:
    {
        Stroke(X(6) >> 6, Y(9) >> 6, U(36) >> 6, U(25) >> 6, U(4) >> 6, (Sw + 32) >> 6, c);
        L(24, 34, 24, 39); L(16, 40, 32, 40);
        break;
    }
    case QI_SNOWFLAKE:      Rays(0, 18, 6, 4); D(24, 24, 3); break;
    case QI_BULB:
        A(24, 19, 11, 225, 270, 0);           /* opening at the bottom */
        L(16, 27, 19, 33); L(32, 27, 29, 33);
        L(19, 34, 29, 34); L(20, 39, 28, 39);
        break;
    case QI_GARAGE:
        L(6, 20, 24, 8); L(24, 8, 42, 20);
        L(10, 18, 10, 40); L(38, 18, 38, 40);
        L(16, 26, 32, 26); L(16, 32, 32, 32); L(16, 38, 32, 38);
        break;
    case QI_SPEAKER:
    case QI_MUTE:
        F(7, 18, 9, 12, 1);
        T(14, 18, 27, 8, 27, 40); T(14, 18, 27, 40, 14, 30);
        if (Id == QI_SPEAKER) { A(29, 24, 7, 45, 90, 0); A(29, 24, 14, 45, 90, 0); }
        else                  { L(33, 18, 42, 30); L(42, 18, 33, 30); }
        break;
    default:
        break;
    }
}
