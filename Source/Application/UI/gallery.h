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
 * Gallery — a living catalogue of the Quick toolkit, and the reference for
 * how a Quick-based screen is put together.
 *
 *   Buttons   glass card, filled / tonal / outlined, icon & toggle buttons
 *   Inputs    tab bar, slider driving a shimmering progress bar, check box,
 *             radio group, spin box
 *   Gauges    dial, progress ring, wheel picker
 *   List      kinetic list with sections, switches, checks, radios, values
 *   Motion    QFx effects, dialog, toast, bottom sheet, and a button that
 *             replays this screen through every screen transition
 *
 * Reached from MainMenu → "UI Gallery". Back = power key or the arrow.
 *
 * Design Patterns: Singleton, Template Method (ScreenBase), Builder (Quick
 * fluent factories). SOLID: SRP — demonstration only, no device policy.
 *---------------------------------------------------------------------------*/
#ifndef _GALLERY_H_
#define _GALLERY_H_

#include "patterns.hpp"
#include "iscreen.h"
#include "navigator.h"
#include "quick.h"

class Gallery : public Singleton<Gallery>, public ScreenBase<Gallery>
{
    friend class Singleton<Gallery>;
public:
    boolean Initialize();
    void    Show();
    void    Hide();
    void    Destroy();

private:
    Gallery() = default;

    static void BuildButtons(QItem &Page);
    static void BuildInputs (QItem &Page);
    static void BuildGauges (QItem &Page);
    static void BuildList   (QItem &Page);
    static void BuildMotion (QItem &Page);

    static void OnBack  (QItem &Sender);
    static void OnPage  (QItem &Sender);
    static void OnSlider(QItem &Sender);
    static void OnFx    (QItem &Sender);
    static void OnAnswer(QItem &Sender);

    static pGUIOBJECT    Root;
    static QScene       *Scene;
    static QSwipeView   *Pages;
    static QLabel       *Title;
    static QProgressBar *Bar;
    static QRectangle   *FxCard;
    static QSheet       *Sheet;
    static QAnimId       PulseId;
    static int32_t       StartPage;
    static boolean       Built;
    static boolean       Visible;
};

extern Gallery& Gly;
extern const TUISCREEN GalleryScreen;

#endif /* _GALLERY_H_ */
