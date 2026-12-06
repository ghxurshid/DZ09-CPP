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
 * ActivityLog — see activitylog.h.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "activitylog.h"
#include "uikit.h"

ActivityLog& Alog = ActivityLog::GetInstance();

pGUIOBJECT ActivityLog::Root    = nullptr;
QScene    *ActivityLog::Scene   = nullptr;
boolean    ActivityLog::Built   = false;
boolean    ActivityLog::Visible = false;

boolean ActivityLog::Initialize()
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
    RemoteUi::Header(R, "Activity");

    const int32_t N = Hub.LogCount();
    if (N == 0)
    {
        QIcon::Create(R, QI_CLOCK, 44).Color(s.TextDim).At(98, 60);
        QLabel::Create(R, "No activity").Font(s.FontTitle).Align(QA_CENTER).Geometry(0, 110, R.W, 26);
        QLabel::Create(R).TextRef("Commands you send show up here.").Wrap(true)
            .Align(QA_HCENTER | QA_TOP).Color(s.TextDim).Geometry(20, 140, 200, 66);
    }
    else
    {
        QButton::Create(R, "Clear").Style(QB_TEXT).Geometry(164, 4, 72, 36).OnClicked(&ActivityLog::OnClear);
        QListView &L = QListView::Create(R).Geometry(0, 44, R.W, R.H - 44);
        for (int32_t i = 0; i < N; ++i)
        {
            const TRLOG &e = Hub.Log(i);
            char Title[32], Sub[24];
            Hub.LogText(e, Title, sizeof(Title));
            /* "14:32 Done" */
            Sub[0] = static_cast<char>('0' + e.Hour / 10); Sub[1] = static_cast<char>('0' + e.Hour % 10);
            Sub[2] = ':';
            Sub[3] = static_cast<char>('0' + e.Min / 10);  Sub[4] = static_cast<char>('0' + e.Min % 10);
            const char *Res = e.Ok ? " Done" : " Failed";
            int32_t k = 5;
            for (; *Res && (k < 23); ++Res) Sub[k++] = *Res;
            Sub[k] = 0;

            uint32_t Icon;
            QColor   Tint;
            if (e.Cmd == RC_UNDO)   { Icon = QI_REFRESH; Tint = s.Primary; }
            else if (!e.Ok)         { Icon = QI_WARNING; Tint = s.Danger; }
            else
            {
                const TRDEVICE &d = Hub.Device(e.Dev);
                Icon = RemoteUi::IconOf(d.Type);
                Tint = RemoteUi::TintOf(d.Type);
            }
            L.AddItem(Title, Sub).Icon(Icon, Tint).Divider(i + 1 < N);
        }
    }
    Built = true;
    return true;
}

void ActivityLog::Show()
{
    if (!Built || Visible) return;
    Guiw.MoveWindowTreeToTop(Root);
    Guio.SetObjectVisibility(Root, true);
    Gui.Invalidate(Root);
    Hub.MarkSeen();
    Visible = true;
}

void ActivityLog::Hide()
{
    if (!Built || !Visible) return;
    Guio.SetObjectVisibility(Root, false);
    Visible = false;
}

void ActivityLog::Destroy()
{
    if (Scene != nullptr) Scene->Destroy();
    if (Root != nullptr)  Guio.DestroyObject(Root);
    Scene = nullptr;
    Root  = nullptr;
    Built = Visible = false;
}

void ActivityLog::OnClear(QItem &)
{
    RemoteHub::HapticTick();
    Hub.ClearLog();
    Nav.Replace(&ActivityScreen, QT_FADE);              /* rebuilds this screen */
    if (Scene != nullptr)                               /* the new scene        */
        QToast::Show(*Scene, "Cleared", QI_CHECK, 3500, "UNDO", &ActivityLog::OnRestore);
}

void ActivityLog::OnRestore(QItem &)
{
    if (Hub.RestoreLog()) Nav.Replace(&ActivityScreen, QT_FADE);
}

/*--- Navigator descriptor ---*/
namespace
{
    boolean ScrInit()    { return Alog.Initialize(); }
    void    ScrShow()    { Alog.Show(); }
    void    ScrHide()    { Alog.Hide(); }
    void    ScrDestroy() { Alog.Destroy(); }
}

const TUISCREEN ActivityScreen = { ScrInit, ScrShow, ScrHide, ScrDestroy, "Activity" };
