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

#ifndef NSSOMI_WEB_UTILS_H
#define NSSOMI_WEB_UTILS_H

#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>

namespace somi
{

namespace web
{

// trim from start (in place)
inline std::string& ltrim(std::string &s)
{
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch)
    {
        return !std::isspace(ch);
    }));
    return s;
}

// trim from end (in place)
inline std::string& rtrim(std::string &s)
{
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch)
    {
        return !std::isspace(ch);
    }).base(), s.end());
    return s;
}

// trim from both ends (in place)
inline std::string& trim(std::string &s)
{
    ltrim(s);
    rtrim(s);
    return s;
}

inline std::string& lcase(std::string &s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
    {
        return std::tolower(c);
    });

    return s;
}

std::unordered_map<std::string, std::string> parse_header_value(std::string s);

std::unordered_map<std::string, std::vector<std::string>> parse_query_string(std::string s);

std::string url_encode(std::string s);

std::string url_decode(std::string s);

}
}
#endif