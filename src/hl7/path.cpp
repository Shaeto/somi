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

#include <somi/hl7/path.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdexcept>
#include <algorithm>
#include <optional>
#include <string>

namespace somi
{

namespace hl7
{

static bool isNumberArg(const std::string& arg, bool allowColon = false)
{
    return std::all_of(arg.cbegin(),
        arg.cend(),
        [allowColon](const auto c)
        {
            return isdigit(c) || (allowColon && c == '~');
        });
}

static bool isSegNameArg(const std::string& arg)
{
    size_t len = arg.length();

    if (len != 3)
        return false;

    return std::all_of(arg.cbegin(),
        arg.cend(),
        [](const auto c)
        {
            return isalnum(c);
        });
}

// формат пути:
// <SEGNUM>-<SEGNAME>-<FIELDNUM><~REPNUM>-<COMPNUM>-<SUBCOMPNUM>
// примеры: "1", "2-3", "1-NK1", "NK1", "PID-3", "1-PID-3~2-1"
static bool parsePath(const std::string& path,
    size_t& segnum,
    std::string& segName,
    size_t& fieldnum,
    size_t& repnum,
    size_t& compnum,
    size_t& subcompnum)
{
    if (!path.length())
        return false;

    size_t next_state = 1;  // segnum
    std::string arg;

    segnum = 0;
    segName = "";
    fieldnum = 0;
    repnum = 0;
    compnum = 0;
    subcompnum = 0;
    size_t len = path.length() + 1;
    const char* spath = path.c_str();

    arg.reserve(len);

    while (len--)
    {
        if (*spath == '-' || !*spath)
        {
            if (!arg.length())
            {
                return false;
            }

            switch (next_state)
            {
                case 1:
                    if (isNumberArg(arg))
                    {
                        int n = atoi(arg.c_str());
                        if (n <= 0)
                            return false;
                        segnum = static_cast<size_t>(n);
                        next_state = 2;  // optional segname
                    }
                    else if (isSegNameArg(arg))
                    {
                        segnum = 1;
                        segName = arg;
                        next_state = 3;  // field
                    }
                    else
                        return false;
                    break;
                case 2:
                    if (isSegNameArg(arg))
                    {
                        segName = arg;
                        next_state = 3;
                        break;
                    }
                    // continue to step 3
                    [[fallthrough]];
                case 3:
                    if (isNumberArg(arg, true))
                    {
                        size_t repdel = arg.find('~');

                        if (repdel == std::string::npos)
                        {
                            int n = atoi(arg.c_str());
                            if (n <= 0)
                                return false;
                            fieldnum = static_cast<size_t>(n);
                            repnum = 0;
                        }
                        else
                        {
                            if (repdel == (arg.length() - 1))
                                return false;

                            int n = atoi(arg.substr(0, repdel).c_str());
                            if (n <= 0)
                                return false;
                            fieldnum = static_cast<size_t>(n);

                            n = atoi(arg.substr(repdel + 1, arg.length() - repdel - 1).c_str());
                            if (n <= 0)
                                return false;
                            repnum = static_cast<size_t>(n);
                        }
                        if (fieldnum == 0)
                            return false;
                        next_state = 4;
                    }
                    else
                        return false;
                    break;
                case 4:
                    if (isNumberArg(arg))
                    {
                        int n = atoi(arg.c_str());
                        if (n <= 0)
                            return false;
                        compnum = static_cast<size_t>(n);
                        if (repnum == 0)
                            repnum = 1;
                        next_state = 5;
                    }
                    else
                        return false;
                    break;
                case 5:
                    if (isNumberArg(arg))
                    {
                        int n = atoi(arg.c_str());
                        if (n <= 0)
                            return false;
                        subcompnum = static_cast<size_t>(n);
                        next_state = 6;
                    }
                    else
                        return false;
                    break;
                default:
                    return false;
            }
            arg = "";
        }
        else
            arg += *spath;
        spath++;
    }

    //    printf("Parse '%s' to %d-%s-%d~%d-%d-%d\n", spath, segnum, segName.c_str(), fieldnum, repnum, compnum, subcompnum);

    return true;
}

Path::Path(const std::string& path)
{
    // допускаем пустой путь, он олицетворяет всё сообщение сразу
    if (path.empty())
        return;

    size_t segnum = 0;
    std::string segname;
    size_t fieldnum = 0, repnum = 0, compnum = 0, subcompnum = 0;

    // проверяем есть ли указание группы в виде префикса [<SEGNUM>-SEGNAME]-
    if (path[0] == '[')
    {
        size_t gpos = path.find(']');
        if (gpos == std::string::npos || gpos == (path.length() - 1) || path[gpos + 1] != '-')
            throw std::invalid_argument(path);

        size_t group_segnum = 0;
        std::string group_segname;
        size_t group_fieldnum = 0, group_repnum = 0, group_compnum = 0, group_subcompnum = 0;

        if (!parsePath(path.substr(1, gpos - 1),
                group_segnum,
                group_segname,
                group_fieldnum,
                group_repnum,
                group_compnum,
                group_subcompnum))
            throw std::invalid_argument(path);

        // для указания группы требуются segnum и segname и только
        if (!group_segnum || group_segname.empty())
            throw std::invalid_argument(path);

        m_group_segment = group_segnum;
        m_group_segname = group_segname;

        if (group_subcompnum || group_compnum || group_repnum || group_fieldnum)
            throw std::invalid_argument(path);

        // разбираем сам путь - он находится после указания группы
        if (!parsePath(path.substr(gpos + 2), segnum, segname, fieldnum, repnum, compnum, subcompnum))
            throw std::invalid_argument(path);
    }
    else if (!parsePath(path, segnum, segname, fieldnum, repnum, compnum, subcompnum))
        throw std::invalid_argument("Invalid HL7 path \"" + path + "\"");

    if (segnum == 0)
        return;

    m_segment = segnum;

    if (segname.length())
        m_segname = segname;

    if (fieldnum == 0)
        return;
    else
        m_field = fieldnum;

    if (repnum == 0)
        return;
    else
        m_repetition = repnum;

    if (compnum == 0)
        return;
    else
        m_component = compnum;

    if (subcompnum == 0)
        return;
    else
        m_subcomponent = subcompnum;
}

std::string Path::toString() const
{
    std::string s;

    s.reserve(64);

    if (m_group_segment.has_value())
    {
        s += "[" + std::to_string(m_group_segment.value());
        if (m_group_segname.has_value())
        {
            s += "-" + m_group_segname.value();
        }
        s += ']';
    }

    if (m_segment.has_value())
    {
        if (s.length())
            s += '-';
        s += std::to_string(m_segment.value());
    }

    if (m_segname.has_value())
    {
        if (s.length())
            s += '-';
        s += m_segname.value();
    }

    if (m_field.has_value())
    {
        if (s.length())
            s += '-';
        s += std::to_string(m_field.value());
        if (m_repetition.has_value())
        {
            s += '~' + std::to_string(m_repetition.value());
        }
    }

    if (m_component.has_value())
    {
        if (s.length())
            s += '-';
        s += std::to_string(m_component.value());
    }

    if (m_subcomponent.has_value())
    {
        if (s.length())
            s += '-';
        s += std::to_string(m_subcomponent.value());
    }

    return s;
}

}
}
