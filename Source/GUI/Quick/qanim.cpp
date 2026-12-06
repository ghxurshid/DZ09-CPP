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
 * QAnim / QFx — see qanim.h.
 *
 * Storage: one fixed pool of slots. A handle is (generation << 8 | index),
 * so a stale handle to a recycled slot is simply "not running". Group
 * children live in the same pool, flagged with their parent's index; only
 * top-level slots are stepped by the engine, groups step their children.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "qanim.h"

namespace
{
    enum { ST_FREE = 0, ST_PENDING, ST_RUNNING, ST_DONE };
    const uint8_t NOPARENT = 0xFF;

    struct TSlot
    {
        TQANIMSPEC S;
        uint16_t   Gen;
        uint8_t    State;
        uint8_t    Parent;
        boolean    Reversed;
        uint8_t    N, Cur;
        uint8_t    Ch[QANIM_GROUPMAX];
        uint32_t   StartMs;
        uint32_t   AuxMs;           /* spring: last step; seq: next start    */
        int32_t    LoopsLeft;
        int32_t    PosQ8, VelQ8;    /* spring state                          */
    };

    TSlot Slots[QANIM_MAX];

    QAnimId HandleOf(uint32_t i) { return (static_cast<uint32_t>(Slots[i].Gen) << 8) | i; }

    TSlot *FromHandle(QAnimId Id)
    {
        const uint32_t i = Id & 0xFFu;
        if ((Id == 0) || (i >= QANIM_MAX)) return nullptr;
        TSlot &s = Slots[i];
        if ((s.State == ST_FREE) || (s.Gen != (Id >> 8))) return nullptr;
        return &s;
    }

    int32_t Alloc()
    {
        for (int32_t i = 0; i < QANIM_MAX; ++i)
            if (Slots[i].State == ST_FREE)
            {
                const uint16_t g = static_cast<uint16_t>(Slots[i].Gen + 1u);
                memset(&Slots[i], 0, sizeof(TSlot));
                Slots[i].Gen    = (g == 0) ? 1 : g;
                Slots[i].Parent = NOPARENT;
                return i;
            }
        DebugPrint("QAnim: pool exhausted\r\n");
        return -1;
    }

    void Release(uint32_t i)
    {
        TSlot &s = Slots[i];
        if ((s.S.Kind == QAK_SEQ) || (s.S.Kind == QAK_PAR))
            for (uint32_t k = 0; k < s.N; ++k) Slots[s.Ch[k]].State = ST_FREE;
        s.State = ST_FREE;
    }

    int32_t Read(const TQANIMSPEC &s)
    {
        switch (s.VType)
        {
        case QV_U8:  return *static_cast<uint8_t *>(s.Target);
        case QV_S16: return *static_cast<int16_t *>(s.Target);
        case QV_U16: return *static_cast<uint16_t *>(s.Target);
        default:     return *static_cast<int32_t *>(s.Target);
        }
    }

    boolean IsGeometry(const QItem *It, const void *f)
    {
        return (f == &It->X) || (f == &It->Y) || (f == &It->W) || (f == &It->H) ||
               (f == &It->Alpha) || (f == &It->ScaleQ8);
    }

    void Apply(const TQANIMSPEC &s, int32_t v)
    {
        if (s.Target == nullptr) return;
        if (Read(s) == v) return;
        QItem *It = s.Item;
        const boolean Geo = (It != nullptr) && IsGeometry(It, s.Target);
        if (Geo) It->UpdateTree();
        switch (s.VType)
        {
        case QV_U8:  *static_cast<uint8_t *>(s.Target)  = static_cast<uint8_t>(QClamp<int32_t>(v, 0, 255)); break;
        case QV_S16: *static_cast<int16_t *>(s.Target)  = static_cast<int16_t>(v); break;
        case QV_U16: *static_cast<uint16_t *>(s.Target) = static_cast<uint16_t>(v); break;
        default:     *static_cast<int32_t *>(s.Target)  = v; break;
        }
        if (It != nullptr)
        {
            if (Geo) It->UpdateTree();
            else     It->Update();
        }
    }

    int32_t Interp(const TQANIMSPEC &s, int32_t e)
    {
        if (s.VType != QV_COLOR) return s.From + (((s.To - s.From) * e) >> 12);
        uint32_t Out = 0;
        for (uint32_t sh = 0; sh < 32; sh += 8)
        {
            const int32_t a = static_cast<int32_t>((static_cast<uint32_t>(s.From) >> sh) & 0xFFu);
            const int32_t b = static_cast<int32_t>((static_cast<uint32_t>(s.To)   >> sh) & 0xFFu);
            const int32_t c = QClamp<int32_t>(a + (((b - a) * e) >> 12), 0, 255);
            Out |= static_cast<uint32_t>(c) << sh;
        }
        return static_cast<int32_t>(Out);
    }

    void StopOthersOnField(const void *Field, int32_t Except, uint8_t ExceptParent)
    {
        if (Field == nullptr) return;
        for (int32_t i = 0; i < QANIM_MAX; ++i)
        {
            TSlot &s = Slots[i];
            if ((i == Except) || (s.State != ST_RUNNING) || (s.S.Target != Field)) continue;
            if ((ExceptParent != NOPARENT) && (s.Parent == ExceptParent)) continue;
            if (s.Parent == NOPARENT) Release(static_cast<uint32_t>(i));
            else s.State = ST_DONE;
        }
    }

    void StartSlot(uint32_t i, uint32_t StartMs)
    {
        TSlot &s = Slots[i];
        s.State     = ST_RUNNING;
        s.StartMs   = StartMs;
        s.AuxMs     = StartMs;
        s.Reversed  = false;
        s.LoopsLeft = (s.S.Loops == 0) ? 1 : s.S.Loops;
        if (s.S.Target != nullptr)
        {
            if (s.Parent != NOPARENT) StopOthersOnField(s.S.Target, static_cast<int32_t>(i), s.Parent);
            if (!s.S.HasFrom) s.S.From = Read(s.S);
            s.PosQ8 = Read(s.S) << 8;
            s.VelQ8 = 0;
            if (s.S.HasFrom && (s.S.Delay == 0) && (s.S.Kind == QAK_NUMBER)) Apply(s.S, s.S.From);
        }
        if ((s.S.Kind == QAK_SEQ) || (s.S.Kind == QAK_PAR))
        {
            s.Cur = 0;
            for (uint32_t k = 0; k < s.N; ++k) Slots[s.Ch[k]].State = ST_PENDING;
        }
    }

    boolean StepSlot(uint32_t i, uint32_t Now);

    void FinishChild(uint32_t c)
    {
        TSlot &s = Slots[c];
        s.State = ST_DONE;
        if (s.S.OnDone != nullptr) s.S.OnDone(s.S.Ctx);
    }

    uint32_t EndTime(const TSlot &s, uint32_t Now)
    {
        if ((s.S.Kind == QAK_NUMBER) || (s.S.Kind == QAK_PAUSE))
        {
            const uint32_t e = s.StartMs + s.S.Delay + s.S.Duration;
            return (static_cast<int32_t>(Now - e) >= 0) ? e : Now;
        }
        return Now;
    }

    boolean StepGroup(uint32_t i, uint32_t Now)
    {
        TSlot &g = Slots[i];
        if (static_cast<int32_t>(Now - g.StartMs) < static_cast<int32_t>(g.S.Delay)) return true;

        if (g.S.Kind == QAK_SEQ)
        {
            if (g.Cur == 0 && Slots[g.Ch[0]].State == ST_PENDING) g.AuxMs = g.StartMs + g.S.Delay;
            while (g.Cur < g.N)
            {
                const uint32_t c = g.Ch[g.Cur];
                if (Slots[c].State == ST_PENDING) StartSlot(c, g.AuxMs);
                if ((Slots[c].State == ST_RUNNING) && StepSlot(c, Now)) return true;
                g.AuxMs = EndTime(Slots[c], Now);
                if (Slots[c].State == ST_RUNNING) FinishChild(c);
                g.Cur++;
            }
        }
        else
        {
            boolean Any = false;
            for (uint32_t k = 0; k < g.N; ++k)
            {
                const uint32_t c = g.Ch[k];
                if (Slots[c].State == ST_PENDING) StartSlot(c, g.StartMs + g.S.Delay);
                if (Slots[c].State != ST_RUNNING) continue;
                if (StepSlot(c, Now)) Any = true;
                else FinishChild(c);
            }
            if (Any) return true;
        }
        if ((g.LoopsLeft == QA_INFINITE) || (--g.LoopsLeft > 0))
        {
            g.StartMs = Now;
            g.S.Delay = 0;
            g.Cur = 0;
            for (uint32_t k = 0; k < g.N; ++k) Slots[g.Ch[k]].State = ST_PENDING;
            return true;
        }
        return false;
    }

    boolean StepSlot(uint32_t i, uint32_t Now)
    {
        TSlot &s = Slots[i];
        switch (s.S.Kind)
        {
        case QAK_NUMBER:
        {
            const uint32_t El = Now - s.StartMs;
            if (static_cast<int32_t>(El) < static_cast<int32_t>(s.S.Delay)) return true;
            const uint32_t t = El - s.S.Delay;
            if ((s.S.Duration == 0) || (t >= s.S.Duration))
            {
                Apply(s.S, Interp(s.S, s.Reversed ? 0 : QONE));
                if ((s.LoopsLeft == QA_INFINITE) || (--s.LoopsLeft > 0))
                {
                    s.StartMs = (s.S.Duration == 0) ? Now : (s.StartMs + s.S.Delay + s.S.Duration);
                    s.S.Delay = 0;
                    if (s.S.Alternate) s.Reversed = !s.Reversed;
                    return true;
                }
                return false;
            }
            int32_t p = static_cast<int32_t>((t << 12) / s.S.Duration);
            if (s.Reversed) p = QONE - p;
            Apply(s.S, Interp(s.S, QEase(s.S.Easing, p)));
            return true;
        }
        case QAK_SPRING:
        {
            int32_t dt = static_cast<int32_t>(Now - s.AuxMs);
            s.AuxMs = Now;
            if (dt > 64) dt = 64;
            const int32_t T = s.S.To << 8;
            const int32_t k = s.S.Stiffness, c = s.S.Damping;
            while (dt > 0)
            {
                const int32_t h = (dt > 4) ? 4 : dt;
                const int32_t Dx  = QClamp<int32_t>(s.PosQ8 - T, -256000, 256000);
                const int32_t Acc = -k * Dx - c * s.VelQ8;
                s.VelQ8 = QClamp<int32_t>(s.VelQ8 + (Acc * h) / 1000, -1000000, 1000000);
                s.PosQ8 += (s.VelQ8 * h) / 1000;
                dt -= h;
            }
            if ((QAbs(s.PosQ8 - T) < 64) && (QAbs(s.VelQ8) < 2560))
            {
                s.PosQ8 = T;
                Apply(s.S, s.S.To);
                return false;
            }
            Apply(s.S, (s.PosQ8 + 128) >> 8);
            return true;
        }
        case QAK_PAUSE:
            return static_cast<int32_t>(Now - s.StartMs) < static_cast<int32_t>(s.S.Delay + s.S.Duration);
        case QAK_CALL:
            return false;                               /* OnDone is the action */
        case QAK_SEQ:
        case QAK_PAR:
            return StepGroup(i, Now);
        default:
            return false;
        }
    }

    void Finish(uint32_t i)
    {
        const pQANIMDONE Cb  = Slots[i].S.OnDone;
        void            *Ctx = Slots[i].S.Ctx;
        Release(i);
        if (Cb != nullptr) Cb(Ctx);
    }

    void CompleteSlot(uint32_t i)
    {
        TSlot &s = Slots[i];
        if ((s.S.Kind == QAK_NUMBER) && (s.S.Target != nullptr))
        {
            /* An even number of alternating loops ends back at From. */
            const boolean Back = s.S.Alternate && (s.S.Loops > 0) && ((s.S.Loops & 1) == 0);
            Apply(s.S, Back ? s.S.From : s.S.To);
        }
        else if ((s.S.Kind == QAK_SPRING) && (s.S.Target != nullptr)) Apply(s.S, s.S.To);
        else if ((s.S.Kind == QAK_SEQ) || (s.S.Kind == QAK_PAR))
            for (uint32_t k = 0; k < s.N; ++k)
            {
                const uint32_t c = s.Ch[k];
                if (Slots[c].State == ST_DONE) continue;
                CompleteSlot(c);
                if (Slots[c].S.OnDone != nullptr) Slots[c].S.OnDone(Slots[c].S.Ctx);
                Slots[c].State = ST_DONE;
            }
    }
}

/*============================================================================
 * Builders
 *============================================================================*/
QAnimId QAnimBuilder::Start()
{
    return QAnim::Launch(Spec);
}

QGroupBuilder::QGroupBuilder(uint8_t Kind) : Count(0)
{
    memset(&Spec, 0, sizeof(Spec));
    Spec.Kind  = Kind;
    Spec.Loops = 1;
}

QGroupBuilder &QGroupBuilder::Add(const QAnimBuilder &a)
{
    if (Count < QANIM_GROUPMAX) Child[Count++] = a.GetSpec();
    else DebugPrint("QAnim: group full\r\n");
    return *this;
}

QAnimId QGroupBuilder::Start()
{
    return QAnim::LaunchGroup(Spec, Child, Count);
}

/*============================================================================
 * QAnim
 *============================================================================*/
TQANIMSPEC QAnim::MakeSpec(QItem *It, void *Field, uint8_t VType)
{
    TQANIMSPEC s;
    memset(&s, 0, sizeof(s));
    s.Kind     = QAK_NUMBER;
    s.VType    = VType;
    s.Easing   = QE_OUT_CUBIC;
    s.Target   = Field;
    s.Item     = It;
    s.Duration = 250;
    s.Loops    = 1;
    s.Stiffness = 220;
    s.Damping   = 22;
    return s;
}

QAnimBuilder QAnim::Pause(uint32_t Ms)
{
    TQANIMSPEC s = MakeSpec(nullptr, nullptr, QV_S32);
    s.Kind = QAK_PAUSE;
    s.Duration = Ms;
    return QAnimBuilder(s);
}

QAnimBuilder QAnim::Call(pQANIMDONE Fn, void *Ctx)
{
    TQANIMSPEC s = MakeSpec(nullptr, nullptr, QV_S32);
    s.Kind = QAK_CALL;
    s.Duration = 0;
    s.OnDone = Fn;
    s.Ctx = Ctx;
    return QAnimBuilder(s);
}

QAnimId QAnim::Launch(const TQANIMSPEC &Spec)
{
    /* Never animate an item that is already being torn down. */
    if ((Spec.Item != nullptr) && Spec.Item->HasFlag(QF_DEAD)) return 0;

    if ((Spec.Kind == QAK_SPRING) && (Spec.Target != nullptr))
    {
        /* Retarget a running spring, keeping its momentum. */
        for (uint32_t i = 0; i < QANIM_MAX; ++i)
            if ((Slots[i].State == ST_RUNNING) && (Slots[i].Parent == NOPARENT) &&
                (Slots[i].S.Kind == QAK_SPRING) && (Slots[i].S.Target == Spec.Target))
            {
                Slots[i].S.To = Spec.To;
                Slots[i].S.Stiffness = Spec.Stiffness;
                Slots[i].S.Damping = Spec.Damping;
                Slots[i].S.OnDone = Spec.OnDone;
                Slots[i].S.Ctx = Spec.Ctx;
                QEngine::Wake();
                return HandleOf(i);
            }
    }
    if (Spec.Target != nullptr) StopOthersOnField(Spec.Target, -1, NOPARENT);

    const int32_t i = Alloc();
    if (i < 0) return 0;
    Slots[i].S = Spec;
    StartSlot(static_cast<uint32_t>(i), QEngine::NowMs());
    QEngine::Wake();
    return HandleOf(static_cast<uint32_t>(i));
}

QAnimId QAnim::LaunchGroup(const TQANIMSPEC &g, const TQANIMSPEC *Children, uint32_t n)
{
    if (n == 0) return 0;
    for (uint32_t k = 0; k < n; ++k)
        if ((Children[k].Item != nullptr) && Children[k].Item->HasFlag(QF_DEAD)) return 0;
    const int32_t gi = Alloc();
    if (gi < 0) return 0;
    Slots[gi].S = g;
    Slots[gi].State = ST_RUNNING;               /* reserve while allocating */
    for (uint32_t k = 0; k < n; ++k)
    {
        const int32_t ci = Alloc();
        if (ci < 0)
        {
            Release(static_cast<uint32_t>(gi));
            return 0;
        }
        Slots[ci].S      = Children[k];
        Slots[ci].State  = ST_PENDING;
        Slots[ci].Parent = static_cast<uint8_t>(gi);
        Slots[gi].Ch[k]  = static_cast<uint8_t>(ci);
        Slots[gi].N      = static_cast<uint8_t>(k + 1);
    }
    StartSlot(static_cast<uint32_t>(gi), QEngine::NowMs());
    QEngine::Wake();
    return HandleOf(static_cast<uint32_t>(gi));
}

void QAnim::Stop(QAnimId Id)
{
    TSlot *s = FromHandle(Id);
    if ((s != nullptr) && (s->Parent == NOPARENT)) Release(Id & 0xFFu);
}

void QAnim::Complete(QAnimId Id)
{
    TSlot *s = FromHandle(Id);
    if ((s == nullptr) || (s->Parent != NOPARENT)) return;
    CompleteSlot(Id & 0xFFu);
    Finish(Id & 0xFFu);
}

boolean QAnim::IsRunning(QAnimId Id)
{
    TSlot *s = FromHandle(Id);
    return (s != nullptr) && (s->State == ST_RUNNING);
}

void QAnim::StopFor(QItem *It)
{
    if (It == nullptr) return;
    for (uint32_t i = 0; i < QANIM_MAX; ++i)
    {
        TSlot &s = Slots[i];
        if ((s.State == ST_FREE) || (s.S.Item != It)) continue;
        if (s.Parent == NOPARENT)
        {
            if ((s.S.Kind == QAK_SEQ) || (s.S.Kind == QAK_PAR)) continue;
            Release(i);
        }
        else
        {
            s.State    = ST_DONE;
            s.S.Target = nullptr;
            s.S.Item   = nullptr;
            s.S.OnDone = nullptr;
        }
    }
    /* Effects pass the item as callback context — drop those too. */
    for (uint32_t i = 0; i < QANIM_MAX; ++i)
        if ((Slots[i].State != ST_FREE) && (Slots[i].S.Ctx == It)) Slots[i].S.OnDone = nullptr;
}

void QAnim::StopField(const void *Field)
{
    StopOthersOnField(Field, -1, NOPARENT);
}

int32_t QAnim::ActiveCount()
{
    int32_t n = 0;
    for (uint32_t i = 0; i < QANIM_MAX; ++i)
        if ((Slots[i].State != ST_FREE) && (Slots[i].Parent == NOPARENT)) ++n;
    return n;
}

boolean QAnim::Step(uint32_t Now)
{
    boolean Any = false;
    for (uint32_t i = 0; i < QANIM_MAX; ++i)
    {
        if ((Slots[i].State != ST_RUNNING) || (Slots[i].Parent != NOPARENT)) continue;
        if (StepSlot(i, Now)) Any = true;
        else Finish(i);
    }
    /* A callback may have started new work. */
    if (!Any) Any = (ActiveCount() != 0);
    return Any;
}

/*============================================================================
 * QFx
 *============================================================================*/
void QFx::HideCb(void *Ctx)
{
    QItem *It = static_cast<QItem *>(Ctx);
    It->SetShown(false);
    It->Alpha = 255;                    /* a later SetShown(true) shows it fully */
}

void QFx::DestroyCb(void *Ctx)
{
    static_cast<QItem *>(Ctx)->Destroy();
}

QAnimId QFx::FadeIn(QItem &It, uint32_t Ms)
{
    It.SetShown(true);
    return QAnim::Prop(It, It.Alpha).From(0).To(255).Duration(Ms).Easing(QE_OUT_CUBIC).Start();
}

QAnimId QFx::FadeOut(QItem &It, uint32_t Ms, boolean Destroy)
{
    return QAnim::Prop(It, It.Alpha).To(0).Duration(Ms).Easing(QE_IN_CUBIC)
           .OnFinished(Destroy ? &QFx::DestroyCb : &QFx::HideCb, &It).Start();
}

QAnimId QFx::PopIn(QItem &It, uint32_t Ms)
{
    It.SetShown(true);
    return QAnim::Parallel()
           .Add(QAnim::Prop(It, It.ScaleQ8).From(218).To(256).Duration(Ms).Easing(QE_OUT_BACK))
           .Add(QAnim::Prop(It, It.Alpha).From(0).To(255).Duration((Ms * 2) / 3).Easing(QE_OUT_CUBIC))
           .Start();
}

QAnimId QFx::SlideIn(QItem &It, TQEDGE From, int32_t Distance, uint32_t Ms)
{
    It.SetShown(true);
    const boolean Horiz = (From == QEDGE_LEFT) || (From == QEDGE_RIGHT);
    const int32_t Sign  = ((From == QEDGE_LEFT) || (From == QEDGE_TOP)) ? -1 : 1;
    int16_t &Axis = Horiz ? It.X : It.Y;
    const int32_t Home = Axis;
    return QAnim::Parallel()
           .Add(QAnim::Prop(It, Axis).From(Home + Sign * Distance).To(Home).Duration(Ms)
                .Easing(QE_EMPHASIZED_DECELERATE))
           .Add(QAnim::Prop(It, It.Alpha).From(0).To(255).Duration((Ms * 2) / 3).Easing(QE_OUT_CUBIC))
           .Start();
}

QAnimId QFx::Shake(QItem &It, int32_t A, uint32_t Ms)
{
    const int32_t x0 = It.X;
    const uint32_t s = Ms / 6;
    return QAnim::Sequential()
           .Add(QAnim::Prop(It, It.X).To(x0 + A).Duration(s).Easing(QE_OUT_SINE))
           .Add(QAnim::Prop(It, It.X).To(x0 - A).Duration(s).Easing(QE_INOUT_SINE))
           .Add(QAnim::Prop(It, It.X).To(x0 + (A * 2) / 3).Duration(s).Easing(QE_INOUT_SINE))
           .Add(QAnim::Prop(It, It.X).To(x0 - A / 3).Duration(s).Easing(QE_INOUT_SINE))
           .Add(QAnim::Prop(It, It.X).To(x0).Duration(2 * s).Easing(QE_OUT_SINE))
           .Start();
}

QAnimId QFx::Pulse(QItem &It, uint32_t PeriodMs, uint32_t ScaleQ8)
{
    return QAnim::Prop(It, It.ScaleQ8).From(256).To(static_cast<int32_t>(ScaleQ8)).Duration(PeriodMs / 2)
           .Easing(QE_INOUT_SINE).Loops(QA_INFINITE).Alternate().Start();
}

QAnimId QFx::Blink(QItem &It, uint32_t PeriodMs)
{
    return QAnim::Prop(It, It.Alpha).From(255).To(70).Duration(PeriodMs / 2)
           .Easing(QE_INOUT_SINE).Loops(QA_INFINITE).Alternate().Start();
}

void QFx::Stagger(QItem &Parent, uint32_t StepMs, uint32_t Ms)
{
    uint32_t k = 0;
    for (QItem *c = Parent.FirstChild(); c != nullptr; c = c->NextSibling())
    {
        if (!c->IsShown()) continue;
        const uint8_t a = c->Alpha;
        c->SetAlpha(0);
        const int32_t y = c->Y;
        const QAnimId Id = QAnim::Parallel()
            .Add(QAnim::Prop(*c, c->Y).From(y + 18).To(y).Duration(Ms).Delay(k * StepMs)
                 .Easing(QE_EMPHASIZED_DECELERATE))
            .Add(QAnim::Prop(*c, c->Alpha).From(0).To(a).Duration(Ms).Delay(k * StepMs)
                 .Easing(QE_OUT_CUBIC))
            .Start();
        if (Id == 0) c->SetAlpha(a);           /* pool full: just show it */
        ++k;
    }
}
