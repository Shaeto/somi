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
    ConnectionTCP(unsigned int socketTimeout, std::shared_ptr<somi::net::Layer> tl, std::unique_ptr<DcmTransportConnection> tc);

    ConnectionTCP(const somi::net::Scheme& transfer_scheme,
        unsigned int socketTimeout,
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

    unsigned int getTransferTimeout() const override;

protected:
    /// timeout for data read/write
    unsigned int m_socketTimeout;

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
