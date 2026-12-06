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
 * DeviceView — see deviceview.h. Body area: 240×174 below a 44 px header.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "deviceview.h"
#include "uikit.h"

DeviceView& Dvw = DeviceView::GetInstance();

int32_t         DeviceView::CurDev       = 0;
pGUIOBJECT      DeviceView::Root         = nullptr;
QScene         *DeviceView::Scene        = nullptr;
QContainer     *DeviceView::Body         = nullptr;
QRectangle     *DeviceView::Dot          = nullptr;
QLabel         *DeviceView::StateLbl     = nullptr;
QLabel         *DeviceView::VolLbl       = nullptr;
QLabel         *DeviceView::ChLbl        = nullptr;
QHoldButton    *DeviceView::HoldMain     = nullptr;
QHoldButton    *DeviceView::HoldEngine   = nullptr;
QButton        *DeviceView::MuteBtn      = nullptr;
QButton        *DeviceView::PowerBtn     = nullptr;
QButton        *DeviceView::PlayBtn      = nullptr;
QButton        *DeviceView::LinkBtn      = nullptr;
QDial          *DeviceView::Dial         = nullptr;
QSwitch        *DeviceView::PowerSw      = nullptr;
QSpinBox       *DeviceView::Fan          = nullptr;
QTabBar        *DeviceView::Tabs         = nullptr;
QProgressRing  *DeviceView::Ring         = nullptr;
QSlider        *DeviceView::Slider       = nullptr;
QBusyIndicator *DeviceView::Busy         = nullptr;
QAnimId         DeviceView::GateAnim     = 0;
boolean         DeviceView::OnlineLayout = true;
boolean         DeviceView::Built        = false;
boolean         DeviceView::Visible      = false;

namespace
{
    enum
    {
        A_LOCK = 1, A_UNLOCK, A_TRUNK, A_ENGINE, A_FIND, A_PANIC,
        A_TV_POWER, A_VOL_UP, A_VOL_DN, A_CH_UP, A_CH_DN, A_BACK, A_HOME, A_MUTE,
        A_MAX, A_GATE, A_STOP, A_PLAY, A_PREV, A_NEXT, A_LINK
    };
}

/*============================================================================
 * Lifecycle
 *============================================================================*/
void DeviceView::Open(int32_t Dev, uint32_t Transition)
{
    CurDev = Dev;
    Nav.Push(&DeviceViewScreen, Transition);
}

boolean DeviceView::Initialize()
{
    if (Built) return true;
    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    const TQSTYLE &s = QStyle::Get();
    Scene = QScene::Create(Root, QMakeRect(0, UiKit::StatusH, UiKit::ScreenW, UiKit::ScreenH - UiKit::StatusH),
                           s.Background);
    if (Scene == nullptr)
    {
        Destroy();
        return false;
    }
    QItem &R = Scene->Root();
    const TRDEVICE &d = Hub.Device(CurDev);

    RemoteUi::Header(R, d.Name);
    Dot = &QRectangle::Create(R).Geometry(176, 17, 10, 10).Radius(5).Color(RemoteUi::SignalColor(d));
    QButton::IconButton(R, QI_STAR).Accent(QHex(0xFFB020)).Checkable().Checked(d.Favorite)
        .At(196, 2).OnChanged(&DeviceView::OnPin);

    Body = &QContainer::Create(R).Geometry(0, 44, R.W, R.H - 44);
    switch (d.Type)
    {
    case RDT_CAR:     BuildCar(*Body);     break;
    case RDT_TV:      BuildTv(*Body);      break;
    case RDT_CLIMATE: BuildClimate(*Body); break;
    case RDT_LIGHT:   BuildLight(*Body);   break;
    case RDT_GATE:    BuildGate(*Body);    break;
    default:          BuildSpeaker(*Body); break;
    }
    Built = true;
    return true;
}

void DeviceView::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    Hub.SetListener(&DeviceView::OnHub);
    Refresh();
    QFx::Stagger(*Body, 35, 280);
    Visible = true;
}

void DeviceView::Hide()
{
    if (!Built || !Visible) return;
    Hub.SetListener(nullptr);
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void DeviceView::Destroy()
{
    Hub.SetListener(nullptr);
    RemoteUi::ResetFailure();
    if (Scene != nullptr) Scene->Destroy();
    if (Root != nullptr)  Guio.DestroyObject(Root);
    Scene = nullptr;
    Root  = nullptr;
    Body  = nullptr;
    Dot   = nullptr;
    ClearRefs();
    Built = Visible = false;
}

void DeviceView::ClearRefs()
{
    StateLbl = VolLbl = ChLbl = nullptr;
    HoldMain = HoldEngine = nullptr;
    MuteBtn = PowerBtn = PlayBtn = LinkBtn = nullptr;
    Dial = nullptr; PowerSw = nullptr; Fan = nullptr; Tabs = nullptr;
    Ring = nullptr; Slider = nullptr; Busy = nullptr;
    GateAnim = 0;
}

/*============================================================================
 * Layouts
 *============================================================================*/
void DeviceView::BuildCar(QItem &B)
{
    const TQSTYLE &s = QStyle::Get();
    const QColor T = RemoteUi::TintOf(RDT_CAR);
    StateLbl = &QLabel::Create(B).Align(QA_CENTER).Color(s.TextDim).Geometry(0, 0, B.W, 28);
    QButton::Create(B, "Lock").Style(QB_TONAL).Icon(QI_LOCK).Accent(T)
        .Geometry(10, 32, 106, 46).Tag(A_LOCK).OnClicked(&DeviceView::OnAction);
    QHoldButton::Create(B, "Unlock", QI_UNLOCK).Accent(T)
        .Geometry(124, 32, 106, 46).Tag(A_UNLOCK).OnClicked(&DeviceView::OnAction)
        .OnTooShort(&DeviceView::OnTooShort);
    QHoldButton::Create(B, "Trunk", QI_KEY).Accent(T)
        .Geometry(10, 84, 106, 46).Tag(A_TRUNK).OnClicked(&DeviceView::OnAction)
        .OnTooShort(&DeviceView::OnTooShort);
    HoldEngine = &QHoldButton::Create(B, "Start", QI_POWER).Accent(T)
        .Geometry(124, 84, 106, 46).Tag(A_ENGINE).OnClicked(&DeviceView::OnAction)
        .OnTooShort(&DeviceView::OnTooShort);
    QButton::Create(B, "Find").Style(QB_OUTLINED).Icon(QI_SUN).Accent(T)
        .Geometry(10, 136, 106, 38).Tag(A_FIND).OnClicked(&DeviceView::OnAction);
    QHoldButton::Create(B, "Panic", QI_WARNING).Accent(s.Danger).HoldTime(1000)
        .Geometry(124, 136, 106, 38).Tag(A_PANIC).OnClicked(&DeviceView::OnAction)
        .OnTooShort(&DeviceView::OnTooShort);
}

void DeviceView::BuildTv(QItem &B)
{
    const TQSTYLE &s = QStyle::Get();
    const QColor T = RemoteUi::TintOf(RDT_TV);
    QDPad::Create(B, 120).Accent(T).At(4, 2).OnClicked(&DeviceView::OnDPad);

    QButton::IconButton(B, QI_PLUS).Style(QB_TONAL).Accent(T).At(140, 2)
        .Tag(A_VOL_UP).OnClicked(&DeviceView::OnAction);
    VolLbl = &QLabel::Create(B).Font(s.FontTitle).Align(QA_CENTER).Geometry(132, 44, 56, 24);
    QButton::IconButton(B, QI_MINUS).Style(QB_TONAL).Accent(T).At(140, 70)
        .Tag(A_VOL_DN).OnClicked(&DeviceView::OnAction);
    QButton::IconButton(B, QI_CHEVRON_UP).Style(QB_TONAL).Accent(T).At(192, 2)
        .Tag(A_CH_UP).OnClicked(&DeviceView::OnAction);
    ChLbl = &QLabel::Create(B).Font(s.FontTitle).Align(QA_CENTER).Geometry(184, 44, 56, 24);
    QButton::IconButton(B, QI_CHEVRON_DOWN).Style(QB_TONAL).Accent(T).At(192, 70)
        .Tag(A_CH_DN).OnClicked(&DeviceView::OnAction);
    QLabel::Create(B, "VOL").Font(s.FontSmall).Color(s.TextDim).Align(QA_CENTER).Geometry(132, 112, 56, 20);
    QLabel::Create(B, "CH").Font(s.FontSmall).Color(s.TextDim).Align(QA_CENTER).Geometry(184, 112, 56, 20);

    QButton::IconButton(B, QI_ARROW_BACK).At(14, 134).Tag(A_BACK).OnClicked(&DeviceView::OnAction);
    QButton::IconButton(B, QI_HOME).At(70, 134).Tag(A_HOME).OnClicked(&DeviceView::OnAction);
    MuteBtn  = &QButton::IconButton(B, QI_MUTE).Checkable().At(126, 134)
               .Tag(A_MUTE).OnClicked(&DeviceView::OnAction);
    PowerBtn = &QButton::IconButton(B, QI_POWER).Accent(s.Danger).At(182, 134)
               .Tag(A_TV_POWER).OnClicked(&DeviceView::OnAction);
}

void DeviceView::BuildClimate(QItem &B)
{
    const TQSTYLE &s = QStyle::Get();
    const TRDEVICE &d = Hub.Device(CurDev);
    const QColor T = RemoteUi::TintOf(RDT_CLIMATE);
    Dial = &QDial::Create(B, 16, 30, d.Level).Geometry(2, 0, 130, 130).Ticks(14).Suffix("C").Color(T)
           .OnChanged(&DeviceView::OnDial);
    QIcon::Create(B, QI_POWER, 20).Color(s.TextDim).At(142, 12);
    PowerSw = &QSwitch::Create(B, d.Power).At(176, 6).OnChanged(&DeviceView::OnPower);
    QLabel::Create(B, "Fan").Color(s.TextDim).Geometry(142, 46, 90, 22);
    Fan = &QSpinBox::Create(B, 1, 3, d.Level2).Geometry(138, 70, 98, 40).OnChanged(&DeviceView::OnFan);
    Tabs = &QTabBar::Create(B, "Cool|Heat|Auto").Geometry(8, 136, 224, 36).OnChanged(&DeviceView::OnTabs);
    Tabs->Current(d.Mode, false);
}

void DeviceView::BuildLight(QItem &B)
{
    const TQSTYLE &s = QStyle::Get();
    const TRDEVICE &d = Hub.Device(CurDev);
    const QColor T = RemoteUi::TintOf(RDT_LIGHT);
    Ring = &QProgressRing::Create(B, d.Level * 10).Geometry(8, 0, 96, 96).Color(T);
    QIcon::Create(B, QI_BULB, 20).Color(s.TextDim).At(142, 12);
    PowerSw = &QSwitch::Create(B, d.Power).At(176, 6).OnChanged(&DeviceView::OnPower);
    QButton::Create(B, "Max").Style(QB_TONAL).Icon(QI_SUN).Accent(T)
        .Geometry(128, 50, 104, 40).Tag(A_MAX).OnClicked(&DeviceView::OnAction);
    Slider = &QSlider::Create(B, 0, 100, d.Level).Color(T).Geometry(8, 100, 224, 32)
             .OnChanged(&DeviceView::OnSlider);
    Tabs = &QTabBar::Create(B, "Warm|Day|Cool").Geometry(8, 138, 224, 36).OnChanged(&DeviceView::OnTabs);
    Tabs->Current(d.Level2, false);
}

void DeviceView::BuildGate(QItem &B)
{
    const TQSTYLE &s = QStyle::Get();
    const TRDEVICE &d = Hub.Device(CurDev);
    const QColor T = RemoteUi::TintOf(RDT_GATE);
    Ring = &QProgressRing::Create(B, d.Level * 10).Geometry(70, 0, 100, 100).Color(T);
    StateLbl = &QLabel::Create(B).Align(QA_CENTER).Color(s.TextDim).Geometry(0, 102, B.W, 26);
    HoldMain = &QHoldButton::Create(B, "Hold: open", QI_GARAGE).Accent(T).HoldTime(800)
               .Geometry(10, 132, 160, 40).Tag(A_GATE).OnClicked(&DeviceView::OnAction)
               .OnTooShort(&DeviceView::OnTooShort);
    QButton::Create(B).Style(QB_OUTLINED).Icon(QI_STOP).Accent(T)
        .Geometry(178, 132, 52, 40).Tag(A_STOP).OnClicked(&DeviceView::OnAction);
}

void DeviceView::BuildSpeaker(QItem &B)
{
    const TQSTYLE &s = QStyle::Get();
    const TRDEVICE &d = Hub.Device(CurDev);
    const QColor T = RemoteUi::TintOf(RDT_SPEAKER);
    OnlineLayout = d.Online;
    if (!d.Online)
    {
        /* Empty state: what is wrong + the one action that fixes it. */
        QIcon::Create(B, QI_WIFI, 44).Color(s.TextDim).At(98, 2);
        QLabel::Create(B, "Offline").Font(s.FontTitle).Align(QA_CENTER).Geometry(0, 50, B.W, 26);
        QLabel::Create(B).TextRef("Check power and range.").Wrap(true).Align(QA_HCENTER | QA_TOP)
            .Color(s.TextDim).Geometry(20, 80, 200, 46);
        LinkBtn = &QButton::Create(B, "Link").Icon(QI_REFRESH).Accent(T)
                  .Geometry(50, 130, 140, 40).Tag(A_LINK).OnClicked(&DeviceView::OnAction);
        Busy = &QBusyIndicator::Create(B, 28).Color(T).At(198, 136);
        Busy->Running(false);
        return;
    }
    QButton::IconButton(B, QI_CHEVRON_LEFT).Style(QB_TONAL).Accent(T).At(36, 24)
        .Tag(A_PREV).OnClicked(&DeviceView::OnAction);
    PlayBtn = &QButton::Fab(B, d.Power ? QI_PAUSE : QI_PLAY).Accent(T).At(92, 16)
              .Tag(A_PLAY).OnClicked(&DeviceView::OnAction);
    QButton::IconButton(B, QI_CHEVRON_RIGHT).Style(QB_TONAL).Accent(T).At(164, 24)
        .Tag(A_NEXT).OnClicked(&DeviceView::OnAction);
    QIcon::Create(B, QI_SPEAKER, 18).Color(s.TextDim).At(10, 103);
    Slider = &QSlider::Create(B, 0, 100, d.Level).Color(T).Geometry(32, 96, 160, 32)
             .OnChanged(&DeviceView::OnSlider);
    VolLbl = &QLabel::Create(B).Align(QA_CENTER).Geometry(194, 96, 44, 32);
    QLabel::Create(B, d.Room).Color(s.TextDim).Align(QA_CENTER).Geometry(0, 138, B.W, 26);
}

/*============================================================================
 * Model → view
 *============================================================================*/
void DeviceView::Refresh()
{
    if (!Built) return;
    const TRDEVICE &d = Hub.Device(CurDev);
    char Buf[24];
    if (Dot != nullptr) Dot->Color(RemoteUi::SignalColor(d));

    switch (d.Type)
    {
    case RDT_CAR:
        Hub.StateText(CurDev, Buf, sizeof(Buf));
        if (StateLbl != nullptr)   StateLbl->Text(Buf);
        if (HoldEngine != nullptr) HoldEngine->Text(d.Power ? "Stop" : "Start");
        break;
    case RDT_TV:
        if (VolLbl != nullptr) VolLbl->Number(d.Level);
        if (ChLbl  != nullptr) ChLbl->Number(d.Level2);
        if ((MuteBtn != nullptr) && (MuteBtn->IsChecked() != d.Muted)) MuteBtn->Checked(d.Muted);
        if (PowerBtn != nullptr) PowerBtn->Style(d.Power ? QB_TONAL : QB_TEXT);
        break;
    case RDT_CLIMATE:
        if ((Dial != nullptr) && (Dial->P.Value != d.Level))         Dial->Value(d.Level);
        if ((PowerSw != nullptr) && (PowerSw->IsChecked() != d.Power)) PowerSw->Checked(d.Power);
        if ((Fan != nullptr) && (Fan->P.Value != d.Level2))          Fan->Value(d.Level2);
        if ((Tabs != nullptr) && (Tabs->CurrentIndex() != d.Mode))   Tabs->Current(d.Mode);
        break;
    case RDT_LIGHT:
        if ((Ring != nullptr) && (Ring->P.Value != d.Level * 10))    Ring->Value(d.Level * 10);
        if ((Slider != nullptr) && (Slider->P.Value != d.Level))     Slider->Value(d.Level);
        if ((PowerSw != nullptr) && (PowerSw->IsChecked() != d.Power)) PowerSw->Checked(d.Power);
        if ((Tabs != nullptr) && (Tabs->CurrentIndex() != d.Level2)) Tabs->Current(d.Level2);
        break;
    case RDT_GATE:
        Hub.StateText(CurDev, Buf, sizeof(Buf));
        if (StateLbl != nullptr) StateLbl->Text(Buf);
        if (HoldMain != nullptr)
            HoldMain->Text(((d.Level >= 100) || (d.Mode == 1)) ? "Hold: close" : "Hold: open");
        if ((Ring != nullptr) && (d.Mode == 0) && !QAnim::IsRunning(GateAnim) &&
            (Ring->P.Value != d.Level * 10))
            Ring->Value(d.Level * 10);
        break;
    default:
        if (d.Online != OnlineLayout)
        {
            /* Linked (or lost): swap the empty state for the controls. */
            Body->DestroyChildren();
            ClearRefs();
            BuildSpeaker(*Body);
            QFx::Stagger(*Body, 35, 280);
            return;
        }
        if (PlayBtn != nullptr) PlayBtn->Icon(d.Power ? QI_PAUSE : QI_PLAY);
        if ((Slider != nullptr) && (Slider->P.Value != d.Level)) Slider->Value(d.Level);
        if (VolLbl != nullptr) VolLbl->Number(d.Level);
        break;
    }
}

void DeviceView::OnHub(uint32_t Event, int32_t Dev, uint32_t Cmd, int32_t Arg)
{
    if (!Built || ((Dev != CurDev) && (Dev >= 0))) return;
    if ((Event == RDE_FAILED) && (Dev == CurDev))
    {
        if (Body != nullptr) QFx::Shake(*Body, 6, 360);
        QAnim::Stop(GateAnim);
        GateAnim = 0;
        if (LinkBtn != nullptr) LinkBtn->Text("Link").Enabled(true);
        if (Busy != nullptr)    Busy->Running(false);
        if (Scene != nullptr)   RemoteUi::ShowFailure(*Scene, Dev, Cmd, Arg);
    }
    if ((Event == RDE_DONE) && (Dev == CurDev))
    {
        if (Cmd == RC_CONNECT) Toast("Online", QI_WIFI);
        if (Cmd == RC_OPEN)    Toast("Open", QI_GARAGE);
        if (Cmd == RC_CLOSE)   Toast("Closed", QI_GARAGE);
        if ((Cmd == RC_OPEN) || (Cmd == RC_CLOSE)) GateAnim = 0;
    }
    Refresh();
}

/*============================================================================
 * Controls → hub
 *============================================================================*/
void DeviceView::Toast(const char *Text, uint32_t Icon)
{
    if (Scene != nullptr) QToast::Show(*Scene, Text, Icon, 1600);
}

void DeviceView::OnAction(QItem &Sender)
{
    TRDEVICE &d = Hub.Device(CurDev);
    const int32_t Dv = CurDev;
    switch (Sender.TagValue)
    {
    case A_LOCK:     RemoteHub::HapticSuccess(); Hub.Send(Dv, RC_LOCK);   Toast("Locked", QI_LOCK);     break;
    case A_UNLOCK:   RemoteHub::HapticSuccess(); Hub.Send(Dv, RC_UNLOCK); Toast("Unlocked", QI_UNLOCK); break;
    case A_TRUNK:    RemoteHub::HapticSuccess(); Hub.Send(Dv, RC_TRUNK);  Toast("Trunk", QI_KEY);       break;
    case A_ENGINE:
        RemoteHub::HapticSuccess();
        Hub.Send(Dv, RC_POWER, d.Power ? 0 : 1);
        Toast(d.Power ? "Running" : "Stopped", QI_POWER);
        break;
    case A_FIND:     RemoteHub::HapticTick();    Hub.Send(Dv, RC_FIND);   Toast("Beeping", QI_SUN);     break;
    case A_PANIC:    RemoteHub::HapticSuccess(); Hub.Send(Dv, RC_PANIC);  Toast("Alarm", QI_WARNING);   break;
    case A_TV_POWER: RemoteHub::HapticTick(); Hub.Send(Dv, RC_POWER, d.Power ? 0 : 1); break;
    case A_VOL_UP:   RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_VOL_UP);   break;
    case A_VOL_DN:   RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_VOL_DOWN); break;
    case A_CH_UP:    RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_CH_UP);    break;
    case A_CH_DN:    RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_CH_DOWN);  break;
    case A_BACK:     RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_BACK);     break;
    case A_HOME:     RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_HOME);     break;
    case A_MUTE:
        RemoteHub::HapticTick();
        Hub.Send(Dv, RC_MUTE, static_cast<QButton &>(Sender).IsChecked() ? 1 : 0);
        break;
    case A_MAX:
        RemoteHub::HapticTick();
        if (!d.Power) Hub.Send(Dv, RC_POWER, 1);
        Hub.Send(Dv, RC_LEVEL, 100);
        break;
    case A_GATE:
    {
        if (Ring == nullptr) break;
        const boolean Close  = (d.Mode == 1) || ((d.Mode == 0) && (d.Level >= 100));
        const int32_t Target = Close ? 0 : 1000;
        const uint32_t Ms    = static_cast<uint32_t>(QAbs<int32_t>(Target - Ring->P.Value)) * 5u / 2u;
        RemoteHub::HapticSuccess();
        if (Hub.Send(Dv, Close ? RC_CLOSE : RC_OPEN))
            GateAnim = QAnim::Prop(*Ring, Ring->P.Value).To(Target).Duration((Ms > 0) ? Ms : 1)
                       .Easing(QE_INOUT_SINE).Start();
        break;
    }
    case A_STOP:
        if (Ring == nullptr) break;
        RemoteHub::HapticTick();
        QAnim::Stop(GateAnim);
        GateAnim = 0;
        QAnim::StopField(&Ring->P.Value);
        Hub.Send(Dv, RC_STOP, Ring->P.Value / 10);
        break;
    case A_PLAY:     RemoteHub::HapticTick(); Hub.Send(Dv, RC_POWER, d.Power ? 0 : 1); break;
    case A_PREV:     RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_PREV); break;
    case A_NEXT:     RemoteHub::HapticTick(); Hub.Send(Dv, RC_KEY, RK_NEXT); break;
    case A_LINK:
        RemoteHub::HapticTick();
        if (LinkBtn != nullptr) LinkBtn->Text("Linking").Enabled(false);
        if (Busy != nullptr)    Busy->Running(true);
        Hub.Send(Dv, RC_CONNECT);
        break;
    default:
        break;
    }
}

void DeviceView::OnTooShort(QItem &)
{
    /* Teach the gesture instead of silently ignoring the tap. */
    RemoteHub::HapticTick();
    Toast("Hold it", QI_INFO);
}

void DeviceView::OnDPad(QItem &Sender)
{
    static const uint8_t Map[6] = { RK_OK, RK_UP, RK_RIGHT, RK_DOWN, RK_LEFT, RK_OK };
    const uint32_t k = static_cast<QDPad &>(Sender).LastKey();
    RemoteHub::HapticTick();
    Hub.Send(CurDev, RC_KEY, Map[(k < 6) ? k : 0]);
}

void DeviceView::OnDial(QItem &Sender)
{
    RemoteHub::HapticTick();                            /* one detent per degree */
    Hub.Send(CurDev, RC_LEVEL, static_cast<QDial &>(Sender).P.Value);
}

void DeviceView::OnPower(QItem &Sender)
{
    RemoteHub::HapticTick();
    Hub.Send(CurDev, RC_POWER, static_cast<QSwitch &>(Sender).IsChecked() ? 1 : 0);
}

void DeviceView::OnFan(QItem &Sender)
{
    RemoteHub::HapticTick();
    Hub.Send(CurDev, RC_LEVEL2, static_cast<QSpinBox &>(Sender).P.Value);
}

void DeviceView::OnTabs(QItem &Sender)
{
    const int32_t i = static_cast<QTabBar &>(Sender).CurrentIndex();
    RemoteHub::HapticTick();
    if (Hub.Device(CurDev).Type == RDT_CLIMATE) Hub.Send(CurDev, RC_MODE, i);
    else                                        Hub.Send(CurDev, RC_LEVEL2, i);
}

void DeviceView::OnSlider(QItem &Sender)
{
    const int32_t v = static_cast<QSlider &>(Sender).P.Value;
    const TRDEVICE &d = Hub.Device(CurDev);
    if ((v % 10) == 0) RemoteHub::HapticTick();         /* detents every 10 %   */
    if ((d.Type == RDT_LIGHT) && !d.Power && (v > 0)) Hub.Send(CurDev, RC_POWER, 1);
    Hub.Send(CurDev, RC_LEVEL, v);
}

void DeviceView::OnPin(QItem &Sender)
{
    const boolean On = static_cast<QButton &>(Sender).IsChecked();
    Hub.SetFavorite(CurDev, On);
    RemoteHub::HapticTick();
    Toast(On ? "Pinned" : "Unpinned", QI_STAR);
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Dvw.Initialize(); }
    void    ScrShow()    { Dvw.Show(); }
    void    ScrHide()    { Dvw.Hide(); }
    void    ScrDestroy() { Dvw.Destroy(); }
}

const TUISCREEN DeviceViewScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "DeviceView" };
