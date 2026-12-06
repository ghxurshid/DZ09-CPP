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
 * ScreenBase<Derived> — CRTP static polymorphism for full-screen UI surfaces.
 *
 * Why CRTP, not a virtual interface:
 *   The build is compiled with -fno-rtti and links without libsupc++
 *   (-eb_lib=n). A virtual base class would force GCC to emit typeinfo
 *   that references __cxxabiv1::__class_type_info / __vmi_class_type_info
 *   vtables, which live in libsupc++ — those references would fail to
 *   resolve at link time. A non-trivial virtual destructor would also
 *   force __cxa_atexit registration of any static instance, dragging in
 *   __dso_handle. CRTP avoids all of this by binding the contract at
 *   compile time — no vtable, no typeinfo, no atexit hooks.
 *
 * Contract — every screen MUST provide these four public methods:
 *   boolean Initialize();  build the GUI tree (called once)
 *   void    Show();        make visible + start background work
 *   void    Hide();        make invisible + pause background work
 *   void    Destroy();     tear down GUI tree and free resources
 *
 * The base forwards each call to the derived implementation via
 * static_cast, so the dispatch resolves at compile time. The compiler
 * will error if the derived class omits a method.
 *
 * Design Patterns:
 *   Template Method (static) — fixed lifecycle, per-screen behavior.
 *
 * SOLID:
 *   LSP — checked at compile time (missing method → compile error).
 *   ISP — minimum surface required to own a screen.
 *   OCP — adding a new screen is a new ScreenBase<NewScreen> subclass;
 *         no existing code changes.
 *---------------------------------------------------------------------------*/
#ifndef _ISCREEN_H_
#define _ISCREEN_H_

template<class Derived>
class ScreenBase
{
public:
    boolean Initialize() { return Self().Initialize(); }
    void    Show()       { Self().Show(); }
    void    Hide()       { Self().Hide(); }
    void    Destroy()    { Self().Destroy(); }

protected:
    ScreenBase()  = default;
    ~ScreenBase() = default;

private:
    Derived &Self() { return *static_cast<Derived *>(this); }
};

#endif /* _ISCREEN_H_ */
