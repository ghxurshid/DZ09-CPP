// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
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
 * ImageLoad — see imageload.h for design rationale.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "imageload.h"

ImageLoad& Img = ImageLoad::GetInstance();

/* BMP layout constants. */
constexpr uint32_t BMP_FILE_HDR_SIZE = 14;
constexpr uint32_t BMP_DIB_MIN_SIZE  = 40;   /* BITMAPINFOHEADER */
constexpr uint16_t BMP_MAGIC         = 0x4D42u;  /* 'BM' little-endian */

uint16_t ImageLoad::ReadU16LE(const uint8_t *p)
{
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ImageLoad::ReadU32LE(const uint8_t *p)
{
    return  static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

int32_t ImageLoad::ReadI32LE(const uint8_t *p)
{
    return static_cast<int32_t>(ReadU32LE(p));
}

uint16_t ImageLoad::PackRGB565(uint8_t B, uint8_t G, uint8_t R)
{
    return static_cast<uint16_t>(
        ((static_cast<uint16_t>(R) & 0xF8u) << 8) |
        ((static_cast<uint16_t>(G) & 0xFCu) << 3) |
        ((static_cast<uint16_t>(B)        ) >> 3));
}

/*============================================================================
 * BMP decode
 *============================================================================*/

TIMGRESULT ImageLoad::DecodeBMP(const uint8_t *Data, uint32_t Size, TIMAGE *Out)
{
    if ((Data == nullptr) || (Out == nullptr)) return IMG_BAD_FORMAT;

    /* Defensive — leave Out clean on failure. */
    Out->Width = Out->Height = 0;
    Out->Format = CF_RGB565;
    Out->Pixels = nullptr;
    Out->PixelsSize = 0;

    if (Size < (BMP_FILE_HDR_SIZE + BMP_DIB_MIN_SIZE)) return IMG_DATA_TOO_SMALL;

    /* File header */
    if (ReadU16LE(Data + 0) != BMP_MAGIC) return IMG_BAD_MAGIC;
    const uint32_t PixelOffset = ReadU32LE(Data + 10);

    /* DIB header */
    const uint8_t *Dib = Data + BMP_FILE_HDR_SIZE;
    const uint32_t DibSize  = ReadU32LE(Dib + 0);
    if (DibSize < BMP_DIB_MIN_SIZE) return IMG_BAD_FORMAT;
    if ((BMP_FILE_HDR_SIZE + DibSize) > Size) return IMG_DATA_TOO_SMALL;

    const int32_t  Width        = ReadI32LE(Dib + 4);
    const int32_t  HeightRaw    = ReadI32LE(Dib + 8);
    const uint16_t Planes       = ReadU16LE(Dib + 12);
    const uint16_t Bpp          = ReadU16LE(Dib + 14);
    const uint32_t Compression  = ReadU32LE(Dib + 16);
    /* DibBytes 20: ImageSize (may be 0); 24: ppm_x; 28: ppm_y;
     *         32: clr_used;   36: clr_important. */

    if ((Width  <= 0) || (Width  > 0xFFFF)) return IMG_BAD_FORMAT;
    if ((HeightRaw == 0) || (HeightRaw < -0xFFFF) || (HeightRaw > 0xFFFF)) return IMG_BAD_FORMAT;
    if (Planes != 1)              return IMG_BAD_FORMAT;
    if (Compression != 0)         return IMG_BAD_FORMAT;
    if ((Bpp != 24) && (Bpp != 32)) return IMG_BAD_FORMAT;

    const boolean TopDown = (HeightRaw < 0);
    const uint32_t Height = static_cast<uint32_t>(TopDown ? -HeightRaw : HeightRaw);
    const uint32_t W      = static_cast<uint32_t>(Width);

    const uint32_t BytesPerPx     = (Bpp == 24) ? 3u : 4u;
    const uint32_t RawRowBytes    = W * BytesPerPx;
    const uint32_t Stride         = (RawRowBytes + 3u) & ~3u;          /* 4-byte align */
    const uint32_t PixelsNeeded   = Stride * Height;

    if ((PixelOffset + PixelsNeeded) > Size) return IMG_DATA_TOO_SMALL;

    /* Allocate output (RGB565). */
    const uint32_t OutSize = W * Height * 2u;
    uint16_t *OutPx = static_cast<uint16_t *>(malloc(OutSize));
    if (OutPx == nullptr) return IMG_OUT_OF_MEMORY;

    const uint8_t *Src = Data + PixelOffset;

    /* BMP rows are bottom-up unless TopDown set. */
    for (uint32_t y = 0; y < Height; ++y)
    {
        const uint32_t SrcRow = TopDown ? y : (Height - 1u - y);
        const uint8_t *RowPtr = Src + (SrcRow * Stride);
        uint16_t *Dst = OutPx + (y * W);

        for (uint32_t x = 0; x < W; ++x)
        {
            const uint8_t B = RowPtr[x * BytesPerPx + 0];
            const uint8_t G = RowPtr[x * BytesPerPx + 1];
            const uint8_t R = RowPtr[x * BytesPerPx + 2];
            Dst[x] = PackRGB565(B, G, R);
        }
    }

    Out->Width      = static_cast<uint16_t>(W);
    Out->Height     = static_cast<uint16_t>(Height);
    Out->Format     = CF_RGB565;
    Out->Pixels     = reinterpret_cast<uint8_t *>(OutPx);
    Out->PixelsSize = OutSize;
    return IMG_OK;
}

void ImageLoad::Free(TIMAGE *Image)
{
    if (Image == nullptr) return;
    if (Image->Pixels != nullptr)
    {
        free(Image->Pixels);
        Image->Pixels = nullptr;
    }
    Image->Width = Image->Height = 0;
    Image->PixelsSize = 0;
}

/*============================================================================
 * Blit
 *============================================================================*/

void ImageLoad::Draw(TVLINDEX Layer, TPOINT At, const TIMAGE *Image)
{
    if ((Image == nullptr) || (Image->Pixels == nullptr)) return;
    if ((Image->Width == 0) || (Image->Height == 0))      return;

    const uint16_t *Px = reinterpret_cast<const uint16_t *>(Image->Pixels);
    const uint32_t  W  = Image->Width;
    const uint32_t  H  = Image->Height;

    for (uint32_t y = 0; y < H; ++y)
    {
        for (uint32_t x = 0; x < W; ++x)
        {
            const uint16_t Rgb = Px[y * W + x];

            /* Expand RGB565 → 24-bit for the GDI primitive. The Gdi layer
             * truncates back to the layer's actual format when it writes
             * to the framebuffer. */
            const uint8_t R = static_cast<uint8_t>((Rgb >> 11) & 0x1Fu) << 3;
            const uint8_t G = static_cast<uint8_t>((Rgb >> 5)  & 0x3Fu) << 2;
            const uint8_t B = static_cast<uint8_t>( Rgb        & 0x1Fu) << 3;

            const TCOLOR C = static_cast<TCOLOR>(
                0xFF000000u |
                (static_cast<uint32_t>(B) << 16) |
                (static_cast<uint32_t>(G) <<  8) |
                 static_cast<uint32_t>(R));

            TPOINT P;
            P.x = static_cast<int16_t>(At.x + x);
            P.y = static_cast<int16_t>(At.y + y);
            Gdi.SetPixel(Layer, P, C);
        }
    }
}
