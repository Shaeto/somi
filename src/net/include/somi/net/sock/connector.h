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
    SocketConnector(int connectTimeout, int transferTimeout);

    ~SocketConnector() override;

    OFCondition connect(const somi::net::Address& calling,
        const somi::net::Address& called,
        std::function<bool(unsigned long)> canContinue,
        std::unique_ptr<Connection>& con) override;

protected:
    virtual OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const
        = 0;

private:
    int m_connectTimeout;
    int m_transferTimeout;
};

class SocketTCPConnector : public SocketConnector
{
public:
    SocketTCPConnector(int connectTimeout, int transferTimeout) : SocketConnector(connectTimeout, transferTimeout)
    {
    }

protected:
    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        int transferTimeout,
        std::unique_ptr<somi::net::Connection>& con) const override;
};

class SocketTCPLazyConnector : public SocketTCPConnector
{
public:
    SocketTCPLazyConnector(int connectTimeout,
        int transferTimeout,
        std::function<OFCondition(const somi::net::Address&,
            const somi::net::Address&,
            DcmNativeSocketType,
            int,
            std::unique_ptr<somi::net::Connection>&)> createFunc)
    : SocketTCPConnector(connectTimeout, transferTimeout)
    , m_createFunc(createFunc)
    {
    }

private:
    std::function<OFCondition(const somi::net::Address&,
        const somi::net::Address&,
        DcmNativeSocketType,
        int,
        std::unique_ptr<somi::net::Connection>&)>
        m_createFunc;

    OFCondition createConnection(const somi::net::Address& calling,
        const somi::net::Address& called,
        DcmNativeSocketType sock,
        int transferTimeout,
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