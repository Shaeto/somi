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
#include <somi/net/statistic.h>
#include <somi/properties/routetable.h>

class SomiRouteManager : public SomiLogger, public somi::net::Statistic, public somi::net::TableStatistic
{
public:
    typedef somi::props::RouteTable::index_type index_type;
    typedef somi::props::RouteTable::entry_type entry_type;

    SomiRouteManager();

    ~SomiRouteManager() override;

    bool open();

    void close();

    bool getEntry(const std::string& uid, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool getPossibleRoutePaths(bool duplicate_study,
        bool duplicate_image,
        const somi::data::object& mo,
        somi::dsi::node& paths,
        bool& hasNewPaths,
        bool& hasUpdatedPaths);

    void updateDICOMRouted(const index_type& index, unsigned long studies, unsigned long images);

    void updateNumErrors(const index_type& index, unsigned long value);

    void updateNetworkStatistic(
        uint64_t received, uint64_t receive_time, uint64_t sent, uint64_t sent_orig, uint64_t transmit_time) override;

    void updateTableNetworkStatistic(unsigned long index,
        uint64_t received,
        uint64_t receive_time,
        uint64_t sent,
        uint64_t sent_orig,
        uint64_t transmit_time) override;

private:
    bool m_opened;
};

#endif  // NSSOMI_DICOM_ROUTING_RULES_H
