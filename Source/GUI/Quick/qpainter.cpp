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
 * QPainter — see qpainter.h for the feature list and conventions.
 *
 * Implementation notes
 *   - All AA shapes are evaluated as signed distance fields in Q6 (1/64 px)
 *     at pixel centres: coverage = clamp(0.5 px - distance, 0, 1).
 *   - Box edges are always on whole pixels, so straight edges are exact and
 *     only corner squares need per-pixel work; interiors are plain spans.
 *   - Blending: RGB565 expanded to 0x07E0F81F lanes, 32 alpha levels, one
 *     multiply per pixel. Coverage (0..32) × colour alpha (0..32) >> 5.
 *---------------------------------------------------------------------------*/
#pragma GCC optimize ("O2", "no-strict-aliasing")

#include "systemconfig.h"
#include "qpainter.h"

namespace
{
    const uint32_t LANES = 0x07E0F81Fu;

    inline uint32_t Ex(uint32_t c565) { return (c565 | (c565 << 16)) & LANES; }
    inline uint16_t Pk(uint32_t x)    { return static_cast<uint16_t>(x | (x >> 16)); }

    inline void BlendPx(uint16_t *p, uint32_t Cx, uint32_t A32)
    {
        uint32_t d = Ex(*p);
        d = ((((Cx - d) * A32) >> 5) + d) & LANES;
        *p = Pk(d);
    }

    inline int32_t Cov(int32_t d)                  /* SDF (Q6) → 0..32       */
    {
        const int32_t v = (32 - d) >> 1;
        return (v <= 0) ? 0 : ((v >= 32) ? 32 : v);
    }

    /* 4×4 Bayer ordered-dither thresholds 0..15. */
    const uint8_t Bayer[4][4] = { { 0,  8,  2, 10 }, { 12, 4, 14,  6 },
                                  { 3, 11,  1,  9 }, { 15, 7, 13,  5 } };

    inline int32_t Isqrt(int32_t v) { return static_cast<int32_t>(QSqrt(static_cast<uint32_t>(v))); }
}

/*============================================================================
 * State
 *============================================================================*/
QPainter::QPainter() : Fb(nullptr), FbW(0), FbH(0), Ox(0), Oy(0), ClipR(QMakeRect(0, 0, 0, 0)),
    Opacity(255)
{
}

void QPainter::Begin(uint16_t *Buffer, int16_t W, int16_t H, const QRect &Clip)
{
    Fb  = Buffer;
    FbW = W;
    FbH = H;
    Ox  = Oy = 0;
    Opacity = 255;
    ClipR = Clip.Intersected(QMakeRect(0, 0, W, H));
}

void QPainter::SetClip(const QRect &AbsClip)
{
    ClipR = AbsClip.Intersected(QMakeRect(0, 0, FbW, FbH));
}

void QPainter::ClipToLocal(const QRect &Local)
{
    ClipR = ClipR.Intersected(Local.Translated(Ox, Oy));
}

uint32_t QPainter::Expand(QColor c)
{
    return Ex(QTo565(c));
}

uint32_t QPainter::Alpha32(QColor c) const
{
    return (QAlpha(c) * Opacity * 32u + 32512u) / 65025u;
}

/*============================================================================
 * Span / pixel primitives (absolute coordinates, clipped here)
 *============================================================================*/
void QPainter::Span(int32_t y, int32_t x0, int32_t x1, uint32_t Cx, uint32_t A32)
{
    if ((A32 == 0) || (y < ClipR.y) || (y >= ClipR.Bottom())) return;
    if (x0 < ClipR.x)       x0 = ClipR.x;
    if (x1 > ClipR.Right()) x1 = ClipR.Right();
    if (x0 >= x1) return;

    uint16_t *p = Fb + y * FbW + x0;
    int32_t   n = x1 - x0;

    if (A32 >= 32)
    {
        const uint16_t v = Pk(Cx);
        while (n--) *p++ = v;
    }
    else while (n--) BlendPx(p++, Cx, A32);
}

void QPainter::Pix(int32_t x, int32_t y, uint32_t Cx, uint32_t A32)
{
    if ((A32 == 0) || !ClipR.Contains(x, y)) return;
    uint16_t *p = Fb + y * FbW + x;
    if (A32 >= 32) *p = Pk(Cx);
    else BlendPx(p, Cx, A32);
}

/*============================================================================
 * Rounded boxes
 *============================================================================*/
QPainter::TBox QPainter::MakeBox(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r) const
{
    TBox b;
    const int32_t m = ((w < h) ? w : h) / 2;
    if (r > m) r = m;
    if (r < 0) r = 0;
    b.x0 = (Ox + x) << 6;
    b.y0 = (Oy + y) << 6;
    b.x1 = (Ox + x + w) << 6;
    b.y1 = (Oy + y + h) << 6;
    b.r  = r << 6;
    return b;
}

int32_t QPainter::BoxSdf(int32_t px, int32_t py, const TBox &b)
{
    const int32_t cx = (b.x0 + b.x1) >> 1, hx = (b.x1 - b.x0) >> 1;
    const int32_t cy = (b.y0 + b.y1) >> 1, hy = (b.y1 - b.y0) >> 1;
    const int32_t qx = QAbs(px - cx) - (hx - b.r);
    const int32_t qy = QAbs(py - cy) - (hy - b.r);

    if ((qx > 0) && (qy > 0)) return Isqrt(qx * qx + qy * qy) - b.r;
    return ((qx > qy) ? qx : qy) - b.r;
}

uint32_t QPainter::BoxCov(int32_t px, int32_t py, const TBox &b)
{
    return static_cast<uint32_t>(Cov(BoxSdf(px, py, b)));
}

void QPainter::FillBox(const TBox &b, QColor c)
{
    const uint32_t A  = Alpha32(c);
    if ((A == 0) || (b.x1 <= b.x0) || (b.y1 <= b.y0)) return;
    const uint32_t Cx = Expand(c);
    const int32_t  xL = b.x0 >> 6, xR = b.x1 >> 6;
    const int32_t  rp = (b.r + 63) >> 6;
    int32_t ys = b.y0 >> 6, ye = b.y1 >> 6;
    int32_t m0 = xL + rp, m1 = xR - rp;

    if (m0 > m1) m0 = m1 = (xL + xR) >> 1;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();

    for (int32_t y = ys; y < ye; ++y)
    {
        const int32_t py = (y << 6) + 32;
        if ((py > b.y0 + b.r) && (py < b.y1 - b.r))
        {
            Span(y, xL, xR, Cx, A);
            continue;
        }
        int32_t x0 = (xL > ClipR.x) ? xL : ClipR.x;
        int32_t x1 = (m0 < ClipR.Right()) ? m0 : ClipR.Right();
        for (int32_t x = x0; x < x1; ++x)
            Pix(x, y, Cx, (BoxCov((x << 6) + 32, py, b) * A) >> 5);
        Span(y, m0, m1, Cx, A);
        x0 = (m1 > ClipR.x) ? m1 : ClipR.x;
        x1 = (xR < ClipR.Right()) ? xR : ClipR.Right();
        for (int32_t x = x0; x < x1; ++x)
            Pix(x, y, Cx, (BoxCov((x << 6) + 32, py, b) * A) >> 5);
    }
}

/*============================================================================
 * Public fills
 *============================================================================*/
void QPainter::FillRect(int32_t x, int32_t y, int32_t w, int32_t h, QColor c)
{
    const uint32_t A = Alpha32(c);
    if ((A == 0) || (w <= 0) || (h <= 0)) return;
    const uint32_t Cx = Expand(c);
    int32_t ys = Oy + y, ye = Oy + y + h;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();
    for (int32_t r = ys; r < ye; ++r) Span(r, Ox + x, Ox + x + w, Cx, A);
}

void QPainter::FillRound(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, QColor c)
{
    if (r <= 0) FillRect(x, y, w, h, c);
    else        FillBox(MakeBox(x, y, w, h, r), c);
}

void QPainter::Circle(int32_t cx, int32_t cy, int32_t r, QColor c)
{
    if (r > 0) FillBox(MakeBox(cx - r, cy - r, 2 * r, 2 * r, r), c);
}

/*----------------------------------------------------------------------------
 * Gradient: rows (or columns) interpolate in 8.8, then ordered dithering
 * quantises to 5/6/5 — no visible banding even on wide, subtle ramps.
 * The ramp spans the whole rect; translucent colours blend per row.
 *--------------------------------------------------------------------------*/
static void QGradientRun(uint16_t *p, int32_t x, int32_t y, int32_t n, int32_t R16, int32_t G16,
                         int32_t B16, int32_t dR, int32_t dG, int32_t dB, uint32_t A32,
                         const uint8_t *CovRow)
{
    const uint8_t *Th = Bayer[y & 3];
    for (int32_t i = 0; i < n; ++i, ++x)
    {
        const int32_t t  = Th[x & 3];
        int32_t r5 = (R16 + (t << 7)) >> 11; if (r5 > 31) r5 = 31;
        int32_t g6 = (G16 + (t << 6)) >> 10; if (g6 > 63) g6 = 63;
        int32_t b5 = (B16 + (t << 7)) >> 11; if (b5 > 31) b5 = 31;
        const uint32_t Px = static_cast<uint32_t>((b5 << 11) | (g6 << 5) | r5);
        const uint32_t A  = (CovRow != nullptr) ? ((CovRow[i] * A32) >> 5) : A32;
        if (A >= 32)     p[i] = static_cast<uint16_t>(Px);
        else if (A != 0) BlendPx(&p[i], Ex(Px), A);
        R16 += dR; G16 += dG; B16 += dB;
    }
}

void QPainter::FillGradient(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r,
                            QColor c0, QColor c1, boolean Horizontal)
{
    if ((w <= 0) || (h <= 0)) return;
    const TBox    b  = MakeBox(x, y, w, h, r);
    const int32_t xL = b.x0 >> 6, xR = b.x1 >> 6;
    const int32_t Len = Horizontal ? w : h;
    const int32_t Div = (Len > 1) ? (Len - 1) : 1;
    int32_t ys = b.y0 >> 6, ye = b.y1 >> 6;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();
    const int32_t cl = (xL > ClipR.x) ? xL : ClipR.x;
    const int32_t cr = (xR < ClipR.Right()) ? xR : ClipR.Right();
    if (cl >= cr) return;

    uint8_t CovBuf[256];
    const int32_t Rp = (b.r + 63) >> 6;

    for (int32_t row = ys; row < ye; ++row)
    {
        const int32_t py = (row << 6) + 32;
        /* Colour at the start of this run + per-pixel step (8.8 per channel). */
        int32_t t0 = Horizontal ? ((cl - xL) << 8) / Div : ((row - (b.y0 >> 6)) << 8) / Div;
        if (t0 > 256) t0 = 256;
        const int32_t R16 = (static_cast<int32_t>(QRed(c0))   << 8) + (static_cast<int32_t>(QRed(c1))   - static_cast<int32_t>(QRed(c0)))   * t0;
        const int32_t G16 = (static_cast<int32_t>(QGreen(c0)) << 8) + (static_cast<int32_t>(QGreen(c1)) - static_cast<int32_t>(QGreen(c0))) * t0;
        const int32_t B16 = (static_cast<int32_t>(QBlue(c0))  << 8) + (static_cast<int32_t>(QBlue(c1))  - static_cast<int32_t>(QBlue(c0)))  * t0;
        int32_t dR = 0, dG = 0, dB = 0;
        if (Horizontal)
        {
            dR = ((static_cast<int32_t>(QRed(c1))   - static_cast<int32_t>(QRed(c0)))   << 8) / Div;
            dG = ((static_cast<int32_t>(QGreen(c1)) - static_cast<int32_t>(QGreen(c0))) << 8) / Div;
            dB = ((static_cast<int32_t>(QBlue(c1))  - static_cast<int32_t>(QBlue(c0)))  << 8) / Div;
        }
        const int32_t tA = Horizontal ? 128 : t0;
        const uint32_t Al = static_cast<uint32_t>((static_cast<int32_t>(QAlpha(c0)) * (256 - tA) +
                                                   static_cast<int32_t>(QAlpha(c1)) * tA) >> 8);
        const uint32_t A32 = (Al * Opacity * 32u + 32512u) / 65025u;
        if (A32 == 0) continue;

        const boolean Corner = !((py > b.y0 + b.r) && (py < b.y1 - b.r));
        const uint8_t *CovRow = nullptr;
        if (Corner && (cr - cl <= 256))
        {
            for (int32_t px = cl; px < cr; ++px)
            {
                const boolean Edge = (px < xL + Rp) || (px >= xR - Rp);
                CovBuf[px - cl] = static_cast<uint8_t>(Edge ? BoxCov((px << 6) + 32, py, b) : 32u);
            }
            CovRow = CovBuf;
        }
        QGradientRun(Fb + row * FbW + cl, cl, row, cr - cl, R16, G16, B16, dR, dG, dB, A32, CovRow);
    }
}

void QPainter::Gloss(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t Strength)
{
    /* The highlight follows the rect's top corners but fades out by the
     * middle: clip to the top half and ramp over that half only. */
    const QRect Saved = ClipR;
    ClipToLocal(QMakeRect(x, y, w, h / 2));
    const int32_t Hh = h / 2;
    const TBox b = MakeBox(x, y, w, h, r);
    const uint32_t Cx = Expand(Q_WHITE);
    int32_t ys = b.y0 >> 6, ye = ys + Hh;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();
    for (int32_t row = ys; row < ye; ++row)
    {
        const int32_t k  = row - (b.y0 >> 6);
        const uint32_t a = (Strength * static_cast<uint32_t>(Hh - k)) / static_cast<uint32_t>((Hh > 0) ? Hh : 1);
        const uint32_t A = Alpha32(QWithAlpha(Q_WHITE, a));
        if (A == 0) continue;
        const int32_t py = (row << 6) + 32;
        const int32_t xL = b.x0 >> 6, xR = b.x1 >> 6;
        for (int32_t px = xL; px < xR; ++px)
        {
            const boolean Edge = (py < b.y0 + b.r) && ((px < xL + (b.r >> 6) + 1) || (px >= xR - (b.r >> 6) - 1));
            Pix(px, row, Cx, Edge ? ((BoxCov((px << 6) + 32, py, b) * A) >> 5) : A);
        }
    }
    ClipR = Saved;
}

void QPainter::Stroke(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t Width, QColor c)
{
    if ((Width <= 0) || (w <= 0) || (h <= 0)) return;
    if ((2 * Width >= w) || (2 * Width >= h))
    {
        FillRound(x, y, w, h, r, c);
        return;
    }
    const uint32_t A = Alpha32(c);
    if (A == 0) return;
    const uint32_t Cx = Expand(c);
    const TBox o = MakeBox(x, y, w, h, r);
    const TBox i = MakeBox(x + Width, y + Width, w - 2 * Width, h - 2 * Width,
                           (r - Width > 0) ? (r - Width) : 0);
    const int32_t oL = o.x0 >> 6, oR = o.x1 >> 6, iL = i.x0 >> 6, iR = i.x1 >> 6;
    const int32_t irp = (i.r + 63) >> 6, orp = (o.r + 63) >> 6;
    int32_t ys = o.y0 >> 6, ye = o.y1 >> 6;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();

    for (int32_t row = ys; row < ye; ++row)
    {
        const int32_t py = (row << 6) + 32;
        const boolean InnerV = (py > i.y0) && (py < i.y1);
        const boolean OCorner = !((py > o.y0 + o.r) && (py < o.y1 - o.r));
        const boolean ICorner = InnerV && !((py > i.y0 + i.r) && (py < i.y1 - i.r));

        if (!InnerV)
        {
            /* Top/bottom band: like a fill row of the outer box. */
            int32_t m0 = oL + orp, m1 = oR - orp;
            if (m0 > m1) m0 = m1 = (oL + oR) >> 1;
            if (!OCorner) { Span(row, oL, oR, Cx, A); continue; }
            for (int32_t px = oL; px < m0; ++px) Pix(px, row, Cx, (BoxCov((px << 6) + 32, py, o) * A) >> 5);
            Span(row, m0, m1, Cx, A);
            for (int32_t px = m1; px < oR; ++px) Pix(px, row, Cx, (BoxCov((px << 6) + 32, py, o) * A) >> 5);
        }
        else if (!OCorner && !ICorner)
        {
            Span(row, oL, iL, Cx, A);
            Span(row, iR, oR, Cx, A);
        }
        else
        {
            int32_t s0 = iL + irp, s1 = iR - irp;          /* safe hole span */
            if (s0 > s1) s0 = s1 = (iL + iR) >> 1;
            for (int32_t px = oL; px < oR; ++px)
            {
                if ((px >= s0) && (px < s1)) { px = s1 - 1; continue; }
                const int32_t cx = (px << 6) + 32;
                const int32_t v  = static_cast<int32_t>(BoxCov(cx, py, o)) -
                                   static_cast<int32_t>(BoxCov(cx, py, i));
                if (v > 0) Pix(px, row, Cx, (static_cast<uint32_t>(v) * A) >> 5);
            }
        }
    }
}

void QPainter::Ring(int32_t cx, int32_t cy, int32_t r, int32_t Width, QColor c)
{
    if (r > 0) Stroke(cx - r, cy - r, 2 * r, 2 * r, r, Width, c);
}

void QPainter::Shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r,
                      int32_t Blur, int32_t Dy, QColor c)
{
    if ((Blur <= 0) || (w <= 0) || (h <= 0)) return;
    const uint32_t A = Alpha32(c);
    if (A == 0) return;
    const uint32_t Cx = Expand(c);
    const TBox    b  = MakeBox(x, y + Dy, w, h, r);
    const int32_t B6 = Blur << 6;
    const int32_t Inv = (1 << 24) / (B6 + (B6 >> 1));
    int32_t ys = (b.y0 - B6) >> 6, ye = (b.y1 + B6) >> 6;
    const int32_t xs = (b.x0 - B6) >> 6, xe = (b.x1 + B6) >> 6;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();
    const int32_t cl = (xs > ClipR.x) ? xs : ClipR.x;
    const int32_t cr = (xe < ClipR.Right()) ? xe : ClipR.Right();

    /* Interior deeper than the blur radius is covered by the shape itself:
     * skip it (the shape is drawn on top). */
    const int32_t Deep = B6 + 64;
    for (int32_t row = ys; row < ye; ++row)
    {
        const int32_t py = (row << 6) + 32;
        const boolean Mid = (py > b.y0 + b.r + Deep) && (py < b.y1 - b.r - Deep);
        const int32_t sk0 = (b.x0 + Deep) >> 6, sk1 = (b.x1 - Deep) >> 6;
        for (int32_t px = cl; px < cr; ++px)
        {
            if (Mid && (px >= sk0) && (px < sk1)) { px = sk1 - 1; continue; }
            const int32_t d = BoxSdf((px << 6) + 32, py, b) + (B6 >> 1);
            if (d >= B6 + (B6 >> 1)) continue;
            uint32_t a;
            if (d <= 0) a = A;
            else
            {
                const int32_t s = 256 - ((d * Inv) >> 16);       /* 256 → 0 */
                a = (A * static_cast<uint32_t>(s * s)) >> 16;
            }
            if (a) Pix(px, row, Cx, a);
        }
    }
}

/*============================================================================
 * Arcs, ripples, lines, triangles
 *============================================================================*/
void QPainter::Arc(int32_t cx, int32_t cy, int32_t r, int32_t Width,
                   int32_t StartDeg, int32_t SpanDeg, QColor c)
{
    ArcBin(cx, cy, r, Width, QDEG(StartDeg), QDEG(SpanDeg), c);
}

void QPainter::ArcBin(int32_t cx, int32_t cy, int32_t r, int32_t Width,
                      int32_t Start, int32_t Span, QColor c)
{
    ArcCore((Ox + cx) << 6, (Oy + cy) << 6, r << 6, Width << 6, Start, Span, c);
}

void QPainter::ArcCore(int32_t cx6, int32_t cy6, int32_t r6, int32_t w6,
                       int32_t Start, int32_t Span, QColor c)
{
    const uint32_t A = Alpha32(c);
    if ((A == 0) || (Span == 0) || (w6 <= 0)) return;
    if (Span < 0) { Start += Span; Span = -Span; }
    if (Span >= QANG_TURN)
    {
        const int32_t ro = (r6 + (w6 >> 1)) >> 6;
        Ring((cx6 >> 6) - Ox, (cy6 >> 6) - Oy, ro, w6 >> 6, c);
        return;
    }
    Start &= (QANG_TURN - 1);

    const uint32_t Cx = Expand(c);
    const int32_t  rO = r6 + (w6 >> 1);
    const int32_t  rI = r6 - (w6 >> 1);
    int32_t ys = (cy6 - rO - 64) >> 6, ye = ((cy6 + rO + 64) >> 6) + 1;
    if (ys < ClipR.y) ys = ClipR.y;
    if (ye > ClipR.Bottom()) ye = ClipR.Bottom();

    for (int32_t row = ys; row < ye; ++row)
    {
        const int32_t dy  = (row << 6) + 32 - cy6;
        const int32_t ext = (rO + 32) * (rO + 32) - dy * dy;
        if (ext <= 0) continue;
        const int32_t ox  = Isqrt(ext);
        int32_t xs = (cx6 - ox) >> 6, xe = ((cx6 + ox) >> 6) + 1;
        int32_t hole0 = 0, hole1 = 0;
        if ((rI > 32) && (QAbs(dy) < rI - 32))
        {
            const int32_t ix = Isqrt((rI - 32) * (rI - 32) - dy * dy);
            hole0 = ((cx6 - ix) >> 6) + 1;
            hole1 = (cx6 + ix) >> 6;
        }
        if (xs < ClipR.x) xs = ClipR.x;
        if (xe > ClipR.Right()) xe = ClipR.Right();
        for (int32_t px = xs; px < xe; ++px)
        {
            if ((hole1 > hole0) && (px >= hole0) && (px < hole1)) { px = hole1 - 1; continue; }
            const int32_t dx = (px << 6) + 32 - cx6;
            const int32_t d  = Isqrt(dx * dx + dy * dy);
            const int32_t v  = Cov(d - rO) - Cov(d - rI);
            if (v <= 0) continue;
            const int32_t Rel = (QAngleOf(dx, dy) - Start) & (QANG_TURN - 1);
            if (Rel > Span) continue;
            Pix(px, row, Cx, (static_cast<uint32_t>(v) * A) >> 5);
        }
    }

    /* Round caps hide the hard angular cut at both ends. */
    const int32_t cr6 = w6 >> 1;
    for (int32_t k = 0; k < 2; ++k)
    {
        const int32_t Ang = Start + (k ? Span : 0);
        const int32_t ex  = cx6 + ((r6 * QSin(Ang)) >> 14);
        const int32_t ey  = cy6 - ((r6 * QCos(Ang)) >> 14);
        int32_t y0 = (ey - cr6 - 64) >> 6, y1 = ((ey + cr6 + 64) >> 6) + 1;
        int32_t x0 = (ex - cr6 - 64) >> 6, x1 = ((ex + cr6 + 64) >> 6) + 1;
        if (y0 < ClipR.y) y0 = ClipR.y;
        if (y1 > ClipR.Bottom()) y1 = ClipR.Bottom();
        if (x0 < ClipR.x) x0 = ClipR.x;
        if (x1 > ClipR.Right()) x1 = ClipR.Right();
        for (int32_t row = y0; row < y1; ++row)
            for (int32_t px = x0; px < x1; ++px)
            {
                const int32_t dx = (px << 6) + 32 - ex, dy = (row << 6) + 32 - ey;
                const int32_t v  = Cov(Isqrt(dx * dx + dy * dy) - cr6);
                if (v > 0) Pix(px, row, Cx, (static_cast<uint32_t>(v) * A) >> 5);
            }
    }
}

void QPainter::Ripple(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r,
                      int32_t cx, int32_t cy, int32_t rr, QColor c)
{
    const uint32_t A = Alpha32(c);
    if ((A == 0) || (rr <= 0)) return;
    const uint32_t Cx = Expand(c);
    const TBox b = MakeBox(x, y, w, h, r);
    const int32_t ex = (Ox + cx) << 6, ey = (Oy + cy) << 6, r6 = rr << 6;
    QRect Area = QMakeRect(Ox + cx - rr - 1, Oy + cy - rr - 1, 2 * rr + 2, 2 * rr + 2)
                 .Intersected(QMakeRect(Ox + x, Oy + y, w, h)).Intersected(ClipR);
    for (int32_t row = Area.y; row < Area.Bottom(); ++row)
        for (int32_t px = Area.x; px < Area.Right(); ++px)
        {
            const int32_t qx = (px << 6) + 32, qy = (row << 6) + 32;
            const int32_t dx = qx - ex, dy = qy - ey;
            int32_t v = Cov(Isqrt(dx * dx + dy * dy) - r6);
            if (v <= 0) continue;
            const int32_t vb = static_cast<int32_t>(BoxCov(qx, qy, b));
            if (vb < v) v = vb;
            if (v > 0) Pix(px, row, Cx, (static_cast<uint32_t>(v) * A) >> 5);
        }
}

void QPainter::Line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t Width, QColor c)
{
    LineQ6((x0 << 6) + 32, (y0 << 6) + 32, (x1 << 6) + 32, (y1 << 6) + 32, Width << 6, c);
}

void QPainter::LineQ6(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t Width6, QColor c)
{
    const uint32_t A = Alpha32(c);
    if ((A == 0) || (Width6 <= 0)) return;
    const uint32_t Cx = Expand(c);
    const int32_t  ax = x0 + (Ox << 6), ay = y0 + (Oy << 6);
    const int32_t  dx = x1 - x0, dy = y1 - y0;
    const int32_t  hw = Width6 >> 1;
    const int64_t  Len2 = static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dy) * dy;
    const int32_t  Len  = Isqrt(static_cast<int32_t>(Len2));
    const int64_t  Inv  = (Len > 0) ? ((static_cast<int64_t>(1) << 30) / Len) : 0;

    const int32_t mnx = ((dx < 0) ? ax + dx : ax) - hw - 64, mxx = ((dx < 0) ? ax : ax + dx) + hw + 64;
    const int32_t mny = ((dy < 0) ? ay + dy : ay) - hw - 64, mxy = ((dy < 0) ? ay : ay + dy) + hw + 64;
    QRect Area = QMakeRect(mnx >> 6, mny >> 6, ((mxx >> 6) - (mnx >> 6)) + 1, ((mxy >> 6) - (mny >> 6)) + 1)
                 .Intersected(ClipR);

    for (int32_t row = Area.y; row < Area.Bottom(); ++row)
        for (int32_t px = Area.x; px < Area.Right(); ++px)
        {
            const int32_t qx = (px << 6) + 32 - ax, qy = (row << 6) + 32 - ay;
            const int64_t Dot = static_cast<int64_t>(qx) * dx + static_cast<int64_t>(qy) * dy;
            int32_t d;
            if ((Len == 0) || (Dot <= 0)) d = Isqrt(qx * qx + qy * qy);
            else if (Dot >= Len2)
            {
                const int32_t ex = qx - dx, ey = qy - dy;
                d = Isqrt(ex * ex + ey * ey);
            }
            else
            {
                int64_t Cr = static_cast<int64_t>(qx) * dy - static_cast<int64_t>(qy) * dx;
                if (Cr < 0) Cr = -Cr;
                d = static_cast<int32_t>((Cr * Inv) >> 30);
            }
            const int32_t v = Cov(d - hw);
            if (v > 0) Pix(px, row, Cx, (static_cast<uint32_t>(v) * A) >> 5);
        }
}

void QPainter::Triangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, QColor c)
{
    TriangleQ6(x0 << 6, y0 << 6, x1 << 6, y1 << 6, x2 << 6, y2 << 6, c);
}

void QPainter::TriangleQ6(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, QColor c)
{
    const uint32_t A = Alpha32(c);
    if (A == 0) return;
    const uint32_t Cx = Expand(c);
    int32_t vx[3] = { x0 + (Ox << 6), x1 + (Ox << 6), x2 + (Ox << 6) };
    int32_t vy[3] = { y0 + (Oy << 6), y1 + (Oy << 6), y2 + (Oy << 6) };

    /* Orient so that the interior is on the positive side of every edge. */
    const int64_t Area2 = static_cast<int64_t>(vx[1] - vx[0]) * (vy[2] - vy[0]) -
                          static_cast<int64_t>(vy[1] - vy[0]) * (vx[2] - vx[0]);
    if (Area2 == 0) return;
    if (Area2 < 0)
    {
        int32_t t = vx[1]; vx[1] = vx[2]; vx[2] = t;
        t = vy[1]; vy[1] = vy[2]; vy[2] = t;
    }
    int32_t ex[3], ey[3];
    int64_t inv[3];
    for (int32_t i = 0; i < 3; ++i)
    {
        const int32_t j = (i + 1) % 3;
        ex[i] = vx[j] - vx[i];
        ey[i] = vy[j] - vy[i];
        const int32_t L = Isqrt(ex[i] * ex[i] + ey[i] * ey[i]);
        inv[i] = (L > 0) ? ((static_cast<int64_t>(1) << 30) / L) : 0;
    }
    int32_t mnx = vx[0], mxx = vx[0], mny = vy[0], mxy = vy[0];
    for (int32_t i = 1; i < 3; ++i)
    {
        if (vx[i] < mnx) mnx = vx[i];
        if (vx[i] > mxx) mxx = vx[i];
        if (vy[i] < mny) mny = vy[i];
        if (vy[i] > mxy) mxy = vy[i];
    }
    QRect Area = QMakeRect((mnx >> 6) - 1, (mny >> 6) - 1, (mxx >> 6) - (mnx >> 6) + 3,
                           (mxy >> 6) - (mny >> 6) + 3).Intersected(ClipR);
    for (int32_t row = Area.y; row < Area.Bottom(); ++row)
        for (int32_t px = Area.x; px < Area.Right(); ++px)
        {
            const int32_t qx = (px << 6) + 32, qy = (row << 6) + 32;
            int32_t Min = 0x7FFFFFFF;
            for (int32_t i = 0; i < 3; ++i)
            {
                const int64_t e = static_cast<int64_t>(ex[i]) * (qy - vy[i]) -
                                  static_cast<int64_t>(ey[i]) * (qx - vx[i]);
                const int32_t d = static_cast<int32_t>((e * inv[i]) >> 30);
                if (d < Min) Min = d;
            }
            const int32_t v = Cov(-Min);
            if (v > 0) Pix(px, row, Cx, (static_cast<uint32_t>(v) * A) >> 5);
        }
}

/*============================================================================
 * Text — BFC fonts (BitFontCreator): proportional or monospaced,
 * 1 bpp or anti-aliased 2/4/8 bpp, packed or row-aligned, MSB first.
 *============================================================================*/
boolean QGlyphLookup(const BFC_FONT *Font, uint32_t Ch, const uint8_t **Data, uint32_t *Width)
{
    if (Font == nullptr) return false;
    const uint32_t Mono = FONTTYPE_MONO | FONTTYPE_MONO_AA2 | FONTTYPE_MONO_AA4 | FONTTYPE_MONO_AA8;

    if (Font->FontType & Mono)
    {
        const BFC_FONT_MONO *m = Font->p.pMono;
        if ((m == nullptr) || (Ch < m->FirstChar) || (Ch > m->LastChar)) return false;
        *Data  = m->p.pData8 + (Ch - m->FirstChar) * m->DataSize;
        *Width = m->FontWidth;
        return true;
    }
    const BFC_FONT_PROP *p = Font->p.pProp;
    while (p != nullptr)
    {
        if (Ch < p->FirstChar) break;
        if (Ch <= p->LastChar)
        {
            const BFC_CHARINFO *ci = p->pFirstCharInfo + (Ch - p->FirstChar);
            *Data  = ci->p.pData8;
            *Width = ci->Width;
            return true;
        }
        p = p->pNextProp;
    }
    return false;
}

static uint32_t QFontBpp(const BFC_FONT *Font)
{
    const uint32_t t = Font->FontType;
    if (t & (FONTTYPE_MONO_AA2 | FONTTYPE_PROP_AA2)) return 2;
    if (t & (FONTTYPE_MONO_AA4 | FONTTYPE_PROP_AA4)) return 4;
    if (t & (FONTTYPE_MONO_AA8 | FONTTYPE_PROP_AA8)) return 8;
    return 1;
}

int32_t QPainter::TextWidth(const BFC_FONT *Font, const char *Str)
{
    if ((Font == nullptr) || (Str == nullptr)) return 0;
    int32_t W = 0;
    for (; *Str; ++Str)
    {
        const uint8_t *d;
        uint32_t w;
        if (QGlyphLookup(Font, static_cast<uint8_t>(*Str), &d, &w)) W += static_cast<int32_t>(w);
    }
    return W;
}

int32_t QPainter::TextHeight(const BFC_FONT *Font)
{
    return (Font != nullptr) ? Font->FontHeight : 0;
}

void QPainter::Glyph(int32_t x, int32_t y, const BFC_FONT *Font, uint32_t Ch, uint32_t Cx, uint32_t A32)
{
    const uint8_t *Data;
    uint32_t W;
    if (!QGlyphLookup(Font, Ch, &Data, &W) || (Data == nullptr)) return;

    const uint32_t Bpp    = QFontBpp(Font);
    const uint32_t MaxV   = (1u << Bpp) - 1u;
    const uint32_t RowBits = W * Bpp;
    const uint32_t Stride = (Font->FontType & DATA_PACKED) ? RowBits : ((RowBits + 7u) & ~7u);
    const int32_t  H      = Font->FontHeight;

    int32_t r0 = 0, r1 = H, c0 = 0, c1 = static_cast<int32_t>(W);
    if (y + r0 < ClipR.y)        r0 = ClipR.y - y;
    if (y + r1 > ClipR.Bottom()) r1 = ClipR.Bottom() - y;
    if (x + c0 < ClipR.x)        c0 = ClipR.x - x;
    if (x + c1 > ClipR.Right())  c1 = ClipR.Right() - x;
    if ((r0 >= r1) || (c0 >= c1)) return;

    for (int32_t row = r0; row < r1; ++row)
    {
        uint16_t *p   = Fb + (y + row) * FbW + x + c0;
        uint32_t  Bit = static_cast<uint32_t>(row) * Stride + static_cast<uint32_t>(c0) * Bpp;
        for (int32_t col = c0; col < c1; ++col, ++p, Bit += Bpp)
        {
            const uint32_t v = (static_cast<uint32_t>(Data[Bit >> 3]) >> (8u - Bpp - (Bit & 7u))) & MaxV;
            if (v == 0) continue;
            const uint32_t a = (Bpp == 1) ? A32 : (A32 * v + (MaxV >> 1)) / MaxV;
            if (a >= 32) *p = Pk(Cx);
            else if (a)  BlendPx(p, Cx, a);
        }
    }
}

void QPainter::Text(int32_t x, int32_t y, const char *Str, const BFC_FONT *Font, QColor c)
{
    const uint32_t A = Alpha32(c);
    if ((A == 0) || (Str == nullptr) || (Font == nullptr)) return;
    const uint32_t Cx = Expand(c);
    int32_t ax = Ox + x;
    const int32_t ay = Oy + y;
    for (; *Str; ++Str)
    {
        const uint8_t *d;
        uint32_t w;
        if (!QGlyphLookup(Font, static_cast<uint8_t>(*Str), &d, &w)) continue;
        if (ax >= ClipR.Right()) break;
        if (ax + static_cast<int32_t>(w) > ClipR.x) Glyph(ax, ay, Font, static_cast<uint8_t>(*Str), Cx, A);
        ax += static_cast<int32_t>(w);
    }
}

void QPainter::TextIn(int32_t x, int32_t y, int32_t w, int32_t h, const char *Str,
                      const BFC_FONT *Font, QColor c, uint32_t Align, boolean Elide)
{
    if ((Str == nullptr) || (Font == nullptr)) return;
    int32_t Tw = TextWidth(Font, Str);
    const int32_t Th = Font->FontHeight;
    int32_t Keep = -1;                                     /* chars kept when eliding */

    if (Elide && (Tw > w))
    {
        const int32_t Dots = TextWidth(Font, "...");
        int32_t Acc = 0, n = 0;
        for (const char *s = Str; *s; ++s, ++n)
        {
            const uint8_t *d;
            uint32_t gw;
            if (!QGlyphLookup(Font, static_cast<uint8_t>(*s), &d, &gw)) continue;
            if (Acc + static_cast<int32_t>(gw) + Dots > w) break;
            Acc += static_cast<int32_t>(gw);
        }
        Keep = n;
        Tw   = Acc + Dots;
    }
    int32_t tx = x, ty = y;
    if      ((Align & 0x0F) == QA_HCENTER) tx = x + (w - Tw) / 2;
    else if ((Align & 0x0F) == QA_RIGHT)   tx = x + w - Tw;
    if      ((Align & 0xF0) == QA_VCENTER) ty = y + (h - Th) / 2;
    else if ((Align & 0xF0) == QA_BOTTOM)  ty = y + h - Th;

    if (Keep < 0)
    {
        Text(tx, ty, Str, Font, c);
        return;
    }
    char Buf[64];
    int32_t n = (Keep < static_cast<int32_t>(sizeof(Buf)) - 4) ? Keep : static_cast<int32_t>(sizeof(Buf)) - 4;
    for (int32_t i = 0; i < n; ++i) Buf[i] = Str[i];
    Buf[n] = '.'; Buf[n + 1] = '.'; Buf[n + 2] = '.'; Buf[n + 3] = 0;
    Text(tx, ty, Buf, Font, c);
}

/*============================================================================
 * Images and whole-buffer helpers
 *============================================================================*/
void QPainter::Image(int32_t x, int32_t y, int32_t w, int32_t h, const uint16_t *Px,
                     int32_t Stride, const uint8_t *Alpha)
{
    if ((Px == nullptr) || (w <= 0) || (h <= 0)) return;
    const QRect Area = QMakeRect(Ox + x, Oy + y, w, h).Intersected(ClipR);
    const uint32_t Op32 = (Opacity * 32u + 127u) / 255u;
    for (int32_t row = Area.y; row < Area.Bottom(); ++row)
    {
        const int32_t sy = row - (Oy + y);
        const uint16_t *s = Px + sy * Stride + (Area.x - (Ox + x));
        const uint8_t  *m = (Alpha != nullptr) ? (Alpha + sy * Stride + (Area.x - (Ox + x))) : nullptr;
        uint16_t *d = Fb + row * FbW + Area.x;
        for (int32_t i = 0; i < Area.w; ++i)
        {
            const uint32_t a = (m != nullptr) ? ((m[i] * Op32 + 127u) / 255u) : Op32;
            if (a >= 32) d[i] = s[i];
            else if (a)  BlendPx(&d[i], Ex(s[i]), a);
        }
    }
}

void QPainter::Blend565(uint16_t *Dst, const uint16_t *Src, uint32_t Count, uint32_t Alpha255)
{
    const uint32_t a = (Alpha255 * 32u + 127u) / 255u;
    if (a == 0) return;
    if (a >= 32)
    {
        while (Count--) *Dst++ = *Src++;
        return;
    }
    while (Count--)
    {
        BlendPx(Dst++, Ex(*Src++), a);
    }
}
