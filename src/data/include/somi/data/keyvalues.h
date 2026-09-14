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

#ifndef NSSOMI_KEYVALUES_H
#define NSSOMI_KEYVALUES_H

#include <string>
#include <dcmtk/ofstd/ofcond.h>

namespace somi
{

namespace data
{

class KeyValues
{
public:
    virtual ~KeyValues() {};

    virtual OFCondition open() = 0;

    virtual OFCondition checkExists(const std::string& key, bool& exists) = 0;
    virtual OFCondition getValue(const std::string& key, std::string& value, unsigned int lifetime = 0) = 0;
    virtual OFCondition setValue(const std::string& key, unsigned int lifetime, const std::string& value) = 0;

    virtual OFCondition checkObjects() = 0;

protected:
    static constexpr unsigned int nMaximumKeyLifetime = (10 * 365 * 24 * 60 * 60);
};

OFCondition InitKeyValues(bool use_pgsql, const std::string& conn_str);
void FreeKeyValues();

// common wrapper
KeyValues* getKeyValues();

}
}
#endif // NSSOMI_KEYVALUES_H