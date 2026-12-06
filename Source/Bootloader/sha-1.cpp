// This is an independent project of an individual developer. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2019 AJScorp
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
 * SHA-1 hash implementation — C++ translation.
 *
 * Note: the HC0–HC4 #defines carry a trailing '=' and ';' (unusual syntax)
 * and are never expanded; they remain as-is.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "sha-1.h"

#define Rol(word, bits) (((word) << bits) | ((word) >> (32 - (bits))))
#define K1  0x5A827999u
#define K2  0x6ED9EBA1u
#define K3  0x8F1BBCDCu
#define K4  0xCA62C1D6u

#define HC0 = 0x67452301;
#define HC1 = 0xEFCDAB89;
#define HC2 = 0x98BADCFE;
#define HC3 = 0x10325476;
#define HC4 = 0xC3D2E1F0;

TSHA1   Hash;

void SHA1_Initialize(void)
{
    Hash.H0 = 0x67452301u;
    Hash.H1 = 0xEFCDAB89u;
    Hash.H2 = 0x98BADCFEu;
    Hash.H3 = 0x10325476u;
    Hash.H4 = 0xC3D2E1F0u;
}

void SHA1_ProcessBlock(uint8_t Data[SHA1BLOCKSIZE])
{
    uint32_t i, W[16], A, B, C, D, E, tempVar;

    for(i = 0; i < SHA1BLOCKSIZE; i += 4u)
        W[i >> 2u] = (static_cast<uint32_t>(Data[i])     << 24u) |
                     (static_cast<uint32_t>(Data[i + 1u]) << 16u) |
                     (static_cast<uint32_t>(Data[i + 2u]) <<  8u) |
                      static_cast<uint32_t>(Data[i + 3u]);

    A = Hash.H0;
    B = Hash.H1;
    C = Hash.H2;
    D = Hash.H3;
    E = Hash.H4;

    for(i = 0; i < 20u; i++)
    {
        if (i < 16u) tempVar = Rol(A, 5) + (D ^ (B & (C ^ D))) + E + K1 + W[i];
        else
        {
            W[i & 0x0Fu] = Rol(W[(i - 3u) & 0x0Fu] ^ W[(i - 8u) & 0x0Fu] ^
                               W[(i - 14u) & 0x0Fu] ^ W[i & 0x0Fu], 1);
            tempVar = Rol(A, 5) + (D ^ (B & (C ^ D))) + E + K1 + W[i & 0x0Fu];
        }
        E = D;
        D = C;
        C = Rol(B, 30);
        B = A;
        A = tempVar;
    }

    for(i = 20u; i < 40u; i++)
    {
        W[i & 0x0Fu] = Rol(W[(i - 3u) & 0x0Fu] ^ W[(i - 8u) & 0x0Fu] ^
                           W[(i - 14u) & 0x0Fu] ^ W[i & 0x0Fu], 1);
        tempVar = Rol(A, 5) + (B ^ C ^ D) + E + K2 + W[i & 0x0Fu];

        E = D;
        D = C;
        C = Rol(B, 30);
        B = A;
        A = tempVar;
    }

    for(i = 40u; i < 60u; i++)
    {
        W[i & 0x0Fu] = Rol(W[(i - 3u) & 0x0Fu] ^ W[(i - 8u) & 0x0Fu] ^
                           W[(i - 14u) & 0x0Fu] ^ W[i & 0x0Fu], 1);
        tempVar = Rol(A, 5) + ((B & C) | (D & (B | C))) + E + K3 + W[i & 0x0Fu];

        E = D;
        D = C;
        C = Rol(B, 30);
        B = A;
        A = tempVar;
    }

    for(i = 60u; i < 80u; i++)
    {
        W[i & 0x0Fu] = Rol(W[(i - 3u) & 0x0Fu] ^ W[(i - 8u) & 0x0Fu] ^
                           W[(i - 14u) & 0x0Fu] ^ W[i & 0x0Fu], 1);
        tempVar = Rol(A, 5) + (B ^ C ^ D) + E + K4 + W[i & 0x0Fu];

        E = D;
        D = C;
        C = Rol(B, 30);
        B = A;
        A = tempVar;
    }

    Hash.H0 += A;
    Hash.H1 += B;
    Hash.H2 += C;
    Hash.H3 += D;
    Hash.H4 += E;
}

pSHA1 SHA1_ProcessData(uint8_t *Data, uint32_t Length)
{
    if ((Data != nullptr) && Length)
    {
        uint32_t SourceLength = Length;

        SHA1_Initialize();
        while(Length)
        {
            uint8_t dbytes = (Length >= SHA1BLOCKSIZE) ? SHA1BLOCKSIZE : static_cast<uint8_t>(Length);
            (void)dbytes;

            if (Length > SHA1BLOCKSIZE) SHA1_ProcessBlock(Data);
            else
            {
                uint8_t  i, tmpArray[SHA1BLOCKSIZE];
                uint64_t MessageBitSize;

                if (Length == SHA1BLOCKSIZE)
                {
                    SHA1_ProcessBlock(Data);
                    Length -= SHA1BLOCKSIZE;
                    Data += SHA1BLOCKSIZE;
                }

                memcpy(tmpArray, Data, Length);
                tmpArray[Length] = 0x80u;
                memset(&tmpArray[Length + 1u], 0x00, sizeof(tmpArray) - Length - 1u);
                if (Length > 55u)
                {
                    SHA1_ProcessBlock(tmpArray);
                    memset(tmpArray, 0x00, sizeof(tmpArray));
                }

                MessageBitSize = static_cast<uint64_t>(SourceLength) * 8u;
                for(i = 63u; (i >= 56u) && MessageBitSize; i--)
                {
                    tmpArray[i] = static_cast<uint8_t>(MessageBitSize & 0xFFu);
                    MessageBitSize >>= 8u;
                }
                SHA1_ProcessBlock(tmpArray);
                break;
            }
            Length -= SHA1BLOCKSIZE;
            Data += SHA1BLOCKSIZE;
        }
        return &Hash;
    }
    return nullptr;
}
