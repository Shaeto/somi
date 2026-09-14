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

#ifndef NSSOMI_URLSTRING_H
#define NSSOMI_URLSTRING_H

#include <cstring>
#include <string>
#include <string_view>

namespace somi
{

namespace url
{

inline std::string Encode(std::string_view str)
{
    std::string s;
    if (!str.empty())
    {
        static const char* hex = "0123456789ABCDEF";

        s.reserve(str.length());

        for (char c : str)
        {
            if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
            {
                s += c;
            }
            else
            {
                s += '%';
                s += hex[(c >> 4) & 0xf];
                s += hex[c & 0xf];
            }
        }
    }
    return s;
}

inline std::string Decode(std::string_view str)
{
#define HEX2CHAR(a, b) \
    (((a >= 'A' ? ((a & 0xDF) - 'A' + 0x0a) : (a - '0')) << 4) | (b >= 'A' ? ((b & 0xDF) - 'A' + 0x0a) : (b - '0')))

    std::string s;
    if (!str.empty())
    {
        size_t n = str.length();
        s.reserve(n);
        for (size_t i = 0; i < n; i++)
        {
            char c = str[i];
            if (c == '%')
            {
                if ((n - i) >= 3)
                {
                    c = static_cast<char>(HEX2CHAR(str[i + 1], str[i + 2]));
                    i += 2;
                }
            }
            s += c;
        }
    }
    return s;
}

}  // namespace url
}  // namespace somi

#endif