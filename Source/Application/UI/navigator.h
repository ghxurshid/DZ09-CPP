/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2026 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
* General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
*/
/*---------------------------------------------------------------------------
 * Navigator — a back-stack of full-screen surfaces.
 *
 * Model:
 *   The Navigator owns ONE persistent content layer (LCDIF_LAYER0); the
 *   status bar sits on LCDIF_LAYER1. Every navigable screen builds its UI as
 *   a full-screen ROOT WINDOW child of that shared layer — screens never
 *   create or destroy the layer itself. Only the top-of-stack screen is
 *   alive; pushing hides+destroys the current screen's window subtree and
 *   builds the new one, popping does the reverse. This keeps RAM flat with
 *   navigation depth (a 240x240 layer framebuffer is ~112 KiB, so keeping
 *   every visited screen resident is not affordable) AND avoids the
 *   deferred-destroy hazard: DestroyObject posts ET_GODESTROY (torn down
 *   later, in ProcessEvents), so tearing the whole layer down and rebuilding
 *   it in the same call would race the pending destroy. Destroying only a
 *   screen's own window subtree is safe — the shared layer persists.
 *
 * Why function-pointer descriptors, not a virtual base:
 *   Screens are CRTP Singletons (see [[iscreen]]); the build has no RTTI and
 *   no libsupc++ (see [[dz09-no-runtime-polymorphism]]). Each screen exports
 *   a TUISCREEN of four static thunks, so the Navigator can drive any screen
 *   uniformly without a vtable.
 *
 * Back key:
 *   The application registers a power-key handler that calls Pop(); the
 *   Navigator itself takes no input — it is pure state.
 *
 * Design Patterns:
 *   Singleton — one navigation stack.
 *   Command / Memento — the stack of TUISCREEN descriptors is the history.
 *   Adapter — TUISCREEN thunks bridge Singleton screens to plain callbacks.
 *
 * SOLID:
 *   SRP — owns the screen stack and transitions only; screens own their UI.
 *   OCP — a new screen is a new TUISCREEN; the Navigator does not change.
 *---------------------------------------------------------------------------*/
#ifndef _NAVIGATOR_H_
#define _NAVIGATOR_H_

#include "patterns.hpp"
#include "qtransition.h"

#define NAV_MAX_DEPTH           8
/* Pass as Transition to use the navigator's default (SetDefaultTransition). */
#define NAV_TRANSITION_DEFAULT  0xFFu

/* Every screen provides these four operations as plain function pointers.
 * Init returns false if the GUI tree could not be built. */
typedef boolean (*pSCREENINITFN)();
typedef void    (*pSCREENVOIDFN)();

typedef struct tag_UISCREEN
{
    pSCREENINITFN Init;
    pSCREENVOIDFN Show;
    pSCREENVOIDFN Hide;
    pSCREENVOIDFN Destroy;
    const char   *Name;
} TUISCREEN, *pUISCREEN;

/* Screen descriptors are defined as `const TUISCREEN` (immutable tables), so
 * the Navigator traffics in pointers-to-const. */
typedef const TUISCREEN *pcUISCREEN;

class Navigator : public Singleton<Navigator>
{
    friend class Singleton<Navigator>;
public:
    /* Create the shared content layer and establish the root screen, then
     * show it. Returns false if the layer or the home screen fails to
     * build. */
    boolean Initialize(pcUISCREEN Home);

    /* The shared content layer every screen parents its root window to.
     * nullptr before Initialize. */
    pGUIOBJECT ContentLayer() const;

    /* Hide+destroy the current top, then build+show Screen, animated with
     * Transition (a TQTRANSITION, QT_NONE for an instant cut). Returns false
     * (and restores the previous screen) if Screen fails to build or the
     * stack is full. */
    boolean Push(pcUISCREEN Screen, uint32_t Transition = NAV_TRANSITION_DEFAULT);

    /* Return to the previous screen, playing the reverse of the transition
     * that pushed the current one. No-op at the root. */
    void    Pop();

    /* Unwind to the root screen (reverse of the top screen's transition). */
    void    PopToRoot();

    /* Swap the top screen for Screen without growing the stack
     * (StackView.replace). Pop later returns to the screen below. */
    boolean Replace(pcUISCREEN Screen, uint32_t Transition = QT_FADE);

    /* Rebuild the current screen in place (destroy → init → show) so it
     * re-reads external state such as the active theme — cross-faded. */
    void    Reload();

    /* Transition used by Push when none is given (QT_PARALLAX_LEFT). */
    void     SetDefaultTransition(uint32_t Transition);
    uint32_t DefaultTransition() const;

    pcUISCREEN Current() const;
    int32_t    Depth()   const;      /* number of screens on the stack     */
    boolean    AtRoot()  const;

private:
    Navigator() = default;

    static boolean Enter(pcUISCREEN Screen);   /* Init + Show              */
    static void    Leave(pcUISCREEN Screen);   /* Hide + Destroy           */

    static pGUIOBJECT SharedLayer;             /* LCDIF_LAYER0, app-lifetime */
    static pcUISCREEN Stack[NAV_MAX_DEPTH];
    static uint8_t    Trans[NAV_MAX_DEPTH];    /* transition that entered it */
    static uint8_t    DefTrans;
    static int32_t    TopIdx;                   /* -1 == empty               */
};

extern Navigator& Nav;

#endif /* _NAVIGATOR_H_ */
