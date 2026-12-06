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
 * Quick views & popups — containers that scroll, page, pick and overlay.
 *
 *   QListView      kinetic vertical list: fling, rubber-band overscroll with
 *                  spring-back, auto-hiding scroll indicator, fading edges
 *   QListItem      list delegate: leading icon disc, title + subtitle,
 *                  trailing chevron / switch / check / radio / value
 *   QSwipeView     horizontal pages with snap + velocity, drives a
 *                  QPageIndicator live while dragging
 *   QTumbler       wheel picker (time, numbers, labels), optional wrap
 *   QSheet         modal bottom sheet / side drawer with scrim, drag-to-
 *                  dismiss
 *   QDialog        alert / confirm with pop-in animation, one-call API
 *   QToast         snackbar pill, auto-hides, one at a time
 *
 * Nesting works like QtQuick: a vertical drag inside a list steals the
 * press from the row under the finger; a horizontal drag inside a swipe
 * view steals it from the list; sliders and switches keep their own
 * horizontal drags.
 *---------------------------------------------------------------------------*/
#ifndef _QVIEWS_H_
#define _QVIEWS_H_

#include "qcontrols.h"

/*============================================================================
 * QListItem
 *============================================================================*/
typedef enum tag_QLTRAIL
{
    QLT_NONE,
    QLT_CHEVRON,        /* navigates somewhere                              */
    QLT_SWITCH,         /* on/off setting (toggles on tap, emits Changed)   */
    QLT_CHECK,          /* multi-select tick                                */
    QLT_RADIO,          /* single choice among sibling rows                 */
    QLT_VALUE           /* read-only value text (Value())                   */
} TQLTRAIL;

class QListItem : public QItemT<QListItem>
{
public:
    static QListItem &Create(QItem &Parent, const char *Title, const char *Subtitle = nullptr);
    QListItem &Icon(uint32_t Id, QColor Tint = 0);
    QListItem &Trailing(uint32_t Kind)              { P.Trail = static_cast<uint8_t>(Kind); Update(); return *this; }
    QListItem &Value(const char *s);
    QListItem &Checked(boolean c, boolean Animate = true);
    QListItem &Divider(boolean d)                   { P.Divider = d; Update(); return *this; }
    boolean    IsChecked() const                    { return HasFlag(QF_CHECKED); }
    const char *Title() const                       { return TitleBuf; }

    struct
    {
        TQRIPPLE Ripple = { 0, 0, 0, 0 };
        int16_t  Toggle = 0;                        /* trailing anim 0..256  */
        QColor   Tint = 0;
        uint8_t  Icon = QI_NONE, Trail = QLT_NONE;
        boolean  Divider = true;
    } P;
    static const TQITEMCLASS Meta;
private:
    char TitleBuf[32] = { 0 };
    char SubBuf[40]   = { 0 };
    char ValBuf[16]   = { 0 };
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QListView
 *============================================================================*/
class QListView : public QItemT<QListView>
{
public:
    static QListView &Create(QItem &Parent);
    /* Rows are children of Content(); AddItem() appends a QListItem. Call
     * Relayout() after adding arbitrary items yourself. */
    QItem     &Content()                            { return *Body; }
    QListItem &AddItem(const char *Title, const char *Subtitle = nullptr,
                       uint32_t Icon = QI_NONE, uint32_t Trailing = QLT_NONE);
    /* Section caption ("CONNECTIVITY") between rows. */
    QLabel    &AddSection(const char *Caption);
    QListView &Relayout(int32_t Spacing = 0);
    QListView &ScrollTo(int32_t ContentY, boolean Animate = true);
    QListView &FadeEdges(boolean f = true)          { P.FadeEdges = f; Update(); return *this; }
    int32_t    MaxScroll() const;

    struct
    {
        int16_t ContentH = 0;
        uint8_t Bar = 0;                            /* indicator alpha       */
        boolean FadeEdges = true;
        QColor  Backdrop = 0;                       /* colour edges fade to  */
    } P;
    static const TQITEMCLASS Meta;
private:
    QContainer *Body = nullptr;
    QAnimId     BarAnim = 0;
    int16_t     DragBase = 0;
    void    Settle(int32_t Vy);
    void    ShowBar(uint32_t HoldMs);
    static void    PaintOver(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QSwipeView
 *============================================================================*/
class QSwipeView : public QItemT<QSwipeView>
{
public:
    static QSwipeView &Create(QItem &Parent);
    QContainer &AddPage();                          /* W×H page              */
    QSwipeView &Current(int32_t i, boolean Animate = true);
    QSwipeView &Indicator(QPageIndicator &Ind)      { Ind_ = &Ind; return *this; }
    int32_t     CurrentIndex() const                { return P.Current; }
    int32_t     PageCount() const                   { return Pages; }
    struct { int16_t Current = 0; } P;
    static const TQITEMCLASS Meta;
private:
    QContainer     *Strip = nullptr;
    QPageIndicator *Ind_ = nullptr;
    int16_t         Pages = 0, DragBase = 0;
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QTumbler — wheel picker
 *============================================================================*/
class QTumbler : public QItemT<QTumbler>
{
public:
    static QTumbler &Create(QItem &Parent, int32_t Min, int32_t Max, int32_t Value);
    QTumbler &Value(int32_t v, boolean Animate = true);
    QTumbler &Wrap(boolean w = true)                { P.Wrap = w; Update(); return *this; }
    QTumbler &Digits(int32_t n)                     { P.Digits = static_cast<uint8_t>(n); Update(); return *this; }
    /* Optional captions, one per value (Max - Min + 1 entries). */
    QTumbler &Labels(const char *const *l)          { Lbl = l; Update(); return *this; }
    struct
    {
        int32_t Min = 0, Max = 9, Value = 0;
        int32_t OffQ8 = 0;                          /* scroll in rows × 256  */
        int16_t RowH = 36;
        uint8_t Digits = 0;
        boolean Wrap = false;
    } P;
    static const TQITEMCLASS Meta;
private:
    const char *const *Lbl = nullptr;
    int32_t DragBase = 0;
    void    SnapTo(int32_t RowQ8, uint32_t Ms);
    static void    SettleCb(void *Ctx);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QSheet — modal bottom sheet / side drawer
 *============================================================================*/
class QSheet : public QItemT<QSheet>
{
public:
    /* Covers Parent (normally scene.Root()); the panel is Size px deep and
     * slides in from Edge. Starts closed (hidden). */
    static QSheet &Create(QItem &Parent, int32_t Size, uint32_t Edge = QEDGE_BOTTOM);
    QRectangle &Panel()                             { return *Pane; }
    QSheet &Open();
    QSheet &Close();
    boolean IsOpen() const                          { return Opened; }
    struct { uint8_t Dim = 0; int16_t Size = 120; uint8_t Edge = QEDGE_BOTTOM; } P;
    static const TQITEMCLASS Meta;
private:
    QRectangle *Pane = nullptr;
    boolean     Opened = false, InPanel = false;
    int16_t     DragBase = 0;
    int32_t     OpenPos() const;
    int32_t     ClosedPos() const;
    boolean     Horizontal() const { return (P.Edge == QEDGE_LEFT) || (P.Edge == QEDGE_RIGHT); }
    static void    HideCb(void *Ctx);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QDialog
 *============================================================================*/
class QDialog : public QItemT<QDialog>
{
public:
    /* Alert / confirm. Message must be a static string (it is not copied).
     * OnResult(sender): sender.TagValue = 0 (Accept), 1 (Reject) or -1
     * (dismissed by tapping outside). */
    static QDialog &Show(QScene &Scene, const char *Title, const char *Message,
                         const char *Accept = "OK", const char *Reject = nullptr,
                         pQSLOT OnResult = nullptr);
    void Close(int32_t Result);
    struct { uint8_t Dim = 0; } P;
    static const TQITEMCLASS Meta;
private:
    QRectangle *Card = nullptr;
    pQSLOT      Result = nullptr;
    boolean     Closing = false;
    static void    OnButton(QItem &Sender);
    static void    DestroyCb(void *Ctx);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QToast — snackbar
 *============================================================================*/
class QToast : public QItemT<QToast>
{
public:
    /* Snackbar. With Action ("UNDO", "RETRY") the pill gets a tappable
     * action on the right: OnAction(sender) runs with sender.UserData == User.
     * Keep Text short (≈ 6 chars with an icon and an action). */
    static void Show(QScene &Scene, const char *Text, uint32_t Icon = QI_NONE, uint32_t Ms = 2200,
                     const char *Action = nullptr, pQSLOT OnAction = nullptr, void *User = nullptr);
    static const TQITEMCLASS Meta;
private:
    char    Buf[40] = { 0 };
    char    ActBuf[10] = { 0 };
    pQSLOT  Act = nullptr;
    uint8_t IconId = QI_NONE;
    static QToast *Current;
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
    static void    Gone(QItem &Self);
    static void    DestroyCb(void *Ctx);
};

#endif /* _QVIEWS_H_ */
