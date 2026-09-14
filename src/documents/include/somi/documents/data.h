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

#ifndef NSSOMI_DOCUMENTS_DATA_H
#define NSSOMI_DOCUMENTS_DATA_H

#include <string>
#include <vector>
#include <memory>

namespace somi
{

namespace document
{

// this class is representing the document data (content)
class Data
{
public:
    Data(const std::string & str) : m_data(str.begin(), str.end()) {}

    Data(const std::vector<unsigned char> && data) : m_data(data) {}

    const std::vector<unsigned char> & data() const
    {
        return m_data;
    }

    unsigned long long size() const
    {
        return m_data.size();
    }

protected:
    Data() { }

protected:
    /// the document data
    std::vector<unsigned char> m_data;
};

}
}
#endif