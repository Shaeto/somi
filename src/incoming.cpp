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

#include <somi/incoming.h>
#include <somi/properties.h>
#include <somi/properties/incomingcalltable.h>
#include <functional>

namespace somi
{
namespace incoming
{

CallManager::CallManager(somi::props::IncomingCallTable& table) : TableManager<somi::props::IncomingCallTable>(table)
{
}

bool CallManager::open()
{
    return true;
}

CallEntry CallManager::makeEntry()
{
    return CallEntry(m_table, [](auto) {});
}

void CallManager::updateDescription(const index_type& index, std::string_view value)
{
    m_table.update(index,
        [&value]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) -> bool
        {
            if (entry.description == value)
                return false;
            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.description = value;
            change_mask.set(EntryType::FieldIndex::Description);
            return true;
        });
}

void CallManager::updateExpectedData(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) mutable -> bool
        {
            if (add)
                value += entry.data_expected;

            if (entry.data_expected == value)
                return false;

            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.data_expected = value;
            change_mask.set(EntryType::FieldIndex::Data_expected);
            return true;
        });
}

void CallManager::updateProcessedData(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) mutable -> bool
        {
            if (add)
                value += entry.data_processed;

            if (entry.data_processed == value)
                return false;

            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.data_processed = value;
            change_mask.set(EntryType::FieldIndex::Data_processed);
            return true;
        });
}

void CallManager::updateExpectedObjects(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) mutable -> bool
        {
            if (add)
                value += entry.objects_expected;

            if (entry.objects_expected == value)
                return false;

            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.objects_expected = value;
            change_mask.set(EntryType::FieldIndex::Objects_expected);
            return true;
        });
}

void CallManager::updateProcessedObjects(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add]([[maybe_unused]] const auto& entry_index, auto& entry, auto& change_mask) mutable -> bool
        {
            if (add)
                value += entry.objects_processed;

            if (entry.objects_processed == value)
                return false;

            using EntryType = std::remove_cvref_t<decltype(entry)>;
            entry.objects_processed = value;
            change_mask.set(EntryType::FieldIndex::Objects_processed);
            return true;
        });
}

}
}