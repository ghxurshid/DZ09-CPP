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
 * Utf8 — UTF-8 string utilities.
 *
 * Purpose:
 *   Iterate UTF-8 byte sequences as logical Unicode code points. Needed
 *   for non-ASCII captions (Uzbek "ŏ", Cyrillic, emoji surrogates, …)
 *   in menu labels, settings strings, SMS contents. The GDI text path
 *   (`GDIFont::DrawText`) still maps 1 byte → 1 glyph today; this layer
 *   prepares the path for a future code-point→glyph map.
 *
 * Public API:
 *   DecodeChar(p, &cpOut)   → bytes consumed (1..4). Returns 0 on a
 *                              malformed lead byte; cpOut set to
 *                              REPLACEMENT (0xFFFD) on partial decode.
 *   NextChar(p)             → const char * to next character; nullptr
 *                              when *p == '\0'.
 *   ByteWidth(codepoint)    → 1..4 bytes needed to encode.
 *   Encode(codepoint, buf)  → bytes written (1..4); buf must be ≥ 4 B.
 *   CharCount(s)            → logical character count (ignores invalid).
 *   IsValid(s)              → false on any malformed sequence.
 *
 * Threats / hazards:
 *   - All routines assume NUL-terminated input. Callers reading from
 *     fixed-length buffers must bound the iteration themselves.
 *   - DecodeChar tolerates overlong encodings (decoded as the canonical
 *     code point) but flags invalid lead/continuation bytes. Reject in
 *     IsValid() if strict input checking matters.
 *   - The 4-byte form encodes code points up to U+10FFFF (Unicode max).
 *     Surrogate halves (U+D800..U+DFFF) decode but are technically
 *     invalid — UTF-8 should not carry them.
 *   - Glyph rendering for non-ASCII requires a font that contains those
 *     glyphs; the current `fontCourier20h` is ASCII-only. Until the font
 *     library grows, non-ASCII captions will display as "?" placeholders.
 *
 * Design Patterns:
 *   Pure utility namespace (kept as Singleton for project consistency).
 *
 * SOLID:
 *   SRP — encoding/decoding only; rendering and storage are elsewhere.
 *---------------------------------------------------------------------------*/
#ifndef _UTF8_H_
#define _UTF8_H_

#include "patterns.hpp"

#define UTF8_REPLACEMENT    0xFFFDu      /* U+FFFD REPLACEMENT CHARACTER     */
#define UTF8_MAX_BYTES      4

class Utf8 : public Singleton<Utf8>
{
    friend class Singleton<Utf8>;
public:
    /* Decode one code point starting at *p. Stores result in *CpOut.
     * Returns the number of bytes consumed, or 0 if the lead byte is
     * malformed (in which case *CpOut is set to UTF8_REPLACEMENT and
     * the caller should advance one byte). */
    static size_t      DecodeChar(const char *p, uint32_t *CpOut);

    /* Pointer to the next character (or nullptr at end-of-string). */
    static const char *NextChar  (const char *p);

    /* Byte width for a given code point (1..4). Returns 0 for code
     * points above U+10FFFF. */
    static size_t      ByteWidth (uint32_t Codepoint);

    /* Encode one code point. Buf must hold at least 4 bytes. Returns
     * bytes written or 0 if the code point is unrepresentable. */
    static size_t      Encode    (uint32_t Codepoint, char *Buf);

    /* Number of logical Unicode characters in a NUL-terminated string.
     * Malformed bytes count as one character each (consumed singly). */
    static size_t      CharCount (const char *s);

    /* True only if every byte forms a valid UTF-8 sequence. */
    static boolean     IsValid   (const char *s);

private:
    Utf8() = default;
};

extern Utf8& U8;

#endif /* _UTF8_H_ */
