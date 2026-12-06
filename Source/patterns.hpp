/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2025 AJScorp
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
#ifndef _PATTERNS_HPP_
#define _PATTERNS_HPP_

/*---------------------------------------------------------------------------
 * C++ DESIGN PATTERNS INFRASTRUCTURE
 *
 * Embedded constraints:
 *   -fno-exceptions        — no try/catch, no exception specs
 *   -fno-rtti              — no dynamic_cast / typeid
 *   -fno-use-cxa-atexit    — no static destructor registration
 *   -fno-threadsafe-statics — no __cxa_guard_acquire/release for function-
 *                            local statics (no RTOS, single-threaded init)
 *
 * Patterns provided:
 *   NonCopyable      — prevents copy construction / assignment
 *   Singleton<T>     — Meyers singleton (safe for embedded with explicit Init())
 *   operator new / delete — routed through TLSF allocator
 *---------------------------------------------------------------------------*/

#include "memory.h"

/*---------------------------------------------------------------------------
 * Pure-virtual stub — called if a pure-virtual function is ever invoked
 * at runtime (should never happen in a correct program).
 * Provide the symbol so the linker is satisfied.
 *---------------------------------------------------------------------------*/
extern "C" void __cxa_pure_virtual(void);

/* Itanium ABI guard + ARMv5 memory-barrier stubs are defined in
 * Source/System/cxx_abi.cpp (strong symbols, both targets). They are
 * needed because:
 *   1) -eb_lib=n excludes libgcc, so __sync_synchronize is unresolved
 *   2) GCC's __sync_synchronize is a builtin and bypasses inline
 *      header definitions when emitted from static-local init code. */

/*===========================================================================
 * NonCopyable
 * Base class that deletes copy constructor and copy-assignment operator.
 * Inherit privately to prevent unintentional copying.
 *===========================================================================*/
class NonCopyable
{
protected:
    NonCopyable()  = default;
    ~NonCopyable() = default;

private:
    NonCopyable(const NonCopyable&)            = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
};

/*===========================================================================
 * Singleton<T>  — CRTP-based Meyers singleton
 *
 * Usage:
 *   class MyManager : public Singleton<MyManager> {
 *       friend class Singleton<MyManager>;
 *   public:
 *       void DoSomething();
 *   private:
 *       MyManager() = default;
 *   };
 *
 *   // NonCopyable is inherited privately by Singleton<T> — do NOT inherit
 *   // NonCopyable a second time; that creates an ambiguous base.
 *
 * The instance is a function-local static — constructed on first call to
 * GetInstance().  Because the device has no RTOS, and global constructors
 * run before main(), this is called explicitly from the appropriate Init()
 * function to control initialization order.
 *
 * NOTE: the function-local static approach is safe with GCC's -fno-use-cxa-atexit
 * because static locals never registered atexit destructors with that flag.
 *===========================================================================*/
template<typename T>
class Singleton : private NonCopyable
{
public:
    static T& GetInstance()
    {
        static T instance;
        return instance;
    }

protected:
    Singleton()  = default;
    ~Singleton() = default;
};

/*===========================================================================
 * Global operator new / delete — route through TLSF-backed allocator.
 *
 * -fno-exceptions: operator new does NOT throw std::bad_alloc; it returns
 * nullptr on failure (nothrow semantics by convention).
 *
 * Placement new is already provided by GCC's <new> header; we do NOT
 * redefine it here to avoid redefinition errors.
 *===========================================================================*/
inline void* operator new(size_t size)
{
    return malloc(size);
}

inline void* operator new[](size_t size)
{
    return malloc(size);
}

inline void operator delete(void* ptr) noexcept
{
    free(ptr);
}

inline void operator delete[](void* ptr) noexcept
{
    free(ptr);
}

/* C++14 sized delete — required by the standard when -fno-rtti */
inline void operator delete(void* ptr, size_t) noexcept
{
    free(ptr);
}

inline void operator delete[](void* ptr, size_t) noexcept
{
    free(ptr);
}

#endif /* _PATTERNS_HPP_ */
