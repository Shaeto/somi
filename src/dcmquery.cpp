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

#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcelem.h>
#include <somi/dicom/somitag.h>
#include <somi/dataobj.h>
#include <somi/dcmquery.h>
#include <somi/utils/list.h>
#include <somi/utils/strutil.h>
#include <somi/utils/utils.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <somi/dicom/path.h>
#include <somi/logfactory.h>
#include <algorithm>
#include <list>
#include <memory>
#include <string>
#include <vector>

namespace somi
{
namespace dsi
{
class node;
}  // namespace dsi
}  // namespace somi

//

SomiDicomQuerySorti::SomiDicomQuerySorti(const std::string& field_name, const std::string& field_options)
: m_valid(false)
, m_dicom_path(true)
, m_field_name(field_name)
, m_field_options(field_options)
, m_asc_order(false)
{
    compile();
}

std::string SomiDicomQuerySorti::toString() const
{
    std::string s;

    if (m_valid)
    {
        if (m_dicom_path)
        {
            char buf[64];

            for (auto it = m_path.nodes().begin(); it != m_path.nodes().end(); it++)
            {
                if (it != m_path.nodes().begin())
                    s += ".";

                sprintf(buf, "(%04X,%04X)", (unsigned int) it->getGroup(), (unsigned int) it->getElement());
                s += buf;

                long itemNo = it->getItemNo();

                if (itemNo >= 0)
                {
                    sprintf(buf, "[%ld]", itemNo);
                    s += buf;
                }
            }
        }
        else
        {
            s = m_field_name;
        }
    }

    return s;
}

bool SomiDicomQuerySorti::match(unsigned int group, unsigned int element, const char* name) const
{
    // somiVLOG_DEBUG("match %u %u %s | %s", group, element, name, toString().c_str());

    if (!m_valid || !m_dicom_path)
        return false;

    if (m_path.empty())
    {
        if (!name)
            return false;
        return toString() == name;
    }

    return m_path.nodes().front().matches(group, element);
}

void SomiDicomQuerySorti::compile()
{
    if (!m_field_name.length())
        return;

    if (m_field_name[0] == '_')
    {
        m_valid = true;
        m_dicom_path = false;
        m_field_name = m_field_name.substr(1);
    }
    else
    {
        if (m_path.parse(m_field_name, false).good())
        {
            m_valid = true;
            m_dicom_path = true;
        }
    }

    if (m_field_options == "asc")
    {
        m_asc_order = true;
    }
}

bool SomiDicomQuerySorti::operator()(const std::unique_ptr<somi::dsi::node>& a, const std::unique_ptr<somi::dsi::node>& b)
{
    bool r = true;

    if (m_valid)
    {
        somi::data::object::get_result_type resA, resB;

        DcmEVR evrA = EVR_UNKNOWN, evrB = EVR_UNKNOWN;

        somi::data::object m1(a.get()), m2(b.get());

        // ищем данные сравниваемых полей
        if (m_dicom_path)
        {
            m1.getElement(m_path, resA, false, &evrA);
            m2.getElement(m_path, resB, false, &evrB);
        }
        else
        {
            m1.getDsiNamedElement(m_field_name, resA, false);
            m2.getDsiNamedElement(m_field_name, resB, false);
        }

        if (auto* resStrA = std::get_if<std::string>(&resA))
        {
            auto* resStrB = std::get_if<std::string>(&resB);
            if (!resStrB)
            {
                if (resB.index() > 0)
                {
                    somiVLOG_DEBUG("%s fields types mismatch ! (%zu <> %zu)", m_field_name.c_str(), resA.index(), resB.index());
                }
                return m_asc_order ? false : true;
            }
            int64_t rs = 0;

            //	    somiVLOG_DEBUG("%s field compare strings (%s == %s)", m_field_name.c_str(), resStrA.c_str(),
            // resStrB.c_str());

            if (evrA == evrB)
            {
                switch (evrA)
                {
                    case EVR_DA:
                        rs = (somi::strutil::DB_DateToLong(*resStrA) - somi::strutil::DB_DateToLong(*resStrB));
                        break;
                    case EVR_TM:
                    {
                        double n_r2 = (somi::strutil::DB_TimeToDouble(*resStrA) - somi::strutil::DB_TimeToDouble(*resStrB));
                        if (n_r2 > 0)
                        {
                            rs = 1;
                        }
                        else if (n_r2 < 0)
                        {
                            rs = -1;
                        }
                    }
                    break;
                    case EVR_DT:
                        if (resStrA->length() == resStrB->length())
                        {
                            // match strings directly time zones is equal
                            // speedupp!
                            size_t delimA = resStrA->find_first_of("+-");
                            size_t delimB = resStrB->find_first_of("+-");
                            if (delimA == delimB)
                            {
                                if (delimA == std::string::npos || resStrA->substr(delimA) == resStrB->substr(delimB))
                                {
                                    rs = resStrA->compare(*resStrB);
                                    break;
                                }
                            }
                        }
                        time_t dtA, dtB;

                        if (!dtvr2epoch(dtA, *resStrA) || !dtvr2epoch(dtB, *resStrB))
                        {
                            return false;
                        }
                        rs = (int64_t) dtA - (int64_t) dtB;
                        break;
                    default:
                        rs = resStrA->compare(*resStrB);
                }
            }
            else
            {
                rs = resStrA->compare(*resStrB);
            }
            if (rs == 0)
                return false;
            r = rs > 0;
        }
        else if (auto* resI64A = std::get_if<int64_t>(&resA))
        {
            auto* resI64B = std::get_if<int64_t>(&resB);
            if (!resI64B)
            {
                if (resB.index() > 0)
                {
                    somiVLOG_DEBUG("%s fields types mismatch ! (%zu <> %zu)", m_field_name.c_str(), resA.index(), resB.index());
                }
                return m_asc_order ? false : true;
            }
            if (*resI64A == *resI64B)
                return false;
            r = *resI64A > *resI64B;
        }
        else if (auto* resU64A = std::get_if<uint64_t>(&resA))
        {
            auto* resU64B = std::get_if<uint64_t>(&resB);
            if (!resU64B)
            {
                if (resB.index() > 0)
                {
                    somiVLOG_DEBUG("%s fields types mismatch ! (%zu <> %zu)", m_field_name.c_str(), resA.index(), resB.index());
                }
                return m_asc_order ? false : true;
            }
            if (*resU64A == *resU64B)
                return false;
            r = *resU64A > *resU64B;
        }
        else if (auto* resDblA = std::get_if<double>(&resA))
        {
            auto* resDblB = std::get_if<double>(&resB);
            if (!resDblB)
            {
                if (resB.index() > 0)
                {
                    somiVLOG_DEBUG("%s fields types mismatch ! (%zu <> %zu)", m_field_name.c_str(), resA.index(), resB.index());
                }
                return m_asc_order ? false : true;
            }
            if (*resDblA == *resDblB)
                return false;
            r = *resDblA > *resDblB;
        }
        else
        {
            if (resA.index() > 0)
            {
                somiVLOG_DEBUG("%s fields types mismatch ! (%zu <> %zu)", m_field_name.c_str(), resA.index(), resB.index());
            }
            return m_asc_order ? false : true;
        }
    }

    return m_asc_order ? !r : r;
}

//

deDicomQuery::deDicomQuery()
{
    m_def_limit = 0;

    m_offset = 0;
    m_limit = m_def_limit;
}

deDicomQuery::deDicomQuery(DcmDataset& req, const char* def_sort_field, const char* def_sort_order)
{
    m_def_limit = 0;

    m_offset = 0;
    m_limit = m_def_limit;

    if (req.card())
    {
        open(req, def_sort_field, def_sort_order);
    }
    else
    {
        if (def_sort_field)
        {
            m_sort_fields.push_back(SomiDicomQuerySorti(def_sort_field, def_sort_order ? def_sort_order : "desc"));
        }
    }
}

void deDicomQuery::open(DcmDataset& req, const char* def_sort_field, const char* def_sort_order)
{
    std::string sort_fields;

    m_sort_fields.clear();

    Uint32 offset = 0;
    Uint32 limit = m_def_limit;

    req.findAndGetUint32(DCM_SomiFindOffsetPosition, offset);
    req.findAndGetUint32(DCM_SomiLimitFindResults, limit);
    req.findAndGetOFString(DCM_SomiFindSortFields, sort_fields);

    m_offset = offset;
    m_limit = limit;

    std::string name, value;

    somi::list fields;

    fields.Parse(sort_fields, ";", ':', 2);
    fields.Reverse();

    fields.Start();

    while (fields.Next(name, value))
    {
        somi::strutil::trim(name);
        if (name.length())
        {
            somi::strutil::trim(value);
            // reverse and store to class member
            SomiDicomQuerySorti dqs(name, value);

            if (dqs.valid())
                m_sort_fields.push_back(dqs);
        }
    }

    if (m_sort_fields.size() == 0 && def_sort_field)
    {
        // add default sort field if list is empty
        m_sort_fields.push_back(SomiDicomQuerySorti(def_sort_field, def_sort_order ? def_sort_order : "desc"));
    }
}

// removes somi private tags
bool deDicomQuery ::cleanup(DcmDataset& req)
{
    bool r = false;

    DcmElement* e = req.remove(DCM_SomiFindSequence);
    if (e)
    {
        delete e;
        r = true;
    }

    if (req.findAndDeleteElement(DCM_SomiFindOffsetPosition).good())
    {
        r = true;
    }
    if (req.findAndDeleteElement(DCM_SomiLimitFindResults).good())
    {
        r = true;
    }
    if (req.findAndDeleteElement(DCM_SomiFindSortFields).good())
    {
        r = true;
    }
    if (req.findAndDeleteElement(DCM_SomiFindStorageName).good())
    {
        r = true;
    }
    if (req.findAndDeleteElement(DCM_SomiFindNumMatched).good())
    {
        r = true;
    }

    DcmItem* studySeqItem = NULL;

    if (req.findAndGetSequenceItem(DCM_SomiMetaSequence, studySeqItem).good())
    {
        e = studySeqItem->remove(DcmTag(0x7D73, 0x0010));
        if (e)
        {
            delete e;
            r = true;
        }
    }

    // remove private reservation tags if presented
    e = req.remove(DcmTag(0x7D73, 0x0010));
    if (e)
    {
        delete e;
        r = true;
    }

    return r;
}

bool deDicomQuery::operator()(const std::unique_ptr<somi::dsi::node>& a, const std::unique_ptr<somi::dsi::node>& b)
{
    size_t s = m_sort_fields.size();

    for (size_t i = 0; i < s; i++)
    {
        bool ar = m_sort_fields[i](a, b);
        bool br = m_sort_fields[i](b, a);

        if (ar && !br)
            return true;

        if (!ar && br)
            return false;
    }

    return false;
}

void deDicomQuery::sort(std::vector<std::unique_ptr<somi::dsi::node>>& list)
{
    if (debugLevelVerbosity())
    {
        std::string flds;

        for (const auto& s : m_sort_fields)
        {
            if (flds.length())
                flds += ", ";
            flds += s.toString();
        }
        _somiVLOG_DEBUG("Sort dataset [%" SIZE_T_FMT "d] records using [%" SIZE_T_FMT "d] fields <%s>",
            list.size(),
            m_sort_fields.size(),
            flds.c_str());
    }

    if (m_sort_fields.size())
    {
        std::sort(list.begin(), list.end(), *this);
    }
}

size_t deDicomQuery::size() const
{
    return m_sort_fields.size();
}

const SomiDicomQuerySorti& deDicomQuery::at(off_t i) const
{
    //    return m_sort_fields.at(m_sort_fields.size() - i - 1);
    return m_sort_fields.at(i);
}
