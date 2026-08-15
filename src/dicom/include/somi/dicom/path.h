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

#ifndef NSSOMI_DICOM_PATH_H
#define NSSOMI_DICOM_PATH_H

#include <list>
#include <string>

#include <dcmtk/ofstd/oftypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/dcmdata/dcvr.h>

namespace somi
{

namespace dicom
{

class PathNode;

typedef std::list<PathNode> PathNodes;

class Path
{
public:
    /** Parses a DICOM path to list of nodes
     *  Supported path format is: NODE1.NODE2.NODE3
     *  NODE is Name[itemNo] or (gggg,eeee)[itemNo] or
     *    (gggg-</e/o>-gggg,eeee-eeee)[itemNo]
     *    for ex: PatientName[0], (0010-o-7fff,0000-ffff)
     *  @param path The path to parse into different nodes
     *  @param result [out] List containing the resulting nodes
     *  @return none
     */
    static OFCondition separatePathNodes(const std::string& path, bool allow_ranges, std::list<PathNode>& result);
};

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
    inline PathNode(Uint16 g, Uint16 e);

    /** constructor
     *  @param g group
     *  @param e element
     *  @param evr tag VR
     */
    inline PathNode(Uint16 g, Uint16 e, DcmEVR evr);

    /** constructor
     *  @param g group
     *  @param e element
     *  @param itemNo intem number
     */
    inline PathNode(Uint16 g, Uint16 e, long itemNo);

    /** constructor
     *  @param g group
     *  @param e element
     *  @param evr tag VR
     *  @param itemNo intem number
     */
    inline PathNode(Uint16 g, Uint16 e, DcmEVR evr, long itemNo);

    /** constructor
     *  @param name   string representation of the node
     *  @param ranges allow ranges for groups and elements
     *  @throws std::invalid_argument if the name is invalid DICOM node
     */
    PathNode(const std::string& node, bool allow_ranges);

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

    /** returns tag EVR
     *  @return returns the tag EVR
     */
    inline DcmEVR getEVR() const;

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
};

inline PathNode::PathNode(Uint16 g, Uint16 e)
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

inline PathNode::PathNode(Uint16 g, Uint16 e, DcmEVR evr)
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

inline PathNode::PathNode(Uint16 g, Uint16 e, long itemNo)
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

inline PathNode::PathNode(Uint16 g, Uint16 e, DcmEVR evr, long itemNo)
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

inline DcmEVR PathNode::getEVR() const
{
    return m_evr;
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

}
}
#endif  // NSSOMI_DICOM_PATH_H