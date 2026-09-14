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

#include <somi/utils/decode.h>

#include <stdexcept>  //for std::runtime_error

typedef unsigned char BYTE, *LPBYTE;
typedef const unsigned char* LPCBYTE;
typedef unsigned long DWORD;
typedef const char* LPCSTR;

////////////////////////////////////////
// Constants

static DWORD BASE16_INPUT = 2;
static DWORD BASE16_OUTPUT = 1;

static BYTE BASE16_TABLE[0x80] = {
    /*00-07*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*08-0f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*10-17*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*18-1f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*20-27*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*28-2f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*30-37*/ 0x00,
    0x01,
    0x02,
    0x03,
    0x04,
    0x05,
    0x06,
    0x07,  // 8 = '0'-'7'
    /*38-3f*/ 0x08,
    0x09,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,  // 2 = '8'-'9'
    /*40-47*/ 0xFF,
    0x0a,
    0x0b,
    0x0c,
    0x0d,
    0x0e,
    0x0f,
    0xFF,  // 6 = 'A'-'F'
    /*48-4f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*50-57*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*58-5f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*60-67*/ 0xFF,
    0x0a,
    0x0b,
    0x0c,
    0x0d,
    0x0e,
    0x0f,
    0xFF,  // 6 = 'a'-'f' (same as 'A'-'F')
    /*68-6f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*70-77*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*78-7f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF
};

static DWORD BASE32_INPUT = 8;
static DWORD BASE32_OUTPUT = 5;
static BYTE BASE32_TABLE[0x80] = {
    /*00-07*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*08-0f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*10-17*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*18-1f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*20-27*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*28-2f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*30-37*/ 0xFF,
    0xFF,
    0x1a,
    0x1b,
    0x1c,
    0x1d,
    0x1e,
    0x1f,  // 6 = '2'-'7'
    /*38-3f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0x20,
    0xFF,
    0xFF,  // 1 = '='
    /*40-47*/ 0xFF,
    0x00,
    0x01,
    0x02,
    0x03,
    0x04,
    0x05,
    0x06,  // 7 = 'A'-'G'
    /*48-4f*/ 0x07,
    0x08,
    0x09,
    0x0a,
    0x0b,
    0x0c,
    0x0d,
    0x0e,  // 8 = 'H'-'O'
    /*50-57*/ 0x0f,
    0x10,
    0x11,
    0x12,
    0x13,
    0x14,
    0x15,
    0x16,  // 8 = 'P'-'W'
    /*58-5f*/ 0x17,
    0x18,
    0x19,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,  // 3 = 'X'-'Z'
    /*60-67*/ 0xFF,
    0x00,
    0x01,
    0x02,
    0x03,
    0x04,
    0x05,
    0x06,  // 7 = 'a'-'g' (same as 'A'-'G')
    /*68-6f*/ 0x07,
    0x08,
    0x09,
    0x0a,
    0x0b,
    0x0c,
    0x0d,
    0x0e,  // 8 = 'h'-'o' (same as 'H'-'O')
    /*70-77*/ 0x0f,
    0x10,
    0x11,
    0x12,
    0x13,
    0x14,
    0x15,
    0x16,  // 8 = 'p'-'w' (same as 'P'-'W')
    /*78-7f*/ 0x17,
    0x18,
    0x19,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF  // 3 = 'x'-'z' (same as 'X'-'Z')
};

static DWORD BASE64_INPUT = 4;
static DWORD BASE64_OUTPUT = 3;
static BYTE BASE64_TABLE[0x80] = {
    /*00-07*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*08-0f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*10-17*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*18-1f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*20-27*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*28-2f*/ 0xFF,
    0xFF,
    0xFF,
    0x3e,
    0xFF,
    0xFF,
    0xFF,
    0x3f,  // 2 = '+' and '/'
    /*30-37*/ 0x34,
    0x35,
    0x36,
    0x37,
    0x38,
    0x39,
    0x3a,
    0x3b,  // 8 = '0'-'7'
    /*38-3f*/ 0x3c,
    0x3d,
    0xFF,
    0xFF,
    0xFF,
    0x40,
    0xFF,
    0xFF,  // 2 = '8'-'9' and '='
    /*40-47*/ 0xFF,
    0x00,
    0x01,
    0x02,
    0x03,
    0x04,
    0x05,
    0x06,  // 7 = 'A'-'G'
    /*48-4f*/ 0x07,
    0x08,
    0x09,
    0x0a,
    0x0b,
    0x0c,
    0x0d,
    0x0e,  // 8 = 'H'-'O'
    /*50-57*/ 0x0f,
    0x10,
    0x11,
    0x12,
    0x13,
    0x14,
    0x15,
    0x16,  // 8 = 'P'-'W'
    /*58-5f*/ 0x17,
    0x18,
    0x19,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,  // 3 = 'X'-'Z'
    /*60-67*/ 0xFF,
    0x1a,
    0x1b,
    0x1c,
    0x1d,
    0x1e,
    0x1f,
    0x20,  // 7 = 'a'-'g'
    /*68-6f*/ 0x21,
    0x22,
    0x23,
    0x24,
    0x25,
    0x26,
    0x27,
    0x28,  // 8 = 'h'-'o'
    /*70-77*/ 0x29,
    0x2a,
    0x2b,
    0x2c,
    0x2d,
    0x2e,
    0x2f,
    0x30,  // 8 = 'p'-'w'
    /*78-7f*/ 0x31,
    0x32,
    0x33,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF  // 3 = 'x'-'z'
};

// url safe base64
static BYTE BASE64U_TABLE[0x80] = {
    /*00-07*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*08-0f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*10-17*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*18-1f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*20-27*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    /*28-2f*/ 0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0x3E,
    0xFF,
    0xFF,  // 1 = '-'
    /*30-37*/ 0x34,
    0x35,
    0x36,
    0x37,
    0x38,
    0x39,
    0x3a,
    0x3b,  // 8 = '0'-'7'
    /*38-3f*/ 0x3c,
    0x3d,
    0xFF,
    0xFF,
    0xFF,
    0x40,
    0xFF,
    0xFF,  // 2 = '8'-'9' and '='
    /*40-47*/ 0xFF,
    0x00,
    0x01,
    0x02,
    0x03,
    0x04,
    0x05,
    0x06,  // 7 = 'A'-'G'
    /*48-4f*/ 0x07,
    0x08,
    0x09,
    0x0a,
    0x0b,
    0x0c,
    0x0d,
    0x0e,  // 8 = 'H'-'O'
    /*50-57*/ 0x0f,
    0x10,
    0x11,
    0x12,
    0x13,
    0x14,
    0x15,
    0x16,  // 8 = 'P'-'W'
    /*58-5f*/ 0x17,
    0x18,
    0x19,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0x3F,  // 4 = 'X'-'Z' and '_'
    /*60-67*/ 0xFF,
    0x1a,
    0x1b,
    0x1c,
    0x1d,
    0x1e,
    0x1f,
    0x20,  // 7 = 'a'-'g'
    /*68-6f*/ 0x21,
    0x22,
    0x23,
    0x24,
    0x25,
    0x26,
    0x27,
    0x28,  // 8 = 'h'-'o'
    /*70-77*/ 0x29,
    0x2a,
    0x2b,
    0x2c,
    0x2d,
    0x2e,
    0x2f,
    0x30,  // 8 = 'p'-'w'
    /*78-7f*/ 0x31,
    0x32,
    0x33,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF  // 3 = 'x'-'z'
};

static const char* c_pszErrorInvalidParameter = "Invalid parameter";
static const char* c_pszErrorNotMultipleOf2 = "Invalid source, size is not a multiple of 2";
static const char* c_pszErrorNotMultipleOf4 = "Invalid source, size is not a multiple of 4";
static const char* c_pszErrorNotMultipleOf8 = "Invalid source, size is not a multiple of 8";
static const char* c_pszErrorInvalidData = "Invalid source, data is not a base XX stream";

////////////////////////////////////////
// Base16 Decoding

size_t Base16DecodeGetLength(size_t size)
{
    // output 1 byte for every 2 input:
    //                1
    // 1 = ----1111 = 1111----
    // 2 = ----1111 = ----1111

    if (size % BASE16_INPUT != 0)
        throw std::runtime_error(c_pszErrorNotMultipleOf2);

    return (((size + BASE16_INPUT - 1) / BASE16_INPUT) * BASE16_OUTPUT);
}

size_t Base16Decode(void* dest, const void* src, size_t size)
{
    if ((dest == NULL) || (src == NULL))
        throw std::runtime_error(c_pszErrorInvalidParameter);

    if (size % BASE16_INPUT != 0)
        throw std::runtime_error(c_pszErrorNotMultipleOf2);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    size_t dwSrcSize = size;
    size_t dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        // 2 inputs...
        BYTE in1 = *pSrc++;
        BYTE in2 = *pSrc++;
        dwSrcSize -= BASE16_INPUT;  // 2

        // Validate ascii...
        if (in1 > 0x7f || in2 > 0x7f)
            throw std::runtime_error(c_pszErrorInvalidData);

        // Convert ascii to base16...
        in1 = BASE16_TABLE[in1];
        in2 = BASE16_TABLE[in2];

        // Validate base16...
        if (in1 > 15 || in2 > 15)
            throw std::runtime_error(c_pszErrorInvalidData);

        // 1 output...
        *pDest++ = static_cast<BYTE>((in1 << 4) | in2);
        dwDestSize += BASE16_OUTPUT;  // 1
    }

    return dwDestSize;
}

std::string Base16Decode(std::string_view src)
{
    std::string r(Base16DecodeGetLength(src.size()), '\0');
    r.resize(Base16Decode(r.data(), src.data(), src.size()));
    return r;
}

////////////////////////////////////////
// Base32 Decoding

size_t Base32DecodeGetLength(size_t size)
{
    // output 5 bytes for every 8 input:
    //                1        2        3        4        5
    // 1 = ---11111 = 11111---
    // 2 = ---111XX = -----111 XX------
    // 3 = ---11111 =          --11111-
    // 4 = ---1XXXX =          -------1 XXXX----
    // 5 = ---1111X =                   ----1111 X-------
    // 6 = ---11111 =                            -11111--
    // 7 = ---11XXX =                            ------11 XXX-----
    // 8 = ---11111 =                                     ---11111

    if (size % BASE32_INPUT != 0)
        throw std::runtime_error(c_pszErrorNotMultipleOf8);

    return (((size + BASE32_INPUT - 1) / BASE32_INPUT) * BASE32_OUTPUT);
}

size_t Base32Decode(void* dest, const void* src, size_t size)
{
    if ((dest == NULL) || (src == NULL))
        throw std::runtime_error(c_pszErrorInvalidParameter);

    if (size % BASE32_INPUT != 0)
        throw std::runtime_error(c_pszErrorNotMultipleOf8);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    size_t dwSrcSize = size;
    size_t dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        // 8 inputs...
        BYTE in1 = *pSrc++;
        BYTE in2 = *pSrc++;
        BYTE in3 = *pSrc++;
        BYTE in4 = *pSrc++;
        BYTE in5 = *pSrc++;
        BYTE in6 = *pSrc++;
        BYTE in7 = *pSrc++;
        BYTE in8 = *pSrc++;
        dwSrcSize -= BASE32_INPUT;  // 8

        if (in1 > 0x7f || in2 > 0x7f || in3 > 0x7f || in4 > 0x7f || in5 > 0x7f || in6 > 0x7f || in7 > 0x7f || in8 > 0x7f)
            throw std::runtime_error(c_pszErrorInvalidData);

        // Convert ascii to base16...
        in1 = BASE32_TABLE[in1];
        in2 = BASE32_TABLE[in2];
        in3 = BASE32_TABLE[in3];
        in4 = BASE32_TABLE[in4];
        in5 = BASE32_TABLE[in5];
        in6 = BASE32_TABLE[in6];
        in7 = BASE32_TABLE[in7];
        in8 = BASE32_TABLE[in8];

        // Validate base32...
        if (in1 == 0xff || in2 == 0xff || in3 == 0xff || in4 == 0xff || in5 == 0xff || in6 == 0xff || in7 == 0xff || in8 == 0xff
            || in1 > 31 || in2 > 31 || in3 > 32 || in4 > 32 || in5 > 32 || in6 > 32 || in7 > 32 || in8 > 32)
            throw std::runtime_error(c_pszErrorInvalidData);

        // 5 outputs...
        *pDest++ = static_cast<BYTE>(((in1 & 0x1f) << 3) | ((in2 & 0x1c) >> 2));
        *pDest++ = static_cast<BYTE>(((in2 & 0x03) << 6) | ((in3 & 0x1f) << 1) | ((in4 & 0x10) >> 4));
        *pDest++ = static_cast<BYTE>(((in4 & 0x0f) << 4) | ((in5 & 0x1e) >> 1));
        *pDest++ = static_cast<BYTE>(((in5 & 0x01) << 7) | ((in6 & 0x1f) << 2) | ((in7 & 0x18) >> 3));
        *pDest++ = static_cast<BYTE>(((in7 & 0x07) << 5) | (in8 & 0x1f));
        dwDestSize += BASE32_OUTPUT;  // 5

        // 6 4 3 1

        // Padding...
        if (in8 == 32)
        {
            --dwDestSize;
            if (!((in7 == 32 && in6 == 32) || (in7 != 32)))
                throw std::runtime_error(c_pszErrorInvalidData);
            if (in6 == 32)
            {
                --dwDestSize;
                if (in5 == 32)
                {
                    --dwDestSize;
                    if (!((in4 == 32 && in3 == 32) || (in4 != 32)))
                        throw std::runtime_error(c_pszErrorInvalidData);
                    if (in3 == 32)
                    {
                        --dwDestSize;
                    }
                }
            }
        }
    }

    return dwDestSize;
}

std::string Base32Decode(std::string_view src)
{
    std::string r(Base32DecodeGetLength(src.size()), '\0');
    r.resize(Base32Decode(r.data(), src.data(), src.size()));
    return r;
}

////////////////////////////////////////
// Base64 Decoding

size_t Base64DecodeGetLength(size_t size)
{
    // output 3 bytes for every 4 input:
    //                1        2        3
    // 1 = --111111 = 111111--
    // 2 = --11XXXX = ------11 XXXX----
    // 3 = --1111XX =          ----1111 XX------
    // 4 = --111111 =                   --111111

    if (size % BASE64_INPUT != 0)
        throw std::runtime_error(c_pszErrorNotMultipleOf4);

    return (((size + BASE64_INPUT - 1) / BASE64_INPUT) * BASE64_OUTPUT);
}

size_t Base64UDecodeGetLength(size_t size)
{
    // output 3 bytes for every 4 input:
    //                1        2        3
    // 1 = --111111 = 111111--
    // 2 = --11XXXX = ------11 XXXX----
    // 3 = --1111XX =          ----1111 XX------
    // 4 = --111111 =                   --111111


    // base64 url safe may not add = padding character
    size = ((size + BASE64_INPUT - 1) / BASE64_INPUT) * BASE64_INPUT;

    return (((size + BASE64_INPUT - 1) / BASE64_INPUT) * BASE64_OUTPUT);
}

size_t Base64Decode(void* dest, const void* src, size_t size)
{
    if ((dest == NULL) || (src == NULL))
        throw std::runtime_error(c_pszErrorInvalidParameter);

    if (size % BASE64_INPUT != 0)
        throw std::runtime_error(c_pszErrorNotMultipleOf4);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    size_t dwSrcSize = size;
    size_t dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        // 4 inputs...
        BYTE in1 = *pSrc++;
        BYTE in2 = *pSrc++;
        BYTE in3 = *pSrc++;
        BYTE in4 = *pSrc++;
        dwSrcSize -= BASE64_INPUT;  // 4

        // Validate ascii...
        if (in1 > 0x7f || in2 > 0x7f || in3 > 0x7f || in4 > 0x7f)
            throw std::runtime_error(c_pszErrorInvalidData);

        // Convert ascii to base16...
        in1 = BASE64_TABLE[in1];
        in2 = BASE64_TABLE[in2];
        in3 = BASE64_TABLE[in3];
        in4 = BASE64_TABLE[in4];

        // Validate base64...
        if (in1 == 0xff || in2 == 0xff || in3 == 0xff || in4 == 0xff || in1 > 63 || in2 > 63 || in3 > 64 || in4 > 64)
            throw std::runtime_error(c_pszErrorInvalidData);

        // 3 outputs...
        *pDest++ = static_cast<BYTE>(((in1 & 0x3f) << 2) | ((in2 & 0x30) >> 4));
        *pDest++ = static_cast<BYTE>(((in2 & 0x0f) << 4) | ((in3 & 0x3c) >> 2));
        *pDest++ = static_cast<BYTE>(((in3 & 0x03) << 6) | (in4 & 0x3f));
        dwDestSize += BASE64_OUTPUT;  // 3

        // Padding...
        if (in4 == 64)
        {
            --dwDestSize;
            if (in3 == 64)
            {
                --dwDestSize;
            }
        }
    }

    return dwDestSize;
}

std::string Base64Decode(std::string_view src)
{
    std::string r(Base64DecodeGetLength(src.size()), '\0');
    r.resize(Base64Decode(r.data(), src.data(), src.size()));
    return r;
}

size_t Base64UDecode(void* dest, const void* src, size_t size)
{
    if ((dest == NULL) || (src == NULL))
        throw std::runtime_error(c_pszErrorInvalidParameter);

    ///

    LPCBYTE pSrc = reinterpret_cast<LPCBYTE>(src);
    LPBYTE pDest = reinterpret_cast<LPBYTE>(dest);
    size_t dwSrcSize = size;
    size_t dwDestSize = 0;

    while (dwSrcSize >= 1)
    {
        // 4 inputs...
        BYTE in1 = *pSrc++, in2, in3, in4;
        dwSrcSize--;
        if (dwSrcSize)
        {
            in2 = *pSrc++;
            dwSrcSize--;
        }
        else
            in2 = '=';
        if (dwSrcSize)
        {
            in3 = *pSrc++;
            dwSrcSize--;
        }
        else
            in3 = '=';
        if (dwSrcSize)
        {
            in4 = *pSrc++;
            dwSrcSize--;
        }
        else
            in4 = '=';

        // Validate ascii...
        if (in1 > 0x7f || in2 > 0x7f || in3 > 0x7f || in4 > 0x7f)
            throw std::runtime_error(c_pszErrorInvalidData);

        // Convert ascii to base16...
        in1 = BASE64U_TABLE[in1];
        in2 = BASE64U_TABLE[in2];
        in3 = BASE64U_TABLE[in3];
        in4 = BASE64U_TABLE[in4];

        // Validate base64...
        if (in1 == 0xff || in2 == 0xff || in3 == 0xff || in4 == 0xff || in1 > 63 || in2 > 63 || in3 > 64 || in4 > 64)
            throw std::runtime_error(c_pszErrorInvalidData);

        // 3 outputs...
        *pDest++ = static_cast<BYTE>(((in1 & 0x3f) << 2) | ((in2 & 0x30) >> 4));
        *pDest++ = static_cast<BYTE>(((in2 & 0x0f) << 4) | ((in3 & 0x3c) >> 2));
        *pDest++ = static_cast<BYTE>(((in3 & 0x03) << 6) | (in4 & 0x3f));
        dwDestSize += BASE64_OUTPUT;  // 3

        // Padding...
        if (in4 == 64)
        {
            --dwDestSize;
            if (in3 == 64)
            {
                --dwDestSize;
            }
        }
    }

    return dwDestSize;
}

std::string Base64UDecode(std::string_view src)
{
    std::string r(Base64UDecodeGetLength(src.size()), '\0');
    r.resize(Base64UDecode(r.data(), src.data(), src.size()));
    return r;
}
