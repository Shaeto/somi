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

#ifndef NSSOMI_PROPERTIES_ENTRY_H
#define NSSOMI_PROPERTIES_ENTRY_H

#include <ctime>
#include <string>

namespace somi
{

namespace props
{

enum class EntryReadMode
{
    // read everything
    // checking for the presence of required fields
    kStorage,

    // allow read/write, write/only and create/only fields
    // checking for the presence of required fields
    kAdd,

    // update only read/write and write/only fields
    // checking for the presence of required fields
    kSet,

    // update only provided fields, no strict check by list of required fields
    kPatch
};

class EntryMeta
{
public:
    EntryMeta() noexcept : create_date(0), update_date(0) {}

    std::time_t create_date;
    std::string creator;
    std::time_t update_date;
    std::string updater;
};

}
}
#endif // NSSOMI_PROPERTIES_ENTRY_H