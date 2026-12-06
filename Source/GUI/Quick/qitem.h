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
 * Quick core — QItem (the scene-graph node), QScene (a scene hosted inside
 * an ordinary GUI window) and QStyle (theme-derived design tokens).
 *
 * Model (QtQuick, minus QML):
 *   - A QScene owns a tree of QItems. Geometry is relative to the parent,
 *     z-order is child order (last child on top), opacity multiplies down
 *     the tree, an item may clip its children.
 *   - Changing a property invalidates the affected rect; the engine merges
 *     dirty rects and repaints them once per frame through the normal GUI
 *     paint path (so it composes with headers/windows of existing screens).
 *   - Input: the topmost item under the finger whose class handles pointer
 *     events gets the press (unaccepted presses fall through to items
 *     below). Once the finger travels past QDRAG_THRESHOLD, the nearest
 *     ancestor that drags in that direction (QF_DRAG_H / QF_DRAG_V — lists,
 *     swipe views, sheets) steals the grab, exactly like Flickable.
 *
 * Why function-pointer classes instead of virtual methods:
 *   The build has no RTTI/libsupc++ (see dz09-no-runtime-polymorphism).
 *   Each item type exposes one static const QItemClass (Paint / PaintOver /
 *   Pointer / Destroy); the fluent builder API is CRTP (QItemT<Derived>), so
 *   chained setters keep the concrete type without a vtable.
 *
 * Lifetime:
 *   Items are heap objects owned by their parent. Destroy() unlinks at once
 *   (no more painting/input) and frees on the next engine tick, so it is
 *   safe to destroy an item — or a whole scene — from inside its own click
 *   handler. Running animations on a destroyed item are cancelled.
 *---------------------------------------------------------------------------*/
#ifndef _QITEM_H_
#define _QITEM_H_

#include "qtypes.h"
#include "qpainter.h"
#include "fontmgr.h"

class QItem;
class QScene;

/*============================================================================
 * Pointer events
 *============================================================================*/
typedef enum tag_QPTYPE
{
    QP_PRESS,
    QP_MOVE,
    QP_RELEASE,
    QP_CANCEL,          /* grab stolen by a dragging ancestor / item removed */
    QP_LONGPRESS        /* held still for QLONGPRESS_MS                       */
} TQPTYPE;

#define QDRAG_THRESHOLD     8           /* px before a press becomes a drag   */
#define QLONGPRESS_MS       600
#define QTICK_MS            20          /* engine frame tick (50 Hz)          */

typedef struct tag_QPOINTER
{
    uint8_t  Type;              /* TQPTYPE                                    */
    boolean  Inside;            /* pointer within the item's rect             */
    boolean  Dragged;           /* travelled past the drag threshold          */
    int16_t  X, Y;              /* item-local                                 */
    int16_t  Dx, Dy;            /* total travel since the press               */
    int32_t  Vx, Vy;            /* velocity, px/s (MOVE / RELEASE)            */
} TQPOINTER;

/*============================================================================
 * Item class ("vtable" as data)
 *============================================================================*/
typedef void    (*pQPAINTFN)(QItem &Self, QPainter &P);
typedef boolean (*pQPOINTERFN)(QItem &Self, const TQPOINTER &E);
typedef void    (*pQITEMFN)(QItem &Self);
typedef void    (*pQSLOT)(QItem &Sender);           /* signal handler type    */

typedef struct tag_QITEMCLASS
{
    const char  *Name;
    pQPAINTFN    Paint;         /* own content, under the children            */
    pQPAINTFN    PaintOver;     /* decorations over the children (optional)   */
    pQPOINTERFN  Pointer;       /* nullptr → transparent to input             */
    pQITEMFN     Destroy;       /* free owned resources (optional)            */
} TQITEMCLASS;

/* Item flags */
#define QF_VISIBLE      0x0001u
#define QF_ENABLED      0x0002u
#define QF_CLIP         0x0004u     /* clip children to the item rect         */
#define QF_PRESSED      0x0008u     /* finger is down on it                   */
#define QF_CHECKED      0x0010u     /* generic on/selected state              */
#define QF_DRAG_H       0x0020u     /* steals horizontal drags                */
#define QF_DRAG_V       0x0040u     /* steals vertical drags                  */
#define QF_BLOCK_INPUT  0x0080u     /* swallows presses that reach it (scrim) */
#define QF_DEAD         0x8000u     /* unlinked, waiting to be freed          */

/*============================================================================
 * QItem
 *============================================================================*/
class QItem
{
public:
    QItem() = default;

    /*--- tree ----------------------------------------------------------------*/
    void    AddChild(QItem &Child);
    void    Destroy();                      /* deferred free, see header    */
    void    DestroyChildren();
    QItem  *ParentItem() const  { return Parent; }
    QItem  *FirstChild() const  { return First; }
    QItem  *NextSibling() const { return Next; }
    int32_t ChildCount() const;
    QItem  *ChildAt(int32_t Index) const;
    QScene *GetScene() const    { return Scene; }
    void    RaiseToTop();                   /* move to the end of siblings  */

    /*--- geometry & state (setters invalidate) ------------------------------*/
    void    SetPos(int32_t x, int32_t y);
    void    SetSize(int32_t w, int32_t h);
    void    SetGeometry(int32_t x, int32_t y, int32_t w, int32_t h);
    void    SetAlpha(uint32_t a);
    void    SetShown(boolean v);
    void    SetActive(boolean e);
    void    SetFlag(uint32_t f, boolean On);
    boolean HasFlag(uint32_t f) const { return (Flags & f) != 0; }
    boolean IsShown()  const { return HasFlag(QF_VISIBLE); }
    boolean IsActive() const { return HasFlag(QF_ENABLED); }
    boolean IsPressed() const { return HasFlag(QF_PRESSED); }

    QRect   LocalRect() const { return QMakeRect(0, 0, W, H); }
    QRect   SceneRect() const;              /* in scene coordinates         */
    /* Rect after the visual Scale (around the centre), local coords. */
    QRect   ScaledRect() const;

    /*--- repaint -------------------------------------------------------------*/
    void    Update();                       /* own rect (+Overdraw)         */
    void    UpdateTree();                   /* whole subtree (moves, fades) */
    void    UpdateLocal(const QRect &r);    /* part of the item             */

    /*--- anchors & layout (one-shot, relative to the parent's size) ---------*/
    void    AnchorFill(int32_t Margin);
    void    AnchorCenter(int32_t dx, int32_t dy);
    void    AnchorHCenter(int32_t dx);
    void    AnchorVCenter(int32_t dy);
    void    AnchorLeft(int32_t m);
    void    AnchorRight(int32_t m);
    void    AnchorTop(int32_t m);
    void    AnchorBottom(int32_t m);
    /* Stack children vertically / horizontally. Stretch makes every child
     * as wide (Column) / tall (Row) as the inside of this item. */
    void    LayoutColumn(int32_t Spacing, int32_t Padding, boolean Stretch);
    void    LayoutRow(int32_t Spacing, int32_t Padding, boolean Stretch);

    /*--- signals ---------------------------------------------------------------*/
    void    EmitClicked() { if (Clicked != nullptr) Clicked(*this); }
    void    EmitChanged() { if (Changed != nullptr) Changed(*this); }

    /*--- data (public on purpose: animations target these fields) -----------*/
    const TQITEMCLASS *Class = nullptr;
    int16_t   X = 0, Y = 0, W = 0, H = 0;
    uint8_t   Alpha = 255;                  /* item opacity 0..255          */
    uint8_t   Overdraw = 0;                 /* px painted outside the rect  */
    uint16_t  Flags = QF_VISIBLE | QF_ENABLED;
    int16_t   ScaleQ8 = 256;                /* visual scale, 256 == 1.0     */
    int32_t   TagValue = 0;
    void     *UserData = nullptr;
    pQSLOT    Clicked = nullptr;
    pQSLOT    Changed = nullptr;
    pQSLOT    Held = nullptr;               /* press-and-hold               */

private:
    friend class QScene;
    friend class QEngine;
    void    SetSceneRecursive(QScene *s);
    void    Unlink();
    void    FreeTree();                     /* immediate, recursive         */
    QRect   TreeRect() const;               /* subtree bounds, local coords */

    QItem  *Parent = nullptr;
    QItem  *First = nullptr, *Last = nullptr;
    QItem  *Next = nullptr, *Prev = nullptr;
    QScene *Scene = nullptr;
    QItem  *NextDead = nullptr;
};

/*============================================================================
 * QItemT<D> — fluent, type-preserving setters (CRTP, no vtable)
 *============================================================================*/
template<class D>
class QItemT : public QItem
{
public:
    D &At(int32_t x, int32_t y)                         { SetPos(x, y); return Self(); }
    D &Size(int32_t w, int32_t h)                       { SetSize(w, h); return Self(); }
    D &Geometry(int32_t x, int32_t y, int32_t w, int32_t h) { SetGeometry(x, y, w, h); return Self(); }
    D &Opacity(uint32_t a)                              { SetAlpha(a); return Self(); }
    D &Visible(boolean v)                               { SetShown(v); return Self(); }
    D &Enabled(boolean e)                               { SetActive(e); return Self(); }
    D &Clip(boolean c = true)                           { SetFlag(QF_CLIP, c); return Self(); }
    D &Tag(int32_t t)                                   { TagValue = t; return Self(); }
    D &User(void *p)                                    { UserData = p; return Self(); }
    D &OnClicked(pQSLOT f)                              { Clicked = f; return Self(); }
    D &OnChanged(pQSLOT f)                              { Changed = f; return Self(); }
    D &OnPressAndHold(pQSLOT f)                         { Held = f; return Self(); }
    /* anchors — set the size first */
    D &Fill(int32_t Margin = 0)                         { AnchorFill(Margin); return Self(); }
    D &CenterIn(int32_t dx = 0, int32_t dy = 0)         { AnchorCenter(dx, dy); return Self(); }
    D &HCenter(int32_t dx = 0)                          { AnchorHCenter(dx); return Self(); }
    D &VCenter(int32_t dy = 0)                          { AnchorVCenter(dy); return Self(); }
    D &Left(int32_t m = 0)                              { AnchorLeft(m); return Self(); }
    D &Right(int32_t m = 0)                             { AnchorRight(m); return Self(); }
    D &Top(int32_t m = 0)                               { AnchorTop(m); return Self(); }
    D &Bottom(int32_t m = 0)                            { AnchorBottom(m); return Self(); }
    D &Column(int32_t Spacing, int32_t Padding = 0, boolean Stretch = false)
                                                        { LayoutColumn(Spacing, Padding, Stretch); return Self(); }
    D &Row(int32_t Spacing, int32_t Padding = 0, boolean Stretch = false)
                                                        { LayoutRow(Spacing, Padding, Stretch); return Self(); }
protected:
    D &Self() { return *static_cast<D *>(this); }
};

/* Allocate an item of type T as the last child of Parent. Never returns a
 * dangling reference: on out-of-memory it logs and hands back a detached
 * per-type sink object, so a chained builder simply has no visible effect. */
template<class T>
T &QNew(QItem &Parent, const TQITEMCLASS *Cls)
{
    T *p = new T();
    if (p == nullptr)
    {
        DebugPrint("Quick: out of memory (%s)\r\n", Cls->Name);
        static T Sink;
        Sink.Class = Cls;
        return Sink;
    }
    p->Class = Cls;
    Parent.AddChild(*p);
    return *p;
}

/* A plain container (QtQuick "Item"). */
class QContainer : public QItemT<QContainer>
{
public:
    static QContainer &Create(QItem &Parent);
    static const TQITEMCLASS Meta;
};

/*============================================================================
 * QScene
 *============================================================================*/
#define QSCENE_MAXDIRTY     4

class QScene
{
public:
    /* Create a scene in a new child window of ParentWin. Area is relative
     * to ParentWin (like Guiw.CreateWindow). Returns nullptr on failure. */
    static QScene *Create(pGUIOBJECT ParentWin, const QRect &Area, QColor Background);
    /* Tear down (deferred free, safe from inside an event handler). The
     * host window is NOT destroyed here — it belongs to the screen's root
     * window and goes away with it. */
    void        Destroy();

    QItem      &Root()             { return RootItem; }
    int16_t     Width()  const     { return RootItem.W; }
    int16_t     Height() const     { return RootItem.H; }
    pGUIOBJECT  HostWindow() const { return Host; }
    void        SetBackground(QColor c);
    QColor      GetBackground() const { return Background; }

    void        Invalidate(const QRect &SceneRect);
    void        InvalidateAll();
    boolean     HasDirty() const   { return DirtyN != 0; }
    /* Hand the accumulated dirty rects to the GUI paint path. */
    void        Flush();

    /* Paint any rect of the scene into a raw RGB565 buffer (used by the
     * transition engine and for screenshots). Rect is in scene coords. */
    void        RenderTo(uint16_t *Fb, int16_t FbW, int16_t FbH, int16_t OffX, int16_t OffY,
                         const QRect &Rect);

    /* Cancel the current pointer grab (e.g. when a popup opens). */
    void        CancelPointer();
    QItem      *Grabber() const    { return Grab; }

private:
    friend class QEngine;
    friend class QItem;
    QScene() = default;

    static void OnHostPaint  (pGUIOBJECT Obj, pRECT Clip);
    static void OnHostPress  (pGUIOBJECT Obj, pPOINT Pt);
    static void OnHostMove   (pGUIOBJECT Obj, pPOINT Pt);
    static void OnHostRelease(pGUIOBJECT Obj, pPOINT Pt);
    static QScene *FromHost(pGUIOBJECT Obj);

    void    RenderItem(QItem &It, QPainter &P, int32_t Ax, int32_t Ay, uint32_t Op);
    QItem  *DeliverPress(QItem &It, int32_t x, int32_t y, TQPOINTER &E);
    void    Send(QItem *It, uint8_t Type, int32_t SceneX, int32_t SceneY);
    void    PointerPress(int32_t x, int32_t y);
    void    PointerMove(int32_t x, int32_t y);
    void    PointerRelease(int32_t x, int32_t y);
    void    CheckLongPress(uint32_t Now);
    void    ItemRemoved(QItem &It);

    QItem      RootItem;
    pGUIOBJECT Host = nullptr;
    QColor     Background = Q_BLACK;
    QRect      Dirty[QSCENE_MAXDIRTY];
    uint8_t    DirtyN = 0;
    boolean    Dead = false;
    QScene    *NextScene = nullptr;

    /* pointer tracking */
    QItem     *Grab = nullptr;
    boolean    DragDecided = false, LongFired = false, PointerDown = false;
    int16_t    PressX = 0, PressY = 0, LastX = 0, LastY = 0;
    uint32_t   PressMs = 0, LastMs = 0;
    int32_t    Vx = 0, Vy = 0;
};

/*============================================================================
 * QEngine — the frame tick shared by scenes and animations
 *============================================================================*/
class QEngine
{
public:
    static uint32_t NowMs();                /* monotonic, wrap-safe         */
    static void     Wake();                 /* ensure the tick is running   */
    static void     Tick();                 /* one frame (also used by tests) */
    static boolean  DisplayBusy();          /* LCD transfer still running   */

    /* Optional per-frame hook (the transition compositor uses it). */
    typedef boolean (*pFRAMEHOOK)(uint32_t NowMs);  /* return true = keep   */
    static void     SetFrameHook(pFRAMEHOOK Hook);

private:
    friend class QScene;
    friend class QItem;
    static void OnTimer(pTIMER Timer);
    static void Reap();                     /* free dead items / scenes     */

    static pTIMER     Timer;
    static boolean    Running;
    static QScene    *Scenes;
    static QItem     *DeadItems;
    static QScene    *DeadScenes;
    static pFRAMEHOOK Hook;
};

/*============================================================================
 * QStyle — design tokens derived from the active Theme palette
 *============================================================================*/
typedef struct tag_QSTYLE
{
    QColor Background;          /* screen backdrop                          */
    QColor Surface;             /* cards, sheets                            */
    QColor SurfaceHigh;         /* raised / pressed surfaces, tracks        */
    QColor Primary;             /* brand accent                             */
    QColor PrimaryHigh;         /* lighter accent for gradients             */
    QColor OnPrimary;           /* text/icons on Primary                    */
    QColor PrimaryContainer;    /* tonal fills                              */
    QColor OnPrimaryContainer;
    QColor Danger, Success, Warning;
    QColor Text;                /* primary text                             */
    QColor TextDim;             /* secondary text                           */
    QColor Outline;             /* borders, dividers                        */
    QColor Shadow;              /* drop shadows                             */
    QColor Scrim;               /* modal dim overlay                        */
    QColor StateLayer;          /* pressed overlay on surfaces              */
    int16_t Radius;             /* default corner radius                    */
    int16_t RadiusSmall;
    int16_t RadiusLarge;
    const BFC_FONT *FontSmall, *FontBody, *FontTitle, *FontDisplay;
} TQSTYLE;

class QStyle
{
public:
    /* Tokens for the active theme (recomputed when the theme changes). */
    static const TQSTYLE &Get();
private:
    static TQSTYLE  Cache;
    static int32_t  CachedTheme;
};

#endif /* _QITEM_H_ */
