/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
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