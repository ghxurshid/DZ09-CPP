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
 * QPainter — anti-aliased software rasteriser for RGB565 layer buffers.
 *
 * Everything a modern flat/"glassy" UI needs, sized for an ARM7/9 without
 * an FPU or GPU:
 *
 *   FillRect / FillRound          solid fills, any corner radius (AA)
 *   FillGradient                  2-stop linear gradient, ordered dithering
 *                                 (no banding on RGB565), works inside a
 *                                 rounded rect, colours may be translucent
 *   Gloss                         "glass" highlight over the top half
 *   Stroke                        rounded-rect border of any width (AA)
 *   Shadow                        soft drop shadow / coloured glow
 *   Circle / Ring / Arc           discs, rings, round-capped arcs (AA)
 *   Line                          thick line with round caps (AA)
 *   Triangle                      filled triangle (AA)
 *   Ripple                        disc clipped to a rounded rect (touch ripple)
 *   Text / TextIn                 BFC fonts, 1/2/4/8 bpp, alignment + elide
 *   Image                         RGB565 bitmap with optional A8 mask
 *   Icon                          built-in vector icon set (qicons.cpp)
 *
 * Coordinates are int pixels relative to the current ORIGIN (the item being
 * painted); every call is clipped to the current CLIP (absolute). The global
 * OPACITY (0..255) multiplies every colour's alpha, which is how item and
 * subtree opacity work.
 *
 * Anti-aliasing works on signed distance fields evaluated at pixel centres
 * in Q6 (1/64 px) — sqrt is only taken on the 1-2 px boundary band, spans
 * in the interior are written directly. Blending uses the classic 32-level
 * packed RGB565 trick (one multiply per pixel).
 *
 * Performance note: the project builds the SYSTEM target at -O0; this
 * translation unit forces -O2 locally (#pragma GCC optimize) because every
 * frame goes through these loops.
 *---------------------------------------------------------------------------*/
#ifndef _QPAINTER_H_
#define _QPAINTER_H_

#include "qtypes.h"
#include "bfcfont.h"

/* Text alignment flags (combine one H and one V). */
#define QA_LEFT         0x00
#define QA_HCENTER      0x01
#define QA_RIGHT        0x02
#define QA_TOP          0x00
#define QA_VCENTER      0x10
#define QA_BOTTOM       0x20
#define QA_CENTER       (QA_HCENTER | QA_VCENTER)

/* Built-in vector icons (QPainter::Icon). */
typedef enum tag_QICON
{
    QI_NONE = 0,
    QI_CHECK, QI_CLOSE, QI_PLUS, QI_MINUS,
    QI_CHEVRON_LEFT, QI_CHEVRON_RIGHT, QI_CHEVRON_UP, QI_CHEVRON_DOWN,
    QI_ARROW_BACK, QI_ARROW_FORWARD, QI_MENU, QI_MORE,
    QI_HOME, QI_SEARCH, QI_SETTINGS, QI_POWER,
    QI_LOCK, QI_UNLOCK, QI_PLAY, QI_PAUSE, QI_STOP,
    QI_INFO, QI_WARNING, QI_HEART, QI_STAR, QI_BELL,
    QI_BLUETOOTH, QI_WIFI, QI_BATTERY, QI_SUN, QI_MOON,
    QI_CLOCK, QI_USER, QI_CAR, QI_KEY, QI_REFRESH,
    QI_TV, QI_SNOWFLAKE, QI_BULB, QI_GARAGE, QI_SPEAKER, QI_MUTE,
    QI_COUNT
} TQICON;

class QPainter
{
public:
    QPainter();

    /*--- target / state ---------------------------------------------------*/
    /* Bind a W×H RGB565 frame buffer; Clip is absolute (buffer) coords. */
    void    Begin(uint16_t *Fb, int16_t W, int16_t H, const QRect &Clip);
    boolean IsActive() const { return Fb != nullptr; }
    void    SetOrigin(int32_t x, int32_t y) { Ox = static_cast<int16_t>(x); Oy = static_cast<int16_t>(y); }
    int16_t OriginX() const { return Ox; }
    int16_t OriginY() const { return Oy; }
    void    SetClip(const QRect &AbsClip);          /* absolute coords   */
    QRect   Clip() const { return ClipR; }
    void    ClipToLocal(const QRect &Local);         /* intersect          */
    void    SetOpacity(uint32_t Op) { Opacity = static_cast<uint8_t>((Op > 255u) ? 255u : Op); }
    uint8_t GetOpacity() const { return Opacity; }

    /*--- fills ------------------------------------------------------------*/
    void FillRect    (int32_t x, int32_t y, int32_t w, int32_t h, QColor c);
    void FillRound   (int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, QColor c);
    void FillGradient(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r,
                      QColor c0, QColor c1, boolean Horizontal = false);
    /* Glass highlight: white fading to clear across the top half. */
    void Gloss       (int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t Strength = 70);
    void Stroke      (int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t Width, QColor c);
    /* Soft shadow of a rounded rect. Blur = softness radius (px), Dy =
     * vertical offset (light from above). Use Dy = 0 + a bright colour for
     * a glow. */
    void Shadow      (int32_t x, int32_t y, int32_t w, int32_t h, int32_t r,
                      int32_t Blur, int32_t Dy, QColor c);

    /*--- round shapes (centre in pixel-edge coords) ------------------------*/
    void Circle(int32_t cx, int32_t cy, int32_t r, QColor c);
    /* Sub-pixel disc (Q6 centre/radius): use for anything that animates,
     * integer circles would visibly step. */
    void CircleQ6(int32_t cx6, int32_t cy6, int32_t r6, QColor c) { LineQ6(cx6, cy6, cx6, cy6, 2 * r6, c); }
    void Ring  (int32_t cx, int32_t cy, int32_t r, int32_t Width, QColor c);
    /* Round-capped arc. 0° = 12 o'clock, clockwise; Span may be negative. */
    void Arc   (int32_t cx, int32_t cy, int32_t r, int32_t Width,
                int32_t StartDeg, int32_t SpanDeg, QColor c);
    /* Same with angles in binary units (QANG_TURN per turn) for smooth
     * animation without degree quantisation. */
    void ArcBin(int32_t cx, int32_t cy, int32_t r, int32_t Width,
                int32_t Start, int32_t Span, QColor c);
    /* Disc (cx, cy, rr) clipped to the rounded rect — touch ripple. */
    void Ripple(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r,
                int32_t cx, int32_t cy, int32_t rr, QColor c);

    /*--- strokes / polygons (Q6 variants take 1/64 px units) --------------*/
    void Line    (int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t Width, QColor c);
    void LineQ6  (int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t Width6, QColor c);
    void Triangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, QColor c);
    void TriangleQ6(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, QColor c);

    /*--- text ---------------------------------------------------------------*/
    static int32_t TextWidth (const BFC_FONT *Font, const char *Str);
    static int32_t TextHeight(const BFC_FONT *Font);
    void Text  (int32_t x, int32_t y, const char *Str, const BFC_FONT *Font, QColor c);
    /* Aligned inside a box; Elide replaces the overflowing tail with "...". */
    void TextIn(int32_t x, int32_t y, int32_t w, int32_t h, const char *Str,
                const BFC_FONT *Font, QColor c, uint32_t Align = QA_CENTER,
                boolean Elide = true);

    /*--- images / icons ----------------------------------------------------*/
    /* RGB565 pixels (same packing as the panel); Alpha is an optional A8
     * mask of the same geometry. */
    void Image(int32_t x, int32_t y, int32_t w, int32_t h, const uint16_t *Px,
               int32_t Stride, const uint8_t *Alpha = nullptr);
    /* Vector icon centred at (cx, cy) inside a Size×Size box. */
    void Icon (uint32_t Id, int32_t cx, int32_t cy, int32_t Size, QColor c);

    /*--- whole-buffer helpers used by the transition compositor ------------*/
    static void Blend565(uint16_t *Dst, const uint16_t *Src, uint32_t Count, uint32_t Alpha255);

private:
    struct TBox { int32_t x0, y0, x1, y1, r; };     /* Q6, exclusive edges */

    void     Span (int32_t y, int32_t x0, int32_t x1, uint32_t Cx, uint32_t A32);
    void     Pix  (int32_t x, int32_t y, uint32_t Cx, uint32_t A32);
    uint32_t Alpha32(QColor c) const;
    static uint32_t Expand(QColor c);
    static int32_t  BoxSdf(int32_t px, int32_t py, const TBox &b);
    static uint32_t BoxCov(int32_t px, int32_t py, const TBox &b);
    TBox     MakeBox(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r) const;
    void     FillBox(const TBox &b, QColor c);
    void     ArcCore(int32_t cx6, int32_t cy6, int32_t r6, int32_t w6,
                     int32_t Start, int32_t Span, QColor c);
    void     Glyph (int32_t x, int32_t y, const BFC_FONT *Font, uint32_t Ch, uint32_t Cx, uint32_t A32);

    uint16_t *Fb;
    int16_t   FbW, FbH;
    int16_t   Ox, Oy;
    QRect     ClipR;
    uint8_t   Opacity;
};

/* Glyph lookup shared by measurement and drawing (proportional and mono
 * fonts). Returns false when the font has no glyph for Ch. */
boolean QGlyphLookup(const BFC_FONT *Font, uint32_t Ch, const uint8_t **Data, uint32_t *Width);

#endif /* _QPAINTER_H_ */
