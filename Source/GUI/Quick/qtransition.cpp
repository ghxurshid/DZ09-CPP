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
 * QTransition — see qtransition.h. Every frame touches the whole layer
 * (~57.6 k pixels), so this unit is built at -O2 regardless of the target's
 * optimisation level.
 *---------------------------------------------------------------------------*/
#pragma GCC optimize ("O2", "no-strict-aliasing")

#include "systemconfig.h"
#include "qtransition.h"
#include "qitem.h"

namespace
{
    enum { TS_IDLE, TS_PREPARING, TS_RUNNING };

    uint8_t   State    = TS_IDLE;
    TVLINDEX  Layer    = LCDIF_LAYER0;
    uint8_t   Kind     = QT_NONE;
    uint8_t   Ease     = QE_LINEAR;
    uint32_t  Duration = 300, StartMs = 0;
    uint16_t *OldBuf = nullptr, *NewBuf = nullptr, *CompBuf = nullptr;
    int32_t   Wd = 0, Ht = 0;
    int32_t   OriginX = -1, OriginY = -1;
    boolean   WasLocked = false;
    uint16_t  Backdrop = 0;

    const uint32_t LANES = 0x07E0F81Fu;
    inline uint32_t Ex(uint32_t c) { return (c | (c << 16)) & LANES; }
    inline uint16_t Pk(uint32_t x) { return static_cast<uint16_t>(x | (x >> 16)); }

    void WaitIdle()
    {
        const uint32_t t0 = Usc.GetCurrentTicks();
        while (Lcdif.IsBusy() && ((Usc.GetCurrentTicks() - t0) < 150000u)) {}
    }

    TRECT LayerScreenRect()
    {
        const pLCONTEXT lc = &LCDScreen.VLayer[Layer];
        TRECT r = Gdi.LocalToGlobalRct(&lc->LayerRgn, &lc->LayerOffset);
        return Gdi.GlobalToLocalRct(&r, &LCDScreen.ScreenOffset);
    }

    /* d = a·(1-t) + b·t, t in 0..32 */
    void Mix(uint16_t *d, const uint16_t *a, const uint16_t *b, int32_t n, uint32_t t)
    {
        if (t == 0)  { memcpy(d, a, static_cast<uint32_t>(n) * 2u); return; }
        if (t >= 32) { memcpy(d, b, static_cast<uint32_t>(n) * 2u); return; }
        while (n--)
        {
            uint32_t x = Ex(*a++);
            const uint32_t y = Ex(*b++);
            x = ((((y - x) * t) >> 5) + x) & LANES;
            *d++ = Pk(x);
        }
    }

    /* d = s·(1-t) + c·t */
    void MixConst(uint16_t *d, const uint16_t *s, int32_t n, uint16_t c, uint32_t t)
    {
        const uint32_t y = Ex(c);
        while (n--)
        {
            uint32_t x = Ex(*s++);
            x = ((((y - x) * t) >> 5) + x) & LANES;
            *d++ = Pk(x);
        }
    }

    /* d = s darkened by k/32 */
    void Dim(uint16_t *d, const uint16_t *s, int32_t n, uint32_t k)
    {
        if (k == 0) { if (d != s) memcpy(d, s, static_cast<uint32_t>(n) * 2u); return; }
        const uint32_t f = 32u - ((k > 32u) ? 32u : k);
        while (n--)
        {
            const uint32_t x = ((Ex(*s++) * f) >> 5) & LANES;
            *d++ = Pk(x);
        }
    }

    void Fill(uint16_t *d, int32_t n, uint16_t c)
    {
        while (n--) *d++ = c;
    }

    /* Nearest-neighbour scaled blit of Src (W×H) centred on the buffer,
     * horizontal scale Sx and vertical scale Sy in Q12, alpha in 0..32. */
    void ScaleBlit(uint16_t *Dst, const uint16_t *Src, int32_t W, int32_t H,
                   int32_t Sx, int32_t Sy, uint32_t A)
    {
        if ((Sx <= 16) || (Sy <= 16) || (A == 0)) return;
        const int32_t Dw = (W * Sx) >> 12, Dh = (H * Sy) >> 12;
        const int32_t x0 = (W - Dw) / 2, y0 = (H - Dh) / 2;
        const int32_t StepX = (1 << 28) / Sx, StepY = (1 << 28) / Sy;      /* Q16 */
        const int32_t ys = (y0 > 0) ? y0 : 0, ye = (y0 + Dh < H) ? (y0 + Dh) : H;
        const int32_t xs = (x0 > 0) ? x0 : 0, xe = (x0 + Dw < W) ? (x0 + Dw) : W;
        for (int32_t y = ys; y < ye; ++y)
        {
            int32_t sy = ((y - y0) * StepY) >> 16;
            if (sy >= H) sy = H - 1;
            const uint16_t *s = Src + sy * W;
            uint16_t *d = Dst + y * W;
            int32_t sx16 = (xs - x0) * StepX;
            for (int32_t x = xs; x < xe; ++x, sx16 += StepX)
            {
                int32_t sx = sx16 >> 16;
                if (sx >= W) sx = W - 1;
                if (A >= 32) d[x] = s[sx];
                else
                {
                    uint32_t v = Ex(d[x]);
                    v = ((((Ex(s[sx]) - v) * A) >> 5) + v) & LANES;
                    d[x] = Pk(v);
                }
            }
        }
    }

    uint32_t DefaultDuration(uint32_t T)
    {
        switch (T)
        {
        case QT_FADE:                                   return 260;
        case QT_ZOOM_IN: case QT_ZOOM_OUT:              return 300;
        case QT_CIRCLE_REVEAL: case QT_CIRCLE_CLOSE:    return 460;
        case QT_FLIP:                                   return 460;
        case QT_PARALLAX_LEFT: case QT_PARALLAX_RIGHT:  return 360;
        default:                                        return 330;
        }
    }

    uint32_t DefaultEasing(uint32_t T)
    {
        switch (T)
        {
        case QT_FADE: case QT_FADE_THROUGH:             return QE_OUT_QUAD;
        case QT_ZOOM_IN:                                return QE_EMPHASIZED_DECELERATE;
        case QT_ZOOM_OUT:                               return QE_OUT_CUBIC;
        case QT_CIRCLE_REVEAL: case QT_CIRCLE_CLOSE:    return QE_INOUT_CUBIC;
        case QT_FLIP:                                   return QE_INOUT_SINE;
        default:                                        return QE_FAST_OUT_SLOW_IN;
        }
    }
}

/*============================================================================
 * Compositor
 *============================================================================*/
void QTransition::Compose(uint16_t *Dst, const uint16_t *Old, const uint16_t *New,
                          int32_t W, int32_t H, uint32_t Type, int32_t E)
{
    const int32_t  n  = W * H;
    const int32_t  e  = QClamp<int32_t>(E, 0, QONE);
    const uint32_t e32 = static_cast<uint32_t>((e * 32) >> 12);
    const uint32_t r32 = 32u - e32;

    switch (Type)
    {
    case QT_FADE:
        Mix(Dst, Old, New, n, e32);
        break;

    case QT_SLIDE_LEFT:
    case QT_SLIDE_RIGHT:
    case QT_COVER_LEFT:
    case QT_REVEAL_RIGHT:
    case QT_PARALLAX_LEFT:
    case QT_PARALLAX_RIGHT:
    {
        const int32_t Off = (W * e) >> 12;
        for (int32_t y = 0; y < H; ++y)
        {
            uint16_t *d = Dst + y * W;
            const uint16_t *o = Old + y * W, *w = New + y * W;
            switch (Type)
            {
            case QT_SLIDE_LEFT:
                memcpy(d, o + Off, static_cast<uint32_t>(W - Off) * 2u);
                memcpy(d + W - Off, w, static_cast<uint32_t>(Off) * 2u);
                break;
            case QT_SLIDE_RIGHT:
                memcpy(d + Off, o, static_cast<uint32_t>(W - Off) * 2u);
                memcpy(d, w + W - Off, static_cast<uint32_t>(Off) * 2u);
                break;
            case QT_COVER_LEFT:
                Dim(d, o, W - Off, (10u * e32) >> 5);
                memcpy(d + W - Off, w, static_cast<uint32_t>(Off) * 2u);
                break;
            case QT_REVEAL_RIGHT:
                Dim(d, w, Off, (10u * r32) >> 5);
                memcpy(d + Off, o, static_cast<uint32_t>(W - Off) * 2u);
                break;
            case QT_PARALLAX_LEFT:
                Dim(d, o + Off / 3, W - Off, (11u * e32) >> 5);
                memcpy(d + W - Off, w, static_cast<uint32_t>(Off) * 2u);
                break;
            default:                                    /* QT_PARALLAX_RIGHT */
                Dim(d, w + (W - Off) / 3, Off, (11u * r32) >> 5);
                memcpy(d + Off, o, static_cast<uint32_t>(W - Off) * 2u);
                break;
            }
        }
        break;
    }

    case QT_SLIDE_UP:
    case QT_SLIDE_DOWN:
    case QT_COVER_UP:
    case QT_REVEAL_DOWN:
    {
        const int32_t Off = (H * e) >> 12;
        for (int32_t y = 0; y < H; ++y)
        {
            uint16_t *d = Dst + y * W;
            switch (Type)
            {
            case QT_SLIDE_UP:
                memcpy(d, (y < H - Off) ? (Old + (y + Off) * W) : (New + (y - (H - Off)) * W),
                       static_cast<uint32_t>(W) * 2u);
                break;
            case QT_SLIDE_DOWN:
                memcpy(d, (y < Off) ? (New + (y + H - Off) * W) : (Old + (y - Off) * W),
                       static_cast<uint32_t>(W) * 2u);
                break;
            case QT_COVER_UP:
                if (y < H - Off) Dim(d, Old + y * W, W, (10u * e32) >> 5);
                else memcpy(d, New + (y - (H - Off)) * W, static_cast<uint32_t>(W) * 2u);
                break;
            default:                                    /* QT_REVEAL_DOWN */
                if (y < Off) Dim(d, New + y * W, W, (10u * r32) >> 5);
                else memcpy(d, Old + (y - Off) * W, static_cast<uint32_t>(W) * 2u);
                break;
            }
        }
        break;
    }

    case QT_ZOOM_IN:
        memcpy(Dst, Old, static_cast<uint32_t>(n) * 2u);
        ScaleBlit(Dst, New, W, H, 3482 + ((614 * e) >> 12), 3482 + ((614 * e) >> 12), e32);
        break;

    case QT_ZOOM_OUT:
        memcpy(Dst, New, static_cast<uint32_t>(n) * 2u);
        ScaleBlit(Dst, Old, W, H, QONE - ((410 * e) >> 12), QONE - ((410 * e) >> 12), r32);
        break;

    case QT_FADE_THROUGH:
        if (e < 1638) MixConst(Dst, Old, n, Backdrop, static_cast<uint32_t>((e * 32) / 1638));
        else
        {
            const int32_t t = ((e - 1638) * QONE) / (QONE - 1638);
            Fill(Dst, n, Backdrop);
            ScaleBlit(Dst, New, W, H, 3768 + ((328 * t) >> 12), 3768 + ((328 * t) >> 12),
                      static_cast<uint32_t>((t * 32) >> 12));
        }
        break;

    case QT_CIRCLE_REVEAL:
    case QT_CIRCLE_CLOSE:
    {
        const int32_t cx = ((OriginX >= 0) && (OriginX < W)) ? OriginX : W / 2;
        const int32_t cy = ((OriginY >= 0) && (OriginY < H)) ? OriginY : H / 2;
        const int32_t fx = (cx > W - cx) ? cx : (W - cx), fy = (cy > H - cy) ? cy : (H - cy);
        const int32_t Rmax = static_cast<int32_t>(QSqrt(static_cast<uint32_t>(fx * fx + fy * fy))) + 1;
        const boolean Reveal = (Type == QT_CIRCLE_REVEAL);
        const int32_t r = (Rmax * (Reveal ? e : (QONE - e))) >> 12;
        const uint16_t *In  = Reveal ? New : Old;
        const uint16_t *Out = Reveal ? Old : New;
        for (int32_t y = 0; y < H; ++y)
        {
            uint16_t *d = Dst + y * W;
            const int32_t dy = y - cy;
            if (dy * dy >= r * r)
            {
                memcpy(d, Out + y * W, static_cast<uint32_t>(W) * 2u);
                continue;
            }
            const int32_t dx = static_cast<int32_t>(QSqrt(static_cast<uint32_t>(r * r - dy * dy)));
            const int32_t a = QClamp<int32_t>(cx - dx, 0, W), b = QClamp<int32_t>(cx + dx, 0, W);
            memcpy(d, Out + y * W, static_cast<uint32_t>(a) * 2u);
            memcpy(d + a, In + y * W + a, static_cast<uint32_t>(b - a) * 2u);
            memcpy(d + b, Out + y * W + b, static_cast<uint32_t>(W - b) * 2u);
        }
        break;
    }

    case QT_FLIP:
    {
        /* Squeeze the old card to an edge-on line, then open the new one;
         * a slight vertical shrink and darkening fake the perspective. */
        const boolean First = e < (QONE / 2);
        const int32_t Sx = First ? (QONE - 2 * e) : (2 * e - QONE);
        const int32_t Sy = QONE - (((QONE - Sx) * 280) >> 12);
        Fill(Dst, n, 0);
        ScaleBlit(Dst, First ? Old : New, W, H, Sx, Sy, 32);
        if (Sx < QONE)
        {
            const uint32_t k = static_cast<uint32_t>(((QONE - Sx) * 14) >> 12);
            Dim(Dst, Dst, n, k);
        }
        break;
    }

    default:
        memcpy(Dst, New, static_cast<uint32_t>(n) * 2u);
        break;
    }
}

/*============================================================================
 * Control
 *============================================================================*/
boolean QTransition::Begin(TVLINDEX L, uint32_t Type, uint32_t DurationMs, uint32_t Easing)
{
    Finish();
    if ((Type == QT_NONE) || (Type >= QT_COUNT) || (L >= LCDIF_NUMLAYERS)) return false;
    const pLCONTEXT lc = &LCDScreen.VLayer[L];
    if (!lc->Initialized || (lc->FrameBuffer == nullptr) || (lc->ColorFormat != CF_RGB565)) return false;

    Wd = lc->LayerRgn.r + 1;
    Ht = lc->LayerRgn.b + 1;
    const uint32_t Size = static_cast<uint32_t>(Wd * Ht) * 2u;
    NewBuf  = static_cast<uint16_t *>(malloc(Size));
    CompBuf = static_cast<uint16_t *>(malloc(Size));
    if ((NewBuf == nullptr) || (CompBuf == nullptr))
    {
        free(NewBuf);
        free(CompBuf);
        NewBuf = CompBuf = nullptr;
        DebugPrint("QTransition: no memory, switching instantly\r\n");
        return false;
    }

    WaitIdle();
    OldBuf = static_cast<uint16_t *>(lc->FrameBuffer);
    memcpy(NewBuf, OldBuf, Size);
    memcpy(CompBuf, OldBuf, Size);

    Layer    = L;
    Kind     = static_cast<uint8_t>(Type);
    Duration = (DurationMs != 0) ? DurationMs : DefaultDuration(Type);
    Ease     = static_cast<uint8_t>((Easing != 0) ? Easing : DefaultEasing(Type));
    Backdrop = QTo565(QStyle::Get().Background);

    Lcdif.SetLayerScanBuffer(L, OldBuf);                /* panel keeps the old */
    lc->FrameBuffer = NewBuf;                           /* GDI draws offscreen */
    Lcdif.HoldUpdates(true);
    WasLocked = Gui.IsLocked();
    Gui.SetLockState(true);                             /* no taps mid-flight  */
    State = TS_PREPARING;
    return true;
}

void QTransition::Run()
{
    if (State == TS_PREPARING) QEngine::SetFrameHook(&QTransition::Frame);
}

boolean QTransition::Active()
{
    return State != TS_IDLE;
}

void QTransition::SetOrigin(int32_t x, int32_t y)
{
    OriginX = x;
    OriginY = y;
}

boolean QTransition::Frame(uint32_t Now)
{
    if (State == TS_IDLE) return false;
    if (State == TS_PREPARING)
    {
        /* Skip one tick so the new screen's queued paints land first. */
        State   = TS_RUNNING;
        StartMs = Now;
        return true;
    }
    if (Lcdif.IsBusy()) return true;                    /* never tear         */

    const uint32_t t = Now - StartMs;
    const int32_t  p = (t >= Duration) ? QONE : static_cast<int32_t>((t << 12) / Duration);
    Compose(CompBuf, OldBuf, NewBuf, Wd, Ht, Kind, QEase(Ease, p));
    Lcdif.SetLayerScanBuffer(Layer, CompBuf);
    Lcdif.PushFrame(LayerScreenRect());

    if (p >= QONE)
    {
        End();
        return false;
    }
    return true;
}

void QTransition::End()
{
    if (State == TS_IDLE) return;
    WaitIdle();
    LCDScreen.VLayer[Layer].FrameBuffer = NewBuf;
    Lcdif.SetLayerScanBuffer(Layer, nullptr);           /* scan the live buffer */
    free(OldBuf);
    free(CompBuf);
    OldBuf = CompBuf = NewBuf = nullptr;
    State = TS_IDLE;
    Lcdif.HoldUpdates(false);
    Gui.SetLockState(WasLocked);
    Lcdif.PushFrame(LayerScreenRect());
}

void QTransition::Finish()
{
    if (State == TS_IDLE) return;
    End();
    QEngine::SetFrameHook(nullptr);
}

uint32_t QTransition::Reverse(uint32_t Type)
{
    switch (Type)
    {
    case QT_SLIDE_LEFT:     return QT_SLIDE_RIGHT;
    case QT_SLIDE_RIGHT:    return QT_SLIDE_LEFT;
    case QT_SLIDE_UP:       return QT_SLIDE_DOWN;
    case QT_SLIDE_DOWN:     return QT_SLIDE_UP;
    case QT_COVER_LEFT:     return QT_REVEAL_RIGHT;
    case QT_REVEAL_RIGHT:   return QT_COVER_LEFT;
    case QT_COVER_UP:       return QT_REVEAL_DOWN;
    case QT_REVEAL_DOWN:    return QT_COVER_UP;
    case QT_PARALLAX_LEFT:  return QT_PARALLAX_RIGHT;
    case QT_PARALLAX_RIGHT: return QT_PARALLAX_LEFT;
    case QT_ZOOM_IN:        return QT_ZOOM_OUT;
    case QT_ZOOM_OUT:       return QT_ZOOM_IN;
    case QT_CIRCLE_REVEAL:  return QT_CIRCLE_CLOSE;
    case QT_CIRCLE_CLOSE:   return QT_CIRCLE_REVEAL;
    default:                return Type;
    }
}
