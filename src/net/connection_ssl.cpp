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

#include <somi/net/error.h>
#include <somi/net/ssl/connection.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmtls/tlscond.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/oferror.h>
#include <errno.h>
#include <stdio.h>
#include <sys/types.h>
#include <memory>

namespace somi
{

namespace net
{

OFCondition ConnectionSSL::serverSideHandshake()
{
    if (!m_tc)
        return DCMTLS_EC_NoTLSTransportConnectionPresent;

    OFCondition cond = EC_Normal;

    for (;;)
    {
        cond = m_tc->serverSideHandshake();
        if (cond == DCMTLS_EC_TLSReadOperationDidNotComplete)
        {
            if (!networkDataAvailable(static_cast<int>(m_socketTimeout)))
                return EC_SOMI_NET_ReadTimeoutExpired;
        }
        else if (cond == DCMTLS_EC_TLSWriteOperationDidNotComplete)
        {
            if (!networkReadyForWrite(static_cast<int>(m_socketTimeout)))
                return EC_SOMI_NET_WriteTimeoutExpired;
        }
        else
            break;
    }

    return cond;
}

OFCondition ConnectionSSL::clientSideHandshake()
{
    if (!m_tc)
        return DCMTLS_EC_NoTLSTransportConnectionPresent;

    OFCondition cond = EC_Normal;

    for (;;)
    {
        cond = m_tc->clientSideHandshake();
        if (cond == DCMTLS_EC_TLSReadOperationDidNotComplete)
        {
            if (!networkDataAvailable(static_cast<int>(m_socketTimeout)))
                return EC_SOMI_NET_ReadTimeoutExpired;
        }
        else if (cond == DCMTLS_EC_TLSWriteOperationDidNotComplete)
        {
            if (!networkReadyForWrite(static_cast<int>(m_socketTimeout)))
                return EC_SOMI_NET_WriteTimeoutExpired;
        }
        else
            break;
    }

    return cond;
}

OFCondition ConnectionSSL::renegotiate(const char* newSuite)
{
    if (!m_tc)
        return DCMTLS_EC_NoTLSTransportConnectionPresent;

    OFCondition cond = EC_Normal;

    for (;;)
    {
        cond = m_tc->renegotiate(newSuite);
        if (cond == DCMTLS_EC_TLSReadOperationDidNotComplete)
        {
            if (!networkDataAvailable(static_cast<int>(m_socketTimeout)))
                return EC_SOMI_NET_ReadTimeoutExpired;
        }
        else if (cond == DCMTLS_EC_TLSWriteOperationDidNotComplete)
        {
            if (!networkReadyForWrite(static_cast<int>(m_socketTimeout)))
                return EC_SOMI_NET_WriteTimeoutExpired;
        }
        else
            break;
    }

    return cond;
}

ssize_t ConnectionSSL::read(void* buf, size_t nbyte)
{
    if (!m_tc)
        return -1;

    ssize_t rc;

    for (;;)
    {
        rc = m_tc->read(buf, nbyte);

        if (rc <= 0)
        {
            m_lastErrorCode = m_tc->getLastErrorCode().value();
            switch (m_lastErrorCode)
            {
                case SSL_ERROR_WANT_READ:
                    if (networkDataAvailable(static_cast<int>(m_socketTimeout)))
                        continue;
                    break;
                case SSL_ERROR_WANT_WRITE:
                    if (networkReadyForWrite(static_cast<int>(m_socketTimeout)))
                        continue;
                    break;
                case SSL_ERROR_NONE:
                    // not possible ?
                    m_lastErrorCode = SSL_ERROR_SYSCALL;
                    rc = -1;
                    break;
                case SSL_ERROR_ZERO_RETURN:
                    // clean shutdown
                    rc = 0;
                    break;
                default:
                    ERR_print_errors_fp(stderr);
                    rc = -1;
                    break;
            }
        }

        break;
    }

    return rc;
}

ssize_t ConnectionSSL::write(void* buf, size_t nbyte)
{
    if (!m_tc || !buf)
        return -1;

    char* pdata = reinterpret_cast<char*>(buf);
    size_t len = nbyte;

    while (len > 0)
    {
        ssize_t rc = m_tc->write(reinterpret_cast<void*>(pdata), len);

        if (rc <= 0)
        {
            m_lastErrorCode = m_tc->getLastErrorCode().value();
            switch (m_lastErrorCode)
            {
                case SSL_ERROR_WANT_READ:
                    if (networkDataAvailable(static_cast<int>(m_socketTimeout)))
                        continue;
                    break;
#ifdef HAVE_WINSOCK_H
                case WSAEINTR:
#else
                case EINTR:
#endif
                case SSL_ERROR_WANT_WRITE:
                    if (networkReadyForWrite(static_cast<int>(m_socketTimeout)))
                        continue;
                    break;
                case SSL_ERROR_NONE:
                    // not possible ?
                    m_lastErrorCode = SSL_ERROR_SYSCALL;
                    break;
                default:
                    break;
            }
            return -1;
        }
        len -= (static_cast<size_t>(rc) > len) ? len : static_cast<size_t>(rc);
        pdata += (static_cast<size_t>(rc) > len) ? len : static_cast<size_t>(rc);
    }
    return static_cast<ssize_t>(nbyte);
}

bool ConnectionSSL::networkReadyForWrite(int timeout)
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

bool ConnectionSSL::networkDataAvailable(int timeout)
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

int ConnectionSSL::getDataSizeAvailable()
{
    if (!m_tc)
        return 0;

    return m_tc->getDataSizeAvailable();
}

bool ConnectionSSL::isTransparentConnection()
{
    return false;
}

}
}
