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

#include <somi/webapi/webutils.h>
#include <stddef.h>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace somi
{

namespace web
{

std::unordered_map<std::string, std::string> parse_header_value(std::string s)
{
    std::unordered_map<std::string, std::string> r;

    size_t pos = 0;
    while (pos != std::string::npos)
    {
        // find ;
        size_t delim_pos = s.find(';', pos);

        std::string part, name, value;

        if (delim_pos == std::string::npos)
        {
            part = s.substr(pos);
            pos = delim_pos;
        }
        else
        {
            part = s.substr(pos, delim_pos - pos);
            pos = delim_pos + 1;
        }
        // find =
        size_t delim2_pos = part.find('=');
        if (delim2_pos != std::string::npos)
        {
            name = part.substr(0, delim2_pos);
            value = part.substr(delim2_pos + 1);
            if (value.length() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.length() - 2);

            somi::web::lcase(somi::web::trim(name));
            somi::web::trim(value);
        }
        else
        {
            value = part;
            somi::web::trim(value);
        }
        r.try_emplace(name, value);
    }
    return r;
}

std::unordered_map<std::string, std::vector<std::string>> parse_query_string(std::string s)
{
    std::unordered_map<std::string, std::vector<std::string>> r;

    if (s.length())
    {
        char delim1 = '&', delim2 = '=';
        std::string::size_type pos1 = 0;
        while (pos1 != std::string::npos)
        {
            std::string::size_type pos2 = s.find(delim1, pos1);

            if (pos2 == std::string::npos)
            {
                std::string s2 = pos1 ? s.substr(pos1) : s;
                std::string::size_type pos3 = s2.find(delim2);
                if (pos3 == std::string::npos)
                {
                    std::string name = url_decode(s2);
                    r.try_emplace(name, std::vector<std::string>{});
                }
                else
                {
                    std::string name = url_decode(s2.substr(0, pos3));
                    std::string value = url_decode(s2.substr(pos3 + 1));

                    auto v = r.find(name);
                    if (v == r.end())
                    {
                        r[name] = { value };
                    }
                    else
                    {
                        v->second.push_back(value);
                    }
                }

                pos1 = std::string::npos;
            }
            else
            {
                std::string s2 = s.substr(pos1, pos2 - pos1);
                std::string::size_type pos3 = s2.find(delim2);
                if (pos3 == std::string::npos)
                {
                    std::string name = url_decode(s2);
                    r.try_emplace(name, std::vector<std::string>{});
                }
                else
                {
                    std::string name = url_decode(s2.substr(0, pos3));
                    std::string value = url_decode(s2.substr(pos3 + 1));

                    auto v = r.find(name);
                    if (v == r.end())
                    {
                        r[name] = { value };
                    }
                    else
                    {
                        v->second.push_back(value);
                    }
                }

                pos1 = pos2 + 1;
                if (pos1 >= s.length())
                    pos1 = std::string::npos;
            }
        }
    }

    return r;
}

std::string url_encode(std::string s)
{
    size_t n = s.length(), i;

    for (i = 0; i < n; i++)
    {
        char c = s[i];

        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'
                || c == '~'))
            break;
    }

    if (i == n)
        return s;

    static const char hex[] = "0123456789ABCDEF";
    std::string r;

    r.reserve(n);

    if (i)
    {
        r.append(s, 0, i);
    }

    for (; i < n; i++)
    {
        char c = s[i];

        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'
            || c == '~')
            r += c;
        else
        {
            r += '%';
            r += hex[(c >> 4) & 0xF];
            r += hex[c & 0xF];
        }
    }
    return r;
}

std::string url_decode(std::string s)
{
    std::string r;

    if (s.length())
        r.reserve(s.length());

    int hn = -1;
    char hc;
    for (const char& c : s)
    {
        if (hn >= 0)
        {
            if (c >= '0' && c <= '9')
            {
                hc |= static_cast<char>((c - '0') << 4 * hn);
            }
            else if (c >= 'A' && c <= 'Z')
            {
                hc |= static_cast<char>((c - 'A' + 10) << 4 * hn);
            }
            else if (c >= 'a' && c <= 'z')
            {
                hc |= static_cast<char>((c - 'a' + 10) << 4 * hn);
            }
            else
            {
                hn = -1;
                r += c;
            }
            if (--hn < 0)
                r += hc;
        }
        else
        {
            if (c == '%')
            {
                hc = 0;
                hn = 1;
            }
            else
                r += c;
        }
    }
    return r;
}

}
}