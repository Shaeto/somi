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

#include <somi/net/sock/acceptor.h>
#include <somi/net/socket.h>
#include <somi/utils/utils.h>
#include <dcmtk/dcmnet/dcmlayer.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/ofstd/ofcond.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/layer.h>
#include <somi/net/tcp/connection.h>
#include <atomic>
#include <functional>
#include <memory>
#include <utility>

namespace somi
{

namespace net
{

SocketAcceptor::SocketAcceptor(unsigned int acceptTimeout, unsigned int transferTimeout, unsigned int backlog)
: m_acceptTimeout(acceptTimeout)
, m_transferTimeout(transferTimeout)
, m_backlog(backlog)
{
}

SocketAcceptor::~SocketAcceptor()
{
}

void SocketAcceptor::transferTimeout(unsigned int transferTimeout)
{
    m_transferTimeout.store(transferTimeout, std::memory_order_relaxed);
}

OFCondition SocketAcceptor::accept(const somi::net::Address& listenAddr,
    std::function<bool(unsigned long)> canContinue,
    std::function<void(const somi::net::Address& listen_addr, const somi::net::Address& sock_addr)> onListen,
    std::function<bool(const somi::net::Address& calling, const somi::net::Address& called, std::unique_ptr<Connection>)>
        onAccept)
{
    somi::net::Address assignedAddr;
    int listenSocketDomain;
    DcmNativeSocketType listenSock;

    OFCondition cond = somi::net::Socket::listen(listenAddr, m_backlog, assignedAddr, listenSocketDomain, listenSock);

    if (cond.bad())
        return cond;

    if (onListen)
        onListen(listenAddr, assignedAddr);

    DcmNativeSocketType client_sock;
    somi::net::Address socket_addr = assignedAddr, client_addr;

    auto start_time = getUpTimeSeconds();
    unsigned int timeout = m_acceptTimeout > 0 ? m_acceptTimeout : 60;
    bool continue_accept = false;

    do
    {
        cond = somi::net::Socket::accept(listenSocketDomain, listenSock, 1, socket_addr, client_sock, client_addr);
        if (cond.bad())
            return cond;

        if (cond == EC_Normal)
        {
            if (onAccept)
            {
                std::unique_ptr<Connection> tConn;
                cond = createConnection(client_addr,
                    listenAddr,
                    socket_addr,
                    client_sock,
                    m_transferTimeout.load(std::memory_order_relaxed),
                    tConn);
                if (cond.bad())
                {
                    // класс соединение не создан, мы не можем принимать решение о прекращении приёма на этом уровне,
                    // поэтому разрываем связь и продолжаем
                    somi::net::Socket::close(client_sock);
                }
                else
                    onAccept(client_addr, socket_addr, std::move(tConn));
            }
            else
            {
                somi::net::Socket::close(client_sock);
            }
        }

        auto tick_time = getUpTimeSeconds();
        auto uptime = tick_time - start_time;
        if (canContinue)
        {
            continue_accept = canContinue(uptime);
        }
        else if (uptime >= timeout)
            break;

    } while (continue_accept);

    somi::net::Socket::close(listenSock);

    return EC_Normal;
}

OFCondition SocketAcceptor::createConnection([[maybe_unused]] const somi::net::Address& calling,
    [[maybe_unused]] const somi::net::Address& called,
    [[maybe_unused]] const somi::net::Address& socket_addr,
    DcmNativeSocketType sock,
    unsigned int transferTimeout,
    std::unique_ptr<Connection>& con) const
{
    std::shared_ptr<somi::net::Layer> layer = std::make_shared<somi::net::Layer>();
    if (layer == nullptr)
        return EC_MemoryExhausted;

    std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
    if (!tcon)
        return EC_MemoryExhausted;

    con = std::make_unique<ConnectionTCP>(transferTimeout, layer, std::move(tcon));
    if (con == nullptr)
        return EC_MemoryExhausted;

    OFCondition cond = con->serverSideHandshake();
    if (cond.bad())
        return cond;

    return EC_Normal;
}

}
}
