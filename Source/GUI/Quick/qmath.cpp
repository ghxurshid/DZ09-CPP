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
 * Quick — fixed-point maths, colour/rect helpers and easing curves.
 * See qtypes.h for the numeric conventions.
 *---------------------------------------------------------------------------*/
#pragma GCC optimize ("O2", "no-strict-aliasing")

#include "systemconfig.h"
#include "qtypes.h"

/*============================================================================
 * Colour / rect helpers
 *============================================================================*/
QColor QMix(QColor a, QColor b, uint32_t T)
{
    if (T >= 255u) return b;
    const uint32_t U = 255u - T;
    const uint32_t r  = (QRed(a)   * U + QRed(b)   * T + 127u) / 255u;
    const uint32_t g  = (QGreen(a) * U + QGreen(b) * T + 127u) / 255u;
    const uint32_t bl = (QBlue(a)  * U + QBlue(b)  * T + 127u) / 255u;
    const uint32_t al = (QAlpha(a) * U + QAlpha(b) * T + 127u) / 255u;
    return QRgba(r, g, bl, al);
}

QRect QRect::Intersected(const QRect &o) const
{
    const int32_t l = (x > o.x) ? x : o.x;
    const int32_t t = (y > o.y) ? y : o.y;
    const int32_t r = (Right()  < o.Right())  ? Right()  : o.Right();
    const int32_t b = (Bottom() < o.Bottom()) ? Bottom() : o.Bottom();
    if ((r <= l) || (b <= t)) return QMakeRect(l, t, 0, 0);
    return QMakeRect(l, t, r - l, b - t);
}

QRect QRect::United(const QRect &o) const
{
    if (Empty())   return o;
    if (o.Empty()) return *this;
    const int32_t l = (x < o.x) ? x : o.x;
    const int32_t t = (y < o.y) ? y : o.y;
    const int32_t r = (Right()  > o.Right())  ? Right()  : o.Right();
    const int32_t b = (Bottom() > o.Bottom()) ? Bottom() : o.Bottom();
    return QMakeRect(l, t, r - l, b - t);
}

QRect QRect::Adjusted(int32_t Grow) const
{
    return QMakeRect(x - Grow, y - Grow, w + 2 * Grow, h + 2 * Grow);
}

QRect QRect::Translated(int32_t dx, int32_t dy) const
{
    return QMakeRect(x + dx, y + dy, w, h);
}

TRECT QRect::ToTRect() const
{
    TRECT r;
    r.l = x;
    r.t = y;
    r.r = static_cast<int16_t>(x + w - 1);
    r.b = static_cast<int16_t>(y + h - 1);
    return r;
}

QRect QRect::FromTRect(const TRECT &r)
{
    return QMakeRect(r.l, r.t, r.r - r.l + 1, r.b - r.t + 1);
}

/*============================================================================
 * Integer maths
 *============================================================================*/
int32_t QItoa(int32_t v, char *Out)
{
    char     Tmp[12];
    int32_t  n = 0, Len = 0;
    uint32_t u = (v < 0) ? static_cast<uint32_t>(-(v + 1)) + 1u : static_cast<uint32_t>(v);

    do
    {
        Tmp[n++] = static_cast<char>('0' + (u % 10u));
        u /= 10u;
    }
    while (u != 0u);
    if (v < 0) Out[Len++] = '-';
    while (n > 0) Out[Len++] = Tmp[--n];
    Out[Len] = 0;
    return Len;
}

uint32_t QSqrt(uint32_t v)
{
    uint32_t Res = 0;
    uint32_t Bit = 1u << 30;

    while (Bit > v) Bit >>= 2;
    while (Bit != 0)
    {
        if (v >= Res + Bit)
        {
            v  -= Res + Bit;
            Res = (Res >> 1) + Bit;
        }
        else Res >>= 1;
        Bit >>= 2;
    }
    return Res;
}

/* sin over one quadrant, 256 steps, Q14. */
static const int16_t SinQ[257] =
{
        0,   101,   201,   302,   402,   503,   603,   704,   804,   904,  1005,  1105,
     1205,  1306,  1406,  1506,  1606,  1706,  1806,  1906,  2006,  2105,  2205,  2305,
     2404,  2503,  2603,  2702,  2801,  2900,  2999,  3098,  3196,  3295,  3393,  3492,
     3590,  3688,  3786,  3883,  3981,  4078,  4176,  4273,  4370,  4467,  4563,  4660,
     4756,  4852,  4948,  5044,  5139,  5235,  5330,  5425,  5520,  5614,  5708,  5803,
     5897,  5990,  6084,  6177,  6270,  6363,  6455,  6547,  6639,  6731,  6823,  6914,
     7005,  7096,  7186,  7276,  7366,  7456,  7545,  7635,  7723,  7812,  7900,  7988,
     8076,  8163,  8250,  8337,  8423,  8509,  8595,  8680,  8765,  8850,  8935,  9019,
     9102,  9186,  9269,  9352,  9434,  9516,  9598,  9679,  9760,  9841,  9921, 10001,
    10080, 10159, 10238, 10316, 10394, 10471, 10549, 10625, 10702, 10778, 10853, 10928,
    11003, 11077, 11151, 11224, 11297, 11370, 11442, 11514, 11585, 11656, 11727, 11797,
    11866, 11935, 12004, 12072, 12140, 12207, 12274, 12340, 12406, 12472, 12537, 12601,
    12665, 12729, 12792, 12854, 12916, 12978, 13039, 13100, 13160, 13219, 13279, 13337,
    13395, 13453, 13510, 13567, 13623, 13678, 13733, 13788, 13842, 13896, 13949, 14001,
    14053, 14104, 14155, 14206, 14256, 14305, 14354, 14402, 14449, 14497, 14543, 14589,
    14635, 14680, 14724, 14768, 14811, 14854, 14896, 14937, 14978, 15019, 15059, 15098,
    15137, 15175, 15213, 15250, 15286, 15322, 15357, 15392, 15426, 15460, 15493, 15525,
    15557, 15588, 15619, 15649, 15679, 15707, 15736, 15763, 15791, 15817, 15843, 15868,
    15893, 15917, 15941, 15964, 15986, 16008, 16029, 16049, 16069, 16088, 16107, 16125,
    16143, 16160, 16176, 16192, 16207, 16221, 16235, 16248, 16261, 16273, 16284, 16295,
    16305, 16315, 16324, 16332, 16340, 16347, 16353, 16359, 16364, 16369, 16373, 16376,
    16379, 16381, 16383, 16384, 16384
};

int32_t QSin(int32_t Ang)
{
    const uint32_t a   = static_cast<uint32_t>(Ang) & (QANG_TURN - 1);
    const uint32_t Idx = a & 0xFFu;

    switch (a >> 8)
    {
    case 0:  return  SinQ[Idx];
    case 1:  return  SinQ[256u - Idx];
    case 2:  return -SinQ[Idx];
    default: return -SinQ[256u - Idx];
    }
}

/* atan(i/128) for i = 0..128, in binary angle units (0..128 == 0..45°). */
static const uint8_t AtanQ[129] =
{
      0,   1,   3,   4,   5,   6,   8,   9,  10,  11,  13,  14,  15,  16,  18,  19,
     20,  22,  23,  24,  25,  27,  28,  29,  30,  31,  33,  34,  35,  36,  38,  39,
     40,  41,  42,  44,  45,  46,  47,  48,  49,  51,  52,  53,  54,  55,  56,  57,
     58,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  71,  72,  74,  75,
     76,  77,  78,  79,  80,  81,  82,  83,  84,  84,  85,  86,  87,  88,  89,  90,
     91,  92,  93,  94,  95,  96,  96,  97,  98,  99, 100, 101, 102, 102, 103, 104,
    105, 106, 106, 107, 108, 109, 110, 110, 111, 112, 113, 113, 114, 115, 116, 116,
    117, 118, 119, 119, 120, 121, 121, 122, 123, 123, 124, 125, 125, 126, 127, 127,
    128
};

int32_t QAngleOf(int32_t dx, int32_t dy)
{
    /* Maths convention first: phi = atan2(y_up, x), counter-clockwise from
     * east. Then convert to the clock convention: theta = 90° - phi. */
    const int32_t x  = dx;
    const int32_t y  = -dy;
    const int32_t ax = QAbs(x);
    const int32_t ay = QAbs(y);
    int32_t t;

    if ((ax | ay) == 0) return 0;
    if (ax >= ay) t = AtanQ[(ay * 128) / ax];
    else          t = (QANG_TURN / 4) - AtanQ[(ax * 128) / ay];

    int32_t Phi;
    if (x >= 0) Phi = (y >= 0) ? t : -t;
    else        Phi = (y >= 0) ? (QANG_TURN / 2) - t : t - (QANG_TURN / 2);

    return (QANG_TURN / 4 - Phi) & (QANG_TURN - 1);
}

/*============================================================================
 * Easing
 *============================================================================*/
namespace
{
    /* 2^(-i/16), Q16 */
    const uint32_t Exp2Neg[17] =
    {
        65536, 62757, 60097, 57549, 55109, 52773, 50535, 48393,
        46341, 44376, 42495, 40693, 38968, 37316, 35734, 34219, 32768
    };

    /* 2^(-x), x in Q12 (x >= 0) → Q12 */
    int32_t Pow2Neg(int32_t x)
    {
        if (x <= 0) return QONE;
        const int32_t n = x >> 12;
        if (n >= 24) return 0;
        const int32_t f   = x & 0xFFF;               /* fraction, Q12         */
        const int32_t i   = f >> 8;                  /* 16 steps of 1/16      */
        const int32_t fr  = f & 0xFF;                /* within the step, Q8   */
        const int32_t v16 = static_cast<int32_t>(Exp2Neg[i]) -
                            (((static_cast<int32_t>(Exp2Neg[i]) -
                               static_cast<int32_t>(Exp2Neg[i + 1])) * fr) >> 8);
        return (v16 >> 4) >> n;                      /* Q16 → Q12, then 2^-n  */
    }

    int32_t Mul12(int32_t a, int32_t b) { return (a * b) >> 12; }

    /* Ease-IN form of each family; Out/InOut/OutIn are derived from it. */
    int32_t EaseIn(uint32_t Family, int32_t t)
    {
        switch (Family)
        {
        case 0: return Mul12(t, t);                                     /* Quad  */
        case 1: return Mul12(Mul12(t, t), t);                           /* Cubic */
        case 2: { const int32_t s = Mul12(t, t); return Mul12(s, s); }  /* Quart */
        case 3: { const int32_t s = Mul12(t, t); return Mul12(Mul12(s, s), t); }
        case 4: return QONE - (QCos(t >> 4) >> 2);                     /* Sine  */
        case 5: return (t <= 0) ? 0 : Pow2Neg(10 * (QONE - t));         /* Expo  */
        case 6:                                                         /* Circ  */
        {
            const uint32_t r = static_cast<uint32_t>(QONE * QONE - t * t);
            return QONE - static_cast<int32_t>(QSqrt(r));
        }
        case 7:                                                         /* Elastic */
        {
            if (t <= 0)    return 0;
            if (t >= QONE) return QONE;
            /* -(2^(10(t-1)) * sin((t-1-s) * 2π / p)), p = 0.3, s = p/4 */
            const int32_t tm  = t - QONE;                    /* ≤ 0          */
            const int32_t Ang = ((tm - 307) * QANG_TURN) / 1229;
            return -((Pow2Neg(-10 * tm) * QSin(Ang)) >> 14);
        }
        case 8:                                                         /* Back  */
            /* t²((s+1)t - s), s = 1.70158 */
            return Mul12(Mul12(t, t), Mul12(11066, t) - 6970);
        default:                                                        /* Bounce */
        {
            /* In = 1 - OutBounce(1 - t) */
            int32_t u = QONE - t, v;
            if      (u < 1489) v = Mul12(30976, Mul12(u, u));
            else if (u < 2979) { u -= 2234; v = Mul12(30976, Mul12(u, u)) + 3072; }
            else if (u < 3724) { u -= 3351; v = Mul12(30976, Mul12(u, u)) + 3840; }
            else               { u -= 3910; v = Mul12(30976, Mul12(u, u)) + 4032; }
            return QONE - v;
        }
        }
    }

    /* Cubic Bézier timing function (x1,y1,x2,y2 in Q12), WebKit UnitBezier. */
    int32_t Bezier(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t t)
    {
        const int32_t cx = 3 * x1, bx = 3 * (x2 - x1) - cx, ax = QONE - cx - bx;
        const int32_t cy = 3 * y1, by = 3 * (y2 - y1) - cy, ay = QONE - cy - by;
        int32_t s = t;

        for (int32_t i = 0; i < 6; ++i)                       /* Newton       */
        {
            const int32_t xs = Mul12(Mul12(Mul12(ax, s) + bx, s) + cx, s) - t;
            if (QAbs(xs) < 2) break;
            const int32_t d  = Mul12(Mul12(3 * ax, s) + 2 * bx, s) + cx;
            if (QAbs(d) < 64) { s = -1; break; }
            s -= (xs << 12) / d;
        }
        if ((s < 0) || (s > QONE))                            /* bisection    */
        {
            int32_t lo = 0, hi = QONE;
            s = t;
            for (int32_t i = 0; i < 14; ++i)
            {
                const int32_t xs = Mul12(Mul12(Mul12(ax, s) + bx, s) + cx, s);
                if (xs < t) lo = s; else hi = s;
                s = (lo + hi) >> 1;
            }
        }
        return Mul12(Mul12(Mul12(ay, s) + by, s) + cy, s);
    }
}

int32_t QEase(uint32_t Type, int32_t t)
{
    if (t <= 0)    return 0;
    if (t >= QONE) return QONE;

    if (Type == QE_LINEAR) return t;

    if (Type < QE_FAST_OUT_SLOW_IN)
    {
        const uint32_t Family  = (Type - 1u) >> 2;
        const uint32_t Variant = (Type - 1u) & 3u;
        switch (Variant)
        {
        case 0:  return EaseIn(Family, t);
        case 1:  return QONE - EaseIn(Family, QONE - t);
        case 2:  return (t < QONE / 2) ? EaseIn(Family, 2 * t) / 2
                                       : QONE - EaseIn(Family, 2 * QONE - 2 * t) / 2;
        default: return (t < QONE / 2) ? (QONE - EaseIn(Family, QONE - 2 * t)) / 2
                                       : QONE / 2 + EaseIn(Family, 2 * t - QONE) / 2;
        }
    }

    switch (Type)
    {
    case QE_FAST_OUT_SLOW_IN:      return Bezier(1638,    0,  819, 4096, t);
    case QE_EMPHASIZED_DECELERATE: return Bezier( 205, 2867,  410, 4096, t);
    case QE_EMPHASIZED_ACCELERATE: return Bezier(1229,    0, 3277,  614, t);
    case QE_SMOOTH:                return Bezier(1024,  410, 1024, 4096, t);
    default:                       return t;
    }
}
