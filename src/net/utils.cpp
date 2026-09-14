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

#include <somi/net/utils.h>
#include <dcmtk/ofstd/ofstd.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <somi/net/address.h>
#include <string>

namespace somi
{

namespace net
{

OFCondition Utils::resolveIPToHostName(const somi::net::Address& source_addr, somi::net::Address& resolved_addr)
{
    std::string strHostName;

    switch (source_addr.host().typeof())
    {
        case somi::net::Host::Type::ipv4:
        {
            struct in_addr addr;
            int domain = AF_INET, s = inet_pton(domain, source_addr.host().tcp_address().c_str(), &addr);
            if (s > 0)
            {
                strHostName = OFStandard::getHostnameByAddress(reinterpret_cast<const char*>(&addr), sizeof(addr), domain);
            }
        }
        break;
        case somi::net::Host::Type::ipv6:
        {
            struct in6_addr addr;
            int domain = AF_INET6, s = inet_pton(domain, source_addr.host().tcp_address().c_str(), &addr);
            if (s > 0)
            {
                strHostName = OFStandard::getHostnameByAddress(reinterpret_cast<const char*>(&addr), sizeof(addr), domain);
            }
        }
        break;
        default:
            return EC_IllegalParameter;
    }

    if (strHostName.empty())
        return EC_IllegalParameter;

    resolved_addr = source_addr;
    resolved_addr.host(strHostName);

    return EC_Normal;
}

}
}