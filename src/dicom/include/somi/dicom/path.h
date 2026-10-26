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

#ifndef NSSOMI_DICOM_PATH_H
#define NSSOMI_DICOM_PATH_H

#include <vector>
#include <string>
#include <string_view>

#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcvr.h>

// forward declarations
class DcmTag;

namespace somi
{

namespace dicom
{

// класс для работы с элементом пути в иерархической структуре DICOM
class PathNode
{
public:
    enum class Type
    {
        single,
        inrange
    };

    enum class Range
    {
        every,
        odd,
        even
    };

public:
    /** constructor
     *  @param g group
     *  @param e element
     */
    inline PathNode(Uint16 g, Uint16 e) noexcept;

    /** constructor
     *  @param g group
     *  @param e element
     *  @param evr tag VR
     */
    inline PathNode(Uint16 g, Uint16 e, DcmEVR evr) noexcept;

    /** constructor
     *  @param g group
     *  @param e element
     *  @param itemNo item number
     */
    inline PathNode(Uint16 g, Uint16 e, long itemNo) noexcept;

    /** constructor
     *  @param g group
     *  @param e element
     *  @param evr tag VR
     *  @param itemNo item number
     */
    inline PathNode(Uint16 g, Uint16 e, DcmEVR evr, long itemNo) noexcept;

    /** constructor
     *  @param name   string representation of the node
     *  @param ranges allow ranges for groups and elements
     *  @throws std::invalid_argument if the name is invalid DICOM node
     */
    PathNode(std::string_view node, bool allow_ranges);

    /** constructor
     *  @param tag    reference to DcmTag class
     *  @param itemNo item number
     */
    PathNode(const DcmTag& tag, long itemNo = -1) noexcept;

    /** returns group number
     *  @return returns the group number of the tag key
     */
    inline Uint16 getGroup() const;

    /** returns element number
     *  @return returns the element number of the tag key
     */
    inline Uint16 getElement() const;

    /** returns item number
     *  @return returns the item number
     */
    inline long getItemNo() const;

    /** sets item number
     *  @return ref to object
     */
    inline PathNode& setItemNo(unsigned long value);

    /** returns tag EVR
     *  @return returns the tag EVR
     */
    inline DcmEVR getEVR() const;

    /** sets tag EVR
     */
    inline void setEVR(DcmEVR evr);

    /** returns true if the tag key is private, i.e. whether it has an odd group
     *  number. Also hasValidGroup() is called.
     *  @return returns OFTrue if group is private and valid.
     */
    inline bool isPrivate() const;

    /** returns true, if tag is a private reservation tag of the form (gggg,00xx)
     *  with "gggg" being odd and "xx" in the range of 10 and FF.
     *  @return returns OFTrue if tag key is a private reservation key
     */
    inline bool isPrivateReservation() const;

    /** returns DICOM private creator name
     *  @return DICOM private creator name
     */
    const std::string& getPrivCreator() const;

    /** does the node point to a single tag?
     *  @return true if single node
     */
    inline bool isSingleTag() const;

    /** does the node point to a single group number?
     *  @return true if single group number
     */
    inline bool isSingleGroup() const;

    /** does the node point to a single element number?
     *  @return true if single element number
     */
    inline bool isSingleElement() const;

    /** checks if a (group, element) matches the criteria of a given node
     *  @return true if matches criteries
     */
    bool matches(Uint16 group, Uint16 element) const;

    /** makes DcmTag (group, element, ...)
     *  @param tag - out, tag
     *  @return status, EC_Normal if successful, an error code otherwise
     */
    OFCondition makeTag(DcmTag& tag) const;

protected:
private:
    /// type of group number
    Type m_group_type;
    /// type of group number range
    Range m_group_range;
    /// tag group number
    Uint16 m_group;
    /// tag group number for range end
    Uint16 m_group2;
    /// type of element number
    Type m_element_type;
    /// tag element number
    Uint16 m_element;
    /// tag element number for range end
    Uint16 m_element2;
    /// item number
    long m_itemNo;
    /// tag EVR
    DcmEVR m_evr;
    /// dicom private creator
    std::string m_priv_creator;
};


inline PathNode::PathNode(Uint16 g, Uint16 e) noexcept
: m_group_type(Type::single)
, m_group_range(Range::every)
, m_group(g)
, m_group2(0)
, m_element_type(Type::single)
, m_element(e)
, m_element2(0)
, m_itemNo(-1)
, m_evr(EVR_UNKNOWN)
{
}

inline PathNode::PathNode(Uint16 g, Uint16 e, DcmEVR evr) noexcept
: m_group_type(Type::single)
, m_group_range(Range::every)
, m_group(g)
, m_group2(0)
, m_element_type(Type::single)
, m_element(e)
, m_element2(0)
, m_itemNo(-1)
, m_evr(evr)
{
}

inline PathNode::PathNode(Uint16 g, Uint16 e, long itemNo) noexcept
: m_group_type(Type::single)
, m_group_range(Range::every)
, m_group(g)
, m_group2(0)
, m_element_type(Type::single)
, m_element(e)
, m_element2(0)
, m_itemNo(itemNo)
, m_evr(EVR_UNKNOWN)
{
}

inline PathNode::PathNode(Uint16 g, Uint16 e, DcmEVR evr, long itemNo) noexcept
: m_group_type(Type::single)
, m_group_range(Range::every)
, m_group(g)
, m_group2(0)
, m_element_type(Type::single)
, m_element(e)
, m_element2(0)
, m_itemNo(itemNo)
, m_evr(evr)
{
}

inline Uint16 PathNode::getGroup() const
{
    return m_group;
}

inline Uint16 PathNode::getElement() const
{
    return m_element;
}

inline long PathNode::getItemNo() const
{
    return m_itemNo;
}

inline PathNode& PathNode::setItemNo(unsigned long value)
{
    m_itemNo = static_cast<long>(value);
    return *this;
}

inline DcmEVR PathNode::getEVR() const
{
    return m_evr;
}

inline void PathNode::setEVR(DcmEVR evr)
{
    m_evr = evr;
}

inline OFBool PathNode::isPrivate() const
{
    return ((m_group & 1) != 0) && isSingleGroup();
}

inline OFBool PathNode::isPrivateReservation() const
{
    // private reservation has element number ranging from 0x0010 to 0x00FF
    return isPrivate() && (m_element >= 0x10) && (m_element <= 0xFF)
        && (isSingleElement() || ((m_element2 >= 0x10) && (m_element2 <= 0xFF)));
}

inline bool PathNode::isSingleTag() const
{
    return isSingleGroup() && isSingleElement();
}

inline bool PathNode::isSingleGroup() const
{
    return m_group_type == Type::single;
}

inline bool PathNode::isSingleElement() const
{
    return m_element_type == Type::single;
}

typedef std::vector<PathNode> PathNodes;

class Path
{
public:
    Path() noexcept : m_nodes{}, m_is_relative(false)
    {
    }

    Path(std::string_view path) : m_nodes{}, m_is_relative(false)
    {
        OFCondition cond = parse(path, false);
        if (cond.bad())
            throw std::invalid_argument(cond.text());
    }

    OFCondition parse(std::string_view path, bool allow_ranges);

    const PathNodes& nodes() const
    {
        return m_nodes;
    }

    PathNodes& nodes()
    {
        return m_nodes;
    }

    bool empty() const
    {
        return m_nodes.empty();
    }

    bool is_absolute() const
    {
        return !m_is_relative;
    }

    bool is_relative() const
    {
        return m_is_relative;
    }

protected:
    /** Parses a DICOM path to list of nodes
     *  Supported path format is: NODE1.NODE2.NODE3
     *  NODE is Name[itemNo] or (gggg,eeee)[itemNo] or
     *    (gggg-</e/o>-gggg,eeee-eeee)[itemNo]
     *    for ex: PatientName[0], (0010-o-7fff,0000-ffff)
     *  @param path The path to parse into different nodes
     *  @param result [out] List containing the resulting nodes
     *  @return none
     */
    static OFCondition separatePathNodes(std::string_view path, bool allow_ranges, PathNodes& result);

private:
    /// список узлов пути
    PathNodes m_nodes;

    /// путь был указан как относительный ? (точка "." в начале пути)
    bool m_is_relative;
};

}
}
#endif  // NSSOMI_DICOM_PATH_H