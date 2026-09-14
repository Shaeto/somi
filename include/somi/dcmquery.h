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
