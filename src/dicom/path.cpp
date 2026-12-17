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
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <cstdio>
#include <cctype>
#include <exception>
#include <list>
#include <stdexcept>
#include <charconv>
#include <vector>

namespace somi
{

namespace dicom
{

OFCondition Path::parse(std::string_view path, bool allow_ranges)
{
    if (!path.empty() && path[0] == '.')
    {
        // в начале пути указан признак его относительности
        m_is_relative = true;
        path = path.substr(1);
    }

    PathNodes nodes_;

    OFCondition cond = separatePathNodes(path, allow_ranges, nodes_);
    if (cond.bad())
        return cond;

    m_nodes = std::move(nodes_);

    return EC_Normal;
}

OFCondition Path::separatePathNodes(std::string_view path, bool allow_ranges, PathNodes& result)
{
    if (path.find('.') == std::string_view::npos)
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
                (std::string("Can't parse '").append(path) + "': " + e.what()).c_str());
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
                (std::string{ "Can't parse '" } + (it != nodes_names.cend() ? *it : "") + "': " + e.what()).c_str());
        }
    }
    return EC_Normal;
}

PathNode::PathNode(const DcmTag& tag, long itemNo) noexcept
: m_group_type(Type::single)
, m_group_range(Range::every)
, m_group(tag.getGroup())
, m_group2(0)
, m_element_type(Type::single)
, m_element(tag.getElement())
, m_element2(0)
, m_itemNo(itemNo)
, m_evr(tag.getEVR())
{
}

PathNode::PathNode(std::string_view node, bool allow_ranges)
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
       (gggg,eeee), (gggg,eeee)[i], (gggg,creator,eeee)
       (gggg-gggg,eeee), (gggg-gggg,eeee-eeee), (gggg,eeee-eeee) ... [i]
       (gggg-[o/e]-gggg,eeee), (gggg-[o/e]-gggg,eeee-eeee), (gggg,eeee-eeee) ... [i]
       NAME, NAME[i]
    */

    long itemNo = -1;
    size_t pos = 0;

    if (node[pos] == '(')
    {
        auto pos2 = node.find(')', pos);
        if (pos2 == std::string_view::npos)
            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");

        std::vector<std::string_view> tag_parts = somi::strutil::split_sv(node.substr(pos + 1, pos2 - pos - 1), ",");
        std::string_view group_sv, creator_sv, element_sv;
        bool parse_done = false;

        switch (tag_parts.size())
        {
            case 1:
            {
                DcmTag tag;
                OFCondition cond = DcmTag::findTagFromName(tag_parts[0], tag);
                if (cond.bad())
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "': " + cond.text());
                m_group = tag.getGroup();
                m_element = tag.getElement();
                m_priv_creator = tag.getPrivateCreator();
                m_evr = tag.getEVR();
                parse_done = true;
            }
            break;
            case 2:
            {
                group_sv = tag_parts[0];
                element_sv = tag_parts[1];
            }
            break;
            case 3:
            {
                group_sv = tag_parts[0];
                creator_sv = tag_parts[1];
                element_sv = tag_parts[2];
            }
            break;
            default:
                throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");
        }

        if (!parse_done)
        {
            if (group_sv.find('-') != std::string_view::npos)
            {
                if (!allow_ranges)
                    throw std::invalid_argument(std::string("DICOM path node '").append(node) + "': ranges are not allowed");

                std::vector<std::string_view> parts = somi::strutil::split_sv(group_sv, "-");
                if (parts.size() == 2)
                {
                    m_group_type = Type::inrange;
                    {
                        std::string_view sv(parts[0]);
                        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_group, 16);
                        if (ec != std::errc())
                            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    }
                    {
                        std::string_view sv(parts[1]);
                        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_group2, 16);
                        if (ec != std::errc())
                            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    }
                }
                else if (parts.size() == 3)
                {
                    m_group_type = Type::inrange;

                    if (parts[1] == "o")
                    {
                        m_group_range = Range::odd;
                    }
                    else if (parts[1] == "e")
                    {
                        m_group_range = Range::even;
                    }
                    else
                        throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    {
                        std::string_view sv(parts[0]);
                        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_group, 16);
                        if (ec != std::errc())
                            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    }
                    {
                        std::string_view sv(parts[2]);
                        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_group2, 16);
                        if (ec != std::errc())
                            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    }
                }
                else
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");
            }
            else
            {
                auto [ptr, ec] = std::from_chars(group_sv.data(), group_sv.data() + group_sv.size(), m_group, 16);
                if (ec != std::errc())
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
            }

            if (element_sv.find('-') != std::string_view::npos)
            {
                if (!allow_ranges)
                    throw std::invalid_argument(std::string("DICOM path node '").append(node) + "': ranges are not allowed");

                std::vector<std::string_view> parts = somi::strutil::split_sv(element_sv, "-");
                if (parts.size() == 2)
                {
                    m_element_type = Type::inrange;
                    {
                        std::string_view sv(parts[0]);
                        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_element, 16);
                        if (ec != std::errc())
                            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    }
                    {
                        std::string_view sv(parts[1]);
                        auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), m_element2, 16);
                        if (ec != std::errc())
                            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                    }
                }
                else
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");
            }
            else
            {
                auto [ptr, ec] = std::from_chars(element_sv.data(), element_sv.data() + element_sv.size(), m_element, 16);
                if (ec != std::errc())
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
            }
        }

        m_priv_creator = creator_sv;
        if (m_evr == EVR_UNKNOWN && m_group_type == Type::single && m_element_type == Type::single)
        {
            DcmTag tag(m_group, m_element, getPrivCreator());
            m_evr = tag.getEVR();
        }

        pos = (pos2 + 1) >= node.length() ? std::string_view::npos : (pos2 + 1);
    }
    else
    {
        auto pos2 = node.find('[', pos);
        if (pos2 == std::string_view::npos)
        {
            DcmTag tag;

            // проверяем вариант с ggggeeee
            if (node.length() == 8 && std::isdigit(node[0]))
            {
                Uint16 tag_group_, tag_element_;
                {
                    std::string_view sv(node.substr(pos, 4));
                    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), tag_group_, 16);
                    if (ec != std::errc())
                        throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                }

                {
                    std::string_view sv(node.substr(pos + 4, 4));
                    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), tag_element_, 16);
                    if (ec != std::errc())
                        throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                }

                tag = DcmTag(tag_group_, tag_element_, getPrivCreator());
            }
            else
            {
                OFCondition cond = DcmTag::findTagFromName(node, tag);
                if (cond.bad())
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "': " + cond.text());
            }

            m_group = tag.getGroup();
            m_element = tag.getElement();
            m_priv_creator = tag.getPrivateCreator();
            m_evr = tag.getEVR();

            pos = std::string_view::npos;
        }
        else
        {
            DcmTag tag;
            // проверяем вариант с ggggeeee
            if ((pos2 - pos) == 8 && std::isdigit(node[pos]))
            {
                Uint16 tag_group_, tag_element_;
                {
                    std::string_view sv(node.substr(pos, 4));
                    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), tag_group_, 16);
                    if (ec != std::errc())
                        throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                }

                {
                    std::string_view sv(node.substr(pos + 4, 4));
                    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), tag_element_, 16);
                    if (ec != std::errc())
                        throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
                }

                tag = DcmTag(tag_group_, tag_element_, getPrivCreator());
            }
            else
            {
                OFCondition cond = DcmTag::findTagFromName(node.substr(pos, pos2 - pos), tag);
                if (cond.bad())
                    throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "': " + cond.text());
            }
            m_group = tag.getGroup();
            m_element = tag.getElement();
            m_priv_creator = tag.getPrivateCreator();
            m_evr = tag.getEVR();

            pos = pos2;
        }
    }

    // настоящий момент tag уже распознан, pos либо == npos либо указывает на начало [i]
    if (pos != std::string_view::npos)
    {
        if (node[pos] != '[')
            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");

        if (node[node.length() - 1] != ']')
            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");

        std::string_view sv(node.substr(pos + 1, node.length() - pos - 2));

        if (sv == "*")
        {
            // указывает на все элементы (wildcard)
            itemNo = -1;
        }
        else
        {
            auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), itemNo);
            if (ec != std::errc())
                throw std::invalid_argument(std::string("invalid DICOM path node '").append(node));
        }

        if (itemNo < -1)
            throw std::invalid_argument(std::string("invalid DICOM path node '").append(node) + "'");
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


const std::string& PathNode::getPrivCreator() const
{
    static std::string empty_priv_creator = "";
    if (!isPrivate() || isPrivateReservation())
        return empty_priv_creator;

    if (!m_priv_creator.empty())
        return m_priv_creator;

    static std::string somi_priv_creator = "NS SOMI";
    if (isSingleGroup() && getGroup() == 0x7D73)
        return somi_priv_creator;

    return m_priv_creator;
}

OFCondition PathNode::makeTag(DcmTag& tag) const
{
    if (!isSingleTag())
        return EC_IllegalCall;

    const std::string& priv_creator = getPrivCreator();
    if (!priv_creator.empty())
    {
        tag = DcmTag(m_group, m_element, priv_creator);
        if (m_evr != EVR_UNKNOWN)
            tag.setVR(m_evr);
    }
    else
    {
        tag = DcmTag(m_group, m_element, m_evr);
    }
    return EC_Normal;
}

}
}