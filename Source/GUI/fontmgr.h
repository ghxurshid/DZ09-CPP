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
 * FontMgr — semantic font registry.
 *
 * Callers ask for a font by ROLE (FS_SMALL, FS_BODY, …) rather than by
 * binary handle. This decouples UI code from the actual BFC blobs:
 *   - Today every slot returns `fontCourier20h` (the only blob compiled
 *     in via `Source/GUI/Resource/fontlib.a`).
 *   - When more sizes are added, `FontMgr::Initialize` is the single place
 *     that maps roles to blobs. Call sites do not change.
 *
 * Adding a new font:
 *   1. Generate a BFC blob with the project's font tool (`tools/`) and
 *      add it to fontlib.a / fontlib.h.
 *   2. In FontMgr::Initialize, point the matching slot at the new blob.
 *   3. (Optional) add a new role to TFONTSLOT if a new size category is
 *      needed.
 *
 * Design Patterns:
 *   Singleton — single registry per build.
 *   Strategy  — slots are interchangeable; UI code never branches on the
 *               concrete font.
 *
 * SOLID:
 *   SRP — font lookup only; no rendering (that's GDIFont's job).
 *   DIP — UI code depends on this abstraction, not on `fontlib.h` exports.
 *---------------------------------------------------------------------------*/
#ifndef _FONTMGR_H_
#define _FONTMGR_H_

#include "patterns.hpp"
#include "bfcfont.h"

typedef enum tag_FONTSLOT
{
    FS_SMALL    = 0,        /* status bar, captions          (target 12 px) */
    FS_BODY     = 1,        /* menus, list rows              (target 16 px) */
    FS_LARGE    = 2,        /* primary labels                (target 20 px) */
    FS_XLARGE   = 3,        /* watch face HH:MM headline     (target 28 px) */

    FS_NUMSLOTS
} TFONTSLOT;

class FontMgr : public Singleton<FontMgr>
{
    friend class Singleton<FontMgr>;
public:
    /* Populate the slot table from compiled-in font blobs. Safe to call
     * before any GUI code asks for a font. */
    void Initialize();

    /* Hot-swap a slot at runtime. Useful for skinning or for replacing
     * the default with a user-loaded font from SF/SD. nullptr is treated
     * as "use the project default" (FontMgr::Default()). */
    void Register(TFONTSLOT Slot, pBFC_FONT Font);

    /* Look up the font for a role. Never returns nullptr — falls back to
     * the project default so call sites can `Gdif.DrawText(... font, ...)`
     * without a null check. */
    pBFC_FONT Get(TFONTSLOT Slot) const;

    /* The single guaranteed-present font. Use it for emergency / boot
     * messages before Initialize() has run. */
    static pBFC_FONT Default();

private:
    FontMgr() = default;

    static pBFC_FONT Slots[FS_NUMSLOTS];
    static boolean   Ready;
};

extern FontMgr& Fm;

#endif /* _FONTMGR_H_ */
