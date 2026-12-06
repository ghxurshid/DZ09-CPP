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
 * Quick views & popups — see qviews.h.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "qviews.h"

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

    /* Rubber band: full travel inside [Lo, Hi], one third beyond. */
    int32_t Rubber(int32_t v, int32_t Lo, int32_t Hi)
    {
        if (v > Hi) return Hi + (v - Hi) / 3;
        if (v < Lo) return Lo + (v - Lo) / 3;
        return v;
    }
}

/*============================================================================
 * QListItem
 *============================================================================*/
const TQITEMCLASS QListItem::Meta = { "ListItem", &QListItem::Paint, nullptr, &QListItem::Pointer, nullptr };

QListItem &QListItem::Create(QItem &Parent, const char *Title, const char *Subtitle)
{
    QListItem &i = QNew<QListItem>(Parent, &Meta);
    CopyText(i.TitleBuf, sizeof(i.TitleBuf), Title);
    CopyText(i.SubBuf, sizeof(i.SubBuf), Subtitle);
    const int32_t Fh = QPainter::TextHeight(S().FontBody);
    i.SetSize(Parent.W, (Subtitle != nullptr) ? (2 * Fh + 18) : (Fh + 26));
    return i;
}

QListItem &QListItem::Icon(uint32_t Id, QColor Tint)
{
    P.Icon = static_cast<uint8_t>(Id);
    P.Tint = (Tint != 0) ? Tint : S().Primary;
    Update();
    return *this;
}

QListItem &QListItem::Value(const char *s)
{
    CopyText(ValBuf, sizeof(ValBuf), s);
    P.Trail = QLT_VALUE;
    Update();
    return *this;
}

QListItem &QListItem::Checked(boolean c, boolean Animate)
{
    if (c && (P.Trail == QLT_RADIO) && (ParentItem() != nullptr))
        for (QItem *o = ParentItem()->FirstChild(); o != nullptr; o = o->NextSibling())
            if ((o != this) && (o->Class == &Meta) && (static_cast<QListItem *>(o)->P.Trail == QLT_RADIO) &&
                o->HasFlag(QF_CHECKED))
                static_cast<QListItem *>(o)->Checked(false, Animate);
    SetFlag(QF_CHECKED, c);
    const int32_t T = c ? 256 : 0;
    if (!Animate)
    {
        QAnim::StopField(&P.Toggle);
        P.Toggle = static_cast<int16_t>(T);
        Update();
    }
    else if (P.Trail == QLT_SWITCH) QAnim::Spring(*this, P.Toggle, T, 520, 34);
    else QAnim::To(*this, P.Toggle, T, c ? 300 : 160, c ? QE_OUT_BACK : QE_IN_CUBIC);
    return *this;
}

void QListItem::Paint(QItem &Self, QPainter &G)
{
    QListItem &I = static_cast<QListItem &>(Self);
    const TQSTYLE &s = S();
    const int32_t w = Self.W, h = Self.H, cy = h / 2;
    if (!Self.IsActive()) G.SetOpacity((G.GetOpacity() * 97u) >> 8);

    QFeedback::Paint(G, I.P.Ripple, Self.LocalRect(), 0, s.StateLayer);

    int32_t x = 14;
    if (I.P.Icon != QI_NONE)
    {
        G.Circle(x + 18, cy, 18, QWithAlpha(I.P.Tint, 46));
        G.Icon(I.P.Icon, x + 18, cy, 20, I.P.Tint);
        x += 36 + 12;
    }

    int32_t Right = w - 14;
    const int32_t t = Clamp256(I.P.Toggle);
    switch (I.P.Trail)
    {
    case QLT_CHEVRON:
        G.Icon(QI_CHEVRON_RIGHT, Right - 9, cy, 18, s.TextDim);
        Right -= 26;
        break;
    case QLT_SWITCH:
    {
        const int32_t tw = 44, th = 26, tx = Right - tw, ty = (h - th) / 2;
        G.FillRound(tx, ty, tw, th, th / 2, QMix(s.SurfaceHigh, s.Primary, A255(t)));
        if (t < 256) G.Stroke(tx, ty, tw, th, th / 2, 2, QFade(s.Outline, 255u - A255(t)));
        const int32_t cx6 = ((tx + th / 2) << 6) + ((((tw - th) << 6) * I.P.Toggle) >> 8);
        G.CircleQ6(cx6, cy << 6, (7 << 6) + ((3 << 6) * t >> 8), QMix(s.TextDim, s.OnPrimary, A255(t)));
        Right -= tw + 10;
        break;
    }
    case QLT_CHECK:
        if (t > 0) G.Icon(QI_CHECK, Right - 11, cy, 22, QFade(s.Primary, A255(t)));
        Right -= 30;
        break;
    case QLT_RADIO:
        G.Ring(Right - 11, cy, 10, 2, QMix(s.TextDim, s.Primary, A255(t * 2)));
        if (I.P.Toggle > 0) G.CircleQ6((Right - 11) << 6, cy << 6, (5 * 64 * I.P.Toggle) >> 8, s.Primary);
        Right -= 30;
        break;
    case QLT_VALUE:
    {
        const int32_t vw = QPainter::TextWidth(s.FontSmall, I.ValBuf);
        G.TextIn(Right - vw, 0, vw, h, I.ValBuf, s.FontSmall, s.TextDim, QA_RIGHT | QA_VCENTER, false);
        Right -= vw + 8;
        break;
    }
    default:
        break;
    }

    const int32_t Avail = Right - x;
    const int32_t Fh = QPainter::TextHeight(s.FontBody);
    if (I.SubBuf[0])
    {
        G.TextIn(x, cy - Fh - 1, Avail, Fh, I.TitleBuf, s.FontBody, s.Text, QA_LEFT | QA_TOP, true);
        G.TextIn(x, cy + 1, Avail, Fh, I.SubBuf, s.FontSmall, s.TextDim, QA_LEFT | QA_TOP, true);
    }
    else G.TextIn(x, 0, Avail, h, I.TitleBuf, s.FontBody, s.Text, QA_LEFT | QA_VCENTER, true);

    if (I.P.Divider) G.FillRect(x, h - 1, w - x, 1, s.Outline);
}

boolean QListItem::Pointer(QItem &Self, const TQPOINTER &E)
{
    QListItem &I = static_cast<QListItem &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QFeedback::Press(Self, I.P.Ripple, E, false);
        return true;
    case QP_RELEASE:
        QFeedback::Release(Self, I.P.Ripple, false);
        if (E.Inside)
        {
            if ((I.P.Trail == QLT_SWITCH) || (I.P.Trail == QLT_CHECK))
            {
                I.Checked(!I.IsChecked(), true);
                I.EmitChanged();
            }
            else if ((I.P.Trail == QLT_RADIO) && !I.IsChecked())
            {
                I.Checked(true, true);
                I.EmitChanged();
            }
            I.EmitClicked();
        }
        return true;
    case QP_CANCEL:
        QFeedback::Release(Self, I.P.Ripple, false);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QListView
 *============================================================================*/
const TQITEMCLASS QListView::Meta = { "ListView", nullptr, &QListView::PaintOver, &QListView::Pointer, nullptr };

QListView &QListView::Create(QItem &Parent)
{
    QListView &l = QNew<QListView>(Parent, &Meta);
    l.SetGeometry(0, 0, Parent.W, Parent.H);
    l.Flags |= QF_CLIP | QF_DRAG_V;
    l.P.Backdrop = S().Background;
    l.Body = &QContainer::Create(l);
    l.Body->SetSize(l.W, 0);
    return l;
}

int32_t QListView::MaxScroll() const
{
    return (P.ContentH > H) ? (P.ContentH - H) : 0;
}

QListItem &QListView::AddItem(const char *Title, const char *Subtitle, uint32_t Icon, uint32_t Trailing)
{
    QListItem &i = QListItem::Create(*Body, Title, Subtitle);
    i.SetGeometry(0, P.ContentH, W, i.H);
    if (Icon != QI_NONE) i.Icon(Icon);
    i.Trailing(Trailing);
    P.ContentH = static_cast<int16_t>(P.ContentH + i.H);
    Body->SetSize(W, P.ContentH);
    return i;
}

QLabel &QListView::AddSection(const char *Caption)
{
    const TQSTYLE &s = S();
    const int32_t Fh = QPainter::TextHeight(s.FontSmall);
    QLabel &l = QLabel::Create(*Body, Caption).Font(s.FontSmall).Color(s.Primary).Align(QA_LEFT | QA_BOTTOM);
    l.SetGeometry(16, P.ContentH, W - 32, Fh + 12);           /* text sits on the bottom: the gap travels with Relayout() */
    P.ContentH = static_cast<int16_t>(P.ContentH + Fh + 12);
    Body->SetSize(W, P.ContentH);
    return l;
}

QListView &QListView::Relayout(int32_t Spacing)
{
    int32_t y = 0;
    for (QItem *c = Body->FirstChild(); c != nullptr; c = c->NextSibling())
    {
        if (!c->IsShown()) continue;
        c->SetPos(c->X, y);
        y += c->H + Spacing;
    }
    P.ContentH = static_cast<int16_t>(y);
    Body->SetSize(W, y);
    if (-Body->Y > MaxScroll()) Body->SetPos(0, -MaxScroll());
    return *this;
}

QListView &QListView::ScrollTo(int32_t ContentY, boolean Animate)
{
    const int32_t Target = -QClamp<int32_t>(ContentY, 0, MaxScroll());
    if (Animate) QAnim::To(*Body, Body->Y, Target, 380, QE_OUT_CUBIC);
    else
    {
        QAnim::StopField(&Body->Y);
        Body->SetPos(0, Target);
    }
    ShowBar(380);
    return *this;
}

void QListView::ShowBar(uint32_t HoldMs)
{
    QAnim::Stop(BarAnim);
    if (P.Bar != 255)
    {
        P.Bar = 255;
        Update();
    }
    BarAnim = QAnim::Sequential()
              .Add(QAnim::Pause(HoldMs + 500))
              .Add(QAnim::Prop(*this, P.Bar).To(0).Duration(300).Easing(QE_OUT_CUBIC))
              .Start();
}

void QListView::Settle(int32_t Vy)
{
    const int32_t y = Body->Y, Lo = -MaxScroll(), Hi = 0;
    if ((y > Hi) || (y < Lo))
    {
        QAnim::Prop(*Body, Body->Y).To((y > Hi) ? Hi : Lo).Duration(420).Easing(QE_OUT_CUBIC).Start();
        ShowBar(420);
        return;
    }
    if (QAbs(Vy) < 120)
    {
        ShowBar(0);
        return;
    }
    /* Deceleration ≈ 2500 px/s²: distance v²/2a, duration v/a. */
    int32_t Dist = QClamp<int32_t>((Vy * QAbs(Vy)) / 5000, -4 * H, 4 * H);
    uint32_t Dur = QClamp<uint32_t>(static_cast<uint32_t>(QAbs(Vy) * 1000 / 2500), 250u, 1200u);
    int32_t Target = y + Dist;
    uint32_t Ease = QE_OUT_CUBIC;
    if ((Target > Hi + 24) || (Target < Lo - 24))
    {
        Ease = QE_OUT_BACK;
        if (Dur > 520) Dur = 520;
    }
    Target = QClamp<int32_t>(Target, Lo, Hi);
    QAnim::Prop(*Body, Body->Y).To(Target).Duration(Dur).Easing(Ease).Start();
    ShowBar(Dur);
}

void QListView::PaintOver(QItem &Self, QPainter &G)
{
    QListView &L = static_cast<QListView &>(Self);
    const int32_t Max = L.MaxScroll();
    if (L.P.FadeEdges && (Max > 0))
    {
        const QColor Bg = L.P.Backdrop;
        if (L.Body->Y < 0)    G.FillGradient(0, 0, Self.W, 14, 0, Bg, QWithAlpha(Bg, 0));
        if (L.Body->Y > -Max) G.FillGradient(0, Self.H - 14, Self.W, 14, 0, QWithAlpha(Bg, 0), Bg);
    }
    if ((L.P.Bar != 0) && (Max > 0))
    {
        const int32_t Bh = QClamp<int32_t>((Self.H * Self.H) / L.P.ContentH, 24, Self.H);
        const int32_t By = QClamp<int32_t>((-L.Body->Y * (Self.H - Bh)) / Max, 0, Self.H - Bh);
        G.FillRound(Self.W - 6, By, 4, Bh, 2, QWithAlpha(S().Text, (L.P.Bar * 110u) / 255u));
    }
}

boolean QListView::Pointer(QItem &Self, const TQPOINTER &E)
{
    QListView &L = static_cast<QListView &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::StopField(&L.Body->Y);
        L.DragBase = L.Body->Y;
        return true;
    case QP_MOVE:
        if (E.Dragged)
        {
            L.Body->SetPos(0, Rubber(L.DragBase + E.Dy, -L.MaxScroll(), 0));
            QAnim::Stop(L.BarAnim);
            if (L.P.Bar != 255)
            {
                L.P.Bar = 255;
                L.Update();
            }
        }
        return true;
    case QP_RELEASE:
    case QP_CANCEL:
        L.Settle(E.Dragged ? E.Vy : 0);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QSwipeView
 *============================================================================*/
const TQITEMCLASS QSwipeView::Meta = { "SwipeView", nullptr, nullptr, &QSwipeView::Pointer, nullptr };

QSwipeView &QSwipeView::Create(QItem &Parent)
{
    QSwipeView &v = QNew<QSwipeView>(Parent, &Meta);
    v.SetGeometry(0, 0, Parent.W, Parent.H);
    v.Flags |= QF_CLIP | QF_DRAG_H;
    v.Strip = &QContainer::Create(v);
    v.Strip->SetSize(0, v.H);
    return v;
}

QContainer &QSwipeView::AddPage()
{
    QContainer &p = QContainer::Create(*Strip);
    p.SetGeometry(Pages * W, 0, W, H);
    ++Pages;
    Strip->SetSize(Pages * W, H);
    return p;
}

QSwipeView &QSwipeView::Current(int32_t i, boolean Animate)
{
    i = QClamp<int32_t>(i, 0, (Pages > 0) ? (Pages - 1) : 0);
    P.Current = static_cast<int16_t>(i);
    if (Animate) QAnim::To(*Strip, Strip->X, -i * W, 340, QE_OUT_CUBIC);
    else
    {
        QAnim::StopField(&Strip->X);
        Strip->SetPos(-i * W, 0);
    }
    if (Ind_ != nullptr) Ind_->Current(i, Animate);
    return *this;
}

boolean QSwipeView::Pointer(QItem &Self, const TQPOINTER &E)
{
    QSwipeView &V = static_cast<QSwipeView &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::StopField(&V.Strip->X);
        V.DragBase = V.Strip->X;
        return true;
    case QP_MOVE:
        if (E.Dragged)
        {
            const int32_t x = Rubber(V.DragBase + E.Dx, -(V.Pages - 1) * V.W, 0);
            V.Strip->SetPos(x, 0);
            if ((V.Ind_ != nullptr) && (V.W > 0))
            {
                QAnim::StopField(&V.Ind_->P.PosQ8);
                V.Ind_->P.PosQ8 = static_cast<int16_t>(QClamp<int32_t>((-x * 256) / V.W, 0, (V.Pages - 1) * 256));
                V.Ind_->Update();
            }
        }
        return true;
    case QP_RELEASE:
    case QP_CANCEL:
    {
        const int32_t Old = V.P.Current;
        int32_t t = Old;
        if      (E.Dragged && (E.Vx < -300)) t = Old + 1;
        else if (E.Dragged && (E.Vx >  300)) t = Old - 1;
        else if (V.W > 0) t = (-V.Strip->X + V.W / 2) / V.W;
        V.Current(t, true);
        if (V.P.Current != Old) V.EmitChanged();
        return true;
    }
    default:
        return true;
    }
}

/*============================================================================
 * QTumbler
 *============================================================================*/
const TQITEMCLASS QTumbler::Meta = { "Tumbler", &QTumbler::Paint, nullptr, &QTumbler::Pointer, nullptr };

QTumbler &QTumbler::Create(QItem &Parent, int32_t Min, int32_t Max, int32_t Value)
{
    QTumbler &t = QNew<QTumbler>(Parent, &Meta);
    t.P.Min = Min;
    t.P.Max = (Max > Min) ? Max : Min;
    t.SetSize(72, 3 * t.P.RowH + 24);
    t.Flags |= QF_CLIP | QF_DRAG_V;
    return t.Value(Value, false);
}

QTumbler &QTumbler::Value(int32_t v, boolean Animate)
{
    P.Value = QClamp<int32_t>(v, P.Min, P.Max);
    const int32_t Row = (P.Value - P.Min) * 256;
    if (Animate) SnapTo(Row, 300);
    else
    {
        QAnim::StopField(&P.OffQ8);
        P.OffQ8 = Row;
        Update();
    }
    return *this;
}

void QTumbler::SnapTo(int32_t RowQ8, uint32_t Ms)
{
    QAnim::Prop(*this, P.OffQ8).To(RowQ8).Duration(Ms).Easing(QE_OUT_CUBIC)
        .OnFinished(&QTumbler::SettleCb, this).Start();
}

void QTumbler::SettleCb(void *Ctx)
{
    QTumbler &T = *static_cast<QTumbler *>(Ctx);
    const int32_t N = T.P.Max - T.P.Min + 1;
    int32_t Idx = (T.P.OffQ8 + 128) >> 8;
    if (T.P.Wrap) Idx = ((Idx % N) + N) % N;
    else Idx = QClamp<int32_t>(Idx, 0, N - 1);
    T.P.OffQ8 = Idx * 256;
    const int32_t v = T.P.Min + Idx;
    if (v != T.P.Value)
    {
        T.P.Value = v;
        T.EmitChanged();
    }
    T.Update();
}

void QTumbler::Paint(QItem &Self, QPainter &G)
{
    QTumbler &T = static_cast<QTumbler &>(Self);
    const TQSTYLE &s = S();
    const int32_t Rh = T.P.RowH, Cy = Self.H / 2, N = T.P.Max - T.P.Min + 1;
    G.ClipToLocal(Self.LocalRect());
    G.FillRound(2, Cy - Rh / 2, Self.W - 4, Rh, 12, s.SurfaceHigh);

    const int32_t Base = T.P.OffQ8 >> 8, Frac = T.P.OffQ8 & 255;
    const int32_t Half = Self.H / Rh / 2 + 2;
    for (int32_t k = -Half; k <= Half; ++k)
    {
        int32_t Idx = Base + k;
        const int32_t y = Cy - Rh / 2 + k * Rh - (Frac * Rh) / 256;
        if (T.P.Wrap) Idx = ((Idx % N) + N) % N;
        else if ((Idx < 0) || (Idx >= N)) continue;

        char Buf[16];
        const char *Txt = Buf;
        if (T.Lbl != nullptr) Txt = T.Lbl[Idx];
        else
        {
            char Num[12];
            const int32_t n = QItoa(T.P.Min + Idx, Num);
            int32_t o = 0;
            for (int32_t z = n; z < T.P.Digits; ++z) Buf[o++] = '0';
            for (int32_t i = 0; i <= n; ++i) Buf[o++] = Num[i];
        }
        const int32_t Dist = QAbs<int32_t>(y + Rh / 2 - Cy);
        const uint32_t A = static_cast<uint32_t>(255 - QClamp<int32_t>((Dist * 210) / ((Cy > 0) ? Cy : 1), 0, 210));
        G.TextIn(0, y, Self.W, Rh, Txt, s.FontTitle, QFade((Dist < Rh / 2) ? s.Text : s.TextDim, A), QA_CENTER, true);
    }
}

boolean QTumbler::Pointer(QItem &Self, const TQPOINTER &E)
{
    QTumbler &T = static_cast<QTumbler &>(Self);
    const int32_t Rh = T.P.RowH, N = T.P.Max - T.P.Min + 1;
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::StopField(&T.P.OffQ8);
        T.DragBase = T.P.OffQ8;
        return true;
    case QP_MOVE:
        if (E.Dragged)
        {
            int32_t o = T.DragBase - (E.Dy * 256) / Rh;
            if (!T.P.Wrap) o = Rubber(o, 0, (N - 1) * 256);
            T.P.OffQ8 = o;
            Self.Update();
        }
        return true;
    case QP_RELEASE:
    {
        int32_t Target;
        if (!E.Dragged)
        {
            const int32_t Rows = (E.Y - (Self.H / 2 - Rh / 2) + Rh * 8) / Rh - 8;   /* floor */
            Target = ((T.P.OffQ8 + 128) & ~255) + Rows * 256;
        }
        else
        {
            const int32_t v = (-E.Vy * 256) / Rh;                    /* rows/s ×256 */
            Target = ((T.P.OffQ8 + v / 4 + 128) >> 8) << 8;
        }
        if (!T.P.Wrap) Target = QClamp<int32_t>(Target, 0, (N - 1) * 256);
        T.SnapTo(Target, 260 + QClamp<uint32_t>(static_cast<uint32_t>(QAbs(E.Vy)) / 6, 0u, 400u));
        return true;
    }
    case QP_CANCEL:
        T.SnapTo(((T.P.OffQ8 + 128) >> 8) << 8, 200);
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QSheet
 *============================================================================*/
const TQITEMCLASS QSheet::Meta = { "Sheet", &QSheet::Paint, nullptr, &QSheet::Pointer, nullptr };

QSheet &QSheet::Create(QItem &Parent, int32_t Size, uint32_t Edge)
{
    QSheet &s = QNew<QSheet>(Parent, &Meta);
    s.SetGeometry(0, 0, Parent.W, Parent.H);
    s.P.Size = static_cast<int16_t>(Size);
    s.P.Edge = static_cast<uint8_t>(Edge);
    s.Flags |= s.Horizontal() ? QF_DRAG_H : QF_DRAG_V;
    s.Pane = &QRectangle::Card(s);
    const int32_t r = S().RadiusLarge;
    if (s.Horizontal()) s.Pane->SetGeometry(s.ClosedPos(), 0, Size + r, s.H);
    else                s.Pane->SetGeometry(0, s.ClosedPos(), s.W, Size + r);
    s.Pane->Elevation(6);
    s.SetShown(false);
    return s;
}

int32_t QSheet::OpenPos() const
{
    const int32_t r = S().RadiusLarge;
    switch (P.Edge)
    {
    case QEDGE_LEFT:  return -r;
    case QEDGE_RIGHT: return W - P.Size;
    case QEDGE_TOP:   return -r;
    default:          return H - P.Size;
    }
}

int32_t QSheet::ClosedPos() const
{
    const int32_t r = S().RadiusLarge;
    switch (P.Edge)
    {
    case QEDGE_LEFT:  return -(P.Size + r) - 16;
    case QEDGE_RIGHT: return W + 16;
    case QEDGE_TOP:   return -(P.Size + r) - 16;
    default:          return H + 16;
    }
}

QSheet &QSheet::Open()
{
    Opened = true;
    SetShown(true);
    RaiseToTop();
    QAnim::To(*this, P.Dim, 150, 300, QE_OUT_CUBIC);
    int16_t &Axis = Horizontal() ? Pane->X : Pane->Y;
    QAnim::Prop(*Pane, Axis).To(OpenPos()).Duration(380).Easing(QE_EMPHASIZED_DECELERATE).Start();
    return *this;
}

QSheet &QSheet::Close()
{
    Opened = false;
    QAnim::To(*this, P.Dim, 0, 240, QE_OUT_CUBIC);
    int16_t &Axis = Horizontal() ? Pane->X : Pane->Y;
    QAnim::Prop(*Pane, Axis).To(ClosedPos()).Duration(260).Easing(QE_EMPHASIZED_ACCELERATE)
        .OnFinished(&QSheet::HideCb, this).Start();
    return *this;
}

void QSheet::HideCb(void *Ctx)
{
    QSheet *s = static_cast<QSheet *>(Ctx);
    if (!s->Opened) s->SetShown(false);
}

void QSheet::Paint(QItem &Self, QPainter &G)
{
    G.FillRect(0, 0, Self.W, Self.H, QWithAlpha(Q_BLACK, static_cast<QSheet &>(Self).P.Dim));
}

boolean QSheet::Pointer(QItem &Self, const TQPOINTER &E)
{
    QSheet &S_ = static_cast<QSheet &>(Self);
    const boolean Hz = S_.Horizontal();
    int16_t &Axis = Hz ? S_.Pane->X : S_.Pane->Y;
    const int32_t Dir = ((S_.P.Edge == QEDGE_BOTTOM) || (S_.P.Edge == QEDGE_RIGHT)) ? 1 : -1;
    switch (E.Type)
    {
    case QP_PRESS:
        QAnim::StopField(&Axis);
        S_.DragBase = Axis;
        S_.InPanel  = QMakeRect(S_.Pane->X, S_.Pane->Y, S_.Pane->W, S_.Pane->H).Contains(E.X, E.Y);
        return true;
    case QP_MOVE:
        if (E.Dragged && S_.Opened)
        {
            int32_t Moved = (Hz ? E.Dx : E.Dy) * Dir;               /* + = closing */
            if (Moved < 0) Moved /= 4;
            S_.Pane->SetPos(Hz ? S_.DragBase + Moved * Dir : S_.Pane->X,
                            Hz ? S_.Pane->Y : S_.DragBase + Moved * Dir);
            const int32_t Prog = QClamp<int32_t>(((Axis - S_.OpenPos()) * Dir * 256) / S_.P.Size, 0, 256);
            S_.P.Dim = static_cast<uint8_t>((150 * (256 - Prog)) >> 8);
            Self.Update();
        }
        return true;
    case QP_RELEASE:
    case QP_CANCEL:
        if (E.Dragged)
        {
            const int32_t Prog = (Axis - S_.OpenPos()) * Dir;
            const int32_t V    = (Hz ? E.Vx : E.Vy) * Dir;
            if ((Prog > S_.P.Size / 3) || (V > 500)) S_.Close();
            else S_.Open();
        }
        else if ((E.Type == QP_RELEASE) && !S_.InPanel) S_.Close();
        return true;
    default:
        return true;
    }
}

/*============================================================================
 * QDialog
 *============================================================================*/
const TQITEMCLASS QDialog::Meta = { "Dialog", &QDialog::Paint, nullptr, &QDialog::Pointer, nullptr };

QDialog &QDialog::Show(QScene &Scene, const char *Title, const char *Message,
                       const char *Accept, const char *Reject, pQSLOT OnResult)
{
    QItem &Root = Scene.Root();
    const TQSTYLE &s = S();
    QDialog &d = QNew<QDialog>(Root, &Meta);
    d.SetGeometry(0, 0, Root.W, Root.H);
    d.Result = OnResult;

    const int32_t Cw = Root.W - 28, Pad = 16;
    const int32_t Fh = QPainter::TextHeight(s.FontBody), Th = QPainter::TextHeight(s.FontTitle);
    const int32_t Lines = (Message != nullptr) ? QTextLines(s.FontBody, Message, Cw - 2 * Pad) : 0;
    const int32_t Mh = Lines * (Fh + 2);
    const int32_t Ch = Pad + Th + ((Lines > 0) ? (8 + Mh) : 0) + 12 + 40 + Pad - 4;

    d.Card = &QRectangle::Card(d);
    d.Card->Geometry((Root.W - Cw) / 2, (Root.H - Ch) / 2, Cw, Ch).Radius(s.RadiusLarge).Elevation(8);
    QLabel::Create(*d.Card, Title).Font(s.FontTitle).Color(s.Text).Geometry(Pad, Pad, Cw - 2 * Pad, Th + 2);
    if (Lines > 0)
        QLabel::Create(*d.Card).TextRef(Message).Wrap(true).Color(s.TextDim).Align(QA_LEFT | QA_TOP)
            .Geometry(Pad, Pad + Th + 8, Cw - 2 * Pad, Mh);

    int32_t x = Cw - Pad + 6;
    const int32_t y = Ch - Pad - 40 + 4;
    const char *Labels[2] = { Accept, Reject };
    for (int32_t i = 0; i < 2; ++i)
    {
        if (Labels[i] == nullptr) continue;
        const int32_t Bw = QClamp<int32_t>(QPainter::TextWidth(s.FontBody, Labels[i]) + 28, 64, Cw / 2);
        QButton::Create(*d.Card, Labels[i]).Style((i == 0) ? QB_TONAL : QB_TEXT)
            .Geometry(x - Bw, y, Bw, 40).Tag(i).User(&d).OnClicked(&QDialog::OnButton);
        x -= Bw + 6;
    }

    d.P.Dim = 0;
    QAnim::To(d, d.P.Dim, 150, 260, QE_OUT_CUBIC);
    QFx::PopIn(*d.Card, 340);
    return d;
}

void QDialog::OnButton(QItem &Sender)
{
    QDialog *d = static_cast<QDialog *>(Sender.UserData);
    if (d != nullptr) d->Close(Sender.TagValue);
}

void QDialog::DestroyCb(void *Ctx)
{
    static_cast<QDialog *>(Ctx)->Destroy();
}

void QDialog::Close(int32_t ResultCode)
{
    if (Closing) return;
    Closing = true;
    TagValue = ResultCode;
    QAnim::To(*this, P.Dim, 0, 200, QE_OUT_CUBIC);
    QAnim::Parallel()
        .Add(QAnim::Prop(*Card, Card->ScaleQ8).To(232).Duration(170).Easing(QE_IN_CUBIC))
        .Add(QAnim::Prop(*Card, Card->Alpha).To(0).Duration(170).Easing(QE_IN_CUBIC))
        .OnFinished(&QDialog::DestroyCb, this)
        .Start();
    /* Last: the handler may navigate away and tear the whole scene down. */
    if (Result != nullptr) Result(*this);
}

void QDialog::Paint(QItem &Self, QPainter &G)
{
    G.FillRect(0, 0, Self.W, Self.H, QWithAlpha(Q_BLACK, static_cast<QDialog &>(Self).P.Dim));
}

boolean QDialog::Pointer(QItem &Self, const TQPOINTER &E)
{
    QDialog &D = static_cast<QDialog &>(Self);
    if ((E.Type == QP_RELEASE) && !E.Dragged && (D.Card != nullptr) &&
        !QMakeRect(D.Card->X, D.Card->Y, D.Card->W, D.Card->H).Contains(E.X, E.Y))
        D.Close(-1);
    return true;                                        /* modal: swallow all */
}

/*============================================================================
 * QToast
 *============================================================================*/
const TQITEMCLASS QToast::Meta = { "Toast", &QToast::Paint, nullptr, &QToast::Pointer, &QToast::Gone };
QToast *QToast::Current = nullptr;

void QToast::Show(QScene &Scene, const char *Text, uint32_t Icon, uint32_t Ms,
                  const char *Action, pQSLOT OnAction, void *User)
{
    if ((Current != nullptr) && !Current->HasFlag(QF_DEAD)) Current->Destroy();
    QItem &Root = Scene.Root();
    const TQSTYLE &s = S();
    QToast &t = QNew<QToast>(Root, &Meta);
    CopyText(t.Buf, sizeof(t.Buf), Text);
    t.IconId = static_cast<uint8_t>(Icon);
    if ((Action != nullptr) && (OnAction != nullptr))
    {
        CopyText(t.ActBuf, sizeof(t.ActBuf), Action);
        t.Act = OnAction;
        t.UserData = User;
    }
    const int32_t Aw = t.ActBuf[0] ? (QPainter::TextWidth(s.FontBody, t.ActBuf) + 16) : 0;
    const int32_t h  = QPainter::TextHeight(s.FontBody) + 20;
    const int32_t tw = QClamp<int32_t>(QPainter::TextWidth(s.FontBody, t.Buf) + 36 + ((Icon != QI_NONE) ? 28 : 0) + Aw,
                                       h, Root.W - 24);
    t.SetGeometry((Root.W - tw) / 2, Root.H - h - 14, tw, h);
    t.Overdraw = 12;
    Current = &t;

    const int32_t y = t.Y;
    QAnim::Parallel()
        .Add(QAnim::Prop(t, t.Y).From(y + 26).To(y).Duration(340).Easing(QE_EMPHASIZED_DECELERATE))
        .Add(QAnim::Prop(t, t.Alpha).From(0).To(255).Duration(220).Easing(QE_OUT_CUBIC))
        .Start();
    QAnim::Sequential()
        .Add(QAnim::Pause(340 + Ms))
        .Add(QAnim::Prop(t, t.Alpha).To(0).Duration(220).Easing(QE_IN_CUBIC))
        .OnFinished(&QToast::DestroyCb, &t)
        .Start();
}

void QToast::DestroyCb(void *Ctx)
{
    static_cast<QToast *>(Ctx)->Destroy();
}

void QToast::Gone(QItem &Self)
{
    if (Current == &Self) Current = nullptr;
}

void QToast::Paint(QItem &Self, QPainter &G)
{
    QToast &T = static_cast<QToast &>(Self);
    const TQSTYLE &s = S();
    const int32_t w = Self.W, h = Self.H;
    G.Shadow(0, 0, w, h, h / 2, 8, 3, s.Shadow);
    G.FillRound(0, 0, w, h, h / 2, QHex(0x2C2C30));
    int32_t x = 18, Right = w - 16;
    if (T.IconId != QI_NONE)
    {
        G.Icon(T.IconId, x + 10, h / 2, 20, s.PrimaryHigh);
        x += 28;
    }
    if (T.ActBuf[0])
    {
        const int32_t Aw = QPainter::TextWidth(s.FontBody, T.ActBuf);
        G.TextIn(Right - Aw, 0, Aw, h, T.ActBuf, s.FontBody, s.PrimaryHigh, QA_LEFT | QA_VCENTER, false);
        Right -= Aw + 16;
    }
    G.TextIn(x, 0, Right - x, h, T.Buf, s.FontBody, Q_WHITE, QA_LEFT | QA_VCENTER, true);
}

boolean QToast::Pointer(QItem &Self, const TQPOINTER &E)
{
    QToast &T = static_cast<QToast &>(Self);
    if (T.Act == nullptr) return false;                 /* plain toast: let taps through */
    if ((E.Type == QP_RELEASE) && E.Inside && !E.Dragged)
    {
        const int32_t Aw = QPainter::TextWidth(S().FontBody, T.ActBuf) + 32;
        const pQSLOT  a  = (E.X >= Self.W - Aw) ? T.Act : nullptr;
        T.Act = nullptr;                                /* one shot             */
        QFx::FadeOut(T, 160, true);
        if (a != nullptr) a(T);                         /* last: may navigate   */
    }
    return true;
}
