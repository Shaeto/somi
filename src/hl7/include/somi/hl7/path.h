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

#ifndef NSSOMI_HL7_PATH_H
#define NSSOMI_HL7_PATH_H

#include <string>
#include <optional>
#include <stdexcept>

namespace somi
{

namespace hl7
{

// класс для работы с элементом пути HL7
class Path
{
public:
    /** constructor
     *  @return constructs HL7 path
     */
    Path()
    {
    }

    Path(size_t segment,
        std::string_view segname = "",
        size_t field = 0,
        size_t repetition = 0,
        size_t component = 0,
        size_t subcomponent = 0)
    : m_segment(segment)
    {
        if (m_segment.value() == 0)
            throw std::invalid_argument("segnum");

        if (segname.length())
        {
            if (segname.length() != 3)
                throw std::invalid_argument("segname");
            m_segname = segname;
        }

        if (field)
            m_field = field;

        if (repetition)
            m_repetition = repetition;

        if (component)
            m_component = component;

        if (subcomponent)
            m_subcomponent = subcomponent;
    }

    Path(std::pair<size_t, std::string> group,
        size_t segment,
        std::string_view segname = "",
        size_t field = 0,
        size_t repetition = 0,
        size_t component = 0,
        size_t subcomponent = 0)
    : Path(segment, segname, field, repetition, component, subcomponent)
    {
        m_group_segment = group.first;
        m_group_segname = group.second;

        if (m_group_segment.value() == 0)
            throw std::invalid_argument("group segnum");

        if (m_group_segname.value().length() != 3)
            throw std::invalid_argument("group segname");
    }

    /** constructor
     *  @param path   string representation of the node
     *  @param ranges allow ranges for groups and elements
     *  @throws std::invalid_argument if the name is invalid HL7 path node
     */
    Path(const std::string& path);

    /** check if path is empty
     *  @return true if the path does not point to anything, false otherwise
     */
    bool empty() const
    {
        return !m_segment && !m_field && !m_repetition && !m_component && !m_subcomponent;
    }

    /** returns group segment number
     *  @return returns the group segment number
     */
    std::optional<size_t> getGroupSegmentNumber() const
    {
        return m_group_segment;
    }

    /** returns group segment name
     *  @return returns the group segment name
     */
    std::optional<std::string> getGroupSegmentName() const
    {
        return m_group_segname;
    }


    /** returns segment number
     *  @return returns the segment number
     */
    std::optional<size_t> getSegmentNumber() const
    {
        return m_segment;
    }

    /** returns segment name
     *  @return returns the segment name
     */
    std::optional<std::string> getSegmentName() const
    {
        return m_segname;
    }

    /** returns field number
     *  @return returns the field number
     */
    std::optional<size_t> getFieldNumber() const
    {
        return m_field;
    }

    /** returns field repetition number
     *  @return returns the field repetition number
     */
    std::optional<size_t> getRepetitionNumber() const
    {
        return m_repetition;
    }

    /** returns component number of the field repetition
     *  @return returns the component number of the field repetition
     */
    std::optional<size_t> getComponentNumber() const
    {
        return m_component;
    }

    /** returns subcomponent number of the component of the field repetition
     *  @return returns the subcomponent number of the component of the field repetition
     */
    std::optional<size_t> getSubComponentNumber() const
    {
        return m_subcomponent;
    }

    /** returns HL7 path as a string representation
     *  @return returns the HL7 path as a string representation
     */
    std::string toString() const;

protected:
private:
    /// group segment number 1..N
    std::optional<size_t> m_group_segment;

    /// group segment name
    std::optional<std::string> m_group_segname;

    /// segment number 1..N
    std::optional<size_t> m_segment;

    /// segment name
    std::optional<std::string> m_segname;

    /// field number 1..N
    std::optional<size_t> m_field;

    /// field repetition number 1..N
    std::optional<size_t> m_repetition;

    /// component number of the field repetition 1..N
    std::optional<size_t> m_component;

    /// subcomponent number of the component of the field repetition 1..N
    std::optional<size_t> m_subcomponent;
};

}
}

#endif  // NSSOMI_HL7_PATH_H
