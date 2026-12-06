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
 * QAnim — QtQuick-style property animations, driven by the Quick engine
 * tick (QTICK_MS) and real elapsed time, so a busy frame drops frames but
 * never slows an animation down.
 *
 *   QtQuick                          Quick (C++)
 *   ─────────────────────────────    ─────────────────────────────────────────
 *   Behavior on x { NumberAnimation } QAnim::To(item, item.X, 120);
 *   NumberAnimation { from; to; … }  QAnim::Prop(item, item.Y).From(0).To(80)
 *                                        .Duration(400).Easing(QE_OUT_BACK).Start();
 *   ColorAnimation                   QAnim::To(rect, rect.Color, QHex(0xFF5722));
 *   SpringAnimation                  QAnim::Spring(item, item.X, 200);
 *   SequentialAnimation              QAnim::Sequential().Add(a).Add(b).Start();
 *   ParallelAnimation                QAnim::Parallel().Add(a).Add(b).Start();
 *   PauseAnimation / ScriptAction    QAnim::Pause(100)  /  QAnim::Call(fn, ctx)
 *   loops: Animation.Infinite        .Loops(QA_INFINITE).Alternate()
 *
 * Targets are fields of an item: uint8_t (Alpha), int16_t (X, Y, W, H,
 * ScaleQ8, component values), int32_t, or QColor. The owning item is
 * repainted automatically (geometry fields repaint the whole subtree at both
 * the old and the new place). Starting an animation on a field that is
 * already animating replaces it, continuing from the current value — that is
 * exactly QtQuick's Behavior. Springs keep their velocity when retargeted,
 * so dragging + spring-follow feels physical.
 *
 * Every animation on an item is cancelled when the item is destroyed, so a
 * callback never sees a freed item.
 *
 * QFx — ready-made effects built on QAnim (FadeIn/Out, PopIn, SlideIn,
 * Shake, Pulse, Blink). Use them for 90% of motion in screens.
 *---------------------------------------------------------------------------*/
#ifndef _QANIM_H_
#define _QANIM_H_

#include "qitem.h"

#define QANIM_MAX           40          /* concurrent slots (groups count)   */
#define QANIM_GROUPMAX      8           /* children per group                */
#define QA_INFINITE         (-1)

typedef uint32_t QAnimId;               /* 0 == none                         */
typedef void (*pQANIMDONE)(void *Ctx);

typedef enum tag_QVTYPE { QV_U8, QV_S16, QV_U16, QV_S32, QV_COLOR } TQVTYPE;

template<class T> struct QPropTraits;
template<> struct QPropTraits<uint8_t>  { static const uint8_t V = QV_U8;    };
template<> struct QPropTraits<int16_t>  { static const uint8_t V = QV_S16;   };
template<> struct QPropTraits<uint16_t> { static const uint8_t V = QV_U16;   };
template<> struct QPropTraits<int32_t>  { static const uint8_t V = QV_S32;   };
template<> struct QPropTraits<uint32_t> { static const uint8_t V = QV_COLOR; };   /* QColor */

typedef enum tag_QAKIND { QAK_NONE, QAK_NUMBER, QAK_SPRING, QAK_PAUSE, QAK_CALL,
                          QAK_SEQ, QAK_PAR } TQAKIND;

/* Plain description of one animation (what the builders fill in). */
typedef struct tag_QANIMSPEC
{
    uint8_t    Kind;
    uint8_t    VType;
    uint8_t    Easing;
    boolean    HasFrom;
    boolean    Alternate;
    void      *Target;
    QItem     *Item;
    int32_t    From, To;
    uint32_t   Duration, Delay;
    int32_t    Loops;
    uint16_t   Stiffness, Damping;
    pQANIMDONE OnDone;
    void      *Ctx;
} TQANIMSPEC;

class QAnimBuilder
{
public:
    explicit QAnimBuilder(const TQANIMSPEC &s) : Spec(s) {}
    QAnimBuilder &From(int32_t v)          { Spec.From = v; Spec.HasFrom = true; return *this; }
    QAnimBuilder &To(int32_t v)            { Spec.To = v; return *this; }
    QAnimBuilder &Duration(uint32_t Ms)    { Spec.Duration = Ms; return *this; }
    QAnimBuilder &Easing(uint32_t e)       { Spec.Easing = static_cast<uint8_t>(e); return *this; }
    QAnimBuilder &Delay(uint32_t Ms)       { Spec.Delay = Ms; return *this; }
    QAnimBuilder &Loops(int32_t n)         { Spec.Loops = n; return *this; }
    QAnimBuilder &Alternate(boolean a = true) { Spec.Alternate = a; return *this; }
    QAnimBuilder &Spring(uint32_t Stiffness, uint32_t Damping)
    {
        Spec.Kind = QAK_SPRING;
        Spec.Stiffness = static_cast<uint16_t>(Stiffness);
        Spec.Damping = static_cast<uint16_t>(Damping);
        return *this;
    }
    QAnimBuilder &OnFinished(pQANIMDONE f, void *Ctx = nullptr) { Spec.OnDone = f; Spec.Ctx = Ctx; return *this; }
    QAnimId Start();
    const TQANIMSPEC &GetSpec() const { return Spec; }
private:
    TQANIMSPEC Spec;
};

class QGroupBuilder
{
public:
    explicit QGroupBuilder(uint8_t Kind);
    QGroupBuilder &Add(const QAnimBuilder &a);
    QGroupBuilder &Loops(int32_t n)        { Spec.Loops = n; return *this; }
    QGroupBuilder &OnFinished(pQANIMDONE f, void *Ctx = nullptr) { Spec.OnDone = f; Spec.Ctx = Ctx; return *this; }
    QAnimId Start();
private:
    TQANIMSPEC Spec;
    TQANIMSPEC Child[QANIM_GROUPMAX];
    uint8_t    Count;
};

class QAnim
{
public:
    /* Fluent builder for any field of an item. */
    template<class T> static QAnimBuilder Prop(QItem &It, T &Field)
    {
        return QAnimBuilder(MakeSpec(&It, &Field, QPropTraits<T>::V));
    }
    /* Behavior-style: animate from the current value to To. */
    template<class T> static QAnimId To(QItem &It, T &Field, int32_t ToValue,
                                        uint32_t Ms = 250, uint32_t Easing = QE_OUT_CUBIC)
    {
        return Prop(It, Field).To(ToValue).Duration(Ms).Easing(Easing).Start();
    }
    template<class T> static QAnimId FromTo(QItem &It, T &Field, int32_t FromValue, int32_t ToValue,
                                            uint32_t Ms = 250, uint32_t Easing = QE_OUT_CUBIC)
    {
        return Prop(It, Field).From(FromValue).To(ToValue).Duration(Ms).Easing(Easing).Start();
    }
    /* Physics: stiffness ≈ 1/s² (100 soft … 600 snappy), damping ≈ 1/s
     * (critical ≈ 2·sqrt(stiffness); lower bounces). */
    template<class T> static QAnimId Spring(QItem &It, T &Field, int32_t ToValue,
                                            uint32_t Stiffness = 220, uint32_t Damping = 22)
    {
        return Prop(It, Field).To(ToValue).Spring(Stiffness, Damping).Start();
    }
    static QAnimBuilder  Pause(uint32_t Ms);
    static QAnimBuilder  Call(pQANIMDONE Fn, void *Ctx = nullptr);
    static QGroupBuilder Sequential() { return QGroupBuilder(QAK_SEQ); }
    static QGroupBuilder Parallel()   { return QGroupBuilder(QAK_PAR); }

    static void    Stop(QAnimId Id);            /* no OnFinished            */
    static void    Complete(QAnimId Id);        /* jump to end + OnFinished */
    static boolean IsRunning(QAnimId Id);
    static void    StopFor(QItem *It);          /* every animation on It    */
    static void    StopField(const void *Field);
    static int32_t ActiveCount();

    /* Engine entry point: advance everything. True while work remains. */
    static boolean Step(uint32_t NowMs);

    static TQANIMSPEC MakeSpec(QItem *It, void *Field, uint8_t VType);
    static QAnimId    Launch(const TQANIMSPEC &s);
    static QAnimId    LaunchGroup(const TQANIMSPEC &g, const TQANIMSPEC *Children, uint32_t n);
};

/*============================================================================
 * QFx — one-call effects
 *============================================================================*/
typedef enum tag_QEDGE { QEDGE_LEFT, QEDGE_RIGHT, QEDGE_TOP, QEDGE_BOTTOM } TQEDGE;

class QFx
{
public:
    static QAnimId FadeIn (QItem &It, uint32_t Ms = 220);
    /* Fade out, then hide (Hide) or destroy (Destroy) the item. */
    static QAnimId FadeOut(QItem &It, uint32_t Ms = 180, boolean Destroy = false);
    /* Scale 0.85 → 1 with overshoot + fade in: dialogs, badges, FABs. */
    static QAnimId PopIn  (QItem &It, uint32_t Ms = 320);
    /* Slide in from an edge of the parent by Distance px, with fade. */
    static QAnimId SlideIn(QItem &It, TQEDGE From, int32_t Distance = 40, uint32_t Ms = 300);
    /* Horizontal "no" shake (wrong PIN, invalid action). */
    static QAnimId Shake  (QItem &It, int32_t Amplitude = 10, uint32_t Ms = 420);
    /* Gentle breathing scale, forever (call QAnim::Stop on the id). */
    static QAnimId Pulse  (QItem &It, uint32_t PeriodMs = 1200, uint32_t ScaleQ8 = 272);
    static QAnimId Blink  (QItem &It, uint32_t PeriodMs = 900);
    /* Cascade children in (staggered SlideIn) — list/grid entrance. */
    static void    Stagger(QItem &Parent, uint32_t StepMs = 45, uint32_t Ms = 320);
private:
    static void HideCb(void *Ctx);
    static void DestroyCb(void *Ctx);
};

#endif /* _QANIM_H_ */
