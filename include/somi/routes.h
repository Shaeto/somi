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
