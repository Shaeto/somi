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

#ifndef NSSOMI_NETWORK_CONNECTION_SSL_H
#define NSSOMI_NETWORK_CONNECTION_SSL_H

#include <somi/net/layer.h>
#include <somi/net/tcp/connection.h>

#include <dcmtk/dcmtls/tlstrans.h>
#include <dcmtk/dcmtls/tlslayer.h>

#include <memory>

// forward declarations of OpenSSL data structures
struct x509_st;
typedef struct x509_st X509;

struct evp_pkey_st;
typedef struct evp_pkey_st EVP_PKEY;

namespace somi
{

namespace net
{

class ConnectionSSL : public ConnectionTCP
{
public:
    using ConnectionTCP::ConnectionTCP;

    OFCondition serverSideHandshake() override;

    OFCondition clientSideHandshake() override;

    OFCondition renegotiate(const char* newSuite) override;

    ssize_t read(void* buf, size_t nbyte) override;

    ssize_t write(void* buf, size_t nbyte) override;

    bool networkReadyForWrite(int timeout) override;

    bool networkDataAvailable(int timeout) override;

    int getDataSizeAvailable() override;

    bool isTransparentConnection() override;

protected:
};

}
}

#endif  /// NSSOMI_NETWORK_CONNECTION_SSL_H