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

#include <somi/net/tcp/connection.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oferror.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <somi/net/connection.h>
#include <somi/net/layer.h>
#include <memory>
#include <string>
#include <utility>

namespace somi
{

namespace net
{
class Scheme;

ConnectionTCP::ConnectionTCP(
    unsigned int socketTimeout, std::shared_ptr<somi::net::Layer> tl, std::unique_ptr<DcmTransportConnection> tc)
: m_socketTimeout(socketTimeout)
, m_tl(tl)
, m_tc(std::move(tc))
, m_lastErrorCode(0)
{
}

ConnectionTCP::ConnectionTCP(const somi::net::Scheme& transfer_scheme,
    unsigned int socketTimeout,
    std::shared_ptr<somi::net::Layer> tl,
    std::unique_ptr<DcmTransportConnection> tc)
: Connection(transfer_scheme)
, m_socketTimeout(socketTimeout)
, m_tl(tl)
, m_tc(std::move(tc))
, m_lastErrorCode(0)
{
}

ConnectionTCP::~ConnectionTCP()
{
    ConnectionTCP::close();
}

OFCondition ConnectionTCP::serverSideHandshake()
{
    return EC_Normal;
}

OFCondition ConnectionTCP::clientSideHandshake()
{
    return EC_Normal;
}

OFCondition ConnectionTCP::renegotiate([[maybe_unused]] const char* newSuite)
{
    return EC_NotYetImplemented;
}

ssize_t ConnectionTCP::read(void* buf, size_t nbyte)
{
    if (!m_tc)
        return -1;

    ssize_t rc;
    unsigned int stimeout = m_socketTimeout;

    while (1)
    {
        rc = m_tc->read(buf, nbyte);

        if (rc < 0)
        {
#ifdef HAVE_WINSOCK_H
            m_lastErrorCode = WSAGetLastError();
            if (m_lastErrorCode == WSAEINTR || m_lastErrorCode == WSAEWOULDBLOCK)
#else
            m_lastErrorCode = errno;
            if (m_lastErrorCode == EINTR || m_lastErrorCode == EAGAIN || m_lastErrorCode == EWOULDBLOCK)
#endif
            {
                while (stimeout > 0)
                {
                    if (networkDataAvailable(1))
                        break;
                    if (canContinue())
                        stimeout--;
                    else
                        stimeout = 0;
                }
                if (stimeout > 0)
                    continue;
                m_lastErrorCode = ETIMEDOUT;
            }
            else if (m_lastErrorCode == 0)
            {
                // not possible ?
                m_lastErrorCode = EIO;
            }
        }
        else if (rc == 0)
        {
            m_lastErrorCode = ECONNABORTED;
        }

        break;
    }

    if (rc > 0)
        updatePeerStatistics(static_cast<uint64_t>(rc), 0);

    return rc;
}

ssize_t ConnectionTCP::write(void* buf, size_t nbyte)
{
    if (!m_tc || !buf)
        return -1;

    unsigned int stimeout = m_socketTimeout;
    char* pdata = reinterpret_cast<char*>(buf);
    size_t len = nbyte;

    while (len > 0)
    {
        ssize_t rc = m_tc->write(reinterpret_cast<void*>(pdata), len);

        if (rc <= 0)
        {
#ifdef HAVE_WINSOCK_H
            m_lastErrorCode = WSAGetLastError();
            if (m_lastErrorCode == WSAEINTR || m_lastErrorCode == WSAEWOULDBLOCK)
#else
            m_lastErrorCode = errno;
            if (m_lastErrorCode == EINTR || m_lastErrorCode == EAGAIN || m_lastErrorCode == EWOULDBLOCK)
#endif
            {
                while (stimeout > 0)
                {
                    if (networkReadyForWrite(1))
                        break;
                    if (canContinue())
                        stimeout--;
                    else
                        stimeout = 0;
                }
                if (stimeout > 0)
                    continue;

                m_lastErrorCode = ETIMEDOUT;
            }
            else if (m_lastErrorCode == 0)
            {
                // not possible ?
                m_lastErrorCode = EIO;
            }
            return rc;
        }
        len -= (static_cast<size_t>(rc) > len) ? len : static_cast<size_t>(rc);
        pdata += (static_cast<size_t>(rc) > len) ? len : static_cast<size_t>(rc);
    }
    updatePeerStatistics(0, nbyte);
    return static_cast<ssize_t>(nbyte);
}

bool ConnectionTCP::networkReadyForWrite(int timeout)
{
    if (!m_tc)
        return false;

    bool avail = false;
    while (!avail && (timeout > 0))
    {
        avail = m_tc->networkReadyForWrite(1);

        if (avail)
            break;
        if (canContinue())
            timeout--;
        else
            timeout = 0;
    }

    return avail;
}

bool ConnectionTCP::networkDataAvailable(int timeout)
{
    if (!m_tc)
        return false;

    bool avail = false;
    while (!avail && (timeout > 0))
    {
        avail = m_tc->networkDataAvailable(1);

        if (avail)
            break;
        if (canContinue())
            timeout--;
        else
            timeout = 0;
    }

    return avail;
}

int ConnectionTCP::getDataSizeAvailable()
{
    if (!m_tc)
        return 0;

    return m_tc->getDataSizeAvailable();
}

OFerror_code ConnectionTCP::getLastErrorCode()
{
    if (m_tc.get() == nullptr)
        return OFerror_code(EINVAL, OFgeneric_category());

    if (m_lastErrorCode)
        return OFerror_code(m_lastErrorCode, OFsystem_category());

    return m_tc->getLastErrorCode();
}

void ConnectionTCP::close()
{
    ConnectionTCP::closeTransportConnection();
}

void ConnectionTCP::closeTransportConnection()
{
    m_tc.reset();
}

std::string& ConnectionTCP::dumpConnectionParameters(std::string& str)
{
    if (m_tc)
        return m_tc->dumpConnectionParameters(str);
    return str;
}

bool ConnectionTCP::isTransparentConnection()
{
    return true;
}

OFCondition ConnectionTCP::getConnectionAddressName(std::string& str)
{
    if (m_tc.get() == nullptr)
        return EC_IllegalCall;
    return m_tc->getConnectionAddressName(str);
}

unsigned long ConnectionTCP::getPeerCertificateLength()
{
    return 0;
}

unsigned long ConnectionTCP::getPeerCertificate(void* /* buf */, unsigned long /* bufLen */)
{
    return 0;
}

unsigned int ConnectionTCP::getTransferTimeout() const
{
    return m_socketTimeout;
}

}
}
