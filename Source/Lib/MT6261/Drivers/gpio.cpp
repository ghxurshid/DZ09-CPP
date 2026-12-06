/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * GPIO — General-Purpose I/O / Pin Mux
 *
 * Purpose:
 *   Owns all 56 multi-purpose pins of the MT6261. Each pin can be muxed
 *   between several function blocks (UART, LCDIF, MSDC, EINT, plain
 *   I/O, …) — this driver writes the mux selectors and the input/output
 *   direction. Every other driver (LCDIF, FT6236, SD, USART) calls
 *   `Gpio.Setup(pin, MODE_xxx)` before its own initialisation.
 *
 * Public API:
 *   Initialize()                      reset all pins to a known input mode.
 *   Setup(pin, GPIOxx_MODE_yyy_flags) bit-field — picks function + I/O
 *                                     direction + pull + drive strength.
 *
 * Threats / hazards:
 *   - Pin numbers are SoC-specific (GPIO00 … GPIO55) and mode constants
 *     are pin-specific (GPIO45_MODE_LSRSTB only valid for GPIO45). The
 *     macro grid in `gpio.h` enforces this — never pass a number you
 *     computed at runtime.
 *   - Two drivers fighting over one pin (different mux) → silent error.
 *     There is no contention check. Pin assignment is centralised in
 *     `appconfig.h` to make collisions visible.
 *   - Pin mode change can briefly emit a glitch on the line. For pins
 *     driving sensitive peripherals (reset, CE), program the safe value
 *     to the output register BEFORE muxing the function.
 *   - Setup() does not power-up the host block — drivers must call
 *     Pctl.PowerUp(...) first.
 *
 * Design Patterns:
 *   Singleton — one GPIO block.
 * SOLID:
 *   SRP — pin mux/direction only; per-driver pin semantics live with
 *         the driver.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gpio.h"

GPIO& Gpio = GPIO::GetInstance();

void GPIO::Initialize()
{
    GPIO_DIR0_CLR = GPIO_DIR0_MASK;                                                                 // Set all GPIO input
    GPIO_DIR1_CLR = GPIO_DIR1_MASK;

    GPIO_PULLEN0_CLR  = PULLEN0_MASK;                                                               // Disable Pullup/PullDown
    GPIO_PULLEN1_CLR  = PULLEN1_MASK;
    GPIO_RESEN0_0_CLR = RESEN0_0_MASK;
    GPIO_RESEN0_1_CLR = RESEN0_1_MASK;
    GPIO_RESEN1_0_CLR = RESEN1_0_MASK;
    GPIO_RESEN1_1_CLR = RESEN1_1_MASK;

    GPIO_MODE0_CLR = GPIO_MODE0MASK;                                                                // Set pins mode
    GPIO_MODE1_CLR = GPIO_MODE1MASK;
    GPIO_MODE2_CLR = GPIO_MODE2MASK;
    GPIO_MODE3_CLR = GPIO_MODE3MASK;
    GPIO_MODE4_CLR = GPIO_MODE4MASK;
    GPIO_MODE5_CLR = GPIO_MODE5MASK;
    GPIO_MODE6_CLR = GPIO_MODE6MASK;

    Setup(GPIO51, GPMODE(GPIO51_MODE_RESETB));
#if _DEBUG_
    Setup(DBG_RXPIN, GPMODE(DBG_RXPIN_MODE));
    Setup(DBG_TXPIN, GPMODE(DBG_TXPIN_MODE));
#endif
}

void GPIO::Setup(uint32_t Pin, uint32_t Flags)
{
    if (Pin <= GPIOMAX)
    {
        if (Flags & GPDO) GPIO_SETDIROUT(Pin);
        else GPIO_SETDIRIN(Pin);

        if (Flags & GPDIEN) GPIO_SETINPUTEN(Pin);
        else GPIO_SETINPUTDIS(Pin);

        if (Flags & GPPDN) GPIO_SETPULLDOWN(Pin);
        else GPIO_SETPULLUP(Pin);

        if (Flags & GPPULLEN) GPIO_PULLENABLE(Pin);
        else GPIO_PULLDISABLE(Pin);

        if (Flags & GPSMT) GPIO_SMTENABLE(Pin);
        else GPIO_SMTDISABLE(Pin);

        GPIO_SETMODE(Pin, (Flags >> 8));
    }
}
