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

#include <somi/dicom/path.h>
#include <somi/error.h>
#include <somi/dicom/error.h>
#include <somi/utils/strutil.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <cstdio>
#include <cctype>
#include <exception>
#include <list>
#include <stdexcept>
#include <string>
#include <vector>

namespace somi
{

namespace dicom
{

OFCondition Path::parse(const std::string& path, bool allow_ranges)
{
    PathNodes nodes;

    OFCondition cond = separatePathNodes(path, allow_ranges, nodes);
    if (cond.bad())
        return cond;

    m_nodes = std::move(nodes);

    return EC_Normal;
}

OFCondition Path::separatePathNodes(const std::string& path, bool allow_ranges, PathNodes& result)
{
    if (path.find('.') == std::string::npos)
    {
        try
        {
            // оптимизация - большинство вызовов этой функции производятся для простых адресов
            result.emplace_back(PathNode(path, allow_ranges));
        }
        catch (const std::exception& e)
        {
            return makeOFCondition(OFM_somidicom,
                ESomiDicomCond_PathNodeParseError,
                OF_error,
                ((std::string) "Can't parse '" + path + "': " + e.what()).c_str());
        }
    }
    else
    {
        auto nodes_names = somi::strutil::split(path, ".");
        if (nodes_names.empty())
            return EC_IllegalParameter;

        auto it = nodes_names.cbegin();
        try
        {
            for (; it != nodes_names.cend(); it++)
            {
                result.emplace_back(PathNode(*it, allow_ranges));
            }
        }
        catch (const std::exception& e)
        {
            return makeOFCondition(OFM_somidicom,
                ESomiDicomCond_PathNodeParseError,
                OF_error,
                ((std::string) "Can't parse '" + (it != nodes_names.cend() ? *it : "") + "': " + e.what()).c_str());
        }
    }
    return EC_Normal;
}

PathNode::PathNode(const std::string& node, bool allow_ranges)
{
    if (node.empty())
        throw std::invalid_argument("empty path");

    m_group_type = Type::single;
    m_group_range = Range::every;
    m_group2 = 0;
    m_element_type = Type::single;
    m_element2 = 0;
    m_evr = EVR_UNKNOWN;

    /* на входе у нас такие варианты path -
       (gggg,eeee), (gggg,eeee)[i]
       (gggg-gggg,eeee), (gggg-gggg,eeee-eeee), (gggg,eeee-eeee) ... [i]
       (gggg-[o/e]-gggg,eeee), (gggg-[o/e]-gggg,eeee-eeee), (gggg,eeee-eeee) ... [i]
       NAME, NAME[i]
    */

    long itemNo = -1;
    size_t pos = 0;

    if (node[pos] == '(')
    {
        auto pos2 = node.find(')', pos);
        if (pos2 == std::string::npos)
            throw std::invalid_argument("invalid DICOM path node '" + node + "'");

        if (node.find('-', pos + 1) != std::string::npos)
        {
            if (!allow_ranges)
                throw std::invalid_argument("DICOM path node '" + node + "': ranges are not allowed");

            // диапазоны значений для g и e
            auto parts = somi::strutil::split(node.substr(pos + 1, pos2 - pos - 1), ",");

            if (parts.size() == 2)
            {
                unsigned int grp1 = 0xffff, grp2 = 0xffff;
                unsigned int elm1 = 0xffff, elm2 = 0xffff;

                if (parts[0].find("-o-") != std::string::npos)
                {
                    if (std::sscanf(parts[0].c_str(), "%x-o-%x", &grp1, &grp2) == 2)
                    {
                        m_group_type = Type::inrange;
                        m_group_range = Range::odd;
                        m_group = grp1;
                        m_group2 = grp2;
                    }
                    else
                        throw std::invalid_argument("invalid DICOM path node '" + node + "'");
                }
                else if (parts[0].find("-e-") != std::string::npos)
                {
                    if (std::sscanf(parts[0].c_str(), "%x-e-%x", &grp1, &grp2) == 2)
                    {
                        m_group_type = Type::inrange;
                        m_group_range = Range::even;
                        m_group = grp1;
                        m_group2 = grp2;
                    }
                    else
                        throw std::invalid_argument("invalid DICOM path node '" + node + "'");
                }
                else if (parts[0].find("-") != std::string::npos)
                {
                    if (std::sscanf(parts[0].c_str(), "%x-%x", &grp1, &grp2) == 2)
                    {
                        m_group_type = Type::inrange;
                        m_group = grp1;
                        m_group2 = grp2;
                    }
                    else
                        throw std::invalid_argument("invalid DICOM path node '" + node + "'");
                }
                else
                {
                    if (std::sscanf(parts[0].c_str(), "%x", &grp1) == 1)
                    {
                        m_group = grp1;
                    }
                    else
                        throw std::invalid_argument("invalid DICOM path node '" + node + "'");
                }

                if (parts[1].find("-") != std::string::npos)
                {
                    if (std::sscanf(parts[1].c_str(), "%x-%x", &elm1, &elm2) == 2)
                    {
                        m_element_type = Type::inrange;
                        m_element = elm1;
                        m_element2 = elm2;
                    }
                    else
                        throw std::invalid_argument("invalid DICOM path node '" + node + "'");
                }
                else
                {
                    if (std::sscanf(parts[1].c_str(), "%x", &elm1) == 1)
                    {
                        m_element = elm1;
                    }
                    else
                        throw std::invalid_argument("invalid DICOM path node '" + node + "'");
                }

                if (m_group_type == Type::single && m_element_type == Type::single)
                {
                    DcmTag tag;
                    tag.set(m_group, m_element);
                    tag.lookupVRinDictionary();
                    m_evr = tag.getEVR();
                }
            }
            else
                throw std::invalid_argument("invalid DICOM path node '" + node + "'");
        }
        else
        {
            DcmTag tag;
            OFCondition cond = DcmTag::findTagFromName(node.substr(pos + 1, pos2 - pos - 1).c_str(), tag);
            if (cond.bad())
                throw std::invalid_argument("invalid DICOM path node '" + node + "': " + cond.text());

            m_group = tag.getGroup();
            m_element = tag.getElement();
            m_evr = tag.getEVR();
        }
        pos = (pos2 + 1) >= node.length() ? std::string::npos : (pos2 + 1);
    }
    else
    {
        auto pos2 = node.find('[', pos);
        if (pos2 == std::string::npos)
        {
            DcmTag tag;

            // проверяем вариант с ggggeeee
            if (node.length() == 8 && std::isdigit(node[0]))
            {
                tag = DcmTag(static_cast<Uint16>(std::stoul(node.substr(pos, 4), nullptr, 16)),
                    static_cast<Uint16>(std::stoul(node.substr(pos + 4, 4), nullptr, 16)));
            }
            else
            {
                OFCondition cond = DcmTag::findTagFromName(node.c_str(), tag);
                if (cond.bad())
                    throw std::invalid_argument("invalid DICOM path node '" + node + "': " + cond.text());
            }

            m_group = tag.getGroup();
            m_element = tag.getElement();
            m_evr = tag.getEVR();

            pos = std::string::npos;
        }
        else
        {
            DcmTag tag;
            // проверяем вариант с ggggeeee
            if ((pos2 - pos) == 8 && std::isdigit(node[pos]))
            {
                tag = DcmTag(static_cast<Uint16>(std::stoul(node.substr(pos, 4), nullptr, 16)),
                    static_cast<Uint16>(std::stoul(node.substr(pos + 4, 4), nullptr, 16)));
            }
            else
            {
                OFCondition cond = DcmTag::findTagFromName(node.substr(pos, pos2 - pos).c_str(), tag);
                if (cond.bad())
                    throw std::invalid_argument("invalid DICOM path node '" + node + "': " + cond.text());
            }

            m_group = tag.getGroup();
            m_element = tag.getElement();
            m_evr = tag.getEVR();

            pos = pos2;
        }
    }

    // настоящий момент tag уже распознан, pos либо == npos либо указывает на начало [i]
    if (pos != std::string::npos)
    {
        if (node[pos] != '[')
            throw std::invalid_argument("invalid DICOM path node '" + node + "'");

        if (node[node.length() - 1] != ']')
            throw std::invalid_argument("invalid DICOM path node '" + node + "'");

        itemNo = std::stol(node.substr(pos + 1, node.length() - pos - 1));

        if (itemNo < -1)
            throw std::invalid_argument("invalid DICOM path node '" + node + "'");
    }

    m_itemNo = itemNo;
}

bool PathNode::matches(Uint16 group, Uint16 element) const
{
    switch (m_group_type)
    {
        case Type::single:
            if (group != m_group)
                return false;
            break;
        case Type::inrange:
            if (group < m_group || group > m_group2)
                return false;

            switch (m_group_range)
            {
                case Range::every:
                    break;
                case Range::odd:
                    if ((group & 1) == 0)
                        return false;
                    break;
                case Range::even:
                    if ((group & 1) != 0)
                        return false;
                    break;
            }
            break;
    }

    switch (m_element_type)
    {
        case Type::single:
            if (element != m_element)
                return false;
            break;
        case Type::inrange:
            if (element < m_element || element > m_element2)
                return false;
            break;
    }
    return true;
}

}
}