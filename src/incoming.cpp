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
        [&value](const auto& index, auto& entry) -> bool
        {
            if (entry.description == value)
                return false;
            entry.description = value;
            return true;
        });
}

void CallManager::updateExpectedData(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add](const auto& index, auto& entry) mutable -> bool
        {
            if (add)
                value += entry.data_expected;

            if (entry.data_expected == value)
                return false;
            entry.data_expected = value;
            return true;
        });
}

void CallManager::updateProcessedData(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add](const auto& index, auto& entry) mutable -> bool
        {
            if (add)
                value += entry.data_processed;

            if (entry.data_processed == value)
                return false;
            entry.data_processed = value;
            return true;
        });
}

void CallManager::updateExpectedObjects(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add](const auto& index, auto& entry) mutable -> bool
        {
            if (add)
                value += entry.objects_expected;

            if (entry.objects_expected == value)
                return false;
            entry.objects_expected = value;
            return true;
        });
}

void CallManager::updateProcessedObjects(const index_type& index, uint64_t value, bool add)
{
    m_table.update(index,
        [value, add](const auto& index, auto& entry) mutable -> bool
        {
            if (add)
                value += entry.objects_processed;

            if (entry.objects_processed == value)
                return false;
            entry.objects_processed = value;
            return true;
        });
}

}
}