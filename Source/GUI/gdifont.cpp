// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2021, 2020 AJScorp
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
 * GDI font rendering — C++ translation.
 *
 * Design Patterns:
 *   Strategy — DrawText dispatches to GDI_DrawText16 or GDI_DrawText32
 *   through a compile-time function-pointer table indexed by TCFORMAT, so
 *   new pixel formats are added by extending the table (OCP).
 *
 * SOLID:
 *   SRP — owns proportional BFC font measurement and rendering only.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "gdi.h"
#include "gdifont.h"

GDIFont& Gdif = GDIFont::GetInstance();

static pBFC_CHARINFO GDI_GetFontCharInfo(pBFC_FONT Font, uint32_t Symbol)
{
    pBFC_FONT_PROP pProp;
    pBFC_CHARINFO  Result = nullptr;

    if (Font == nullptr) return nullptr;

    pProp = const_cast<pBFC_FONT_PROP>(Font->p.pProp);
    while (pProp != nullptr)
    {
        if (Symbol < pProp->FirstChar) break;
        if (Symbol <= pProp->LastChar)
        {
            Result  = const_cast<pBFC_CHARINFO>(pProp->pFirstCharInfo);
            Result += Symbol - pProp->FirstChar;
            break;
        }
        else pProp = const_cast<pBFC_FONT_PROP>(pProp->pNextProp);
    }
    return Result;
}

static pRLIST GDI_DrawText16(pLCONTEXT lc, pTEXT Text, pRECT Client, pRECT Clip,
                             TCOLOR ForeColor, TCOLOR BackColor)
{
    uint16_t  *FrameBuffer;
    int16_t   FrameWidth, XShift, YShift;
    TRECT     TextRect;
    pRLIST    SubRects = nullptr;

    if (lc->ColorFormat != CF_RGB565) return nullptr;

    FrameBuffer = static_cast<uint16_t *>(lc->FrameBuffer);
    FrameWidth  = static_cast<int16_t>(lc->LayerRgn.r - lc->LayerRgn.l + 1);

    ForeColor = RGB_565(ForeColor);
    BackColor = RGB_565(BackColor);

    switch (Text->Align & AH_MASK)
    {
    case AH_RIGHT:
        XShift =  Client->r - Text->Extent.sx - Client->l + 1;
        break;
    case AH_CENTER:
        XShift = (Client->r - Text->Extent.sx - Client->l + 1 + 1) / 2;
        break;
    case AH_LEFT:
    default:
        XShift = 0;
        break;
    }

    switch (Text->Align & AV_MASK)
    {
    case AV_BOTTOM:
        YShift =  Client->b - Text->Extent.sy - Client->t + 1;
        break;
    case AV_CENTER:
        YShift = (Client->b - Text->Extent.sy - Client->t + 1 + 1) / 2;
        break;
    case AV_TOP:
    default:
        YShift = 0;
        break;
    }

    TextRect = Rect(static_cast<int16_t>(Client->l + XShift),
                    static_cast<int16_t>(Client->t + YShift),
                    static_cast<int16_t>(Text->Extent.sx - 1 + Client->l + XShift),
                    static_cast<int16_t>(Text->Extent.sy - 1 + Client->t + YShift));

    if (Gdi.ANDRectangles(&TextRect, Clip))
    {
        uint32_t            PixX, PixY, dx, dy, BitStartIndex;
        uint16_t            *dstImagePtr = &FrameBuffer[FrameWidth * TextRect.t + TextRect.l];
        pBFC_CHARINFO       CharInfo;
        char                *CapPtr;

        SubRects = Gdi.SUBRectangles(Clip, &TextRect);

        PixX = static_cast<uint32_t>(TextRect.l - Client->l); /* Pixel X shift at client */
        PixY = static_cast<uint32_t>(TextRect.t - Client->t); /* Pixel Y shift at client */
        dx   = static_cast<uint32_t>(TextRect.r - TextRect.l + 1); /* X pixels to draw */
        dy   = static_cast<uint32_t>(TextRect.b - TextRect.t + 1); /* Y pixels to draw */

        CapPtr = Gdif.GetStringPosByXShift(&CharInfo, Text,
                                           static_cast<int32_t>(PixX) - XShift,
                                           &BitStartIndex);
        if (CapPtr != nullptr)
        {
            while (dx)
            {
                const uint8_t *SymData;
                uint32_t BitsDraw, BitIndex, tmpX, tmpY, ImagePitch;
                uint16_t *tmpdstImagePtr = dstImagePtr;

                SymData = static_cast<const uint8_t *>(CharInfo->p.pData) +
                          (((PixY - static_cast<uint32_t>(YShift)) * CharInfo->Width + BitStartIndex) >> 3);
                BitIndex = ((PixY - static_cast<uint32_t>(YShift)) * CharInfo->Width + BitStartIndex) & 0x07u;
                BitsDraw = min(dx, static_cast<uint32_t>(CharInfo->Width - BitStartIndex));
                tmpY = dy;
                ImagePitch = static_cast<uint32_t>(FrameWidth) - BitsDraw;

                while (tmpY--)
                {
                    tmpX = BitsDraw;
                    while (tmpX--)
                    {
                        *tmpdstImagePtr++ = (*SymData & (0x80u >> BitIndex)) ?
                            static_cast<uint16_t>(ForeColor) :
                            static_cast<uint16_t>(BackColor);
                        if (++BitIndex > 7u)
                        {
                            BitIndex -= 8u;
                            SymData++;
                        }
                    }
                    tmpdstImagePtr += ImagePitch;
                    BitIndex += CharInfo->Width - BitsDraw;
                    SymData  += BitIndex >> 3;
                    BitIndex &= 0x07u;
                }

                if ((dx -= BitsDraw) != 0u)
                {
                    while (*++CapPtr)
                    {
                        if ((CharInfo = GDI_GetFontCharInfo(Text->Font, static_cast<uint8_t>(*CapPtr))) != nullptr)
                        {
                            BitStartIndex = 0;
                            break;
                        }
                    }
                    if (!*CapPtr) break;
                    TextRect.l  += static_cast<int16_t>(BitsDraw);
                    dstImagePtr += BitsDraw;
                }
            }
        }
        else SubRects = Gdi.DeleteRList(SubRects);
    }
    return SubRects;
}

static pRLIST GDI_DrawText32(pLCONTEXT lc, pTEXT Text, pRECT Client, pRECT Clip,
                             TCOLOR ForeColor, TCOLOR BackColor)
{
    uint32_t  *FrameBuffer;
    int16_t   FrameWidth, XShift, YShift;
    TRECT     TextRect;
    pRLIST    SubRects = nullptr;

    if ((lc->ColorFormat != CF_ARGB8888) &&
            (lc->ColorFormat != CF_PARGB8888) &&
            (lc->ColorFormat != CF_xRGB8888))
        return nullptr;

    FrameBuffer = static_cast<uint32_t *>(lc->FrameBuffer);
    FrameWidth  = static_cast<int16_t>(lc->LayerRgn.r - lc->LayerRgn.l + 1);

    switch (Text->Align & AH_MASK)
    {
    case AH_RIGHT:
        XShift =  Client->r - Text->Extent.sx - Client->l + 1;
        break;
    case AH_CENTER:
        XShift = (Client->r - Text->Extent.sx - Client->l + 1 + 1) / 2;
        break;
    case AH_LEFT:
    default:
        XShift = 0;
        break;
    }

    switch (Text->Align & AV_MASK)
    {
    case AV_BOTTOM:
        YShift =  Client->b - Text->Extent.sy - Client->t + 1;
        break;
    case AV_CENTER:
        YShift = (Client->b - Text->Extent.sy - Client->t + 1 + 1) / 2;
        break;
    case AV_TOP:
    default:
        YShift = 0;
        break;
    }

    TextRect = Rect(static_cast<int16_t>(Client->l + XShift),
                    static_cast<int16_t>(Client->t + YShift),
                    static_cast<int16_t>(Text->Extent.sx - 1 + Client->l + XShift),
                    static_cast<int16_t>(Text->Extent.sy - 1 + Client->t + YShift));

    if (Gdi.ANDRectangles(&TextRect, Clip))
    {
        uint32_t            PixX, PixY, dx, dy, BitStartIndex;
        uint32_t            *dstImagePtr = &FrameBuffer[FrameWidth * TextRect.t + TextRect.l];
        pBFC_CHARINFO       CharInfo;
        char                *CapPtr;

        SubRects = Gdi.SUBRectangles(Clip, &TextRect);

        PixX = static_cast<uint32_t>(TextRect.l - Client->l);
        PixY = static_cast<uint32_t>(TextRect.t - Client->t);
        dx   = static_cast<uint32_t>(TextRect.r - TextRect.l + 1);
        dy   = static_cast<uint32_t>(TextRect.b - TextRect.t + 1);

        CapPtr = Gdif.GetStringPosByXShift(&CharInfo, Text,
                                           static_cast<int32_t>(PixX) - XShift,
                                           &BitStartIndex);
        if (CapPtr != nullptr)
        {
            while (dx)
            {
                const uint8_t *SymData;
                uint32_t BitsDraw, BitIndex, tmpX, tmpY, ImagePitch;
                uint32_t *tmpdstImagePtr = dstImagePtr;

                SymData = static_cast<const uint8_t *>(CharInfo->p.pData) +
                          (((PixY - static_cast<uint32_t>(YShift)) * CharInfo->Width + BitStartIndex) >> 3);
                BitIndex = ((PixY - static_cast<uint32_t>(YShift)) * CharInfo->Width + BitStartIndex) & 0x07u;
                BitsDraw = min(dx, static_cast<uint32_t>(CharInfo->Width - BitStartIndex));
                tmpY = dy;
                ImagePitch = static_cast<uint32_t>(FrameWidth) - BitsDraw;

                while (tmpY--)
                {
                    tmpX = BitsDraw;
                    while (tmpX--)
                    {
                        *tmpdstImagePtr++ = (*SymData & (0x80u >> BitIndex)) ? ForeColor : BackColor;
                        if (++BitIndex > 7u)
                        {
                            BitIndex -= 8u;
                            SymData++;
                        }
                    }
                    tmpdstImagePtr += ImagePitch;
                    BitIndex += CharInfo->Width - BitsDraw;
                    SymData  += BitIndex >> 3;
                    BitIndex &= 0x07u;
                }

                if ((dx -= BitsDraw) != 0u)
                {
                    while (*++CapPtr)
                    {
                        if ((CharInfo = GDI_GetFontCharInfo(Text->Font, static_cast<uint8_t>(*CapPtr))) != nullptr)
                        {
                            BitStartIndex = 0;
                            break;
                        }
                    }
                    if (!*CapPtr) break;
                    TextRect.l  += static_cast<int16_t>(BitsDraw);
                    dstImagePtr += BitsDraw;
                }
            }
        }
        else SubRects = Gdi.DeleteRList(SubRects);
    }
    return SubRects;
}

TTEXTCOLOR TextColor(TCOLOR ForeColor, TCOLOR BackColor)
{
    TTEXTCOLOR tmpTextColor;

    tmpTextColor.ForeColor = ForeColor;
    tmpTextColor.BackColor = BackColor;

    return tmpTextColor;
}

TTEXT Text(const BFC_FONT *Font, char *Caption, TTXTALIGN Align, TTEXTCOLOR Color)
{
    TTEXT tmpText;

    tmpText.Align = Align;
    tmpText.Font  = const_cast<pBFC_FONT>(Font);
    tmpText.Text  = Caption;
    tmpText.Color = Color;
    Gdif.UpdateTextExtent(&tmpText);

    return tmpText;
}

void GDIFont::UpdateTextExtent(pTEXT Text)
{
    if (Text != nullptr)
    {
        TSIZEXY SzXY = {0, 0};

        if ((Text->Text != nullptr) && (Text->Font != nullptr))
        {
            char *p = Text->Text;

            SzXY.sy = Text->Font->FontHeight;

            while (*p)
            {
                pBFC_CHARINFO CharInfo;

                if ((CharInfo = GDI_GetFontCharInfo(Text->Font, static_cast<uint8_t>(*p++))) != nullptr)
                    SzXY.sx = static_cast<uint16_t>(SzXY.sx + CharInfo->Width);
            }
            if (!SzXY.sx) SzXY.sy = 0;
        }
        Text->Extent = SzXY;
    }
}

char *GDIFont::GetStringPosByXShift(pBFC_CHARINFO *CharInfo, pTEXT Text, int32_t ReqXShift,
                                    uint32_t *DataBitIndex)
{
    char     *p;
    uint32_t  CurrentShift = 0;

    if ((Text == nullptr) || (Text->Font == nullptr) || (Text->Text == nullptr)) return nullptr;
    if (ReqXShift < 0) ReqXShift = 0;

    p = Text->Text;
    while (*p)
    {
        pBFC_CHARINFO tmpCharInfo = GDI_GetFontCharInfo(Text->Font, static_cast<uint8_t>(*p));

        if (tmpCharInfo != nullptr)
        {
            uint32_t reqX = static_cast<uint32_t>(ReqXShift);

            if ((reqX >= CurrentShift) && (reqX < (CurrentShift + tmpCharInfo->Width)))
            {
                if (DataBitIndex != nullptr) *DataBitIndex = reqX - CurrentShift;
                if (CharInfo != nullptr)     *CharInfo = tmpCharInfo;
                return p;
            }
            CurrentShift += tmpCharInfo->Width;
        }
        p++;
    }
    return nullptr;
}

pRLIST GDIFont::DrawText(TVLINDEX Layer, pTEXT Text, pRECT Client, pRECT Clip,
                         TCOLOR ForeColor, TCOLOR BackColor)
{
    static pRLIST (*const DrawText[CF_NUM])(pLCONTEXT, pTEXT, pRECT, pRECT, TCOLOR, TCOLOR) =
    {
        nullptr,        /* CF_8IDX */
        GDI_DrawText16, /* CF_RGB565 */
        nullptr,        /* CF_YUYV422 */
        nullptr,        /* CF_RGB888 */
        GDI_DrawText32, /* CF_ARGB8888 */
        GDI_DrawText32, /* CF_PARGB8888 */
        GDI_DrawText32  /* CF_xRGB8888 */
    };

    if (((Layer < LCDIF_NUMLAYERS) && LCDScreen.VLayer[Layer].Initialized) &&
            (Text != nullptr) && (Text->Font != nullptr) && (Text->Text != nullptr) &&
            (Text->Extent.sx > 0) && (Text->Extent.sy > 0) &&
            (Client != nullptr) && (Clip != nullptr))
    {
        TRECT     tmpClip = *Clip;
        pLCONTEXT lc = &LCDScreen.VLayer[Layer];

        if (Gdi.ANDRectangles(&tmpClip, &lc->LayerRgn) &&
                Gdi.ANDRectangles(&tmpClip, Client) &&
                (DrawText[lc->ColorFormat] != nullptr))
            return DrawText[lc->ColorFormat](lc, Text, Client, &tmpClip, ForeColor, BackColor);
    }
    return nullptr;
}
