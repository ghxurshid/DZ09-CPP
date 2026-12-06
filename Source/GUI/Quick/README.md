# Quick — DZ09 uchun QtQuick uslubidagi UI toolkit

Bitta `#include "quick.h"` — va barcha komponentlar, animatsiyalar, transition'lar tayyor.
Jonli namuna: **MainMenu → UI Gallery** (`Source/Application/UI/gallery.cpp`).

## 1. Ekran qanday quriladi

```cpp
#include "quick.h"

boolean MyScreen::Initialize()
{
    Root  = UiKit::CreateScreenRoot();                       // oddiy GUI root oynasi
    Scene = QScene::Create(Root, QMakeRect(0, UiKit::StatusH, 240, 240 - UiKit::StatusH),
                           QStyle::Get().Background);
    QItem &page = Scene->Root();                             // 240×218, status bar ostida

    QRectangle::Card(page).Geometry(12, 8, 216, 90)
        .Gradient(QHex(0x7F5AF0), QHex(0x2CB67D), true).Gloss(60).Glow(QHex(0x7F5AF0), 8);
    QLabel::Create(page, "Salom").Font(QStyle::Get().FontTitle).At(24, 30);
    QButton::Create(page, "Ochish").Icon(QI_UNLOCK).Geometry(20, 120, 200, 46)
        .OnClicked(&MyScreen::OnOpen);
    QSwitch::Create(page, true).At(170, 180).OnChanged(&MyScreen::OnToggle);
    return true;
}
void MyScreen::Destroy() { Scene->Destroy(); Guio.DestroyObject(Root); }

/* handler — klassning static a'zosi (oddiy funksiya ko'rsatkichi) */
void MyScreen::OnToggle(QItem &s) { boolean on = static_cast<QSwitch &>(s).IsChecked(); }
```

- Koordinatalar **ota elementga nisbatan**, `x, y, w, h` (Qt kabi).
- `.Tag(n)` / `.User(ptr)` — bitta handler'da bir nechta tugmani ajratish uchun.
- Anchor'lar: `.Fill(m)`, `.CenterIn()`, `.HCenter()`, `.Right(m)`, `.Bottom(m)` (avval o'lchamni bering).
- Layout: `container.Column(spacing, padding, stretch)` / `.Row(...)`.
- Ranglar: `QHex(0xRRGGBB)`, `QHexA(0xAARRGGBB)`, `QMix`, `QLighter`, `QDarker`;
  mavzu ranglari: `QStyle::Get().Primary`, `.Surface`, `.Text`, `.Danger` ...

## 2. Komponentlar

| Komponent | Asosiy metodlar | Signal |
|---|---|---|
| `QRectangle` / `::Card` | `Color` `Gradient` `Radius` `Border` `Elevation` `Glow` `Gloss` | — |
| `QLabel` | `Text` `TextRef` `Number` `Font` `Color` `Align` `Wrap` `FitWidth` | — |
| `QIcon` | `Id(QI_...)` `Color` `Background` `GlyphSize` (36 ta vektor ikonka) | — |
| `QImage` | RGB565 + ixtiyoriy alfa | — |
| `QButton` | `Text` `Icon` `Style(QB_FILLED/TONAL/OUTLINED/TEXT/ELEVATED/GLASS)` `Accent` `Checkable`; `::IconButton`, `::Fab` | Clicked, Changed |
| `QHoldButton` | `Text` `Icon` `Accent` `HoldTime(ms)` `OnTooShort` — bosib turib tasdiqlash (QtQuick DelayButton) | Clicked = faollashdi |
| `QDPad` | `Accent`; `LastKey()` = `QDK_UP/RIGHT/DOWN/LEFT/OK`; bosib turish — takror, sudrash — touchpad | Clicked |
| `QSwitch` | `Checked(on)` — sudrab ham bo'ladi | Changed |
| `QCheckBox` / `QRadioButton` | `Checked` (radio: bir xil `Group` — eksklyuziv) | Changed |
| `QSlider` | `Range` `Value` `Step` `Color` | Changed |
| `QSpinBox` | `Range` `Value` `Step` `Wrap` `Suffix` (bosib turish — avtorepeat) | Changed |
| `QDial` | `Value` `Ticks` `Suffix` `Interactive` (270° gauge/knob) | Changed |
| `QProgressBar` | `Value(0..1000)` `Indeterminate` `Shimmer` | — |
| `QProgressRing` / `QBusyIndicator` | `Value` `Thickness` `ShowText` / `Running` | — |
| `QPageIndicator` / `QTabBar` | `Current` (worm nuqta / segmented "A\|B\|C") | Changed |
| `QBadge` / `QDivider` | `Count` / `Inset` | — |
| `QListView` + `QListItem` | `AddSection` `AddItem(title, sub, icon, QLT_SWITCH/CHECK/RADIO/CHEVRON/VALUE)` | Clicked, Changed |
| `QSwipeView` | `AddPage()` `Current` `Indicator(dots)` | Changed |
| `QTumbler` | `Value` `Wrap` `Digits` `Labels` (vaqt tanlash g'ildiragi) | Changed |
| `QSheet` | `Panel()` `Open()` `Close()` — pastdan/chapdan chiqadi, sudrab yopiladi | — |
| `QDialog::Show` | `(scene, "Sarlavha", "Matn", "Ha", "Yo'q", &OnResult)` → `sender.TagValue` | — |
| `QToast::Show` | `(scene, "Saqlandi", QI_CHECK, 2000)`; harakat bilan: `(..., 3500, "UNDO", &OnUndo, ctx)` | — |

Ichma-ich joylash QtQuick'dagidek ishlaydi: ro'yxat ichidagi tugma vertikal sudralganda ro'yxat
"o'g'irlab oladi", SwipeView — gorizontal sudrashni; slider/switch o'z gorizontal sudrashini saqlaydi.

## 3. Animatsiya

```cpp
QAnim::To(card, card.Y, 20);                               // Behavior: 250 ms, OutCubic
QAnim::To(rect, rect.P.Color, QHex(0xEF4565), 400);        // ColorAnimation
QAnim::Spring(knob, knob.X, 180);                          // SpringAnimation (fizika)
QAnim::Prop(icon, icon.ScaleQ8).From(200).To(256).Duration(500)
    .Easing(QE_OUT_ELASTIC).Loops(QA_INFINITE).Alternate().Start();
QAnim::Sequential()
    .Add(QAnim::Prop(a, a.X).To(100).Duration(300))
    .Add(QAnim::Pause(150))
    .Add(QAnim::Prop(a, a.Alpha).To(0))
    .OnFinished(&Done, ctx).Start();
```

- Animatsiya qilinadigan maydonlar: `X Y W H Alpha ScaleQ8` (har bir element) va komponentning
  `P` ichidagilar (`slider.P.Value`, `rect.P.Color`, `bar.P.Value` ...).
- Bir maydonga yangi animatsiya eskisini almashtiradi va joriy qiymatdan davom etadi (Behavior).
- Easing: QtQuick'ning hammasi (`QE_IN/OUT/INOUT/OUTIN_` × `QUAD CUBIC QUART QUINT SINE EXPO
  CIRC ELASTIC BACK BOUNCE`) + `QE_FAST_OUT_SLOW_IN`, `QE_EMPHASIZED_DECELERATE/ACCELERATE`, `QE_SMOOTH`.
- Tayyor effektlar: `QFx::FadeIn/FadeOut/PopIn/SlideIn/Shake/Pulse/Blink/Stagger`.
- Element o'chirilsa, unga tegishli animatsiyalar avtomatik to'xtaydi; elementni yoki butun
  scene'ni o'zining click handler'i ichida o'chirish xavfsiz.

## 4. Ekranlar orasidagi transition (StackView)

```cpp
Nav.Push(&SettingsScreen);                     // standart: QT_PARALLAX_LEFT
Nav.Push(&DetailScreen, QT_CIRCLE_REVEAL);     // bosilgan nuqtadan doira bo'lib ochiladi
Nav.Pop();                                     // push'ning teskarisi avtomatik
Nav.Replace(&HomeScreen, QT_FADE_THROUGH);
Nav.SetDefaultTransition(QT_SLIDE_LEFT);
```

`QT_FADE, QT_SLIDE_LEFT/RIGHT/UP/DOWN, QT_COVER_LEFT/UP, QT_REVEAL_RIGHT/DOWN,
QT_PARALLAX_LEFT/RIGHT, QT_ZOOM_IN/OUT, QT_FADE_THROUGH, QT_CIRCLE_REVEAL/CLOSE, QT_FLIP`.
Eski (Quick bo'lmagan) ekranlar ham shu transition'lar bilan ishlaydi. Status bar ustida qoladi.

## 5. Apparat chegaralari (MT6260DA, 240×240 serial LCD)

- To'liq ekran kadri LCD'ga ~40 ms da yuboriladi → to'liq ekranli harakat ~20–25 fps.
  Kichik elementlar ancha tezroq yangilanadi (faqat o'zgargan to'rtburchak yuboriladi).
- Shuning uchun: kichik narsalarni animatsiya qiling, to'liq ekran transition ≤ 400 ms.
- Transition vaqtida ~225 KB RAM vaqtincha olinadi (3 MB heap'dan), keyin qaytariladi.
- SYSTEM target `-O0`; rasterizator va kompozitor fayl ichida `-O2` ga majburlangan.
- Hozirgi shrift — bitta Courier 20px (belgi 13px): yozuvlarni qisqa tuting.
  Antialiased (2/4/8 bpp) BFC shriftlar qo'shilsa, renderer ularni avtomatik qo'llaydi.
