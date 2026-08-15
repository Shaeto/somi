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

#ifndef NSSOMI_NETWORK_REQUEST_ACCEPTOR_H
#define NSSOMI_NETWORK_REQUEST_ACCEPTOR_H

#include <somi/net/address.h>
#include <somi/net/connection.h>

#include <dcmtk/ofstd/ofcond.h>

#include <memory>
#include <functional>

namespace somi
{

namespace net
{

class Acceptor
{
public:
    Acceptor();

    virtual ~Acceptor();

    virtual OFCondition accept(const somi::net::Address& listenAddr,
        std::function<bool(unsigned long)> canContinue,
        std::function<void(const somi::net::Address&, const somi::net::Address&)> onListen,
        std::function<bool(
            const somi::net::Address& calling, const somi::net::Address& called, std::unique_ptr<Connection> con)> onAccept)
        = 0;

    virtual void transferTimeout([[maybe_unused]] int transferTimeout)
    {
    }
};

}
}
#endif  /// NSSOMI_NETWORK_REQUEST_ACCEPTOR_H