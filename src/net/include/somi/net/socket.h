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

#ifndef NSSOMI_NETWORK_SOCKET_H
#define NSSOMI_NETWORK_SOCKET_H

#include <somi/net/address.h>

#include <dcmtk/dcmnet/dntypes.h>  // DcmNativeSocketType

#include <dcmtk/ofstd/ofsockad.h>  // OFSockAddr
#include <dcmtk/ofstd/ofcond.h>    // OFCondition

#include <functional>

namespace somi
{

namespace net
{

class Socket
{
public:
    Socket()
    {
    }

    ~Socket(){};

public:
    static OFCondition bind(const somi::net::Address& net_addr, OFSockAddr& sock_addr);

    static OFCondition connect(const somi::net::Address& calling,
        const somi::net::Address& called,
        unsigned int connectTimeout,
        std::function<bool(unsigned long)> canContinue,
        int& connectSocketDomain,
        DcmNativeSocketType& connectSock);

    static OFCondition listen(const somi::net::Address& addr,
        unsigned int listenbacklog,
        somi::net::Address& assignedAddr,
        int& listenSocketDomain,
        DcmNativeSocketType& listenSocket);

    static OFCondition accept(int listenSocketDomain,
        DcmNativeSocketType listenSocket,
        unsigned int timeout,
        somi::net::Address& sock_addr,
        DcmNativeSocketType& client_sock,
        somi::net::Address& client_addr);

    static void close(DcmNativeSocketType& sock, bool bShutdown = true);

    static void setTCPBufferLength(DcmNativeSocketType sock, int bufLen);

    static void setBlockingMode(DcmNativeSocketType sock, bool blockingEnabled);

    [[nodiscard]] constexpr bool is_would_block(int err) noexcept
    {
        return err == EAGAIN
#if EAGAIN != EWOULDBLOCK
            || err == EWOULDBLOCK
#endif
            ;
    }
};

}
}
#endif  /// NSSOMI_NETWORK_SOCKET_H