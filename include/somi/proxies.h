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

#ifndef NSSOMI_PROXY_RULES_H
#define NSSOMI_PROXY_RULES_H

#include <somi/net/address.h>
#include <somi/net/session.h>
#include <somi/dataobj.h>
#include <somi/logfactory.h>
#include <somi/properties.h>
#include <somi/properties/proxytable.h>

class SomiProxyManager : public somi::TableManager<somi::props::ProxyTable>, public SomiLogger
{
public:
    SomiProxyManager(somi::props::ProxyTable& table);

    ~SomiProxyManager() override;

    bool open();

    bool getEntry(const index_type& index, std::function<void(const index_type& index, const entry_type& entry)> reader) const;

    bool isProxyRequest(const std::string& SOPClass,
        const somi::net::DicomSession& session,
        const somi::data::object& req,
        index_type& rule_index) const;

    static std::string entryName(const index_type& index, const entry_type& entry);

private:
    bool matches(const entry_type& entry,
        const std::string& SOPClass,
        const somi::net::DicomSession& session,
        const somi::data::object& mo,
        bool& ruleResult,
        int64_t& ruleDelayInSeconds) const;
};

#endif  // NSSOMI_PROXY_RULES_H