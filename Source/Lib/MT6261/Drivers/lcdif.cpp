/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2025 - 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * LCDIF — LCD Interface Controller
 *
 * Purpose:
 *   The display compositor. Owns up to 4 hardware layers (LCDIF_LAYER0–3),
 *   composites them with per-layer alpha into a single 240×240 frame, and
 *   pushes it out over the LCDIF SIF bus to the ILI9341 panel. All GUI
 *   drawing in this project (GDI, GuiObj, WatchFace, StatusBar) ultimately
 *   targets layer framebuffers owned by LCDIF.
 *
 * Public API (most-used subset):
 *   Initialize()                       reset block, allocate compositor.
 *   DisableInterface()                 cut the SIF bus (e.g., LCD sleep).
 *   WriteCommand(cmd) / WriteData(d)   raw panel control (ILI9341 init).
 *   ReadData()                         polled read from panel.
 *   AddCommandToQueue(LCDCMD)          push an async update — drained by
 *                                      LCDIF interrupt as the panel idles.
 *   SetupLayer(idx, off, sx, sy, cf, alpha, fg)
 *                                      allocate / re-configure a layer.
 *                                      Allocates the layer's framebuffer
 *                                      based on (sx × sy × bpp).
 *   SetLayerEnabled(idx, on, refresh)
 *   GetLayerPosition / SetLayerPosition
 *   IsLayerInitialized(idx)
 *   UpdateRectangle(rect)              schedule async repaint of a rect.
 *   UpdateRectangleBlocked(rect)       same, but spin until the panel
 *                                      acknowledges (used at init when
 *                                      the IRQ pipeline isn't up yet).
 *   GetScreenPosition / SetScreenPosition  composite framebuffer offset.
 *
 * State:
 *   `LCDScreen` (TSCREEN, global) — composite output context + per-layer
 *   TLCONTEXT bookkeeping (framebuffer pointer, region, BPP, format).
 *   `LCDIFQueue` (pDLIST) — pending TLCDCMD entries.
 *
 * Threats / hazards:
 *   - Framebuffers live in the TLSF heap. A 240×240 RGB565 layer costs
 *     ~115 KB; ARGB8888 costs ~230 KB. Three full-screen layers in the
 *     wrong format will OOM the 3 MiB heap.
 *   - SetupLayer frees the previous framebuffer; any pending IRQ render
 *     against the old pointer must be drained first (or the chip will
 *     DMA out of freed memory). Easy to overlook when re-skinning.
 *   - WriteCommand / WriteData are blocking polls — fine during init,
 *     unacceptable in steady-state painting (always go via the queue).
 *   - The LCDIF IRQ races with the GDI region algebra in `gdi.cpp`; the
 *     latter must run with interrupts disabled around list mutation.
 *   - Layer Z-order is fixed (0 below 3); changing order at runtime is
 *     not supported — design overlays around it (StatusBar = Layer 1).
 *   - Driving the panel without a proper ILI9341 init sequence shows
 *     scrambled output but does not damage the panel.
 *
 * Design Patterns:
 *   Singleton — one LCDIF controller.
 *   Composite — layers compose into a screen.
 *   Command Queue — async updates batched, drained by IRQ.
 * SOLID:
 *   SRP — pixel pipeline only; widget logic is in GUI/.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "lcdif.h"

LCDIF& Lcdif = LCDIF::GetInstance();

const uint8_t CFormatToBPP[] = {1, 2, 0, 3, 4, 4, 4};

pLAYER LCDIF_LAYER[LCDIF_NUMLAYERS] = {(volatile pLAYER) &LCDIF_LAYER0BASE,
                                       (volatile pLAYER) &LCDIF_LAYER1BASE,
                                       (volatile pLAYER) &LCDIF_LAYER2BASE,
                                       (volatile pLAYER) &LCDIF_LAYER3BASE
                                      };

TSCREEN LCDScreen;
pDLIST  LCDIFQueue;

void LCDIF::WriteCommand(uint8_t Cmd)
{
    LCDIF_SCMD0 = Cmd;
}

void LCDIF::WriteData(uint8_t Data)
{
    LCDIF_SDAT0 = Data;
}

uint8_t LCDIF::ReadData()
{
    return LCDIF_SDAT0;
}

void LCDIF::SetClock(TLCDSCLOCK Clock)
{
    PLL_CLK_CONDH = (PLL_CLK_CONDH & ~LCD_MUX_SEL(-1)) | LCD_MUX_SEL(Clock);
}

void LCDIF::StartLCDTransfer()
{
    LCDIF_START = 0;
    LCDIF_START = LCDIF_RUN;
}

boolean LCDIF::IsQueueRunning()
{
    return (LCDIF_START & LCDIF_RUN) != 0;
}

void LCDIF::DeleteCommandFromQueue()
{
    pDLITEM tmpItem = DL_GetFirstItem(LCDIFQueue);

    if (tmpItem != nullptr)
        DL_DeleteItem(LCDIFQueue, tmpItem);
}

boolean LCDIF::GetCommandFromQueue()
{
    pDLITEM tmpItem;

    while((tmpItem = DL_GetFirstItem(LCDIFQueue)) != nullptr)
    {
        pLCDCMD CMD = static_cast<pLCDCMD>(tmpItem->Data);

        if (CMD != nullptr)
        {
            LCDIF_WROIOFS   = LCDIF_WROIOFX(CMD->UpdateRect.l + LCDScreen.ScreenOffset.x) |
                              LCDIF_WROIOFY(CMD->UpdateRect.t + LCDScreen.ScreenOffset.y);
            LCDIF_WROISIZE  = LCDIF_WROICOL(CMD->UpdateRect.r - CMD->UpdateRect.l + 1) |
                              LCDIF_WROIROW(CMD->UpdateRect.b - CMD->UpdateRect.t + 1);

            if (CMD->CMDCount)
            {
                uint32_t i;

                for(i = 0; i < CMD->CMDCount; i++) LCDIF_COMD(i) = CMD->CmdArray[i];
                LCDIF_WROICON &= ~LCDIF_COMMAND_MASK;
                LCDIF_WROICON |= LCDIF_COMMAND(CMD->CMDCount - 1) | LCDIF_ENC;
            }
            else LCDIF_WROICON &= ~LCDIF_ENC;

            DeleteCommandFromQueue();
            return true;
        }
        DeleteCommandFromQueue();
    }
    return false;
}

void LCDIF::RestartQueue()
{
    uint32_t flags = __disable_interrupts();

    if (!IsQueueRunning() && GetCommandFromQueue()) StartLCDTransfer();

    __restore_interrupts(flags);
}

boolean LCDIF::AddCommandToQueue(pLCDCMD CMD)
{
    if ((CMD != nullptr) && DL_AddItemPtr(LCDIFQueue, &CMD->ListHeader))
    {
        RestartQueue();
        while(DL_GetItemsCount(LCDIFQueue) >= MAX_LCDQUEUE_SIZE);
        return true;
    }
    free(CMD);

    return false;
}

void LCDIF::ISR()
{
    uint16_t IntID;

    LCDIF_START = 0;
    if ((IntID = LCDIF_INTSTA) & LCDIF_CPL)
    {
        if (GetCommandFromQueue()) LCDIF_START = LCDIF_RUN;
    }
    else DebugPrint("Unsolicited LCDIF interrupt code 0x%04X!\r\n", IntID);
}

boolean LCDIF::RegisterISR()
{
    return Nvic.RegisterIRQ(IRQ_LCD_CODE, ISR, IRQ_SENS_LEVEL, true, true);
}

boolean LCDIF::UnregisterISR()
{
    return Nvic.UnregisterIRQ(IRQ_LCD_CODE);
}

void LCDIF::DisableInterface()
{
    LCDScreen.Initialized = false;

    LCDIF_INTEN = 0;
    LCDIF_START = LCDIF_INT_RESET;

    UnregisterISR();

    LCDDRV_Sleep();
    Pctl.PowerDown(PD_LCD);
    Pctl.PowerDown(PD_SLCD);
    LCDIFQueue = DL_Delete(LCDIFQueue, true);
}

boolean LCDIF::Initialize()
{
    memset(&LCDScreen, 0x00, sizeof(LCDScreen));

    Gpio.Setup(LCD_RESET, GPMODE(LCD_RESET_MODE));
    Gpio.Setup(   LCD_CE, GPMODE(LCD_CE_MODE));
    Gpio.Setup(  LCD_SCK, GPMODE(LCD_SCK_MODE));
    Gpio.Setup(  LCD_SDA, GPMODE(LCD_SDA_MODE));

    SetClock(LCD_MUX_MPLL_DIV4);
    Pctl.PowerUp(PD_SLCD);
    Pctl.PowerUp(PD_LCD);

    LCDScreen.ScreenRgn = Rect(0, 0, LCD_XRESOLUTION - 1, LCD_YRESOLUTION - 1);
    LCDScreen.ScreenOffset = Point(0, 0);
    LCDScreen.ScreenCount = 1;
    LCDScreen.ScreenIndex = 0;

    LCDScreen.VLayer[0].LayerEnMask = LCDIF_L0EN;
    LCDScreen.VLayer[1].LayerEnMask = LCDIF_L1EN;
    LCDScreen.VLayer[2].LayerEnMask = LCDIF_L2EN;
    LCDScreen.VLayer[3].LayerEnMask = LCDIF_L3EN;

    LCDIF_INTEN = 0;
    LCDIF_START = LCDIF_INT_RESET;
    LCDIF_START = 0;

    if (LCDIFQueue == nullptr)  LCDIFQueue = DL_Create();
    if ((LCDIFQueue == nullptr) || !RegisterISR())
    {
        if (LCDIFQueue == nullptr)
        {
            DebugPrint("Failed! (Insufficient memory)\r\n");
            DebugPrint(" Total used %uKiB\r\n", GetTotalUsedMemory() >> 10);
        }
        else DebugPrint("Failed! (Unable to register LCD ISR 0x%02X)\r\n", IRQ_LCD_CODE);
        DisableInterface();
        return false;
    }

    LCDIF_RSTB = LCDIF_RESET0;
    Usc.Pause_us(1000);
    LCDIF_RSTB = LCDIF_RESET1;

    LCDIF_SIF0_TIMING = LCD_SIF_TIMINGS;
    LCDIF_SIF_CON = LCD_SIF_CON;

    LCDIF_WROICON = LCD_SIF_WROI;
    LCDIF_WROICADD = LCDIF_CSIF0;
    LCDIF_WROIDADD = LCDIF_DSIF0;
    LCDIF_WROIOFS = LCDIF_WROIOFX(0) | LCDIF_WROIOFY(0);
    LCDIF_WROISIZE = LCDIF_WROICOL(LCD_XRESOLUTION) | LCDIF_WROIROW(LCD_YRESOLUTION);
    LCDIF_WROI_BGCLR = LCD_BACKCOLOR;

    if (LCDDRV_Initialize())
    {
        LCDIF_INTEN = LCDIF_CPL;
        LCDScreen.Initialized = true;
        DebugPrint("Complete.\r\n");
        return true;
    }

    DisableInterface();
    DebugPrint("Failed! (Can't initialize LCD driver)\r\n");
    return false;
}

boolean LCDIF::SetupLayer(TVLINDEX Layer, TPOINT Offset, uint32_t SizeX, uint32_t SizeY,
                          TCFORMAT CFormat, uint8_t GlobalAlpha, uint32_t ForeColor)
{
    (void)ForeColor;
    if (Layer >= LCDIF_NUMLAYERS) return false;

    LCDScreen.VLayer[Layer].Enabled = false;
    LCDScreen.VLayer[Layer].Initialized = false;
    LCDIF_WROICON &= ~LCDScreen.VLayer[Layer].LayerEnMask;
    if (LCDScreen.VLayer[Layer].FrameBuffer != nullptr)
    {
        free(LCDScreen.VLayer[Layer].FrameBuffer);
        LCDScreen.VLayer[Layer].FrameBuffer = nullptr;
    }

    if (SizeX && SizeY && (CFormat < CF_NUM))
    {
        uint32_t n;

        LCDScreen.VLayer[Layer].LayerRgn = Rect(0, 0, SizeX - 1, SizeY - 1);
        LCDScreen.VLayer[Layer].LayerOffset = Offset;
        LCDScreen.VLayer[Layer].ColorFormat = CFormat;
        LCDScreen.VLayer[Layer].BPP = CFormatToBPP[CFormat];

        n = SizeX * SizeY * LCDScreen.VLayer[Layer].BPP;
        if (n)
        {
            LCDScreen.VLayer[Layer].FrameBuffer = malloc(n);
            if (LCDScreen.VLayer[Layer].FrameBuffer != nullptr)
            {
                LCDIF_LAYER[Layer]->LCDIF_LWINCON = LCDIF_LROTATE(LCDIF_LR_NO) | LCDIF_LCF(CFormat);
                if ((CFormat == LCDIF_LCF_ARGB8888) || (CFormat == LCDIF_LCF_PARGB8888) || (GlobalAlpha != 0xFF))
                    LCDIF_LAYER[Layer]->LCDIF_LWINCON |= LCDIF_LALPHA(GlobalAlpha) | LCDIF_LALPHA_EN;

                LCDIF_LAYER[Layer]->LCDIF_LWINOFFS  = LCDIF_LWINOF_X(Offset.x) | LCDIF_LWINOF_Y(Offset.y);
                LCDIF_LAYER[Layer]->LCDIF_LWINADD   = reinterpret_cast<uint32_t>(LCDScreen.VLayer[Layer].FrameBuffer);
                LCDIF_LAYER[Layer]->LCDIF_LWINSIZE  = LCDIF_LCOLS(SizeX) | LCDIF_LROWS(SizeY);
                LCDIF_LAYER[Layer]->LCDIF_LWINSCRL  = LCDIF_LSCCOL(0) | LCDIF_LSCROW(0);
                LCDIF_LAYER[Layer]->LCDIF_LWINMOFS  = LCDIF_LMOFCOL(0) | LCDIF_LMOFROW(0);
                LCDIF_LAYER[Layer]->LCDIF_LWINPITCH = LCDScreen.VLayer[Layer].BPP * SizeX;

                LCDScreen.VLayer[Layer].Initialized = true;
            }
        }
    }
    return LCDScreen.VLayer[Layer].Initialized;
}

boolean LCDIF::SetLayerEnabled(TVLINDEX Layer, boolean Enabled, boolean UpdateScreen)
{
    TRECT LayerRect;

    if ((Layer >= LCDIF_NUMLAYERS) || !LCDScreen.VLayer[Layer].Initialized) return false;

    if (LCDScreen.VLayer[Layer].Enabled != Enabled)
    {
        if (Enabled) LCDIF_WROICON |= LCDScreen.VLayer[Layer].LayerEnMask;
        else LCDIF_WROICON &= ~LCDScreen.VLayer[Layer].LayerEnMask;

        LCDScreen.VLayer[Layer].Enabled = Enabled;

        if (UpdateScreen)
        {
            LayerRect = LCDScreen.VLayer[Layer].LayerRgn;
            LayerRect.l += LCDScreen.VLayer[Layer].LayerOffset.x - LCDScreen.ScreenOffset.x;
            LayerRect.r += LCDScreen.VLayer[Layer].LayerOffset.x - LCDScreen.ScreenOffset.x;
            LayerRect.t += LCDScreen.VLayer[Layer].LayerOffset.y - LCDScreen.ScreenOffset.y;
            LayerRect.b += LCDScreen.VLayer[Layer].LayerOffset.y - LCDScreen.ScreenOffset.y;
            if (Gdi.ANDRectangles(&LayerRect, &LCDScreen.ScreenRgn))
                UpdateRectangle(LayerRect);
        }
    }
    return LCDScreen.VLayer[Layer].Enabled;
}

boolean LCDIF::GetLayerPosition(TVLINDEX Layer, pRECT Position)
{
    if ((Layer >= LCDIF_NUMLAYERS) || !LCDScreen.VLayer[Layer].Initialized) return false;

    if (Position != nullptr)
        *Position = Gdi.LocalToGlobalRct(&LCDScreen.VLayer[Layer].LayerRgn,
                                         &LCDScreen.VLayer[Layer].LayerOffset);
    return true;
}

boolean LCDIF::SetLayerPosition(TVLINDEX Layer, TRECT Position, boolean UpdateScreen)
{
    if (((Layer < LCDIF_NUMLAYERS) && LCDScreen.VLayer[Layer].Initialized) &&
            (Position.l >= 0) && (Position.t >= 0) &&
            (Position.r >= 0) && (Position.b >= 0))
    {
        pLCONTEXT ModLayer = &LCDScreen.VLayer[Layer];
        TRECT     PrevLayerPosition = Gdi.LocalToGlobalRct(&ModLayer->LayerRgn, &ModLayer->LayerOffset);

        if (memcmp(&PrevLayerPosition, &Position, sizeof(TRECT)) != 0)
        {
            uint32_t intflags;
            boolean  ChangedPitch = (ModLayer->LayerRgn.r - ModLayer->LayerRgn.l) != (Position.r - Position.l);
            boolean  ChangedHeight = (ModLayer->LayerRgn.b - ModLayer->LayerRgn.t) != (Position.b - Position.t);
            TRECT    NewLayerRgn = Gdi.GlobalToLocalRct(&Position, &Position.lt);
            uint32_t CurrentFrameSize = (ModLayer->LayerRgn.r + 1) * (ModLayer->LayerRgn.b + 1) * ModLayer->BPP;
            uint32_t NewFrameSize = (NewLayerRgn.r + 1) * (NewLayerRgn.b + 1) * ModLayer->BPP;

            while(DL_GetItemsCount(LCDIFQueue) || IsQueueRunning()) {}

            intflags = __disable_interrupts();

            if (CurrentFrameSize != NewFrameSize)
            {
                void *p;

                if (ChangedPitch) p = malloc(NewFrameSize);
                else p = realloc(ModLayer->FrameBuffer, NewFrameSize);

                if (p == nullptr) return false;
                if (ChangedPitch) free(ModLayer->FrameBuffer);
                ModLayer->FrameBuffer = p;
            }

            ModLayer->LayerOffset = Position.lt;
            ModLayer->LayerRgn = NewLayerRgn;

            LCDIF_LAYER[Layer]->LCDIF_LWINOFFS = LCDIF_LWINOF_X(ModLayer->LayerOffset.x) |
                                                 LCDIF_LWINOF_Y(ModLayer->LayerOffset.y);
            LCDIF_LAYER[Layer]->LCDIF_LWINADD  = reinterpret_cast<uint32_t>(ModLayer->FrameBuffer);
            LCDIF_LAYER[Layer]->LCDIF_LWINSIZE  = LCDIF_LCOLS(ModLayer->LayerRgn.r + 1) |
                                                  LCDIF_LROWS(ModLayer->LayerRgn.b + 1);
            LCDIF_LAYER[Layer]->LCDIF_LWINPITCH = ModLayer->BPP * (ModLayer->LayerRgn.r + 1);

            __restore_interrupts(intflags);

            if (UpdateScreen && ModLayer->Enabled)
            {
                pRLIST UpdateRects = Gdi.SUBRectangles(&PrevLayerPosition, &Position);

                if (!ChangedPitch && !ChangedHeight)
                    UpdateRectangle(Gdi.GlobalToLocalRct(&Position, &LCDScreen.ScreenOffset));
                if (UpdateRects != nullptr)
                {
                    uint32_t i;

                    for(i = 0; i < UpdateRects->Count; i++)
                        UpdateRectangle(Gdi.GlobalToLocalRct(&UpdateRects->Item[i],
                                                             &LCDScreen.ScreenOffset));

                    Gdi.DeleteRList(UpdateRects);
                }
            }
        }
        return true;
    }
    return false;
}

TRECT LCDIF::GetScreenPosition()
{
    return Gdi.LocalToGlobalRct(&LCDScreen.ScreenRgn, &LCDScreen.ScreenOffset);
}

boolean LCDIF::SetScreenPosition(TRECT Position, boolean UpdateScreen)
{
    TRECT PrevPosition = Gdi.LocalToGlobalRct(&LCDScreen.ScreenRgn, &LCDScreen.ScreenOffset);

    if (!LCDScreen.Initialized) return false;

    if (memcmp(&PrevPosition, &Position, sizeof(TRECT)) != 0)
    {
        uint32_t intflags = __disable_interrupts();

        LCDScreen.ScreenOffset = Position.lt;
        LCDScreen.ScreenRgn = Gdi.GlobalToLocalRct(&Position, &LCDScreen.ScreenOffset);

        LCDIF_WROIOFS = LCDIF_WROIOFX(LCDScreen.ScreenOffset.x) |
                        LCDIF_WROIOFY(LCDScreen.ScreenOffset.y);
        LCDIF_WROISIZE = LCDIF_WROICOL(LCDScreen.ScreenRgn.r - 1) |
                         LCDIF_WROIROW(LCDScreen.ScreenRgn.b - 1);
        __restore_interrupts(intflags);

        if (UpdateScreen)
            UpdateRectangle(LCDScreen.ScreenRgn);
    }
    return true;
}

boolean LCDIF::IsLayerInitialized(TVLINDEX Layer)
{
    return (Layer < LCDIF_NUMLAYERS) && LCDScreen.VLayer[Layer].Initialized;
}

static boolean UpdatesHeld = false;

void LCDIF::UpdateRectangle(TRECT Rct)
{
    if (!UpdatesHeld) PushFrame(Rct);
}

void LCDIF::PushFrame(TRECT Rct)
{
    if (Gdi.ANDRectangles(&Rct, &LCDScreen.ScreenRgn))
    {
        pLCDCMD Command = LCDDRV_SetOutputWindow(&Rct);

        if (Command != nullptr)
            AddCommandToQueue(Command);
    }
}

void LCDIF::UpdateRectangleBlocked(pRECT Rct)
{
    if (Rct == nullptr) return;

    UpdateRectangle(*Rct);
    while(IsQueueRunning());
}

boolean LCDIF::IsBusy()
{
    return (DL_GetItemsCount(LCDIFQueue) != 0) || IsQueueRunning();
}

void LCDIF::HoldUpdates(boolean Hold)
{
    UpdatesHeld = Hold;
}

boolean LCDIF::SetLayerScanBuffer(TVLINDEX Layer, const void *Buffer)
{
    if ((Layer >= LCDIF_NUMLAYERS) || !LCDScreen.VLayer[Layer].Initialized) return false;
    if (Buffer == nullptr) Buffer = LCDScreen.VLayer[Layer].FrameBuffer;
    LCDIF_LAYER[Layer]->LCDIF_LWINADD = reinterpret_cast<uint32_t>(Buffer);
    return true;
}
