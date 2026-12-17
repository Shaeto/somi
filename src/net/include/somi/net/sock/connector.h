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

#ifndef NSSOMI_NETWORK_REQUEST_SOCKET_CONNECTOR_H
#define NSSOMI_NETWORK_REQUEST_SOCKET_CONNECTOR_H

#include <somi/net/connector.h>
#include <somi/net/tcp/connection.h>

#include <dcmtk/dcmnet/dntypes.h>  // DcmNativeSocketType

namespace somi
{

namespace net
{

class SocketConnector : public Connector
{
public:
    SocketConnector(unsigned int connectTimeout, unsigned int transferTimeout);

    ~SocketConnector() override;

    OFCondition connect(const somi::net::Address& calling,
        const somi::net::Address& called,
        std::function<bool(unsigned long)> canContinue,
        std::unique_ptr<Connection>& con) override;

protected:
    virtual OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const
        = 0;

private:
    unsigned int m_connectTimeout;
    unsigned int m_transferTimeout;
};

class SocketTCPConnector : public SocketConnector
{
public:
    SocketTCPConnector(unsigned int connectTimeout, unsigned int transferTimeout)
    : SocketConnector(connectTimeout, transferTimeout)
    {
    }

protected:
    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const override;
};

class SocketTCPLazyConnector : public SocketTCPConnector
{
public:
    SocketTCPLazyConnector(unsigned int connectTimeout,
        unsigned int transferTimeout,
        std::function<OFCondition(const somi::net::Address&,
            const somi::net::Address&,
            DcmNativeSocketType,
            unsigned int,
            std::unique_ptr<somi::net::Connection>&)> createFunc)
    : SocketTCPConnector(connectTimeout, transferTimeout)
    , m_createFunc(createFunc)
    {
    }

private:
    std::function<OFCondition(const somi::net::Address&,
        const somi::net::Address&,
        DcmNativeSocketType,
        unsigned int,
        std::unique_ptr<somi::net::Connection>&)>
        m_createFunc;

    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        unsigned int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const override final
    {
        if (!m_createFunc)
            return EC_IllegalParameter;
        return m_createFunc(calling, called, sock, transferTimeout, con);
    }
};

}
}
#endif  /// NSSOMI_NETWORK_REQUEST_SOCKET_CONNECTOR_H