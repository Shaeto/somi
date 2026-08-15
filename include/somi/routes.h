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

#ifndef NSSOMI_DICOM_ROUTING_RULES_H
#define NSSOMI_DICOM_ROUTING_RULES_H

#include <ctime>
#include <somi/dsi.h>
#include <somi/dataobj.h>
#include <somi/logfactory.h>
#include <somi/statistics.h>
#include <somi/properties/routetable.h>

class SomiRouteManager : public SomiLogger, public SomiNetworkStatistics, public SomiNetworkTableStatistics
{
public:
    typedef somi::props::RouteTable::index_type index_type;
    typedef somi::props::RouteTable::entry_type entry_type;

    SomiRouteManager();

    ~SomiRouteManager() override;

    bool open();

    bool getEntry(const std::string& uid, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool getPossibleRoutePaths(bool duplicate_study,
        bool duplicate_image,
        const somi::data::object& mo,
        somi::dsi::node& paths,
        bool& hasNewPaths,
        bool& hasUpdatedPaths);

    void updateDICOMRouted(const index_type& index, int studies, int images);

    void updateNumErrors(const index_type& index, int value);

    void updateTableNetworkStatistics(unsigned int entry_index,
        int64_t received,
        int64_t receive_time,
        int64_t sent,
        int64_t sent_orig,
        int64_t transmit_time) override;
};

#endif  // NSSOMI_DICOM_ROUTING_RULES_H
