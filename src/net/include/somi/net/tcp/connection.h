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

#ifndef NSSOMI_NETWORK_CONNECTION_TCP_H
#define NSSOMI_NETWORK_CONNECTION_TCP_H

#include <somi/net/layer.h>
#include <somi/net/connection.h>

#include <dcmtk/dcmnet/dul.h>

#include <memory>

namespace somi
{

namespace net
{

class ConnectionTCP : public Connection
{
public:
    ConnectionTCP(int socketTimeout, std::shared_ptr<somi::net::Layer> tl, std::unique_ptr<DcmTransportConnection> tc);

    ConnectionTCP(const somi::net::Scheme& transfer_scheme,
        int socketTimeout,
        std::shared_ptr<somi::net::Layer> tl,
        std::unique_ptr<DcmTransportConnection> tc);

    ~ConnectionTCP() override;

    OFCondition serverSideHandshake() override;

    OFCondition clientSideHandshake() override;

    OFCondition renegotiate(const char* newSuite) override;

    ssize_t read(void* buf, size_t nbyte) override;

    ssize_t write(void* buf, size_t nbyte) override;

    bool networkReadyForWrite(int timeout) override;

    bool networkDataAvailable(int timeout) override;

    int getDataSizeAvailable() override;

    OFerror_code getLastErrorCode() override;

    void close() override;

    void closeTransportConnection() override;

    std::string& dumpConnectionParameters(std::string& str) override;

    unsigned long getPeerCertificateLength() override;

    unsigned long getPeerCertificate(void* buf, unsigned long bufLen) override;

    bool isTransparentConnection() override;

    OFCondition getConnectionAddressName(std::string& str) override;

    int getTransferTimeout() const override;

protected:
    /// timeout for data read/write
    int m_socketTimeout;

    /// length of the TCP socket send/recv buffers
    // int m_bufLen;

    /// reference to factory produced connection
    std::shared_ptr<somi::net::Layer> m_tl;

    /// transport connection
    std::unique_ptr<DcmTransportConnection> m_tc;

    /// result code for last TCP I/O operation
    int m_lastErrorCode;
};

}
}

#endif  /// NSSOMI_NETWORK_CONNECTION_TCP_H
