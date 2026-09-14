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

#include <somi/crypto/hashes.h>
#include <stdint.h>
#include <cstring>
#include <numeric>

// Pearson hashing
/* A "mixing table" of 256 distinct values, in pseudo-random order. */

static const unsigned char pearsonLookupTable[256] = { 251,
    175,
    119,
    215,
    81,
    14,
    79,
    191,
    103,
    49,
    181,
    143,
    186,
    157,
    0,
    232,
    31,
    32,
    55,
    60,
    152,
    58,
    17,
    237,
    174,
    70,
    160,
    144,
    220,
    90,
    57,
    223,
    59,
    3,
    18,
    140,
    111,
    166,
    203,
    196,
    134,
    243,
    124,
    95,
    222,
    179,
    197,
    65,
    180,
    48,
    36,
    15,
    107,
    46,
    233,
    130,
    165,
    30,
    123,
    161,
    209,
    23,
    97,
    16,
    40,
    91,
    219,
    61,
    100,
    10,
    210,
    109,
    250,
    127,
    22,
    138,
    29,
    108,
    244,
    67,
    207,
    9,
    178,
    204,
    74,
    98,
    126,
    249,
    167,
    116,
    34,
    77,
    193,
    200,
    121,
    5,
    20,
    113,
    71,
    35,
    128,
    13,
    182,
    94,
    25,
    226,
    227,
    199,
    75,
    27,
    41,
    245,
    230,
    224,
    43,
    225,
    177,
    26,
    155,
    150,
    212,
    142,
    218,
    115,
    241,
    73,
    88,
    105,
    39,
    114,
    62,
    255,
    192,
    201,
    145,
    214,
    168,
    158,
    221,
    148,
    154,
    122,
    12,
    84,
    82,
    163,
    44,
    139,
    228,
    236,
    205,
    242,
    217,
    11,
    187,
    146,
    159,
    64,
    86,
    239,
    195,
    42,
    106,
    198,
    118,
    112,
    184,
    172,
    87,
    2,
    173,
    117,
    176,
    229,
    247,
    253,
    137,
    185,
    99,
    164,
    102,
    147,
    45,
    66,
    231,
    52,
    141,
    211,
    194,
    206,
    246,
    238,
    56,
    110,
    78,
    248,
    63,
    240,
    189,
    93,
    92,
    51,
    53,
    183,
    19,
    171,
    72,
    50,
    33,
    104,
    101,
    69,
    8,
    252,
    83,
    120,
    76,
    135,
    85,
    54,
    202,
    125,
    188,
    213,
    96,
    235,
    136,
    208,
    162,
    129,
    190,
    132,
    156,
    38,
    47,
    1,
    7,
    254,
    24,
    4,
    216,
    131,
    89,
    21,
    28,
    133,
    37,
    153,
    149,
    80,
    170,
    68,
    6,
    169,
    234,
    151 };

unsigned char balancingHash(std::string_view data)
{
    if (data.empty())
        return 0;

    unsigned char h = std::accumulate(data.cbegin(),
        data.cend(),
        static_cast<unsigned char>('\0'),
        [](unsigned char a, const char b)
        {
            return pearsonLookupTable[a ^ b];
        });

    return h;
}

unsigned char balancingHash(const char* data, size_t len)
{
    if (len == 0)
        len = strlen(data);

    if (len == 0 || data == NULL)
        return 0;

    return balancingHash(std::string_view(data, len));
}

#undef get16bits
#if (defined(__GNUC__) && defined(__i386__)) || defined(__WATCOMC__) || defined(_MSC_VER) || defined(__BORLANDC__) \
    || defined(__TURBOC__)
#define get16bits(d) (*(reinterpret_cast<const uint16_t*>(d)))
#endif

#if !defined(get16bits)
#define get16bits(d)                                                            \
    (((static_cast<uint32_t>(((reinterpret_cast<const uint8_t*>(d))[1]))) << 8) \
        + static_cast<uint32_t>(((reinterpret_cast<const uint8_t*>(d))[0])))
#endif

unsigned int SuperFastHash(const char* data, size_t len)
{
    if (len == 0)
        len = strlen(data);

    if (len == 0 || data == NULL)
        return 0;

    return SuperFastHash(std::string_view(data, len));
}

unsigned int SuperFastHash(std::string_view data)
{
    if (data.empty())
        return 0;

    uint32_t hash = static_cast<uint32_t>(data.size());
    size_t len = data.size() >> 2;
    const char* udata = data.data();

    /* Main loop */
    for (; len > 0; len--)
    {
        uint32_t tmp;
        hash += get16bits(udata);
        tmp = (get16bits(udata + 2) << 11) ^ hash;
        hash = (hash << 16) ^ tmp;
        udata += 2 * sizeof(uint16_t);
        hash += hash >> 11;
    }

    /* Handle end cases */
    int rem = data.size() & 3;
    switch (rem)
    {
        case 3:
            hash += get16bits(udata);
            hash ^= hash << 16;
            hash ^= static_cast<uint32_t>(udata[sizeof(uint16_t)]) << 18;
            hash += hash >> 11;
            break;
        case 2:
            hash += get16bits(udata);
            hash ^= hash << 11;
            hash += hash >> 17;
            break;
        case 1:
            hash += static_cast<uint32_t>(*udata);
            hash ^= hash << 10;
            hash += hash >> 1;
    }

    /* Force "avalanching" of final 127 bits */
    hash ^= hash << 3;
    hash += hash >> 5;
    hash ^= hash << 4;
    hash += hash >> 17;
    hash ^= hash << 25;
    hash += hash >> 6;

    return hash;
}
