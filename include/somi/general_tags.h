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
