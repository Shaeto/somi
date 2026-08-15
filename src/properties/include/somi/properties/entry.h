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