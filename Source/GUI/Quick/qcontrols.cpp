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
 * Quick controls — see qcontrols.h.
 *
 * Visual language (Material 3 flavoured, tuned for a 240×240 panel):
 *   - pills and generous radii, soft elevation shadows, accent gradients
 *     with a glass highlight on primary actions;
 *   - every touch gives instant feedback (ripple + 3 % press scale or a
 *     halo), and every state change is animated (springs for thumbs and
 *     indicators, ease-out for values) — nothing ever "jumps".
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "qcontrols.h"

namespace
{
    inline const TQSTYLE &S() { return QStyle::Get(); }
    inline int32_t Clamp256(int32_t v) { return QClamp<int32_t>(v, 0, 256); }
    inline uint32_t A255(int32_t v256) { return static_cast<uint32_t>(QClamp<int32_t>((v256 * 255) >> 8, 0, 255)); }

    void CopyText(char *Dst, uint32_t Size, const char *Src)
    {
        uint32_t i = 0;
        if (Src != nullptr)
            for (; (i + 1 < Size) && Src[i]; ++i) Dst[i] = Src[i];
        Dst[i] = 0;
    }
}

/*============================================================================
 * QFeedback
 *============================================================================*/
void QFeedback::Press(QItem &It, TQRIPPLE &Rp, const TQPOINTER &E, boolean Scale)
{
    Rp.X = E.X;
    Rp.Y = E.Y;
    const int32_t dx = (E.X > It.W - E.X) ? E.X : (It.W - E.X);
    const int32_t dy = (E.Y > It.H - E.Y) ? E.Y : (It.H - E.Y);
    const int32_t Rmax = static_cast<int32_t>(QSqrt(static_cast<uint32_t>(dx * dx + dy * dy))) + 2;
    QAnim::Prop(It, Rp.R).From(6).To(Rmax).Duration(450).Easing(QE_OUT_CUBIC).Start();
    QAnim::Prop(It, Rp.A).From(0).To(255).Duration(80).Easing(QE_LINEAR).Start();
    if (Scale) QAnim::To(It, It.ScaleQ8, 247, 110, QE_OUT_CUBIC);
}

void QFeedback::Release(QItem &It, TQRIPPLE &Rp, boolean Scale)
{
    QAnim::Prop(It, Rp.A).To(0).Duration(420).Easing(QE_OUT_CUBIC).Start();
    if (Scale) QAnim::To(It, It.ScaleQ8, 256, 280, QE_OUT_BACK);
}

void QFeedback::Paint(QPainter &G, const TQRIPPLE &Rp, const QRect &r, int32_t Radius, QColor c)
{
    if ((Rp.A == 0) || (Rp.R <= 0)) return;
    G.Ripple(r.x, r.y, r.w, r.h, Radius, Rp.X, Rp.Y, Rp.R, QFade(c, Rp.A));
}

/*============================================================================
 * QRectangle
 *============================================================================*/
const TQITEMCLASS QRectangle::Meta = { "Rectangle", &QRectangle::Paint, nullptr, nullptr, nullptr };

QRectangle &QRectangle::Create(QItem &Parent)
{
    QRectangle &r = QNew<QRectangle>(Parent, &Meta);
    r.P.Color = S().Surface;
    r.SetSize(100, 60);
    return r;
}

QRectangle &QRectangle::Card(QItem &Parent)
{
    QRectangle &r = Create(Parent);
    r.P.Radius = S().RadiusLarge;
    return r.Elevation(4);
}

void QRectangle::Refresh()
{
    const int32_t Sh = P.Elevation * 2 + (P.Elevation + 1) / 2;
    const int32_t Gl = P.GlowSize;
    UpdateTree();
    Overdraw = static_cast<uint8_t>(((Sh > Gl) ? Sh : Gl) + 1);
    UpdateTree();
}

void QRectangle::Paint(QItem &Self, QPainter &G)
{
    QRectangle &R = static_cast<QRectangle &>(Self);
    const QRect r = Self.ScaledRect();
    const int32_t Rad = R.P.Radius;

    if ((R.P.GlowSize != 0) && (QAlpha(R.P.GlowColor) != 0))
        G.Shadow(r.x, r.y, r.w, r.h, Rad, R.P.GlowSize, 0, R.P.GlowColor);
    if (R.P.Elevation != 0)
        G.Shadow(r.x, r.y, r.w, r.h, Rad, R.P.Elevation * 2, (R.P.Elevation + 1) / 2, S().Shadow);
    if (QAlpha(R.P.Color2) != 0) G.FillGradient(r.x, r.y, r.w, r.h, Rad, R.P.Color, R.P.Color2, R.P.Horizontal);
    else                         G.FillRound(r.x, r.y, r.w, r.h, Rad, R.P.Color);
    if (R.P.Gloss != 0)   G.Gloss(r.x, r.y, r.w, r.h, Rad, R.P.Gloss);
    if (R.P.BorderW != 0) G.Stroke(r.x, r.y, r.w, r.h, Rad, R.P.BorderW, R.P.BorderColor);
}

/*============================================================================
 * QLabel
 *============================================================================*/
const TQITEMCLASS QLabel::Meta = { "Label", &QLabel::Paint, nullptr, nullptr, nullptr };

QLabel &QLabel::Create(QItem &Parent, const char *Text)
{
    QLabel &l = QNew<QLabel>(Parent, &Meta);
    l.P.Font  = S().FontBody;
    l.P.Color = S().Text;
    CopyText(l.Buf, sizeof(l.Buf), Text);
    l.SetSize(QPainter::TextWidth(l.P.Font, l.Buf) + 2, QPainter::TextHeight(l.P.Font) + 4);
    return l;
}

QLabel &QLabel::Text(const char *s)
{
    P.Ref = nullptr;
    CopyText(Buf, sizeof(Buf), s);
    Update();
    return *this;
}

QLabel &QLabel::TextRef(const char *s)
{
    P.Ref = s;
    Update();
    return *this;
}

QLabel &QLabel::Number(int32_t v, const char *Suffix)
{
    const int32_t n = QItoa(v, Buf);
    CopyText(Buf + n, sizeof(Buf) - static_cast<uint32_t>(n), Suffix);
    P.Ref = nullptr;
    Update();
    return *this;
}

QLabel &QLabel::FitWidth()
{
    SetSize(QPainter::TextWidth(P.Font, Str()) + 2, H);
    return *this;
}

void QLabel::Paint(QItem &Self, QPainter &G)
{
    QLabel &L = static_cast<QLabel &>(Self);
    const char *s = L.Str();
    if ((s == nullptr) || !*s || (L.P.Font == nullptr)) return;

    if (!L.P.Wrap)
    {
        G.TextIn(0, 0, Self.W, Self.H, s, L.P.Font, L.P.Color, L.P.Align, true);
        return;
    }

    /* Word wrap. */
    const int32_t Lh = QPainter::TextHeight(L.P.Font) + L.P.LineGap;
    const int32_t Th = QTextLines(L.P.Font, s, Self.W) * Lh - L.P.LineGap;
    int32_t y = 0;
    if      ((L.P.Align & 0xF0) == QA_VCENTER) y = (Self.H - Th) / 2;
    else if ((L.P.Align & 0xF0) == QA_BOTTOM)  y = Self.H - Th;

    const char *p = s, *Next;
    while ((p = QNextLine(L.P.Font, p, Self.W, &Next)) != nullptr)
    {
        char Line[64];
        const int32_t n = QClamp<int32_t>(static_cast<int32_t>(Next - p), 0, 63);
        int32_t k = n;
        for (int32_t i = 0; i < n; ++i) Line[i] = p[i];
        while ((k > 0) && ((Line[k - 1] == ' ') || (Line[k - 1] == '\n'))) --k;
        Line[k] = 0;
        G.TextIn(0, y, Self.W, Lh, Line, L.P.Font, L.P.Color,
                 static_cast<uint32_t>(L.P.Align & 0x0F) | QA_TOP, false);
        y += Lh;
        p = Next;
    }
}

const char *QNextLine(const BFC_FONT *Font, const char *p, int32_t Width, const char **Next)
{
    if (p == nullptr) return nullptr;
    while (*p == ' ') ++p;
    if (!*p) return nullptr;
    const char *Brk = nullptr, *q = p;
    int32_t W = 0;
    while (*q && (*q != '\n'))
    {
        const uint8_t *d;
        uint32_t gw = 0;
        QGlyphLookup(Font, static_cast<uint8_t>(*q), &d, &gw);
        if ((W + static_cast<int32_t>(gw) > Width) && (q != p)) break;
        W += static_cast<int32_t>(gw);
        if (*q == ' ') Brk = q;
        ++q;
    }
    const char *End = (*q && (*q != '\n') && (Brk != nullptr)) ? Brk : q;
    *Next = (*End == '\n') ? End + 1 : End;
    if (*Next == p) *Next = p + 1;                     /* never stall           */
    return p;
}

int32_t QTextLines(const BFC_FONT *Font, const char *Text, int32_t Width)
{
    int32_t n = 0;
    const char *p = Text, *Next;
    while ((p = QNextLine(Font, p, Width, &Next)) != nullptr)
    {
        ++n;
        p = Next;
    }
    return n;
}

/*============================================================================
 * QIcon / QImage / QDivider / QBadge
 *============================================================================*/
const TQITEMCLASS QIcon::Meta = { "Icon", &QIcon::Paint, nullptr, nullptr, nullptr };

QIcon &QIcon::Create(QItem &Parent, uint32_t Id, int32_t Size)
{
    QIcon &i = QNew<QIcon>(Parent, &Meta);
    i.P.Id    = static_cast<uint8_t>(Id);
    i.P.Color = S().Text;
    i.P.Glyph = static_cast<int16_t>(Size);
    i.SetSize(Size, Size);
    return i;
}

void QIcon::Paint(QItem &Self, QPainter &G)
{
    QIcon &I = static_cast<QIcon &>(Self);
    const QRect r = Self.ScaledRect();
    const int32_t cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    if (QAlpha(I.P.Bg) != 0) G.Circle(cx, cy, ((r.w < r.h) ? r.w : r.h) / 2, I.P.Bg);
    G.Icon(I.P.Id, cx, cy, (I.P.Glyph * Self.ScaleQ8) >> 8, I.P.Color);
}

const TQITEMCLASS QImage::Meta = { "Image", &QImage::Paint, nullptr, nullptr, nullptr };

QImage &QImage::Create(QItem &Parent, const uint16_t *Px, int32_t w, int32_t h, const uint8_t *Alpha)
{
    QImage &i = QNew<QImage>(Parent, &Meta);
    i.P.Px = Px;
    i.P.Alpha = Alpha;
    i.P.ImgW = static_cast<int16_t>(w);
    i.P.ImgH = static_cast<int16_t>(h);
    i.SetSize(w, h);
    return i;
}

void QImage::Paint(QItem &Self, QPainter &G)
{
    QImage &I = static_cast<QImage &>(Self);
    G.Image(0, 0, I.P.ImgW, I.P.ImgH, I.P.Px, I.P.ImgW, I.P.Alpha);
}

const TQITEMCLASS QDivider::Meta = { "Divider", &QDivider::Paint, nullptr, nullptr, nullptr };

QDivider &QDivider::Create(QItem &Parent, int32_t Inset)
{
    QDivider &d = QNew<QDivider>(Parent, &Meta);
    d.P.Color = S().Outline;
    d.P.Inset = static_cast<int16_t>(Inset);
    d.SetSize(Parent.W, 1);
    return d;
}

void QDivider::Paint(QItem &Self, QPainter &G)
{
    QDivider &D = static_cast<QDivider &>(Self);
    G.FillRect(D.P.Inset, 0, Self.W - D.P.Inset, Self.H, D.P.Color);
}

const TQITEMCLASS QBadge::Meta = { "Badge", &QBadge::Paint, nullptr, nullptr, nullptr };

QBadge &QBadge::Create(QItem &Parent, int32_t Count)
{
    QBadge &b = QNew<QBadge>(Parent, &Meta);
    b.P.Color = S().Danger;
    b.P.TextColor = Q_WHITE;
    return b.Count(Count);
}

QBadge &QBadge::Count(int32_t n)
{
    P.Count = n;
    if (n <= 0)
    {
        Buf[0] = 0;
        SetSize(10, 10);
        return *this;
    }
    if (n > 99) { Buf[0] = '9'; Buf[1] = '9'; Buf[2] = '+'; Buf[3] = 0; }
    else QItoa(n, Buf);
    const int32_t Tw = QPainter::TextWidth(S().FontSmall, Buf);
    const int32_t Hh = QPainter::TextHeight(S().FontSmall) + 2;
    SetSize(((Tw + 12) > Hh) ? (Tw + 12) : Hh, Hh);
    return *this;
}

void QBadge::Paint(QItem &Self, QPainter &G)
{
    QBadge &B = static_cast<QBadge &>(Self);
    const QRect r = Self.ScaledRect();
    G.FillRound(r.x, r.y, r.w, r.h, r.h / 2, B.P.Color);
    if (B.Buf[0]) G.TextIn(r.x, r.y, r.w, r.h, B.Buf, S().FontSmall, B.P.TextColor, QA_CENTER, false);
}

/*============================================================================
 * QButton
 *============================================================================*/
const TQITEMCLASS QButton::Meta = { "Button", &QButton::Paint, nullptr, &QButton::Pointer, nullptr };

QButton &QButton::Create(QItem &Parent, const char *Text)
{
    QButton &b = QNew<QButton>(Parent, &Meta);
    b.SetSize(160, 44);
    b.P.Style = QB_FILLED;
    b.ApplyStyle();
    CopyText(b.Buf, sizeof(b.Buf), Text);
    return b;
}

QButton &QButton::IconButton(QItem &Parent, uint32_t Icon)
{
    QButton &b = Create(Parent);
    b.SetSize(40, 40);
    return b.Style(QB_TEXT).Icon(Icon);
}

QButton &QButton::Fab(QItem &Parent, uint32_t Icon)
{
    QButton &b = Create(Parent);
    b.SetSize(56, 56);
    b.P.Radius = 18;
    b.Icon(Icon);
    b.P.Elevation = 5;
    b.Overdraw = 15;
    return b;
}

QButton &QButton::Text(const char *s)
{
    CopyText(Buf, sizeof(Buf), s);
    Update();
    return *this;
}

void QButton::ApplyStyle()
{
    const TQSTYLE &s = S();
    if (P.Accent == 0)
    {
        P.Accent     = s.Primary;
        P.AccentHigh = s.PrimaryHigh;
        P.OnAccent   = s.OnPrimary;
    }
    P.Elevation = ((P.Style == QB_FILLED) || (P.Style == QB_ELEVATED)) ? 3 : 0;
    UpdateTree();
    Overdraw = static_cast<uint8_t>(P.Elevation * 2 + 3);
    UpdateTree();
}

void QButton::Paint(QItem &Self, QPainter &G)
{
    QButton &B = static_cast<QButton &>(Self);
    const TQSTYLE &s = S();
    const QRect r = Self.ScaledRect();
    const int32_t Rad = (B.P.Radius < 0) ? (r.h / 2) : B.P.Radius;
    const boolean Checked = B.P.Checkable && B.HasFlag(QF_CHECKED);
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);

    QColor Fg, Rip;
    switch (B.P.Style)
    {
    case QB_FILLED:
        if (B.P.Elevation)
            G.Shadow(r.x, r.y, r.w, r.h, Rad, B.P.Elevation * 2, Self.IsPressed() ? 0 : 2, s.Shadow);
        G.FillGradient(r.x, r.y, r.w, r.h, Rad, B.P.AccentHigh, B.P.Accent);
        G.Gloss(r.x, r.y, r.w, r.h, Rad, 55);
        Fg = B.P.OnAccent;
        Rip = QWithAlpha(B.P.OnAccent, 90);
        break;
    case QB_TONAL:
        G.FillRound(r.x, r.y, r.w, r.h, Rad, Checked ? B.P.Accent : QMix(s.Surface, B.P.Accent, 60));
        Fg  = Checked ? B.P.OnAccent : QMix(s.Text, B.P.Accent, 150);
        Rip = QWithAlpha(Fg, 60);
        break;
    case QB_OUTLINED:
        if (Checked) G.FillRound(r.x, r.y, r.w, r.h, Rad, QWithAlpha(B.P.Accent, 50));
        G.Stroke(r.x, r.y, r.w, r.h, Rad, 2, Checked ? B.P.Accent : s.Outline);
        Fg  = B.P.Accent;
        Rip = QWithAlpha(B.P.Accent, 60);
        break;
    case QB_ELEVATED:
        G.Shadow(r.x, r.y, r.w, r.h, Rad, B.P.Elevation * 2, Self.IsPressed() ? 0 : 2, s.Shadow);
        G.FillRound(r.x, r.y, r.w, r.h, Rad, Checked ? QMix(s.Surface, B.P.Accent, 60) : s.Surface);
        Fg  = B.P.Accent;
        Rip = QWithAlpha(B.P.Accent, 60);
        break;
    case QB_GLASS:
        G.FillRound(r.x, r.y, r.w, r.h, Rad, QWithAlpha(Q_WHITE, Checked ? 90 : 46));
        G.Gloss(r.x, r.y, r.w, r.h, Rad, 45);
        G.Stroke(r.x, r.y, r.w, r.h, Rad, 1, QWithAlpha(Q_WHITE, 110));
        Fg  = Q_WHITE;
        Rip = QWithAlpha(Q_WHITE, 80);
        break;
    default:                                                    /* QB_TEXT */
        if (Checked) G.FillRound(r.x, r.y, r.w, r.h, Rad, QWithAlpha(B.P.Accent, 45));
        Fg  = B.P.Accent;
        Rip = QWithAlpha(B.P.Accent, 55);
        break;
    }
    QFeedback::Paint(G, B.P.Ripple, r, Rad, Rip);

    /* Content: [icon][gap][text], centred. */
    const BFC_FONT *f = s.FontBody;
    const boolean HasText = B.Buf[0] != 0;
    const int32_t Is = HasText ? 20 : ((r.h * 9) / 16);
    int32_t Tw = HasText ? QPainter::TextWidth(f, B.Buf) : 0;
    const int32_t Room = r.w - 8 - ((B.P.Icon != QI_NONE) ? (Is + 8) : 0);
    if (Tw > Room) Tw = Room;
    const int32_t Total = ((B.P.Icon != QI_NONE) ? (Is + (HasText ? 8 : 0)) : 0) + Tw;
    int32_t x = r.x + (r.w - Total) / 2;
    if (B.P.Icon != QI_NONE)
    {
        G.Icon(B.P.Icon, x + Is / 2, r.y + r.h / 2, Is, Fg);
        x += Is + 8;
    }
    if (HasText) G.TextIn(x, r.y, Tw, r.h, B.Buf, f, Fg, QA_LEFT | QA_VCENTER, true);
}

boolean QButton::Pointer(QItem &Self, const TQPOINTER &E)
{
    QButton &B = static_cast<QButton &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QFeedback::Press(Self, B.P.Ripple, E, true);
        return true;
    case QP_RELEASE:
        QFeedback::Release(Self, B.P.Ripple, true);
        if (E.Inside)
        {
            if (B.P.Checkable)
            {
                B.SetFlag(QF_CHECKED, !B.HasFlag(QF_CHECKED));
                B.EmitChanged();
            }
            B.EmitClicked();                            /* may destroy B */
        }
        return true;
    case QP_CANCEL:
        QFeedback::Release(Self, B.P.Ripple, true);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QSwitch
 *============================================================================*/
const TQITEMCLASS QSwitch::Meta = { "Switch", &QSwitch::Paint, nullptr, &QSwitch::Pointer, nullptr };

QSwitch &QSwitch::Create(QItem &Parent, boolean Checked)
{
    QSwitch &w = QNew<QSwitch>(Parent, &Meta);
    const TQSTYLE &s = S();
    w.SetSize(52, 32);
    w.P.OnColor  = s.Primary;
    w.P.OffColor = s.SurfaceHigh;
    w.P.ThumbOn  = s.OnPrimary;
    w.P.ThumbOff = s.TextDim;
    w.Flags |= QF_DRAG_H;
    w.Overdraw = 6;
    return w.Checked(Checked, false);
}

QSwitch &QSwitch::Checked(boolean c, boolean Animate)
{
    SetFlag(QF_CHECKED, c);
    if (Animate) QAnim::Spring(*this, P.Pos, c ? 256 : 0, 520, 34);
    else
    {
        QAnim::StopField(&P.Pos);
        P.Pos = static_cast<int16_t>(c ? 256 : 0);
        Update();
    }
    return *this;
}

void QSwitch::Paint(QItem &Self, QPainter &G)
{
    QSwitch &W = static_cast<QSwitch &>(Self);
    const TQSTYLE &s = S();
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);
    const int32_t t  = Clamp256(W.P.Pos);
    const int32_t h  = Self.H, w = Self.W;
    const uint32_t T = A255(t);

    G.FillRound(0, 0, w, h, h / 2, QMix(W.P.OffColor, W.P.OnColor, T));
    if (t < 256) G.Stroke(0, 0, w, h, h / 2, 2, QFade(s.Outline, 255u - T));

    /* Thumb grows from 16 (off) to 24 (on), +4 while pressed. */
    const int32_t d6  = ((16 << 6) + (((8 << 6) * t) >> 8)) + ((W.P.Grow * (4 << 6)) >> 8);
    const int32_t cx6 = ((h / 2) << 6) + ((((w - h) << 6) * W.P.Pos) >> 8);
    const int32_t cy6 = (h / 2) << 6;
    if (W.P.Grow > 0) G.CircleQ6(cx6, cy6, (20 * W.P.Grow) >> 2, QWithAlpha(t > 128 ? W.P.OnColor : s.Text, 40));
    G.CircleQ6(cx6, cy6 + 32, (d6 >> 1) + 32, QWithAlpha(Q_BLACK, 50));
    G.CircleQ6(cx6, cy6, d6 >> 1, QMix(W.P.ThumbOff, W.P.ThumbOn, T));
    if (t > 128) G.Icon(QI_CHECK, cx6 >> 6, cy6 >> 6, 14, QFade(W.P.OnColor, A255((t - 128) * 2)));
}

boolean QSwitch::Pointer(QItem &Self, const TQPOINTER &E)
{
    QSwitch &W = static_cast<QSwitch &>(Self);
    const int32_t Travel = (Self.W - Self.H > 0) ? (Self.W - Self.H) : 1;
    switch (E.Type)
    {
    case QP_PRESS:
        W.DragBase = W.P.Pos;
        QAnim::To(Self, W.P.Grow, 256, 120, QE_OUT_CUBIC);
        return true;
    case QP_MOVE:
        if (E.Dragged)
        {
            QAnim::StopField(&W.P.Pos);
            W.P.Pos = static_cast<int16_t>(Clamp256(W.DragBase + (E.Dx * 256) / Travel));
            Self.Update();
        }
        return true;
    case QP_RELEASE:
    {
        QAnim::To(Self, W.P.Grow, 0, 220, QE_OUT_CUBIC);
        const boolean Was = W.IsChecked();
        const boolean Now = E.Dragged ? (W.P.Pos > 128) : !Was;
        W.Checked(Now, true);
        if (Now != Was) W.EmitChanged();
        return true;
    }
    case QP_CANCEL:
        QAnim::To(Self, W.P.Grow, 0, 220, QE_OUT_CUBIC);
        W.Checked(W.IsChecked(), true);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QCheckBox
 *============================================================================*/
const TQITEMCLASS QCheckBox::Meta = { "CheckBox", &QCheckBox::Paint, nullptr, &QCheckBox::Pointer, nullptr };

QCheckBox &QCheckBox::Create(QItem &Parent, const char *Text, boolean Checked)
{
    QCheckBox &c = QNew<QCheckBox>(Parent, &Meta);
    const TQSTYLE &s = S();
    c.P.Color = s.Primary;
    c.P.Text  = Text;
    const int32_t Th = QPainter::TextHeight(s.FontBody) + 4;
    c.SetSize(24 + ((Text != nullptr) ? 10 + QPainter::TextWidth(s.FontBody, Text) : 0),
              (Th > 28) ? Th : 28);
    c.Overdraw = 9;
    return c.Checked(Checked, false);
}

QCheckBox &QCheckBox::Checked(boolean c, boolean Animate)
{
    SetFlag(QF_CHECKED, c);
    if (Animate) QAnim::To(*this, P.Progress, c ? 256 : 0, c ? 260 : 160, c ? QE_OUT_CUBIC : QE_IN_CUBIC);
    else
    {
        QAnim::StopField(&P.Progress);
        P.Progress = static_cast<int16_t>(c ? 256 : 0);
        Update();
    }
    return *this;
}

void QCheckBox::Paint(QItem &Self, QPainter &G)
{
    QCheckBox &C = static_cast<QCheckBox &>(Self);
    const TQSTYLE &s = S();
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);
    const int32_t bx = 1, by = (Self.H - 22) / 2;
    const int32_t p  = Clamp256(C.P.Progress);

    if (C.P.Halo > 0) G.CircleQ6((bx + 11) << 6, (by + 11) << 6, (20 * C.P.Halo) >> 2, QWithAlpha(C.P.Color, 40));
    if (p < 256) G.Stroke(bx, by, 22, 22, 6, 2, QFade(s.TextDim, 255u - A255(p)));
    if (p > 0)   G.FillRound(bx, by, 22, 22, 6, QFade(C.P.Color, A255(p * 2)));

    if (p > 0)
    {
        /* Draw the tick on: A→B then B→C, Q6, total length ≈ 16.6 px. */
        const int32_t ax = (bx << 6) + 352, ay = (by << 6) + 736;
        const int32_t mx = (bx << 6) + 608, my = (by << 6) + 992;
        const int32_t ex = (bx << 6) + 1088, ey = (by << 6) + 480;
        const int32_t L1 = 362, L2 = 702, Len = ((L1 + L2) * p) >> 8;
        const QColor  Tc = QFade(s.OnPrimary, A255(p * 2));
        if (Len <= L1) G.LineQ6(ax, ay, ax + ((mx - ax) * Len) / L1, ay + ((my - ay) * Len) / L1, 160, Tc);
        else
        {
            G.LineQ6(ax, ay, mx, my, 160, Tc);
            const int32_t k = Len - L1;
            G.LineQ6(mx, my, mx + ((ex - mx) * k) / L2, my + ((ey - my) * k) / L2, 160, Tc);
        }
    }
    if (C.P.Text != nullptr)
        G.TextIn(34, 0, Self.W - 34, Self.H, C.P.Text, s.FontBody, s.Text, QA_LEFT | QA_VCENTER, true);
}

boolean QCheckBox::Pointer(QItem &Self, const TQPOINTER &E)
{
    QCheckBox &C = static_cast<QCheckBox &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::To(Self, C.P.Halo, 256, 120, QE_OUT_CUBIC);
        return true;
    case QP_RELEASE:
        QAnim::To(Self, C.P.Halo, 0, 260, QE_OUT_CUBIC);
        if (E.Inside)
        {
            C.Checked(!C.IsChecked(), true);
            C.EmitChanged();
            C.EmitClicked();
        }
        return true;
    case QP_CANCEL:
        QAnim::To(Self, C.P.Halo, 0, 260, QE_OUT_CUBIC);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QRadioButton
 *============================================================================*/
const TQITEMCLASS QRadioButton::Meta = { "RadioButton", &QRadioButton::Paint, nullptr, &QRadioButton::Pointer, nullptr };

QRadioButton &QRadioButton::Create(QItem &Parent, const char *Text, int32_t Group)
{
    QRadioButton &r = QNew<QRadioButton>(Parent, &Meta);
    const TQSTYLE &s = S();
    r.P.Color = s.Primary;
    r.P.Text  = Text;
    r.P.Group = static_cast<int16_t>(Group);
    const int32_t Th = QPainter::TextHeight(s.FontBody) + 4;
    r.SetSize(24 + ((Text != nullptr) ? 10 + QPainter::TextWidth(s.FontBody, Text) : 0),
              (Th > 28) ? Th : 28);
    r.Overdraw = 9;
    return r;
}

QRadioButton &QRadioButton::Checked(boolean c, boolean Animate)
{
    if (c && (ParentItem() != nullptr))
        for (QItem *o = ParentItem()->FirstChild(); o != nullptr; o = o->NextSibling())
            if ((o != this) && (o->Class == &Meta) && (static_cast<QRadioButton *>(o)->P.Group == P.Group) &&
                o->HasFlag(QF_CHECKED))
                static_cast<QRadioButton *>(o)->Checked(false, Animate);
    SetFlag(QF_CHECKED, c);
    if (Animate) QAnim::To(*this, P.Dot, c ? 256 : 0, c ? 320 : 160, c ? QE_OUT_BACK : QE_IN_CUBIC);
    else
    {
        QAnim::StopField(&P.Dot);
        P.Dot = static_cast<int16_t>(c ? 256 : 0);
        Update();
    }
    return *this;
}

void QRadioButton::Paint(QItem &Self, QPainter &G)
{
    QRadioButton &R = static_cast<QRadioButton &>(Self);
    const TQSTYLE &s = S();
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);
    const int32_t cx = 12, cy = Self.H / 2;
    if (R.P.Halo > 0) G.CircleQ6(cx << 6, cy << 6, (20 * R.P.Halo) >> 2, QWithAlpha(R.P.Color, 40));
    G.Ring(cx, cy, 11, 2, QMix(s.TextDim, R.P.Color, A255(Clamp256(R.P.Dot) * 2)));
    if (R.P.Dot > 0) G.CircleQ6(cx << 6, cy << 6, (6 * 64 * R.P.Dot) >> 8, R.P.Color);
    if (R.P.Text != nullptr)
        G.TextIn(34, 0, Self.W - 34, Self.H, R.P.Text, s.FontBody, s.Text, QA_LEFT | QA_VCENTER, true);
}

boolean QRadioButton::Pointer(QItem &Self, const TQPOINTER &E)
{
    QRadioButton &R = static_cast<QRadioButton &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::To(Self, R.P.Halo, 256, 120, QE_OUT_CUBIC);
        return true;
    case QP_RELEASE:
        QAnim::To(Self, R.P.Halo, 0, 260, QE_OUT_CUBIC);
        if (E.Inside && !R.IsChecked())
        {
            R.Checked(true, true);
            R.EmitChanged();
            R.EmitClicked();
        }
        return true;
    case QP_CANCEL:
        QAnim::To(Self, R.P.Halo, 0, 260, QE_OUT_CUBIC);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QSlider
 *============================================================================*/
const TQITEMCLASS QSlider::Meta = { "Slider", &QSlider::Paint, nullptr, &QSlider::Pointer, nullptr };
static const int32_t SLIDER_PAD = 12;

QSlider &QSlider::Create(QItem &Parent, int32_t Min, int32_t Max, int32_t Value)
{
    QSlider &s = QNew<QSlider>(Parent, &Meta);
    s.SetSize(200, 36);
    s.P.Color = S().Primary;
    s.P.Min = Min;
    s.P.Max = (Max > Min) ? Max : (Min + 1);
    s.Flags |= QF_DRAG_H;
    s.Overdraw = 6;
    return s.Value(Value, false);
}

QSlider &QSlider::Value(int32_t v, boolean Animate)
{
    v = QClamp<int32_t>(v, P.Min, P.Max);
    v = P.Min + ((v - P.Min + P.Step / 2) / P.Step) * P.Step;
    if (v > P.Max) v = P.Max;
    P.Value = v;
    const int32_t k = ((v - P.Min) * 4096) / (P.Max - P.Min);
    if (Animate) QAnim::To(*this, P.Knob, k, 200, QE_OUT_CUBIC);
    else
    {
        QAnim::StopField(&P.Knob);
        P.Knob = static_cast<int16_t>(k);
        Update();
    }
    return *this;
}

void QSlider::SetFromX(int32_t x, boolean Animate)
{
    const int32_t Span = (W - 2 * SLIDER_PAD > 0) ? (W - 2 * SLIDER_PAD) : 1;
    const int32_t Old  = P.Value;
    Value(P.Min + ((x - SLIDER_PAD) * (P.Max - P.Min) + Span / 2) / Span, Animate);
    if (P.Value != Old) EmitChanged();
}

void QSlider::Paint(QItem &Self, QPainter &G)
{
    QSlider &L = static_cast<QSlider &>(Self);
    const TQSTYLE &s = S();
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);
    const int32_t cy = Self.H / 2;
    const int32_t Span = Self.W - 2 * SLIDER_PAD;
    const int32_t kx6 = (SLIDER_PAD << 6) + ((Span << 6) * L.P.Knob >> 12);

    G.FillRound(SLIDER_PAD - 3, cy - 3, Span + 6, 6, 3, s.SurfaceHigh);
    const int32_t Aw = (kx6 >> 6) - SLIDER_PAD + 6;
    if (Aw > 0) G.FillGradient(SLIDER_PAD - 3, cy - 3, Aw, 6, 3, QLighter(L.P.Color, 90), L.P.Color, true);
    if (L.P.Halo > 0) G.CircleQ6(kx6, cy << 6, (17 * L.P.Halo) >> 2, QWithAlpha(L.P.Color, 50));
    G.CircleQ6(kx6, (cy << 6) + 48, 11 << 6, QWithAlpha(Q_BLACK, 60));
    G.CircleQ6(kx6, cy << 6, 10 << 6, L.P.Color);
    G.CircleQ6(kx6, cy << 6, 6 << 6, Q_WHITE);
}

boolean QSlider::Pointer(QItem &Self, const TQPOINTER &E)
{
    QSlider &L = static_cast<QSlider &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::To(Self, L.P.Halo, 256, 120, QE_OUT_CUBIC);
        L.SetFromX(E.X, true);
        return true;
    case QP_MOVE:
        L.SetFromX(E.X, false);
        return true;
    case QP_RELEASE:
    case QP_CANCEL:
        QAnim::To(Self, L.P.Halo, 0, 260, QE_OUT_CUBIC);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QSpinBox
 *============================================================================*/
const TQITEMCLASS QSpinBox::Meta = { "SpinBox", &QSpinBox::Paint, nullptr, &QSpinBox::Pointer, nullptr };

QSpinBox &QSpinBox::Create(QItem &Parent, int32_t Min, int32_t Max, int32_t Value)
{
    QSpinBox &b = QNew<QSpinBox>(Parent, &Meta);
    b.SetSize(150, 44);
    b.P.Min = Min;
    b.P.Max = (Max > Min) ? Max : Min;
    return b.Value(Value);
}

QSpinBox &QSpinBox::Value(int32_t v)
{
    P.Value = QClamp<int32_t>(v, P.Min, P.Max);
    Update();
    return *this;
}

void QSpinBox::StepBy(int32_t Dir)
{
    int32_t v = P.Value + Dir * P.Step;
    if (P.Wrap)
    {
        if (v > P.Max) v = P.Min;
        if (v < P.Min) v = P.Max;
    }
    v = QClamp<int32_t>(v, P.Min, P.Max);
    if (v == P.Value) return;
    P.Value = v;
    QAnim::FromTo(*this, P.Bump, (Dir > 0) ? 12 : -12, 0, 200, QE_OUT_CUBIC);
    Update();
    EmitChanged();
}

void QSpinBox::RepeatCb(void *Ctx)
{
    QSpinBox *b = static_cast<QSpinBox *>(Ctx);
    if (b->P.Side != 0) b->StepBy(b->P.Side);
}

void QSpinBox::Paint(QItem &Self, QPainter &G)
{
    QSpinBox &B = static_cast<QSpinBox &>(Self);
    const TQSTYLE &s = S();
    const int32_t h = Self.H, w = Self.W, r = h / 2 - 4;
    G.FillRound(0, 0, w, h, h / 2, s.SurfaceHigh);

    const boolean CanDec = B.P.Wrap || (B.P.Value > B.P.Min);
    const boolean CanInc = B.P.Wrap || (B.P.Value < B.P.Max);
    G.Circle(h / 2, h / 2, r, (B.P.Side < 0) ? s.Primary : s.Surface);
    G.Circle(w - h / 2, h / 2, r, (B.P.Side > 0) ? s.Primary : s.Surface);
    G.Icon(QI_MINUS, h / 2, h / 2, 18, (B.P.Side < 0) ? s.OnPrimary : (CanDec ? s.Text : s.Outline));
    G.Icon(QI_PLUS, w - h / 2, h / 2, 18, (B.P.Side > 0) ? s.OnPrimary : (CanInc ? s.Text : s.Outline));

    char Buf[24];
    const int32_t n = QItoa(B.P.Value, Buf);
    CopyText(Buf + n, sizeof(Buf) - static_cast<uint32_t>(n), B.P.Suffix);
    const uint32_t Fade = 255u - static_cast<uint32_t>(QAbs<int32_t>(B.P.Bump) * 12);
    G.ClipToLocal(QMakeRect(h, 0, w - 2 * h, h));
    G.TextIn(h, B.P.Bump, w - 2 * h, h, Buf, s.FontTitle, QFade(s.Text, Fade), QA_CENTER, false);
}

boolean QSpinBox::Pointer(QItem &Self, const TQPOINTER &E)
{
    QSpinBox &B = static_cast<QSpinBox &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        B.P.Side = static_cast<int8_t>((E.X < Self.W / 2) ? -1 : 1);
        B.StepBy(B.P.Side);
        Self.Update();
        return true;
    case QP_LONGPRESS:
        QAnim::Stop(B.Repeat);
        B.Repeat = QAnim::Sequential()
                   .Add(QAnim::Pause(85))
                   .Add(QAnim::Call(&QSpinBox::RepeatCb, &B))
                   .Loops(QA_INFINITE).Start();
        return true;
    case QP_RELEASE:
    case QP_CANCEL:
        QAnim::Stop(B.Repeat);
        B.Repeat = 0;
        B.P.Side = 0;
        Self.Update();
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QDial
 *============================================================================*/
const TQITEMCLASS QDial::Meta = { "Dial", &QDial::Paint, nullptr, &QDial::Pointer, nullptr };
static const int32_t DIAL_START = (225 * QANG_TURN) / 360;      /* 7:30 o'clock */
static const int32_t DIAL_SWEEP = (270 * QANG_TURN) / 360;

QDial &QDial::Create(QItem &Parent, int32_t Min, int32_t Max, int32_t Value)
{
    QDial &d = QNew<QDial>(Parent, &Meta);
    d.SetSize(140, 140);
    d.P.Color = S().Primary;
    d.P.Min = Min;
    d.P.Max = (Max > Min) ? Max : (Min + 1);
    d.Flags |= QF_DRAG_H | QF_DRAG_V;
    return d.Value(Value, false);
}

QDial &QDial::Value(int32_t v, boolean Animate)
{
    P.Value = QClamp<int32_t>(v, P.Min, P.Max);
    const int32_t k = ((P.Value - P.Min) * 4096) / (P.Max - P.Min);
    if (Animate) QAnim::To(*this, P.Shown, k, 450, QE_OUT_CUBIC);
    else
    {
        QAnim::StopField(&P.Shown);
        P.Shown = static_cast<int16_t>(k);
        Update();
    }
    return *this;
}

void QDial::Paint(QItem &Self, QPainter &G)
{
    QDial &D = static_cast<QDial &>(Self);
    const TQSTYLE &s = S();
    const int32_t cx = Self.W / 2, cy = Self.H / 2;
    const int32_t Th = D.P.Thickness;
    const int32_t R  = ((Self.W < Self.H) ? Self.W : Self.H) / 2 - Th / 2 - 4;

    G.ArcBin(cx, cy, R, Th, DIAL_START, DIAL_SWEEP, s.SurfaceHigh);
    if (D.P.Ticks > 1)
        for (int32_t i = 0; i <= D.P.Ticks; ++i)
        {
            const int32_t a = DIAL_START + (DIAL_SWEEP * i) / D.P.Ticks;
            const int32_t sn = QSin(a), cs = QCos(a);
            const int32_t r0 = (R - Th / 2 - 9) << 6, r1 = (R - Th / 2 - 4) << 6;
            G.LineQ6((cx << 6) + ((r0 * sn) >> 14), (cy << 6) - ((r0 * cs) >> 14),
                     (cx << 6) + ((r1 * sn) >> 14), (cy << 6) - ((r1 * cs) >> 14), 128, s.Outline);
        }
    const int32_t Span = (DIAL_SWEEP * D.P.Shown) >> 12;
    if (Span > 0) G.ArcBin(cx, cy, R, Th, DIAL_START, Span, D.P.Color);

    /* Knob at the end of the value arc. */
    const int32_t a  = DIAL_START + Span;
    const int32_t kx = (cx << 6) + (((R << 6) * QSin(a)) >> 14);
    const int32_t ky = (cy << 6) - (((R << 6) * QCos(a)) >> 14);
    G.CircleQ6(kx, ky + 48, ((Th / 2) + 4) << 6, QWithAlpha(Q_BLACK, 60));
    G.CircleQ6(kx, ky, ((Th / 2) + 3) << 6, Q_WHITE);
    G.CircleQ6(kx, ky, ((Th / 2) - 1) << 6, D.P.Color);

    char Buf[24];
    const int32_t n = QItoa(D.P.Value, Buf);
    CopyText(Buf + n, sizeof(Buf) - static_cast<uint32_t>(n), D.P.Suffix);
    G.TextIn(0, 0, Self.W, Self.H, Buf, s.FontDisplay, s.Text, QA_CENTER, false);
}

boolean QDial::Pointer(QItem &Self, const TQPOINTER &E)
{
    QDial &D = static_cast<QDial &>(Self);
    if (!D.P.Interactive) return false;
    if ((E.Type == QP_PRESS) || (E.Type == QP_MOVE))
    {
        int32_t Rel = (QAngleOf(E.X - Self.W / 2, E.Y - Self.H / 2) - DIAL_START) & (QANG_TURN - 1);
        if (Rel > DIAL_SWEEP) Rel = (Rel > DIAL_SWEEP + (QANG_TURN - DIAL_SWEEP) / 2) ? 0 : DIAL_SWEEP;
        const int32_t v = D.P.Min + (Rel * (D.P.Max - D.P.Min) + DIAL_SWEEP / 2) / DIAL_SWEEP;
        const boolean Changed = (v != D.P.Value);
        D.Value(v, E.Type == QP_PRESS);
        if (Changed) D.EmitChanged();
    }
    return true;
}

/*============================================================================
 * QProgressBar
 *============================================================================*/
const TQITEMCLASS QProgressBar::Meta = { "ProgressBar", &QProgressBar::Paint, nullptr, nullptr, nullptr };

QProgressBar &QProgressBar::Create(QItem &Parent, int32_t Value)
{
    QProgressBar &b = QNew<QProgressBar>(Parent, &Meta);
    b.SetSize(200, 8);
    b.P.Color = S().Primary;
    b.P.Track = S().SurfaceHigh;
    return b.Value(Value, false);
}

QProgressBar &QProgressBar::Value(int32_t v, boolean Animate)
{
    v = QClamp<int32_t>(v, 0, 1000);
    if (Animate) QAnim::To(*this, P.Value, v, 450, QE_OUT_CUBIC);
    else
    {
        QAnim::StopField(&P.Value);
        P.Value = static_cast<int16_t>(v);
        Update();
    }
    return *this;
}

QProgressBar &QProgressBar::Indeterminate(boolean i)
{
    P.Indeterminate = i;
    Restart();
    return *this;
}

QProgressBar &QProgressBar::Shimmer(boolean s)
{
    P.Shimmer = s;
    Restart();
    return *this;
}

void QProgressBar::Restart()
{
    QAnim::Stop(Loop);
    Loop = 0;
    if (P.Indeterminate || P.Shimmer)
        Loop = QAnim::Prop(*this, P.Phase).From(0).To(4096).Duration(P.Indeterminate ? 1500 : 1900)
               .Easing(QE_LINEAR).Loops(QA_INFINITE).Start();
    Update();
}

void QProgressBar::Paint(QItem &Self, QPainter &G)
{
    QProgressBar &B = static_cast<QProgressBar &>(Self);
    const int32_t w = Self.W, h = Self.H, r = h / 2;
    G.FillRound(0, 0, w, h, r, B.P.Track);

    if (B.P.Indeterminate)
    {
        const int32_t Seg = (w * 2) / 5;
        const int32_t x = -Seg + (((w + Seg) * QEase(QE_INOUT_CUBIC, B.P.Phase)) >> 12);
        G.ClipToLocal(QMakeRect(0, 0, w, h));
        G.FillGradient(x, 0, Seg, h, r, QLighter(B.P.Color, 90), B.P.Color, true);
        return;
    }
    const int32_t Fw = (w * B.P.Value) / 1000;
    if (Fw <= 0) return;
    G.FillGradient(0, 0, (Fw > h) ? Fw : h, h, r, QLighter(B.P.Color, 90), B.P.Color, true);
    if (B.P.Shimmer)
    {
        /* A soft light band sweeping across the filled part. */
        static const uint8_t Band[7] = { 18, 40, 64, 80, 64, 40, 18 };
        const int32_t bx = -28 + (((Fw + 56) * B.P.Phase) >> 12);
        G.ClipToLocal(QMakeRect(0, 0, Fw, h));
        for (int32_t i = 0; i < 7; ++i) G.FillRect(bx + i * 4, 0, 4, h, QWithAlpha(Q_WHITE, Band[i]));
    }
}

/*============================================================================
 * QProgressRing / QBusyIndicator
 *============================================================================*/
const TQITEMCLASS QProgressRing::Meta = { "ProgressRing", &QProgressRing::Paint, nullptr, nullptr, nullptr };

QProgressRing &QProgressRing::Create(QItem &Parent, int32_t Value)
{
    QProgressRing &r = QNew<QProgressRing>(Parent, &Meta);
    r.SetSize(96, 96);
    r.P.Color = S().Primary;
    r.P.Track = S().SurfaceHigh;
    return r.Value(Value, false);
}

QProgressRing &QProgressRing::Value(int32_t v, boolean Animate)
{
    v = QClamp<int32_t>(v, 0, 1000);
    if (Animate) QAnim::To(*this, P.Value, v, 600, QE_OUT_CUBIC);
    else
    {
        QAnim::StopField(&P.Value);
        P.Value = static_cast<int16_t>(v);
        Update();
    }
    return *this;
}

void QProgressRing::Paint(QItem &Self, QPainter &G)
{
    QProgressRing &R = static_cast<QProgressRing &>(Self);
    const int32_t cx = Self.W / 2, cy = Self.H / 2, Th = R.P.Thickness;
    const int32_t Rm = ((Self.W < Self.H) ? Self.W : Self.H) / 2 - Th / 2 - 1;
    G.Ring(cx, cy, Rm + Th / 2, Th, R.P.Track);
    const int32_t Span = (QANG_TURN * R.P.Value) / 1000;
    if (Span > 0) G.ArcBin(cx, cy, Rm, Th, 0, Span, R.P.Color);
    if (R.P.ShowText)
    {
        char Buf[8];
        const int32_t n = QItoa((R.P.Value + 5) / 10, Buf);
        Buf[n] = '%';
        Buf[n + 1] = 0;
        G.TextIn(0, 0, Self.W, Self.H, Buf, S().FontTitle, S().Text, QA_CENTER, false);
    }
}

const TQITEMCLASS QBusyIndicator::Meta = { "BusyIndicator", &QBusyIndicator::Paint, nullptr, nullptr, nullptr };

QBusyIndicator &QBusyIndicator::Create(QItem &Parent, int32_t Size)
{
    QBusyIndicator &b = QNew<QBusyIndicator>(Parent, &Meta);
    b.SetSize(Size, Size);
    b.P.Color = S().Primary;
    b.P.Thickness = static_cast<int16_t>((Size / 10 > 3) ? Size / 10 : 3);
    return b.Running(true);
}

QBusyIndicator &QBusyIndicator::Running(boolean r)
{
    QAnim::Stop(Loop);
    Loop = 0;
    if (r) Loop = QAnim::Prop(*this, P.Phase).From(0).To(4096).Duration(2000)
                  .Easing(QE_LINEAR).Loops(QA_INFINITE).Start();
    SetShown(r);
    return *this;
}

void QBusyIndicator::Paint(QItem &Self, QPainter &G)
{
    QBusyIndicator &B = static_cast<QBusyIndicator &>(Self);
    const int32_t cx = Self.W / 2, cy = Self.H / 2, Th = B.P.Thickness;
    const int32_t R  = ((Self.W < Self.H) ? Self.W : Self.H) / 2 - Th / 2 - 1;
    const int32_t Base = (B.P.Phase * QANG_TURN) >> 12;                 /* 1 turn  */
    const int32_t Wave = (16384 - QCos(2 * Base)) >> 1;                  /* 0..1 Q14 */
    const int32_t Span = QDEG(24) + ((QDEG(250) * Wave) >> 14);
    G.ArcBin(cx, cy, R, Th, 2 * Base - Span / 2, Span, B.P.Color);
}

/*============================================================================
 * QPageIndicator
 *============================================================================*/
const TQITEMCLASS QPageIndicator::Meta = { "PageIndicator", &QPageIndicator::Paint, nullptr, &QPageIndicator::Pointer, nullptr };
static const int32_t PI_STEP = 15;

QPageIndicator &QPageIndicator::Create(QItem &Parent, int32_t Count)
{
    QPageIndicator &p = QNew<QPageIndicator>(Parent, &Meta);
    p.P.Count    = static_cast<int16_t>((Count > 0) ? Count : 1);
    p.P.Active   = S().Primary;
    p.P.Inactive = S().Outline;
    p.SetSize(18 + (p.P.Count - 1) * PI_STEP, 14);
    return p;
}

QPageIndicator &QPageIndicator::Current(int32_t i, boolean Animate)
{
    i = QClamp<int32_t>(i, 0, P.Count - 1);
    if (Animate) QAnim::Spring(*this, P.PosQ8, i * 256, 300, 30);
    else
    {
        QAnim::StopField(&P.PosQ8);
        P.PosQ8 = static_cast<int16_t>(i * 256);
        Update();
    }
    return *this;
}

void QPageIndicator::Paint(QItem &Self, QPainter &G)
{
    QPageIndicator &I = static_cast<QPageIndicator &>(Self);
    const int32_t cy6 = (Self.H << 6) / 2;
    for (int32_t i = 0; i < I.P.Count; ++i)
        G.CircleQ6((9 + i * PI_STEP) << 6, cy6, 224, I.P.Inactive);
    const int32_t cx6 = (9 << 6) + ((PI_STEP << 6) * I.P.PosQ8 >> 8);
    G.LineQ6(cx6 - 352, cy6, cx6 + 352, cy6, 448, I.P.Active);
}

boolean QPageIndicator::Pointer(QItem &Self, const TQPOINTER &E)
{
    QPageIndicator &I = static_cast<QPageIndicator &>(Self);
    if ((E.Type == QP_RELEASE) && E.Inside)
    {
        const int32_t i = QClamp<int32_t>((E.X - 9 + PI_STEP / 2) / PI_STEP, 0, I.P.Count - 1);
        if (i != I.CurrentIndex())
        {
            I.Current(i, true);
            I.EmitChanged();
        }
    }
    return true;
}

/*============================================================================
 * QTabBar
 *============================================================================*/
const TQITEMCLASS QTabBar::Meta = { "TabBar", &QTabBar::Paint, nullptr, &QTabBar::Pointer, nullptr };

QTabBar &QTabBar::Create(QItem &Parent, const char *Tabs)
{
    QTabBar &t = QNew<QTabBar>(Parent, &Meta);
    const TQSTYLE &s = S();
    CopyText(t.Buf, sizeof(t.Buf), Tabs);
    t.Count = 0;
    t.Start[t.Count++] = 0;
    for (uint32_t i = 0; t.Buf[i] && (t.Count < QTAB_MAX); ++i)
        if (t.Buf[i] == '|')
        {
            t.Buf[i] = 0;
            t.Start[t.Count++] = static_cast<uint8_t>(i + 1);
        }
    t.P.Track = s.SurfaceHigh;
    t.P.Indicator = s.Primary;
    t.P.Text = s.TextDim;
    t.P.TextOn = s.OnPrimary;
    t.Overdraw = 0;
    t.SetSize(220, 40);
    return t.Current(0, false);
}

QTabBar &QTabBar::Current(int32_t i, boolean Animate)
{
    i = QClamp<int32_t>(i, 0, Count - 1);
    P.Current = static_cast<int16_t>(i);
    const int32_t Sw = (W - 8) / ((Count > 0) ? Count : 1);
    if (Animate) QAnim::Spring(*this, P.IndX, 4 + i * Sw, 420, 34);
    else
    {
        QAnim::StopField(&P.IndX);
        P.IndX = static_cast<int16_t>(4 + i * Sw);
        Update();
    }
    return *this;
}

void QTabBar::Paint(QItem &Self, QPainter &G)
{
    QTabBar &T = static_cast<QTabBar &>(Self);
    const TQSTYLE &s = S();
    const int32_t h = Self.H, Sw = (Self.W - 8) / ((T.Count > 0) ? T.Count : 1);
    G.FillRound(0, 0, Self.W, h, h / 2, T.P.Track);
    G.Shadow(T.P.IndX, 4, Sw, h - 8, (h - 8) / 2, 4, 1, QWithAlpha(Q_BLACK, 70));
    G.FillGradient(T.P.IndX, 4, Sw, h - 8, (h - 8) / 2, QLighter(T.P.Indicator, 70), T.P.Indicator);
    for (int32_t i = 0; i < T.Count; ++i)
    {
        const int32_t x = 4 + i * Sw;
        const int32_t Ov = QClamp<int32_t>(Sw - QAbs<int32_t>(T.P.IndX - x), 0, Sw);
        const QColor  c  = QMix(T.P.Text, T.P.TextOn, static_cast<uint32_t>((Ov * 255) / ((Sw > 0) ? Sw : 1)));
        G.TextIn(x, 0, Sw, h, &T.Buf[T.Start[i]], s.FontBody, c, QA_CENTER, true);
    }
}

boolean QTabBar::Pointer(QItem &Self, const TQPOINTER &E)
{
    QTabBar &T = static_cast<QTabBar &>(Self);
    if ((E.Type == QP_RELEASE) && E.Inside)
    {
        const int32_t Sw = (Self.W - 8) / ((T.Count > 0) ? T.Count : 1);
        const int32_t i  = QClamp<int32_t>((E.X - 4) / ((Sw > 0) ? Sw : 1), 0, T.Count - 1);
        if (i != T.P.Current)
        {
            T.Current(i, true);
            T.EmitChanged();
        }
    }
    return true;
}

/*============================================================================
 * QHoldButton
 *============================================================================*/
const TQITEMCLASS QHoldButton::Meta = { "HoldButton", &QHoldButton::Paint, nullptr, &QHoldButton::Pointer, nullptr };

QHoldButton &QHoldButton::Create(QItem &Parent, const char *Text, uint32_t Icon)
{
    QHoldButton &b = QNew<QHoldButton>(Parent, &Meta);
    b.SetSize(160, 46);
    CopyText(b.Buf, sizeof(b.Buf), Text);
    b.P.Icon = static_cast<uint8_t>(Icon);
    b.Overdraw = 2;
    return b.Accent(S().Primary);
}

QHoldButton &QHoldButton::Text(const char *s)
{
    CopyText(Buf, sizeof(Buf), s);
    Update();
    return *this;
}

QHoldButton &QHoldButton::Accent(QColor c)
{
    const TQSTYLE &s = S();
    P.Accent   = c;
    P.OnAccent = Q_WHITE;
    P.Track    = QMix(s.Surface, c, 55);
    P.Fg       = QMix(s.Text, c, 120);
    Update();
    return *this;
}

void QHoldButton::DoneCb(void *Ctx)
{
    QHoldButton &B = *static_cast<QHoldButton *>(Ctx);
    if (!B.Armed) return;
    B.Armed = false;
    B.Fill  = 0;
    QAnim::FromTo(B, B.P.Flash, 256, 0, 450, QE_OUT_CUBIC);
    QAnim::Prop(B, B.P.Progress).To(0).Delay(380).Duration(320).Easing(QE_OUT_CUBIC).Start();
    B.EmitClicked();                                    /* last: may navigate */
}

void QHoldButton::Paint(QItem &Self, QPainter &G)
{
    QHoldButton &B = static_cast<QHoldButton &>(Self);
    const TQSTYLE &s = S();
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);
    const QRect r = Self.ScaledRect();
    const int32_t Rad = r.h / 2;
    const BFC_FONT *f = s.FontBody;

    int32_t Tw = QPainter::TextWidth(f, B.Buf);
    boolean HasIcon = B.P.Icon != QI_NONE;
    if (HasIcon && (Tw + 28 > r.w - 12)) HasIcon = false;     /* drop icon if tight */
    if (Tw > r.w - 12) Tw = r.w - 12;
    const int32_t Total = (HasIcon ? 28 : 0) + Tw;
    const int32_t x0 = r.x + (r.w - Total) / 2;
    auto Content = [&](QColor c)
    {
        int32_t x = x0;
        if (HasIcon)
        {
            G.Icon(B.P.Icon, x + 10, r.y + r.h / 2, 20, c);
            x += 28;
        }
        G.TextIn(x, r.y, Tw, r.h, B.Buf, f, c, QA_LEFT | QA_VCENTER, true);
    };

    G.FillRound(r.x, r.y, r.w, r.h, Rad, B.P.Track);
    Content(B.P.Fg);
    const int32_t Fw = (r.w * QClamp<int32_t>(B.P.Progress, 0, 4096)) >> 12;
    if (Fw > 0)
    {
        /* The fill sweeps in from the left; the label is redrawn inside it in
         * the on-accent colour, so the text "changes colour" as it fills. */
        const QRect Saved = G.Clip();
        G.ClipToLocal(QMakeRect(r.x, r.y, Fw, r.h));
        G.FillGradient(r.x, r.y, r.w, r.h, Rad, QLighter(B.P.Accent, 70), B.P.Accent, true);
        Content(B.P.OnAccent);
        G.SetClip(Saved);
    }
    if (B.P.Flash > 0) G.FillRound(r.x, r.y, r.w, r.h, Rad, QWithAlpha(Q_WHITE, (A255(B.P.Flash) * 150u) >> 8));
}

boolean QHoldButton::Pointer(QItem &Self, const TQPOINTER &E)
{
    QHoldButton &B = static_cast<QHoldButton &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
    {
        B.Armed   = true;
        B.PressMs = QEngine::NowMs();
        QAnim::Stop(B.Fill);
        const uint32_t Left = static_cast<uint32_t>(4096 - QClamp<int32_t>(B.P.Progress, 0, 4096));
        const uint32_t Ms   = (B.P.HoldMs * Left) >> 12;
        B.Fill = QAnim::Prop(Self, B.P.Progress).To(4096).Duration((Ms > 0) ? Ms : 1).Easing(QE_LINEAR)
                 .OnFinished(&QHoldButton::DoneCb, &B).Start();
        QAnim::To(Self, Self.ScaleQ8, 247, 110, QE_OUT_CUBIC);
        return true;
    }
    case QP_RELEASE:
    case QP_CANCEL:
        QAnim::To(Self, Self.ScaleQ8, 256, 280, QE_OUT_BACK);
        if (B.Armed)
        {
            B.Armed = false;
            QAnim::Stop(B.Fill);
            B.Fill = 0;
            QAnim::To(Self, B.P.Progress, 0, 300, QE_OUT_CUBIC);
            if ((E.Type == QP_RELEASE) && E.Inside && (B.Short != nullptr) &&
                ((QEngine::NowMs() - B.PressMs) < 300u))
                B.Short(B);
        }
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QDPad
 *============================================================================*/
const TQITEMCLASS QDPad::Meta = { "DPad", &QDPad::Paint, nullptr, &QDPad::Pointer, nullptr };

QDPad &QDPad::Create(QItem &Parent, int32_t Size)
{
    QDPad &d = QNew<QDPad>(Parent, &Meta);
    d.SetSize(Size, Size);
    d.Flags |= QF_DRAG_H | QF_DRAG_V;                 /* keeps swipes: touchpad */
    d.Overdraw = 9;
    d.P.Accent = S().Primary;
    return d;
}

uint32_t QDPad::ZoneAt(int32_t x, int32_t y) const
{
    const int32_t R  = ((W < H) ? W : H) / 2 - 2;
    const int32_t dx = x - W / 2, dy = y - H / 2;
    const int32_t d2 = dx * dx + dy * dy;
    if (d2 > R * R) return QDK_NONE;
    const int32_t Ri = (R * 36) / 100;
    if (d2 <= Ri * Ri) return QDK_OK;
    return QDK_UP + (static_cast<uint32_t>((QAngleOf(dx, dy) + QANG_TURN / 8) & (QANG_TURN - 1)) >> 8);
}

void QDPad::Fire(uint32_t k)
{
    Key    = static_cast<uint8_t>(k);
    P.Zone = static_cast<uint8_t>(k);
    Update();
    EmitClicked();
}

void QDPad::RepeatCb(void *Ctx)
{
    QDPad *d = static_cast<QDPad *>(Ctx);
    if ((d->P.Zone >= QDK_UP) && (d->P.Zone <= QDK_LEFT)) d->Fire(d->P.Zone);
}

void QDPad::Paint(QItem &Self, QPainter &G)
{
    QDPad &D = static_cast<QDPad &>(Self);
    const TQSTYLE &s = S();
    const int32_t cx = Self.W / 2, cy = Self.H / 2;
    const int32_t R  = ((Self.W < Self.H) ? Self.W : Self.H) / 2 - 2;
    const int32_t Rm = (R * 66) / 100, Ri = (R * 36) / 100;
    const uint32_t A = A255(D.P.Glow);
    static const uint8_t Arrow[4] = { QI_CHEVRON_UP, QI_CHEVRON_RIGHT, QI_CHEVRON_DOWN, QI_CHEVRON_LEFT };

    G.Shadow(cx - R, cy - R, 2 * R, 2 * R, R, 7, 2, s.Shadow);
    G.FillGradient(cx - R, cy - R, 2 * R, 2 * R, R, QLighter(s.Surface, 28), s.Surface);
    G.Ring(cx, cy, R, 1, QWithAlpha(s.Outline, 170));

    for (int32_t k = 0; k < 4; ++k)
    {
        const int32_t a  = k * (QANG_TURN / 4);
        const int32_t px = (cx << 6) + (((Rm << 6) * QSin(a)) >> 14);
        const int32_t py = (cy << 6) - (((Rm << 6) * QCos(a)) >> 14);
        const boolean On = (D.P.Zone == QDK_UP + k) && (A > 0);
        if (On) G.CircleQ6(px, py, ((R * 30) / 100) << 6, QWithAlpha(D.P.Accent, (A * 80u) / 255u));
        G.Icon(Arrow[k], px >> 6, py >> 6, 22, On ? D.P.Accent : s.TextDim);
    }
    const boolean OkOn = (D.P.Zone == QDK_OK) && (A > 0);
    G.Circle(cx, cy, Ri, QMix(QMix(s.Surface, D.P.Accent, 70), D.P.Accent, OkOn ? A : 0u));
    G.Gloss(cx - Ri, cy - Ri, 2 * Ri, 2 * Ri, Ri, 40);
    G.TextIn(cx - Ri, cy - Ri, 2 * Ri, 2 * Ri, "OK", s.FontBody,
             OkOn ? Q_WHITE : QMix(s.Text, D.P.Accent, 140), QA_CENTER, false);
}

boolean QDPad::Pointer(QItem &Self, const TQPOINTER &E)
{
    QDPad &D = static_cast<QDPad &>(Self);
    const int32_t Step = 28;
    switch (E.Type)
    {
    case QP_PRESS:
    {
        const uint32_t z = D.ZoneAt(E.X, E.Y);
        if (z == QDK_NONE) return false;
        D.AccX = D.AccY = 0;
        QAnim::To(Self, D.P.Glow, 256, 80, QE_OUT_CUBIC);
        D.Fire(z);
        return true;
    }
    case QP_LONGPRESS:
        if ((D.P.Zone >= QDK_UP) && (D.P.Zone <= QDK_LEFT))
        {
            QAnim::Stop(D.Repeat);
            D.Repeat = QAnim::Sequential().Add(QAnim::Pause(110))
                       .Add(QAnim::Call(&QDPad::RepeatCb, &D)).Loops(QA_INFINITE).Start();
        }
        return true;
    case QP_MOVE:
        if (E.Dragged)
        {
            QAnim::Stop(D.Repeat);
            D.Repeat = 0;
            /* Touchpad: one step per Step px along the dominant axis. */
            const int32_t rx = E.Dx - D.AccX, ry = E.Dy - D.AccY;
            if (QAbs(rx) >= QAbs(ry))
            {
                while (E.Dx - D.AccX >=  Step) { D.AccX = static_cast<int16_t>(D.AccX + Step); D.Fire(QDK_RIGHT); }
                while (E.Dx - D.AccX <= -Step) { D.AccX = static_cast<int16_t>(D.AccX - Step); D.Fire(QDK_LEFT); }
            }
            else
            {
                while (E.Dy - D.AccY >=  Step) { D.AccY = static_cast<int16_t>(D.AccY + Step); D.Fire(QDK_DOWN); }
                while (E.Dy - D.AccY <= -Step) { D.AccY = static_cast<int16_t>(D.AccY - Step); D.Fire(QDK_UP); }
            }
        }
        return true;
    case QP_RELEASE:
    case QP_CANCEL:
        QAnim::Stop(D.Repeat);
        D.Repeat = 0;
        QAnim::To(Self, D.P.Glow, 0, 260, QE_OUT_CUBIC);
        return true;
    default:
        return true;
    }
}
