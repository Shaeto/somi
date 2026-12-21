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

#include <somi/globals.h>
#include <somi/hl7acl.h>
#include <somi/hl7.h>
#include <somi/hl7service.h>
#include <somi/hl7remote.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/properties.h>
#include <somi/properties/hl7aclentry.h>
#include <somi/properties/hl7acltable.h>
#include <algorithm>
#include <functional>
#include <vector>

SomiHL7ACLManager::SomiHL7ACLManager(somi::props::Hl7ACLTable& table)
: TableManager<somi::props::Hl7ACLTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_ACL_LOG)
{
}

SomiHL7ACLManager::~SomiHL7ACLManager(void)
{
}

bool SomiHL7ACLManager::open(void)
{
    return true;
}

bool SomiHL7ACLManager::findEntry(const somi::net::Address& remoteAddress,
    bool remoteIsKnown,
    const somi::net::Address& localAddress,
    bool localIsKnown,
    std::function<void(const index_type& index, const entry_type& entry)> reader) const
{
    bool entry_found = false;

    m_table.getEach(
        [&reader, &remoteAddress, remoteIsKnown, &localAddress, localIsKnown, &entry_found](
            const auto& idx, const entry_type& e) -> bool
        {
            (void) localIsKnown;

            somi::net::Addresses acl_local_addresses(getHL7()->getHL7ServiceManager()->resolve(e.localAddress));

            if (!acl_local_addresses.matches_any(localAddress))
                return true;

            somi::net::Addresses acl_remote_addresses(getHL7()->getHL7RemoteManager()->resolve(e.remoteAddress));

            if (std::any_of(acl_remote_addresses.addresses().cbegin(),
                    acl_remote_addresses.addresses().cend(),
                    [&remoteAddress, remoteIsKnown](const auto& a)
                    {
                        return a.scheme().matches(remoteAddress.scheme()) && a.host().matches(remoteAddress.host())
                            && (remoteIsKnown || (a.host().typeof() != somi::net::Host::Type::anyknown));
                    }))
            {
                entry_found = true;
                if (reader)
                    reader(idx, e);
                return false;
            }

            return true;
        });
    return entry_found;
}
