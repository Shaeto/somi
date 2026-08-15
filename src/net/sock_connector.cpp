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

#include <somi/net/sock/connector.h>
#include <somi/net/socket.h>
#include <dcmtk/dcmnet/dcmlayer.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/net/connection.h>
#include <somi/net/layer.h>
#include <somi/net/tcp/connection.h>
#include <functional>
#include <memory>
#include <utility>

namespace somi
{

namespace net
{

SocketConnector::SocketConnector(int connectTimeout, int transferTimeout)
: m_connectTimeout(connectTimeout)
, m_transferTimeout(transferTimeout)
{
}

SocketConnector::~SocketConnector()
{
}

OFCondition SocketConnector::connect(const somi::net::Address& calling,
    const somi::net::Address& called,
    std::function<bool(unsigned long)> canContinue,
    std::unique_ptr<Connection>& con)
{
    int connectSocketDomain;
    DcmNativeSocketType connectSock;

    OFCondition cond
        = somi::net::Socket::connect(calling, called, m_connectTimeout, canContinue, connectSocketDomain, connectSock);
    if (cond.bad())
        return cond;

    cond = createConnection(calling, called, connectSock, m_transferTimeout, con);
    if (cond.bad())
        return cond;

    return EC_Normal;
}

OFCondition SocketTCPConnector::createConnection([[maybe_unused]] const somi::net::Address& calling,
    [[maybe_unused]] const somi::net::Address& called,
    DcmNativeSocketType sock,
    int transferTimeout,
    std::unique_ptr<somi::net::Connection>& con) const
{
    std::shared_ptr<somi::net::Layer> layer = std::make_shared<somi::net::Layer>();
    if (layer == nullptr)
        return EC_MemoryExhausted;

    std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
    if (!tcon)
        return EC_IllegalParameter;

    con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout, layer, std::move(tcon));
    if (con == nullptr)
        return EC_MemoryExhausted;

    OFCondition cond = con->clientSideHandshake();
    if (cond.bad())
        return cond;

    return EC_Normal;
}

}
}
