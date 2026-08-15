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