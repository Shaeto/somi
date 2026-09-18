/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#include <somi/utils/encode.h>

#include <stdexcept>  //for std::runtime_error

typedef unsigned char BYTE, *LPBYTE;
typedef const unsigned char* LPCBYTE;
typedef unsigned long DWORD;
typedef const char* LPCSTR;

static DWORD BASE16_INPUT = 1;
static DWORD BASE16_OUTPUT = 2;
static LPCSTR BASE16_TABLE = "0123456789ABCDEF";

static DWORD BASE32_INPUT = 5;
static DWORD BASE32_OUTPUT = 8;
static LPCSTR BASE32_TABLE = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567=";

static DWORD BASE64_INPUT = 3;
static DWORD BASE64_OUTPUT = 4;
static LPCSTR BASE64_TABLE = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";

static DWORD BASE64U_INPUT = 3;
static DWORD BASE64U_OUTPUT = 4;
static LPCSTR BASE64U_TABLE = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static const char* c_pszErrorInvalidParameter = "Invalid parameter";

#ifndef __max
#define __max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#ifndef __min
#define __min(a, b) (((a) < (b)) ? (a) : (b))
#endif

////////////////////////////////////////
// Base16 Encoding

unsigned long Base16EncodeGetLength(unsigned long size)
{
    // output 2 bytes for every 1 input:
    //                1
    // 1 = ----1111 = 1111----
    // 2 = ----1111 = ----1111

    return (((size + BASE16_INPUT - 1) / BASE16_INPUT) * BASE16_OUTPUT);
}

unsigned long Base16Encode(void* dest, const void* src, unsigned long size)
{
    if (!dest || !src)
        throw std::runtime_error(c_pszErrorInvalidParameter);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    DWORD dwSrcSize = size;
    DWORD dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        // 1 input...
        BYTE ch = *pSrc++;
        dwSrcSize -= BASE16_INPUT;  // 1

        // 2 outputs...
        *pDest++ = static_cast<BYTE>(BASE16_TABLE[(ch & 0xf0) >> 4]);
        *pDest++ = static_cast<BYTE>(BASE16_TABLE[(ch & 0x0f)]);
        dwDestSize += BASE16_OUTPUT;  // 2
    }

    return dwDestSize;
}


std::string Base16Encode(const void* src, unsigned long size)
{
    unsigned long rlen = Base16EncodeGetLength(size);
    std::string s(rlen, '\0');
    rlen = Base16Encode(s.data(), src, size);
    s.resize(rlen);
    return s;
}

std::string Base16Encode(std::string_view src)
{
    return Base16Encode(src.data(), src.size());
}

std::string Base16Encode(const std::vector<unsigned char>& src)
{
    return Base16Encode(src.data(), src.size());
}

////////////////////////////////////////
// Base32 Encoding

unsigned long Base32EncodeGetLength(unsigned long size)
{
    // output 8 bytes for every 5 input:
    //                1        2        3        4        5
    // 1 = ---11111 = 11111---
    // 2 = ---111XX = -----111 XX------
    // 3 = ---11111 =          --11111-
    // 4 = ---1XXXX =          -------1 XXXX----
    // 5 = ---1111X =                   ----1111 X-------
    // 6 = ---11111 =                            -11111--
    // 7 = ---11XXX =                            ------11 XXX-----
    // 8 = ---11111 =                                     ---11111

    return (((size + BASE32_INPUT - 1) / BASE32_INPUT) * BASE32_OUTPUT);
}

unsigned long Base32Encode(void* dest, const void* src, unsigned long size)
{
    if (!dest || !src)
        throw std::runtime_error(c_pszErrorInvalidParameter);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    DWORD dwSrcSize = size;
    DWORD dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        unsigned long dwBlockSize = __min(dwSrcSize, BASE32_INPUT);

        // Encode inputs...
        BYTE n1, n2 = 0, n3 = 0, n4 = 0, n5 = 0, n6 = 0, n7 = 0, n8 = 0;
        switch (dwBlockSize)
        {
            case 5:
                n8 = (pSrc[4] & 0x1f);
                n7 = ((pSrc[4] & 0xe0) >> 5);
                [[fallthrough]];
            case 4:
                n7 |= ((pSrc[3] & 0x03) << 3);
                n6 = ((pSrc[3] & 0x7c) >> 2);
                n5 = ((pSrc[3] & 0x80) >> 7);
                [[fallthrough]];
            case 3:
                n5 |= ((pSrc[2] & 0x0f) << 1);
                n4 = ((pSrc[2] & 0xf0) >> 4);
                [[fallthrough]];
            case 2:
                n4 |= ((pSrc[1] & 0x01) << 4);
                n3 = ((pSrc[1] & 0x3e) >> 1);
                n2 = ((pSrc[1] & 0xc0) >> 6);
                [[fallthrough]];
            case 1:
                n2 |= ((pSrc[0] & 0x07) << 2);
                n1 = ((pSrc[0] & 0xf8) >> 3);
                break;

            default:
                // not possible
                n1 = 0;
                break;
        }
        pSrc += dwBlockSize;
        dwSrcSize -= dwBlockSize;

        // Padding...
        switch (dwBlockSize)
        {
            case 1:
                n3 = n4 = 32;
                [[fallthrough]];
            case 2:
                n5 = 32;
                [[fallthrough]];
            case 3:
                n6 = n7 = 32;
                [[fallthrough]];
            case 4:
                n8 = 32;
                [[fallthrough]];
            case 5:
                break;

            default:
                break;
        }

        // 8 outputs...
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n1]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n2]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n3]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n4]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n5]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n6]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n7]);
        *pDest++ = static_cast<BYTE>(BASE32_TABLE[n8]);
        dwDestSize += BASE32_OUTPUT;  // 8
    }

    return dwDestSize;
}

std::string Base32Encode(const void* src, unsigned long size)
{
    unsigned long rlen = Base32EncodeGetLength(size);
    std::string s(rlen, '\0');
    rlen = Base32Encode(s.data(), src, size);
    s.resize(rlen);
    return s;
}

std::string Base32Encode(std::string_view src)
{
    return Base32Encode(src.data(), src.size());
}

std::string Base32Encode(const std::vector<unsigned char>& src)
{
    return Base32Encode(src.data(), src.size());
}

////////////////////////////////////////
// Base64 Encoding

unsigned long Base64EncodeGetLength(unsigned long size)
{
    // output 4 bytes for every 3 input:
    //                1        2        3
    // 1 = --111111 = 111111--
    // 2 = --11XXXX = ------11 XXXX----
    // 3 = --1111XX =          ----1111 XX------
    // 4 = --111111 =                   --111111

    return (((size + BASE64_INPUT - 1) / BASE64_INPUT) * BASE64_OUTPUT);
}

unsigned long Base64Encode(void* dest, const void* src, unsigned long size)
{
    if (!dest || !src)
        throw std::runtime_error(c_pszErrorInvalidParameter);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    DWORD dwSrcSize = size;
    DWORD dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        unsigned long dwBlockSize = __min(dwSrcSize, BASE64_INPUT);

        // Encode inputs...
        BYTE n1, n2 = 0, n3 = 0, n4 = 0;
        switch (dwBlockSize)
        {
            case 3:
                n4 = (pSrc[2] & 0x3f);
                n3 = ((pSrc[2] & 0xc0) >> 6);
                [[fallthrough]];
            case 2:
                n3 |= ((pSrc[1] & 0x0f) << 2);
                n2 = ((pSrc[1] & 0xf0) >> 4);
                [[fallthrough]];
            case 1:
                n2 |= ((pSrc[0] & 0x03) << 4);
                n1 = ((pSrc[0] & 0xfc) >> 2);
                break;

            default:
                // not possible
                n1 = 0;
                break;
        }
        pSrc += dwBlockSize;
        dwSrcSize -= dwBlockSize;

        // Padding...
        switch (dwBlockSize)
        {
            case 1:
                n3 = 64;
                [[fallthrough]];
            case 2:
                n4 = 64;
                [[fallthrough]];
            case 3:
                break;

            default:
                break;
        }

        // 4 outputs...
        *pDest++ = static_cast<BYTE>(BASE64_TABLE[n1]);
        *pDest++ = static_cast<BYTE>(BASE64_TABLE[n2]);
        *pDest++ = static_cast<BYTE>(BASE64_TABLE[n3]);
        *pDest++ = static_cast<BYTE>(BASE64_TABLE[n4]);
        dwDestSize += BASE64_OUTPUT;  // 4
    }

    return dwDestSize;
}

std::string Base64Encode(const void* src, unsigned long size)
{
    unsigned long rlen = Base64EncodeGetLength(size);
    std::string s(rlen, '\0');
    rlen = Base64Encode(s.data(), src, size);
    s.resize(rlen);
    return s;
}

std::string Base64Encode(std::string_view src)
{
    return Base64Encode(src.data(), src.size());
}

std::string Base64Encode(const std::vector<unsigned char>& src)
{
    return Base64Encode(src.data(), src.size());
}

////////////////////////////////////////
// URL Safe Base64 Encoding

unsigned long Base64UEncodeGetLength(unsigned long size)
{
    return ((size * 4) + 2) / 3;
}

unsigned long Base64UEncode(void* dest, const void* src, unsigned long size)
{
    if (!dest || !src)
        throw std::runtime_error(c_pszErrorInvalidParameter);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    DWORD dwSrcSize = size;
    DWORD dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        unsigned long dwBlockSize = __min(dwSrcSize, BASE64U_INPUT);

        // Encode inputs...
        BYTE n1, n2 = 0, n3 = 0, n4 = 0;
        switch (dwBlockSize)
        {
            case 3:
                n4 = (pSrc[2] & 0x3f);
                n3 = ((pSrc[2] & 0xc0) >> 6);
                [[fallthrough]];
            case 2:
                n3 |= ((pSrc[1] & 0x0f) << 2);
                n2 = ((pSrc[1] & 0xf0) >> 4);
                [[fallthrough]];
            case 1:
                n2 |= ((pSrc[0] & 0x03) << 4);
                n1 = ((pSrc[0] & 0xfc) >> 2);
                break;

            default:
                // not possible
                n1 = 0;
                break;
        }
        pSrc += dwBlockSize;
        dwSrcSize -= dwBlockSize;

        // Output...
        switch (dwBlockSize)
        {
            case 1:
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n1]);
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n2]);
                dwDestSize += 2;
                break;
            case 2:
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n1]);
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n2]);
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n3]);
                dwDestSize += 3;
                break;
            case 3:
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n1]);
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n2]);
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n3]);
                *pDest++ = static_cast<BYTE>(BASE64U_TABLE[n4]);
                dwDestSize += BASE64U_OUTPUT;  // 4
                break;

            default:
                break;
        }
    }

    return dwDestSize;
}

std::string Base64UEncode(const void* src, unsigned long size)
{
    unsigned long rlen = Base64UEncodeGetLength(size);
    std::string s(rlen, '\0');
    rlen = Base64UEncode(s.data(), src, size);
    s.resize(rlen);
    return s;
}

std::string Base64UEncode(std::string_view src)
{
    return Base64UEncode(src.data(), src.size());
}

std::string Base64UEncode(const std::vector<unsigned char>& src)
{
    return Base64UEncode(src.data(), src.size());
}
