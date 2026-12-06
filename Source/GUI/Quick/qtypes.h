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
 * Quick — value types shared by the whole toolkit: colours, rectangles,
 * fixed-point maths and the QtQuick easing-curve catalogue.
 *
 * No floating point anywhere: the ARM7/ARM9 core has no FPU and soft-float
 * would dominate every frame. Conventions used throughout Quick:
 *
 *   QColor     0xAABBGGRR — identical byte order to TCOLOR, so theme
 *              colours and clXXX constants can be passed straight in.
 *              Write colours as web hex with QHex(0x2196F3).
 *   Progress   Q12: 0 … QONE (4096) == 0.0 … 1.0. Easings may overshoot
 *              (Back / Elastic) and return values outside that range.
 *   Angles     public API takes DEGREES, 0° = 12 o'clock, clockwise
 *              (a clock face, which is what a watch UI wants). Internally
 *              a binary angle of QANG_TURN (1024) units per revolution.
 *   Geometry   int16 pixels; a rect covers [x, x+w) × [y, y+h).
 *---------------------------------------------------------------------------*/
#ifndef _QTYPES_H_
#define _QTYPES_H_

#include <stdint.h>
#include "gditypes.h"

/*============================================================================
 * Colour
 *============================================================================*/
typedef uint32_t QColor;

constexpr QColor QRgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    return ((a & 0xFFu) << 24) | ((b & 0xFFu) << 16) | ((g & 0xFFu) << 8) | (r & 0xFFu);
}
constexpr QColor QRgb(uint32_t r, uint32_t g, uint32_t b) { return QRgba(r, g, b, 0xFFu); }
/* Web-style hex: QHex(0xFF5722). QHexA takes 0xAARRGGBB. */
constexpr QColor QHex(uint32_t rgb)   { return QRgb(rgb >> 16, rgb >> 8, rgb); }
constexpr QColor QHexA(uint32_t argb) { return QRgba(argb >> 16, argb >> 8, argb, argb >> 24); }

constexpr uint32_t QRed  (QColor c) { return c & 0xFFu; }
constexpr uint32_t QGreen(QColor c) { return (c >> 8) & 0xFFu; }
constexpr uint32_t QBlue (QColor c) { return (c >> 16) & 0xFFu; }
constexpr uint32_t QAlpha(QColor c) { return c >> 24; }
constexpr QColor   QWithAlpha(QColor c, uint32_t a) { return (c & 0x00FFFFFFu) | ((a & 0xFFu) << 24); }

#define Q_TRANSPARENT   (0x00000000u)
#define Q_WHITE         (0xFFFFFFFFu)
#define Q_BLACK         (0xFF000000u)

/* Linear blend a→b, T in 0..255 (all four channels). */
QColor   QMix(QColor a, QColor b, uint32_t T);
inline QColor QLighter(QColor c, uint32_t T) { return QMix(c, QWithAlpha(Q_WHITE, QAlpha(c)), T); }
inline QColor QDarker (QColor c, uint32_t T) { return QMix(c, QWithAlpha(Q_BLACK, QAlpha(c)), T); }
/* Multiply the alpha channel by Op/255. */
inline QColor QFade(QColor c, uint32_t Op) { return QWithAlpha(c, (QAlpha(c) * Op + 127u) / 255u); }

/* Same packing as gdiutils' RGB_565: blue in the top field. */
constexpr uint16_t QTo565(QColor c)
{
    return static_cast<uint16_t>(((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c & 0xF8u) >> 3));
}

/*============================================================================
 * Rectangle
 *============================================================================*/
struct QRect
{
    int16_t x, y, w, h;

    bool    Empty()  const { return (w <= 0) || (h <= 0); }
    int16_t Right()  const { return static_cast<int16_t>(x + w); }   /* exclusive */
    int16_t Bottom() const { return static_cast<int16_t>(y + h); }   /* exclusive */
    bool    Contains(int32_t px, int32_t py) const
    {
        return (px >= x) && (py >= y) && (px < x + w) && (py < y + h);
    }
    QRect Intersected(const QRect &o) const;
    QRect United(const QRect &o) const;                /* bounding union      */
    QRect Adjusted(int32_t Grow) const;                /* grow (or shrink <0) */
    QRect Translated(int32_t dx, int32_t dy) const;
    TRECT ToTRect() const;                             /* inclusive l,t,r,b   */
    static QRect FromTRect(const TRECT &r);
};

inline QRect QMakeRect(int32_t x, int32_t y, int32_t w, int32_t h)
{
    QRect r = { static_cast<int16_t>(x), static_cast<int16_t>(y),
                static_cast<int16_t>(w), static_cast<int16_t>(h) };
    return r;
}

/*============================================================================
 * Fixed-point maths
 *============================================================================*/
#define QONE            4096                    /* Q12 1.0                    */
#define QANG_TURN       1024                    /* binary angle units / turn  */
#define QDEG(d)         (static_cast<int32_t>(d) * QANG_TURN / 360)

uint32_t QSqrt(uint32_t v);                     /* floor(sqrt(v))             */
int32_t  QSin(int32_t Ang);                     /* Q14 (16384 == 1.0)         */
inline int32_t QCos(int32_t Ang) { return QSin(Ang + QANG_TURN / 4); }
/* Clock angle of the vector (dx, dy) in screen space: 0 = up, 256 = right,
 * 512 = down, 768 = left. */
int32_t  QAngleOf(int32_t dx, int32_t dy);

/* Decimal text of v into Out (needs 12 bytes); returns the length. */
int32_t  QItoa(int32_t v, char *Out);

template<typename T> inline T QClamp(T v, T lo, T hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }
template<typename T> inline T QAbs(T v)               { return (v < 0) ? -v : v; }
inline int32_t QLerp(int32_t a, int32_t b, int32_t t12) { return a + (((b - a) * t12) >> 12); }

/*============================================================================
 * Easing curves — the QtQuick (QEasingCurve) catalogue, plus the cubic
 * Bézier curves modern design systems use (Material 3 / CSS "ease").
 *============================================================================*/
typedef enum tag_QEASING
{
    QE_LINEAR = 0,
    QE_IN_QUAD,     QE_OUT_QUAD,     QE_INOUT_QUAD,     QE_OUTIN_QUAD,
    QE_IN_CUBIC,    QE_OUT_CUBIC,    QE_INOUT_CUBIC,    QE_OUTIN_CUBIC,
    QE_IN_QUART,    QE_OUT_QUART,    QE_INOUT_QUART,    QE_OUTIN_QUART,
    QE_IN_QUINT,    QE_OUT_QUINT,    QE_INOUT_QUINT,    QE_OUTIN_QUINT,
    QE_IN_SINE,     QE_OUT_SINE,     QE_INOUT_SINE,     QE_OUTIN_SINE,
    QE_IN_EXPO,     QE_OUT_EXPO,     QE_INOUT_EXPO,     QE_OUTIN_EXPO,
    QE_IN_CIRC,     QE_OUT_CIRC,     QE_INOUT_CIRC,     QE_OUTIN_CIRC,
    QE_IN_ELASTIC,  QE_OUT_ELASTIC,  QE_INOUT_ELASTIC,  QE_OUTIN_ELASTIC,
    QE_IN_BACK,     QE_OUT_BACK,     QE_INOUT_BACK,     QE_OUTIN_BACK,
    QE_IN_BOUNCE,   QE_OUT_BOUNCE,   QE_INOUT_BOUNCE,   QE_OUTIN_BOUNCE,
    QE_FAST_OUT_SLOW_IN,            /* Material: cubic-bezier(.4, 0, .2, 1)    */
    QE_EMPHASIZED_DECELERATE,       /* Material 3: (.05, .7, .1, 1) — enters  */
    QE_EMPHASIZED_ACCELERATE,       /* Material 3: (.3, 0, .8, .15) — exits   */
    QE_SMOOTH,                      /* CSS "ease": (.25, .1, .25, 1)          */
    QE_COUNT
} TQEASING;

/* t in 0..QONE → eased progress in Q12 (may overshoot for Back/Elastic). */
int32_t QEase(uint32_t Type, int32_t t);

#endif /* _QTYPES_H_ */
