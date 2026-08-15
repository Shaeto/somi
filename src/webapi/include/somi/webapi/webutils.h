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