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
 * RemoteUi — see remoteui.h.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "remoteui.h"
#include "navigator.h"

namespace
{
    boolean  FailOpen = false;
    int32_t  FailDev = 0, FailArg = 0;
    uint32_t FailCmd = 0;
    boolean  FailOffline = false;
    char     FailMsg[96];

    void Cat(char *Dst, uint32_t Size, const char *s)
    {
        uint32_t n = 0;
        while ((n < Size) && Dst[n]) ++n;
        while (s && *s && (n + 1 < Size)) Dst[n++] = *s++;
        if (n < Size) Dst[n] = 0;
    }
}

/*============================================================================
 * Visual language
 *============================================================================*/
uint32_t RemoteUi::IconOf(uint32_t Type)
{
    static const uint8_t I[RDT_COUNT] = { QI_CAR, QI_TV, QI_SNOWFLAKE, QI_BULB, QI_GARAGE, QI_SPEAKER };
    return (Type < RDT_COUNT) ? static_cast<uint32_t>(I[Type]) : static_cast<uint32_t>(QI_INFO);
}

QColor RemoteUi::TintOf(uint32_t Type)
{
    static const QColor C[RDT_COUNT] = { QHex(0xEF4565), QHex(0x7F5AF0), QHex(0x3DA9FC),
                                         QHex(0xFFB020), QHex(0x2CB67D), QHex(0xF25F4C) };
    return (Type < RDT_COUNT) ? C[Type] : QStyle::Get().Primary;
}

uint32_t RemoteUi::SceneIcon(int32_t Scene)
{
    static const uint8_t I[4] = { QI_LOCK, QI_HOME, QI_PLAY, QI_MOON };
    return ((Scene >= 0) && (Scene < 4)) ? static_cast<uint32_t>(I[Scene]) : static_cast<uint32_t>(QI_STAR);
}

QColor RemoteUi::SignalColor(const TRDEVICE &d)
{
    const TQSTYLE &s = QStyle::Get();
    if (!d.Online)      return s.Danger;
    if (d.Signal < 50)  return s.Warning;
    return s.Success;
}

QLabel &RemoteUi::Header(QItem &Root, const char *Title)
{
    QButton::IconButton(Root, QI_ARROW_BACK).At(2, 2).OnClicked(&RemoteUi::OnBack);
    return QLabel::Create(Root, Title).Font(QStyle::Get().FontTitle).Geometry(46, 2, 128, 40);
}

void RemoteUi::OnBack(QItem &)
{
    Nav.Pop();
}

/*============================================================================
 * Failure dialog
 *============================================================================*/
void RemoteUi::ShowFailure(QScene &Scene, int32_t Dev, uint32_t Cmd, int32_t Arg)
{
    if (FailOpen || (Dev < 0)) return;
    const TRDEVICE &d = Hub.Device(Dev);
    FailDev = Dev;
    FailCmd = Cmd;
    FailArg = Arg;
    FailOffline = !d.Online;
    FailMsg[0] = 0;
    Cat(FailMsg, sizeof(FailMsg), d.Name);
    if (FailOffline) Cat(FailMsg, sizeof(FailMsg), " is off or out of range.");
    else             Cat(FailMsg, sizeof(FailMsg), ": weak signal. Move closer.");
    FailOpen = true;
    QDialog::Show(Scene, FailOffline ? "Offline" : "No reply", FailMsg,
                  FailOffline ? "Connect" : "Retry", "Close", &RemoteUi::OnFailAnswer);
}

void RemoteUi::ResetFailure()
{
    FailOpen = false;
}

void RemoteUi::OnFailAnswer(QItem &Sender)
{
    FailOpen = false;
    if (Sender.TagValue != 0) return;
    RemoteHub::HapticTick();
    if (FailOffline) Hub.Send(FailDev, RC_CONNECT);
    else             Hub.Send(FailDev, FailCmd, FailArg);
}

/*============================================================================
 * QDeviceTile
 *============================================================================*/
const TQITEMCLASS QDeviceTile::Meta = { "DeviceTile", &QDeviceTile::Paint, nullptr, &QDeviceTile::Pointer, nullptr };

QDeviceTile &QDeviceTile::Create(QItem &Parent, int32_t Dev)
{
    QDeviceTile &t = QNew<QDeviceTile>(Parent, &Meta);
    t.DevIdx = static_cast<int8_t>(Dev);
    t.SetSize(108, 84);
    t.Overdraw = 9;
    t.Refresh();
    return t;
}

void QDeviceTile::Refresh()
{
    const boolean Busy = Hub.Device(DevIdx).Pending > 0;
    if (Busy && !QAnim::IsRunning(Spin))
        Spin = QAnim::Prop(*this, P.Phase).From(0).To(4096).Duration(900)
               .Easing(QE_LINEAR).Loops(QA_INFINITE).Start();
    else if (!Busy && (Spin != 0))
    {
        QAnim::Stop(Spin);
        Spin = 0;
    }
    Update();
}

void QDeviceTile::Paint(QItem &Self, QPainter &G)
{
    QDeviceTile &T = static_cast<QDeviceTile &>(Self);
    const TQSTYLE &s  = QStyle::Get();
    const TRDEVICE &d = Hub.Device(T.DevIdx);
    const boolean On  = Hub.IsActive(T.DevIdx);
    const QColor Tint = RemoteUi::TintOf(d.Type);
    const QRect r     = Self.ScaledRect();
    if (!d.Online) G.SetOpacity((G.GetOpacity() * 150u) >> 8);

    G.Shadow(r.x, r.y, r.w, r.h, 16, 6, 2, s.Shadow);
    G.FillRound(r.x, r.y, r.w, r.h, 16, On ? QMix(s.Surface, Tint, 48) : s.Surface);
    QFeedback::Paint(G, T.P.Ripple, r, 16, s.StateLayer);

    /* icon disc, with an orbiting arc while a command is in flight */
    const int32_t cx = r.x + 26, cy = r.y + 24;
    G.Circle(cx, cy, 16, On ? Tint : s.SurfaceHigh);
    if (On) G.Gloss(cx - 16, cy - 16, 32, 32, 16, 50);
    G.Icon(RemoteUi::IconOf(d.Type), cx, cy, 18, On ? Q_WHITE : s.TextDim);
    if (d.Pending > 0)
        G.ArcBin(cx, cy, 20, 3, (T.P.Phase * QANG_TURN) >> 12, QDEG(100), Tint);

    if (d.Favorite) G.Icon(QI_STAR, r.x + r.w - 16, r.y + 16, 14, QHex(0xFFB020));
    else if (!d.Online) G.Icon(QI_WARNING, r.x + r.w - 16, r.y + 16, 14, s.Danger);

    char State[20];
    Hub.StateText(T.DevIdx, State, sizeof(State));
    G.TextIn(r.x + 10, r.y + 44, r.w - 16, 20, d.Name, s.FontBody, s.Text, QA_LEFT | QA_TOP, true);
    G.TextIn(r.x + 10, r.y + 62, r.w - 16, 20, State, s.FontSmall,
             On ? QMix(s.Text, Tint, 160) : s.TextDim, QA_LEFT | QA_TOP, true);
}

boolean QDeviceTile::Pointer(QItem &Self, const TQPOINTER &E)
{
    QDeviceTile &T = static_cast<QDeviceTile &>(Self);
    switch (E.Type)
    {
    case QP_PRESS:
        T.HoldFired = false;
        QFeedback::Press(Self, T.P.Ripple, E, true);
        return true;
    case QP_LONGPRESS:
        T.HoldFired = true;                         /* the engine calls Held next */
        QFeedback::Release(Self, T.P.Ripple, true);
        return true;
    case QP_RELEASE:
        QFeedback::Release(Self, T.P.Ripple, true);
        if (E.Inside && !T.HoldFired)
        {
            if ((E.X < 52) && (E.Y < 50)) T.EmitChanged();      /* icon: quick toggle */
            else                           T.EmitClicked();     /* rest: open         */
        }
        return true;
    case QP_CANCEL:
        QFeedback::Release(Self, T.P.Ripple, true);
        return true;
    default:
        return true;
    }
}
