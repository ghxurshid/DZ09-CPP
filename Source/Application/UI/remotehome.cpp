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
 * RemoteHome — see remotehome.h. Scene 240×218 under the status bar.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "remotehome.h"
#include "uikit.h"
#include "mainmenu.h"
#include "deviceview.h"
#include "activitylog.h"

RemoteHome& Rhm = RemoteHome::GetInstance();

pGUIOBJECT   RemoteHome::Root         = nullptr;
QScene      *RemoteHome::Scene        = nullptr;
QListView   *RemoteHome::List         = nullptr;
QLabel      *RemoteHome::DevCaption   = nullptr;
QBadge      *RemoteHome::Badge        = nullptr;
QSheet      *RemoteHome::Sheet        = nullptr;
QRectangle  *RemoteHome::Tip          = nullptr;
QDeviceTile *RemoteHome::Tiles[RH_MAX_DEVICES] = { nullptr };
int32_t      RemoteHome::NTiles       = 0;
int32_t      RemoteHome::SheetDev     = 0;
boolean      RemoteHome::TipDismissed = false;
boolean      RemoteHome::FirstShow    = true;
boolean      RemoteHome::Built        = false;
boolean      RemoteHome::Visible      = false;

namespace
{
    enum { SH_QUICK = 1, SH_PIN, SH_OPEN };

    const char *Greeting()
    {
        const uint32_t h = Rtc.GetDateTime().Time.Hour;
        if ((h >= 5) && (h < 12))  return "Morning";
        if ((h >= 12) && (h < 18)) return "Afternoon";
        if ((h >= 18) && (h < 23)) return "Evening";
        return "Night";
    }

    /* Label of the device's one-tap action. */
    const char *QuickLabel(const TRDEVICE &d)
    {
        switch (d.Type)
        {
        case RDT_CAR:     return d.Locked ? "Unlock" : "Lock";
        case RDT_GATE:    return ((d.Level >= 100) || (d.Mode == 1)) ? "Close" : "Open";
        case RDT_SPEAKER: return !d.Online ? "Link" : (d.Power ? "Pause" : "Play");
        default:          return d.Power ? "Off" : "On";
        }
    }
}

/*============================================================================
 * Lifecycle
 *============================================================================*/
boolean RemoteHome::Initialize()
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

    /* Header */
    QLabel::Create(R, Greeting()).Font(s.FontTitle).Geometry(12, 2, 132, 40);
    QButton::IconButton(R, QI_CLOCK).At(148, 2).OnClicked(&RemoteHome::OnActivity);
    Badge = &QBadge::Create(R, Hub.Unseen());
    Badge->At(176, 2);
    QButton::IconButton(R, QI_MENU).At(196, 2).OnClicked(&RemoteHome::OnMenu);

    List = &QListView::Create(R).Geometry(0, 44, R.W, R.H - 44);
    QItem &C = List->Content();

    /* One-time coach card */
    Tip = nullptr;
    if (!TipDismissed)
    {
        Tip = &QRectangle::Create(C).Geometry(8, 0, 224, 102).Radius(16).Color(QMix(s.Surface, s.Primary, 45));
        QIcon::Create(*Tip, QI_INFO, 22).Color(s.PrimaryHigh).At(10, 10);
        QLabel::Create(*Tip).TextRef("Tap icon: switch. Hold tile: more.").Wrap(true)
            .Align(QA_LEFT | QA_TOP).Geometry(40, 8, 146, 88);
        QButton::IconButton(*Tip, QI_CLOSE).At(184, 4).OnClicked(&RemoteHome::OnTipClose);
    }

    /* Scenes */
    List->AddSection("SCENES");
    for (int32_t r = 0; r < 2; ++r)
    {
        QContainer &Row = QContainer::Create(C).Size(R.W, 46);
        for (int32_t c = 0; c < 2; ++c)
        {
            const int32_t i = r * 2 + c;
            if (i >= Hub.SceneCount()) break;
            QButton::Create(Row, Hub.SceneName(i)).Style(QB_TONAL).Icon(RemoteUi::SceneIcon(i))
                .Geometry(8 + c * 116, 2, 108, 42).Tag(i).OnClicked(&RemoteHome::OnScene);
        }
    }

    /* Devices: favourites first, then most recently used. */
    DevCaption = &List->AddSection("DEVICES");
    int32_t Order[RH_MAX_DEVICES];
    const int32_t N = Hub.Count();
    for (int32_t i = 0; i < N; ++i) Order[i] = i;
    for (int32_t i = 1; i < N; ++i)
        for (int32_t j = i; j > 0; --j)
        {
            const TRDEVICE &a = Hub.Device(Order[j - 1]), &b = Hub.Device(Order[j]);
            const boolean Swap = (b.Favorite && !a.Favorite) ||
                                 ((b.Favorite == a.Favorite) && (b.LastUsed > a.LastUsed));
            if (!Swap) break;
            const int32_t t = Order[j]; Order[j] = Order[j - 1]; Order[j - 1] = t;
        }
    NTiles = 0;
    for (int32_t i = 0; i < N; i += 2)
    {
        QContainer &Row = QContainer::Create(C).Size(R.W, 92);
        for (int32_t c = 0; (c < 2) && (i + c < N); ++c)
            Tiles[NTiles++] = &QDeviceTile::Create(Row, Order[i + c]).At(8 + c * 116, 4)
                               .OnClicked(&RemoteHome::OnTileOpen)
                               .OnChanged(&RemoteHome::OnTileToggle)
                               .OnPressAndHold(&RemoteHome::OnTileHold);
    }
    List->Relayout(0);

    Sheet = &QSheet::Create(R, 150);
    Built = true;
    return true;
}

void RemoteHome::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    Hub.SetListener(&RemoteHome::OnHub);
    Refresh();
    if (FirstShow)
    {
        QFx::Stagger(List->Content(), 40, 300);         /* first entrance only */
        FirstShow = false;
    }
    Visible = true;
}

void RemoteHome::Hide()
{
    if (!Built || !Visible) return;
    Hub.SetListener(nullptr);
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void RemoteHome::Destroy()
{
    Hub.SetListener(nullptr);
    RemoteUi::ResetFailure();
    if (Scene != nullptr) Scene->Destroy();
    if (Root != nullptr)  Guio.DestroyObject(Root);
    Scene = nullptr; Root = nullptr; List = nullptr; DevCaption = nullptr;
    Badge = nullptr; Sheet = nullptr; Tip = nullptr;
    NTiles = 0;
    Built = Visible = false;
}

/*============================================================================
 * Model → view
 *============================================================================*/
void RemoteHome::Refresh()
{
    for (int32_t i = 0; i < NTiles; ++i) Tiles[i]->Refresh();
    if (DevCaption != nullptr)
    {
        char Buf[20] = "DEVICES ";
        char Num[12];
        int32_t n = 8;
        QItoa(Hub.OnlineCount(), Num);
        for (int32_t k = 0; Num[k]; ++k) Buf[n++] = Num[k];
        Buf[n++] = '/';
        QItoa(Hub.Count(), Num);
        for (int32_t k = 0; Num[k]; ++k) Buf[n++] = Num[k];
        Buf[n] = 0;
        DevCaption->Text(Buf);
    }
    if (Badge != nullptr)
    {
        Badge->Count(Hub.Unseen());
        Badge->SetShown(Hub.Unseen() > 0);
    }
}

void RemoteHome::OnHub(uint32_t Event, int32_t Dev, uint32_t Cmd, int32_t Arg)
{
    if ((Event == RDE_FAILED) && (Scene != nullptr)) RemoteUi::ShowFailure(*Scene, Dev, Cmd, Arg);
    Refresh();
}

/*============================================================================
 * Actions
 *============================================================================*/
void RemoteHome::QuickAction(int32_t Dev)
{
    const TRDEVICE &d = Hub.Device(Dev);
    switch (d.Type)
    {
    case RDT_CAR:
        /* Unlocking needs the hold-to-confirm on the car screen. */
        if (d.Locked) DeviceView::Open(Dev);
        else
        {
            RemoteHub::HapticSuccess();
            Hub.Send(Dev, RC_LOCK);
            if (Scene != nullptr) QToast::Show(*Scene, "Locked", QI_LOCK);
        }
        break;
    case RDT_GATE:
        DeviceView::Open(Dev);                          /* moving gate: confirm there */
        break;
    case RDT_SPEAKER:
        RemoteHub::HapticTick();
        if (!d.Online) Hub.Send(Dev, RC_CONNECT);
        else           Hub.Send(Dev, RC_POWER, d.Power ? 0 : 1);
        break;
    default:
        RemoteHub::HapticTick();
        Hub.Send(Dev, RC_POWER, d.Power ? 0 : 1);
        break;
    }
}

void RemoteHome::OnScene(QItem &Sender)
{
    if (Scene == nullptr) return;
    const int32_t i = Sender.TagValue;
    RemoteHub::HapticSuccess();
    /* Snackbar first: if a step fails, its explanation dialog opens on top. */
    QToast::Show(*Scene, Hub.SceneName(i), QI_CHECK, 3500, "UNDO", &RemoteHome::OnUndo);
    Hub.RunScene(i);
}

void RemoteHome::OnUndo(QItem &)
{
    Hub.Undo();
    RemoteHub::HapticTick();
    if (Scene != nullptr) QToast::Show(*Scene, "Undone", QI_REFRESH);
}

void RemoteHome::OnTileOpen(QItem &Sender)
{
    DeviceView::Open(static_cast<QDeviceTile &>(Sender).DeviceIndex());
}

void RemoteHome::OnTileToggle(QItem &Sender)
{
    QuickAction(static_cast<QDeviceTile &>(Sender).DeviceIndex());
}

void RemoteHome::OnTileHold(QItem &Sender)
{
    if (Sheet == nullptr) return;
    const TQSTYLE &s = QStyle::Get();
    SheetDev = static_cast<QDeviceTile &>(Sender).DeviceIndex();
    const TRDEVICE &d = Hub.Device(SheetDev);
    RemoteHub::HapticTick();

    QRectangle &Pn = Sheet->Panel();
    Pn.DestroyChildren();
    char State[20];
    Hub.StateText(SheetDev, State, sizeof(State));
    QIcon::Create(Pn, RemoteUi::IconOf(d.Type), 22).Color(RemoteUi::TintOf(d.Type)).At(14, 12);
    QLabel::Create(Pn, d.Name).Font(s.FontTitle).Geometry(44, 8, 96, 30);
    QLabel::Create(Pn, State).Color(s.TextDim).Align(QA_RIGHT | QA_VCENTER).Geometry(132, 8, 94, 30);
    QButton::Create(Pn, QuickLabel(d)).Style(QB_TONAL).Icon(QI_POWER)
        .Geometry(12, 46, 104, 40).Tag(SH_QUICK).OnClicked(&RemoteHome::OnSheet);
    QButton::Create(Pn, d.Favorite ? "Unpin" : "Pin").Style(QB_TONAL).Icon(QI_STAR)
        .Geometry(124, 46, 104, 40).Tag(SH_PIN).OnClicked(&RemoteHome::OnSheet);
    QButton::Create(Pn, "Open").Icon(QI_ARROW_FORWARD)
        .Geometry(12, 94, 216, 42).Tag(SH_OPEN).OnClicked(&RemoteHome::OnSheet);
    Sheet->Open();
}

void RemoteHome::OnSheet(QItem &Sender)
{
    if (Sheet == nullptr) return;
    Sheet->Close();
    TRDEVICE &d = Hub.Device(SheetDev);
    switch (Sender.TagValue)
    {
    case SH_QUICK:
        QuickAction(SheetDev);
        break;
    case SH_PIN:
        Hub.SetFavorite(SheetDev, !d.Favorite);
        RemoteHub::HapticTick();
        if (Scene != nullptr) QToast::Show(*Scene, d.Favorite ? "Pinned" : "Unpinned", QI_STAR);
        break;
    default:
        DeviceView::Open(SheetDev, QT_ZOOM_IN);
        break;
    }
}

void RemoteHome::OnActivity(QItem &)
{
    Nav.Push(&ActivityScreen, QT_COVER_UP);
}

void RemoteHome::OnMenu(QItem &)
{
    Nav.Push(&MainMenuScreen);
}

void RemoteHome::OnTipClose(QItem &)
{
    TipDismissed = true;
    if (Tip == nullptr) return;
    QFx::FadeOut(*Tip, 200, true);
    Tip = nullptr;
    /* Close the gap once the card is gone. */
    QAnim::Sequential().Add(QAnim::Pause(240)).Add(QAnim::Call(&RemoteHome::RelayoutCb, nullptr)).Start();
}

void RemoteHome::RelayoutCb(void *)
{
    if (List != nullptr) List->Relayout(0);
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Rhm.Initialize(); }
    void    ScrShow()    { Rhm.Show(); }
    void    ScrHide()    { Rhm.Hide(); }
    void    ScrDestroy() { Rhm.Destroy(); }
}

const TUISCREEN RemoteHomeScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "RemoteHome" };
