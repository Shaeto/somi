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

#ifndef NSSOMI_STATISTICS_MANAGER_H
#define NSSOMI_STATISTICS_MANAGER_H

#include <somi/net/address.h>
#include <somi/logfactory.h>
#include <somi/interface/statistics.h>
#include <somi/properties/statkeytable.h>

class SomiStatKeyManager : public SomiLogger, public somi::stats::IStatistician
{
public:
    typedef somi::props::StatKeyTable::index_type index_type;
    typedef somi::props::StatKeyTable::entry_type entry_type;

    SomiStatKeyManager();

    ~SomiStatKeyManager() override;

    bool open();

    bool analyze(std::string_view trigger_id, const somi::data::object& mo) const override;

    unsigned int getCount() const;
};

#endif  // NSSOMI_STATISTICS_MANAGER_H