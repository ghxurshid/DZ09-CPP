/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2020, 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
#ifndef _EMI_H_
#define _EMI_H_

#include "patterns.hpp"

typedef enum
{
    MR_BOOTCODE = 0,                                                                                // Boot jump code
    MR_FB0RB1   = 2,                                                                                // Flash - Bank0, RAM - Bank1
    MR_FB1RB0   = 3                                                                                 // Flash - Bank1, RAM - Bank0
} MREMAP;

#define EMI_REMAP                   (*(volatile uint16_t *)(BOOT_ENG_BASE))
#define EMI_REMAP_MODE_MASK         0x03

class EMI : public Singleton<EMI>
{
    friend class Singleton<EMI>;
public:
    void MemoryRemap(MREMAP Mode);

private:
    EMI() = default;
};

extern EMI& Emi;

#endif /* _EMI_H_ */
