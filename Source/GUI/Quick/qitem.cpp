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
 * Quick core — see qitem.h for the model and lifetime rules.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "qitem.h"
#include "qanim.h"
#include "qtransition.h"

/*============================================================================
 * QItem — tree
 *============================================================================*/
void QItem::AddChild(QItem &Child)
{
    if ((&Child == this) || (Child.Flags & QF_DEAD)) return;
    if (Child.Parent != nullptr)
    {
        Child.UpdateTree();
        Child.Unlink();
    }
    Child.Parent = this;
    Child.Prev   = Last;
    Child.Next   = nullptr;
    if (Last != nullptr) Last->Next = &Child;
    else First = &Child;
    Last = &Child;
    Child.SetSceneRecursive(Scene);
    Child.UpdateTree();
}

void QItem::Unlink()
{
    if (Parent == nullptr) return;
    if (Prev != nullptr) Prev->Next = Next; else Parent->First = Next;
    if (Next != nullptr) Next->Prev = Prev; else Parent->Last  = Prev;
    Parent = Next = Prev = nullptr;
}

void QItem::SetSceneRecursive(QScene *s)
{
    Scene = s;
    for (QItem *c = First; c != nullptr; c = c->Next) c->SetSceneRecursive(s);
}

/* Cancel every animation on the subtree; with MarkDead the items also refuse
 * any new animation (their scene is going away). */
static void QKillTree(QItem &It, boolean MarkDead)
{
    QAnim::StopFor(&It);
    if (MarkDead) It.Flags |= QF_DEAD;
    for (QItem *c = It.FirstChild(); c != nullptr; c = c->NextSibling()) QKillTree(*c, MarkDead);
}

void QItem::Destroy()
{
    if ((Flags & QF_DEAD) != 0) return;
    if ((Scene != nullptr) && (this == &Scene->Root()))
    {
        DestroyChildren();                  /* the root itself is part of the scene */
        return;
    }
    UpdateTree();
    if (Scene != nullptr) Scene->ItemRemoved(*this);
    QKillTree(*this, true);                 /* marks the subtree QF_DEAD */
    Unlink();
    Flags   |= QF_DEAD;
    Flags   &= static_cast<uint16_t>(~QF_VISIBLE);
    NextDead = QEngine::DeadItems;
    QEngine::DeadItems = this;
    QEngine::Wake();
}

void QItem::DestroyChildren()
{
    while (First != nullptr) First->Destroy();
}

void QItem::FreeTree()
{
    QItem *c = First;
    while (c != nullptr)
    {
        QItem *n = c->Next;
        c->FreeTree();
        c = n;
    }
    First = Last = nullptr;
    if ((Class != nullptr) && (Class->Destroy != nullptr)) Class->Destroy(*this);
    operator delete(static_cast<void *>(this));
}

int32_t QItem::ChildCount() const
{
    int32_t n = 0;
    for (QItem *c = First; c != nullptr; c = c->Next) ++n;
    return n;
}

QItem *QItem::ChildAt(int32_t Index) const
{
    QItem *c = First;
    while ((c != nullptr) && (Index-- > 0)) c = c->Next;
    return c;
}

void QItem::RaiseToTop()
{
    QItem *p = Parent;
    if ((p == nullptr) || (p->Last == this)) return;
    Unlink();
    Parent = p;
    Prev   = p->Last;
    p->Last->Next = this;
    p->Last = this;
    UpdateTree();
}

/*============================================================================
 * QItem — geometry, state, repaint
 *============================================================================*/
void QItem::SetPos(int32_t x, int32_t y)
{
    if ((X == x) && (Y == y)) return;
    UpdateTree();
    X = static_cast<int16_t>(x);
    Y = static_cast<int16_t>(y);
    UpdateTree();
}

void QItem::SetSize(int32_t w, int32_t h)
{
    if ((W == w) && (H == h)) return;
    UpdateTree();
    W = static_cast<int16_t>((w > 0) ? w : 0);
    H = static_cast<int16_t>((h > 0) ? h : 0);
    UpdateTree();
}

void QItem::SetGeometry(int32_t x, int32_t y, int32_t w, int32_t h)
{
    UpdateTree();
    X = static_cast<int16_t>(x);
    Y = static_cast<int16_t>(y);
    W = static_cast<int16_t>((w > 0) ? w : 0);
    H = static_cast<int16_t>((h > 0) ? h : 0);
    UpdateTree();
}

void QItem::SetAlpha(uint32_t a)
{
    if (a > 255u) a = 255u;
    if (Alpha == a) return;
    Alpha = static_cast<uint8_t>(a);
    UpdateTree();
}

void QItem::SetShown(boolean v)
{
    if (IsShown() == v) return;
    if (!v)
    {
        UpdateTree();
        Flags &= static_cast<uint16_t>(~QF_VISIBLE);
        if (Scene != nullptr) Scene->ItemRemoved(*this);
    }
    else
    {
        Flags |= QF_VISIBLE;
        UpdateTree();
    }
}

void QItem::SetActive(boolean e)
{
    SetFlag(QF_ENABLED, e);
}

void QItem::SetFlag(uint32_t f, boolean On)
{
    const uint16_t Old = Flags;
    if (On) Flags |= static_cast<uint16_t>(f);
    else    Flags &= static_cast<uint16_t>(~f);
    if (Flags != Old) Update();
}

QRect QItem::SceneRect() const
{
    int32_t x = 0, y = 0;
    for (const QItem *i = this; i != nullptr; i = i->Parent)
    {
        x += i->X;
        y += i->Y;
    }
    return QMakeRect(x, y, W, H);
}

QRect QItem::ScaledRect() const
{
    if (ScaleQ8 == 256) return LocalRect();
    const int32_t w = (W * ScaleQ8) >> 8, h = (H * ScaleQ8) >> 8;
    return QMakeRect((W - w) / 2, (H - h) / 2, w, h);
}

QRect QItem::TreeRect() const
{
    int32_t Grow = Overdraw;
    if (ScaleQ8 > 256) Grow += ((((W > H) ? W : H) * (ScaleQ8 - 256)) >> 9) + 1;
    QRect r = LocalRect().Adjusted(Grow);
    if ((Flags & QF_CLIP) == 0)
        for (const QItem *c = First; c != nullptr; c = c->Next)
            if (c->Flags & QF_VISIBLE) r = r.United(c->TreeRect().Translated(c->X, c->Y));
    return r;
}

/* A dirty rect never needs to extend past an ancestor that clips. */
static QRect QClipByAncestors(const QItem *It, QRect r)
{
    for (const QItem *a = It->ParentItem(); (a != nullptr) && !r.Empty(); a = a->ParentItem())
        if (a->HasFlag(QF_CLIP)) r = r.Intersected(a->SceneRect());
    return r;
}

void QItem::Update()
{
    if ((Scene == nullptr) || !IsShown() || (Flags & QF_DEAD)) return;
    const QRect s = SceneRect();
    int32_t Grow = Overdraw;
    if (ScaleQ8 > 256) Grow += ((((W > H) ? W : H) * (ScaleQ8 - 256)) >> 9) + 1;
    Scene->Invalidate(QClipByAncestors(this, s.Adjusted(Grow)));
}

void QItem::UpdateTree()
{
    if ((Scene == nullptr) || !IsShown() || (Flags & QF_DEAD)) return;
    const QRect s = SceneRect();
    Scene->Invalidate(QClipByAncestors(this, TreeRect().Translated(s.x, s.y)));
}

void QItem::UpdateLocal(const QRect &r)
{
    if ((Scene == nullptr) || !IsShown() || (Flags & QF_DEAD)) return;
    const QRect s = SceneRect();
    Scene->Invalidate(QClipByAncestors(this, r.Translated(s.x, s.y)));
}

/*============================================================================
 * QItem — anchors & layout
 *============================================================================*/
void QItem::AnchorFill(int32_t Margin)
{
    if (Parent != nullptr) SetGeometry(Margin, Margin, Parent->W - 2 * Margin, Parent->H - 2 * Margin);
}
void QItem::AnchorCenter(int32_t dx, int32_t dy)
{
    if (Parent != nullptr) SetPos((Parent->W - W) / 2 + dx, (Parent->H - H) / 2 + dy);
}
void QItem::AnchorHCenter(int32_t dx)
{
    if (Parent != nullptr) SetPos((Parent->W - W) / 2 + dx, Y);
}
void QItem::AnchorVCenter(int32_t dy)
{
    if (Parent != nullptr) SetPos(X, (Parent->H - H) / 2 + dy);
}
void QItem::AnchorLeft(int32_t m)   { SetPos(m, Y); }
void QItem::AnchorTop(int32_t m)    { SetPos(X, m); }
void QItem::AnchorRight(int32_t m)
{
    if (Parent != nullptr) SetPos(Parent->W - W - m, Y);
}
void QItem::AnchorBottom(int32_t m)
{
    if (Parent != nullptr) SetPos(X, Parent->H - H - m);
}

void QItem::LayoutColumn(int32_t Spacing, int32_t Padding, boolean Stretch)
{
    int32_t y = Padding;
    for (QItem *c = First; c != nullptr; c = c->Next)
    {
        if (!c->IsShown()) continue;
        if (Stretch) c->SetGeometry(Padding, y, W - 2 * Padding, c->H);
        else         c->SetPos(Padding, y);
        y += c->H + Spacing;
    }
}

void QItem::LayoutRow(int32_t Spacing, int32_t Padding, boolean Stretch)
{
    int32_t x = Padding;
    for (QItem *c = First; c != nullptr; c = c->Next)
    {
        if (!c->IsShown()) continue;
        if (Stretch) c->SetGeometry(x, Padding, c->W, H - 2 * Padding);
        else         c->SetPos(x, Padding);
        x += c->W + Spacing;
    }
}

/*============================================================================
 * QContainer
 *============================================================================*/
const TQITEMCLASS QContainer::Meta = { "Item", nullptr, nullptr, nullptr, nullptr };

QContainer &QContainer::Create(QItem &Parent)
{
    return QNew<QContainer>(Parent, &Meta);
}

/*============================================================================
 * QScene
 *============================================================================*/
QScene *QScene::Create(pGUIOBJECT ParentWin, const QRect &Area, QColor Bg)
{
    if ((ParentWin == nullptr) || Area.Empty()) return nullptr;
    QScene *s = new QScene();
    if (s == nullptr) return nullptr;

    s->Host = Guiw.CreateWindow(ParentWin, Area.ToTRect(), nullptr, static_cast<TCOLOR>(Bg),
                                static_cast<TGOFLAGS>(GF_ENABLED | GF_VISIBLE));
    if (s->Host == nullptr)
    {
        delete s;
        return nullptr;
    }
    s->Host->Tag = static_cast<int32_t>(reinterpret_cast<uintptr_t>(s));
    Guio.SetObjectHandlerOnPaint  (s->Host, &QScene::OnHostPaint);
    Guio.SetObjectHandlerOnPress  (s->Host, &QScene::OnHostPress);
    Guio.SetObjectHandlerOnMove   (s->Host, &QScene::OnHostMove);
    Guio.SetObjectHandlerOnRelease(s->Host, &QScene::OnHostRelease);

    s->Background     = Bg;
    s->RootItem.Class = &QContainer::Meta;
    s->RootItem.W     = Area.w;
    s->RootItem.H     = Area.h;
    s->RootItem.Scene = s;

    s->NextScene    = QEngine::Scenes;
    QEngine::Scenes = s;
    return s;
}

void QScene::Destroy()
{
    if (Dead) return;
    Dead = true;
    if (Host != nullptr) Host->Tag = 0;           /* host paints its plain fill now */
    for (QItem *c = RootItem.First; c != nullptr; c = c->Next) QKillTree(*c, true);
    Grab = nullptr;
    PointerDown = false;
    DirtyN = 0;

    QScene **pp = &QEngine::Scenes;
    while ((*pp != nullptr) && (*pp != this)) pp = &(*pp)->NextScene;
    if (*pp == this) *pp = NextScene;

    NextScene = QEngine::DeadScenes;
    QEngine::DeadScenes = this;
    QEngine::Wake();
}

void QScene::SetBackground(QColor c)
{
    if (Background == c) return;
    Background = c;
    InvalidateAll();
}

void QScene::Invalidate(const QRect &SceneRect)
{
    if (Dead) return;
    const QRect r = SceneRect.Intersected(QMakeRect(0, 0, RootItem.W, RootItem.H));
    if (r.Empty()) return;

    /* Merge into an overlapping rect when that does not grow it much. */
    for (uint32_t i = 0; i < DirtyN; ++i)
    {
        const QRect u = Dirty[i].United(r);
        const int32_t Au = u.w * u.h;
        const int32_t As = Dirty[i].w * Dirty[i].h + r.w * r.h;
        if (Au <= As + (As >> 2))
        {
            Dirty[i] = u;
            QEngine::Wake();
            return;
        }
    }
    if (DirtyN < QSCENE_MAXDIRTY) Dirty[DirtyN++] = r;
    else
    {
        uint32_t Best = 0;
        int32_t  Cost = 0x7FFFFFFF;
        for (uint32_t i = 0; i < DirtyN; ++i)
        {
            const QRect u = Dirty[i].United(r);
            const int32_t c = u.w * u.h - Dirty[i].w * Dirty[i].h;
            if (c < Cost) { Cost = c; Best = i; }
        }
        Dirty[Best] = Dirty[Best].United(r);
    }
    QEngine::Wake();
}

void QScene::InvalidateAll()
{
    Invalidate(QMakeRect(0, 0, RootItem.W, RootItem.H));
}

void QScene::Flush()
{
    if (Dead || (DirtyN == 0) || (Host == nullptr) || (Host->Parent == nullptr)) return;
    const int32_t ox = Host->Position.l - Host->Parent->Position.l;
    const int32_t oy = Host->Position.t - Host->Parent->Position.t;
    for (uint32_t i = 0; i < DirtyN; ++i)
    {
        TRECT r = Dirty[i].Translated(ox, oy).ToTRect();
        Gui.InvalidateArea(Host, &r);
    }
    DirtyN = 0;
}

/*----------------------------------------------------------------------------
 * Rendering
 *--------------------------------------------------------------------------*/
void QScene::RenderTo(uint16_t *Fb, int16_t FbW, int16_t FbH, int16_t OffX, int16_t OffY,
                      const QRect &Rect)
{
    QPainter P;
    P.Begin(Fb, FbW, FbH, Rect.Translated(OffX, OffY));
    if (P.Clip().Empty()) return;
    P.FillRect(P.Clip().x, P.Clip().y, P.Clip().w, P.Clip().h, Background);
    RenderItem(RootItem, P, OffX + RootItem.X, OffY + RootItem.Y, 255);
}

void QScene::RenderItem(QItem &It, QPainter &P, int32_t Ax, int32_t Ay, uint32_t Op)
{
    if (((It.Flags & QF_VISIBLE) == 0) || (It.Alpha == 0)) return;
    const uint32_t o = (Op * It.Alpha + 127u) / 255u;
    if (o == 0) return;

    const QRect Saved = P.Clip();
    int32_t Grow = It.Overdraw;
    if (It.ScaleQ8 > 256) Grow += ((((It.W > It.H) ? It.W : It.H) * (It.ScaleQ8 - 256)) >> 9) + 1;
    const QRect Own = It.LocalRect().Adjusted(Grow).Translated(Ax, Ay);
    const boolean Hit = !Own.Intersected(Saved).Empty();

    if (Hit && (It.Class != nullptr) && (It.Class->Paint != nullptr))
    {
        P.SetOrigin(Ax, Ay);
        P.SetOpacity(o);
        It.Class->Paint(It, P);
        P.SetClip(Saved);
    }
    if (It.First != nullptr)
    {
        if (It.Flags & QF_CLIP) P.SetClip(Saved.Intersected(It.LocalRect().Translated(Ax, Ay)));
        if (!P.Clip().Empty())
            for (QItem *c = It.First; c != nullptr; c = c->Next)
                RenderItem(*c, P, Ax + c->X, Ay + c->Y, o);
        P.SetClip(Saved);
    }
    if (Hit && (It.Class != nullptr) && (It.Class->PaintOver != nullptr))
    {
        P.SetOrigin(Ax, Ay);
        P.SetOpacity(o);
        It.Class->PaintOver(It, P);
        P.SetClip(Saved);
    }
}

QScene *QScene::FromHost(pGUIOBJECT Obj)
{
    if ((Obj == nullptr) || (Obj->Tag == 0)) return nullptr;
    QScene *s = reinterpret_cast<QScene *>(static_cast<uintptr_t>(Obj->Tag));
    return s->Dead ? nullptr : s;
}

void QScene::OnHostPaint(pGUIOBJECT Obj, pRECT Clip)
{
    QScene *s = FromHost(Obj);
    if ((s == nullptr) || (Clip == nullptr))
    {
        if ((Obj != nullptr) && (Clip != nullptr)) Guiw.DrawDefaultWindow(Obj, Clip);
        return;
    }
    const TVLINDEX  L  = reinterpret_cast<pWIN>(Obj)->Layer;
    const pLCONTEXT lc = &LCDScreen.VLayer[L];
    if ((L >= LCDIF_NUMLAYERS) || (lc->FrameBuffer == nullptr) || (lc->ColorFormat != CF_RGB565))
    {
        Guiw.DrawDefaultWindow(Obj, Clip);
        return;
    }
    const QRect Area = QRect::FromTRect(*Clip).Intersected(QRect::FromTRect(Obj->Position));
    if (Area.Empty()) return;
    s->RenderTo(static_cast<uint16_t *>(lc->FrameBuffer),
                static_cast<int16_t>(lc->LayerRgn.r + 1), static_cast<int16_t>(lc->LayerRgn.b + 1),
                Obj->Position.l, Obj->Position.t,
                Area.Translated(-Obj->Position.l, -Obj->Position.t));
}

/*----------------------------------------------------------------------------
 * Pointer
 *--------------------------------------------------------------------------*/
void QScene::OnHostPress(pGUIOBJECT Obj, pPOINT Pt)
{
    QScene *s = FromHost(Obj);
    if ((s != nullptr) && (Pt != nullptr)) s->PointerPress(Pt->x, Pt->y);
}

void QScene::OnHostMove(pGUIOBJECT Obj, pPOINT Pt)
{
    QScene *s = FromHost(Obj);
    if ((s != nullptr) && (Pt != nullptr)) s->PointerMove(Pt->x, Pt->y);
}

void QScene::OnHostRelease(pGUIOBJECT Obj, pPOINT Pt)
{
    QScene *s = FromHost(Obj);
    if ((s != nullptr) && (Pt != nullptr)) s->PointerRelease(Pt->x, Pt->y);
}

QItem *QScene::DeliverPress(QItem &It, int32_t x, int32_t y, TQPOINTER &E)
{
    if (((It.Flags & (QF_VISIBLE | QF_ENABLED)) != (QF_VISIBLE | QF_ENABLED)) ||
        (It.Alpha == 0) || (It.Flags & QF_DEAD))
        return nullptr;

    const boolean Inside = It.LocalRect().Contains(x, y);
    if ((It.Flags & QF_CLIP) && !Inside) return nullptr;

    for (QItem *c = It.Last; c != nullptr; c = c->Prev)
    {
        QItem *r = DeliverPress(*c, x - c->X, y - c->Y, E);
        if (r != nullptr) return r;
    }
    if (!Inside) return nullptr;
    if ((It.Class != nullptr) && (It.Class->Pointer != nullptr))
    {
        E.X = static_cast<int16_t>(x);
        E.Y = static_cast<int16_t>(y);
        if (It.Class->Pointer(It, E)) return &It;
    }
    return (It.Flags & QF_BLOCK_INPUT) ? &It : nullptr;
}

void QScene::Send(QItem *It, uint8_t Type, int32_t SceneX, int32_t SceneY)
{
    if ((It == nullptr) || (It->Flags & QF_DEAD) || (It->Class == nullptr) ||
        (It->Class->Pointer == nullptr))
        return;
    const QRect r = It->SceneRect();
    TQPOINTER E;
    E.Type    = Type;
    E.Inside  = r.Contains(SceneX, SceneY);
    E.Dragged = DragDecided;
    E.X  = static_cast<int16_t>(SceneX - r.x);
    E.Y  = static_cast<int16_t>(SceneY - r.y);
    E.Dx = static_cast<int16_t>(SceneX - PressX);
    E.Dy = static_cast<int16_t>(SceneY - PressY);
    E.Vx = Vx;
    E.Vy = Vy;
    It->Class->Pointer(*It, E);
}

void QScene::PointerPress(int32_t x, int32_t y)
{
    if (Grab != nullptr) CancelPointer();
    PointerDown = true;
    DragDecided = LongFired = false;
    PressX = LastX = static_cast<int16_t>(x);
    PressY = LastY = static_cast<int16_t>(y);
    PressMs = LastMs = QEngine::NowMs();
    Vx = Vy = 0;
    /* Circle transitions grow from where the user last touched. */
    if (Host != nullptr) QTransition::SetOrigin(Host->Position.l + x, Host->Position.t + y);

    TQPOINTER E = { QP_PRESS, true, false, 0, 0, 0, 0, 0, 0 };
    Grab = DeliverPress(RootItem, x, y, E);
    if (Grab != nullptr)
    {
        Grab->Flags |= QF_PRESSED;
        Grab->Update();
    }
    QEngine::Wake();
    if (!QEngine::DisplayBusy()) Flush();
}

void QScene::PointerMove(int32_t x, int32_t y)
{
    if (!PointerDown) return;
    const uint32_t Now = QEngine::NowMs();
    const int32_t  dt  = static_cast<int32_t>(Now - LastMs);
    if (dt > 0)
    {
        const int32_t ivx = ((x - LastX) * 1000) / dt;
        const int32_t ivy = ((y - LastY) * 1000) / dt;
        Vx = (Vx + 3 * ivx) / 4;
        Vy = (Vy + 3 * ivy) / 4;
    }
    LastX  = static_cast<int16_t>(x);
    LastY  = static_cast<int16_t>(y);
    LastMs = Now;

    const int32_t dx = x - PressX, dy = y - PressY;
    if (!DragDecided && ((QAbs(dx) > QDRAG_THRESHOLD) || (QAbs(dy) > QDRAG_THRESHOLD)))
    {
        DragDecided = true;
        const uint16_t Want = (QAbs(dx) > QAbs(dy)) ? QF_DRAG_H : QF_DRAG_V;
        QItem *Target = nullptr;
        for (QItem *a = Grab; (a != nullptr) && (a != &RootItem); a = a->Parent)
            if (a->Flags & Want) { Target = a; break; }
        if ((Target != nullptr) && (Target != Grab))
        {
            QItem *Old = Grab;
            Old->Flags &= static_cast<uint16_t>(~QF_PRESSED);
            Old->Update();
            Send(Old, QP_CANCEL, x, y);
            Grab = Target;
            Send(Grab, QP_PRESS, PressX, PressY);
        }
    }
    if (Grab != nullptr) Send(Grab, QP_MOVE, x, y);
    if (!QEngine::DisplayBusy()) Flush();
}

void QScene::PointerRelease(int32_t x, int32_t y)
{
    if (!PointerDown) return;
    PointerDown = false;
    QItem *g = Grab;
    Grab = nullptr;
    if (g != nullptr)
    {
        g->Flags &= static_cast<uint16_t>(~QF_PRESSED);
        g->Update();
        Send(g, QP_RELEASE, x, y);             /* may destroy g or this scene */
    }
    if (!QEngine::DisplayBusy()) Flush();
}

void QScene::CancelPointer()
{
    QItem *g = Grab;
    Grab = nullptr;
    if (g != nullptr)
    {
        g->Flags &= static_cast<uint16_t>(~QF_PRESSED);
        g->Update();
        Send(g, QP_CANCEL, LastX, LastY);
    }
}

void QScene::CheckLongPress(uint32_t Now)
{
    if (!PointerDown || (Grab == nullptr) || DragDecided || LongFired) return;
    if (Now - PressMs < QLONGPRESS_MS) return;
    LongFired = true;
    QItem *g = Grab;
    Send(g, QP_LONGPRESS, LastX, LastY);
    if ((Grab == g) && !(g->Flags & QF_DEAD) && (g->Held != nullptr)) g->Held(*g);
}

void QScene::ItemRemoved(QItem &It)
{
    for (QItem *a = Grab; a != nullptr; a = a->Parent)
        if (a == &It)
        {
            Grab = nullptr;
            break;
        }
}

/*============================================================================
 * QEngine
 *============================================================================*/
pTIMER             QEngine::Timer      = nullptr;
boolean            QEngine::Running    = false;
QScene            *QEngine::Scenes     = nullptr;
QItem             *QEngine::DeadItems  = nullptr;
QScene            *QEngine::DeadScenes = nullptr;
QEngine::pFRAMEHOOK QEngine::Hook      = nullptr;

uint32_t QEngine::NowMs()
{
    static uint32_t LastUs = 0, Ms = 0, RemUs = 0;
    const uint32_t Us = Usc.GetCurrentTicks();
    RemUs  += Us - LastUs;                         /* unsigned: wrap-safe */
    LastUs  = Us;
    Ms     += RemUs / 1000u;
    RemUs  %= 1000u;
    return Ms;
}

boolean QEngine::DisplayBusy()
{
    return Lcdif.IsBusy();
}

void QEngine::Wake()
{
    if (Timer == nullptr)
        Timer = Lrt.Create(QTICK_MS, &QEngine::OnTimer, static_cast<TMRFLAGS>(TF_AUTOREPEAT));
    if ((Timer != nullptr) && !Running)
    {
        Lrt.Start(Timer);
        Running = true;
    }
}

void QEngine::SetFrameHook(pFRAMEHOOK h)
{
    Hook = h;
    if (h != nullptr) Wake();
}

void QEngine::OnTimer(pTIMER)
{
    Tick();
}

void QEngine::Reap()
{
    while (DeadItems != nullptr)
    {
        QItem *i  = DeadItems;
        DeadItems = i->NextDead;
        i->FreeTree();
    }
    while (DeadScenes != nullptr)
    {
        QScene *s  = DeadScenes;
        DeadScenes = s->NextScene;
        QItem *c = s->RootItem.First;
        while (c != nullptr)
        {
            QItem *n = c->Next;
            c->FreeTree();
            c = n;
        }
        delete s;
    }
}

void QEngine::Tick()
{
    const uint32_t Now = NowMs();
    boolean Busy = false;

    Reap();
    if (QAnim::Step(Now)) Busy = true;
    if (Hook != nullptr)
    {
        if (Hook(Now)) Busy = true;
        else Hook = nullptr;
    }
    for (QScene *s = Scenes; s != nullptr; s = s->NextScene)
    {
        s->CheckLongPress(Now);
        if (s->PointerDown && !s->LongFired && !s->DragDecided) Busy = true;
    }
    if (!DisplayBusy())
        for (QScene *s = Scenes; s != nullptr; s = s->NextScene) s->Flush();
    for (QScene *s = Scenes; s != nullptr; s = s->NextScene)
        if (s->HasDirty()) Busy = true;
    if ((DeadItems != nullptr) || (DeadScenes != nullptr)) Busy = true;

    if (!Busy && Running && (Timer != nullptr))
    {
        Lrt.Stop(Timer);
        Running = false;
    }
}

/*============================================================================
 * QStyle
 *============================================================================*/
TQSTYLE QStyle::Cache;
int32_t QStyle::CachedTheme = -1;

const TQSTYLE &QStyle::Get()
{
    const int32_t Id = static_cast<int32_t>(Thm.GetActiveId());
    if (Id == CachedTheme) return Cache;
    CachedTheme = Id;

    const TPALETTE &P = Thm.Palette();
    const QColor Sf = P.Surface;
    const uint32_t Lum = (QRed(Sf) * 299u + QGreen(Sf) * 587u + QBlue(Sf) * 114u) / 1000u;
    const boolean Dark = Lum < 128u;

    Cache.Background  = P.Background;
    Cache.Surface     = P.Surface;
    Cache.SurfaceHigh = P.SurfaceAlt;
    Cache.Primary     = P.Primary;
    Cache.PrimaryHigh = QLighter(P.Primary, 90);
    Cache.OnPrimary   = P.OnPrimary;
    Cache.PrimaryContainer   = QMix(P.Surface, P.Primary, Dark ? 80 : 50);
    Cache.OnPrimaryContainer = Dark ? QLighter(P.Primary, 150) : QDarker(P.Primary, 110);
    Cache.Danger      = P.Danger;
    Cache.Success     = P.Success;
    Cache.Warning     = P.Warning;
    Cache.Text        = P.TextPrimary;
    Cache.TextDim     = P.TextSecondary;
    Cache.Outline     = P.Separator;
    Cache.Shadow      = QWithAlpha(Q_BLACK, Dark ? 160 : 80);
    Cache.Scrim       = QWithAlpha(Q_BLACK, 150);
    Cache.StateLayer  = QWithAlpha(P.TextPrimary, 34);
    Cache.Radius      = 14;
    Cache.RadiusSmall = 8;
    Cache.RadiusLarge = 22;
    Cache.FontSmall   = Fm.Get(FS_SMALL);
    Cache.FontBody    = Fm.Get(FS_BODY);
    Cache.FontTitle   = Fm.Get(FS_LARGE);
    Cache.FontDisplay = Fm.Get(FS_XLARGE);
    return Cache;
}
