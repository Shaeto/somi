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

    virtual void transferTimeout([[maybe_unused]] unsigned int transferTimeout)
    {
    }
};

}
}
#endif  /// NSSOMI_NETWORK_REQUEST_ACCEPTOR_H