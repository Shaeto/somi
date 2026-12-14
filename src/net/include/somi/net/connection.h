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

#ifndef NSSOMI_NETWORK_CONNECTION_H
#define NSSOMI_NETWORK_CONNECTION_H

#include <somi/net/address.h>
#include "dcmtk/dcmnet/dcmtrans.h"

#include <functional>

namespace somi
{

namespace net
{

// прямое наследование от интерфейса DcmTransportConnection необходимо
// для совместимости с механизмами передачи данных DCMTK
class Connection : public DcmTransportConnection
{
public:
    Connection() : DcmTransportConnection(-1)
    {
    }

    Connection(const somi::net::Scheme& transfer_scheme) : DcmTransportConnection(-1), m_transfer_scheme(transfer_scheme)
    {
    }

    /** sets reference to a function that determines whether the connection can continue to be maintained
     */
    Connection& onContinue(std::function<bool(const Connection&, unsigned long)> fnContinue)
    {
        m_fnContinue = fnContinue;
        return *this;
    }

    /** returns the connection transfer timeout in seconds
     *  can return 0 if not applicable
     */
    virtual unsigned int getTransferTimeout() const;

    /** returns the connection transfer scheme
     *  can return 0 if not applicable
     */
    virtual const somi::net::Scheme& getTransferScheme() const;

protected:
    // determines whether the connection can continue to be maintained
    bool canContinue() const;

private:
    std::function<bool(const Connection&, unsigned long)> m_fnContinue;

    somi::net::Scheme m_transfer_scheme;
};

}
}
#endif  /// NSSOMI_NETWORK_CONNECTION_H
