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
    virtual int getTransferTimeout() const;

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
