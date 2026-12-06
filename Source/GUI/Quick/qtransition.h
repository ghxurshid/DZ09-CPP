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
 * QTransition — StackView-style screen transitions for any screen, Quick
 * or legacy GUI.
 *
 * How it works (no GPU, serial LCD):
 *   Begin()  keeps the frame currently on the panel as the OLD image, and
 *            redirects all drawing on the layer to an offscreen NEW buffer
 *            (the panel keeps scanning the old one). LCD updates are held.
 *   ...      the caller tears down the old screen and builds the new one;
 *            its paints land in the NEW buffer, invisibly.
 *   Run()    every engine frame composes OLD + NEW into a third buffer
 *            (slide / cover / parallax / zoom / fade / circle / flip),
 *            points the layer's DMA at it and pushes one full frame. A new
 *            frame is composed only when the previous transfer finished, so
 *            there is no tearing; time is real time, so a slow panel drops
 *            frames instead of stretching the animation.
 *   End      the NEW buffer becomes the layer buffer, extra memory is freed
 *            (≈225 KiB is borrowed only for the duration).
 *
 * The status bar and overlays on other layers stay crisp on top — they are
 * composited by the LCDIF hardware.
 *
 * Usually you do not call this directly: Navigator::Push/Pop/Replace take a
 * transition and Pop plays the reverse of the one used to push.
 *---------------------------------------------------------------------------*/
#ifndef _QTRANSITION_H_
#define _QTRANSITION_H_

#include "qtypes.h"

typedef enum tag_QTRANSITION
{
    QT_NONE = 0,
    QT_FADE,                /* cross-fade                                   */
    QT_SLIDE_LEFT,          /* both move: new from the right (push)         */
    QT_SLIDE_RIGHT,         /* both move: new from the left (pop)           */
    QT_SLIDE_UP,            /* both move: new from below                    */
    QT_SLIDE_DOWN,          /* both move: new from above                    */
    QT_COVER_LEFT,          /* new slides over the dimming old, from right  */
    QT_COVER_UP,            /* new slides up over the old (modal screen)    */
    QT_REVEAL_RIGHT,        /* old slides away right, new undims (pop)      */
    QT_REVEAL_DOWN,         /* old slides down, new undims (pop of modal)   */
    QT_PARALLAX_LEFT,       /* iOS push: old drifts 1/3 and dims            */
    QT_PARALLAX_RIGHT,      /* iOS pop                                      */
    QT_ZOOM_IN,             /* new grows 85→100 % and fades in (open)       */
    QT_ZOOM_OUT,            /* old shrinks to 90 % and fades out (close)    */
    QT_FADE_THROUGH,        /* Material: old fades out, new fades+scales in */
    QT_CIRCLE_REVEAL,       /* new revealed by a circle from the tap point  */
    QT_CIRCLE_CLOSE,        /* old collapses into a circle (reverse)        */
    QT_FLIP,                /* card flip around the vertical axis           */
    QT_COUNT
} TQTRANSITION;

class QTransition
{
public:
    /* Snapshot + redirect. Duration/Easing 0 → per-type defaults. Returns
     * false (and changes nothing) if the layer is unsuitable or memory is
     * short — the caller then simply switches instantly. */
    static boolean  Begin(TVLINDEX Layer, uint32_t Type, uint32_t DurationMs = 0, uint32_t Easing = 0);
    /* Start animating once the new content has been built. */
    static void     Run();
    /* Jump to the final frame now (safe at any time). */
    static void     Finish();
    static boolean  Active();
    /* Centre for the circle transitions (screen coords); the Quick engine
     * sets it to the last touch point automatically. */
    static void     SetOrigin(int32_t x, int32_t y);
    /* The transition that visually undoes Type (used by Navigator::Pop). */
    static uint32_t Reverse(uint32_t Type);
    /* Pure compositor, also usable for custom effects: Dst = Type(Old, New)
     * at eased progress E (Q12). Buffers are W×H RGB565. */
    static void     Compose(uint16_t *Dst, const uint16_t *Old, const uint16_t *New,
                            int32_t W, int32_t H, uint32_t Type, int32_t E);
private:
    static boolean  Frame(uint32_t NowMs);
    static void     End();
};

#endif /* _QTRANSITION_H_ */
