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

#ifndef NSSOMI_GENERAL_TAGS_H
#define NSSOMI_GENERAL_TAGS_H

#include <string>
#include <set>
#include <map>

/** Class for processing a list of tags like "group=#a,group=#b,weight=0.1"
 */

class SomiGeneralTags
{
public:
    SomiGeneralTags(){};

    /** constructor
     * @param s - input, std::string, a text representation of a list of tags delimited by comma
     */
    SomiGeneralTags(std::string s)
    {
        std::string::size_type pos1_ = 0;
        while (pos1_ != std::string::npos)
        {
            std::string::size_type pos2_ = s.find(',', pos1_);

            if (pos2_ == std::string::npos)
            {
                std::string s1_ = s.substr(pos1_);

                std::string::size_type pos3_ = s1_.find('=');
                if (pos3_ != std::string::npos)
                    add(s1_.substr(0, pos3_), s1_.substr(pos3_ + 1));
                else
                    add(s1_, "");

                pos1_ = std::string::npos;
            }
            else
            {
                std::string s1_ = s.substr(pos1_, pos2_ - pos1_);

                std::string::size_type pos3_ = s1_.find('=');
                if (pos3_ != std::string::npos)
                    add(s1_.substr(0, pos3_), s1_.substr(pos3_ + 1));
                else
                    add(s1_, "");

                pos1_ = pos2_ + 1;
                if (pos1_ >= s.length())
                    pos1_ = std::string::npos;
            }
        }
    }

    /** return a text representation of the list of tags
     * @return std::string
     */
    std::string toString() const
    {
        std::string s;

        for (const auto& [name, space] : m_tags)
        {
            for (const auto& tag : space)
            {
                if (s.length())
                    s += ',';

                if (tag.length())
                    s += name + "=" + tag;
                else
                    s += name;
            }
        }
        return s;
    }

    /** check if a tag exists in a group
     * @return true if a tag exists, false otherwise
     */
    bool exists(std::string name_space, std::string tag_name) const
    {
        auto it1 = m_tags.find(name_space);
        if (it1 == m_tags.end())
            return false;

        if (it1->second.find(tag_name) == it1->second.end())
            return false;

        return true;
    }

    /** read/only access to all tags
     * @return const reference to a list of tags
     */
    const std::map<std::string, std::set<std::string>>& tags() const
    {
        return m_tags;
    }

protected:
    /** add new tag into specific name space
     * @param name_space - input, std::string, a name for group of tags
     * @param tag_name   - input, std::string, a tag name
     */
    void add(std::string name_space, std::string tag_name)
    {
        m_tags[name_space].emplace(tag_name);
    }

    /// storage for tags
    std::map<std::string, std::set<std::string>> m_tags;

private:
};

#endif
