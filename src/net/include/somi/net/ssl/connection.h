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