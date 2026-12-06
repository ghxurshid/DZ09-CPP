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
 * Gallery — see gallery.h. Layout is for the 240×240 panel with the 22 px
 * status bar on top; the scene covers the remaining 240×218 and every page
 * of the swipe view is 240×174 (13 px per character with the current font,
 * so captions stay short).
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gallery.h"
#include "uikit.h"

Gallery& Gly = Gallery::GetInstance();

pGUIOBJECT    Gallery::Root           = nullptr;
QScene       *Gallery::Scene          = nullptr;
QSwipeView   *Gallery::Pages          = nullptr;
QLabel       *Gallery::Title          = nullptr;
QProgressBar *Gallery::Bar            = nullptr;
QRectangle   *Gallery::FxCard         = nullptr;
QSheet       *Gallery::Sheet          = nullptr;
QAnimId       Gallery::PulseId        = 0;
int32_t       Gallery::StartPage      = 0;
boolean       Gallery::Built          = false;
boolean       Gallery::Visible        = false;

namespace
{
    const char *const PAGE_NAMES[] = { "Buttons", "Inputs", "Gauges", "List", "Motion" };
    const int32_t     PAGE_COUNT   = 5;
    QItem            *PageItem[PAGE_COUNT];
    QPageIndicator   *Dots = nullptr;

    /* Fx button tags */
    enum { FX_POP, FX_SHAKE, FX_PULSE, FX_TOAST, FX_DIALOG, FX_SHEET,
           FX_T_CIRCLE = 10, FX_T_FLIP, FX_T_ZOOM, FX_T_COVER };
}

/*============================================================================
 * Screen lifecycle
 *============================================================================*/
boolean Gallery::Initialize()
{
    if (Built) return true;

    Root = UiKit::CreateScreenRoot();
    if (Root == nullptr) return false;

    const TQSTYLE &s = QStyle::Get();
    Scene = QScene::Create(Root, QMakeRect(0, UiKit::StatusH, UiKit::ScreenW,
                                           UiKit::ScreenH - UiKit::StatusH), s.Background);
    if (Scene == nullptr)
    {
        Destroy();
        return false;
    }
    QItem &R = Scene->Root();

    /* Top bar: back · title · page dots */
    QButton::IconButton(R, QI_ARROW_BACK).At(2, 2).OnClicked(&Gallery::OnBack);
    Title = &QLabel::Create(R, PAGE_NAMES[0]).Font(s.FontTitle).Geometry(46, 2, 120, 40);
    Dots  = &QPageIndicator::Create(R, PAGE_COUNT);
    Dots->At(R.W - Dots->W - 8, 15);

    Pages = &QSwipeView::Create(R).Geometry(0, 44, R.W, R.H - 44);
    for (int32_t i = 0; i < PAGE_COUNT; ++i) PageItem[i] = &Pages->AddPage();
    Pages->Indicator(*Dots).OnChanged(&Gallery::OnPage);

    BuildButtons(*PageItem[0]);
    BuildInputs (*PageItem[1]);
    BuildGauges (*PageItem[2]);
    BuildList   (*PageItem[3]);
    BuildMotion (*PageItem[4]);

    /* The sheet goes last so it covers everything when open. */
    Sheet = &QSheet::Create(R, 120);
    QRectangle &Pn = Sheet->Panel();
    QLabel::Create(Pn, "Transitions").Font(s.FontTitle).Geometry(16, 10, 208, 26);
    const char *const TN[4] = { "Circle", "Flip", "Zoom", "Cover" };
    for (int32_t i = 0; i < 4; ++i)
        QButton::Create(Pn, TN[i]).Style((i == 0) ? QB_FILLED : QB_TONAL)
            .Geometry(12 + (i % 2) * 112, 42 + (i / 2) * 40, 104, 36)
            .Tag(FX_T_CIRCLE + i).OnClicked(&Gallery::OnFx);

    if (StartPage != 0)
    {
        Pages->Current(StartPage, false);
        Title->Text(PAGE_NAMES[StartPage]);
    }
    Built = true;
    return true;
}

void Gallery::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    QFx::Stagger(*PageItem[StartPage]);              /* entrance cascade */
    StartPage = 0;
    Visible = true;
}

void Gallery::Hide()
{
    if (!Built || !Visible) return;
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void Gallery::Destroy()
{
    if (Scene != nullptr) Scene->Destroy();
    if (Root  != nullptr) Guio.DestroyObject(Root);
    Scene = nullptr;
    Root  = nullptr;
    Pages = nullptr;
    Title = nullptr;
    Bar   = nullptr;
    FxCard = nullptr;
    Sheet = nullptr;
    Dots  = nullptr;
    PulseId = 0;
    Built = Visible = false;
}

/*============================================================================
 * Pages
 *============================================================================*/
void Gallery::BuildButtons(QItem &Pg)
{
    const TQSTYLE &s = QStyle::Get();

    QRectangle &Glass = QRectangle::Create(Pg).Geometry(10, 4, 220, 58).Radius(18)
                        .Gradient(QHex(0x7F5AF0), QHex(0x2CB67D), true).Gloss(60)
                        .Glow(QHex(0x7F5AF0), 8);
    QButton::Create(Glass, "Glass").Style(QB_GLASS).Icon(QI_STAR).Geometry(8, 9, 112, 40);
    QSwitch::Create(Glass, true).At(156, 13);

    QButton::Create(Pg, "OK").Icon(QI_CHECK).Geometry(10, 72, 104, 42);
    QButton::Create(Pg, "Tonal").Style(QB_TONAL).Geometry(124, 72, 106, 42);
    QButton::Create(Pg, "Edge").Style(QB_OUTLINED).Geometry(10, 124, 104, 40);
    QButton::IconButton(Pg, QI_HEART).Style(QB_TONAL).Accent(s.Danger).At(132, 124);
    QButton::IconButton(Pg, QI_BELL).Style(QB_OUTLINED).Checkable().At(184, 124);
}

void Gallery::BuildInputs(QItem &Pg)
{
    QTabBar::Create(Pg, "Day|Week|Year").Geometry(10, 4, 220, 36);
    QSlider::Create(Pg, 0, 100, 60).Geometry(10, 44, 220, 32).OnChanged(&Gallery::OnSlider);
    Bar = &QProgressBar::Create(Pg, 600).Geometry(22, 82, 196, 8).Shimmer(true);
    QCheckBox::Create(Pg, "Sync", true).At(10, 98);
    QSpinBox::Create(Pg, 0, 30, 12).Geometry(120, 96, 112, 36).Wrap(true);
    QRadioButton::Create(Pg, "Eco", 1).At(10, 136).Checked(true, false);
    QRadioButton::Create(Pg, "Max", 1).At(120, 136);
}

void Gallery::BuildGauges(QItem &Pg)
{
    QDial::Create(Pg, 0, 100, 42).Geometry(6, 4, 136, 136).Ticks(10).Suffix("%");
    QProgressRing::Create(Pg, 680).Geometry(150, 4, 84, 84).Thickness(8);
    QTumbler &T = QTumbler::Create(Pg, 0, 59, 30).Geometry(162, 94, 60, 78).Digits(2).Wrap(true);
    T.P.RowH = 26;
}

void Gallery::BuildList(QItem &Pg)
{
    QListView &L = QListView::Create(Pg);
    L.AddSection("CONNECT");
    L.AddItem("BT", nullptr, QI_BLUETOOTH, QLT_SWITCH).Checked(true, false);
    L.AddItem("Wi-Fi", "Home-5G", QI_WIFI, QLT_SWITCH);
    L.AddSection("DISPLAY");
    L.AddItem("Light", nullptr, QI_SUN).Value("80%");
    L.AddItem("Theme", nullptr, QI_SETTINGS, QLT_CHEVRON);
    L.AddSection("SOUND");
    L.AddItem("Silent", nullptr, QI_BELL, QLT_CHECK);
    L.AddItem("Ring", nullptr, QI_NONE, QLT_RADIO);
    L.AddItem("Buzz", nullptr, QI_NONE, QLT_RADIO).Checked(true, false);
    L.AddItem("About", nullptr, QI_INFO, QLT_CHEVRON).Divider(false);
}

void Gallery::BuildMotion(QItem &Pg)
{
    const TQSTYLE &s = QStyle::Get();
    FxCard = &QRectangle::Create(Pg).Geometry(70, 4, 100, 40).Radius(20)
             .Gradient(QHex(0xFF8906), QHex(0xF25F4C), true).Gloss(50);
    QLabel::Create(*FxCard, "Fx").Font(s.FontTitle).Color(Q_WHITE).CenterIn();
    QBusyIndicator::Create(Pg, 32).At(196, 8);

    const char *const N[6] = { "Pop", "Shake", "Pulse", "Toast", "Dialog", "More" };
    for (int32_t i = 0; i < 6; ++i)
        QButton::Create(Pg, N[i]).Style(QB_TONAL)
            .Geometry(10 + (i % 2) * 114, 50 + (i / 2) * 42, 106, 38)
            .Tag(i).OnClicked(&Gallery::OnFx);
}

/*============================================================================
 * Handlers
 *============================================================================*/
void Gallery::OnBack(QItem &)
{
    Nav.Pop();
}

void Gallery::OnPage(QItem &)
{
    if ((Pages == nullptr) || (Title == nullptr)) return;
    Title->Text(PAGE_NAMES[Pages->CurrentIndex()]);
    QAnim::Prop(*Title, Title->Alpha).From(0).To(255).Duration(220).Start();
}

void Gallery::OnSlider(QItem &Sender)
{
    if (Bar != nullptr) Bar->Value(static_cast<QSlider &>(Sender).P.Value * 10);
}

void Gallery::OnAnswer(QItem &Sender)
{
    if (Scene == nullptr) return;
    if (Sender.TagValue == 0) QToast::Show(*Scene, "Deleted", QI_CLOSE);
    else                      QToast::Show(*Scene, "Kept", QI_CHECK);
}

void Gallery::OnFx(QItem &Sender)
{
    if ((Scene == nullptr) || (FxCard == nullptr)) return;
    static const uint8_t Demo[4] = { QT_CIRCLE_REVEAL, QT_FLIP, QT_ZOOM_IN, QT_COVER_UP };

    switch (Sender.TagValue)
    {
    case FX_POP:   QFx::PopIn(*FxCard); break;
    case FX_SHAKE: QFx::Shake(*FxCard); break;
    case FX_PULSE:
        if (QAnim::IsRunning(PulseId))
        {
            QAnim::Stop(PulseId);
            PulseId = 0;
            QAnim::To(*FxCard, FxCard->ScaleQ8, 256, 200);
        }
        else PulseId = QFx::Pulse(*FxCard);
        break;
    case FX_TOAST:  QToast::Show(*Scene, "Saved", QI_CHECK); break;
    case FX_DIALOG:
        QDialog::Show(*Scene, "Delete?", "A dialog pops in over a dimmed scrim.",
                      "Yes", "No", &Gallery::OnAnswer);
        break;
    case FX_SHEET:  Sheet->Open(); break;
    case FX_T_CIRCLE:
    case FX_T_FLIP:
    case FX_T_ZOOM:
    case FX_T_COVER:
        /* Rebuild this very screen through the chosen transition and come
         * back to the Motion page. */
        StartPage = 4;
        Nav.Replace(&GalleryScreen, Demo[Sender.TagValue - FX_T_CIRCLE]);
        break;
    default:
        break;
    }
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Gly.Initialize(); }
    void    ScrShow()    { Gly.Show(); }
    void    ScrHide()    { Gly.Hide(); }
    void    ScrDestroy() { Gly.Destroy(); }
}

const TUISCREEN GalleryScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "Gallery" };
