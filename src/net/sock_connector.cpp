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

SocketConnector::SocketConnector(unsigned int connectTimeout, unsigned int transferTimeout)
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
    unsigned int transferTimeout,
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
