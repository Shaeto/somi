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

namespace somi {
namespace dsi {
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
        std::string strResA, strResB;
        long int intResA, intResB;
        double dblResA, dblResB;
        int64_t i64ResA = 0, i64ResB = 0;

        DcmEVR evrA = EVR_UNKNOWN, evrB = EVR_UNKNOWN;
        somi::data::object::match_result r1 = somi::data::object::morNotFound, r2 = somi::data::object::morNotFound;

        somi::data::object m1(a.get()), m2(b.get());

        if (m_dicom_path)
        {
            r1 = m1.getElement(m_path, strResA, intResA, dblResA, false, &evrA);
            r2 = m2.getElement(m_path, strResB, intResB, dblResB, false, &evrB);
        }
        else
        {
            r1 = m1.getDsiNamedElement(m_field_name, strResA, intResA, dblResA, i64ResA, false);
            r2 = m2.getDsiNamedElement(m_field_name, strResB, intResB, dblResB, i64ResB, false);
        }
        if (r1 != r2 && r1 > somi::data::object::morEmpty && r2 > somi::data::object::morEmpty)
        {
            somiVLOG_DEBUG("%s fields types mismatch ! (%d <> %d)", m_field_name.c_str(), r1, r2);
            return m_asc_order ? false : true;
        }

        switch (r1)
        {
            case somi::data::object::morNotFound:
            case somi::data::object::morEmpty:
                return m_asc_order ? false : true;
            case somi::data::object::morString:
            {
                int64_t rs = 0;

                //	    somiVLOG_DEBUG("%s field compare strings (%s == %s)", m_field_name.c_str(), strResA.c_str(),
                // strResB.c_str());

                if (evrA == evrB)
                {
                    switch (evrA)
                    {
                        case EVR_DA:
                            rs = (somi::strutil::DB_DateToLong(strResA) - somi::strutil::DB_DateToLong(strResB));
                            break;
                        case EVR_TM:
                        {
                            double n_r2 = (somi::strutil::DB_TimeToDouble(strResA) - somi::strutil::DB_TimeToDouble(strResB));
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
                            if (strResA.length() == strResB.length())
                            {
                                // match strings directly time zones is equal
                                // speedupp!
                                size_t delimA = strResA.find_first_of("+-");
                                size_t delimB = strResB.find_first_of("+-");
                                if (delimA == delimB)
                                {
                                    if (delimA == std::string::npos || strResA.substr(delimA) == strResB.substr(delimB))
                                    {
                                        rs = strResA.compare(strResB);
                                        break;
                                    }
                                }
                            }
                            time_t dtA, dtB;

                            if (!dtvr2epoch(dtA, strResA) || !dtvr2epoch(dtB, strResB))
                            {
                                return false;
                            }
                            rs = (int64_t) dtA - (int64_t) dtB;
                            break;
                        default:
                            rs = strResA.compare(strResB);
                    }
                }
                else
                {
                    rs = strResA.compare(strResB);
                }
                if (rs == 0)
                    return false;
                r = rs > 0;
            }
            break;
            case somi::data::object::morInteger:
                //	    somiVLOG_DEBUG("%s field compare integers (%ld == %ld)", m_field_name.c_str(), intResA, intResB);
                if (intResA == intResB)
                    return false;
                r = intResA > intResB;
                break;
            case somi::data::object::morDouble:
                //	    somiVLOG_DEBUG("%s field compare real numbers (%f == %f)", m_field_name.c_str(), dblResA, dblResB);
                if (dblResA == dblResB)
                    return false;
                r = dblResA > dblResB;
                break;
            case somi::data::object::morInt64:
                //	    somiVLOG_DEBUG("%s field compare 64 bit numbers (%" PRIi64 " == %" PRIi64 ")", m_field_name.c_str(),
                // i64ResA, i64ResB);
                if (i64ResA == i64ResB)
                    return false;
                r = i64ResA > i64ResB;
                break;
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
