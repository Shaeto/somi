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

#ifndef NSSOMI_DICOM_QUERY_H
#define NSSOMI_DICOM_QUERY_H

#include <somi/logfactory.h>
#include <somi/dataobj.h>

#include <vector>
#include <list>

class DcmDataset;

class SomiDicomQuerySorti
{
public:
    SomiDicomQuerySorti(const std::string& field_name, const std::string& field_options);

    bool operator()(const std::unique_ptr<somi::dsi::node>& a, const std::unique_ptr<somi::dsi::node>& b);

    bool valid() const
    {
        return m_valid;
    }

    std::string toString() const;

    bool match(unsigned int group, unsigned int element, const char* name) const;

    bool desc() const
    {
        return !m_asc_order;
    }
    bool asc() const
    {
        return m_asc_order;
    }

protected:
    void compile();

private:
    bool m_valid;
    bool m_dicom_path;

    std::string m_field_name;
    std::string m_field_options;

    somi::dicom::PathNodes m_path;
    bool m_asc_order;
};

class deDicomQuery : public SomiLogger
{
public:
    deDicomQuery();
    deDicomQuery(DcmDataset& req, const char* def_sort_field, const char* def_sort_order);

    // reads query params from somi private group
    void open(DcmDataset& req, const char* def_sort_field, const char* def_sort_order);

    // removes somi private tags
    bool cleanup(DcmDataset& req);

    inline unsigned int offset_of() const
    {
        return m_offset;
    }

    inline unsigned int limit_of() const
    {
        return m_limit;
    }

    void sort(std::vector<std::unique_ptr<somi::dsi::node>>& list);

    bool operator()(const std::unique_ptr<somi::dsi::node>& a, const std::unique_ptr<somi::dsi::node>& b);

    // return number of sort fields
    size_t size() const;

    // get access to sort field XX by position
    const SomiDicomQuerySorti& at(off_t i) const;

protected:
    unsigned int m_offset;
    unsigned int m_limit, m_def_limit;
    std::vector<SomiDicomQuerySorti> m_sort_fields;

private:
};

#endif
