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
        int connectTimeout,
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
};

}
}
#endif  /// NSSOMI_NETWORK_SOCKET_H