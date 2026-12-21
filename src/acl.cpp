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
#include <somi/acl.h>
#include <somi/aes.h>
#include <somi/localaes.h>
#include <somi/remoteaes.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/net/address.h>
#include <somi/properties.h>
#include <somi/properties/aeaclentry.h>
#include <somi/properties/aeacltable.h>
#include <algorithm>
#include <functional>
#include <vector>

SomiAeACLManager::SomiAeACLManager(somi::props::AeACLTable& table)
: TableManager<somi::props::AeACLTable>(table)
, SomiLogger(getLogStorageFactory(), SOMI_ACL_LOG)
{
}

SomiAeACLManager::~SomiAeACLManager(void)
{
}

bool SomiAeACLManager::open(void)
{
    return true;
}

bool SomiAeACLManager::findEntry(const somi::net::Address& remoteAddress,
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

            // превращаем конфигурационный параметр адреса локального устройства в сетевой
            somi::net::Addresses acl_local_addresses(getAES()->getLocalAEManager()->resolve(e.localAddress));

            if (!acl_local_addresses.matches_any(localAddress))
                return true;

            // превращаем конфигурационный параметр адреса удалённого устройства в сетевой
            somi::net::Addresses acl_remote_addresses(getAES()->getRemoteAEManager()->resolve(e.remoteAddress));

            if (std::any_of(acl_remote_addresses.addresses().cbegin(),
                    acl_remote_addresses.addresses().cend(),
                    [&remoteAddress, remoteIsKnown](const auto& a)
                    {
                        return a.scheme().matches(remoteAddress.scheme()) && a.host().matches(remoteAddress.host())
                            && a.path().matches(remoteAddress.path())
                            && (remoteIsKnown
                                || (a.host().typeof() != somi::net::Host::Type::anyknown
                                    && a.path().typeof() != somi::net::Path::Type::anyknown));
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
