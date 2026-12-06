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
 * ImageLoad — raster image loader.
 *
 * Purpose:
 *   Decode pre-bundled BMP images into RGB565 pixel buffers ready to
 *   blit onto an LCDIF layer. Used for wallpapers, app icons, and
 *   incoming-call/SMS contact photos once SD/FatFs is online.
 *
 * Format support:
 *   - BMP 24-bit BGR (the common Photoshop "BMP File" export).
 *   - BMP 32-bit BGRA (the alpha is dropped on decode; consider a
 *     pre-multiplied-alpha format if blending is ever needed).
 *   - No RLE, no palette, no compression. Use Paint.NET / GIMP "Windows
 *     Bitmap → 24-bit BMP" for source files.
 *   - PNG / JPEG / WEBP are NOT supported. They require external libs
 *     (libpng / picojpeg / stb_image) that have not been ported yet.
 *
 * Why RGB565:
 *   It is what LCDIF layers in this project are configured to render
 *   (CF_RGB565). Decoding straight to the final format avoids a second
 *   conversion pass and halves the framebuffer footprint vs ARGB8888.
 *
 * Public API:
 *   DecodeBMP(Data, Size, *Out)        decode into a fresh TIMAGE; on
 *                                      success the caller owns Out->Pixels
 *                                      (freed via Free()).
 *   Free(*Img)                         free pixel buffer; idempotent.
 *   Draw(Layer, At, *Img)              copy image onto a layer at
 *                                      layer-local position `At`. Clipped
 *                                      to the layer region. Slow path —
 *                                      uses Gdi.SetPixel per pixel.
 *
 * Memory:
 *   A 240×240 RGB565 image is ~115 KB. Decode-and-keep three of them in
 *   parallel and you're at ~345 KB on the 3 MiB TLSF heap — fine, but
 *   wallpaper code should free the previous image before decoding the
 *   next.
 *
 * Threats / hazards:
 *   - DecodeBMP allocates `width × height × 2` bytes via malloc; OOM is
 *     signalled by IMG_OUT_OF_MEMORY and Out->Pixels is left nullptr.
 *   - The decoder validates the BMP header end-to-end but tolerates a
 *     larger pixel buffer than file_size (trailing bytes ignored).
 *   - Source buffer must remain valid only during the DecodeBMP call —
 *     pixels are copied out.
 *   - BMP row alignment is 4 bytes; the decoder reads padding bytes
 *     correctly but a malformed stride will fail with IMG_DATA_TOO_SMALL.
 *   - Draw() is per-pixel via Gdi.SetPixel — copying a full 240×240
 *     wallpaper takes a noticeable beat (~30–80 ms depending on Gdi
 *     overhead). Use it for one-shot blits, not animated content.
 *     A direct-framebuffer fast path is a future optimisation.
 *   - Negative `Height` field (BMP top-down) is handled; positive
 *     (bottom-up, the common case) is the default. Other DIB header
 *     sizes (V4/V5) are accepted but extra fields are ignored.
 *
 * Design Patterns:
 *   Strategy   — DecodeBMP is one of a (future) family of decoders;
 *                callers branch on the file's magic to pick.
 *   Resource Bundle — TIMAGE pairs the metadata + buffer; ownership
 *                rules are explicit.
 *
 * SOLID:
 *   SRP — parse + convert to RGB565. Blitting, animation, scaling are
 *         elsewhere.
 *---------------------------------------------------------------------------*/
#ifndef _IMAGELOAD_H_
#define _IMAGELOAD_H_

#include "patterns.hpp"

typedef enum tag_IMGRESULT
{
    IMG_OK             = 0,
    IMG_BAD_MAGIC      = 1,    /* file does not start with 'BM'              */
    IMG_BAD_FORMAT     = 2,    /* unsupported BPP, compression, palette      */
    IMG_DATA_TOO_SMALL = 3,    /* buffer ends before declared pixel data     */
    IMG_OUT_OF_MEMORY  = 4     /* malloc returned nullptr                    */
} TIMGRESULT;

typedef struct tag_IMAGE
{
    uint16_t  Width;
    uint16_t  Height;
    TCFORMAT  Format;          /* always CF_RGB565 in this build             */
    uint8_t  *Pixels;          /* row-major; (Width * Height * 2) bytes      */
    uint32_t  PixelsSize;
} TIMAGE;

class ImageLoad : public Singleton<ImageLoad>
{
    friend class Singleton<ImageLoad>;
public:
    static TIMGRESULT DecodeBMP(const uint8_t *Data, uint32_t Size, TIMAGE *Out);
    static void       Free(TIMAGE *Img);
    static void       Draw(TVLINDEX Layer, TPOINT At, const TIMAGE *Img);

    /* Convert one 24-bit BGR triplet (BMP byte order) to a packed
     * RGB565 word. Exposed for tooling tests. */
    static uint16_t   PackRGB565(uint8_t B, uint8_t G, uint8_t R);

private:
    ImageLoad() = default;

    /* Read little-endian multi-byte fields from a raw byte buffer. */
    static uint16_t  ReadU16LE(const uint8_t *p);
    static uint32_t  ReadU32LE(const uint8_t *p);
    static int32_t   ReadI32LE(const uint8_t *p);
};

extern ImageLoad& Img;

#endif /* _IMAGELOAD_H_ */
