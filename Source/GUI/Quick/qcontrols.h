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
 * Quick controls — the visual building blocks and the QtQuick.Controls set.
 *
 *   Visual items     QRectangle (cards, gradients, glass, glow, shadow),
 *                    QLabel, QIcon, QImage, QDivider, QBadge
 *   Buttons          QButton (Filled / Tonal / Outlined / Text / Elevated /
 *                    Glass), icon buttons, FAB, checkable toggle buttons
 *   Selection        QSwitch, QCheckBox, QRadioButton (exclusive groups),
 *                    QTabBar (segmented control)
 *   Value            QSlider, QSpinBox, QDial (gauge/knob)
 *   Progress         QProgressBar (determinate / indeterminate / shimmer),
 *                    QProgressRing, QBusyIndicator, QPageIndicator
 *
 * Conventions
 *   - Every control has a Create(parent) factory that applies sensible
 *     default size + theme colours, followed by fluent setters:
 *         QButton::Create(page).Geometry(20, 60, 200, 46).Text("Unlock")
 *             .Icon(QI_UNLOCK).OnClicked(&OnUnlock);
 *   - Animatable state lives in the public struct P (P.Value, P.Color …),
 *     so it can be driven by QAnim directly: QAnim::To(bar, bar.P.Value, 800).
 *   - Signals: Clicked (activated), Changed (value / checked / index
 *     changed), Held (press-and-hold). Handlers are `void f(QItem &sender)`;
 *     cast the sender back: static_cast<QSlider &>(sender).P.Value.
 *---------------------------------------------------------------------------*/
#ifndef _QCONTROLS_H_
#define _QCONTROLS_H_

#include "qitem.h"
#include "qanim.h"

/* Word-wrap helpers: the line starting at p that fits Width (returns its
 * start, sets *Next to where the following line starts; nullptr at the end)
 * and the number of wrapped lines of Text. */
const char *QNextLine(const BFC_FONT *Font, const char *p, int32_t Width, const char **Next);
int32_t     QTextLines(const BFC_FONT *Font, const char *Text, int32_t Width);

/* Shared press feedback: ripple from the touch point + gentle scale. */
typedef struct tag_QRIPPLE
{
    int16_t X, Y, R;
    uint8_t A;
} TQRIPPLE;

class QFeedback
{
public:
    static void Press  (QItem &It, TQRIPPLE &Rp, const TQPOINTER &E, boolean Scale);
    static void Release(QItem &It, TQRIPPLE &Rp, boolean Scale);
    static void Paint  (QPainter &G, const TQRIPPLE &Rp, const QRect &r, int32_t Radius, QColor c);
};

/*============================================================================
 * QRectangle — the workhorse surface
 *============================================================================*/
class QRectangle : public QItemT<QRectangle>
{
public:
    static QRectangle &Create(QItem &Parent);
    /* A themed card: Surface, large radius, soft shadow. */
    static QRectangle &Card(QItem &Parent);

    QRectangle &Color(QColor c)                     { P.Color = c; P.Color2 = Q_TRANSPARENT; Update(); return *this; }
    QRectangle &Gradient(QColor c0, QColor c1, boolean Horizontal = false)
                                                    { P.Color = c0; P.Color2 = c1; P.Horizontal = Horizontal; Update(); return *this; }
    QRectangle &Radius(int32_t r)                   { P.Radius = static_cast<int16_t>(r); Update(); return *this; }
    QRectangle &Border(int32_t w, QColor c)         { P.BorderW = static_cast<uint8_t>(w); P.BorderColor = c; Update(); return *this; }
    QRectangle &Elevation(int32_t e)                { P.Elevation = static_cast<uint8_t>(e); Refresh(); return *this; }
    QRectangle &Glow(QColor c, int32_t Size = 10)   { P.GlowColor = c; P.GlowSize = static_cast<uint8_t>(Size); Refresh(); return *this; }
    QRectangle &Gloss(uint32_t Strength = 60)       { P.Gloss = static_cast<uint8_t>(Strength); Update(); return *this; }

    struct
    {
        QColor  Color = 0, Color2 = Q_TRANSPARENT;  /* Color2 ≠ 0 → gradient  */
        QColor  BorderColor = 0, GlowColor = 0;
        int16_t Radius = 0;
        uint8_t BorderW = 0, Elevation = 0, GlowSize = 0, Gloss = 0;
        boolean Horizontal = false;
    } P;

    static const TQITEMCLASS Meta;
private:
    void Refresh();
    static void Paint(QItem &Self, QPainter &G);
};

/*============================================================================
 * QLabel — text (single line with elide, or word-wrapped paragraph)
 *============================================================================*/
#define QLABEL_TEXT     48

class QLabel : public QItemT<QLabel>
{
public:
    static QLabel &Create(QItem &Parent, const char *Text = nullptr);

    QLabel &Text(const char *s);                    /* copied (≤ 47 chars)  */
    QLabel &TextRef(const char *s);                 /* static string, any length */
    QLabel &Number(int32_t v, const char *Suffix = nullptr);
    QLabel &Font(const BFC_FONT *f)                 { P.Font = f; Update(); return *this; }
    QLabel &Color(QColor c)                         { P.Color = c; Update(); return *this; }
    QLabel &Align(uint32_t a)                       { P.Align = static_cast<uint8_t>(a); Update(); return *this; }
    QLabel &Wrap(boolean w = true)                  { P.Wrap = w; Update(); return *this; }
    /* Resize to the text extent (single line). */
    QLabel &FitWidth();
    const char *Str() const { return (P.Ref != nullptr) ? P.Ref : Buf; }

    struct
    {
        const BFC_FONT *Font = nullptr;
        const char *Ref = nullptr;
        QColor  Color = 0;
        uint8_t Align = QA_LEFT | QA_VCENTER;
        boolean Wrap = false;
        int16_t LineGap = 2;
    } P;

    static const TQITEMCLASS Meta;
private:
    char Buf[QLABEL_TEXT] = { 0 };
    static void Paint(QItem &Self, QPainter &G);
};

/*============================================================================
 * QIcon — vector icon, optionally on a tinted disc ("avatar")
 *============================================================================*/
class QIcon : public QItemT<QIcon>
{
public:
    static QIcon &Create(QItem &Parent, uint32_t Id, int32_t Size = 24);
    QIcon &Id(uint32_t i)                           { P.Id = static_cast<uint8_t>(i); Update(); return *this; }
    QIcon &Color(QColor c)                          { P.Color = c; Update(); return *this; }
    QIcon &Background(QColor c)                     { P.Bg = c; Update(); return *this; }
    QIcon &GlyphSize(int32_t s)                     { P.Glyph = static_cast<int16_t>(s); Update(); return *this; }

    struct
    {
        QColor  Color = 0, Bg = Q_TRANSPARENT;
        int16_t Glyph = 24;
        uint8_t Id = QI_NONE;
    } P;
    static const TQITEMCLASS Meta;
private:
    static void Paint(QItem &Self, QPainter &G);
};

/*============================================================================
 * QImage — RGB565 bitmap (+ optional A8 alpha), e.g. from flash
 *============================================================================*/
class QImage : public QItemT<QImage>
{
public:
    static QImage &Create(QItem &Parent, const uint16_t *Px, int32_t w, int32_t h,
                          const uint8_t *Alpha = nullptr);
    struct
    {
        const uint16_t *Px = nullptr;
        const uint8_t  *Alpha = nullptr;
        int16_t ImgW = 0, ImgH = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    static void Paint(QItem &Self, QPainter &G);
};

/*============================================================================
 * QDivider / QBadge
 *============================================================================*/
class QDivider : public QItemT<QDivider>
{
public:
    static QDivider &Create(QItem &Parent, int32_t Inset = 0);
    struct { QColor Color = 0; int16_t Inset = 0; } P;
    static const TQITEMCLASS Meta;
private:
    static void Paint(QItem &Self, QPainter &G);
};

class QBadge : public QItemT<QBadge>
{
public:
    static QBadge &Create(QItem &Parent, int32_t Count = 0);
    QBadge &Count(int32_t n);                       /* 0 → small dot        */
    QBadge &Color(QColor c)                         { P.Color = c; Update(); return *this; }
    struct { QColor Color = 0, TextColor = 0; int32_t Count = 0; } P;
    static const TQITEMCLASS Meta;
private:
    char Buf[8] = { 0 };
    static void Paint(QItem &Self, QPainter &G);
};

/*============================================================================
 * QButton
 *============================================================================*/
typedef enum tag_QBSTYLE
{
    QB_FILLED,          /* accent gradient + gloss + shadow (primary action) */
    QB_TONAL,           /* tinted container (secondary action)              */
    QB_OUTLINED,        /* border only                                      */
    QB_TEXT,            /* no container (tertiary / dialog actions)         */
    QB_ELEVATED,        /* surface + shadow                                 */
    QB_GLASS            /* translucent white over colourful backgrounds     */
} TQBSTYLE;

#define QBUTTON_TEXT    24

class QButton : public QItemT<QButton>
{
public:
    static QButton &Create(QItem &Parent, const char *Text = nullptr);
    /* 40×40 round icon button (toolbar / back). */
    static QButton &IconButton(QItem &Parent, uint32_t Icon);
    /* 56×56 floating action button. */
    static QButton &Fab(QItem &Parent, uint32_t Icon);

    QButton &Text(const char *s);
    QButton &Icon(uint32_t Id)                      { P.Icon = static_cast<uint8_t>(Id); Update(); return *this; }
    QButton &Style(uint32_t s)                      { P.Style = static_cast<uint8_t>(s); ApplyStyle(); return *this; }
    /* Recolour (e.g. Danger for destructive actions). */
    QButton &Accent(QColor c)                       { P.Accent = c; P.AccentHigh = QLighter(c, 80); P.OnAccent = Q_WHITE; Update(); return *this; }
    QButton &Radius(int32_t r)                      { P.Radius = static_cast<int16_t>(r); Update(); return *this; }
    QButton &Checkable(boolean c = true)            { P.Checkable = c; return *this; }
    QButton &Checked(boolean c)                     { SetFlag(QF_CHECKED, c); return *this; }
    boolean  IsChecked() const                      { return HasFlag(QF_CHECKED); }

    struct
    {
        QColor   Accent = 0, AccentHigh = 0, OnAccent = 0;
        int16_t  Radius = -1;                       /* -1 → pill (H/2)      */
        uint8_t  Style = QB_FILLED, Icon = QI_NONE, Elevation = 0;
        boolean  Checkable = false;
        TQRIPPLE Ripple = { 0, 0, 0, 0 };
    } P;
    static const TQITEMCLASS Meta;
private:
    char Buf[QBUTTON_TEXT] = { 0 };
    void ApplyStyle();
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QHoldButton — QtQuick DelayButton: press and HOLD until the fill completes
 * to activate. For actions that are costly to trigger by accident (unlock,
 * open the gate, panic). Releasing early springs the fill back; a short tap
 * emits nothing but the optional OnTooShort hint.
 *   Clicked → activated.
 *============================================================================*/
class QHoldButton : public QItemT<QHoldButton>
{
public:
    static QHoldButton &Create(QItem &Parent, const char *Text, uint32_t Icon = QI_NONE);
    QHoldButton &Text(const char *s);
    QHoldButton &Icon(uint32_t Id)                  { P.Icon = static_cast<uint8_t>(Id); Update(); return *this; }
    QHoldButton &Accent(QColor c);
    QHoldButton &HoldTime(uint32_t Ms)              { P.HoldMs = static_cast<uint16_t>(Ms); return *this; }
    QHoldButton &OnTooShort(pQSLOT f)               { Short = f; return *this; }
    struct
    {
        int16_t Progress = 0;                       /* 0..4096 hold fill     */
        int16_t Flash = 0;                          /* success flash 0..256  */
        uint16_t HoldMs = 700;
        uint8_t Icon = QI_NONE;
        QColor  Accent = 0, OnAccent = 0, Track = 0, Fg = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    char    Buf[20] = { 0 };
    QAnimId Fill = 0;
    boolean Armed = false;
    uint32_t PressMs = 0;
    pQSLOT  Short = nullptr;
    static void    DoneCb(void *Ctx);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QDPad — remote-control direction pad: four arrows around an OK key.
 * Keys fire on PRESS (remote controls must feel instant), repeat while
 * held, and the whole pad doubles as a touchpad: swiping across it emits a
 * direction step every ~28 px (Apple TV style).
 *   Clicked → a key fired; read LastKey().
 *============================================================================*/
typedef enum tag_QDKEY { QDK_NONE, QDK_UP, QDK_RIGHT, QDK_DOWN, QDK_LEFT, QDK_OK } TQDKEY;

class QDPad : public QItemT<QDPad>
{
public:
    static QDPad &Create(QItem &Parent, int32_t Size = 124);
    uint32_t LastKey() const                        { return Key; }
    QDPad   &Accent(QColor c)                       { P.Accent = c; Update(); return *this; }
    struct
    {
        int16_t Glow = 0;                           /* pressed highlight     */
        uint8_t Zone = QDK_NONE;
        QColor  Accent = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    uint8_t Key = QDK_NONE;
    int16_t AccX = 0, AccY = 0;
    QAnimId Repeat = 0;
    uint32_t ZoneAt(int32_t x, int32_t y) const;
    void    Fire(uint32_t k);
    static void    RepeatCb(void *Ctx);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QSwitch — Material 3 switch, draggable
 *============================================================================*/
class QSwitch : public QItemT<QSwitch>
{
public:
    static QSwitch &Create(QItem &Parent, boolean Checked = false);
    QSwitch &Checked(boolean c, boolean Animate = true);
    boolean  IsChecked() const { return HasFlag(QF_CHECKED); }
    struct
    {
        int16_t Pos = 0;                            /* thumb 0..256          */
        int16_t Grow = 0;                           /* press grow 0..256     */
        QColor  OnColor = 0, OffColor = 0, ThumbOn = 0, ThumbOff = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    int16_t DragBase = 0;
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QCheckBox / QRadioButton
 *============================================================================*/
class QCheckBox : public QItemT<QCheckBox>
{
public:
    static QCheckBox &Create(QItem &Parent, const char *Text = nullptr, boolean Checked = false);
    QCheckBox &Checked(boolean c, boolean Animate = true);
    boolean    IsChecked() const { return HasFlag(QF_CHECKED); }
    struct
    {
        int16_t Progress = 0;                       /* check draw-on 0..256  */
        int16_t Halo = 0;                           /* press halo 0..256     */
        QColor  Color = 0;
        const char *Text = nullptr;
    } P;
    static const TQITEMCLASS Meta;
protected:
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

class QRadioButton : public QItemT<QRadioButton>
{
public:
    /* Radios with the same parent and Group number are mutually exclusive. */
    static QRadioButton &Create(QItem &Parent, const char *Text = nullptr, int32_t Group = 0);
    QRadioButton &Checked(boolean c, boolean Animate = true);
    boolean       IsChecked() const { return HasFlag(QF_CHECKED); }
    struct
    {
        int16_t Dot = 0;                            /* inner dot 0..256      */
        int16_t Halo = 0;
        int16_t Group = 0;
        QColor  Color = 0;
        const char *Text = nullptr;
    } P;
    static const TQITEMCLASS Meta;
private:
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QSlider
 *============================================================================*/
class QSlider : public QItemT<QSlider>
{
public:
    static QSlider &Create(QItem &Parent, int32_t Min = 0, int32_t Max = 100, int32_t Value = 0);
    QSlider &Range(int32_t Min, int32_t Max)        { P.Min = Min; P.Max = Max; return Value(P.Value, false); }
    QSlider &Value(int32_t v, boolean Animate = true);
    QSlider &Step(int32_t s)                        { P.Step = (s > 0) ? s : 1; return *this; }
    QSlider &Color(QColor c)                        { P.Color = c; Update(); return *this; }
    struct
    {
        int32_t Min = 0, Max = 100, Value = 0, Step = 1;
        int16_t Knob = 0;                           /* 0..4096 visual position */
        int16_t Halo = 0;                           /* 0..256                */
        QColor  Color = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    void SetFromX(int32_t x, boolean Animate);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QSpinBox  [ − ]  42  [ + ]
 *============================================================================*/
class QSpinBox : public QItemT<QSpinBox>
{
public:
    static QSpinBox &Create(QItem &Parent, int32_t Min = 0, int32_t Max = 99, int32_t Value = 0);
    QSpinBox &Value(int32_t v);
    QSpinBox &Range(int32_t Min, int32_t Max)       { P.Min = Min; P.Max = Max; return Value(P.Value); }
    QSpinBox &Step(int32_t s)                       { P.Step = (s > 0) ? s : 1; return *this; }
    QSpinBox &Wrap(boolean w = true)                { P.Wrap = w; return *this; }
    QSpinBox &Suffix(const char *s)                 { P.Suffix = s; Update(); return *this; }
    struct
    {
        int32_t Min = 0, Max = 99, Value = 0, Step = 1;
        int16_t Bump = 0;                           /* value slide offset    */
        int8_t  Side = 0;                           /* -1 / +1 pressed half  */
        boolean Wrap = false;
        const char *Suffix = nullptr;
    } P;
    static const TQITEMCLASS Meta;
private:
    QAnimId Repeat = 0;
    void    StepBy(int32_t Dir);
    static void    RepeatCb(void *Ctx);
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QDial — 270° gauge / rotary knob
 *============================================================================*/
class QDial : public QItemT<QDial>
{
public:
    static QDial &Create(QItem &Parent, int32_t Min = 0, int32_t Max = 100, int32_t Value = 0);
    QDial &Value(int32_t v, boolean Animate = true);
    QDial &Interactive(boolean i)                   { P.Interactive = i; return *this; }
    QDial &Ticks(int32_t n)                         { P.Ticks = static_cast<uint8_t>(n); Update(); return *this; }
    QDial &Color(QColor c)                          { P.Color = c; Update(); return *this; }
    QDial &Suffix(const char *s)                    { P.Suffix = s; Update(); return *this; }
    struct
    {
        int32_t Min = 0, Max = 100, Value = 0;
        int16_t Shown = 0;                          /* animated 0..4096      */
        int16_t Thickness = 12;
        uint8_t Ticks = 0;
        boolean Interactive = true;
        QColor  Color = 0;
        const char *Suffix = nullptr;
    } P;
    static const TQITEMCLASS Meta;
private:
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * Progress
 *============================================================================*/
class QProgressBar : public QItemT<QProgressBar>
{
public:
    static QProgressBar &Create(QItem &Parent, int32_t Value = 0);
    /* 0..1000 (per mille). */
    QProgressBar &Value(int32_t v, boolean Animate = true);
    QProgressBar &Indeterminate(boolean i = true);
    QProgressBar &Shimmer(boolean s = true);
    QProgressBar &Color(QColor c)                   { P.Color = c; Update(); return *this; }
    struct
    {
        int16_t Value = 0;                          /* 0..1000               */
        int16_t Phase = 0;                          /* 0..4096 loop          */
        boolean Indeterminate = false, Shimmer = false;
        QColor  Color = 0, Track = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    QAnimId Loop = 0;
    void    Restart();
    static void Paint(QItem &Self, QPainter &G);
};

class QProgressRing : public QItemT<QProgressRing>
{
public:
    static QProgressRing &Create(QItem &Parent, int32_t Value = 0);
    QProgressRing &Value(int32_t v, boolean Animate = true);   /* 0..1000   */
    QProgressRing &Thickness(int32_t t)             { P.Thickness = static_cast<int16_t>(t); Update(); return *this; }
    QProgressRing &ShowText(boolean s = true)       { P.ShowText = s; Update(); return *this; }
    QProgressRing &Color(QColor c)                  { P.Color = c; Update(); return *this; }
    struct
    {
        int16_t Value = 0, Thickness = 10;
        boolean ShowText = true;
        QColor  Color = 0, Track = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    static void Paint(QItem &Self, QPainter &G);
};

class QBusyIndicator : public QItemT<QBusyIndicator>
{
public:
    static QBusyIndicator &Create(QItem &Parent, int32_t Size = 48);
    QBusyIndicator &Running(boolean r);
    QBusyIndicator &Color(QColor c)                 { P.Color = c; Update(); return *this; }
    struct { int16_t Phase = 0; QColor Color = 0; int16_t Thickness = 5; } P;
    static const TQITEMCLASS Meta;
private:
    QAnimId Loop = 0;
    static void Paint(QItem &Self, QPainter &G);
};

class QPageIndicator : public QItemT<QPageIndicator>
{
public:
    static QPageIndicator &Create(QItem &Parent, int32_t Count);
    QPageIndicator &Current(int32_t i, boolean Animate = true);
    int32_t CurrentIndex() const { return (P.PosQ8 + 128) >> 8; }
    struct
    {
        int16_t Count = 0;
        int16_t PosQ8 = 0;                          /* index × 256, animated */
        QColor  Active = 0, Inactive = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

/*============================================================================
 * QTabBar — segmented control with a sliding indicator
 *============================================================================*/
#define QTAB_MAX        5

class QTabBar : public QItemT<QTabBar>
{
public:
    /* Tabs as "Day|Week|Month". */
    static QTabBar &Create(QItem &Parent, const char *Tabs);
    QTabBar &Current(int32_t i, boolean Animate = true);
    int32_t  CurrentIndex() const { return P.Current; }
    struct
    {
        int16_t Current = 0;
        int16_t IndX = 0;                           /* indicator x, animated */
        QColor  Track = 0, Indicator = 0, Text = 0, TextOn = 0;
    } P;
    static const TQITEMCLASS Meta;
private:
    char    Buf[48] = { 0 };
    uint8_t Count = 0;
    uint8_t Start[QTAB_MAX] = { 0 };
    static void    Paint(QItem &Self, QPainter &G);
    static boolean Pointer(QItem &Self, const TQPOINTER &E);
};

#endif /* _QCONTROLS_H_ */
