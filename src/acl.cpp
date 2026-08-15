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
